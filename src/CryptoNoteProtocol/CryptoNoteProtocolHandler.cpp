// Copyright (c) 2011-2017 The Cryptonote developers
// Copyright (c) 2017-2018 The Circle Foundation & Conceal Devs
// Copyright (c) 2018-2019 The TurtleCoin developers
// Copyright (c) 2016-2020 The Karbo developers
// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
//
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "CryptoNoteProtocolHandler.h"

#include <algorithm>
#include <chrono>
#include <future>
#include <boost/scope_exit.hpp>
#include <boost/uuid/uuid_io.hpp>
#include <System/Dispatcher.h>
#include <boost/optional.hpp>
#include "CryptoNoteCore/CryptoNoteBasicImpl.h"
#include "CryptoNoteCore/CryptoNoteFormatUtils.h"
#include "CryptoNoteCore/CryptoNoteTools.h"
#include "CryptoNoteCore/Currency.h"
#include "CryptoNoteCore/VerificationContext.h"
#include "P2p/LevinProtocol.h"
#include <cstdint>  // for UINT64_MAX

using namespace logging;
using namespace common;

namespace cn
{

static_assert(P2P_CURRENT_VERSION == 3, "Slice 2.92 advertises P2P version 3 for lite-block relay");

namespace
{

const size_t kMaxAnnouncedHashes = 64;
const size_t kMaxAnnouncersPerHash = 8;
const int kAnnouncerTtlSeconds = 180;
const int kFallbackTimeoutSeconds = 20;
const uint8_t kMaxFullBlockAttempts = 2;
const size_t kMaxConcurrentFallbacks = 8;
const size_t kMaxMissingTxsPerRequest = 256;
const size_t kMaxMissingTxNotifiesPerWindow = 3;
const size_t kMaxLiteBlocksPerWindow = 6;
const int kRateWindowSeconds = 60;

template <class t_parametr>
bool post_notify(IP2pEndpoint &p2p, typename t_parametr::request &arg, const CryptoNoteConnectionContext &context)
{
  return p2p.invokeNotifyToPeer(t_parametr::ID, LevinProtocol::encode(arg), context);
}

template <class t_parametr>
void relay_post_notify(IP2pEndpoint &p2p, typename t_parametr::request &arg, const net_connection_id *excludeConnection = nullptr)
{
  p2p.relayNotifyToAll(t_parametr::ID, LevinProtocol::encode(arg), excludeConnection);
}

} // namespace

CryptoNoteProtocolHandler::CryptoNoteProtocolHandler(const Currency &currency, platform_system::Dispatcher &dispatcher, ICore &rcore, IP2pEndpoint *p_net_layout, logging::ILogger &log) :
  m_currency(currency),
  m_p2p(p_net_layout),
  m_core(rcore),
  m_synchronized(false),
  m_stop(false),
  m_observedHeight(0),
  m_peersCount(0),
  logger(log, "protocol"),
  m_dispatcher(dispatcher),
  m_maxObjectCount(cn::COMMAND_RPC_GET_OBJECTS_MAX_COUNT),
  m_liteBlockFallbackEnabled(true),
  m_liteBlockRelayStats(),
  m_nextFallbackGeneration(1)
  {
    if (!m_p2p)
      m_p2p = &m_p2p_stub;
  }

size_t CryptoNoteProtocolHandler::getPeerCount() const
{
  return m_peersCount;
}

void CryptoNoteProtocolHandler::set_p2p_endpoint(IP2pEndpoint *p2p)
{
  if (p2p)
    m_p2p = p2p;
  else
    m_p2p = &m_p2p_stub;
}

void CryptoNoteProtocolHandler::onConnectionOpened(CryptoNoteConnectionContext &context)
{
}

void CryptoNoteProtocolHandler::onConnectionClosed(CryptoNoteConnectionContext &context)
{
  bool updated = false;
  {
    std::lock_guard<std::mutex> lock(m_observedHeightMutex);
    uint64_t prevHeight = m_observedHeight;
    recalculateMaxObservedHeight(context);
    if (prevHeight != m_observedHeight)
    {
      updated = true;
    }
  }

  if (updated)
  {
    logger(TRACE) << "Observed height updated: " << m_observedHeight;
    m_observerManager.notify(&ICryptoNoteProtocolObserver::lastKnownBlockHeightUpdated, m_observedHeight);
  }

  if (context.m_state != CryptoNoteConnectionContext::stateBeforeHandshake)
  {
    m_peersCount--;
    m_observerManager.notify(&ICryptoNoteProtocolObserver::peerCountUpdated, m_peersCount.load());
  }

  std::vector<crypto::Hash> abandonedHashes;
  const boost::uuids::uuid closedId = context.m_connectionId;
  {
    std::lock_guard<std::mutex> lock(m_fallbackMutex);
    for (auto it = m_blockAnnouncers.begin(); it != m_blockAnnouncers.end();)
    {
      std::vector<boost::uuids::uuid> &peers = it->second.peers;
      peers.erase(std::remove(peers.begin(), peers.end(), closedId), peers.end());
      if (peers.empty())
      {
        it = m_blockAnnouncers.erase(it);
      }
      else
      {
        ++it;
      }
    }
    m_peerRates.erase(closedId);
    if (context.m_pendingLiteBlock)
    {
      abandonedHashes.push_back(context.m_pendingLiteBlock->expectedBlockHash);
      context.m_pendingLiteBlock = boost::none;
    }
    for (auto it = m_inflightBlockRequests.begin(); it != m_inflightBlockRequests.end();)
    {
      if (it->second.peerId == closedId)
      {
        // Pending hash is usually also in inflight; map keys are otherwise unique.
        if (abandonedHashes.empty() || abandonedHashes.front() != it->first)
        {
          abandonedHashes.push_back(it->first);
        }
        it = m_inflightBlockRequests.erase(it);
      }
      else
      {
        ++it;
      }
    }
  }
  if (!m_stop)
  {
    for (size_t i = 0; i < abandonedHashes.size(); ++i)
    {
      startFullBlockFallback(abandonedHashes[i], closedId);
    }
  }
}

void CryptoNoteProtocolHandler::stop()
{
  m_stop = true;
}

bool CryptoNoteProtocolHandler::start_sync(CryptoNoteConnectionContext &context)
{
  logger(logging::TRACE) << context << "Starting synchronization";

  if (context.m_state == CryptoNoteConnectionContext::stateSynchronizing)
  {
    assert(context.m_neededObjects.empty());
    assert(context.m_requestedObjects.empty());

    NOTIFY_REQUEST_CHAIN::request r = boost::value_initialized<NOTIFY_REQUEST_CHAIN::request>();
    r.block_ids = m_core.buildSparseChain();
    logger(logging::TRACE) << context << "-->>NOTIFY_REQUEST_CHAIN: m_block_ids.size()=" << r.block_ids.size();
    post_notify<NOTIFY_REQUEST_CHAIN>(*m_p2p, r, context);
  }

  return true;
}

bool CryptoNoteProtocolHandler::get_stat_info(core_stat_info &stat_inf)
{
  return m_core.get_stat_info(stat_inf);
}

void CryptoNoteProtocolHandler::log_connections()
{
  std::stringstream ss;

  ss << std::setw(30) << std::left << "Remote Host"
     << std::setw(20) << std::left << "Peer id"
     << std::setw(25) << std::left << "State"
     << std::setw(20) << std::left << "Lifetime(seconds)" << std::endl;

  m_p2p->forEachConnection([&ss](const CryptoNoteConnectionContext &cntxt, PeerIdType peer_id)
                             { ss << std::setw(30) << std::left << std::string(cntxt.m_isIncoming ? "[INC]" : "[OUT]") + common::ipAddressToString(cntxt.m_remoteIp) + ":" + std::to_string(cntxt.m_remotePort)
                                  << std::setw(20) << std::left << std::hex << peer_id
                                  << std::setw(25) << std::left << get_protocol_state_string(cntxt.m_state)
                                  << std::setw(20) << std::left << std::to_string(time(nullptr) - cntxt.m_started) << std::endl; });
  logger(INFO) << "Connections: \n"
               << ss.str();
}

/* Get a list of daemons connected to this node */
std::vector<std::string> CryptoNoteProtocolHandler::all_connections()
{
  std::vector<std::string> connections;
  connections.clear();
  m_p2p->forEachConnection([&connections](const CryptoNoteConnectionContext &cntxt, PeerIdType peer_id)
                             {
                               (void)peer_id;
                               std::string ipAddress = common::ipAddressToString(cntxt.m_remoteIp);
                               connections.push_back(ipAddress);
                             });
  return connections;
}

uint32_t CryptoNoteProtocolHandler::get_current_blockchain_height()
{
  uint32_t height;
  crypto::Hash blockId;
  m_core.get_blockchain_top(height, blockId);
  return height;
}

bool CryptoNoteProtocolHandler::process_payload_sync_data(const CORE_SYNC_DATA &hshd, CryptoNoteConnectionContext &context, bool is_inital)
{
  if (context.m_state == CryptoNoteConnectionContext::stateBeforeHandshake && !is_inital)
    return true;

  if (context.m_state == CryptoNoteConnectionContext::stateSynchronizing)
  {
  }
  else if (m_core.have_block(hshd.top_id))
  {
    if (is_inital)
    {
      on_connection_synchronized();
      context.m_state = CryptoNoteConnectionContext::statePoolSyncRequired;
    }
    else
    {
      context.m_state = CryptoNoteConnectionContext::stateNormal;
    }
  }
  else
  {
    int64_t diff = static_cast<int64_t>(hshd.current_height) - static_cast<int64_t>(get_current_blockchain_height());

    logger(diff >= 0 ? (is_inital ? logging::INFO : DEBUGGING) : logging::TRACE)  << context << "Unknown top block: " << get_current_blockchain_height() << " -> " << hshd.current_height
                                                                                          << std::endl
                                                                                          
                                                                                          << "Synchronization started";

    logger(DEBUGGING) << "Remote top block height: " << hshd.current_height << ", id: " << hshd.top_id;
    //let the socket to send response to handshake, but request callback, to let send request data after response
    logger(logging::TRACE) << context << "requesting synchronization";
    context.m_state = CryptoNoteConnectionContext::stateSyncRequired;
  }

  updateObservedHeight(hshd.current_height, context);
  context.m_remoteBlockchainHeight = hshd.current_height;

  if (is_inital)
  {
    m_peersCount++;
    m_observerManager.notify(&ICryptoNoteProtocolObserver::peerCountUpdated, m_peersCount.load());
  }

  return true;
}

bool CryptoNoteProtocolHandler::get_payload_sync_data(CORE_SYNC_DATA &hshd)
{
  uint32_t current_height;
  m_core.get_blockchain_top(current_height, hshd.top_id);
  hshd.current_height = current_height;
  hshd.current_height += 1;
  return true;
}

template <typename Command, typename Handler>
int notifyAdaptor(const BinaryArray &reqBuf, CryptoNoteConnectionContext &ctx, Handler handler)
{

  typedef typename Command::request Request;
  int command = Command::ID;

  Request req = boost::value_initialized<Request>();
  if (!LevinProtocol::decode(reqBuf, req))
  {
    throw std::runtime_error("Failed to load_from_binary in command " + std::to_string(command));
  }

  return handler(command, req, ctx);
}

#define HANDLE_NOTIFY(CMD, Handler)                                                                                                   \
  case CMD::ID:                                                                                                                       \
  {                                                                                                                                   \
    ret = notifyAdaptor<CMD>(in, ctx, std::bind(Handler, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3)); \
    break;                                                                                                                            \
  }

int CryptoNoteProtocolHandler::handleCommand(bool is_notify, int command, const BinaryArray &in, BinaryArray &out, CryptoNoteConnectionContext &ctx, bool &handled)
{
  int ret = 0;
  handled = true;

  switch (command)
  {
    HANDLE_NOTIFY(NOTIFY_NEW_BLOCK, &CryptoNoteProtocolHandler::handle_notify_new_block)
    HANDLE_NOTIFY(NOTIFY_NEW_TRANSACTIONS, &CryptoNoteProtocolHandler::handle_notify_new_transactions)
    HANDLE_NOTIFY(NOTIFY_REQUEST_GET_OBJECTS, &CryptoNoteProtocolHandler::handle_request_get_objects)
    HANDLE_NOTIFY(NOTIFY_RESPONSE_GET_OBJECTS, &CryptoNoteProtocolHandler::handle_response_get_objects)
    HANDLE_NOTIFY(NOTIFY_REQUEST_CHAIN, &CryptoNoteProtocolHandler::handle_request_chain)
    HANDLE_NOTIFY(NOTIFY_RESPONSE_CHAIN_ENTRY, &CryptoNoteProtocolHandler::handle_response_chain_entry)
    HANDLE_NOTIFY(NOTIFY_REQUEST_TX_POOL, &CryptoNoteProtocolHandler::handle_request_tx_pool)
    HANDLE_NOTIFY(NOTIFY_NEW_LITE_BLOCK, &CryptoNoteProtocolHandler::handle_notify_new_lite_block)
    HANDLE_NOTIFY(NOTIFY_MISSING_TXS, &CryptoNoteProtocolHandler::handle_notify_missing_txs)

  default:
    handled = false;
  }

  return ret;
}

#undef HANDLE_NOTIFY

int CryptoNoteProtocolHandler::handle_notify_new_block(int command, NOTIFY_NEW_BLOCK::request &arg, CryptoNoteConnectionContext &context)
{
  logger(logging::TRACE) << context << "NOTIFY_NEW_BLOCK (hop " << arg.hop << ")";

  updateObservedHeight(arg.current_blockchain_height, context);

  context.m_remoteBlockchainHeight = arg.current_blockchain_height;

  if (context.m_state != CryptoNoteConnectionContext::stateNormal)
  {
    return 1;
  }

  Block announcedBlock;
  crypto::Hash announcedHash = NULL_HASH;
  if (fromBinaryArray(announcedBlock, asBinaryArray(arg.b.block)))
  {
    announcedHash = get_block_hash(announcedBlock);
    recordBlockAnnouncer(announcedHash, context.m_connectionId);
    if (m_core.have_block(announcedHash))
    {
      noteBlockAccepted(announcedHash);
      return 1;
    }
  }

  for (auto tx_blob_it = arg.b.txs.begin(); tx_blob_it != arg.b.txs.end(); tx_blob_it++)
  {
    cn::tx_verification_context tvc = boost::value_initialized<decltype(tvc)>();

    auto transactionBinary = asBinaryArray(*tx_blob_it);
    //crypto::Hash transactionHash = crypto::cn_fast_hash(transactionBinary.data(), transactionBinary.size());
    //logger(DEBUGGING) << "transaction " << transactionHash << " came in NOTIFY_NEW_BLOCK";

    m_core.handle_incoming_tx(transactionBinary, tvc, true);
    if (tvc.m_verification_failed)
    {
      logger(logging::INFO) << context << "Block verification failed: transaction verification failed, dropping connection";
      m_p2p->dropConnection(context, true);
      return 1;
    }
  }

  block_verification_context bvc = boost::value_initialized<block_verification_context>();
  m_core.handle_incoming_block_blob(asBinaryArray(arg.b.block), bvc, true, false);
  if (bvc.m_verification_failed)
  {
    logger(logging::DEBUGGING) << context << "Block verification failed, dropping connection";
    m_p2p->dropConnection(context, true);
    return 1;
  }
  if (bvc.m_added_to_main_chain)
  {
    ++arg.hop;
    noteBlockAccepted(announcedHash);
    relayBlockSplit(arg, &context.m_connectionId);

    if (bvc.m_switched_to_alt_chain)
    {
      requestMissingPoolTransactions(context);
    }
  }
  else if (bvc.m_marked_as_orphaned)
  {
    context.m_state = CryptoNoteConnectionContext::stateSynchronizing;
    NOTIFY_REQUEST_CHAIN::request r = boost::value_initialized<NOTIFY_REQUEST_CHAIN::request>();
    r.block_ids = m_core.buildSparseChain();
    logger(logging::TRACE) << context << "-->>NOTIFY_REQUEST_CHAIN: m_block_ids.size()=" << r.block_ids.size();
    post_notify<NOTIFY_REQUEST_CHAIN>(*m_p2p, r, context);
  }
  else if (bvc.m_already_exists)
  {
    noteBlockAccepted(announcedHash);
  }

  return 1;
}

int CryptoNoteProtocolHandler::handle_notify_new_transactions(int command, NOTIFY_NEW_TRANSACTIONS::request &arg, CryptoNoteConnectionContext &context)
{
  logger(logging::TRACE) << context << "NOTIFY_NEW_TRANSACTIONS";

  if (context.m_state != CryptoNoteConnectionContext::stateNormal)
    return 1;

  if (context.m_pendingLiteBlock)
  {
    logger(logging::TRACE) << context
                           << " Pending lite block detected, matching missing transaction hashes";
    std::vector<BinaryArray> matchedTxs;
    NOTIFY_NEW_TRANSACTIONS::request loose;
    for (const auto &tx : arg.txs)
    {
      BinaryArray txBinary = asBinaryArray(tx);
      crypto::Hash txHash = getBinaryArrayHash(txBinary);
      if (context.m_pendingLiteBlock->missed_transactions.count(txHash) != 0)
      {
        matchedTxs.push_back(std::move(txBinary));
      }
      else
      {
        loose.txs.push_back(tx);
      }
    }
    if (!matchedTxs.empty())
    {
      doPushLiteBlock(context.m_pendingLiteBlock->request, context, std::move(matchedTxs));
    }
    if (loose.txs.empty())
    {
      return 1;
    }
    arg.txs.swap(loose.txs);
  }

  {
    for (auto tx_blob_it = arg.txs.begin(); tx_blob_it != arg.txs.end();)
    {
      auto transactionBinary = asBinaryArray(*tx_blob_it);
      crypto::Hash transactionHash = crypto::cn_fast_hash(transactionBinary.data(), transactionBinary.size());
      logger(DEBUGGING) << "transaction " << transactionHash << " came in NOTIFY_NEW_TRANSACTIONS";

      cn::tx_verification_context tvc = boost::value_initialized<decltype(tvc)>();
      m_core.handle_incoming_tx(transactionBinary, tvc, false);
      if (tvc.m_verification_failed)
      {
        logger(logging::DEBUGGING) << context << "Tx verification failed";
      }
      if (!tvc.m_verification_failed && tvc.m_should_be_relayed)
      {
        ++tx_blob_it;
      }
      else
      {
        tx_blob_it = arg.txs.erase(tx_blob_it);
      }
    }

    if (arg.txs.size())
    {
      //TODO: add announce usage here
      relay_post_notify<NOTIFY_NEW_TRANSACTIONS>(*m_p2p, arg, &context.m_connectionId);
    }
  }

  return true;
}

int CryptoNoteProtocolHandler::handle_request_get_objects(int command, NOTIFY_REQUEST_GET_OBJECTS::request &arg, CryptoNoteConnectionContext &context)
{
  logger(logging::TRACE) << context << "NOTIFY_REQUEST_GET_OBJECTS";
  size_t maxObjects = m_maxObjectCount.load();
  const size_t totalObjects = arg.blocks.size() + arg.txs.size();

  logger(logging::DEBUGGING) << "Request for " << totalObjects << " objects (limit: " << maxObjects << ")";


  if (totalObjects > maxObjects)
  {
    logger(logging::ERROR) << context << "Requested objects count exceeds limit of " 
                          << maxObjects << ": blocks " << arg.blocks.size() 
                          << " + txs " << arg.txs.size() << " = " << totalObjects;
    context.m_state = CryptoNoteConnectionContext::stateShutdown;
    return 1;
  }

  NOTIFY_RESPONSE_GET_OBJECTS::request rsp;
  if (!m_core.handle_get_objects(arg, rsp))
  {
    logger(logging::ERROR) << context << "failed to handle request NOTIFY_REQUEST_GET_OBJECTS, dropping connection";
    context.m_state = CryptoNoteConnectionContext::stateShutdown;
    return 1;
  }
  logger(logging::TRACE) << context << "-->>NOTIFY_RESPONSE_GET_OBJECTS: blocks.size()=" << rsp.blocks.size() << ", txs.size()=" << rsp.txs.size()
                         << ", rsp.m_current_blockchain_height=" << rsp.current_blockchain_height << ", missed_ids.size()=" << rsp.missed_ids.size();
  post_notify<NOTIFY_RESPONSE_GET_OBJECTS>(*m_p2p, rsp, context);
  return 1;
}

int CryptoNoteProtocolHandler::handle_response_get_objects(int command, NOTIFY_RESPONSE_GET_OBJECTS::request& arg, CryptoNoteConnectionContext& context) {
  logger(logging::TRACE) << context << "NOTIFY_RESPONSE_GET_OBJECTS";

  if (tryHandleFallbackGetObjects(arg, context))
  {
    return 1;
  }
  if (context.m_state != CryptoNoteConnectionContext::stateSynchronizing && context.m_requestedObjects.empty())
  {
    std::lock_guard<std::mutex> lock(m_fallbackMutex);
    ++m_liteBlockRelayStats.staleResponseIgnored;
    logger(logging::DEBUGGING) << context << "Ignoring GET_OBJECTS response outside sync and an active fallback";
    return 1;
  }

  if (context.m_lastResponseHeight > arg.current_blockchain_height) {
    logger(logging::ERROR) << context << "sent wrong NOTIFY_HAVE_OBJECTS: arg.m_current_blockchain_height=" << arg.current_blockchain_height
      << " < m_lastResponseHeight=" << context.m_lastResponseHeight << ", dropping connection";
    context.m_state = CryptoNoteConnectionContext::stateShutdown;
    return 1;
  }

  updateObservedHeight(arg.current_blockchain_height, context);

  context.m_remoteBlockchainHeight = arg.current_blockchain_height;

  size_t count = 0;
  std::vector<crypto::Hash> block_hashes;
  block_hashes.reserve(arg.blocks.size());
  std::vector<parsed_block_entry> parsed_blocks;
  parsed_blocks.reserve(arg.blocks.size());
  for (const block_complete_entry& block_entry : arg.blocks) {
    ++count;
    Block b;
    BinaryArray block_blob = asBinaryArray(block_entry.block);
    if (block_blob.size() > m_currency.maxBlockBlobSize()) {
      logger(logging::ERROR) << context << "sent wrong block: too big size " << block_blob.size() << ", dropping connection";
      context.m_state = CryptoNoteConnectionContext::stateShutdown;
      return 1;
    }
    if (!fromBinaryArray(b, block_blob)) {
      logger(logging::ERROR) << context << "sent wrong block: failed to parse and validate block: \r\n"
        << toHex(block_blob) << "\r\n dropping connection";
      context.m_state = CryptoNoteConnectionContext::stateShutdown;
      return 1;
    }

    //to avoid concurrency in core between connections, suspend connections which delivered block later then first one
    auto blockHash = get_block_hash(b);
    if (count == 2) {
      if (m_core.have_block(blockHash)) {
        context.m_state = CryptoNoteConnectionContext::stateIdle;
        context.m_neededObjects.clear();
        context.m_requestedObjects.clear();
        logger(DEBUGGING) << context << "Connection set to idle state.";
        return 1;
      }
    }

    auto req_it = context.m_requestedObjects.find(blockHash);
    if (req_it == context.m_requestedObjects.end()) {
      logger(logging::ERROR) << context << "sent wrong NOTIFY_RESPONSE_GET_OBJECTS: block with id=" << common::podToHex(blockHash)
        << " wasn't requested, dropping connection";
      context.m_state = CryptoNoteConnectionContext::stateShutdown;
      return 1;
    }
    if (b.transactionHashes.size() != block_entry.txs.size()) {
      logger(logging::ERROR) << context << "sent wrong NOTIFY_RESPONSE_GET_OBJECTS: block with id=" << common::podToHex(blockHash)
        << ", transactionHashes.size()=" << b.transactionHashes.size() << " mismatch with block_complete_entry.m_txs.size()=" << block_entry.txs.size() << ", dropping connection";
      context.m_state = CryptoNoteConnectionContext::stateShutdown;
      return 1;
    }

    context.m_requestedObjects.erase(req_it);

    block_hashes.push_back(blockHash);

    parsed_block_entry parsedBlock;
    parsedBlock.block = std::move(b);
    for (auto& tx_blob : block_entry.txs) {
      auto transactionBinary = asBinaryArray(tx_blob);
      parsedBlock.txs.push_back(transactionBinary);
    }
    parsed_blocks.push_back(parsedBlock);
  }

  if (context.m_requestedObjects.size()) {
    logger(logging::ERROR, logging::BRIGHT_RED) << context <<
      "returned not all requested objects (context.m_requestedObjects.size()="
      << context.m_requestedObjects.size() << "), dropping connection";
    context.m_state = CryptoNoteConnectionContext::stateShutdown;
    return 1;
  }

  uint32_t height;
  crypto::Hash top;
  {
    m_core.pause_mining();

    // we lock all the rest to avoid having multiple connections redo a lot
    // of the same work, and one of them doing it for nothing: subsequent
    // connections will wait until the current one's added its blocks, then
    // will add any extra it has, if any
    std::lock_guard<std::recursive_mutex> lk(m_sync_lock);

    // dismiss what another connection might already have done (likely everything)
    m_core.get_blockchain_top(height, top);
    uint64_t dismiss = 1;
    for (const auto &h : block_hashes) {
      if (top == h) {
        logger(DEBUGGING) << "Found current top block in synced blocks, dismissing "
          << dismiss << "/" << arg.blocks.size() << " blocks";
        while (dismiss--) {
          arg.blocks.erase(arg.blocks.begin());
          parsed_blocks.erase(parsed_blocks.begin());
        }
        break;
      }
      ++dismiss;
    }

    BOOST_SCOPE_EXIT_ALL(this) { m_core.update_block_template_and_resume_mining(); };

    int result = processObjects(context, parsed_blocks);
    if (result != 0) {
      return result;
    }
  }

  m_core.get_blockchain_top(height, top);
  logger(DEBUGGING, BRIGHT_GREEN) << "Local blockchain updated, new height = " << height;

  if (!m_stop && context.m_state == CryptoNoteConnectionContext::stateSynchronizing) {
    request_missing_objects(context, true);
  }

  return 1;
}

int CryptoNoteProtocolHandler::processObjects(CryptoNoteConnectionContext& context, const std::vector<parsed_block_entry>& blocks) {

  for (const parsed_block_entry& block_entry : blocks) {
    if (m_stop) {
      break;
    }

    //process transactions
    for (size_t i = 0; i < block_entry.txs.size(); ++i) {
      auto transactionBinary = block_entry.txs[i];
      crypto::Hash transactionHash = crypto::cn_fast_hash(transactionBinary.data(), transactionBinary.size());
      logger(DEBUGGING) << "transaction " << transactionHash << " came in processObjects";

      // check if tx hashes match
      if (transactionHash != block_entry.block.transactionHashes[i]) {
        logger(DEBUGGING) << context << "transaction mismatch on NOTIFY_RESPONSE_GET_OBJECTS, \r\ntx_id = "
          << common::podToHex(transactionHash) << ", dropping connection";
        context.m_state = CryptoNoteConnectionContext::stateShutdown;
        return 1;
      }

      tx_verification_context tvc = boost::value_initialized<decltype(tvc)>();
      m_core.handle_incoming_tx(transactionBinary, tvc, true);
      if (tvc.m_verification_failed) {
        logger(DEBUGGING) << context << "transaction verification failed on NOTIFY_RESPONSE_GET_OBJECTS, \r\ntx_id = "
          << common::podToHex(transactionHash) << ", dropping connection";
        context.m_state = CryptoNoteConnectionContext::stateShutdown;
        return 1;
      }
    }

    // process block
    block_verification_context bvc = boost::value_initialized<block_verification_context>();
    m_core.handle_incoming_block(block_entry.block, bvc, false, false);

    if (bvc.m_verification_failed) {
      logger(DEBUGGING) << context << "Block verification failed, dropping connection";
      context.m_state = CryptoNoteConnectionContext::stateShutdown;
      return 1;
    } else if (bvc.m_marked_as_orphaned) {
      logger(logging::INFO) << context << "Block received at sync phase was marked as orphaned, dropping connection";
      context.m_state = CryptoNoteConnectionContext::stateShutdown;
      return 1;
    } else if (bvc.m_already_exists) {
      logger(DEBUGGING) << context << "Block already exists, switching to idle state";
      context.m_state = CryptoNoteConnectionContext::stateIdle;
      context.m_neededObjects.clear();
      context.m_requestedObjects.clear();
      return 1;
    }

    m_dispatcher.yield();
  }

  return 0;

}

bool CryptoNoteProtocolHandler::on_idle()
{
  expireFallbackAttempts();
  return m_core.on_idle();
}

int CryptoNoteProtocolHandler::handle_request_chain(int command, NOTIFY_REQUEST_CHAIN::request &arg, CryptoNoteConnectionContext &context)
{
  logger(logging::TRACE) << context << "NOTIFY_REQUEST_CHAIN: m_block_ids.size()=" << arg.block_ids.size();

  if (arg.block_ids.empty())
  {
    logger(logging::ERROR, logging::BRIGHT_RED) << context << "Failed to handle NOTIFY_REQUEST_CHAIN. block_ids is empty";
    context.m_state = CryptoNoteConnectionContext::stateShutdown;
    return 1;
  }

  if (arg.block_ids.back() != m_core.getBlockIdByHeight(0))
  {
    logger(logging::ERROR) << context << "Failed to handle NOTIFY_REQUEST_CHAIN. block_ids doesn't end with genesis block ID";
    context.m_state = CryptoNoteConnectionContext::stateShutdown;
    return 1;
  }

  NOTIFY_RESPONSE_CHAIN_ENTRY::request r;
  r.m_block_ids = m_core.findBlockchainSupplement(arg.block_ids, BLOCKS_IDS_SYNCHRONIZING_DEFAULT_COUNT, r.total_height, r.start_height);

  logger(logging::TRACE) << context << "-->>NOTIFY_RESPONSE_CHAIN_ENTRY: m_start_height=" << r.start_height << ", m_total_height=" << r.total_height << ", m_block_ids.size()=" << r.m_block_ids.size();
  post_notify<NOTIFY_RESPONSE_CHAIN_ENTRY>(*m_p2p, r, context);
  return 1;
}

bool CryptoNoteProtocolHandler::request_missing_objects(CryptoNoteConnectionContext &context, bool check_having_blocks)
{
  if (context.m_neededObjects.size())
  {
    //we know objects that we need, request this objects
    NOTIFY_REQUEST_GET_OBJECTS::request req;
    size_t count = 0;
    auto it = context.m_neededObjects.begin();

    while (it != context.m_neededObjects.end() && count < BLOCKS_SYNCHRONIZING_DEFAULT_COUNT)
    {
      if (!(check_having_blocks && m_core.have_block(*it)))
      {
        req.blocks.push_back(*it);
        ++count;
        context.m_requestedObjects.insert(*it);
      }
      it = context.m_neededObjects.erase(it);
    }
    logger(logging::TRACE) << context << "-->>NOTIFY_REQUEST_GET_OBJECTS: blocks.size()=" << req.blocks.size() << ", txs.size()=" << req.txs.size();
    post_notify<NOTIFY_REQUEST_GET_OBJECTS>(*m_p2p, req, context);
  }
  else if (context.m_lastResponseHeight < context.m_remoteBlockchainHeight - 1)
  { //we have to fetch more objects ids, request blockchain entry

    NOTIFY_REQUEST_CHAIN::request r = boost::value_initialized<NOTIFY_REQUEST_CHAIN::request>();
    r.block_ids = m_core.buildSparseChain();
    logger(logging::TRACE) << context << "-->>NOTIFY_REQUEST_CHAIN: m_block_ids.size()=" << r.block_ids.size();
    post_notify<NOTIFY_REQUEST_CHAIN>(*m_p2p, r, context);
  }
  else
  {
    if (!(context.m_lastResponseHeight ==
              context.m_remoteBlockchainHeight - 1 &&
          !context.m_neededObjects.size() &&
          !context.m_requestedObjects.size()))
    {
      logger(logging::ERROR, logging::BRIGHT_RED)
          << "request_missing_blocks final condition failed!"
          << "\r\nm_last_response_height=" << context.m_lastResponseHeight
          << "\r\nm_remote_blockchain_height=" << context.m_remoteBlockchainHeight
          << "\r\nm_needed_objects.size()=" << context.m_neededObjects.size()
          << "\r\nm_requested_objects.size()=" << context.m_requestedObjects.size()
          << "\r\non connection [" << context << "]";
      return false;
    }

    requestMissingPoolTransactions(context);

    context.m_state = CryptoNoteConnectionContext::stateNormal;
    logger(logging::INFO, logging::BRIGHT_GREEN)  << context << "Synchronization complete";
    on_connection_synchronized();
  }
  return true;
}

bool CryptoNoteProtocolHandler::on_connection_synchronized()
{
  bool val_expected = false;
  if (m_synchronized.compare_exchange_strong(val_expected, true))
  {
    logger(logging::INFO) << ENDL << "********************************************************************************" << ENDL
                          << "You are now synchronized with the Conceal network." << ENDL
                          << "Please note, that the blockchain will be saved only after you quit the daemon" << ENDL
                          << "with the \"exit\" command or if you use the \"save\" command." << ENDL
                          << "Otherwise, you will possibly need to synchronize the blockchain again." << ENDL
                          << "Use \"help\" command to see the list of available commands." << ENDL
                          << "********************************************************************************";
    m_core.on_synchronized();

    uint32_t height;
    crypto::Hash hash;
    m_core.get_blockchain_top(height, hash);
    m_observerManager.notify(&ICryptoNoteProtocolObserver::blockchainSynchronized, height);
  }
  return true;
}

int CryptoNoteProtocolHandler::handle_response_chain_entry(int command, NOTIFY_RESPONSE_CHAIN_ENTRY::request &arg, CryptoNoteConnectionContext &context)
{
  logger(logging::TRACE) << context << "NOTIFY_RESPONSE_CHAIN_ENTRY: m_block_ids.size()=" << arg.m_block_ids.size()
                         << ", m_start_height=" << arg.start_height << ", m_total_height=" << arg.total_height;

  if (!arg.m_block_ids.size())
  {
    logger(logging::ERROR) << context << "sent empty m_block_ids, dropping connection";
    context.m_state = CryptoNoteConnectionContext::stateShutdown;
    return 1;
  }

  if (!m_core.have_block(arg.m_block_ids.front()))
  {
    logger(logging::ERROR)
        << context << "sent m_block_ids starting from unknown id: "
        << common::podToHex(arg.m_block_ids.front())
        << " , dropping connection";
    context.m_state = CryptoNoteConnectionContext::stateShutdown;
    return 1;
  }

  context.m_remoteBlockchainHeight = arg.total_height;
  context.m_lastResponseHeight = arg.start_height + static_cast<uint32_t>(arg.m_block_ids.size()) - 1;

  if (context.m_lastResponseHeight > context.m_remoteBlockchainHeight)
  {
    logger(logging::ERROR)
        << context
        << "sent wrong NOTIFY_RESPONSE_CHAIN_ENTRY, with \r\nm_total_height="
        << arg.total_height << "\r\nm_start_height=" << arg.start_height
        << "\r\nm_block_ids.size()=" << arg.m_block_ids.size();
    context.m_state = CryptoNoteConnectionContext::stateShutdown;
  }

  for (auto &bl_id : arg.m_block_ids)
  {
    if (!m_core.have_block(bl_id))
      context.m_neededObjects.push_back(bl_id);
  }

  request_missing_objects(context, false);
  return 1;
}

int CryptoNoteProtocolHandler::handle_notify_new_lite_block(int command, NOTIFY_NEW_LITE_BLOCK::request &arg,
                                                            CryptoNoteConnectionContext &context)
{
  logger(logging::TRACE) << context << "NOTIFY_NEW_LITE_BLOCK (hop " << arg.hop << ")";
  updateObservedHeight(arg.current_blockchain_height, context);
  context.m_remoteBlockchainHeight = arg.current_blockchain_height;
  if (context.m_state != CryptoNoteConnectionContext::stateNormal)
  {
    return 1;
  }

  if (!allowNotifyRate(context.m_connectionId, true))
  {
    return 1;
  }

  return doPushLiteBlock(std::move(arg), context, {});
}

int CryptoNoteProtocolHandler::handle_notify_missing_txs(int command, NOTIFY_MISSING_TXS::request &arg,
                                                         CryptoNoteConnectionContext &context)
{
  logger(logging::TRACE) << context << "NOTIFY_MISSING_TXS";

  if (!allowNotifyRate(context.m_connectionId, false))
  {
    return 1;
  }

  static const size_t kMaxMissingTxs = 256;
  if (arg.missing_txs.empty() || arg.missing_txs.size() > kMaxMissingTxs)
  {
    logger(logging::DEBUGGING) << context << "NOTIFY_MISSING_TXS rejected: bad missing_txs size";
    context.m_state = CryptoNoteConnectionContext::stateShutdown;
    return 1;
  }
  std::unordered_set<crypto::Hash> uniqueHashes(arg.missing_txs.begin(), arg.missing_txs.end());
  if (uniqueHashes.size() != arg.missing_txs.size())
  {
    logger(logging::DEBUGGING) << context << "NOTIFY_MISSING_TXS rejected: duplicate hashes";
    context.m_state = CryptoNoteConnectionContext::stateShutdown;
    return 1;
  }

  NOTIFY_NEW_TRANSACTIONS::request req;

  std::list<Transaction> txs;
  std::list<crypto::Hash> missedHashes;
  m_core.getTransactions(arg.missing_txs, txs, missedHashes, true);
  if (!missedHashes.empty())
  {
    logger(logging::DEBUGGING) << "Failed to Handle NOTIFY_MISSING_TXS, Unable to retrieve requested "
                                  "transactions, Dropping Connection";
    {
      std::lock_guard<std::mutex> lock(m_fallbackMutex);
      ++m_liteBlockRelayStats.liteMissingTxClose;
    }
    context.m_state = CryptoNoteConnectionContext::stateShutdown;
    return 1;
  }
  else
  {
    for (auto &tx : txs)
    {
      req.txs.push_back(asString(toBinaryArray(tx)));
    }
  }

  logger(logging::DEBUGGING) << "--> NOTIFY_RESPONSE_MISSING_TXS: "
                             << "txs.size() = " << req.txs.size();

  if (post_notify<NOTIFY_NEW_TRANSACTIONS>(*m_p2p, req, context))
  {
    logger(logging::DEBUGGING) << "NOTIFY_MISSING_TXS response sent to peer successfully";
  }
  else
  {
    logger(logging::DEBUGGING) << "Error while sending NOTIFY_MISSING_TXS response to peer";
  }

  return 1;
}

int CryptoNoteProtocolHandler::handle_request_tx_pool(int command, NOTIFY_REQUEST_TX_POOL::request &arg,
                                                      CryptoNoteConnectionContext &context)
{
  logger(logging::TRACE) << context << "NOTIFY_REQUEST_TX_POOL: txs.size() = " << arg.txs.size();

  std::vector<Transaction> addedTransactions;
  std::vector<crypto::Hash> deletedTransactions;
  m_core.getPoolChanges(arg.txs, addedTransactions, deletedTransactions);

  if (!addedTransactions.empty())
  {
    NOTIFY_NEW_TRANSACTIONS::request notification;
    for (auto &tx : addedTransactions)
    {
      notification.txs.push_back(asString(toBinaryArray(tx)));
    }

    bool ok = post_notify<NOTIFY_NEW_TRANSACTIONS>(*m_p2p, notification, context);
    if (!ok)
    {
      logger(logging::WARNING, logging::BRIGHT_YELLOW) << "Failed to post notification NOTIFY_NEW_TRANSACTIONS to " << context.m_connectionId;
    }
  }

  return 1;
}

void CryptoNoteProtocolHandler::relay_block(NOTIFY_NEW_BLOCK::request &arg)
{
  relayBlockSplit(arg, nullptr);
}

void CryptoNoteProtocolHandler::relayBlockSplit(NOTIFY_NEW_BLOCK::request &arg, const boost::uuids::uuid *excludeId)
{
  std::list<boost::uuids::uuid> liteBlockConnections;
  std::list<boost::uuids::uuid> normalBlockConnections;

  m_p2p->forEachConnection([&liteBlockConnections, &normalBlockConnections, excludeId](
                               const CryptoNoteConnectionContext &ctx, uint64_t peerId) {
    (void)peerId;
    if (excludeId != nullptr && ctx.m_connectionId == *excludeId)
    {
      return;
    }
    if (ctx.version >= P2P_LITE_BLOCKS_PROPOGATION_VERSION)
    {
      liteBlockConnections.push_back(ctx.m_connectionId);
    }
    else
    {
      normalBlockConnections.push_back(ctx.m_connectionId);
    }
  });

  if (!liteBlockConnections.empty())
  {
    NOTIFY_NEW_LITE_BLOCK::request liteArg;
    liteArg.current_blockchain_height = arg.current_blockchain_height;
    liteArg.block = arg.b.block;
    liteArg.hop = arg.hop;
    auto liteBuf = LevinProtocol::encode(liteArg);
    logger(logging::DEBUGGING) << "NOTIFY_NEW_LITE_BLOCK - MSG_SIZE = " << liteBuf.size();
    m_p2p->externalRelayNotifyToList(NOTIFY_NEW_LITE_BLOCK::ID, liteBuf, liteBlockConnections);
  }

  if (!normalBlockConnections.empty())
  {
    auto fullBuf = LevinProtocol::encode(arg);
    logger(logging::DEBUGGING) << "NOTIFY_NEW_BLOCK - MSG_SIZE = " << fullBuf.size();
    m_p2p->externalRelayNotifyToList(NOTIFY_NEW_BLOCK::ID, fullBuf, normalBlockConnections);
  }
}

void CryptoNoteProtocolHandler::relay_transactions(NOTIFY_NEW_TRANSACTIONS::request &arg)
{
  auto buf = LevinProtocol::encode(arg);
  m_p2p->externalRelayNotifyToAll(NOTIFY_NEW_TRANSACTIONS::ID, buf, nullptr);
}

void CryptoNoteProtocolHandler::requestMissingPoolTransactions(const CryptoNoteConnectionContext &context)
{
  if (context.version < cn::P2P_VERSION_1)
  {
    return;
  }

  auto poolTxs = m_core.getPoolTransactions();

  NOTIFY_REQUEST_TX_POOL::request notification;
  for (auto &tx : poolTxs)
  {
    notification.txs.emplace_back(getObjectHash(tx));
  }

  bool ok = post_notify<NOTIFY_REQUEST_TX_POOL>(*m_p2p, notification, context);
  if (!ok)
  {
    logger(logging::WARNING, logging::BRIGHT_YELLOW) << "Failed to post notification NOTIFY_REQUEST_TX_POOL to " << context.m_connectionId;
  }
}

void CryptoNoteProtocolHandler::updateObservedHeight(uint32_t peerHeight, const CryptoNoteConnectionContext &context)
{
  bool updated = false;
  {
    std::lock_guard<std::mutex> lock(m_observedHeightMutex);

    uint32_t height = m_observedHeight;
    if (peerHeight > context.m_remoteBlockchainHeight)
    {
      m_observedHeight = std::max(m_observedHeight, peerHeight);
      if (m_observedHeight != height)
      {
        updated = true;
      }
    }
    else if (peerHeight != context.m_remoteBlockchainHeight && context.m_remoteBlockchainHeight == m_observedHeight)
    {
      //the client switched to alternative chain and had maximum observed height. need to recalculate max height
      recalculateMaxObservedHeight(context);
      if (m_observedHeight != height)
      {
        updated = true;
      }
    }
  }

  if (updated)
  {
    logger(TRACE) << "Observed height updated: " << m_observedHeight;
    m_observerManager.notify(&ICryptoNoteProtocolObserver::lastKnownBlockHeightUpdated, m_observedHeight);
  }
}

void CryptoNoteProtocolHandler::recalculateMaxObservedHeight(const CryptoNoteConnectionContext &context)
{
  //should be locked outside
  uint32_t peerHeight = 0;
  m_p2p->forEachConnection([&peerHeight, &context](const CryptoNoteConnectionContext &ctx, PeerIdType peerId) {
    if (ctx.m_connectionId != context.m_connectionId)
    {
      peerHeight = std::max(peerHeight, ctx.m_remoteBlockchainHeight);
    }
  });

  uint32_t localHeight = 0;
  crypto::Hash ignore;
  m_core.get_blockchain_top(localHeight, ignore);
  m_observedHeight = std::max(peerHeight, localHeight + 1);
  if (context.m_state == CryptoNoteConnectionContext::stateNormal)
  {
    m_observedHeight = localHeight;
  }
}

uint32_t CryptoNoteProtocolHandler::getObservedHeight() const
{
  std::lock_guard<std::mutex> lock(m_observedHeightMutex);
  return m_observedHeight;
};

bool CryptoNoteProtocolHandler::addObserver(ICryptoNoteProtocolObserver *observer)
{
  return m_observerManager.add(observer);
}

bool CryptoNoteProtocolHandler::removeObserver(ICryptoNoteProtocolObserver *observer)
{
  return m_observerManager.remove(observer);
}

int CryptoNoteProtocolHandler::doPushLiteBlock(NOTIFY_NEW_LITE_BLOCK::request arg, CryptoNoteConnectionContext &context,
                                               std::vector<BinaryArray> missingTxs)
{
  Block b;
  if (!fromBinaryArray(b, asBinaryArray(arg.block)))
  {
    logger(logging::WARNING) << context << "Deserialization of Block Template failed, dropping connection";
    context.m_state = CryptoNoteConnectionContext::stateShutdown;
    return 1;
  }

  const crypto::Hash blockHash = get_block_hash(b);
  recordBlockAnnouncer(blockHash, context.m_connectionId);

  if (m_core.have_block(blockHash))
  {
    if (context.m_pendingLiteBlock && context.m_pendingLiteBlock->expectedBlockHash != blockHash)
    {
      retireInflight(context.m_pendingLiteBlock->expectedBlockHash);
    }
    context.m_pendingLiteBlock = boost::none;
    noteBlockAccepted(blockHash);
    return 1;
  }

  if (context.m_pendingLiteBlock && context.m_pendingLiteBlock->expectedBlockHash != blockHash)
  {
    if (!missingTxs.empty())
    {
      const boost::uuids::uuid sender = context.m_pendingLiteBlock->liteSenderId;
      context.m_pendingLiteBlock = boost::none;
      {
        std::lock_guard<std::mutex> lock(m_fallbackMutex);
        m_inflightBlockRequests.erase(blockHash);
      }
      logger(logging::DEBUGGING) << context << "Rebuilt lite block hash differs, requesting the full block elsewhere";
      startFullBlockFallback(blockHash, sender);
      return 1;
    }
    const crypto::Hash staleHash = context.m_pendingLiteBlock->expectedBlockHash;
    retireInflight(staleHash);
    context.m_pendingLiteBlock = boost::none;
    logger(logging::DEBUGGING) << context << "Lite block superseded, dropping the previous missing-tx request";
  }

  std::unordered_map<crypto::Hash, BinaryArray> providedTxs;
  providedTxs.reserve(missingTxs.size());
  for (const auto &missingTx : missingTxs)
  {
    providedTxs[getBinaryArrayHash(missingTx)] = missingTx;
  }

  if (context.m_pendingLiteBlock && missingTxs.empty() && context.m_pendingLiteBlock->expectedBlockHash == blockHash)
  {
    return 1;
  }

  if (context.m_pendingLiteBlock && !missingTxs.empty())
  {
    for (const auto &requestedTxHash : context.m_pendingLiteBlock->missed_transactions)
    {
      if (providedTxs.find(requestedTxHash) == providedTxs.end())
      {
        const crypto::Hash expected = context.m_pendingLiteBlock->expectedBlockHash;
        const boost::uuids::uuid sender = context.m_connectionId;
        context.m_pendingLiteBlock = boost::none;
        {
          std::lock_guard<std::mutex> lock(m_fallbackMutex);
          m_inflightBlockRequests.erase(expected);
        }
        logger(logging::DEBUGGING) << context << "Peer didn't provide every missing transaction, dropping connection";
        context.m_state = CryptoNoteConnectionContext::stateShutdown;
        startFullBlockFallback(expected, sender);
        return 1;
      }
    }
  }

  std::vector<BinaryArray> haveTxs;
  std::vector<crypto::Hash> needTxs;
  for (const auto &transactionHash : b.transactionHashes)
  {
    std::unordered_map<crypto::Hash, BinaryArray>::iterator provided = providedTxs.find(transactionHash);
    if (provided != providedTxs.end())
    {
      haveTxs.push_back(provided->second);
    }
    else
    {
      Transaction tx;
      if (m_core.getTransaction(transactionHash, tx, true))
      {
        haveTxs.push_back(toBinaryArray(tx));
      }
      else
      {
        needTxs.push_back(transactionHash);
      }
    }
  }

  if (!needTxs.empty())
  {
    if (context.m_pendingLiteBlock)
    {
      const crypto::Hash expected = context.m_pendingLiteBlock->expectedBlockHash;
      const boost::uuids::uuid sender = context.m_connectionId;
      context.m_pendingLiteBlock = boost::none;
      retireInflight(expected);
      context.m_state = CryptoNoteConnectionContext::stateShutdown;
      startFullBlockFallback(expected, sender);
      return 1;
    }

    if (!m_liteBlockFallbackEnabled)
    {
      std::lock_guard<std::mutex> lock(m_fallbackMutex);
      ++m_liteBlockRelayStats.fallbackDisabledByFlag;
      return 1;
    }
    if (needTxs.size() > kMaxMissingTxsPerRequest)
    {
      logger(logging::DEBUGGING) << context << "Lite block asks for too many transactions";
      return 1;
    }

    NOTIFY_MISSING_TXS::request req;
    req.current_blockchain_height = arg.current_blockchain_height;
    req.blockHash = blockHash;
    req.missing_txs = needTxs;

    bool alreadyWaiting = false;
    std::chrono::steady_clock::time_point sentAt;
    {
      std::lock_guard<std::mutex> lock(m_fallbackMutex);
      if (m_inflightBlockRequests.find(blockHash) != m_inflightBlockRequests.end() || m_inflightBlockRequests.size() >= kMaxConcurrentFallbacks)
      {
        alreadyWaiting = true;
      }
      else
      {
        sentAt = fallbackNowUnlocked();
        InflightBlockRequest inflight;
        inflight.kind = fallbackMissingTx;
        inflight.peerId = context.m_connectionId;
        inflight.generation = ++m_nextFallbackGeneration;
        inflight.sentAt = sentAt;
        inflight.missingTxAttempts = 1;
        inflight.fullBlockAttempts = 0;
        inflight.triedPeers.push_back(context.m_connectionId);
        m_inflightBlockRequests[blockHash] = inflight;
        AttemptMemory &memory = m_attemptMemory[blockHash];
        memory.missingTxAttempts = 1;
        memory.fullBlockAttempts = 0;
        memory.triedPeers.push_back(context.m_connectionId);
      }
    }
    if (alreadyWaiting)
    {
      return 1;
    }

    PendingLiteBlock pending;
    pending.request = arg;
    pending.missed_transactions.insert(req.missing_txs.begin(), req.missing_txs.end());
    pending.expectedBlockHash = blockHash;
    pending.startedAt = sentAt;
    pending.liteSenderId = context.m_connectionId;
    context.m_pendingLiteBlock = pending;

    if (!post_notify<NOTIFY_MISSING_TXS>(*m_p2p, req, context))
    {
      context.m_pendingLiteBlock = boost::none;
      {
        std::lock_guard<std::mutex> lock(m_fallbackMutex);
        m_inflightBlockRequests.erase(blockHash);
      }
      context.m_state = CryptoNoteConnectionContext::stateShutdown;
      startFullBlockFallback(blockHash, context.m_connectionId);
    }
    return 1;
  }

  for (size_t i = 0; i < haveTxs.size(); ++i)
  {
    if (getBinaryArrayHash(haveTxs[i]) != b.transactionHashes[i])
    {
      const boost::uuids::uuid sender = context.m_connectionId;
      context.m_pendingLiteBlock = boost::none;
      {
        std::lock_guard<std::mutex> lock(m_fallbackMutex);
        m_inflightBlockRequests.erase(blockHash);
      }
      startFullBlockFallback(blockHash, sender);
      return 1;
    }
  }

  bool countMissingTxSuccess = false;
  context.m_pendingLiteBlock = boost::none;
  {
    std::lock_guard<std::mutex> lock(m_fallbackMutex);
    std::unordered_map<crypto::Hash, InflightBlockRequest, boost::hash<crypto::Hash>>::iterator inflight = m_inflightBlockRequests.find(blockHash);
    if (inflight != m_inflightBlockRequests.end() && inflight->second.kind == fallbackMissingTx)
    {
      countMissingTxSuccess = true;
    }
    m_inflightBlockRequests.erase(blockHash);
  }

  for (const auto &transactionBinary : haveTxs)
  {
    cn::tx_verification_context tvc = boost::value_initialized<decltype(tvc)>();
    m_core.handle_incoming_tx(transactionBinary, tvc, true);
    if (tvc.m_verification_failed)
    {
      logger(logging::INFO) << context << "Lite block verification failed: transaction verification failed, dropping connection";
      m_p2p->dropConnection(context, true);
      return 1;
    }
  }

  block_verification_context bvc = boost::value_initialized<block_verification_context>();
  m_core.handle_incoming_block_blob(asBinaryArray(arg.block), bvc, true, false);
  if (bvc.m_verification_failed)
  {
    logger(logging::DEBUGGING) << context << "Lite block verification failed, dropping connection";
    m_p2p->dropConnection(context, false);
    return 1;
  }
  if (bvc.m_added_to_main_chain)
  {
    ++arg.hop;
    NOTIFY_NEW_BLOCK::request full;
    full.current_blockchain_height = arg.current_blockchain_height;
    full.hop = arg.hop;
    full.b.block = arg.block;
    full.b.txs.reserve(haveTxs.size());
    for (const auto &txBlob : haveTxs)
    {
      full.b.txs.push_back(asString(txBlob));
    }
    if (countMissingTxSuccess)
    {
      std::lock_guard<std::mutex> lock(m_fallbackMutex);
      ++m_liteBlockRelayStats.missingTxFallbackSuccess;
    }
    noteBlockAccepted(blockHash);
    relayBlockSplit(full, &context.m_connectionId);
    if (bvc.m_switched_to_alt_chain)
    {
      requestMissingPoolTransactions(context);
    }
  }
  else if (bvc.m_marked_as_orphaned)
  {
    retireInflight(blockHash);
    context.m_state = CryptoNoteConnectionContext::stateSynchronizing;
    NOTIFY_REQUEST_CHAIN::request r = boost::value_initialized<NOTIFY_REQUEST_CHAIN::request>();
    r.block_ids = m_core.buildSparseChain();
    logger(logging::TRACE) << context << "-->>NOTIFY_REQUEST_CHAIN: m_block_ids.size()=" << r.block_ids.size();
    post_notify<NOTIFY_REQUEST_CHAIN>(*m_p2p, r, context);
  }
  else if (bvc.m_already_exists)
  {
    if (countMissingTxSuccess)
    {
      std::lock_guard<std::mutex> lock(m_fallbackMutex);
      ++m_liteBlockRelayStats.missingTxFallbackSuccess;
    }
    noteBlockAccepted(blockHash);
  }

  return 1;
}

void CryptoNoteProtocolHandler::setLiteBlockFallbackEnabled(bool enabled)
{
  m_liteBlockFallbackEnabled = enabled;
  if (enabled)
  {
    return;
  }
  std::vector<crypto::Hash> pendingHashes;
  {
    std::lock_guard<std::mutex> lock(m_fallbackMutex);
    for (std::unordered_map<crypto::Hash, InflightBlockRequest, boost::hash<crypto::Hash>>::iterator it = m_inflightBlockRequests.begin();
         it != m_inflightBlockRequests.end(); ++it)
    {
      pendingHashes.push_back(it->first);
    }
    m_inflightBlockRequests.clear();
  }
  for (size_t i = 0; i < pendingHashes.size(); ++i)
  {
    clearPendingLiteForHash(pendingHashes[i]);
  }
}

CryptoNoteProtocolHandler::LiteBlockRelayStats CryptoNoteProtocolHandler::liteBlockRelayStats() const
{
  std::lock_guard<std::mutex> lock(m_fallbackMutex);
  return m_liteBlockRelayStats;
}

void CryptoNoteProtocolHandler::setLiteBlockFallbackNowForTest(std::chrono::steady_clock::time_point now)
{
  std::lock_guard<std::mutex> lock(m_fallbackMutex);
  m_fallbackNowOverride = now;
}

size_t CryptoNoteProtocolHandler::inflightFallbackCount() const
{
  std::lock_guard<std::mutex> lock(m_fallbackMutex);
  return m_inflightBlockRequests.size();
}

bool CryptoNoteProtocolHandler::inflightFallbackTargets(const crypto::Hash &blockHash, const boost::uuids::uuid &peerId) const
{
  std::lock_guard<std::mutex> lock(m_fallbackMutex);
  std::unordered_map<crypto::Hash, InflightBlockRequest, boost::hash<crypto::Hash>>::const_iterator it = m_inflightBlockRequests.find(blockHash);
  return it != m_inflightBlockRequests.end() && it->second.peerId == peerId;
}

std::chrono::steady_clock::time_point CryptoNoteProtocolHandler::fallbackNowUnlocked() const
{
  if (m_fallbackNowOverride)
  {
    return *m_fallbackNowOverride;
  }
  return std::chrono::steady_clock::now();
}

size_t CryptoNoteProtocolHandler::inflightCountUnlocked() const
{
  return m_inflightBlockRequests.size();
}

void CryptoNoteProtocolHandler::recordBlockAnnouncer(const crypto::Hash &blockHash, const boost::uuids::uuid &connectionId)
{
  std::lock_guard<std::mutex> lock(m_fallbackMutex);
  const std::chrono::steady_clock::time_point now = fallbackNowUnlocked();
  for (std::unordered_map<crypto::Hash, AnnouncerSet, boost::hash<crypto::Hash>>::iterator it = m_blockAnnouncers.begin(); it != m_blockAnnouncers.end();)
  {
    const int age = static_cast<int>(std::chrono::duration_cast<std::chrono::seconds>(now - it->second.firstSeen).count());
    if (age > kAnnouncerTtlSeconds)
    {
      it = m_blockAnnouncers.erase(it);
    }
    else
    {
      ++it;
    }
  }

  std::unordered_map<crypto::Hash, AnnouncerSet, boost::hash<crypto::Hash>>::iterator found = m_blockAnnouncers.find(blockHash);
  if (found == m_blockAnnouncers.end())
  {
    if (m_blockAnnouncers.size() >= kMaxAnnouncedHashes)
    {
      std::unordered_map<crypto::Hash, AnnouncerSet, boost::hash<crypto::Hash>>::iterator oldest = m_blockAnnouncers.begin();
      for (std::unordered_map<crypto::Hash, AnnouncerSet, boost::hash<crypto::Hash>>::iterator it = m_blockAnnouncers.begin(); it != m_blockAnnouncers.end(); ++it)
      {
        if (it->second.firstSeen < oldest->second.firstSeen)
        {
          oldest = it;
        }
      }
      m_blockAnnouncers.erase(oldest);
    }
    AnnouncerSet created;
    created.firstSeen = now;
    created.peers.push_back(connectionId);
    m_blockAnnouncers.insert(std::make_pair(blockHash, created));
    return;
  }
  if (std::find(found->second.peers.begin(), found->second.peers.end(), connectionId) != found->second.peers.end())
  {
    return;
  }
  if (found->second.peers.size() >= kMaxAnnouncersPerHash)
  {
    return;
  }
  found->second.peers.push_back(connectionId);
}

void CryptoNoteProtocolHandler::noteBlockAccepted(const crypto::Hash &blockHash)
{
  {
    std::lock_guard<std::mutex> lock(m_fallbackMutex);
    std::unordered_map<crypto::Hash, InflightBlockRequest, boost::hash<crypto::Hash>>::iterator inflight = m_inflightBlockRequests.find(blockHash);
    if (inflight != m_inflightBlockRequests.end())
    {
      if (inflight->second.kind == fallbackFullBlock)
      {
        ++m_liteBlockRelayStats.fullBlockFallbackSuccess;
      }
      else if (inflight->second.kind == fallbackMissingTx)
      {
        ++m_liteBlockRelayStats.missingTxFallbackSuccess;
      }
    }
    m_inflightBlockRequests.erase(blockHash);
    m_attemptMemory.erase(blockHash);
    m_blockAnnouncers.erase(blockHash);
  }
  clearPendingLiteForHash(blockHash);
}

void CryptoNoteProtocolHandler::clearPendingLiteForHash(const crypto::Hash &blockHash)
{
  m_p2p->forEachConnection([&blockHash](CryptoNoteConnectionContext &ctx, PeerIdType) {
    if (ctx.m_pendingLiteBlock && ctx.m_pendingLiteBlock->expectedBlockHash == blockHash)
    {
      ctx.m_pendingLiteBlock = boost::none;
    }
  });
}

void CryptoNoteProtocolHandler::retireInflight(const crypto::Hash &blockHash)
{
  std::lock_guard<std::mutex> lock(m_fallbackMutex);
  m_inflightBlockRequests.erase(blockHash);
}

void CryptoNoteProtocolHandler::startFullBlockFallback(const crypto::Hash &blockHash, const boost::uuids::uuid &excludeSender)
{
  if (!m_liteBlockFallbackEnabled)
  {
    std::lock_guard<std::mutex> lock(m_fallbackMutex);
    ++m_liteBlockRelayStats.fallbackDisabledByFlag;
    return;
  }
  if (m_core.have_block(blockHash))
  {
    noteBlockAccepted(blockHash);
    return;
  }

  boost::uuids::uuid target = boost::value_initialized<boost::uuids::uuid>();
  bool found = false;
  {
    std::lock_guard<std::mutex> lock(m_fallbackMutex);
    if (m_inflightBlockRequests.find(blockHash) != m_inflightBlockRequests.end())
    {
      return;
    }
    AttemptMemory &memory = m_attemptMemory[blockHash];
    if (std::find(memory.triedPeers.begin(), memory.triedPeers.end(), excludeSender) == memory.triedPeers.end())
    {
      memory.triedPeers.push_back(excludeSender);
    }
    if (memory.fullBlockAttempts >= kMaxFullBlockAttempts)
    {
      return;
    }
    if (m_inflightBlockRequests.size() >= kMaxConcurrentFallbacks)
    {
      return;
    }
    std::unordered_map<crypto::Hash, AnnouncerSet, boost::hash<crypto::Hash>>::iterator announced = m_blockAnnouncers.find(blockHash);
    if (announced == m_blockAnnouncers.end())
    {
      return;
    }
    m_p2p->forEachConnection([&](CryptoNoteConnectionContext &ctx, PeerIdType) {
      if (found)
      {
        return;
      }
      if (ctx.m_state != CryptoNoteConnectionContext::stateNormal)
      {
        return;
      }
      if (!ctx.m_requestedObjects.empty())
      {
        return;
      }
      if (std::find(memory.triedPeers.begin(), memory.triedPeers.end(), ctx.m_connectionId) != memory.triedPeers.end())
      {
        return;
      }
      if (std::find(announced->second.peers.begin(), announced->second.peers.end(), ctx.m_connectionId) == announced->second.peers.end())
      {
        return;
      }
      target = ctx.m_connectionId;
      found = true;
    });
    if (!found)
    {
      return;
    }
    memory.triedPeers.push_back(target);
    ++memory.fullBlockAttempts;
    InflightBlockRequest inflight;
    inflight.kind = fallbackFullBlock;
    inflight.peerId = target;
    inflight.generation = ++m_nextFallbackGeneration;
    inflight.sentAt = fallbackNowUnlocked();
    inflight.missingTxAttempts = memory.missingTxAttempts;
    inflight.fullBlockAttempts = memory.fullBlockAttempts;
    inflight.triedPeers = memory.triedPeers;
    m_inflightBlockRequests[blockHash] = inflight;
    ++m_liteBlockRelayStats.fullBlockFallbackStart;
  }

  NOTIFY_REQUEST_GET_OBJECTS::request request;
  request.blocks.push_back(blockHash);
  m_p2p->forEachConnection([&](CryptoNoteConnectionContext &ctx, PeerIdType) {
    if (ctx.m_connectionId == target)
    {
      post_notify<NOTIFY_REQUEST_GET_OBJECTS>(*m_p2p, request, ctx);
    }
  });
}

void CryptoNoteProtocolHandler::expireFallbackAttempts()
{
  struct ExpiredAttempt
  {
    crypto::Hash blockHash;
    boost::uuids::uuid peerId;
    FallbackKind kind;
  };
  std::vector<ExpiredAttempt> expired;
  {
    std::lock_guard<std::mutex> lock(m_fallbackMutex);
    const std::chrono::steady_clock::time_point now = fallbackNowUnlocked();
    for (std::unordered_map<crypto::Hash, InflightBlockRequest, boost::hash<crypto::Hash>>::iterator it = m_inflightBlockRequests.begin();
         it != m_inflightBlockRequests.end();)
    {
      const int age = static_cast<int>(std::chrono::duration_cast<std::chrono::seconds>(now - it->second.sentAt).count());
      if (age >= kFallbackTimeoutSeconds)
      {
        ExpiredAttempt item;
        item.blockHash = it->first;
        item.peerId = it->second.peerId;
        item.kind = it->second.kind;
        expired.push_back(item);
        if (it->second.kind == fallbackMissingTx)
        {
          ++m_liteBlockRelayStats.missingTxFallbackTimeout;
        }
        else if (it->second.kind == fallbackFullBlock)
        {
          ++m_liteBlockRelayStats.fullBlockFallbackTimeout;
        }
        it = m_inflightBlockRequests.erase(it);
      }
      else
      {
        ++it;
      }
    }
  }
  for (size_t i = 0; i < expired.size(); ++i)
  {
    if (expired[i].kind == fallbackMissingTx)
    {
      m_p2p->forEachConnection([&](CryptoNoteConnectionContext &ctx, PeerIdType) {
        if (ctx.m_connectionId == expired[i].peerId)
        {
          ctx.m_pendingLiteBlock = boost::none;
          ctx.m_state = CryptoNoteConnectionContext::stateShutdown;
        }
      });
    }
    startFullBlockFallback(expired[i].blockHash, expired[i].peerId);
  }
}

bool CryptoNoteProtocolHandler::allowNotifyRate(const boost::uuids::uuid &connectionId, bool liteBlock)
{
  std::lock_guard<std::mutex> lock(m_fallbackMutex);
  const std::chrono::steady_clock::time_point now = fallbackNowUnlocked();
  PeerRateWindow &window = m_peerRates[connectionId];
  std::vector<std::chrono::steady_clock::time_point> &times = liteBlock ? window.liteBlockTimes : window.missingTxTimes;
  const size_t limit = liteBlock ? kMaxLiteBlocksPerWindow : kMaxMissingTxNotifiesPerWindow;
  times.erase(std::remove_if(times.begin(), times.end(), [&](const std::chrono::steady_clock::time_point &stamp) {
                return std::chrono::duration_cast<std::chrono::seconds>(now - stamp).count() >= kRateWindowSeconds;
              }),
              times.end());
  if (times.size() >= limit)
  {
    ++m_liteBlockRelayStats.rateLimitHit;
    return false;
  }
  times.push_back(now);
  return true;
}

bool CryptoNoteProtocolHandler::tryHandleFallbackGetObjects(NOTIFY_RESPONSE_GET_OBJECTS::request &arg, CryptoNoteConnectionContext &context)
{
  crypto::Hash expected = NULL_HASH;
  bool matched = false;
  {
    std::lock_guard<std::mutex> lock(m_fallbackMutex);
    for (std::unordered_map<crypto::Hash, InflightBlockRequest, boost::hash<crypto::Hash>>::iterator it = m_inflightBlockRequests.begin();
         it != m_inflightBlockRequests.end(); ++it)
    {
      if (it->second.kind == fallbackFullBlock && it->second.peerId == context.m_connectionId)
      {
        expected = it->first;
        matched = true;
        break;
      }
    }
  }
  if (!matched)
  {
    return false;
  }

  // Only claim the response when it matches the one-block fallback shape.
  // Otherwise leave the message for the sync path; the 20 s expiry is the backstop.
  if (arg.blocks.size() != 1)
  {
    return false;
  }
  for (size_t i = 0; i < arg.missed_ids.size(); ++i)
  {
    if (arg.missed_ids[i] == expected)
    {
      return false;
    }
  }
  Block parsed;
  if (!fromBinaryArray(parsed, asBinaryArray(arg.blocks[0].block)))
  {
    return false;
  }
  if (get_block_hash(parsed) != expected)
  {
    return false;
  }
  if (parsed.transactionHashes.size() != arg.blocks[0].txs.size())
  {
    return false;
  }

  acceptFullBlockEntry(arg.blocks[0], context, expected);
  return true;
}

void CryptoNoteProtocolHandler::acceptFullBlockEntry(const block_complete_entry &entry, CryptoNoteConnectionContext &context, const crypto::Hash &expectedHash)
{
  if (m_core.have_block(expectedHash))
  {
    noteBlockAccepted(expectedHash);
    return;
  }

  for (size_t i = 0; i < entry.txs.size(); ++i)
  {
    tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
    m_core.handle_incoming_tx(asBinaryArray(entry.txs[i]), tvc, true);
    if (tvc.m_verification_failed)
    {
      retireInflight(expectedHash);
      m_p2p->dropConnection(context, false);
      return;
    }
  }

  block_verification_context bvc = boost::value_initialized<block_verification_context>();
  m_core.handle_incoming_block_blob(asBinaryArray(entry.block), bvc, true, false);
  if (bvc.m_verification_failed)
  {
    retireInflight(expectedHash);
    m_p2p->dropConnection(context, false);
    return;
  }
  if (bvc.m_marked_as_orphaned)
  {
    retireInflight(expectedHash);
    context.m_state = CryptoNoteConnectionContext::stateSynchronizing;
    NOTIFY_REQUEST_CHAIN::request chainRequest = boost::value_initialized<NOTIFY_REQUEST_CHAIN::request>();
    chainRequest.block_ids = m_core.buildSparseChain();
    post_notify<NOTIFY_REQUEST_CHAIN>(*m_p2p, chainRequest, context);
    return;
  }

  noteBlockAccepted(expectedHash);
  if (bvc.m_added_to_main_chain)
  {
    NOTIFY_NEW_BLOCK::request relay;
    relay.b = entry;
    relay.current_blockchain_height = context.m_remoteBlockchainHeight;
    relay.hop = 1;
    relayBlockSplit(relay, &context.m_connectionId);
  }
}

}; // namespace cn

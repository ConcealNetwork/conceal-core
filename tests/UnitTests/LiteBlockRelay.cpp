// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <chrono>
#include <unordered_map>
#include <vector>

#include <boost/functional/hash.hpp>
#include <boost/utility/value_init.hpp>

#include "Common/StringTools.h"

#include <boost/uuid/uuid_generators.hpp>
#include <gtest/gtest.h>

#include "CryptoNoteConfig.h"
#include "CryptoNoteCore/CryptoNoteFormatUtils.h"
#include "CryptoNoteCore/CryptoNoteTools.h"
#include "CryptoNoteCore/VerificationContext.h"
#include "CryptoNoteProtocol/CryptoNoteProtocolHandler.h"
#include "Logging/ConsoleLogger.h"
#include "P2p/LevinProtocol.h"
#include "System/Dispatcher.h"
#include "ICoreStub.h"

namespace {

static_assert(cn::P2P_CURRENT_VERSION == 3, "Slice 2.92 advertises P2P version 3 for lite-block relay");

class RelayCore : public ICoreStub {
public:
  enum BlockResult { Add, Already, Orphan, Fail, Ignore };

  BlockResult blockResult;
  bool known;
  std::unordered_map<crypto::Hash, cn::Transaction, boost::hash<crypto::Hash>> knownTxs;
  int looseTxCount;

  RelayCore() : ICoreStub(), blockResult(Add), known(false), looseTxCount(0) {}

  bool have_block(const crypto::Hash &id) override { return known; }

  bool getTransaction(const crypto::Hash &id, cn::Transaction &tx, bool checkTxPool) override {
    (void)checkTxPool;
    std::unordered_map<crypto::Hash, cn::Transaction, boost::hash<crypto::Hash>>::iterator it = knownTxs.find(id);
    if (it == knownTxs.end()) {
      return false;
    }
    tx = it->second;
    return true;
  }

  void getTransactions(const std::vector<crypto::Hash> &ids, std::list<cn::Transaction> &txs, std::list<crypto::Hash> &missed, bool checkTxPool) override {
    (void)checkTxPool;
    for (size_t i = 0; i < ids.size(); ++i) {
      std::unordered_map<crypto::Hash, cn::Transaction, boost::hash<crypto::Hash>>::iterator it = knownTxs.find(ids[i]);
      if (it == knownTxs.end()) {
        missed.push_back(ids[i]);
      } else {
        txs.push_back(it->second);
      }
    }
  }

  bool handle_incoming_tx(const cn::BinaryArray &txBlob, cn::tx_verification_context &tvc, bool keptByBlock) override {
    (void)txBlob;
    (void)keptByBlock;
    tvc.m_verification_failed = false;
    tvc.m_should_be_relayed = true;
    ++looseTxCount;
    return true;
  }

  bool handle_incoming_block_blob(const cn::BinaryArray &blockBlob, cn::block_verification_context &bvc, bool controlMiner, bool relayBlock) override {
    (void)blockBlob;
    (void)controlMiner;
    (void)relayBlock;
    bvc.m_added_to_main_chain = blockResult == Add;
    bvc.m_already_exists = blockResult == Already;
    bvc.m_marked_as_orphaned = blockResult == Orphan;
    bvc.m_verification_failed = blockResult == Fail;
    if (blockResult == Add) {
      known = true;
    }
    return true;
  }

  bool handle_incoming_block(const cn::Block &block, cn::block_verification_context &bvc, bool controlMiner, bool relayBlock) override {
    (void)block;
    return handle_incoming_block_blob(cn::BinaryArray(), bvc, controlMiner, relayBlock);
  }
};

struct SentNotify {
  int command;
  boost::uuids::uuid peer;
  cn::BinaryArray payload;
};

class RecordingEndpoint : public cn::IP2pEndpoint {
public:
  std::vector<cn::CryptoNoteConnectionContext *> peers;
  std::vector<SentNotify> sent;
  bool lastDropFail;

  RecordingEndpoint() : lastDropFail(false) {}

  void relayNotifyToAll(int command, const cn::BinaryArray &data, const cn::net_connection_id *exclude) override { (void)command; (void)data; (void)exclude; }
  bool invokeNotifyToPeer(int command, const cn::BinaryArray &req, const cn::CryptoNoteConnectionContext &context) override {
    SentNotify item;
    item.command = command;
    item.peer = context.m_connectionId;
    item.payload = req;
    sent.push_back(item);
    return true;
  }
  uint64_t getConnectionsCount() override { return peers.size(); }
  void forEachConnection(const std::function<void(cn::CryptoNoteConnectionContext &, cn::PeerIdType)> &f) override {
    for (size_t i = 0; i < peers.size(); ++i) {
      f(*peers[i], static_cast<cn::PeerIdType>(i + 1));
    }
  }
  void dropConnection(cn::CryptoNoteConnectionContext &context, bool addFail) override {
    lastDropFail = addFail;
    context.m_state = cn::CryptoNoteConnectionContext::stateShutdown;
  }
  void externalRelayNotifyToAll(int command, const cn::BinaryArray &data, const cn::net_connection_id *exclude) override {
    (void)exclude;
    for (size_t i = 0; i < peers.size(); ++i) {
      SentNotify item;
      item.command = command;
      item.peer = peers[i]->m_connectionId;
      item.payload = data;
      sent.push_back(item);
    }
  }
  void externalRelayNotifyToList(int command, const cn::BinaryArray &data, const std::list<boost::uuids::uuid> &relayList) override {
    for (size_t i = 0; i < peers.size(); ++i) {
      if (std::find(relayList.begin(), relayList.end(), peers[i]->m_connectionId) == relayList.end()) {
        continue;
      }
      SentNotify item;
      item.command = command;
      item.peer = peers[i]->m_connectionId;
      item.payload = data;
      sent.push_back(item);
    }
  }

  int count(int command, const boost::uuids::uuid &peer) const {
    int n = 0;
    for (size_t i = 0; i < sent.size(); ++i) {
      if (sent[i].command == command && sent[i].peer == peer) {
        ++n;
      }
    }
    return n;
  }

  int countCommand(int command) const {
    int n = 0;
    for (size_t i = 0; i < sent.size(); ++i) {
      if (sent[i].command == command) {
        ++n;
      }
    }
    return n;
  }
};

cn::CryptoNoteConnectionContext makePeer(uint8_t version) {
  cn::CryptoNoteConnectionContext ctx;
  ctx.version = version;
  ctx.m_state = cn::CryptoNoteConnectionContext::stateNormal;
  ctx.m_connectionId = boost::uuids::random_generator()();
  ctx.m_remoteBlockchainHeight = 10;
  return ctx;
}

struct SampleBlock {
  cn::Block block;
  cn::BinaryArray blockBlob;
  cn::Transaction tx;
  cn::BinaryArray txBlob;
  crypto::Hash txHash;
  crypto::Hash blockHash;
};

SampleBlock makeSample(size_t txCount) {
  SampleBlock sample;
  sample.block = boost::value_initialized<cn::Block>();
  sample.block.majorVersion = 1;
  sample.block.minorVersion = 0;
  sample.block.timestamp = 100;
  sample.block.nonce = 0;
  sample.block.baseTransaction.version = 1;
  sample.block.baseTransaction.unlockTime = 0;
  for (size_t i = 0; i < txCount; ++i) {
    cn::Transaction tx = boost::value_initialized<cn::Transaction>();
    tx.version = 1;
    tx.unlockTime = i + 1;
    cn::BinaryArray blob = cn::toBinaryArray(tx);
    crypto::Hash hash = cn::getBinaryArrayHash(blob);
    sample.block.transactionHashes.push_back(hash);
    if (i == 0) {
      sample.tx = tx;
      sample.txBlob = blob;
      sample.txHash = hash;
    }
  }
  sample.blockBlob = cn::toBinaryArray(sample.block);
  sample.blockHash = cn::get_block_hash(sample.block);
  return sample;
}

void post(cn::CryptoNoteProtocolHandler &handler, int command, const cn::BinaryArray &payload, cn::CryptoNoteConnectionContext &ctx) {
  cn::BinaryArray out;
  bool handled = false;
  handler.handleCommand(true, command, payload, out, ctx, handled);
}

class LiteBlockRelayTest : public ::testing::Test {
public:
  logging::ConsoleLogger logger;
  platform_system::Dispatcher dispatcher;
  RelayCore core;
  RecordingEndpoint p2p;
  cn::CryptoNoteProtocolHandler handler;

  LiteBlockRelayTest() : handler(core.currency(), dispatcher, core, &p2p, logger) {}
};

TEST(LiteBlockRelayVersion, CurrentVersionIs3) {
  EXPECT_EQ(3u, static_cast<unsigned>(cn::P2P_CURRENT_VERSION));
  EXPECT_EQ(1u, static_cast<unsigned>(cn::P2P_MINIMUM_VERSION));
  EXPECT_EQ(3u, static_cast<unsigned>(cn::P2P_LITE_BLOCKS_PROPOGATION_VERSION));
}

TEST_F(LiteBlockRelayTest, FirstSendSplitsByVersion) {
  cn::CryptoNoteConnectionContext oldPeer = makePeer(1);
  cn::CryptoNoteConnectionContext litePeer = makePeer(3);
  p2p.peers.push_back(&oldPeer);
  p2p.peers.push_back(&litePeer);
  SampleBlock sample = makeSample(1);
  cn::NOTIFY_NEW_BLOCK::request arg;
  arg.b.block = common::asString(sample.blockBlob);
  arg.b.txs.push_back(common::asString(sample.txBlob));
  arg.current_blockchain_height = 11;
  arg.hop = 0;
  static_cast<cn::i_cryptonote_protocol &>(handler).relay_block(arg);

  EXPECT_EQ(1, p2p.count(cn::NOTIFY_NEW_BLOCK::ID, oldPeer.m_connectionId));
  EXPECT_EQ(0, p2p.count(cn::NOTIFY_NEW_LITE_BLOCK::ID, oldPeer.m_connectionId));
  EXPECT_EQ(0, p2p.count(cn::NOTIFY_NEW_BLOCK::ID, litePeer.m_connectionId));
  EXPECT_EQ(1, p2p.count(cn::NOTIFY_NEW_LITE_BLOCK::ID, litePeer.m_connectionId));
  EXPECT_EQ(0, p2p.countCommand(0));
}

TEST_F(LiteBlockRelayTest, LitePeerWithEveryTransactionGetsNoFullBlock) {
  cn::CryptoNoteConnectionContext peer = makePeer(3);
  p2p.peers.push_back(&peer);
  SampleBlock sample = makeSample(1);
  core.knownTxs[sample.txHash] = sample.tx;
  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.block = common::asString(sample.blockBlob);
  lite.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), peer);
  EXPECT_FALSE(peer.m_pendingLiteBlock);
  EXPECT_EQ(0, p2p.countCommand(cn::NOTIFY_MISSING_TXS::ID));
  EXPECT_EQ(0, p2p.countCommand(cn::NOTIFY_REQUEST_GET_OBJECTS::ID));
  EXPECT_EQ(0, p2p.countCommand(cn::NOTIFY_NEW_BLOCK::ID));
  EXPECT_TRUE(core.known);
}

TEST_F(LiteBlockRelayTest, MissingTransactionSuppliedBySender) {
  cn::CryptoNoteConnectionContext peer = makePeer(3);
  p2p.peers.push_back(&peer);
  SampleBlock sample = makeSample(1);
  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.block = common::asString(sample.blockBlob);
  lite.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), peer);
  EXPECT_TRUE(static_cast<bool>(peer.m_pendingLiteBlock));
  EXPECT_EQ(1, p2p.count(cn::NOTIFY_MISSING_TXS::ID, peer.m_connectionId));

  cn::NOTIFY_NEW_TRANSACTIONS::request txs;
  txs.txs.push_back(common::asString(sample.txBlob));
  post(handler, cn::NOTIFY_NEW_TRANSACTIONS::ID, cn::LevinProtocol::encode(txs), peer);
  EXPECT_FALSE(peer.m_pendingLiteBlock);
  EXPECT_TRUE(core.known);
  EXPECT_EQ(0, p2p.countCommand(cn::NOTIFY_REQUEST_GET_OBJECTS::ID));
}

TEST_F(LiteBlockRelayTest, SenderCannotSupplyAsksAnotherAnnouncer) {
  cn::CryptoNoteConnectionContext sender = makePeer(3);
  cn::CryptoNoteConnectionContext other = makePeer(3);
  p2p.peers.push_back(&other);
  p2p.peers.push_back(&sender);
  SampleBlock sample = makeSample(2);
  cn::NOTIFY_NEW_BLOCK::request announced;
  announced.b.block = common::asString(sample.blockBlob);
  announced.current_blockchain_height = 11;
  core.blockResult = RelayCore::Ignore;
  post(handler, cn::NOTIFY_NEW_BLOCK::ID, cn::LevinProtocol::encode(announced), other);
  core.blockResult = RelayCore::Add;
  core.known = false;

  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.block = common::asString(sample.blockBlob);
  lite.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), sender);
  cn::NOTIFY_NEW_TRANSACTIONS::request txs;
  txs.txs.push_back(common::asString(sample.txBlob));
  post(handler, cn::NOTIFY_NEW_TRANSACTIONS::ID, cn::LevinProtocol::encode(txs), sender);
  EXPECT_EQ(cn::CryptoNoteConnectionContext::stateShutdown, sender.m_state);
  EXPECT_EQ(1, p2p.count(cn::NOTIFY_REQUEST_GET_OBJECTS::ID, other.m_connectionId));
  EXPECT_EQ(0, p2p.count(cn::NOTIFY_REQUEST_GET_OBJECTS::ID, sender.m_connectionId));
}

TEST_F(LiteBlockRelayTest, RebuiltHashMismatchAsksAnotherPeer) {
  cn::CryptoNoteConnectionContext sender = makePeer(3);
  cn::CryptoNoteConnectionContext other = makePeer(3);
  p2p.peers.push_back(&other);
  p2p.peers.push_back(&sender);
  SampleBlock sample = makeSample(1);
  cn::NOTIFY_NEW_BLOCK::request announced;
  announced.b.block = common::asString(sample.blockBlob);
  announced.current_blockchain_height = 11;
  core.blockResult = RelayCore::Ignore;
  post(handler, cn::NOTIFY_NEW_BLOCK::ID, cn::LevinProtocol::encode(announced), other);
  core.known = false;
  core.blockResult = RelayCore::Add;

  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.block = common::asString(sample.blockBlob);
  lite.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), sender);
  ASSERT_TRUE(static_cast<bool>(sender.m_pendingLiteBlock));
  sender.m_pendingLiteBlock->expectedBlockHash = cn::NULL_HASH;
  cn::NOTIFY_NEW_TRANSACTIONS::request txs;
  txs.txs.push_back(common::asString(sample.txBlob));
  post(handler, cn::NOTIFY_NEW_TRANSACTIONS::ID, cn::LevinProtocol::encode(txs), sender);
  EXPECT_FALSE(sender.m_pendingLiteBlock);
  EXPECT_EQ(1, p2p.count(cn::NOTIFY_REQUEST_GET_OBJECTS::ID, other.m_connectionId));
  EXPECT_EQ(0, p2p.count(cn::NOTIFY_REQUEST_GET_OBJECTS::ID, sender.m_connectionId));
}

TEST_F(LiteBlockRelayTest, SupersedingLiteBlockDropsStaleInflight) {
  cn::CryptoNoteConnectionContext sender = makePeer(3);
  p2p.peers.push_back(&sender);
  SampleBlock first = makeSample(1);
  SampleBlock second = makeSample(1);
  second.block.nonce = 1;
  second.blockBlob = cn::toBinaryArray(second.block);
  second.blockHash = cn::get_block_hash(second.block);

  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.current_blockchain_height = 11;
  lite.block = common::asString(first.blockBlob);
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), sender);
  ASSERT_TRUE(static_cast<bool>(sender.m_pendingLiteBlock));
  ASSERT_EQ(1u, handler.inflightFallbackCount());
  ASSERT_TRUE(handler.inflightFallbackTargets(first.blockHash, sender.m_connectionId));

  lite.block = common::asString(second.blockBlob);
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), sender);
  ASSERT_TRUE(static_cast<bool>(sender.m_pendingLiteBlock));
  EXPECT_EQ(second.blockHash, sender.m_pendingLiteBlock->expectedBlockHash);
  EXPECT_EQ(cn::CryptoNoteConnectionContext::stateNormal, sender.m_state);
  EXPECT_EQ(1u, handler.inflightFallbackCount());
  EXPECT_TRUE(handler.inflightFallbackTargets(second.blockHash, sender.m_connectionId));
  EXPECT_FALSE(handler.inflightFallbackTargets(first.blockHash, sender.m_connectionId));
  EXPECT_EQ(0, p2p.countCommand(cn::NOTIFY_REQUEST_GET_OBJECTS::ID));
}

TEST_F(LiteBlockRelayTest, KnownSupersedingLiteBlockDropsStaleInflight) {
  cn::CryptoNoteConnectionContext sender = makePeer(3);
  p2p.peers.push_back(&sender);
  SampleBlock first = makeSample(1);
  SampleBlock second = makeSample(1);
  second.block.nonce = 2;
  second.blockBlob = cn::toBinaryArray(second.block);
  second.blockHash = cn::get_block_hash(second.block);

  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.current_blockchain_height = 11;
  lite.block = common::asString(first.blockBlob);
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), sender);
  ASSERT_EQ(1u, handler.inflightFallbackCount());

  core.known = true;
  lite.block = common::asString(second.blockBlob);
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), sender);
  EXPECT_FALSE(sender.m_pendingLiteBlock);
  EXPECT_EQ(cn::CryptoNoteConnectionContext::stateNormal, sender.m_state);
  EXPECT_EQ(0u, handler.inflightFallbackCount());
  EXPECT_EQ(0, p2p.countCommand(cn::NOTIFY_REQUEST_GET_OBJECTS::ID));
}

TEST_F(LiteBlockRelayTest, ReplyStillMissingTxAsksAnotherPeer) {
  cn::CryptoNoteConnectionContext sender = makePeer(3);
  cn::CryptoNoteConnectionContext other = makePeer(3);
  p2p.peers.push_back(&other);
  p2p.peers.push_back(&sender);
  SampleBlock sample = makeSample(2);
  cn::Transaction later = boost::value_initialized<cn::Transaction>();
  later.version = 1;
  later.unlockTime = 2;
  cn::BinaryArray laterBlob = cn::toBinaryArray(later);
  ASSERT_EQ(cn::getBinaryArrayHash(laterBlob), sample.block.transactionHashes[1]);

  core.blockResult = RelayCore::Ignore;
  cn::NOTIFY_NEW_BLOCK::request announced;
  announced.b.block = common::asString(sample.blockBlob);
  announced.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_BLOCK::ID, cn::LevinProtocol::encode(announced), other);
  core.known = false;
  core.blockResult = RelayCore::Add;
  core.knownTxs[sample.txHash] = sample.tx;

  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.block = common::asString(sample.blockBlob);
  lite.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), sender);
  ASSERT_TRUE(static_cast<bool>(sender.m_pendingLiteBlock));
  ASSERT_TRUE(handler.inflightFallbackTargets(sample.blockHash, sender.m_connectionId));

  core.knownTxs.erase(sample.txHash);
  cn::NOTIFY_NEW_TRANSACTIONS::request txs;
  txs.txs.push_back(common::asString(laterBlob));
  post(handler, cn::NOTIFY_NEW_TRANSACTIONS::ID, cn::LevinProtocol::encode(txs), sender);
  EXPECT_FALSE(sender.m_pendingLiteBlock);
  EXPECT_EQ(cn::CryptoNoteConnectionContext::stateShutdown, sender.m_state);
  EXPECT_EQ(1u, handler.inflightFallbackCount());
  EXPECT_TRUE(handler.inflightFallbackTargets(sample.blockHash, other.m_connectionId));
  EXPECT_FALSE(handler.inflightFallbackTargets(sample.blockHash, sender.m_connectionId));
  EXPECT_EQ(1, p2p.count(cn::NOTIFY_REQUEST_GET_OBJECTS::ID, other.m_connectionId));
  EXPECT_EQ(0, p2p.count(cn::NOTIFY_REQUEST_GET_OBJECTS::ID, sender.m_connectionId));
}

TEST_F(LiteBlockRelayTest, BlockFinishedByAnotherPeerClearsPending) {
  cn::CryptoNoteConnectionContext sender = makePeer(3);
  cn::CryptoNoteConnectionContext other = makePeer(3);
  p2p.peers.push_back(&sender);
  p2p.peers.push_back(&other);
  SampleBlock sample = makeSample(1);
  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.block = common::asString(sample.blockBlob);
  lite.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), sender);
  ASSERT_TRUE(static_cast<bool>(sender.m_pendingLiteBlock));

  cn::NOTIFY_NEW_BLOCK::request full;
  full.b.block = common::asString(sample.blockBlob);
  full.b.txs.push_back(common::asString(sample.txBlob));
  full.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_BLOCK::ID, cn::LevinProtocol::encode(full), other);
  EXPECT_FALSE(sender.m_pendingLiteBlock);
  EXPECT_EQ(0, p2p.countCommand(cn::NOTIFY_REQUEST_GET_OBJECTS::ID));
  EXPECT_EQ(1u, handler.liteBlockRelayStats().missingTxFallbackSuccess);
  EXPECT_EQ(0u, handler.liteBlockRelayStats().fullBlockFallbackSuccess);
  EXPECT_EQ(0u, handler.liteBlockRelayStats().missingTxFallbackTimeout);
  EXPECT_EQ(0u, handler.liteBlockRelayStats().fullBlockFallbackTimeout);
}

TEST_F(LiteBlockRelayTest, BlockAlreadyOnChainStartsNoRequest) {
  cn::CryptoNoteConnectionContext peer = makePeer(3);
  p2p.peers.push_back(&peer);
  SampleBlock sample = makeSample(1);
  core.known = true;
  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.block = common::asString(sample.blockBlob);
  lite.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), peer);
  EXPECT_FALSE(peer.m_pendingLiteBlock);
  EXPECT_EQ(0, p2p.countCommand(cn::NOTIFY_MISSING_TXS::ID));
  EXPECT_EQ(0, p2p.countCommand(cn::NOTIFY_REQUEST_GET_OBJECTS::ID));
}

TEST_F(LiteBlockRelayTest, MissingParentUsesOrphanPath) {
  cn::CryptoNoteConnectionContext peer = makePeer(3);
  p2p.peers.push_back(&peer);
  SampleBlock sample = makeSample(1);
  core.knownTxs[sample.txHash] = sample.tx;
  core.blockResult = RelayCore::Orphan;
  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.block = common::asString(sample.blockBlob);
  lite.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), peer);
  EXPECT_EQ(cn::CryptoNoteConnectionContext::stateSynchronizing, peer.m_state);
  EXPECT_EQ(1, p2p.count(cn::NOTIFY_REQUEST_CHAIN::ID, peer.m_connectionId));
  EXPECT_EQ(0, p2p.countCommand(cn::NOTIFY_REQUEST_GET_OBJECTS::ID));
}

TEST_F(LiteBlockRelayTest, BadProofOfWorkDoesNotRebuildOrFailScore) {
  cn::CryptoNoteConnectionContext peer = makePeer(3);
  p2p.peers.push_back(&peer);
  SampleBlock sample = makeSample(1);
  core.knownTxs[sample.txHash] = sample.tx;
  core.blockResult = RelayCore::Fail;
  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.block = common::asString(sample.blockBlob);
  lite.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), peer);
  EXPECT_FALSE(p2p.lastDropFail);
  EXPECT_EQ(cn::CryptoNoteConnectionContext::stateShutdown, peer.m_state);
  EXPECT_EQ(0, p2p.countCommand(cn::NOTIFY_REQUEST_GET_OBJECTS::ID));
  EXPECT_EQ(0, p2p.countCommand(cn::NOTIFY_MISSING_TXS::ID));
}

TEST_F(LiteBlockRelayTest, UnlistedTransactionDoesNotFillRequest) {
  cn::CryptoNoteConnectionContext peer = makePeer(3);
  p2p.peers.push_back(&peer);
  SampleBlock sample = makeSample(1);
  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.block = common::asString(sample.blockBlob);
  lite.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), peer);
  ASSERT_TRUE(static_cast<bool>(peer.m_pendingLiteBlock));
  cn::Transaction otherTx;
  otherTx.version = 1;
  otherTx.unlockTime = 99;
  cn::NOTIFY_NEW_TRANSACTIONS::request txs;
  txs.txs.push_back(common::asString(cn::toBinaryArray(otherTx)));
  post(handler, cn::NOTIFY_NEW_TRANSACTIONS::ID, cn::LevinProtocol::encode(txs), peer);
  EXPECT_TRUE(static_cast<bool>(peer.m_pendingLiteBlock));
  EXPECT_FALSE(core.known);
  EXPECT_GE(core.looseTxCount, 1);
}

TEST_F(LiteBlockRelayTest, LooseTransactionKeepsItsOwnPath) {
  cn::CryptoNoteConnectionContext peer = makePeer(3);
  p2p.peers.push_back(&peer);
  SampleBlock sample = makeSample(1);
  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.block = common::asString(sample.blockBlob);
  lite.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), peer);
  cn::Transaction loose;
  loose.version = 1;
  loose.unlockTime = 50;
  cn::NOTIFY_NEW_TRANSACTIONS::request txs;
  txs.txs.push_back(common::asString(sample.txBlob));
  txs.txs.push_back(common::asString(cn::toBinaryArray(loose)));
  int before = core.looseTxCount;
  post(handler, cn::NOTIFY_NEW_TRANSACTIONS::ID, cn::LevinProtocol::encode(txs), peer);
  EXPECT_TRUE(core.known);
  EXPECT_FALSE(peer.m_pendingLiteBlock);
  EXPECT_GT(core.looseTxCount, before);
  EXPECT_EQ(1u, handler.liteBlockRelayStats().missingTxFallbackSuccess);
  EXPECT_EQ(0u, handler.liteBlockRelayStats().fullBlockFallbackSuccess);
  EXPECT_EQ(0u, handler.liteBlockRelayStats().missingTxFallbackTimeout);
  EXPECT_EQ(0u, handler.liteBlockRelayStats().fullBlockFallbackTimeout);
}

TEST_F(LiteBlockRelayTest, TimeoutAndAttemptCapDoNotDuplicateOrLoop) {
  cn::CryptoNoteConnectionContext sender = makePeer(3);
  cn::CryptoNoteConnectionContext first = makePeer(3);
  cn::CryptoNoteConnectionContext second = makePeer(3);
  cn::CryptoNoteConnectionContext third = makePeer(3);
  p2p.peers.push_back(&first);
  p2p.peers.push_back(&second);
  p2p.peers.push_back(&third);
  p2p.peers.push_back(&sender);
  SampleBlock sample = makeSample(1);
  core.blockResult = RelayCore::Ignore;
  cn::NOTIFY_NEW_BLOCK::request announced;
  announced.b.block = common::asString(sample.blockBlob);
  announced.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_BLOCK::ID, cn::LevinProtocol::encode(announced), first);
  post(handler, cn::NOTIFY_NEW_BLOCK::ID, cn::LevinProtocol::encode(announced), second);
  post(handler, cn::NOTIFY_NEW_BLOCK::ID, cn::LevinProtocol::encode(announced), third);
  core.known = false;
  core.blockResult = RelayCore::Add;

  std::chrono::steady_clock::time_point start = std::chrono::steady_clock::time_point();
  handler.setLiteBlockFallbackNowForTest(start);
  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.block = common::asString(sample.blockBlob);
  lite.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), sender);

  handler.setLiteBlockFallbackNowForTest(start + std::chrono::seconds(21));
  handler.on_idle();
  EXPECT_EQ(1, p2p.countCommand(cn::NOTIFY_REQUEST_GET_OBJECTS::ID));
  EXPECT_EQ(1u, handler.liteBlockRelayStats().missingTxFallbackTimeout);
  EXPECT_EQ(0u, handler.liteBlockRelayStats().fullBlockFallbackTimeout);
  handler.setLiteBlockFallbackNowForTest(start + std::chrono::seconds(42));
  handler.on_idle();
  EXPECT_EQ(2, p2p.countCommand(cn::NOTIFY_REQUEST_GET_OBJECTS::ID));
  EXPECT_EQ(1u, handler.liteBlockRelayStats().missingTxFallbackTimeout);
  EXPECT_EQ(1u, handler.liteBlockRelayStats().fullBlockFallbackTimeout);
  handler.setLiteBlockFallbackNowForTest(start + std::chrono::seconds(63));
  handler.on_idle();
  EXPECT_EQ(2, p2p.countCommand(cn::NOTIFY_REQUEST_GET_OBJECTS::ID));
  EXPECT_EQ(0, p2p.count(cn::NOTIFY_REQUEST_GET_OBJECTS::ID, sender.m_connectionId));
  EXPECT_EQ(1u, handler.liteBlockRelayStats().missingTxFallbackTimeout);
  EXPECT_EQ(2u, handler.liteBlockRelayStats().fullBlockFallbackTimeout);
  EXPECT_EQ(0u, handler.liteBlockRelayStats().missingTxFallbackSuccess);
  EXPECT_EQ(0u, handler.liteBlockRelayStats().fullBlockFallbackSuccess);
}

TEST_F(LiteBlockRelayTest, NoOtherAnnouncerEndsCleanly) {
  cn::CryptoNoteConnectionContext sender = makePeer(3);
  p2p.peers.push_back(&sender);
  SampleBlock sample = makeSample(2);
  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.block = common::asString(sample.blockBlob);
  lite.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), sender);
  cn::NOTIFY_NEW_TRANSACTIONS::request txs;
  txs.txs.push_back(common::asString(sample.txBlob));
  post(handler, cn::NOTIFY_NEW_TRANSACTIONS::ID, cn::LevinProtocol::encode(txs), sender);
  EXPECT_EQ(cn::CryptoNoteConnectionContext::stateShutdown, sender.m_state);
  EXPECT_FALSE(sender.m_pendingLiteBlock);
  EXPECT_EQ(0, p2p.countCommand(cn::NOTIFY_REQUEST_GET_OBJECTS::ID));
}

TEST_F(LiteBlockRelayTest, MissingTxRateLimit) {
  cn::CryptoNoteConnectionContext peer = makePeer(3);
  p2p.peers.push_back(&peer);
  cn::NOTIFY_MISSING_TXS::request req;
  req.blockHash = cn::NULL_HASH;
  req.missing_txs.push_back(cn::NULL_HASH);
  cn::BinaryArray payload = cn::LevinProtocol::encode(req);
  for (int i = 0; i < 4; ++i) {
    post(handler, cn::NOTIFY_MISSING_TXS::ID, payload, peer);
  }
  EXPECT_GE(handler.liteBlockRelayStats().rateLimitHit, 1u);
}

TEST_F(LiteBlockRelayTest, StaleResponseAfterRetryIsIgnored) {
  cn::CryptoNoteConnectionContext sender = makePeer(3);
  cn::CryptoNoteConnectionContext other = makePeer(3);
  p2p.peers.push_back(&other);
  p2p.peers.push_back(&sender);
  SampleBlock sample = makeSample(1);
  core.blockResult = RelayCore::Ignore;
  cn::NOTIFY_NEW_BLOCK::request announced;
  announced.b.block = common::asString(sample.blockBlob);
  announced.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_BLOCK::ID, cn::LevinProtocol::encode(announced), other);
  core.known = false;
  std::chrono::steady_clock::time_point start = std::chrono::steady_clock::time_point();
  handler.setLiteBlockFallbackNowForTest(start);
  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.block = common::asString(sample.blockBlob);
  lite.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), sender);
  handler.setLiteBlockFallbackNowForTest(start + std::chrono::seconds(21));
  handler.on_idle();
  ASSERT_EQ(1, p2p.count(cn::NOTIFY_REQUEST_GET_OBJECTS::ID, other.m_connectionId));

  cn::NOTIFY_RESPONSE_GET_OBJECTS::request late;
  late.current_blockchain_height = 11;
  cn::block_complete_entry entry;
  entry.block = common::asString(sample.blockBlob);
  entry.txs.push_back(common::asString(sample.txBlob));
  late.blocks.push_back(entry);
  cn::CryptoNoteConnectionContext::state senderState = sender.m_state;
  post(handler, cn::NOTIFY_RESPONSE_GET_OBJECTS::ID, cn::LevinProtocol::encode(late), sender);
  EXPECT_EQ(senderState, sender.m_state);
  EXPECT_GE(handler.liteBlockRelayStats().staleResponseIgnored, 1u);
  EXPECT_EQ(1, p2p.countCommand(cn::NOTIFY_REQUEST_GET_OBJECTS::ID));
}

TEST_F(LiteBlockRelayTest, ConnectionCloseReschedulesEveryAbandonedHash) {
  cn::CryptoNoteConnectionContext target = makePeer(3);
  cn::CryptoNoteConnectionContext backup = makePeer(3);
  cn::CryptoNoteConnectionContext senderA = makePeer(3);
  cn::CryptoNoteConnectionContext senderB = makePeer(3);
  p2p.peers.push_back(&target);
  p2p.peers.push_back(&backup);
  p2p.peers.push_back(&senderA);
  p2p.peers.push_back(&senderB);

  SampleBlock sampleA = makeSample(2);
  SampleBlock sampleB = makeSample(2);
  sampleB.block.nonce = 1;
  sampleB.blockBlob = cn::toBinaryArray(sampleB.block);
  sampleB.blockHash = cn::get_block_hash(sampleB.block);

  core.blockResult = RelayCore::Ignore;
  cn::NOTIFY_NEW_BLOCK::request announced;
  announced.current_blockchain_height = 11;
  announced.b.block = common::asString(sampleA.blockBlob);
  post(handler, cn::NOTIFY_NEW_BLOCK::ID, cn::LevinProtocol::encode(announced), target);
  post(handler, cn::NOTIFY_NEW_BLOCK::ID, cn::LevinProtocol::encode(announced), backup);
  announced.b.block = common::asString(sampleB.blockBlob);
  post(handler, cn::NOTIFY_NEW_BLOCK::ID, cn::LevinProtocol::encode(announced), target);
  post(handler, cn::NOTIFY_NEW_BLOCK::ID, cn::LevinProtocol::encode(announced), backup);

  core.known = false;
  core.blockResult = RelayCore::Add;
  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.current_blockchain_height = 11;
  lite.block = common::asString(sampleA.blockBlob);
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), senderA);
  cn::NOTIFY_NEW_TRANSACTIONS::request txs;
  txs.txs.push_back(common::asString(sampleA.txBlob));
  post(handler, cn::NOTIFY_NEW_TRANSACTIONS::ID, cn::LevinProtocol::encode(txs), senderA);
  ASSERT_TRUE(handler.inflightFallbackTargets(sampleA.blockHash, target.m_connectionId));

  lite.block = common::asString(sampleB.blockBlob);
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), senderB);
  txs.txs.clear();
  txs.txs.push_back(common::asString(sampleB.txBlob));
  post(handler, cn::NOTIFY_NEW_TRANSACTIONS::ID, cn::LevinProtocol::encode(txs), senderB);
  ASSERT_TRUE(handler.inflightFallbackTargets(sampleB.blockHash, target.m_connectionId));
  ASSERT_EQ(2u, handler.inflightFallbackCount());
  ASSERT_EQ(2, p2p.count(cn::NOTIFY_REQUEST_GET_OBJECTS::ID, target.m_connectionId));
  ASSERT_EQ(0, p2p.count(cn::NOTIFY_REQUEST_GET_OBJECTS::ID, backup.m_connectionId));

  handler.onConnectionClosed(target);

  EXPECT_TRUE(handler.inflightFallbackTargets(sampleA.blockHash, backup.m_connectionId));
  EXPECT_TRUE(handler.inflightFallbackTargets(sampleB.blockHash, backup.m_connectionId));
  EXPECT_FALSE(handler.inflightFallbackTargets(sampleA.blockHash, target.m_connectionId));
  EXPECT_FALSE(handler.inflightFallbackTargets(sampleB.blockHash, target.m_connectionId));
  EXPECT_EQ(2u, handler.inflightFallbackCount());
  EXPECT_EQ(2, p2p.count(cn::NOTIFY_REQUEST_GET_OBJECTS::ID, backup.m_connectionId));
}

TEST_F(LiteBlockRelayTest, FallbackDoesNotTouchAnotherSyncConnection) {
  cn::CryptoNoteConnectionContext syncing = makePeer(1);
  syncing.m_state = cn::CryptoNoteConnectionContext::stateSynchronizing;
  crypto::Hash syncHash = cn::NULL_HASH;
  syncHash.data[0] = 7;
  syncing.m_requestedObjects.insert(syncHash);
  syncing.m_lastResponseHeight = 4;
  cn::CryptoNoteConnectionContext sender = makePeer(3);
  cn::CryptoNoteConnectionContext other = makePeer(3);
  p2p.peers.push_back(&syncing);
  p2p.peers.push_back(&other);
  p2p.peers.push_back(&sender);
  SampleBlock sample = makeSample(2);
  core.blockResult = RelayCore::Ignore;
  cn::NOTIFY_NEW_BLOCK::request announced;
  announced.b.block = common::asString(sample.blockBlob);
  announced.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_BLOCK::ID, cn::LevinProtocol::encode(announced), other);
  core.known = false;
  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.block = common::asString(sample.blockBlob);
  lite.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), sender);
  cn::NOTIFY_NEW_TRANSACTIONS::request txs;
  txs.txs.push_back(common::asString(sample.txBlob));
  post(handler, cn::NOTIFY_NEW_TRANSACTIONS::ID, cn::LevinProtocol::encode(txs), sender);
  EXPECT_EQ(0, p2p.count(cn::NOTIFY_REQUEST_GET_OBJECTS::ID, syncing.m_connectionId));
  EXPECT_EQ(1, p2p.count(cn::NOTIFY_REQUEST_GET_OBJECTS::ID, other.m_connectionId));
  EXPECT_EQ(1u, syncing.m_requestedObjects.size());
  EXPECT_EQ(4u, syncing.m_lastResponseHeight);
  EXPECT_EQ(cn::CryptoNoteConnectionContext::stateSynchronizing, syncing.m_state);
}

TEST_F(LiteBlockRelayTest, FallbackMismatchDoesNotDropLaterSyncResponse) {
  cn::CryptoNoteConnectionContext sender = makePeer(3);
  cn::CryptoNoteConnectionContext other = makePeer(3);
  p2p.peers.push_back(&other);
  p2p.peers.push_back(&sender);
  SampleBlock fallbackSample = makeSample(2);
  core.blockResult = RelayCore::Ignore;
  cn::NOTIFY_NEW_BLOCK::request announced;
  announced.b.block = common::asString(fallbackSample.blockBlob);
  announced.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_BLOCK::ID, cn::LevinProtocol::encode(announced), other);
  core.known = false;
  core.blockResult = RelayCore::Add;

  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.block = common::asString(fallbackSample.blockBlob);
  lite.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), sender);
  cn::NOTIFY_NEW_TRANSACTIONS::request txs;
  txs.txs.push_back(common::asString(fallbackSample.txBlob));
  post(handler, cn::NOTIFY_NEW_TRANSACTIONS::ID, cn::LevinProtocol::encode(txs), sender);
  ASSERT_EQ(1, p2p.count(cn::NOTIFY_REQUEST_GET_OBJECTS::ID, other.m_connectionId));
  ASSERT_TRUE(handler.inflightFallbackTargets(fallbackSample.blockHash, other.m_connectionId));

  SampleBlock syncA = makeSample(1);
  syncA.block.nonce = 9;
  syncA.blockBlob = cn::toBinaryArray(syncA.block);
  syncA.blockHash = cn::get_block_hash(syncA.block);
  SampleBlock syncB = makeSample(1);
  syncB.block.nonce = 10;
  syncB.blockBlob = cn::toBinaryArray(syncB.block);
  syncB.blockHash = cn::get_block_hash(syncB.block);

  other.m_state = cn::CryptoNoteConnectionContext::stateSynchronizing;
  other.m_neededObjects.clear();
  other.m_requestedObjects.clear();
  other.m_requestedObjects.insert(syncA.blockHash);
  other.m_requestedObjects.insert(syncB.blockHash);
  other.m_lastResponseHeight = 10;
  other.m_remoteBlockchainHeight = 11;

  cn::NOTIFY_RESPONSE_GET_OBJECTS::request syncResponse;
  syncResponse.current_blockchain_height = 11;
  cn::block_complete_entry entryA;
  entryA.block = common::asString(syncA.blockBlob);
  entryA.txs.push_back(common::asString(syncA.txBlob));
  syncResponse.blocks.push_back(entryA);
  cn::block_complete_entry entryB;
  entryB.block = common::asString(syncB.blockBlob);
  entryB.txs.push_back(common::asString(syncB.txBlob));
  syncResponse.blocks.push_back(entryB);
  post(handler, cn::NOTIFY_RESPONSE_GET_OBJECTS::ID, cn::LevinProtocol::encode(syncResponse), other);

  EXPECT_TRUE(handler.inflightFallbackTargets(fallbackSample.blockHash, other.m_connectionId));
  EXPECT_EQ(1u, handler.inflightFallbackCount());
  EXPECT_EQ(1, p2p.countCommand(cn::NOTIFY_REQUEST_GET_OBJECTS::ID));
  EXPECT_TRUE(other.m_requestedObjects.empty());
  EXPECT_NE(cn::CryptoNoteConnectionContext::stateShutdown, other.m_state);
}

TEST_F(LiteBlockRelayTest, AcceptedLiteRelaysCompleteFullBlockToOlderPeer) {
  cn::CryptoNoteConnectionContext sender = makePeer(3);
  cn::CryptoNoteConnectionContext litePeer = makePeer(3);
  cn::CryptoNoteConnectionContext oldPeer = makePeer(1);
  p2p.peers.push_back(&sender);
  p2p.peers.push_back(&litePeer);
  p2p.peers.push_back(&oldPeer);
  SampleBlock sample = makeSample(1);
  core.knownTxs[sample.txHash] = sample.tx;
  cn::NOTIFY_NEW_LITE_BLOCK::request lite;
  lite.block = common::asString(sample.blockBlob);
  lite.current_blockchain_height = 11;
  post(handler, cn::NOTIFY_NEW_LITE_BLOCK::ID, cn::LevinProtocol::encode(lite), sender);
  EXPECT_EQ(1, p2p.count(cn::NOTIFY_NEW_BLOCK::ID, oldPeer.m_connectionId));
  EXPECT_EQ(0, p2p.count(cn::NOTIFY_NEW_LITE_BLOCK::ID, oldPeer.m_connectionId));
  EXPECT_EQ(1, p2p.count(cn::NOTIFY_NEW_LITE_BLOCK::ID, litePeer.m_connectionId));
  EXPECT_EQ(0, p2p.count(cn::NOTIFY_NEW_BLOCK::ID, litePeer.m_connectionId));
  EXPECT_EQ(0, p2p.count(cn::NOTIFY_NEW_BLOCK::ID, sender.m_connectionId));
  for (size_t i = 0; i < p2p.sent.size(); ++i) {
    if (p2p.sent[i].command == cn::NOTIFY_NEW_BLOCK::ID && p2p.sent[i].peer == oldPeer.m_connectionId) {
      cn::NOTIFY_NEW_BLOCK::request decoded;
      ASSERT_TRUE(cn::LevinProtocol::decode(p2p.sent[i].payload, decoded));
      EXPECT_EQ(1u, decoded.b.txs.size());
    }
  }
}

} // namespace

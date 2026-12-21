// Copyright (c) 2011-2017 The Cryptonote developers
// Copyright (c) 2017-2018 The Circle Foundation & Conceal Devs
// Copyright (c) 2018-2023 Conceal Network & Conceal Devs
//
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "TransactionPool.h"

#include <algorithm>
#include <vector>
#include <unordered_set>

#include <boost/filesystem.hpp>

#include "Common/int-util.h"
#include "Common/Util.h"
#include "crypto/hash.h"

#include "Serialization/SerializationTools.h"
#include "Serialization/BinarySerializationTools.h"

#include "CryptoNoteBasicImpl.h"
#include "CryptoNoteFormatUtils.h"
#include "CryptoNoteTools.h"
#include "CryptoNoteConfig.h"
#include "Transfers/TransfersContainer.h"
#include "IWallet.h"
#include "Blockchain.h"
#include "TransactionExtra.h"

using namespace logging;

#undef ERROR

namespace cn
{

  namespace
  {
    bool hasNonDecomposedKeyOutput(const Transaction &tx)
    {
      for (const TransactionOutput &out : tx.outputs)
      {
        if (out.target.type() == typeid(KeyOutput) && !is_valid_decomposed_amount(out.amount))
        {
          return true;
        }
      }
      return false;
    }
  }

  //---------------------------------------------------------------------------------
  // BlockTemplate
  //---------------------------------------------------------------------------------
  class BlockTemplate
  {
  public:
    bool addTransaction(const crypto::Hash &txid, const Transaction &tx)
    {
      if (!canAdd(tx))
      {
        return false;
      }

      for (const auto &in : tx.inputs)
      {
        if (in.type() == typeid(KeyInput))
        {
          auto r = m_keyImages.insert(boost::get<KeyInput>(in).keyImage);
          (void)r; //just to make compiler to shut up
          assert(r.second);
        }
        else if (in.type() == typeid(MultisignatureInput))
        {
          const auto &msig = boost::get<MultisignatureInput>(in);
          auto r = m_usedOutputs.insert(std::make_pair(msig.amount, msig.outputIndex));
          (void)r; //just to make compiler to shut up
          assert(r.second);
        }
      }

      m_txHashes.push_back(txid);
      return true;
    }

    const std::vector<crypto::Hash> &getTransactions() const
    {
      return m_txHashes;
    }

  private:
    bool canAdd(const Transaction &tx)
    {
      for (const auto &in : tx.inputs)
      {
        if (in.type() == typeid(KeyInput))
        {
          if (m_keyImages.count(boost::get<KeyInput>(in).keyImage))
          {
            return false;
          }
        }
        else if (in.type() == typeid(MultisignatureInput))
        {
          const auto &msig = boost::get<MultisignatureInput>(in);
          if (m_usedOutputs.count(std::make_pair(msig.amount, msig.outputIndex)))
          {
            return false;
          }
        }
      }
      return true;
    }

    std::unordered_set<crypto::KeyImage> m_keyImages;
    std::set<std::pair<uint64_t, uint64_t>> m_usedOutputs;
    std::vector<crypto::Hash> m_txHashes;
  };

  using cn::BlockInfo;

  //---------------------------------------------------------------------------------
  tx_memory_pool::tx_memory_pool(
      const cn::Currency &currency,
      cn::ITransactionValidator &validator,
      cn::ITimeProvider &timeProvider,
      logging::ILogger &log) : m_currency(currency),
                               m_timeProvider(timeProvider),
                               m_txCheckInterval(60, timeProvider),
                               m_validator(validator),
                               m_fee_index(boost::get<1>(m_transactions)),
                               m_poolBlobBytes(0),
                               logger(log, "txpool")
  {
  }

  bool tx_memory_pool::add_tx(const Transaction &tx, /*const crypto::Hash& tx_prefix_hash,*/ const crypto::Hash &id, size_t blobSize, tx_verification_context &tvc, bool keptByBlock, uint32_t height)
  {
    if (!check_inputs_types_supported(tx))
    {
      tvc.m_verification_failed = true;
      return false;
    }

    if (!keptByBlock && m_currency.isUpgradeV9Active(height) && !is_coinbase(tx) && tx.outputs.empty())
    {
      logger(WARNING, BRIGHT_YELLOW) << "Transaction " << id << " has no outputs, rejected";
      tvc.m_verification_failed = true;
      return false;
    }

    if (!keptByBlock && m_currency.isUpgradeV9Active(height) && hasNonDecomposedKeyOutput(tx))
    {
      logger(WARNING, BRIGHT_YELLOW) << "Transaction " << id << " has non-decomposed key output amount, rejected";
      tvc.m_verification_failed = true;
      return false;
    }

    std::string msigOutputError;
    if (!keptByBlock && !m_currency.checkMultisignatureOutputs(tx, height, &msigOutputError))
    {
      logger(WARNING, BRIGHT_YELLOW) << "Transaction " << id << " " << msigOutputError << ", rejected";
      tvc.m_verification_failed = true;
      return false;
    }

    if (!keptByBlock)
    {
      const auto unlockStatus = m_currency.checkTermZeroMultisigUnlock(tx, height);
      if (unlockStatus != Currency::TermZeroMultisigUnlockStatus::Valid)
      {
        if (unlockStatus == Currency::TermZeroMultisigUnlockStatus::NotYetUnlocked)
        {
          logger(WARNING, BRIGHT_YELLOW) << "Transaction " << id
                                         << " with term-0 multisignature input is not yet unlocked (unlockTime "
                                         << tx.unlockTime << ", height " << height << "), rejected";
        }
        else
        {
          logger(WARNING, BRIGHT_YELLOW) << "Transaction " << id
                                         << " with term-0 multisignature input has invalid timestamp-style unlockTime "
                                         << tx.unlockTime << ", rejected";
        }
        tvc.m_verification_failed = true;
        return false;
      }
    }

    bool isWithdrawalTransaction = false;

    for (const auto &in : tx.inputs)
    {
      if (in.type() == typeid(MultisignatureInput) && boost::get<MultisignatureInput>(in).term != 0)
      {
        isWithdrawalTransaction = true;
        break;
      }
    }

    const bool isTermZeroMultisig = Currency::isTermZeroMultisigSpend(tx);

    const Currency::DepositHeightLookup depositHeight = depositHeightLookup();
    uint64_t inputs_amount = m_currency.getTransactionAllInputsAmount(tx, height, depositHeight);
    uint64_t outputs_amount = get_outs_money_amount(tx);

    logger(DEBUGGING, WHITE) << "Processing tx " << id << " with inputs of " << inputs_amount << " and outputs of " << outputs_amount;

    if (outputs_amount > inputs_amount)
    {
      logger(WARNING, BRIGHT_YELLOW) << "Transaction, with id " << id << " uses more money then it has: uses " << m_currency.formatAmount(outputs_amount) << ", has " << m_currency.formatAmount(inputs_amount);
      tvc.m_verification_failed = true;
      return false;
    }

    std::vector<TransactionExtraField> txExtraFields;
    parseTransactionExtra(tx.extra, txExtraFields);
    TransactionExtraTTL ttl;
    if (!findTransactionExtraFieldByType(txExtraFields, ttl))
    {
      ttl.ttl = 0;
    }

    uint64_t fee = 0;
    const bool feeValid = m_currency.isTransactionFeeValid(tx, height, &fee, depositHeight);
    if (!keptByBlock && !feeValid)
    {
      logger(WARNING, BRIGHT_YELLOW) << "Transaction " << id << " has insufficient fee (" << m_currency.formatAmount(fee) << "), rejected";
      tvc.m_verification_failed = true;
      tvc.m_tx_fee_too_small = true;
      return false;
    }

    if (!keptByBlock && m_currency.isUpgradeV9Active(height) && fee > m_currency.minimumFeeV2() &&
        m_currency.coinbaseFeeOutputCount(fee) > MAX_COINBASE_OUTPUTS - 1)
    {
      logger(WARNING, BRIGHT_YELLOW) << "Transaction " << id << " fee " << m_currency.formatAmount(fee)
                                     << " cannot be paid in pretty coinbase outputs, rejected";
      tvc.m_verification_failed = true;
      return false;
    }

    bool isFusionTransaction = fee == 0 && m_currency.isFusionTransaction(tx, blobSize);

    if (ttl.ttl != 0 && !keptByBlock)
    {
      uint64_t now = static_cast<uint64_t>(time(nullptr));
      if (ttl.ttl <= now)
      {
        logger(WARNING, BRIGHT_YELLOW) << "Transaction TTL has already expired: tx = " << id << ", ttl = " << ttl.ttl;
        tvc.m_verification_failed = true;
        return false;
      }
      else if (ttl.ttl - now > std::max(m_currency.mempoolTxLiveTime(), m_currency.blockFutureTimeLimit()))
      {
        logger(WARNING, BRIGHT_YELLOW) << "Transaction TTL is out of range: tx = " << id << ", ttl = " << ttl.ttl;
        tvc.m_verification_failed = true;
        return false;
      }

      if (fee != 0)
      {
        logger(WARNING, BRIGHT_YELLOW) << "Transaction with TTL has non-zero fee: tx = " << id << ", fee = " << m_currency.formatAmount(fee);
        tvc.m_verification_failed = true;
        return false;
      }
    }

    //check key images for transaction if it is not kept by block
    if (!keptByBlock)
    {
      std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);
      if (haveSpentInputs(tx))
      {
        logger(WARNING) << "Transaction with id= " << id << " used already spent inputs";
        tvc.m_verification_failed = true;
        return false;
      }
    }

    BlockInfo maxUsedBlock;

    // check inputs
    bool inputsValid = m_validator.checkTransactionInputs(tx, maxUsedBlock);

    if (!inputsValid)
    {
      if (!keptByBlock)
      {
        logger(WARNING, BRIGHT_YELLOW) << "tx used wrong inputs, rejected";
        tvc.m_verification_failed = true;
        return false;
      }

      maxUsedBlock.clear();
      tvc.m_verification_impossible = true;
    }

    if (!keptByBlock)
    {
      bool sizeValid = m_validator.checkTransactionSize(blobSize);
      if (!sizeValid)
      {
        logger(WARNING, BRIGHT_YELLOW) << "tx too big, rejected";
        tvc.m_verification_failed = true;
        return false;
      }
    }

    std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);

    if (!keptByBlock && m_recentlyDeletedTransactions.find(id) != m_recentlyDeletedTransactions.end())
    {
      logger(DEBUGGING) << "Trying to add recently deleted transaction. Ignore: " << id;
      tvc.m_verification_failed = false;
      tvc.m_should_be_relayed = false;
      tvc.m_added_to_pool = false;
      return true;
    }

    if (!keptByBlock && m_transactions.find(id) == m_transactions.end())
    {
      uint64_t nextBytes = m_poolBlobBytes + static_cast<uint64_t>(blobSize);
      if (m_transactions.size() >= m_currency.mempoolTxCountLimit() || nextBytes < m_poolBlobBytes || nextBytes > m_currency.mempoolTxBlobBytesLimit())
      {
        logger(WARNING, BRIGHT_YELLOW) << "Transaction " << id << " rejected: pool cap, count " << m_transactions.size() << ", bytes " << m_poolBlobBytes;
        tvc.m_verification_failed = true;
        tvc.m_should_be_relayed = false;
        tvc.m_added_to_pool = false;
        return false;
      }
    }

    // add to pool
    {
      TransactionDetails txd;

      txd.id = id;
      txd.blobSize = blobSize;
      txd.tx = tx;
      txd.fee = fee;
      txd.keptByBlock = keptByBlock;
      txd.receiveTime = m_timeProvider.now();

      txd.maxUsedBlock = maxUsedBlock;
      txd.lastFailedBlock.clear();

      auto txd_p = m_transactions.insert(std::move(txd));
      if (!(txd_p.second))
      {
        logger(WARNING, BRIGHT_YELLOW) << " Transaction already exists at inserting in memory pool";
        return false;
      }
      m_poolBlobBytes += static_cast<uint64_t>(blobSize);
      m_paymentIdIndex.add(txd.tx);
      m_timestampIndex.add(txd.receiveTime, txd.id);

      if (ttl.ttl != 0)
      {
        m_ttlIndex.emplace(std::make_pair(id, ttl.ttl));
      }

      logger(DEBUGGING) << "Transaction " << txd.id << " added to pool";
    }

    if (height >= m_currency.upgradeHeight(BLOCK_MAJOR_VERSION_8))
    {
      const bool multisigRelayOk = isWithdrawalTransaction ||
                                   (isTermZeroMultisig && (!m_currency.isUpgradeV9Active(height) || fee >= m_currency.minimumFeeV2()));
      tvc.m_added_to_pool = true;
      tvc.m_should_be_relayed = inputsValid && (fee == 1000 || isFusionTransaction || multisigRelayOk || ttl.ttl != 0);
      tvc.m_verification_failed = true;
    }
    else
    {
      tvc.m_added_to_pool = true;
      tvc.m_should_be_relayed = inputsValid && (fee > 0 || isFusionTransaction || ttl.ttl != 0);
      tvc.m_verification_failed = true;
    }

    if (!addTransactionInputs(id, tx, keptByBlock))
      return false;

    tvc.m_verification_failed = false;
    //succeed
    return true;
  }

  //---------------------------------------------------------------------------------
  bool tx_memory_pool::add_tx(const Transaction &tx, tx_verification_context &tvc, bool keeped_by_block, uint32_t height)
  {
    crypto::Hash h = NULL_HASH;
    size_t blobSize = 0;
    getObjectHash(tx, h, blobSize);
    return add_tx(tx, h, blobSize, tvc, keeped_by_block, height);
  }
  //---------------------------------------------------------------------------------
  bool tx_memory_pool::take_tx(const crypto::Hash &id, Transaction &tx, size_t &blobSize, uint64_t &fee)
  {
    std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);
    auto it = m_transactions.find(id);
    if (it == m_transactions.end())
    {
      return false;
    }

    auto &txd = *it;

    tx = txd.tx;
    blobSize = txd.blobSize;
    fee = txd.fee;

    removeTransaction(it);
    return true;
  }

  bool tx_memory_pool::getTransaction(const crypto::Hash &id, Transaction &tx)
  {
    std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);
    auto it = m_transactions.find(id);
    if (it == m_transactions.end())
    {
      return false;
    }

    auto &txd = *it;
    tx = txd.tx;

    return true;
  }

  //---------------------------------------------------------------------------------
  size_t tx_memory_pool::get_transactions_count() const
  {
    std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);
    return m_transactions.size();
  }
  //---------------------------------------------------------------------------------
  void tx_memory_pool::get_transactions(std::list<Transaction> &txs) const
  {
    std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);
    for (const auto &tx_vt : m_transactions)
    {
      txs.push_back(tx_vt.tx);
    }
  }
  //---------------------------------------------------------------------------------
  void tx_memory_pool::get_difference(const std::vector<crypto::Hash> &known_tx_ids, std::vector<crypto::Hash> &new_tx_ids, std::vector<crypto::Hash> &deleted_tx_ids) const
  {
    std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);
    std::unordered_set<crypto::Hash> ready_tx_ids;
    for (const auto &tx : m_transactions)
    {
      TransactionCheckInfo checkInfo(tx);
      if (is_transaction_ready_to_go(tx.tx, checkInfo))
      {
        ready_tx_ids.insert(tx.id);
      }
    }

    std::unordered_set<crypto::Hash> known_set(known_tx_ids.begin(), known_tx_ids.end());
    for (auto it = ready_tx_ids.begin(), e = ready_tx_ids.end(); it != e;)
    {
      auto known_it = known_set.find(*it);
      if (known_it != known_set.end())
      {
        known_set.erase(known_it);
        it = ready_tx_ids.erase(it);
      }
      else
      {
        ++it;
      }
    }

    new_tx_ids.assign(ready_tx_ids.begin(), ready_tx_ids.end());
    deleted_tx_ids.assign(known_set.begin(), known_set.end());
  }
  //---------------------------------------------------------------------------------
  bool tx_memory_pool::removeChainSpentTransactions()
  {
    bool somethingRemoved = false;
    {
      std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);

      std::vector<crypto::Hash> spentIds;
      spentIds.reserve(m_transactions.size());
      for (const auto &txd : m_transactions)
      {
        if (m_validator.haveSpentKeyImages(txd.tx))
        {
          spentIds.push_back(txd.id);
        }
      }

      somethingRemoved = removeTransactions(spentIds, "key image already spent");
    }

    if (somethingRemoved)
    {
      m_observerManager.notify(&ITxPoolObserver::txDeletedFromPool);
    }

    return true;
  }
  //---------------------------------------------------------------------------------
  bool tx_memory_pool::on_blockchain_inc(uint64_t /*new_block_height*/, const crypto::Hash & /*top_block_id*/)
  {
    return removeChainSpentTransactions();
  }
  //---------------------------------------------------------------------------------
  bool tx_memory_pool::on_blockchain_dec(uint64_t new_block_height, const crypto::Hash &top_block_id)
  {
    return true;
  }
  //---------------------------------------------------------------------------------
  bool tx_memory_pool::have_tx(const crypto::Hash &id) const
  {
    std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);
    if (m_transactions.count(id))
    {
      return true;
    }

    return false;
  }
  //---------------------------------------------------------------------------------
  void tx_memory_pool::lock() const
  {
    m_transactions_lock.lock();
  }
  //---------------------------------------------------------------------------------
  void tx_memory_pool::unlock() const
  {
    m_transactions_lock.unlock();
  }

  std::unique_lock<std::recursive_mutex> tx_memory_pool::obtainGuard() const
  {
    return std::unique_lock<std::recursive_mutex>(m_transactions_lock);
  }

  //---------------------------------------------------------------------------------
  bool tx_memory_pool::is_transaction_ready_to_go(const Transaction &tx, TransactionCheckInfo &txd) const
  {

    if (!m_validator.checkTransactionInputs(tx, txd.maxUsedBlock, txd.lastFailedBlock))
    {
      return false;
    }

    //if we here, transaction seems valid, but, anyway, check for key_images collisions with blockchain, just to be sure
    if (m_validator.haveSpentKeyImages(tx))
    {
      return false;
    }

    //transaction is ok.
    return true;
  }
  //---------------------------------------------------------------------------------
  Currency::DepositHeightLookup tx_memory_pool::depositHeightLookup() const
  {
    return [this](const MultisignatureInput &input, uint32_t &height) { return m_validator.getDepositCreationHeight(input, height); };
  }
  //---------------------------------------------------------------------------------
  bool tx_memory_pool::isTemplateCandidate(const TransactionDetails &txd, uint32_t height, const Currency::DepositHeightLookup &depositHeight) const
  {
    if (m_currency.isUpgradeV9Active(height) && !is_coinbase(txd.tx) && txd.tx.outputs.empty())
    {
      logger(WARNING, BRIGHT_YELLOW) << "Transaction " << txd.id << " has no outputs and will not be included in the block template";
      return false;
    }

    if (!m_currency.isTransactionFeeValid(txd.tx, height, nullptr, depositHeight))
    {
      logger(WARNING, BRIGHT_YELLOW) << "Transaction " << txd.id << " has insufficient fee and will not be included in the block template";
      return false;
    }

    if (m_currency.isUpgradeV9Active(height) && hasNonDecomposedKeyOutput(txd.tx))
    {
      logger(WARNING, BRIGHT_YELLOW) << "Transaction " << txd.id << " has non-decomposed key output amount and will not be included in the block template";
      return false;
    }

    std::string msigOutputError;
    if (!m_currency.checkMultisignatureOutputs(txd.tx, height, &msigOutputError))
    {
      logger(WARNING, BRIGHT_YELLOW) << "Transaction " << txd.id << " " << msigOutputError
                                     << " and will not be included in the block template";
      return false;
    }

    if (m_currency.checkTermZeroMultisigUnlock(txd.tx, height) != Currency::TermZeroMultisigUnlockStatus::Valid)
    {
      logger(DEBUGGING) << "Transaction " << txd.id << " with term-0 multisignature input is not unlocked for height " << height
                        << " and will not be included in the block template";
      return false;
    }

    uint64_t inputs_amount = m_currency.getTransactionAllInputsAmount(txd.tx, height, depositHeight);
    uint64_t outputs_amount = get_outs_money_amount(txd.tx);

    if (outputs_amount > inputs_amount)
    {
      logger(WARNING, BRIGHT_YELLOW) << "Transaction, with id " << txd.id << " uses more money than it has: uses " << m_currency.formatAmount(outputs_amount) << ", has " << m_currency.formatAmount(inputs_amount)
                                     << " and will not be included in the block template";
      return false;
    }

    return true;
  }
  //---------------------------------------------------------------------------------
  std::string tx_memory_pool::print_pool(bool short_format) const
  {
    std::stringstream ss;
    std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);
    for (const auto &txd : m_fee_index)
    {
      ss << "id: " << txd.id << std::endl;

      if (!short_format)
      {
        ss << storeToJson(txd.tx) << std::endl;
      }

      ss << "blobSize: " << txd.blobSize << std::endl
         << "fee: " << m_currency.formatAmount(txd.fee) << std::endl
         << "received: " << common::formatTimestamp(txd.receiveTime) << std::endl;

      auto ttlIt = m_ttlIndex.find(txd.id);
      if (ttlIt != m_ttlIndex.end())
      {
        ss << "TTL: " << common::formatTimestamp(static_cast<time_t>(ttlIt->second)) << std::endl;
      }
    }
    return ss.str();
  }
  //---------------------------------------------------------------------------------
  bool tx_memory_pool::fill_block_template(
      Block &bl,
      size_t median_size,
      size_t maxCumulativeSize,
      uint64_t already_generated_coins,
      size_t &total_size,
      uint64_t &fee,
      uint32_t &height)
  {
    removeChainSpentTransactions();

    std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);
    total_size = 0;
    fee = 0;
    size_t max_total_size = (125 * median_size) / 100 - m_currency.minerTxBlobReservedSize();
    max_total_size = std::min(max_total_size, maxCumulativeSize);
    const size_t reserved = m_currency.minerTxBlobReservedSize();
    const size_t penaltyFreeSize = median_size > reserved ? median_size - reserved : 0;

    BlockTemplate blockTemplate;
    const Currency::DepositHeightLookup depositHeight = depositHeightLookup();
    std::vector<crypto::Hash> ejectedIds;

    for (auto it = m_fee_index.begin(); it != m_fee_index.end(); ++it)
    {
      const auto &txd = *it;

      if (m_ttlIndex.count(txd.id) > 0)
      {
        continue;
      }

      if (m_currency.isUpgradeV9Active(height) && m_currency.coinbaseFeeOutputCount(fee + txd.fee) > MAX_COINBASE_OUTPUTS - 1)
      {
        if (txd.fee > m_currency.minimumFeeV2() && m_currency.coinbaseFeeOutputCount(txd.fee) > MAX_COINBASE_OUTPUTS - 1)
        {
          ejectedIds.push_back(txd.id);
        }
        continue;
      }

      if (!isTemplateCandidate(txd, height, depositHeight))
      {
        continue;
      }

      size_t blockSizeLimit = (txd.fee == 0) ? median_size : max_total_size;
      if (m_currency.isUpgradeV9Active(height) && Currency::penaltyCanSpreadFeeSum(fee + txd.fee))
      {
        blockSizeLimit = std::min(blockSizeLimit, penaltyFreeSize);
      }
      if (blockSizeLimit < total_size + txd.blobSize)
      {
        continue;
      }

      TransactionCheckInfo checkInfo(txd);
      bool ready = is_transaction_ready_to_go(txd.tx, checkInfo);

      if (ready && blockTemplate.addTransaction(txd.id, txd.tx))
      {
        total_size += txd.blobSize;
        fee += txd.fee;
        logger(DEBUGGING) << "Transaction " << txd.id << " included in the block template";
      }
      else
      {
        logger(DEBUGGING) << "Transaction " << txd.id << " was not included in the block template";
      }
    }

    if (removeTransactions(ejectedIds, "its fee cannot be paid in pretty coinbase outputs"))
    {
      m_observerManager.notify(&ITxPoolObserver::txDeletedFromPool);
    }

    bl.transactionHashes = blockTemplate.getTransactions();
    return true;
  }
  //---------------------------------------------------------------------------------
  bool tx_memory_pool::init(const std::string &config_folder)
  {
    std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);

    m_config_folder = config_folder;
    std::string state_file_path = config_folder + "/" + m_currency.txPoolFileName();
    boost::system::error_code ec;
    if (!boost::filesystem::exists(state_file_path, ec))
    {
      return true;
    }

    if (!loadFromBinaryFile(*this, state_file_path))
    {
      logger(ERROR) << "Failed to load memory pool from file " << state_file_path;

      m_transactions.clear();
      m_spent_key_images.clear();
      m_spentOutputs.clear();

      m_paymentIdIndex.clear();
      m_timestampIndex.clear();
      m_ttlIndex.clear();
      m_poolBlobBytes = 0;
    }
    else
    {
      buildIndices();
      recountPoolBlobBytes();
    }

    removeExpiredTransactions();

    // Ignore deserialization error
    return true;
  }
  //---------------------------------------------------------------------------------
  bool tx_memory_pool::deinit()
  {
    if (!tools::create_directories_if_necessary(m_config_folder))
    {
      logger(INFO) << "Failed to create data directory: " << m_config_folder;
      return false;
    }

    std::string state_file_path = m_config_folder + "/" + m_currency.txPoolFileName();

    if (!storeToBinaryFile(*this, state_file_path))
    {
      logger(INFO) << "Failed to serialize memory pool to file " << state_file_path;
    }

    m_paymentIdIndex.clear();
    m_timestampIndex.clear();
    m_ttlIndex.clear();

    return true;
  }

#define CURRENT_MEMPOOL_ARCHIVE_VER 1

  void serialize(cn::tx_memory_pool::TransactionDetails &td, ISerializer &s)
  {
    s(td.id, "id");
    s(td.blobSize, "blobSize");
    s(td.fee, "fee");
    s(td.tx, "tx");
    s(td.maxUsedBlock.height, "maxUsedBlock.height");
    s(td.maxUsedBlock.id, "maxUsedBlock.id");
    s(td.lastFailedBlock.height, "lastFailedBlock.height");
    s(td.lastFailedBlock.id, "lastFailedBlock.id");
    s(td.keptByBlock, "keptByBlock");
    s(reinterpret_cast<uint64_t &>(td.receiveTime), "receiveTime");
  }

  //---------------------------------------------------------------------------------
  void tx_memory_pool::serialize(ISerializer &s)
  {
    uint8_t version = CURRENT_MEMPOOL_ARCHIVE_VER;

    s(version, "version");

    if (version != CURRENT_MEMPOOL_ARCHIVE_VER)
    {
      return;
    }

    std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);

    if (s.type() == ISerializer::INPUT)
    {
      m_transactions.clear();
      m_poolBlobBytes = 0;
      readSequence<TransactionDetails>(std::inserter(m_transactions, m_transactions.end()), "transactions", s);
      recountPoolBlobBytes();
    }
    else
    {
      writeSequence<TransactionDetails>(m_transactions.begin(), m_transactions.end(), "transactions", s);
    }

    KV_MEMBER(m_spent_key_images);
    KV_MEMBER(m_spentOutputs);
    KV_MEMBER(m_recentlyDeletedTransactions);
  }

  //---------------------------------------------------------------------------------
  void tx_memory_pool::on_idle()
  {
    m_txCheckInterval.call([this]() { return removeExpiredTransactions(); });
  }

  //---------------------------------------------------------------------------------
  bool tx_memory_pool::removeExpiredTransactions()
  {
    bool somethingRemoved = false;
    {
      std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);

      uint64_t now = m_timeProvider.now();

      for (auto it = m_recentlyDeletedTransactions.begin(); it != m_recentlyDeletedTransactions.end();)
      {
        uint64_t elapsedTimeSinceDeletion = now - it->second;
        if (elapsedTimeSinceDeletion > m_currency.numberOfPeriodsToForgetTxDeletedFromPool() * m_currency.mempoolTxLiveTime())
        {
          it = m_recentlyDeletedTransactions.erase(it);
        }
        else
        {
          ++it;
        }
      }

      for (auto it = m_transactions.begin(); it != m_transactions.end();)
      {
        uint64_t txAge = now - it->receiveTime;
        bool remove = txAge > (it->keptByBlock ? m_currency.mempoolTxFromAltBlockLiveTime() : m_currency.mempoolTxLiveTime());

        auto ttlIt = m_ttlIndex.find(it->id);
        bool ttlExpired = (ttlIt != m_ttlIndex.end() && ttlIt->second <= now);

        if (remove || ttlExpired)
        {
          if (ttlExpired)
          {
            logger(INFO) << "Tx " << it->id << " removed from tx pool due to expired TTL, TTL : " << ttlIt->second;
          }
          else
          {
            logger(INFO) << "Tx " << it->id << " removed from tx pool due to outdated, age: " << txAge;
          }

          m_recentlyDeletedTransactions.emplace(it->id, now);
          it = removeTransaction(it);
          somethingRemoved = true;
        }
        else
        {
          ++it;
        }
      }
    }

    if (somethingRemoved)
    {
      m_observerManager.notify(&ITxPoolObserver::txDeletedFromPool);
    }

    return true;
  }

  tx_memory_pool::tx_container_t::iterator tx_memory_pool::removeTransaction(tx_memory_pool::tx_container_t::iterator i)
  {
    uint64_t bytes = static_cast<uint64_t>(i->blobSize);
    if (m_poolBlobBytes >= bytes)
    {
      m_poolBlobBytes -= bytes;
    }
    else
    {
      m_poolBlobBytes = 0;
    }

    removeTransactionInputs(i->id, i->tx, i->keptByBlock);
    m_paymentIdIndex.remove(i->tx);
    m_timestampIndex.remove(i->receiveTime, i->id);
    m_ttlIndex.erase(i->id);
    return m_transactions.erase(i);
  }

  bool tx_memory_pool::removeTransactions(const std::vector<crypto::Hash> &ids, const char *reason)
  {
    std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);
    bool somethingRemoved = false;
    for (const crypto::Hash &id : ids)
    {
      auto it = m_transactions.find(id);
      if (it == m_transactions.end())
      {
        continue;
      }

      logger(INFO) << "Tx " << id << " removed from tx pool: " << reason;
      removeTransaction(it);
      somethingRemoved = true;
    }
    return somethingRemoved;
  }

  bool tx_memory_pool::removeTransactionInputs(const crypto::Hash &tx_id, const Transaction &tx, bool keptByBlock)
  {
    for (const auto &in : tx.inputs)
    {
      if (in.type() == typeid(KeyInput))
      {
        const auto &txin = boost::get<KeyInput>(in);
        auto it = m_spent_key_images.find(txin.keyImage);
        if (!(it != m_spent_key_images.end()))
        {
          logger(ERROR, BRIGHT_RED) << "failed to find transaction input in key images. img=" << txin.keyImage << std::endl
                                    << "transaction id = " << tx_id;
          return false;
        }
        std::unordered_set<crypto::Hash> &key_image_set = it->second;
        if (!(!key_image_set.empty()))
        {
          logger(ERROR, BRIGHT_RED) << "empty key_image set, img=" << txin.keyImage << std::endl
                                    << "transaction id = " << tx_id;
          return false;
        }

        auto it_in_set = key_image_set.find(tx_id);
        if (!(it_in_set != key_image_set.end()))
        {
          logger(ERROR, BRIGHT_RED) << "transaction id not found in key_image set, img=" << txin.keyImage << std::endl
                                    << "transaction id = " << tx_id;
          return false;
        }
        key_image_set.erase(it_in_set);
        if (key_image_set.empty())
        {
          //it is now empty hash container for this key_image
          m_spent_key_images.erase(it);
        }
      }
      else if (in.type() == typeid(MultisignatureInput))
      {
        if (!keptByBlock)
        {
          const auto &msig = boost::get<MultisignatureInput>(in);
          auto output = GlobalOutput(msig.amount, msig.outputIndex);
          assert(m_spentOutputs.count(output));
          m_spentOutputs.erase(output);
        }
      }
    }

    return true;
  }

  //---------------------------------------------------------------------------------
  bool tx_memory_pool::addTransactionInputs(const crypto::Hash &id, const Transaction &tx, bool keptByBlock)
  {
    // should not fail
    for (const auto &in : tx.inputs)
    {
      if (in.type() == typeid(KeyInput))
      {
        const auto &txin = boost::get<KeyInput>(in);
        std::unordered_set<crypto::Hash> &kei_image_set = m_spent_key_images[txin.keyImage];
        if (!(keptByBlock || kei_image_set.size() == 0))
        {
          logger(ERROR, BRIGHT_RED)
              << "internal error: keptByBlock=" << keptByBlock
              << ",  kei_image_set.size()=" << kei_image_set.size() << ENDL
              << "txin.keyImage=" << txin.keyImage << ENDL << "tx_id=" << id;
          return false;
        }
        auto ins_res = kei_image_set.insert(id);
        if (!(ins_res.second))
        {
          logger(ERROR, BRIGHT_RED) << "internal error: try to insert duplicate iterator in key_image set";
          return false;
        }
      }
      else if (in.type() == typeid(MultisignatureInput))
      {
        if (!keptByBlock)
        {
          const auto &msig = boost::get<MultisignatureInput>(in);
          auto r = m_spentOutputs.insert(GlobalOutput(msig.amount, msig.outputIndex));
          (void)r;
          assert(r.second);
        }
      }
    }

    return true;
  }

  //---------------------------------------------------------------------------------
  bool tx_memory_pool::haveSpentInputs(const Transaction &tx) const
  {
    for (const auto &in : tx.inputs)
    {
      if (in.type() == typeid(KeyInput))
      {
        const auto &tokey_in = boost::get<KeyInput>(in);
        if (m_spent_key_images.count(tokey_in.keyImage))
        {
          return true;
        }
      }
      else if (in.type() == typeid(MultisignatureInput))
      {
        const auto &msig = boost::get<MultisignatureInput>(in);
        if (m_spentOutputs.count(GlobalOutput(msig.amount, msig.outputIndex)))
        {
          return true;
        }
      }
    }
    return false;
  }

  bool tx_memory_pool::addObserver(ITxPoolObserver *observer)
  {
    return m_observerManager.add(observer);
  }

  bool tx_memory_pool::removeObserver(ITxPoolObserver *observer)
  {
    return m_observerManager.remove(observer);
  }

  void tx_memory_pool::recountPoolBlobBytes()
  {
    m_poolBlobBytes = 0;
    for (const auto &tx : m_transactions)
    {
      m_poolBlobBytes += static_cast<uint64_t>(tx.blobSize);
    }
  }

  void tx_memory_pool::buildIndices()
  {
    std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);
    for (auto it = m_transactions.begin(); it != m_transactions.end(); it++)
    {
      m_paymentIdIndex.add(it->tx);
      m_timestampIndex.add(it->receiveTime, it->id);

      std::vector<TransactionExtraField> txExtraFields;
      parseTransactionExtra(it->tx.extra, txExtraFields);
      TransactionExtraTTL ttl;
      if (findTransactionExtraFieldByType(txExtraFields, ttl))
      {
        if (ttl.ttl != 0)
        {
          m_ttlIndex.emplace(std::make_pair(it->id, ttl.ttl));
        }
      }
    }
  }

  bool tx_memory_pool::getTransactionIdsByPaymentId(const crypto::Hash &paymentId, std::vector<crypto::Hash> &transactionIds)
  {
    std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);
    return m_paymentIdIndex.find(paymentId, transactionIds);
  }

  bool tx_memory_pool::getTransactionIdsByTimestamp(uint64_t timestampBegin, uint64_t timestampEnd, uint32_t transactionsNumberLimit, std::vector<crypto::Hash> &hashes, uint64_t &transactionsNumberWithinTimestamps)
  {
    std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);
    return m_timestampIndex.find(timestampBegin, timestampEnd, transactionsNumberLimit, hashes, transactionsNumberWithinTimestamps);
  }
  
  std::list<cn::tx_memory_pool::TransactionDetails> tx_memory_pool::getMemoryPool() const {
    std::lock_guard<std::recursive_mutex> lock(m_transactions_lock);
    std::list<tx_memory_pool::TransactionDetails> txs;
    for (const auto& txd : m_fee_index) {
      txs.push_back(txd);
    }
    return txs;
  }

} // namespace cn

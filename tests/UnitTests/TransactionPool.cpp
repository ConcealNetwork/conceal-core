// Copyright (c) 2012-2017 The Cryptonote developers
// Copyright (c) 2018-2023 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "gtest/gtest.h"

#include <algorithm>
#include <unordered_set>

#include <boost/filesystem/operations.hpp>

#include "SecureTempDirectory.h"

#include "Common/StringTools.h"
#include "CryptoNoteCore/Account.h"
#include "CryptoNoteCore/Blockchain.h"
#include "CryptoNoteCore/Checkpoints.h"
#include "CryptoNoteCore/CryptoNoteFormatUtils.h"
#include "CryptoNoteCore/CryptoNoteTools.h"
#include "CryptoNoteCore/Currency.h"
#include "CryptoNoteCore/TransactionExtra.h"
#include "CryptoNoteCore/TransactionPool.h"

#include <Logging/ConsoleLogger.h>
#include <Logging/LoggerGroup.h>

#include "TransactionApiHelpers.h"

using namespace cn;
using namespace cn;

class TransactionValidator : public cn::ITransactionValidator {
  bool checkTransactionInputs(const cn::Transaction& tx, BlockInfo& maxUsedBlock) override {
    return true;
  }

  bool checkTransactionInputs(const cn::Transaction& tx, BlockInfo& maxUsedBlock, BlockInfo& lastFailed) override {
    return true;
  }

  bool haveSpentKeyImages(const cn::Transaction& tx) override {
    return false;
  }

  bool checkTransactionSize(size_t blobSize) override {
    return true;
  }

  bool getDepositCreationHeight(const cn::MultisignatureInput& input, uint32_t& height) override {
    return false;
  }
};

class ChainSpentValidator : public TransactionValidator {
public:
  bool haveSpentKeyImages(const cn::Transaction& tx) override {
    for (const auto& input : tx.inputs) {
      if (input.type() == typeid(KeyInput) && spent.count(boost::get<KeyInput>(input).keyImage) > 0) {
        return true;
      }
    }
    return false;
  }

  std::unordered_set<crypto::KeyImage> spent;
};

class FakeTimeProvider : public ITimeProvider {
public:
  FakeTimeProvider(time_t currentTime = time(nullptr))
    : timeNow(currentTime) {}

  time_t timeNow;
  virtual time_t now() override { return timeNow; }
};


class TestTransactionGenerator {

public:

  TestTransactionGenerator(const cn::Currency& currency, size_t ringSize) :
    m_currency(currency),
    m_ringSize(ringSize),
    m_miners(ringSize),
    m_miner_txs(ringSize),
    m_public_keys(ringSize),
    m_public_key_ptrs(ringSize)
  {
    rv_acc.generate();
  }

  bool createSources() {

    size_t real_source_idx = m_ringSize / 2;

    std::vector<TransactionSourceEntry::OutputEntry> output_entries;
    for (uint32_t i = 0; i < m_ringSize; ++i)
    {
      m_miners[i].generate();

      if (!m_currency.constructMinerTx(0, 0, 0, 2, 0, m_miners[i].getAccountKeys().address, m_miner_txs[i])) {
        return false;
      }

      KeyOutput tx_out = boost::get<KeyOutput>(m_miner_txs[i].outputs[0].target);
      output_entries.push_back(std::make_pair(i, tx_out.key));
      m_public_keys[i] = tx_out.key;
      m_public_key_ptrs[i] = &m_public_keys[i];
    }

    m_source_amount = m_miner_txs[0].outputs[0].amount;

    TransactionSourceEntry source_entry;
    source_entry.amount = m_source_amount;
    source_entry.realTransactionPublicKey = getTransactionPublicKeyFromExtra(m_miner_txs[real_source_idx].extra);
    source_entry.realOutputIndexInTransaction = 0;
    source_entry.outputs.swap(output_entries);
    source_entry.realOutput = real_source_idx;

    m_sources.push_back(source_entry);

    m_realSenderKeys = m_miners[real_source_idx].getAccountKeys();

    return true;
  }

  void construct(uint64_t amount, uint64_t fee, size_t outputs, Transaction& tx) {
    
    std::vector<TransactionDestinationEntry> destinations;
    uint64_t amountPerOut = (amount - fee) / outputs;
    uint64_t lastAmount = amountPerOut + (amount - fee) % outputs;

    for (size_t i = 1; i < outputs; ++i) {
      destinations.emplace_back(amountPerOut, rv_acc.getAccountKeys().address);
    }
    destinations.emplace_back(lastAmount, rv_acc.getAccountKeys().address);
    crypto::SecretKey txSK;
    constructTransaction(m_realSenderKeys, m_sources, destinations, std::vector<uint8_t>(), tx, 0, m_logger, txSK);
  }

  std::vector<AccountBase> m_miners;
  std::vector<Transaction> m_miner_txs;
  std::vector<TransactionSourceEntry> m_sources;
  std::vector<crypto::PublicKey> m_public_keys;
  std::vector<const crypto::PublicKey*> m_public_key_ptrs;

  logging::LoggerGroup m_logger;
  const cn::Currency& m_currency;
  const size_t m_ringSize;
  AccountKeys m_realSenderKeys;
  uint64_t m_source_amount;
  AccountBase rv_acc;
};

class tx_pool : public ::testing::Test {
public:

  tx_pool() :
    currency(cn::CurrencyBuilder(logger).currency()) {}

protected:
  virtual void SetUp() override {
    m_configDir = unit_test::createSecureTempDirectory("test_data_");
  }

  virtual void TearDown() override {
    boost::system::error_code ignoredErrorCode;
    boost::filesystem::remove_all(m_configDir, ignoredErrorCode);
  }

protected:
  logging::ConsoleLogger logger;
  cn::Currency currency;
  boost::filesystem::path m_configDir;
};

namespace
{
  static const size_t textMaxCumulativeSize = std::numeric_limits<size_t>::max();

  void GenerateTransaction(const cn::Currency& currency, Transaction& tx, uint64_t fee, size_t outputs) {
    TestTransactionGenerator txGenerator(currency, 1);
    txGenerator.createSources();
    txGenerator.construct(txGenerator.m_source_amount, fee, outputs, tx);
  }

  template <typename Validator, typename TimeProvider>
  class TestPool : public tx_memory_pool {
  public:

    Validator validator;
    TimeProvider timeProvider;

    TestPool(const cn::Currency& currency, logging::ILogger& logger) :
      tx_memory_pool(currency, validator, timeProvider, logger) {}
  };

  class TxTestBase {
  public:
    TxTestBase(size_t ringSize) :
      m_currency(cn::CurrencyBuilder(m_logger).currency()),
      txGenerator(m_currency, ringSize),
      pool(m_currency, validator, m_time, m_logger)
    {
      txGenerator.createSources();
    }

    void construct(uint64_t fee, size_t outputs, Transaction& tx) {
      txGenerator.construct(txGenerator.m_source_amount, fee, outputs, tx);
    }

    logging::ConsoleLogger m_logger;
    cn::Currency m_currency;
    cn::RealTimeProvider m_time;
    TestTransactionGenerator txGenerator;
    TransactionValidator validator;
    tx_memory_pool pool;
  };

  void InitBlock(Block& bl, uint8_t majorVersion = BLOCK_MAJOR_VERSION_1) {
    bl.majorVersion = majorVersion;
    bl.minorVersion = 0;
    bl.nonce = 0;
    bl.timestamp = time(nullptr);
    bl.previousBlockHash = NULL_HASH;
  }

}

TEST_F(tx_pool, add_one_tx)
{
  TxTestBase test(1);
  Transaction tx;

  test.construct(test.m_currency.minimumFee(), 1, tx);

  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();

  ASSERT_TRUE(test.pool.add_tx(tx, tvc, false, 0));
  ASSERT_FALSE(tvc.m_verification_failed);
};

TEST_F(tx_pool, take_tx)
{
  TxTestBase test(1);
  Transaction tx;

  test.construct(test.m_currency.minimumFee(), 1, tx);

  auto txhash = getObjectHash(tx);

  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();

  ASSERT_TRUE(test.pool.add_tx(tx, tvc, false, 0));
  ASSERT_FALSE(tvc.m_verification_failed);

  Transaction txOut;
  size_t blobSize;
  uint64_t fee = 0;

  ASSERT_TRUE(test.pool.take_tx(txhash, txOut, blobSize, fee));
  ASSERT_EQ(fee, test.m_currency.minimumFee());
  ASSERT_EQ(tx, txOut);
};


TEST_F(tx_pool, double_spend_tx)
{
  TxTestBase test(1);
  Transaction tx, tx_double;

  test.construct(test.m_currency.minimumFee(), 1, tx);

  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();

  ASSERT_TRUE(test.pool.add_tx(tx, tvc, false, 0));
  ASSERT_FALSE(tvc.m_verification_failed);

  test.txGenerator.rv_acc.generate(); // generate new receiver address
  test.construct(test.m_currency.minimumFee(), 1, tx_double);

  ASSERT_FALSE(test.pool.add_tx(tx_double, tvc, false, 0));
  ASSERT_TRUE(tvc.m_verification_failed);
}

TEST_F(tx_pool, relayRejectedAtCountCap)
{
  cn::Currency limited = cn::CurrencyBuilder(logger).mempoolTxCountLimit(2).currency();
  TestPool<TransactionValidator, RealTimeProvider> pool(limited, logger);

  for (int i = 0; i < 2; ++i) {
    Transaction tx;
    GenerateTransaction(limited, tx, limited.minimumFee(), 1);
    tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
    ASSERT_TRUE(pool.add_tx(tx, tvc, false, 0));
    ASSERT_FALSE(tvc.m_verification_failed);
    ASSERT_TRUE(tvc.m_added_to_pool);
  }

  Transaction extra;
  GenerateTransaction(limited, extra, limited.minimumFee(), 1);
  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_FALSE(pool.add_tx(extra, tvc, false, 0));
  ASSERT_TRUE(tvc.m_verification_failed);
  ASSERT_FALSE(tvc.m_added_to_pool);
  ASSERT_FALSE(tvc.m_should_be_relayed);
  ASSERT_EQ(2u, pool.get_transactions_count());
}

TEST_F(tx_pool, relayRejectedAtByteCap)
{
  Transaction first;
  GenerateTransaction(currency, first, currency.minimumFee(), 1);
  size_t firstBytes = getObjectBinarySize(first);

  cn::Currency limited = cn::CurrencyBuilder(logger).mempoolTxBlobBytesLimit(firstBytes).currency();
  TestPool<TransactionValidator, RealTimeProvider> pool(limited, logger);

  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(first, tvc, false, 0));
  ASSERT_TRUE(tvc.m_added_to_pool);

  Transaction second;
  GenerateTransaction(currency, second, currency.minimumFee(), 1);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_FALSE(pool.add_tx(second, tvc, false, 0));
  ASSERT_TRUE(tvc.m_verification_failed);
  ASSERT_FALSE(tvc.m_added_to_pool);
  ASSERT_EQ(1u, pool.get_transactions_count());
}

TEST_F(tx_pool, keptByBlockAdmittedAtCountCap)
{
  cn::Currency limited = cn::CurrencyBuilder(logger).mempoolTxCountLimit(1).currency();
  TestPool<TransactionValidator, RealTimeProvider> pool(limited, logger);

  Transaction relayed;
  GenerateTransaction(limited, relayed, limited.minimumFee(), 1);
  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(relayed, tvc, false, 0));
  ASSERT_TRUE(tvc.m_added_to_pool);

  Transaction fromBlock;
  GenerateTransaction(limited, fromBlock, limited.minimumFee(), 1);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(fromBlock, tvc, true, 0));
  ASSERT_TRUE(tvc.m_added_to_pool);
  ASSERT_EQ(2u, pool.get_transactions_count());
}

TEST_F(tx_pool, relayAdmittedAfterTakeTx)
{
  cn::Currency limited = cn::CurrencyBuilder(logger).mempoolTxCountLimit(1).currency();
  TestPool<TransactionValidator, RealTimeProvider> pool(limited, logger);

  Transaction first;
  GenerateTransaction(limited, first, limited.minimumFee(), 1);
  crypto::Hash firstHash = getObjectHash(first);
  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(first, tvc, false, 0));

  Transaction taken;
  size_t blobSize = 0;
  uint64_t fee = 0;
  ASSERT_TRUE(pool.take_tx(firstHash, taken, blobSize, fee));
  ASSERT_EQ(0u, pool.get_transactions_count());

  Transaction second;
  GenerateTransaction(limited, second, limited.minimumFee(), 1);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(second, tvc, false, 0));
  ASSERT_TRUE(tvc.m_added_to_pool);
  ASSERT_EQ(1u, pool.get_transactions_count());
}

TEST_F(tx_pool, chainSpentRemovedOnBlockAndTemplate)
{
  ASSERT_EQ(static_cast<uint64_t>(60 * 60 * 12), currency.mempoolTxLiveTime());
  ASSERT_EQ(static_cast<uint64_t>(60 * 60 * 12), currency.mempoolTxFromAltBlockLiveTime());

  TestPool<ChainSpentValidator, FakeTimeProvider> pool(currency, logger);

  Transaction spentTx;
  Transaction keptTx;
  GenerateTransaction(currency, spentTx, currency.minimumFee(), 1);
  GenerateTransaction(currency, keptTx, currency.minimumFee(), 1);
  crypto::Hash spentHash = getObjectHash(spentTx);
  crypto::Hash keptHash = getObjectHash(keptTx);
  pool.validator.spent.insert(boost::get<KeyInput>(spentTx.inputs[0]).keyImage);

  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(spentTx, tvc, false, 0));
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(keptTx, tvc, false, 0));
  ASSERT_EQ(2u, pool.get_transactions_count());

  ASSERT_TRUE(pool.on_blockchain_inc(1, NULL_HASH));
  ASSERT_FALSE(pool.have_tx(spentHash));
  ASSERT_TRUE(pool.have_tx(keptHash));
  ASSERT_EQ(1u, pool.get_transactions_count());

  Transaction keptByBlockSpent;
  GenerateTransaction(currency, keptByBlockSpent, currency.minimumFee(), 1);
  crypto::Hash keptByBlockHash = getObjectHash(keptByBlockSpent);
  pool.validator.spent.insert(boost::get<KeyInput>(keptByBlockSpent.inputs[0]).keyImage);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(keptByBlockSpent, tvc, true, 0));
  ASSERT_EQ(2u, pool.get_transactions_count());

  Block bl;
  InitBlock(bl);
  size_t totalSize = 0;
  uint64_t txFee = 0;
  uint32_t height = 0;
  ASSERT_TRUE(pool.fill_block_template(bl, currency.blockGrantedFullRewardZone(), textMaxCumulativeSize, 0, totalSize, txFee, height));
  ASSERT_FALSE(pool.have_tx(keptByBlockHash));
  ASSERT_TRUE(pool.have_tx(keptHash));
  ASSERT_EQ(1u, bl.transactionHashes.size());
  ASSERT_EQ(keptHash, bl.transactionHashes[0]);
}

TEST_F(tx_pool, poolOnlyKeyImageConflictStays)
{
  TestPool<ChainSpentValidator, FakeTimeProvider> pool(currency, logger);

  Transaction first;
  Transaction second;
  GenerateTransaction(currency, first, currency.minimumFee(), 1);
  GenerateTransaction(currency, second, currency.minimumFee() * 2, 1);
  boost::get<KeyInput>(second.inputs[0]).keyImage = boost::get<KeyInput>(first.inputs[0]).keyImage;
  crypto::Hash secondHash = getObjectHash(second);

  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(first, tvc, false, 0));
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(second, tvc, true, 0));
  ASSERT_EQ(2u, pool.get_transactions_count());

  ASSERT_TRUE(pool.on_blockchain_inc(1, NULL_HASH));
  ASSERT_EQ(2u, pool.get_transactions_count());

  Block bl;
  InitBlock(bl);
  size_t totalSize = 0;
  uint64_t txFee = 0;
  uint32_t height = 0;
  ASSERT_TRUE(pool.fill_block_template(bl, currency.blockGrantedFullRewardZone(), textMaxCumulativeSize, 0, totalSize, txFee, height));
  ASSERT_EQ(2u, pool.get_transactions_count());
  ASSERT_EQ(1u, bl.transactionHashes.size());
  ASSERT_EQ(secondHash, bl.transactionHashes[0]);

  pool.validator.spent.insert(boost::get<KeyInput>(first.inputs[0]).keyImage);
  ASSERT_TRUE(pool.on_blockchain_inc(2, NULL_HASH));
  ASSERT_EQ(0u, pool.get_transactions_count());
}

TEST_F(tx_pool, fillblock_same_fee)
{
  TestPool<TransactionValidator, RealTimeProvider> pool(currency, logger);
  uint64_t fee = currency.minimumFee();

  std::unordered_map<crypto::Hash, std::unique_ptr<Transaction>> transactions;

  // generate transactions
  for (int i = 1; i <= 50; ++i) {
    TestTransactionGenerator txGenerator(currency, 1);
    txGenerator.createSources();

    std::unique_ptr<Transaction> txptr(new Transaction);
    Transaction& tx = *txptr;

    txGenerator.construct(txGenerator.m_source_amount, fee, i, tx);

    tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
    ASSERT_TRUE(pool.add_tx(tx, tvc, false, 0));
    ASSERT_TRUE(tvc.m_added_to_pool);

    transactions[getObjectHash(tx)] = std::move(txptr);
  }

  Block bl;

  InitBlock(bl);

  size_t totalSize = 0;
  uint64_t txFee = 0;
  uint64_t median = 5000;
  uint32_t height;
  ASSERT_TRUE(pool.fill_block_template(bl, median, textMaxCumulativeSize, 0, totalSize, txFee, height));
  ASSERT_TRUE(totalSize * 100 < median * 125);

  // now, check that the block is opimally filled
  // if fee is fixed, transactions with smaller number of outputs should be included

  size_t maxOuts = 0;

  for (const auto& th : bl.transactionHashes) {
    auto iter = transactions.find(th);
    ASSERT_TRUE(iter != transactions.end());

    size_t txouts = iter->second->outputs.size();

    if (txouts > maxOuts)
      maxOuts = txouts;
  }

  ASSERT_TRUE(maxOuts <= bl.transactionHashes.size());
}


TEST_F(tx_pool, fillblock_same_size)
{
  TestPool<TransactionValidator, RealTimeProvider> pool(currency, logger);

  const uint64_t fee = currency.minimumFee();
  const size_t totalTransactions = 50;

  std::unordered_map<crypto::Hash, std::unique_ptr<Transaction>> transactions;


  // generate transactions
  for (size_t i = 0; i <= totalTransactions; ++i) {

    TestTransactionGenerator txGenerator(currency, 1);
    txGenerator.createSources();

    std::unique_ptr<Transaction> txptr(new Transaction);
    Transaction& tx = *txptr;

    // interleave fee and fee*2
    txGenerator.construct(txGenerator.m_source_amount, fee + (fee * (i&1)), 1, tx);

    tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
    ASSERT_TRUE(pool.add_tx(tx, tvc, false, 0));
    ASSERT_TRUE(tvc.m_added_to_pool);

    transactions[getObjectHash(tx)] = std::move(txptr);
  }


  Block bl;

  InitBlock(bl);

  size_t totalSize = 0;
  uint64_t txFee = 0;
  uint64_t median = 5000;
  uint32_t height;
  ASSERT_TRUE(pool.fill_block_template(bl, median, textMaxCumulativeSize, 0, totalSize, txFee, height));
  ASSERT_TRUE(totalSize * 100 < median * 125);

  // check that fill_block_template prefers transactions with double fee

  size_t doubleFee = 0;

  for (auto& th : bl.transactionHashes) {

    auto iter = transactions.find(th);
    ASSERT_TRUE(iter != transactions.end());

    if (currency.getTransactionFee(*iter->second, 0, Currency::DepositHeightLookup()) > fee)
      ++doubleFee;
  }

  ASSERT_TRUE(doubleFee == std::min(bl.transactionHashes.size(), totalTransactions / 2));

}


TEST_F(tx_pool, cleanup_stale_tx)
{
  TestPool<TransactionValidator, FakeTimeProvider> pool(currency, logger);
  const uint64_t fee = currency.minimumFee();

  time_t startTime = pool.timeProvider.now();

  for (int i = 0; i < 3; ++i) {
    Transaction tx;
    GenerateTransaction(currency, tx, fee, 1);

    tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
    ASSERT_TRUE(pool.add_tx(tx, tvc, false, 0)); // main chain
    ASSERT_TRUE(tvc.m_added_to_pool);

    pool.timeProvider.timeNow += 60 * 60 * 2; // add 2 hours
  }

  for (int i = 0; i < 5; ++i) {
    Transaction tx;
    GenerateTransaction(currency, tx, fee, 1);

    tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
    ASSERT_TRUE(pool.add_tx(tx, tvc, true, 0)); // alternative chain
    ASSERT_TRUE(tvc.m_added_to_pool);

    pool.timeProvider.timeNow += 60 * 60 * 2; // add 2 hours
  }


  ASSERT_EQ(8, pool.get_transactions_count());

  pool.timeProvider.timeNow = startTime + currency.mempoolTxLiveTime() + 3*60*60;
  pool.on_idle(); // 2 transactions should be removed

  ASSERT_EQ(6, pool.get_transactions_count());

  pool.timeProvider.timeNow = startTime + currency.mempoolTxFromAltBlockLiveTime() + (3*2+3) * 60 * 60;
  pool.on_idle(); // all transactions from main chain and 2 transactions from altchain should be removed

  ASSERT_EQ(3, pool.get_transactions_count());
}

TEST_F(tx_pool, add_tx_after_cleanup)
{
  TestPool<TransactionValidator, FakeTimeProvider> pool(currency, logger);
  const uint64_t fee = currency.minimumFee();

  time_t startTime = pool.timeProvider.now();

  Transaction tx;
  GenerateTransaction(currency, tx, fee, 1);

  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(tx, tvc, false, 0)); // main chain
  ASSERT_TRUE(tvc.m_added_to_pool);

  uint64_t cleanupTime = startTime + currency.mempoolTxLiveTime() + 1;
  pool.timeProvider.timeNow = cleanupTime;
  pool.on_idle();

  pool.timeProvider.timeNow = cleanupTime + currency.numberOfPeriodsToForgetTxDeletedFromPool() * currency.mempoolTxLiveTime() + 1;
  pool.on_idle();

  ASSERT_EQ(0, pool.get_transactions_count());

  // add again
  ASSERT_TRUE(pool.add_tx(tx, tvc, false, 0)); // main chain
  ASSERT_TRUE(tvc.m_added_to_pool);

  ASSERT_EQ(1, pool.get_transactions_count());

}

TEST_F(tx_pool, RecentlyDeletedTransactionCannotBeAddedToTxPoolAgain) {
  TestPool<TransactionValidator, FakeTimeProvider> pool(currency, logger);

  uint64_t startTime = pool.timeProvider.now();

  Transaction tx;
  GenerateTransaction(currency, tx, currency.minimumFee(), 1);

  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(tx, tvc, false, 0));
  ASSERT_TRUE(tvc.m_added_to_pool);

  uint64_t deleteTime = startTime + currency.mempoolTxLiveTime() + 1;
  pool.timeProvider.timeNow = deleteTime;
  pool.on_idle();
  ASSERT_EQ(0, pool.get_transactions_count());

  // Try to add tx again
  ASSERT_TRUE(pool.add_tx(tx, tvc, false, 0));
  ASSERT_FALSE(tvc.m_added_to_pool);
  ASSERT_FALSE(tvc.m_should_be_relayed);
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_FALSE(tvc.m_verification_impossible);

  ASSERT_EQ(0, pool.get_transactions_count());
}

TEST_F(tx_pool, RecentlyDeletedTransactionCanBeAddedAgainAfterSomeTime) {
  TestPool<TransactionValidator, FakeTimeProvider> pool(currency, logger);

  uint64_t startTime = pool.timeProvider.now();

  Transaction tx;
  GenerateTransaction(currency, tx, currency.minimumFee(), 1);

  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(tx, tvc, false, 0));
  ASSERT_TRUE(tvc.m_added_to_pool);

  uint64_t deleteTime = startTime + currency.mempoolTxLiveTime() + 1;
  pool.timeProvider.timeNow = deleteTime;
  pool.on_idle();
  ASSERT_EQ(0, pool.get_transactions_count());

  uint64_t forgetDeletedTxTime = deleteTime + currency.numberOfPeriodsToForgetTxDeletedFromPool() * currency.mempoolTxLiveTime() + 1;
  pool.timeProvider.timeNow = forgetDeletedTxTime;
  pool.on_idle();

  // Try to add tx again
  ASSERT_TRUE(pool.add_tx(tx, tvc, false, 0));
  ASSERT_TRUE(tvc.m_added_to_pool);
  ASSERT_TRUE(tvc.m_should_be_relayed);
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_FALSE(tvc.m_verification_impossible);

  ASSERT_EQ(1, pool.get_transactions_count());
}

TEST_F(tx_pool, RecentlyDeletedTransactionCanBeAddedToTxPoolIfItIsReceivedInBlock) {
  TestPool<TransactionValidator, FakeTimeProvider> pool(currency, logger);

  uint64_t startTime = pool.timeProvider.now();

  Transaction tx;
  GenerateTransaction(currency, tx, currency.minimumFee(), 1);

  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(tx, tvc, false, 0));
  ASSERT_TRUE(tvc.m_added_to_pool);

  uint64_t deleteTime = startTime + currency.mempoolTxLiveTime() + 1;
  pool.timeProvider.timeNow = deleteTime;
  pool.on_idle();
  ASSERT_EQ(0, pool.get_transactions_count());

  // Try to add tx again
  ASSERT_TRUE(pool.add_tx(tx, tvc, true, 0));
  ASSERT_TRUE(tvc.m_added_to_pool);
  ASSERT_TRUE(tvc.m_should_be_relayed);
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_FALSE(tvc.m_verification_impossible);

  ASSERT_EQ(1, pool.get_transactions_count());
}

TEST_F(tx_pool, OldTransactionIsDeletedDuringTxPoolInitialization) {
  TransactionValidator validator;
  FakeTimeProvider timeProvider;
  std::unique_ptr<tx_memory_pool> pool(new tx_memory_pool(currency, validator, timeProvider, logger));
  ASSERT_TRUE(pool->init(m_configDir.string()));

  uint64_t startTime = timeProvider.now();

  Transaction tx;
  GenerateTransaction(currency, tx, currency.minimumFee(), 1);

  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool->add_tx(tx, tvc, false, 0));
  ASSERT_TRUE(tvc.m_added_to_pool);

  ASSERT_TRUE(pool->deinit());
  pool.reset();

  uint64_t deleteTime = startTime + currency.mempoolTxLiveTime() + 1;
  timeProvider.timeNow = deleteTime;

  pool.reset(new tx_memory_pool(currency, validator, timeProvider, logger));
  ASSERT_TRUE(pool->init(m_configDir.string()));
  ASSERT_EQ(0, pool->get_transactions_count());
}

TEST_F(tx_pool, TransactionThatWasDeletedLongAgoIsForgottenDuringTxPoolInitialization) {
  TransactionValidator validator;
  FakeTimeProvider timeProvider;
  std::unique_ptr<tx_memory_pool> pool(new tx_memory_pool(currency, validator, timeProvider, logger));
  ASSERT_TRUE(pool->init(m_configDir.string()));

  uint64_t startTime = timeProvider.now();

  Transaction tx;
  GenerateTransaction(currency, tx, currency.minimumFee(), 1);

  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool->add_tx(tx, tvc, false, 0));
  ASSERT_TRUE(tvc.m_added_to_pool);

  uint64_t deleteTime = startTime + currency.mempoolTxLiveTime() + 1;
  timeProvider.timeNow = deleteTime;
  pool->on_idle();
  ASSERT_EQ(0, pool->get_transactions_count());

  ASSERT_TRUE(pool->deinit());
  pool.reset();

  uint64_t forgetDeletedTxTime = deleteTime + currency.numberOfPeriodsToForgetTxDeletedFromPool() * currency.mempoolTxLiveTime() + 1;
  timeProvider.timeNow = forgetDeletedTxTime;

  pool.reset(new tx_memory_pool(currency, validator, timeProvider, logger));
  ASSERT_TRUE(pool->init(m_configDir.string()));

  // Try to add tx again
  ASSERT_TRUE(pool->add_tx(tx, tvc, false, 0));
  ASSERT_TRUE(tvc.m_added_to_pool);
  ASSERT_TRUE(tvc.m_should_be_relayed);
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_FALSE(tvc.m_verification_impossible);

  ASSERT_EQ(1, pool->get_transactions_count());
}

TEST_F(tx_pool, RecentlyDeletedTxInfoIsSerializedAndDeserialized) {
  TransactionValidator validator;
  FakeTimeProvider timeProvider;
  std::unique_ptr<tx_memory_pool> pool(new tx_memory_pool(currency, validator, timeProvider, logger));
  ASSERT_TRUE(pool->init(m_configDir.string()));

  uint64_t startTime = timeProvider.now();

  Transaction tx;
  GenerateTransaction(currency, tx, currency.minimumFee(), 1);

  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool->add_tx(tx, tvc, false, 0));
  ASSERT_TRUE(tvc.m_added_to_pool);

  uint64_t deleteTime = startTime + currency.mempoolTxLiveTime() + 1;
  timeProvider.timeNow = deleteTime;
  pool->on_idle();
  ASSERT_EQ(0, pool->get_transactions_count());

  ASSERT_TRUE(pool->deinit());

  pool.reset(new tx_memory_pool(currency, validator, timeProvider, logger));
  ASSERT_TRUE(pool->init(m_configDir.string()));

  uint64_t timeBeforeCleanupDeletedTx = deleteTime + currency.numberOfPeriodsToForgetTxDeletedFromPool() * currency.mempoolTxLiveTime();
  timeProvider.timeNow = timeBeforeCleanupDeletedTx;
  pool->on_idle();

  ASSERT_TRUE(pool->add_tx(tx, tvc, false, 0));
  ASSERT_FALSE(tvc.m_added_to_pool);
  ASSERT_FALSE(tvc.m_should_be_relayed);
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_FALSE(tvc.m_verification_impossible);

  ASSERT_EQ(0, pool->get_transactions_count());

  timeProvider.timeNow = timeBeforeCleanupDeletedTx + 61;
  pool->on_idle();

  // Try to add tx again
  ASSERT_TRUE(pool->add_tx(tx, tvc, false, 0));
  ASSERT_TRUE(tvc.m_added_to_pool);
  ASSERT_TRUE(tvc.m_should_be_relayed);
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_FALSE(tvc.m_verification_impossible);

  ASSERT_EQ(1, pool->get_transactions_count());
}

TEST_F(tx_pool, TxPoolAcceptsValidFusionTransaction) {
  TransactionValidator validator;
  FakeTimeProvider timeProvider;
  std::unique_ptr<tx_memory_pool> pool(new tx_memory_pool(currency, validator, timeProvider, logger));
  ASSERT_TRUE(pool->init(m_configDir.string()));

  FusionTransactionBuilder builder(currency, 10 * currency.defaultDustThreshold());
  auto tx = builder.buildTx();
  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();

  ASSERT_TRUE(pool->add_tx(tx, tvc, false, 0));
  ASSERT_TRUE(tvc.m_added_to_pool);
  ASSERT_TRUE(tvc.m_should_be_relayed);
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_FALSE(tvc.m_verification_impossible);
}

TEST_F(tx_pool, TxPoolDoesNotAcceptInvalidFusionTransaction) {
  TransactionValidator validator;
  FakeTimeProvider timeProvider;
  std::unique_ptr<tx_memory_pool> pool(new tx_memory_pool(currency, validator, timeProvider, logger));
  ASSERT_TRUE(pool->init(m_configDir.string()));

  FusionTransactionBuilder builder(currency, 10 * currency.defaultDustThreshold());
  builder.setInputCount(currency.fusionTxMinInputCount() - 1);
  auto tx = builder.buildTx();
  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();

  ASSERT_FALSE(pool->add_tx(tx, tvc, false, 0));
  ASSERT_FALSE(tvc.m_added_to_pool);
  ASSERT_FALSE(tvc.m_should_be_relayed);
  ASSERT_TRUE(tvc.m_verification_failed);
  ASSERT_FALSE(tvc.m_verification_impossible);
}

namespace {

const size_t TEST_FUSION_TX_COUNT_PER_BLOCK = 3;
const size_t TEST_TX_COUNT_UP_TO_MEDIAN = 10;
const size_t TEST_MAX_TX_COUNT_PER_BLOCK = 125 * TEST_TX_COUNT_UP_TO_MEDIAN / 100;
const size_t TEST_TRANSACTION_SIZE = 2000;
const size_t TEST_FUSION_TX_MAX_SIZE = TEST_FUSION_TX_COUNT_PER_BLOCK * TEST_TRANSACTION_SIZE;
const size_t TEST_MINER_TX_BLOB_RESERVED_SIZE = 600;
const size_t TEST_MEDIAN_SIZE = TEST_TX_COUNT_UP_TO_MEDIAN * TEST_TRANSACTION_SIZE + TEST_MINER_TX_BLOB_RESERVED_SIZE;

Transaction createTestFusionTransaction(const Currency& currency) {
  FusionTransactionBuilder builder(currency, 30 * currency.defaultDustThreshold());
  return builder.createFusionTransactionBySize(TEST_TRANSACTION_SIZE);
}

Transaction createTestOrdinaryTransactionWithExtra(const Currency& currency, size_t extraSize) {
  TestTransactionBuilder builder;
  if (extraSize != 0) {
    builder.appendExtra(BinaryArray(extraSize, 0));
  }

  builder.addTestInput(100 * currency.minimumFee());
  builder.addTestKeyOutput(99 * currency.minimumFee(), 0);
  return convertTx(*builder.build());
}

Transaction createTestOrdinaryTransaction(const Currency& currency) {
  auto tx = createTestOrdinaryTransactionWithExtra(currency, 0);
  size_t realSize = getObjectBinarySize(tx);
  if (realSize < TEST_TRANSACTION_SIZE) {
    size_t extraSize = TEST_TRANSACTION_SIZE - realSize;
    tx = createTestOrdinaryTransactionWithExtra(currency, extraSize);

    realSize = getObjectBinarySize(tx);
    if (realSize > TEST_TRANSACTION_SIZE) {
      extraSize -= realSize - TEST_TRANSACTION_SIZE;
      tx = createTestOrdinaryTransactionWithExtra(currency, extraSize);
    }
  }

  return tx;
}

class TxPool_FillBlockTemplate : public tx_pool {
public:
  TxPool_FillBlockTemplate() :
    tx_pool() {
    currency = cn::CurrencyBuilder(logger).fusionTxMaxSize(TEST_FUSION_TX_MAX_SIZE).blockGrantedFullRewardZone(TEST_MEDIAN_SIZE).currency();
  }

  void doTest(size_t poolOrdinaryTxCount, size_t poolFusionTxCount, size_t expectedBlockOrdinaryTxCount, size_t expectedBlockFusionTxCount) {
    TransactionValidator validator;
    FakeTimeProvider timeProvider;
    std::unique_ptr<tx_memory_pool> pool(new tx_memory_pool(currency, validator, timeProvider, logger));
    ASSERT_TRUE(pool->init(m_configDir.string()));

    std::unordered_map<crypto::Hash, Transaction> ordinaryTxs;
    for (size_t i = 0; i < poolOrdinaryTxCount; ++i) {
      auto tx = createTestOrdinaryTransaction(currency);
      ordinaryTxs.emplace(getObjectHash(tx), std::move(tx));
    }

    std::unordered_map<crypto::Hash, Transaction> fusionTxs;
    for (size_t i = 0; i < poolFusionTxCount; ++i) {
      auto tx = createTestFusionTransaction(currency);
      fusionTxs.emplace(getObjectHash(tx), std::move(tx));
    }

    for (const auto& pair : ordinaryTxs) {
      tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
      ASSERT_TRUE(pool->add_tx(pair.second, tvc, false, 0));
    }

    for (const auto& pair : fusionTxs) {
      tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
      ASSERT_TRUE(pool->add_tx(pair.second, tvc, false, 0));
    }

    Block block;
    size_t totalSize;
    uint64_t totalFee;
    uint32_t height;
    ASSERT_TRUE(pool->fill_block_template(block, currency.blockGrantedFullRewardZone(), std::numeric_limits<size_t>::max(), 0, totalSize, totalFee, height));

    size_t fusionTxCount = 0;
    size_t ordinaryTxCount = 0;
    for (const auto& txHash : block.transactionHashes) {
      if (fusionTxs.count(txHash) > 0) {
        ++fusionTxCount;
      } else {
        ++ordinaryTxCount;
      }
    }

    ASSERT_EQ(expectedBlockOrdinaryTxCount, ordinaryTxCount);
    ASSERT_EQ(expectedBlockFusionTxCount, fusionTxCount);
  }
};

}

TEST_F(TxPool_FillBlockTemplate, TxPoolAddsFusionTransactionsToBlockTemplateNoMoreThanLimit) {
  ASSERT_NO_FATAL_FAILURE(doTest(TEST_MAX_TX_COUNT_PER_BLOCK,
    TEST_MAX_TX_COUNT_PER_BLOCK,
    TEST_MAX_TX_COUNT_PER_BLOCK - TEST_FUSION_TX_COUNT_PER_BLOCK,
    TEST_FUSION_TX_COUNT_PER_BLOCK));
}

TEST_F(TxPool_FillBlockTemplate, TxPoolAddsFusionTransactionsUpToMedianAfterOrdinaryTransactions) {
  static_assert(TEST_MAX_TX_COUNT_PER_BLOCK > 2, "TEST_MAX_TX_COUNT_PER_BLOCK > 2");
  ASSERT_NO_FATAL_FAILURE(doTest(2, TEST_MAX_TX_COUNT_PER_BLOCK, 2, TEST_TX_COUNT_UP_TO_MEDIAN - 2));
}

TEST_F(TxPool_FillBlockTemplate, TxPoolAddsFusionTransactionsUpToMedianIfThereAreNoOrdinaryTransactions) {
  ASSERT_NO_FATAL_FAILURE(doTest(0, TEST_MAX_TX_COUNT_PER_BLOCK, 0, TEST_TX_COUNT_UP_TO_MEDIAN));
}

TEST_F(TxPool_FillBlockTemplate, TxPoolContinuesToAddOrdinaryTransactionsUpTo125PerCentOfMedianAfterAddingFusionTransactions) {
  size_t fusionTxCount = TEST_FUSION_TX_COUNT_PER_BLOCK - 1;
  ASSERT_NO_FATAL_FAILURE(doTest(TEST_MAX_TX_COUNT_PER_BLOCK,
    fusionTxCount,
    TEST_MAX_TX_COUNT_PER_BLOCK - fusionTxCount,
    fusionTxCount));
}

TEST(UpgradeV9ZeroOutputs, BlockchainRejectsZeroOutputAtAndAboveV9) {
  const uint32_t v9Height = 1000;
  logging::ConsoleLogger logger;
  Currency currency = CurrencyBuilder(logger).upgradeHeightV9(v9Height).currency();
  TransactionValidator validator;
  FakeTimeProvider timeProvider;
  tx_memory_pool pool(currency, validator, timeProvider, logger);
  Blockchain blockchain(currency, pool, logger, false, false);

  Transaction zeroOutTx = boost::value_initialized<Transaction>();
  zeroOutTx.version = TRANSACTION_VERSION_1;
  KeyInput keyIn = boost::value_initialized<KeyInput>();
  keyIn.amount = currency.minimumFeeV2();
  keyIn.outputIndexes = {0};
  zeroOutTx.inputs.push_back(keyIn);
  zeroOutTx.signatures.push_back(std::vector<crypto::Signature>(1));

  ASSERT_TRUE(blockchain.check_tx_outputs(zeroOutTx, v9Height - 1));
  ASSERT_FALSE(blockchain.check_tx_outputs(zeroOutTx, v9Height));
  ASSERT_FALSE(blockchain.check_tx_outputs(zeroOutTx, v9Height + 1));

  // Coinbase is excluded from the non-coinbase zero-output rule.
  Transaction coinbaseTx = boost::value_initialized<Transaction>();
  coinbaseTx.version = TRANSACTION_VERSION_1;
  coinbaseTx.inputs.push_back(BaseInput{v9Height});
  ASSERT_TRUE(blockchain.check_tx_outputs(coinbaseTx, v9Height));

  // Non-coinbase transaction with a valid key output stays accepted at V9.
  Transaction validTx = zeroOutTx;
  crypto::PublicKey outKey;
  crypto::SecretKey outSecret;
  crypto::generate_keys(outKey, outSecret);
  validTx.outputs.push_back(TransactionOutput{1000, KeyOutput{outKey}});
  ASSERT_TRUE(blockchain.check_tx_outputs(validTx, v9Height));
}

TEST(UpgradeV9ZeroOutputs, PoolAdmissionTemplateAndReorgSafety) {
  const uint32_t v9Height = 1000;
  logging::ConsoleLogger logger;
  Currency currency = CurrencyBuilder(logger).upgradeHeightV9(v9Height).currency();
  TransactionValidator validator;
  FakeTimeProvider timeProvider;
  tx_memory_pool pool(currency, validator, timeProvider, logger);

  auto makeZeroOutTx = [&](uint8_t tag) {
    Transaction tx = boost::value_initialized<Transaction>();
    tx.version = TRANSACTION_VERSION_1;
    KeyInput in = boost::value_initialized<KeyInput>();
    in.amount = currency.minimumFeeV2();
    in.outputIndexes = {0};
    in.keyImage.data[0] = tag;
    tx.inputs.push_back(in);
    tx.signatures.push_back(std::vector<crypto::Signature>(1));
    return tx;
  };

  // Pre-V9 admission succeeds.
  Transaction preV9Tx = makeZeroOutTx(1);
  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(preV9Tx, tvc, false, v9Height - 1));
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_TRUE(tvc.m_added_to_pool);

  // Template at V9 - 1 includes the pre-V9 zero-output tx.
  Block preBlock;
  size_t totalSize = 0;
  uint64_t totalFee = 0;
  uint32_t preHeight = v9Height - 1;
  ASSERT_TRUE(pool.fill_block_template(preBlock, currency.blockGrantedFullRewardZone(),
    std::numeric_limits<size_t>::max(), 0, totalSize, totalFee, preHeight));
  ASSERT_EQ(1u, preBlock.transactionHashes.size());

  // Template at V9 skips the pre-V9 zero-output tx so miners do not build invalid V9 blocks.
  Block v9Block;
  uint32_t atV9Height = v9Height;
  ASSERT_TRUE(pool.fill_block_template(v9Block, currency.blockGrantedFullRewardZone(),
    std::numeric_limits<size_t>::max(), 0, totalSize, totalFee, atV9Height));
  ASSERT_TRUE(v9Block.transactionHashes.empty());

  // Direct admission at V9 rejects a new zero-output tx.
  Transaction atV9Tx = makeZeroOutTx(2);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_FALSE(pool.add_tx(atV9Tx, tvc, false, v9Height));
  ASSERT_TRUE(tvc.m_verification_failed);
  ASSERT_FALSE(tvc.m_added_to_pool);

  // Reorg rollback (keptByBlock = true) stays accepted so saveTransactions never throws.
  Transaction reorgTx = makeZeroOutTx(3);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(reorgTx, tvc, true, v9Height));
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_TRUE(tvc.m_added_to_pool);
}

TEST(UpgradeV9TermZeroFee, CurrencyEnforcesMinFeeV2OnlyOnTermZeroMultisigAtV9) {
  const uint32_t v9Height = 1000;
  logging::ConsoleLogger logger;
  Currency currency = CurrencyBuilder(logger).upgradeHeightV9(v9Height).currency();

  auto makeMultisigSpend = [](uint64_t inAmount, uint64_t outAmount, uint32_t term, uint32_t outputIndex) {
    Transaction tx = boost::value_initialized<Transaction>();
    tx.version = TRANSACTION_VERSION_2;
    tx.inputs.push_back(MultisignatureInput{inAmount, 1, outputIndex, term});
    if (outAmount > 0) {
      crypto::PublicKey outKey;
      crypto::SecretKey outSecret;
      crypto::generate_keys(outKey, outSecret);
      tx.outputs.push_back(TransactionOutput{outAmount, KeyOutput{outKey}});
    }
    tx.signatures.push_back(std::vector<crypto::Signature>(1));
    return tx;
  };

  // Pure term==0 multisig spend with fee == 0 and fee == minimumFeeV2 - 1.
  Transaction zeroFeeTx = makeMultisigSpend(10000, 10000, 0, 1);
  Transaction belowFloorTx = makeMultisigSpend(10000, 10000 - (currency.minimumFeeV2() - 1), 0, 2);
  uint64_t fee = 0;

  ASSERT_TRUE(currency.isTransactionFeeValid(zeroFeeTx, v9Height - 1, &fee, Currency::DepositHeightLookup()));
  ASSERT_EQ(0u, fee);
  ASSERT_FALSE(currency.isTransactionFeeValid(zeroFeeTx, v9Height, &fee, Currency::DepositHeightLookup()));
  ASSERT_FALSE(currency.isTransactionFeeValid(zeroFeeTx, v9Height + 1, &fee, Currency::DepositHeightLookup()));

  ASSERT_TRUE(currency.isTransactionFeeValid(belowFloorTx, v9Height - 1, &fee, Currency::DepositHeightLookup()));
  ASSERT_EQ(currency.minimumFeeV2() - 1, fee);
  ASSERT_FALSE(currency.isTransactionFeeValid(belowFloorTx, v9Height, &fee, Currency::DepositHeightLookup()));

  // Pure term==0 multisig spend meeting or exceeding minimumFeeV2 passes at V9.
  Transaction exactFloorTx = makeMultisigSpend(10000, 10000 - currency.minimumFeeV2(), 0, 3);
  Transaction aboveFloorTx = makeMultisigSpend(10000, 10000 - (2 * currency.minimumFeeV2()), 0, 4);
  ASSERT_TRUE(currency.isTransactionFeeValid(exactFloorTx, v9Height, &fee, Currency::DepositHeightLookup()));
  ASSERT_EQ(currency.minimumFeeV2(), fee);
  ASSERT_TRUE(currency.isTransactionFeeValid(aboveFloorTx, v9Height, &fee, Currency::DepositHeightLookup()));
  ASSERT_EQ(2 * currency.minimumFeeV2(), fee);

  // Mixed KeyInput + term==0 MultisignatureInput still requires minimumFeeV2 at V9.
  Transaction mixedKeyAndTermZero = makeMultisigSpend(5000, 10000, 0, 5);
  KeyInput keyIn = boost::value_initialized<KeyInput>();
  keyIn.amount = 5000;
  keyIn.outputIndexes = {0};
  mixedKeyAndTermZero.inputs.push_back(keyIn);
  mixedKeyAndTermZero.signatures.push_back(std::vector<crypto::Signature>(1));
  ASSERT_TRUE(currency.isTransactionFeeValid(mixedKeyAndTermZero, v9Height - 1, &fee, Currency::DepositHeightLookup()));
  ASSERT_FALSE(currency.isTransactionFeeValid(mixedKeyAndTermZero, v9Height, &fee, Currency::DepositHeightLookup()));

  // Deposit withdrawal (term != 0) keeps current fee path, including MINIMUM_FEE shortcut when outputs > inputs.
  Transaction depositWithdraw = makeMultisigSpend(10000, 12000, 21900, 6);
  ASSERT_TRUE(currency.isTransactionFeeValid(depositWithdraw, v9Height, &fee, Currency::DepositHeightLookup()));
  ASSERT_EQ(parameters::MINIMUM_FEE, fee);

  // Mixed term!=0 and term==0 multisig inputs is a deposit withdrawal -> keeps current fee path.
  Transaction mixedWithdraw = depositWithdraw;
  mixedWithdraw.inputs.push_back(MultisignatureInput{5000, 1, 7, 0});
  mixedWithdraw.signatures.push_back(std::vector<crypto::Signature>(1));
  ASSERT_TRUE(currency.isTransactionFeeValid(mixedWithdraw, v9Height, &fee, Currency::DepositHeightLookup()));

  // Key-only 0-fee transaction (e.g. fusion / TTL) stays accepted at V9.
  Transaction keyOnlyZeroFee = boost::value_initialized<Transaction>();
  keyOnlyZeroFee.version = TRANSACTION_VERSION_1;
  keyOnlyZeroFee.inputs.push_back(keyIn);
  keyOnlyZeroFee.outputs.push_back(TransactionOutput{5000, KeyOutput{}});
  keyOnlyZeroFee.signatures.push_back(std::vector<crypto::Signature>(1));
  ASSERT_TRUE(currency.isTransactionFeeValid(keyOnlyZeroFee, v9Height, &fee, Currency::DepositHeightLookup()));
  ASSERT_EQ(0u, fee);
}

TEST(UpgradeV9TermZeroFee, PoolAdmissionRelayTemplateAndReorgSafety) {
  const uint32_t v8Height = 100;
  const uint32_t v9Height = 1000;
  logging::ConsoleLogger logger;
  Currency currency = CurrencyBuilder(logger)
    .upgradeHeightV8(v8Height)
    .upgradeHeightV9(v9Height)
    .currency();
  TransactionValidator validator;
  FakeTimeProvider timeProvider;
  tx_memory_pool pool(currency, validator, timeProvider, logger);

  auto makeTermZeroTx = [](uint64_t inAmount, uint64_t fee, uint32_t outputIndex) {
    Transaction tx = boost::value_initialized<Transaction>();
    tx.version = TRANSACTION_VERSION_2;
    tx.inputs.push_back(MultisignatureInput{inAmount, 1, outputIndex, 0});
    crypto::PublicKey outKey;
    crypto::SecretKey outSecret;
    crypto::generate_keys(outKey, outSecret);
    tx.outputs.push_back(TransactionOutput{inAmount - fee, KeyOutput{outKey}});
    tx.signatures.push_back(std::vector<crypto::Signature>(1));
    return tx;
  };

  // Pre-V9: 0-fee term==0 multisig spend is admitted, relayed, and included in V9 - 1 template.
  Transaction preV9ZeroFee = makeTermZeroTx(10000, 0, 1);
  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(preV9ZeroFee, tvc, false, v9Height - 1));
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_TRUE(tvc.m_added_to_pool);
  ASSERT_TRUE(tvc.m_should_be_relayed);

  Block preBlock;
  size_t totalSize = 0;
  uint64_t totalFee = 0;
  uint32_t preHeight = v9Height - 1;
  ASSERT_TRUE(pool.fill_block_template(preBlock, currency.blockGrantedFullRewardZone(),
    std::numeric_limits<size_t>::max(), 0, totalSize, totalFee, preHeight));
  ASSERT_EQ(1u, preBlock.transactionHashes.size());

  // At V9: template skips the pre-V9 0-fee term==0 spend.
  Block v9Block;
  uint32_t atV9Height = v9Height;
  ASSERT_TRUE(pool.fill_block_template(v9Block, currency.blockGrantedFullRewardZone(),
    std::numeric_limits<size_t>::max(), 0, totalSize, totalFee, atV9Height));
  ASSERT_TRUE(v9Block.transactionHashes.empty());

  // At V9: new 0-fee term==0 spend is rejected at pool admission with m_tx_fee_too_small.
  Transaction atV9ZeroFee = makeTermZeroTx(10000, 0, 2);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_FALSE(pool.add_tx(atV9ZeroFee, tvc, false, v9Height));
  ASSERT_TRUE(tvc.m_verification_failed);
  ASSERT_TRUE(tvc.m_tx_fee_too_small);
  ASSERT_FALSE(tvc.m_added_to_pool);

  // At V9: term==0 spend paying minimumFeeV2 or above is admitted and relayed.
  Transaction atV9ValidMin = makeTermZeroTx(10000, currency.minimumFeeV2(), 3);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(atV9ValidMin, tvc, false, v9Height));
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_TRUE(tvc.m_added_to_pool);
  ASSERT_TRUE(tvc.m_should_be_relayed);

  Transaction atV9ValidAbove = makeTermZeroTx(10000, 2 * currency.minimumFeeV2(), 4);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(atV9ValidAbove, tvc, false, v9Height));
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_TRUE(tvc.m_added_to_pool);
  ASSERT_TRUE(tvc.m_should_be_relayed);

  // At V9: reorg rollback (keptByBlock = true) stays accepted but is not relayed.
  Transaction reorgTx = makeTermZeroTx(10000, 0, 5);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(reorgTx, tvc, true, v9Height));
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_TRUE(tvc.m_added_to_pool);
  ASSERT_FALSE(tvc.m_should_be_relayed);
}

TEST(UpgradeV9PrettyAmounts, BlockchainEnforcesPrettyKeyOutputsOnlyAtV9) {
  const uint32_t v9Height = 1000;
  logging::ConsoleLogger logger;
  Currency currency = CurrencyBuilder(logger).upgradeHeightV9(v9Height).currency();
  TransactionValidator validator;
  FakeTimeProvider timeProvider;
  tx_memory_pool pool(currency, validator, timeProvider, logger);
  Blockchain blockchain(currency, pool, logger, false, false);

  auto makeKeyOutTx = [](uint64_t amount) {
    Transaction tx = boost::value_initialized<Transaction>();
    tx.version = TRANSACTION_VERSION_1;
    KeyInput keyIn = boost::value_initialized<KeyInput>();
    keyIn.amount = amount + 1000;
    keyIn.outputIndexes = {0};
    tx.inputs.push_back(keyIn);
    crypto::PublicKey outKey;
    crypto::SecretKey outSecret;
    crypto::generate_keys(outKey, outSecret);
    tx.outputs.push_back(TransactionOutput{amount, KeyOutput{outKey}});
    tx.signatures.push_back(std::vector<crypto::Signature>(1));
    return tx;
  };

  // Non-pretty KeyOutput: accepted pre-V9, rejected at and after V9.
  Transaction nonPrettyKeyTx = makeKeyOutTx(1234);
  ASSERT_TRUE(blockchain.check_tx_outputs(nonPrettyKeyTx, v9Height - 1));
  ASSERT_FALSE(blockchain.check_tx_outputs(nonPrettyKeyTx, v9Height));
  ASSERT_FALSE(blockchain.check_tx_outputs(nonPrettyKeyTx, v9Height + 1));

  // Pretty KeyOutput amounts stay accepted at V9 (including dust 1..9, 10, and powers of 10).
  const uint64_t prettyAmounts[] = {1, 9, 10, 1000, 6000000};
  for (uint64_t amount : prettyAmounts) {
    Transaction prettyTx = makeKeyOutTx(amount);
    ASSERT_TRUE(blockchain.check_tx_outputs(prettyTx, v9Height));
  }

  // Coinbase KeyOutput follows the same V9 decomposed-amount rule.
  Transaction nonPrettyCoinbase = boost::value_initialized<Transaction>();
  nonPrettyCoinbase.version = TRANSACTION_VERSION_1;
  nonPrettyCoinbase.inputs.push_back(BaseInput{v9Height});
  crypto::PublicKey coinbaseKey;
  crypto::SecretKey coinbaseSecret;
  crypto::generate_keys(coinbaseKey, coinbaseSecret);
  nonPrettyCoinbase.outputs.push_back(TransactionOutput{6001234, KeyOutput{coinbaseKey}});
  ASSERT_TRUE(blockchain.check_tx_outputs(nonPrettyCoinbase, v9Height - 1));
  ASSERT_FALSE(blockchain.check_tx_outputs(nonPrettyCoinbase, v9Height));

  Transaction prettyCoinbase = boost::value_initialized<Transaction>();
  prettyCoinbase.version = TRANSACTION_VERSION_1;
  prettyCoinbase.inputs.push_back(BaseInput{v9Height});
  prettyCoinbase.outputs.push_back(TransactionOutput{6000000, KeyOutput{coinbaseKey}});
  prettyCoinbase.outputs.push_back(TransactionOutput{1000, KeyOutput{coinbaseKey}});
  ASSERT_TRUE(blockchain.check_tx_outputs(prettyCoinbase, v9Height));

  // Non-pretty MultisignatureOutput (term == 0 and deposit) stays accepted at V9.
  auto makeMultisigOutTx = [](uint64_t amount, uint32_t term) {
    Transaction tx = boost::value_initialized<Transaction>();
    tx.version = TRANSACTION_VERSION_2;
    KeyInput keyIn = boost::value_initialized<KeyInput>();
    keyIn.amount = amount + 1000;
    keyIn.outputIndexes = {0};
    tx.inputs.push_back(keyIn);
    crypto::PublicKey msigKey;
    crypto::SecretKey msigSecret;
    crypto::generate_keys(msigKey, msigSecret);
    MultisignatureOutput msigOut;
    msigOut.keys.push_back(msigKey);
    msigOut.requiredSignatureCount = 1;
    msigOut.term = term;
    tx.outputs.push_back(TransactionOutput{amount, msigOut});
    tx.signatures.push_back(std::vector<crypto::Signature>(1));
    return tx;
  };

  Transaction nonPrettyTermZeroMsig = makeMultisigOutTx(1234, 0);
  ASSERT_TRUE(blockchain.check_tx_outputs(nonPrettyTermZeroMsig, v9Height));

  Transaction nonPrettyDepositMsig = makeMultisigOutTx(currency.depositMinAmount() + 1234, currency.depositMinTerm());
  ASSERT_TRUE(blockchain.check_tx_outputs(nonPrettyDepositMsig, v9Height));
}

TEST(UpgradeV9PrettyAmounts, PoolAdmissionTemplateAndReorgSafety) {
  const uint32_t v9Height = 1000;
  logging::ConsoleLogger logger;
  Currency currency = CurrencyBuilder(logger).upgradeHeightV9(v9Height).currency();
  TransactionValidator validator;
  FakeTimeProvider timeProvider;
  tx_memory_pool pool(currency, validator, timeProvider, logger);

  auto makeKeyOutTx = [&](uint64_t outAmount, uint8_t tag) {
    Transaction tx = boost::value_initialized<Transaction>();
    tx.version = TRANSACTION_VERSION_1;
    KeyInput keyIn = boost::value_initialized<KeyInput>();
    keyIn.amount = outAmount + currency.minimumFeeV2();
    keyIn.outputIndexes = {0};
    keyIn.keyImage.data[0] = tag;
    tx.inputs.push_back(keyIn);
    crypto::PublicKey outKey;
    crypto::SecretKey outSecret;
    crypto::generate_keys(outKey, outSecret);
    tx.outputs.push_back(TransactionOutput{outAmount, KeyOutput{outKey}});
    tx.signatures.push_back(std::vector<crypto::Signature>(1));
    return tx;
  };

  // Pre-V9: non-pretty KeyOutput tx is admitted and included in V9 - 1 template.
  Transaction preV9NonPretty = makeKeyOutTx(1234, 1);
  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(preV9NonPretty, tvc, false, v9Height - 1));
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_TRUE(tvc.m_added_to_pool);

  Block preBlock;
  size_t totalSize = 0;
  uint64_t totalFee = 0;
  uint32_t preHeight = v9Height - 1;
  ASSERT_TRUE(pool.fill_block_template(preBlock, currency.blockGrantedFullRewardZone(),
    std::numeric_limits<size_t>::max(), 0, totalSize, totalFee, preHeight));
  ASSERT_EQ(1u, preBlock.transactionHashes.size());

  // At V9: template skips the pre-V9 non-pretty KeyOutput tx.
  Block v9Block;
  uint32_t atV9Height = v9Height;
  ASSERT_TRUE(pool.fill_block_template(v9Block, currency.blockGrantedFullRewardZone(),
    std::numeric_limits<size_t>::max(), 0, totalSize, totalFee, atV9Height));
  ASSERT_TRUE(v9Block.transactionHashes.empty());

  // At V9: new non-pretty KeyOutput tx is rejected at pool admission.
  Transaction atV9NonPretty = makeKeyOutTx(5678, 2);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_FALSE(pool.add_tx(atV9NonPretty, tvc, false, v9Height));
  ASSERT_TRUE(tvc.m_verification_failed);
  ASSERT_FALSE(tvc.m_added_to_pool);

  // At V9: pretty KeyOutput tx is admitted.
  Transaction atV9Pretty = makeKeyOutTx(5000, 3);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(atV9Pretty, tvc, false, v9Height));
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_TRUE(tvc.m_added_to_pool);

  // At V9: non-pretty MultisignatureOutput tx is admitted (rule applies to KeyOutput only).
  Transaction atV9Msig = boost::value_initialized<Transaction>();
  atV9Msig.version = TRANSACTION_VERSION_2;
  KeyInput msigKeyIn = boost::value_initialized<KeyInput>();
  msigKeyIn.amount = 1234 + currency.minimumFeeV2();
  msigKeyIn.outputIndexes = {0};
  msigKeyIn.keyImage.data[0] = 4;
  atV9Msig.inputs.push_back(msigKeyIn);
  crypto::PublicKey msigKey;
  crypto::SecretKey msigSecret;
  crypto::generate_keys(msigKey, msigSecret);
  MultisignatureOutput msigOut;
  msigOut.keys.push_back(msigKey);
  msigOut.requiredSignatureCount = 1;
  msigOut.term = 0;
  atV9Msig.outputs.push_back(TransactionOutput{1234, msigOut});
  atV9Msig.signatures.push_back(std::vector<crypto::Signature>(1));
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(atV9Msig, tvc, false, v9Height));
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_TRUE(tvc.m_added_to_pool);

  // At V9: reorg rollback (keptByBlock = true) stays accepted so saveTransactions never throws.
  Transaction reorgTx = makeKeyOutTx(9876, 5);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(reorgTx, tvc, true, v9Height));
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_TRUE(tvc.m_added_to_pool);
}

TEST(UpgradeV9PrettyCoinbase, ConstructMinerTxNeverMergesAtV9) {
  const uint32_t v9Height = 1000;
  logging::ConsoleLogger logger;
  Currency currency = CurrencyBuilder(logger).upgradeHeightV9(v9Height).currency();
  AccountBase miner;
  miner.generate();

  auto subsidyAt = [&](uint32_t height) {
    uint64_t reward = 0;
    int64_t emissionChange = 0;
    EXPECT_TRUE(currency.getBlockReward(0, 0, 0, 0, height, reward, emissionChange));
    return reward;
  };
  auto build = [&](uint32_t height, uint64_t reward, Transaction &tx) {
    return currency.constructMinerTx(height, 0, 0, 0, reward - subsidyAt(height), miner.getAccountKeys().address, tx,
                                     BinaryArray(), MAX_COINBASE_OUTPUTS);
  };
  auto allPretty = [](const Transaction &tx) {
    return std::all_of(tx.outputs.begin(), tx.outputs.end(),
                       [](const TransactionOutput &out) { return is_valid_decomposed_amount(out.amount); });
  };

  Transaction tx;
  ASSERT_TRUE(build(v9Height, subsidyAt(v9Height) + 2000, tx));
  EXPECT_TRUE(allPretty(tx));

  ASSERT_TRUE(build(v9Height, UINT64_C(11111111111), tx));
  EXPECT_EQ(MAX_COINBASE_OUTPUTS, tx.outputs.size());
  EXPECT_TRUE(allPretty(tx));

  EXPECT_FALSE(build(v9Height, UINT64_C(111111111111), tx));

  // Before V9 the tail is still merged down to MAX_COINBASE_OUTPUTS.
  ASSERT_TRUE(build(v9Height - 1, UINT64_C(111111111111), tx));
  EXPECT_EQ(MAX_COINBASE_OUTPUTS, tx.outputs.size());
  EXPECT_FALSE(allPretty(tx));
}

TEST(UpgradeV9PrettyCoinbase, PoolEjectsFeeThatCannotBePaidInPrettyCoinbase) {
  const uint32_t v9Height = 1000;
  logging::ConsoleLogger logger;
  Currency currency = CurrencyBuilder(logger).upgradeHeightV9(v9Height).currency();
  TransactionValidator validator;
  FakeTimeProvider timeProvider;
  tx_memory_pool pool(currency, validator, timeProvider, logger);

  auto makeFeeTx = [&](uint64_t fee, uint8_t tag) {
    Transaction tx = boost::value_initialized<Transaction>();
    tx.version = TRANSACTION_VERSION_1;
    KeyInput keyIn = boost::value_initialized<KeyInput>();
    keyIn.amount = 1000 + fee;
    keyIn.outputIndexes = {0};
    keyIn.keyImage.data[0] = tag;
    tx.inputs.push_back(keyIn);
    crypto::PublicKey outKey;
    crypto::SecretKey outSecret;
    crypto::generate_keys(outKey, outSecret);
    tx.outputs.push_back(TransactionOutput{1000, KeyOutput{outKey}});
    tx.signatures.push_back(std::vector<crypto::Signature>(1));
    return tx;
  };
  auto add = [&](const Transaction &tx, uint32_t height) {
    tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
    return pool.add_tx(tx, tvc, false, height);
  };

  // 11 powers of ten: stored before V9, refused at V9.
  const uint64_t elevenLines = UINT64_C(11111111111);
  const Transaction storedBeforeV9 = makeFeeTx(elevenLines, 1);
  ASSERT_TRUE(add(storedBeforeV9, v9Height - 1));
  EXPECT_FALSE(add(makeFeeTx(elevenLines, 2), v9Height));

  // One power of ten, however large, and the regular fee are admitted.
  const Transaction oneLineFee = makeFeeTx(UINT64_C(200000000000), 3);
  ASSERT_TRUE(add(oneLineFee, v9Height));
  const Transaction regularFee = makeFeeTx(currency.minimumFeeV2(), 4);
  ASSERT_TRUE(add(regularFee, v9Height));
  // Ten powers of ten fit alone, but not on top of oneLineFee: skipped, kept for a later block.
  const Transaction tenLineFee = makeFeeTx(UINT64_C(1111111111), 5);
  ASSERT_TRUE(add(tenLineFee, v9Height));

  Block block;
  size_t totalSize = 0;
  uint64_t totalFee = 0;
  uint32_t height = v9Height;
  ASSERT_TRUE(pool.fill_block_template(block, currency.blockGrantedFullRewardZone(),
    std::numeric_limits<size_t>::max(), 0, totalSize, totalFee, height));

  const std::unordered_set<crypto::Hash> included(block.transactionHashes.begin(), block.transactionHashes.end());
  const std::unordered_set<crypto::Hash> expected = {getObjectHash(oneLineFee), getObjectHash(regularFee)};
  EXPECT_EQ(expected, included);
  EXPECT_EQ(UINT64_C(200000001000), totalFee);
  EXPECT_FALSE(pool.have_tx(getObjectHash(storedBeforeV9)));
  EXPECT_TRUE(pool.have_tx(getObjectHash(tenLineFee)));
  EXPECT_TRUE(pool.have_tx(getObjectHash(oneLineFee)));
  EXPECT_TRUE(pool.have_tx(getObjectHash(regularFee)));

  // A fee sum the size penalty could spread keeps the block at the median.
  const size_t median = currency.minerTxBlobReservedSize() + getObjectBinarySize(oneLineFee) +
                        getObjectBinarySize(regularFee) - 1;
  ASSERT_TRUE(pool.fill_block_template(block, median, std::numeric_limits<size_t>::max(), 0, totalSize, totalFee, height));
  const std::vector<crypto::Hash> onlyLargeFee = {getObjectHash(oneLineFee)};
  EXPECT_EQ(onlyLargeFee, block.transactionHashes);
}

TEST(UpgradeV9TermZeroUnlock, CurrencyUnlockClassification) {
  const uint32_t v9Height = 1000;
  logging::ConsoleLogger logger;
  Currency currency = CurrencyBuilder(logger).upgradeHeightV9(v9Height).currency();

  auto makeMultisigSpend = [&](uint32_t term, uint64_t unlockTime) {
    Transaction tx = boost::value_initialized<Transaction>();
    tx.version = TRANSACTION_VERSION_2;
    tx.unlockTime = unlockTime;
    tx.inputs.push_back(MultisignatureInput{10000, 1, 0, term});
    tx.outputs.push_back(TransactionOutput{10000 - currency.minimumFeeV2(), KeyOutput{}});
    tx.signatures.push_back(std::vector<crypto::Signature>(1));
    return tx;
  };

  using Status = Currency::TermZeroMultisigUnlockStatus;

  // Term-0 multisig spend with height-style unlockTime = v9Height + 5.
  Transaction heightLocked = makeMultisigSpend(0, v9Height + 5);
  ASSERT_TRUE(Currency::hasTermZeroMultisigInput(heightLocked));
  ASSERT_EQ(Status::Valid, currency.checkTermZeroMultisigUnlock(heightLocked, v9Height - 1));
  ASSERT_EQ(Status::NotYetUnlocked, currency.checkTermZeroMultisigUnlock(heightLocked, v9Height));
  // Exact height comparison: no lockedTxAllowedDeltaBlocks (1-block) slack.
  ASSERT_EQ(Status::NotYetUnlocked, currency.checkTermZeroMultisigUnlock(heightLocked, v9Height + 4));
  ASSERT_EQ(Status::Valid, currency.checkTermZeroMultisigUnlock(heightLocked, v9Height + 5));
  ASSERT_EQ(Status::Valid, currency.checkTermZeroMultisigUnlock(heightLocked, v9Height + 6));

  // Term-0 multisig spend with unlockTime == 0 stays valid at V9+.
  Transaction immediateSpend = makeMultisigSpend(0, 0);
  ASSERT_EQ(Status::Valid, currency.checkTermZeroMultisigUnlock(immediateSpend, v9Height));

  // Timestamp-style unlockTime (>= maxBlockHeight) is accepted pre-V9 and invalid at/after V9.
  Transaction boundaryTimestamp = makeMultisigSpend(0, currency.maxBlockHeight());
  ASSERT_EQ(Status::Valid, currency.checkTermZeroMultisigUnlock(boundaryTimestamp, v9Height - 1));
  ASSERT_EQ(Status::InvalidTimestampUnlock, currency.checkTermZeroMultisigUnlock(boundaryTimestamp, v9Height));

  Transaction unixTimestamp = makeMultisigSpend(0, currency.maxBlockHeight() + 1000000);
  ASSERT_EQ(Status::Valid, currency.checkTermZeroMultisigUnlock(unixTimestamp, v9Height - 1));
  ASSERT_EQ(Status::InvalidTimestampUnlock, currency.checkTermZeroMultisigUnlock(unixTimestamp, v9Height));

  // Highest height-style value (maxBlockHeight - 1) is NotYetUnlocked, not InvalidTimestampUnlock.
  Transaction maxHeightStyle = makeMultisigSpend(0, currency.maxBlockHeight() - 1);
  ASSERT_EQ(Status::NotYetUnlocked, currency.checkTermZeroMultisigUnlock(maxHeightStyle, v9Height));

  // Mixed deposit (term > 0) + term == 0 multisig input still triggers the term-0 unlock gate.
  Transaction mixedMsig = makeMultisigSpend(21900, v9Height + 5);
  mixedMsig.inputs.push_back(MultisignatureInput{5000, 1, 1, 0});
  mixedMsig.signatures.push_back(std::vector<crypto::Signature>(1));
  ASSERT_TRUE(Currency::hasTermZeroMultisigInput(mixedMsig));
  ASSERT_EQ(Status::NotYetUnlocked, currency.checkTermZeroMultisigUnlock(mixedMsig, v9Height + 4));
  ASSERT_EQ(Status::Valid, currency.checkTermZeroMultisigUnlock(mixedMsig, v9Height + 5));

  // Mixed KeyInput + term == 0 multisig input triggers the term-0 unlock gate.
  Transaction mixedKeyAndMsig = makeMultisigSpend(0, v9Height + 5);
  KeyInput keyIn = boost::value_initialized<KeyInput>();
  keyIn.amount = 5000;
  keyIn.outputIndexes = {0};
  mixedKeyAndMsig.inputs.push_back(keyIn);
  mixedKeyAndMsig.signatures.push_back(std::vector<crypto::Signature>(1));
  ASSERT_TRUE(Currency::hasTermZeroMultisigInput(mixedKeyAndMsig));
  ASSERT_EQ(Status::NotYetUnlocked, currency.checkTermZeroMultisigUnlock(mixedKeyAndMsig, v9Height + 4));
  ASSERT_EQ(Status::Valid, currency.checkTermZeroMultisigUnlock(mixedKeyAndMsig, v9Height + 5));

  // Pure term > 0 deposit spend is unaffected (both height-style and timestamp-style unlockTime).
  Transaction depositHeightLocked = makeMultisigSpend(21900, v9Height + 5);
  Transaction depositTimestampLocked = makeMultisigSpend(21900, currency.maxBlockHeight() + 1000);
  ASSERT_FALSE(Currency::hasTermZeroMultisigInput(depositHeightLocked));
  ASSERT_EQ(Status::Valid, currency.checkTermZeroMultisigUnlock(depositHeightLocked, v9Height));
  ASSERT_EQ(Status::Valid, currency.checkTermZeroMultisigUnlock(depositTimestampLocked, v9Height));

  // Pure KeyInput transaction is unaffected (both height-style and timestamp-style unlockTime).
  Transaction keyOnlyHeight = boost::value_initialized<Transaction>();
  keyOnlyHeight.version = TRANSACTION_VERSION_1;
  keyOnlyHeight.unlockTime = v9Height + 5;
  keyOnlyHeight.inputs.push_back(keyIn);
  keyOnlyHeight.outputs.push_back(TransactionOutput{4000, KeyOutput{}});
  keyOnlyHeight.signatures.push_back(std::vector<crypto::Signature>(1));
  ASSERT_FALSE(Currency::hasTermZeroMultisigInput(keyOnlyHeight));
  ASSERT_EQ(Status::Valid, currency.checkTermZeroMultisigUnlock(keyOnlyHeight, v9Height));

  Transaction keyOnlyTimestamp = keyOnlyHeight;
  keyOnlyTimestamp.unlockTime = currency.maxBlockHeight() + 1000;
  ASSERT_EQ(Status::Valid, currency.checkTermZeroMultisigUnlock(keyOnlyTimestamp, v9Height));

  // Coinbase transaction is unaffected.
  Transaction coinbase = boost::value_initialized<Transaction>();
  coinbase.version = TRANSACTION_VERSION_1;
  coinbase.unlockTime = v9Height + 10;
  coinbase.inputs.push_back(BaseInput{v9Height});
  coinbase.outputs.push_back(TransactionOutput{6000000, KeyOutput{}});
  ASSERT_FALSE(Currency::hasTermZeroMultisigInput(coinbase));
  ASSERT_EQ(Status::Valid, currency.checkTermZeroMultisigUnlock(coinbase, v9Height));
}

TEST(UpgradeV9TermZeroUnlock, PoolAdmissionTemplateAndReorgSafety) {
  const uint32_t v8Height = 100;
  const uint32_t v9Height = 1000;
  logging::ConsoleLogger logger;
  Currency currency = CurrencyBuilder(logger)
    .upgradeHeightV8(v8Height)
    .upgradeHeightV9(v9Height)
    .currency();
  TransactionValidator validator;
  FakeTimeProvider timeProvider;
  tx_memory_pool pool(currency, validator, timeProvider, logger);

  auto makeMsigTx = [&](uint32_t term, uint64_t unlockTime, uint32_t outputIndex) {
    Transaction tx = boost::value_initialized<Transaction>();
    tx.version = TRANSACTION_VERSION_2;
    tx.unlockTime = unlockTime;
    tx.inputs.push_back(MultisignatureInput{10000, 1, outputIndex, term});
    crypto::PublicKey outKey;
    crypto::SecretKey outSecret;
    crypto::generate_keys(outKey, outSecret);
    tx.outputs.push_back(TransactionOutput{10000 - currency.minimumFeeV2(), KeyOutput{outKey}});
    tx.signatures.push_back(std::vector<crypto::Signature>(1));
    return tx;
  };

  // Pre-V9: both height-locked and timestamp-locked term-0 spends are admitted and templated.
  Transaction preV9HeightLocked = makeMsigTx(0, v9Height + 2, 1);
  Transaction preV9TimestampLocked = makeMsigTx(0, currency.maxBlockHeight() + 500, 2);

  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(preV9HeightLocked, tvc, false, v9Height - 1));
  ASSERT_TRUE(tvc.m_added_to_pool);

  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(preV9TimestampLocked, tvc, false, v9Height - 1));
  ASSERT_TRUE(tvc.m_added_to_pool);

  Block preBlock;
  size_t totalSize = 0;
  uint64_t totalFee = 0;
  uint32_t preHeight = v9Height - 1;
  ASSERT_TRUE(pool.fill_block_template(preBlock, currency.blockGrantedFullRewardZone(),
    std::numeric_limits<size_t>::max(), 0, totalSize, totalFee, preHeight));
  ASSERT_EQ(2u, preBlock.transactionHashes.size());

  // At V9 and at unlockTime - 1 (no 1-block slack): template skips both.
  Block v9Block;
  uint32_t atV9Height = v9Height;
  ASSERT_TRUE(pool.fill_block_template(v9Block, currency.blockGrantedFullRewardZone(),
    std::numeric_limits<size_t>::max(), 0, totalSize, totalFee, atV9Height));
  ASSERT_TRUE(v9Block.transactionHashes.empty());

  Block beforeUnlockBlock;
  uint32_t beforeUnlockHeight = v9Height + 1;
  ASSERT_TRUE(pool.fill_block_template(beforeUnlockBlock, currency.blockGrantedFullRewardZone(),
    std::numeric_limits<size_t>::max(), 0, totalSize, totalFee, beforeUnlockHeight));
  ASSERT_TRUE(beforeUnlockBlock.transactionHashes.empty());

  // At exact unlockTime (v9Height + 2): template includes the height-locked tx and still skips timestamp-style.
  Block atUnlockBlock;
  uint32_t atUnlockHeight = v9Height + 2;
  ASSERT_TRUE(pool.fill_block_template(atUnlockBlock, currency.blockGrantedFullRewardZone(),
    std::numeric_limits<size_t>::max(), 0, totalSize, totalFee, atUnlockHeight));
  ASSERT_EQ(1u, atUnlockBlock.transactionHashes.size());
  ASSERT_EQ(getObjectHash(preV9HeightLocked), atUnlockBlock.transactionHashes[0]);

  // At V9: pool admission rejects not-yet-unlocked and timestamp-style term-0 spends.
  Transaction atV9NotYetUnlocked = makeMsigTx(0, v9Height + 1, 3);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_FALSE(pool.add_tx(atV9NotYetUnlocked, tvc, false, v9Height));
  ASSERT_TRUE(tvc.m_verification_failed);
  ASSERT_FALSE(tvc.m_added_to_pool);

  Transaction atV9Timestamp = makeMsigTx(0, currency.maxBlockHeight(), 4);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_FALSE(pool.add_tx(atV9Timestamp, tvc, false, v9Height));
  ASSERT_TRUE(tvc.m_verification_failed);
  ASSERT_FALSE(tvc.m_added_to_pool);

  // At V9: exact unlockTime == height and unlockTime == 0 are admitted and relayed.
  Transaction atV9ExactUnlock = makeMsigTx(0, v9Height, 5);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(atV9ExactUnlock, tvc, false, v9Height));
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_TRUE(tvc.m_added_to_pool);
  ASSERT_TRUE(tvc.m_should_be_relayed);

  Transaction atV9ZeroUnlock = makeMsigTx(0, 0, 6);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(atV9ZeroUnlock, tvc, false, v9Height));
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_TRUE(tvc.m_added_to_pool);
  ASSERT_TRUE(tvc.m_should_be_relayed);

  // At V9: deposit withdrawal (term > 0) and KeyInput tx with future/timestamp unlockTime stay admitted.
  Transaction depositWithFutureUnlock = makeMsigTx(21900, v9Height + 50, 7);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(depositWithFutureUnlock, tvc, false, v9Height));
  ASSERT_TRUE(tvc.m_added_to_pool);

  Transaction keyTxWithFutureUnlock = boost::value_initialized<Transaction>();
  keyTxWithFutureUnlock.version = TRANSACTION_VERSION_1;
  keyTxWithFutureUnlock.unlockTime = currency.maxBlockHeight() + 1000;
  KeyInput keyIn = boost::value_initialized<KeyInput>();
  keyIn.amount = 10000;
  keyIn.outputIndexes = {0};
  keyIn.keyImage.data[0] = 0x55;
  keyTxWithFutureUnlock.inputs.push_back(keyIn);
  crypto::PublicKey keyOutPub;
  crypto::SecretKey keyOutSec;
  crypto::generate_keys(keyOutPub, keyOutSec);
  keyTxWithFutureUnlock.outputs.push_back(TransactionOutput{10000 - currency.minimumFeeV2(), KeyOutput{keyOutPub}});
  keyTxWithFutureUnlock.signatures.push_back(std::vector<crypto::Signature>(1));
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(keyTxWithFutureUnlock, tvc, false, v9Height));
  ASSERT_TRUE(tvc.m_added_to_pool);

  // At V9: reorg rollback (keptByBlock = true) stays accepted so saveTransactions never throws.
  Transaction reorgTx = makeMsigTx(0, v9Height + 50, 8);
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(reorgTx, tvc, true, v9Height));
  ASSERT_FALSE(tvc.m_verification_failed);
  ASSERT_TRUE(tvc.m_added_to_pool);
}

TEST(UpgradeV9TermZeroUnlock, BlockchainCoreWalkAndLastFailedNotPoisoned) {
  const uint32_t v9Height = 14;
  const uint32_t refundUnlockHeight = 16;
  logging::ConsoleLogger logger;
  Currency currency = CurrencyBuilder(logger)
    .depositMinAmount(1)
    .depositMinTerm(1)
    .upgradeHeightV9(v9Height)
    .currency();

  boost::filesystem::path dataDir;
  ASSERT_NO_THROW(dataDir = unit_test::createSecureTempDirectory("ccx-v9-msig-unlock-"));
  struct DirCleanup {
    boost::filesystem::path path;
    DirCleanup(const DirCleanup&) = delete;
    DirCleanup& operator=(const DirCleanup&) = delete;
    ~DirCleanup() {
      boost::system::error_code ec;
      boost::filesystem::remove_all(path, ec);
    }
  } cleanup{dataDir};

  class ForwardingValidator : public cn::ITransactionValidator {
  public:
    cn::Blockchain* blockchain = nullptr;
    bool checkTransactionInputs(const cn::Transaction& tx, BlockInfo& maxUsedBlock) override {
      return blockchain->checkTransactionInputs(tx, maxUsedBlock);
    }
    bool checkTransactionInputs(const cn::Transaction& tx, BlockInfo& maxUsedBlock, BlockInfo& lastFailed) override {
      return blockchain->checkTransactionInputs(tx, maxUsedBlock, lastFailed);
    }
    bool haveSpentKeyImages(const cn::Transaction& tx) override {
      return blockchain->haveSpentKeyImages(tx);
    }
    bool checkTransactionSize(size_t blobSize) override {
      return blockchain->checkTransactionSize(blobSize);
    }
    bool getDepositCreationHeight(const cn::MultisignatureInput& input, uint32_t& height) override {
      return blockchain->getDepositCreationHeight(input, height);
    }
  };

  ForwardingValidator validator;
  FakeTimeProvider timeProvider;
  tx_memory_pool pool(currency, validator, timeProvider, logger);
  Blockchain blockchain(currency, pool, logger, false, false);
  validator.blockchain = &blockchain;

  ASSERT_TRUE(pool.init(dataDir.string()));
  ASSERT_TRUE(blockchain.init(dataDir.string(), false, false));

  AccountBase miner;
  miner.generate();

  const uint64_t baseTimestamp = static_cast<uint64_t>(time(nullptr)) - 30 * currency.difficultyTarget();
  auto makeEmptyBlock = [&](uint32_t height, uint64_t fee = 0, size_t txsSize = 0) {
    Block b = boost::value_initialized<Block>();
    b.majorVersion = blockchain.get_block_major_version_for_height(height);
    b.minorVersion = BLOCK_MINOR_VERSION_0;
    b.previousBlockHash = blockchain.getTailId();
    b.timestamp = baseTimestamp + height * currency.difficultyTarget();
    EXPECT_TRUE(currency.constructMinerTx(
      height, 0, blockchain.getCoinsInCirculation(), txsSize, fee,
      miner.getAccountKeys().address, b.baseTransaction, BinaryArray(), 11));
    return b;
  };

  auto pushCheckpointedBlock = [&](const Block& b, block_verification_context& bvc) {
    const uint32_t h = blockchain.getCurrentBlockchainHeight();
    Checkpoints cp(logger);
    EXPECT_TRUE(cp.add_checkpoint(h, common::podToHex(get_block_hash(b))));
    blockchain.setCheckpoints(std::move(cp));
    bvc = boost::value_initialized<block_verification_context>();
    const bool ok = blockchain.addNewBlock(b, bvc);
    // Clear checkpoints immediately so subsequent checkTransactionInputs calls
    // exercise full signature verification outside any checkpoint zone.
    blockchain.setCheckpoints(Checkpoints(logger));
    return ok;
  };

  // Block 1 (pre-V9): fund a 2-of-2 term-0 multisig escrow output, a second 1-of-1 term-0 output,
  // a 1-of-1 term-1 deposit output, and keep a KeyOutput for a key-input control check.
  crypto::PublicKey escrowPub1, escrowPub2, preV9MsigPub, depositPub;
  crypto::SecretKey escrowSec1, escrowSec2, preV9MsigSec, depositSec;
  crypto::generate_keys(escrowPub1, escrowSec1);
  crypto::generate_keys(escrowPub2, escrowSec2);
  crypto::generate_keys(preV9MsigPub, preV9MsigSec);
  crypto::generate_keys(depositPub, depositSec);

  Block fundingBlock = makeEmptyBlock(1);
  ASSERT_FALSE(fundingBlock.baseTransaction.outputs.empty());
  uint64_t totalReward = 0;
  for (const auto& out : fundingBlock.baseTransaction.outputs) {
    totalReward += out.amount;
  }
  const uint64_t escrowAmount = 100000;
  const uint64_t preV9MsigAmount = 200000;
  const uint64_t depositAmount = 300000;
  ASSERT_GT(totalReward, escrowAmount + preV9MsigAmount + depositAmount + 100000);
  const uint64_t keyOutAmount = totalReward - escrowAmount - preV9MsigAmount - depositAmount;

  crypto::PublicKey txPubKey = getTransactionPublicKeyFromExtra(fundingBlock.baseTransaction.extra);
  crypto::KeyDerivation derivation;
  ASSERT_TRUE(crypto::generate_key_derivation(txPubKey, miner.getAccountKeys().viewSecretKey, derivation));
  crypto::PublicKey minerOutPub;
  crypto::SecretKey minerOutSec;
  ASSERT_TRUE(crypto::derive_public_key(derivation, 3, miner.getAccountKeys().address.spendPublicKey, minerOutPub));
  crypto::derive_secret_key(derivation, 3, miner.getAccountKeys().spendSecretKey, minerOutSec);

  fundingBlock.baseTransaction.version = TRANSACTION_VERSION_2;
  fundingBlock.baseTransaction.outputs.clear();
  fundingBlock.baseTransaction.outputs.push_back(
    TransactionOutput{escrowAmount, MultisignatureOutput{{escrowPub1, escrowPub2}, 2, 0}});
  fundingBlock.baseTransaction.outputs.push_back(
    TransactionOutput{preV9MsigAmount, MultisignatureOutput{{preV9MsigPub}, 1, 0}});
  fundingBlock.baseTransaction.outputs.push_back(
    TransactionOutput{depositAmount, MultisignatureOutput{{depositPub}, 1, 1}});
  fundingBlock.baseTransaction.outputs.push_back(
    TransactionOutput{keyOutAmount, KeyOutput{minerOutPub}});

  block_verification_context bvc;
  ASSERT_TRUE(pushCheckpointedBlock(fundingBlock, bvc));
  ASSERT_TRUE(bvc.m_added_to_main_chain);
  ASSERT_EQ(2u, blockchain.getCurrentBlockchainHeight());

  // Advance chain past block 1's minedMoneyUnlockWindow (1 + 10 = 11) so block 1 outputs are spendable.
  while (blockchain.getCurrentBlockchainHeight() < 12u) {
    const uint32_t h = blockchain.getCurrentBlockchainHeight();
    ASSERT_TRUE(pushCheckpointedBlock(makeEmptyBlock(h), bvc));
    ASSERT_TRUE(bvc.m_added_to_main_chain);
  }
  ASSERT_EQ(12u, blockchain.getCurrentBlockchainHeight());

  auto makeSignedMsigSpend = [&](uint64_t amount, uint32_t term, uint64_t unlockTime,
                                 const std::vector<std::pair<crypto::PublicKey, crypto::SecretKey>>& signers) {
    Transaction tx = boost::value_initialized<Transaction>();
    tx.version = TRANSACTION_VERSION_2;
    tx.unlockTime = unlockTime;
    tx.inputs.push_back(MultisignatureInput{amount, static_cast<uint8_t>(signers.size()), 0, term});
    crypto::PublicKey outKey;
    crypto::SecretKey outSec;
    crypto::generate_keys(outKey, outSec);
    // Pretty KeyOutput amount (10000) so V9 output checks pass cleanly too.
    tx.outputs.push_back(TransactionOutput{10000, KeyOutput{outKey}});
    const crypto::Hash prefixHash = getObjectHash(*static_cast<const TransactionPrefix*>(&tx));
    std::vector<crypto::Signature> sigs(signers.size());
    for (size_t i = 0; i < signers.size(); ++i) {
      crypto::generate_signature(prefixHash, signers[i].first, signers[i].second, sigs[i]);
    }
    tx.signatures.push_back(std::move(sigs));
    return tx;
  };

  // Pre-signed 2-of-2 escrow refund targeting refundUnlockHeight (16).
  Transaction refundTx = makeSignedMsigSpend(
    escrowAmount, 0, refundUnlockHeight,
    {{escrowPub1, escrowSec1}, {escrowPub2, escrowSec2}});

  // Timestamp-style term-0 spend (>= maxBlockHeight).
  Transaction timestampTx = makeSignedMsigSpend(
    escrowAmount, 0, currency.maxBlockHeight() + 1000,
    {{escrowPub1, escrowSec1}, {escrowPub2, escrowSec2}});

  // Pre-V9 (height 12): both future-locked and timestamp-locked term-0 spends validate and can be mined.
  BlockInfo preV9CachedMaxUsed;
  ASSERT_TRUE(blockchain.checkTransactionInputs(refundTx, preV9CachedMaxUsed));
  ASSERT_FALSE(preV9CachedMaxUsed.empty());

  BlockInfo preV9TimestampMaxUsed;
  ASSERT_TRUE(blockchain.checkTransactionInputs(timestampTx, preV9TimestampMaxUsed));
  ASSERT_FALSE(preV9TimestampMaxUsed.empty());

  // Mine a future-locked term-0 spend into pre-V9 block 12 (proves pre-fork consensus is unchanged).
  Transaction preV9MinedFutureSpend = makeSignedMsigSpend(
    preV9MsigAmount, 0, refundUnlockHeight + 100, {{preV9MsigPub, preV9MsigSec}});
  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(preV9MinedFutureSpend, tvc, false, 12));
  Block preV9Block = makeEmptyBlock(
    12, preV9MsigAmount - 10000, getObjectBinarySize(preV9MinedFutureSpend));
  preV9Block.transactionHashes.push_back(getObjectHash(preV9MinedFutureSpend));
  ASSERT_TRUE(pushCheckpointedBlock(preV9Block, bvc));
  ASSERT_TRUE(bvc.m_added_to_main_chain);
  ASSERT_EQ(13u, blockchain.getCurrentBlockchainHeight());

  // Push empty block 13 so next height is 14 (== v9Height).
  ASSERT_TRUE(pushCheckpointedBlock(makeEmptyBlock(13), bvc));
  ASSERT_TRUE(bvc.m_added_to_main_chain);
  ASSERT_EQ(v9Height, blockchain.getCurrentBlockchainHeight());

  // At V9 (height 4 < refundUnlockHeight 6):
  // 1. Not-yet-unlocked refund fails checkTransactionInputs and MUST NOT poison lastFailed.
  BlockInfo maxUsedBlock;
  BlockInfo lastFailed;
  ASSERT_FALSE(blockchain.checkTransactionInputs(refundTx, maxUsedBlock, lastFailed));
  ASSERT_TRUE(lastFailed.empty());

  // 2. A cached pre-V9 maxUsedBlock MUST NOT bypass the V9 unlock check (nor poison lastFailed).
  BlockInfo cachedLastFailed;
  ASSERT_FALSE(blockchain.checkTransactionInputs(refundTx, preV9CachedMaxUsed, cachedLastFailed));
  ASSERT_TRUE(cachedLastFailed.empty());
  ASSERT_FALSE(blockchain.checkTransactionInputs(timestampTx, preV9TimestampMaxUsed, cachedLastFailed));

  // 3. Timestamp-style term-0 spend fails and DOES record lastFailed (permanently invalid at V9+).
  BlockInfo tsMaxUsed;
  BlockInfo tsLastFailed;
  ASSERT_FALSE(blockchain.checkTransactionInputs(timestampTx, tsMaxUsed, tsLastFailed));
  ASSERT_FALSE(tsLastFailed.empty());

  // 4. Genuine invalid signature (with unlockTime == 0) still records lastFailed.
  Transaction badSigTx = makeSignedMsigSpend(
    escrowAmount, 0, 0, {{escrowPub1, escrowSec1}, {escrowPub2, escrowSec2}});
  badSigTx.signatures[0][0].data[0] ^= 0xff;
  BlockInfo badSigMaxUsed;
  BlockInfo badSigLastFailed;
  ASSERT_FALSE(blockchain.checkTransactionInputs(badSigTx, badSigMaxUsed, badSigLastFailed));
  ASSERT_FALSE(badSigLastFailed.empty());

  // 5. Block at height 4 containing the not-yet-unlocked refundTx is rejected by consensus pushBlock.
  tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(refundTx, tvc, true, v9Height));
  Block earlyBlock = makeEmptyBlock(v9Height, escrowAmount - 10000, getObjectBinarySize(refundTx));
  earlyBlock.transactionHashes.push_back(getObjectHash(refundTx));
  ASSERT_FALSE(pushCheckpointedBlock(earlyBlock, bvc));
  ASSERT_TRUE(bvc.m_verification_failed);
  ASSERT_EQ(v9Height, blockchain.getCurrentBlockchainHeight());

  // 6. Control: term > 0 deposit spend and KeyInput spend with future/timestamp unlockTime still pass at V9!
  Transaction depositFutureSpend = makeSignedMsigSpend(
    depositAmount, 1, refundUnlockHeight + 50, {{depositPub, depositSec}});
  BlockInfo depositMaxUsed;
  BlockInfo depositLastFailed;
  ASSERT_TRUE(blockchain.checkTransactionInputs(depositFutureSpend, depositMaxUsed, depositLastFailed));

  Transaction depositTsSpend = makeSignedMsigSpend(
    depositAmount, 1, currency.maxBlockHeight() + 500, {{depositPub, depositSec}});
  depositMaxUsed.clear();
  ASSERT_TRUE(blockchain.checkTransactionInputs(depositTsSpend, depositMaxUsed, depositLastFailed));

  Transaction keyFutureSpend = boost::value_initialized<Transaction>();
  keyFutureSpend.version = TRANSACTION_VERSION_1;
  keyFutureSpend.unlockTime = refundUnlockHeight + 50;
  KeyInput keyIn = boost::value_initialized<KeyInput>();
  keyIn.amount = keyOutAmount;
  keyIn.outputIndexes = {0};
  crypto::generate_key_image(minerOutPub, minerOutSec, keyIn.keyImage);
  keyFutureSpend.inputs.push_back(keyIn);
  crypto::PublicKey destPub;
  crypto::SecretKey destSec;
  crypto::generate_keys(destPub, destSec);
  keyFutureSpend.outputs.push_back(TransactionOutput{10000, KeyOutput{destPub}});
  const crypto::Hash keyPrefixHash = getObjectHash(*static_cast<const TransactionPrefix*>(&keyFutureSpend));
  std::vector<const crypto::PublicKey*> keyRing = {&minerOutPub};
  std::vector<crypto::Signature> keySigs(1);
  crypto::generate_ring_signature(keyPrefixHash, keyIn.keyImage, keyRing, minerOutSec, 0, keySigs.data());
  keyFutureSpend.signatures.push_back(std::move(keySigs));
  BlockInfo keyMaxUsed;
  BlockInfo keyLastFailed;
  ASSERT_TRUE(blockchain.checkTransactionInputs(keyFutureSpend, keyMaxUsed, keyLastFailed));

  // Push empty block 14 -> next height is 15 (== refundUnlockHeight - 1).
  ASSERT_TRUE(pushCheckpointedBlock(makeEmptyBlock(v9Height), bvc));
  ASSERT_TRUE(bvc.m_added_to_main_chain);
  ASSERT_EQ(refundUnlockHeight - 1, blockchain.getCurrentBlockchainHeight());

  // At height 15 (unlockTime - 1): NO 1-block slack! Still rejected and lastFailed stays empty.
  ASSERT_FALSE(blockchain.checkTransactionInputs(refundTx, maxUsedBlock, lastFailed));
  ASSERT_TRUE(lastFailed.empty());
  Block oneTooEarlyBlock = makeEmptyBlock(
    refundUnlockHeight - 1, escrowAmount - 10000, getObjectBinarySize(refundTx));
  oneTooEarlyBlock.transactionHashes.push_back(getObjectHash(refundTx));
  ASSERT_FALSE(pushCheckpointedBlock(oneTooEarlyBlock, bvc));
  ASSERT_TRUE(bvc.m_verification_failed);

  // Push empty block 15 -> next height is 16 (== refundUnlockHeight).
  ASSERT_TRUE(pushCheckpointedBlock(makeEmptyBlock(refundUnlockHeight - 1), bvc));
  ASSERT_TRUE(bvc.m_added_to_main_chain);
  ASSERT_EQ(refundUnlockHeight, blockchain.getCurrentBlockchainHeight());

  // At exact unlockTime (height 16): the SAME maxUsedBlock & lastFailed re-evaluate and SUCCEED!
  ASSERT_TRUE(blockchain.checkTransactionInputs(refundTx, maxUsedBlock, lastFailed));
  ASSERT_TRUE(lastFailed.empty());
  ASSERT_TRUE(blockchain.checkTransactionInputs(refundTx, preV9CachedMaxUsed, cachedLastFailed));

  // Consensus pushBlock accepts refundTx at exact height 16!
  Block unlockedBlock = makeEmptyBlock(
    refundUnlockHeight, escrowAmount - 10000, getObjectBinarySize(refundTx));
  unlockedBlock.transactionHashes.push_back(getObjectHash(refundTx));
  ASSERT_TRUE(pushCheckpointedBlock(unlockedBlock, bvc));
  ASSERT_TRUE(bvc.m_added_to_main_chain);
  ASSERT_EQ(refundUnlockHeight + 1, blockchain.getCurrentBlockchainHeight());

  ASSERT_TRUE(blockchain.deinit());
  ASSERT_TRUE(pool.deinit());
}

TEST(UpgradeV9MultisigOutputs, BlockchainCheckTxOutputsAtAndAboveV9) {
  const uint32_t v9Height = 1000;
  logging::ConsoleLogger logger;
  Currency currency = CurrencyBuilder(logger)
    .depositMinAmount(10000)
    .depositMinTerm(1)
    .upgradeHeightV9(v9Height)
    .currency();
  TransactionValidator validator;
  FakeTimeProvider timeProvider;
  tx_memory_pool pool(currency, validator, timeProvider, logger);
  Blockchain blockchain(currency, pool, logger, false, false);

  crypto::PublicKey key1, key2, key3;
  crypto::SecretKey sec1, sec2, sec3;
  crypto::generate_keys(key1, sec1);
  crypto::generate_keys(key2, sec2);
  crypto::generate_keys(key3, sec3);

  auto makeNonCoinbaseMsigTx = [&](const std::vector<crypto::PublicKey>& keys,
                                   uint32_t requiredSignatureCount,
                                   uint32_t term,
                                   uint64_t amount,
                                   bool withExtraKeyOutput = false) {
    Transaction tx = boost::value_initialized<Transaction>();
    tx.version = TRANSACTION_VERSION_2;
    KeyInput keyIn = boost::value_initialized<KeyInput>();
    keyIn.amount = amount + (withExtraKeyOutput ? 10000 : 0) + currency.minimumFeeV2();
    keyIn.outputIndexes = {0};
    tx.inputs.push_back(keyIn);
    if (withExtraKeyOutput) {
      tx.outputs.push_back(TransactionOutput{10000, KeyOutput{key3}});
    }
    MultisignatureOutput msigOut;
    msigOut.keys = keys;
    msigOut.requiredSignatureCount = requiredSignatureCount;
    msigOut.term = term;
    tx.outputs.push_back(TransactionOutput{amount, msigOut});
    tx.signatures.push_back(std::vector<crypto::Signature>(1));
    return tx;
  };

  // 1. requiredSignatureCount == 0 (non-empty keys[], term == 0): accepted pre-V9, rejected at/after V9.
  Transaction zeroReqTermZero = makeNonCoinbaseMsigTx({key1}, 0, 0, 10000);
  ASSERT_TRUE(blockchain.check_tx_outputs(zeroReqTermZero, v9Height - 1));
  ASSERT_FALSE(blockchain.check_tx_outputs(zeroReqTermZero, v9Height));
  ASSERT_FALSE(blockchain.check_tx_outputs(zeroReqTermZero, v9Height + 1));

  // 2. requiredSignatureCount == 0 (non-empty keys[], term > 0): accepted pre-V9, rejected at/after V9.
  Transaction zeroReqDeposit = makeNonCoinbaseMsigTx({key1}, 0, currency.depositMinTerm(), currency.depositMinAmount());
  ASSERT_TRUE(blockchain.check_tx_outputs(zeroReqDeposit, v9Height - 1));
  ASSERT_FALSE(blockchain.check_tx_outputs(zeroReqDeposit, v9Height));
  ASSERT_FALSE(blockchain.check_tx_outputs(zeroReqDeposit, v9Height + 1));

  // 3. requiredSignatureCount == 0 with empty keys[]: accepted pre-V9, rejected at/after V9.
  Transaction zeroReqEmptyKeys = makeNonCoinbaseMsigTx({}, 0, 0, 10000);
  ASSERT_TRUE(blockchain.check_tx_outputs(zeroReqEmptyKeys, v9Height - 1));
  ASSERT_FALSE(blockchain.check_tx_outputs(zeroReqEmptyKeys, v9Height));
  ASSERT_FALSE(blockchain.check_tx_outputs(zeroReqEmptyKeys, v9Height + 1));

  // 4. Duplicate keys adjacent [K1, K1] (requiredSignatureCount == 2 and == 1): accepted pre-V9, rejected at/after V9.
  Transaction dupKeys2of2 = makeNonCoinbaseMsigTx({key1, key1}, 2, 0, 10000);
  ASSERT_TRUE(blockchain.check_tx_outputs(dupKeys2of2, v9Height - 1));
  ASSERT_FALSE(blockchain.check_tx_outputs(dupKeys2of2, v9Height));
  ASSERT_FALSE(blockchain.check_tx_outputs(dupKeys2of2, v9Height + 1));

  Transaction dupKeys1of2 = makeNonCoinbaseMsigTx({key1, key1}, 1, 0, 10000);
  ASSERT_TRUE(blockchain.check_tx_outputs(dupKeys1of2, v9Height - 1));
  ASSERT_FALSE(blockchain.check_tx_outputs(dupKeys1of2, v9Height));
  ASSERT_FALSE(blockchain.check_tx_outputs(dupKeys1of2, v9Height + 1));

  // 5. Duplicate keys non-adjacent [K1, K2, K1]: accepted pre-V9, rejected at/after V9.
  Transaction dupKeysNonAdjacent = makeNonCoinbaseMsigTx({key1, key2, key1}, 2, 0, 10000);
  ASSERT_TRUE(blockchain.check_tx_outputs(dupKeysNonAdjacent, v9Height - 1));
  ASSERT_FALSE(blockchain.check_tx_outputs(dupKeysNonAdjacent, v9Height));
  ASSERT_FALSE(blockchain.check_tx_outputs(dupKeysNonAdjacent, v9Height + 1));

  // 6. Transaction containing a valid KeyOutput alongside an invalid MultisignatureOutput is rejected at V9.
  Transaction mixedOutputs = makeNonCoinbaseMsigTx({key1, key1}, 2, 0, 10000, true);
  ASSERT_TRUE(blockchain.check_tx_outputs(mixedOutputs, v9Height - 1));
  ASSERT_FALSE(blockchain.check_tx_outputs(mixedOutputs, v9Height));

  // 7. Existing rule unchanged: empty keys[] with requiredSignatureCount >= 1 is rejected both pre-V9 and at V9.
  Transaction emptyKeysReqOne = makeNonCoinbaseMsigTx({}, 1, 0, 10000);
  ASSERT_FALSE(blockchain.check_tx_outputs(emptyKeysReqOne, v9Height - 1));
  ASSERT_FALSE(blockchain.check_tx_outputs(emptyKeysReqOne, v9Height));

  // 8. Controls at V9: KeyOutput, valid term > 0 deposit (1-of-1), and valid distinct-key multisig outputs stay accepted.
  Transaction keyOnlyTx = boost::value_initialized<Transaction>();
  keyOnlyTx.version = TRANSACTION_VERSION_1;
  KeyInput keyOnlyIn = boost::value_initialized<KeyInput>();
  keyOnlyIn.amount = 20000;
  keyOnlyIn.outputIndexes = {0};
  keyOnlyTx.inputs.push_back(keyOnlyIn);
  keyOnlyTx.outputs.push_back(TransactionOutput{10000, KeyOutput{key1}});
  keyOnlyTx.signatures.push_back(std::vector<crypto::Signature>(1));
  ASSERT_TRUE(blockchain.check_tx_outputs(keyOnlyTx, v9Height));

  Transaction validDeposit = makeNonCoinbaseMsigTx({key1}, 1, currency.depositMinTerm(), currency.depositMinAmount());
  ASSERT_TRUE(blockchain.check_tx_outputs(validDeposit, v9Height));

  Transaction validMsig1of1 = makeNonCoinbaseMsigTx({key1}, 1, 0, 10000);
  ASSERT_TRUE(blockchain.check_tx_outputs(validMsig1of1, v9Height));

  Transaction validMsig2of2 = makeNonCoinbaseMsigTx({key1, key2}, 2, 0, 10000);
  ASSERT_TRUE(blockchain.check_tx_outputs(validMsig2of2, v9Height));

  Transaction validMsig2of3 = makeNonCoinbaseMsigTx({key1, key2, key3}, 2, 0, 10000);
  ASSERT_TRUE(blockchain.check_tx_outputs(validMsig2of3, v9Height));

  // 9. Control: coinbase is excluded from this V9 multisig output rule.
  Transaction coinbaseWithMsig = boost::value_initialized<Transaction>();
  coinbaseWithMsig.version = TRANSACTION_VERSION_2;
  coinbaseWithMsig.inputs.push_back(BaseInput{v9Height});
  coinbaseWithMsig.outputs.push_back(TransactionOutput{10000, MultisignatureOutput{{key1}, 0, 0}});
  coinbaseWithMsig.outputs.push_back(TransactionOutput{10000, MultisignatureOutput{{key1, key1}, 2, 0}});
  ASSERT_TRUE(blockchain.check_tx_outputs(coinbaseWithMsig, v9Height));

  // 10. A version 1 transaction with a multisig output is rejected, and the error names its version.
  Transaction v1Msig = makeNonCoinbaseMsigTx({key1}, 1, 0, 10000);
  v1Msig.version = TRANSACTION_VERSION_1;
  ASSERT_FALSE(blockchain.check_tx_outputs(v1Msig, v9Height));
  std::string error;
  ASSERT_FALSE(boost::apply_visitor(check_tx_outputs_visitor(v1Msig, v9Height, v1Msig.outputs[0].amount, currency, error), v1Msig.outputs[0].target));
  EXPECT_EQ("contains multisignature output but have version 1", error);
}

TEST(UpgradeV9MultisigOutputs, PoolAdmissionTemplateAndReorgSafety) {
  const uint32_t v9Height = 1000;
  logging::ConsoleLogger logger;
  Currency currency = CurrencyBuilder(logger)
    .depositMinAmount(10000)
    .depositMinTerm(1)
    .upgradeHeightV9(v9Height)
    .currency();
  TransactionValidator validator;
  FakeTimeProvider timeProvider;
  tx_memory_pool pool(currency, validator, timeProvider, logger);

  crypto::PublicKey key1, key2;
  crypto::SecretKey sec1, sec2;
  crypto::generate_keys(key1, sec1);
  crypto::generate_keys(key2, sec2);

  auto makeMsigTx = [&](const std::vector<crypto::PublicKey>& keys,
                        uint32_t requiredSignatureCount,
                        uint32_t term,
                        uint64_t amount,
                        uint8_t tag) {
    Transaction tx = boost::value_initialized<Transaction>();
    tx.version = TRANSACTION_VERSION_2;
    KeyInput keyIn = boost::value_initialized<KeyInput>();
    keyIn.amount = amount + currency.minimumFeeV2();
    keyIn.outputIndexes = {0};
    keyIn.keyImage.data[0] = tag;
    tx.inputs.push_back(keyIn);
    MultisignatureOutput msigOut;
    msigOut.keys = keys;
    msigOut.requiredSignatureCount = requiredSignatureCount;
    msigOut.term = term;
    tx.outputs.push_back(TransactionOutput{amount, msigOut});
    tx.signatures.push_back(std::vector<crypto::Signature>(1));
    return tx;
  };

  // Pre-V9: pool admits zero-required-signature (non-empty and empty keys[]) and duplicate-key outputs.
  Transaction preZeroReq = makeMsigTx({key1}, 0, 0, 10000, 1);
  Transaction preZeroEmpty = makeMsigTx({}, 0, 0, 10000, 2);
  Transaction preDupKeys = makeMsigTx({key1, key1}, 2, 0, 10000, 3);

  for (const Transaction* txPtr : {&preZeroReq, &preZeroEmpty, &preDupKeys}) {
    tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
    ASSERT_TRUE(pool.add_tx(*txPtr, tvc, false, v9Height - 1));
    ASSERT_FALSE(tvc.m_verification_failed);
    ASSERT_TRUE(tvc.m_added_to_pool);
  }

  // Pre-V9 block template includes all three.
  Block preBlock;
  size_t totalSize = 0;
  uint64_t totalFee = 0;
  uint32_t preHeight = v9Height - 1;
  ASSERT_TRUE(pool.fill_block_template(preBlock, currency.blockGrantedFullRewardZone(),
    std::numeric_limits<size_t>::max(), 0, totalSize, totalFee, preHeight));
  ASSERT_EQ(3u, preBlock.transactionHashes.size());

  // At V9: block template skips all three pre-V9 pooled transactions.
  Block v9Block;
  uint32_t atV9Height = v9Height;
  ASSERT_TRUE(pool.fill_block_template(v9Block, currency.blockGrantedFullRewardZone(),
    std::numeric_limits<size_t>::max(), 0, totalSize, totalFee, atV9Height));
  ASSERT_TRUE(v9Block.transactionHashes.empty());

  // At V9: new pool admission (keptByBlock = false) rejects all invalid shapes.
  Transaction atV9ZeroReq = makeMsigTx({key1}, 0, 0, 10000, 4);
  Transaction atV9ZeroEmpty = makeMsigTx({}, 0, 0, 10000, 5);
  Transaction atV9DupAdj = makeMsigTx({key1, key1}, 2, 0, 10000, 6);
  Transaction atV9DupNonAdj = makeMsigTx({key1, key2, key1}, 2, 0, 10000, 7);

  for (const Transaction* txPtr : {&atV9ZeroReq, &atV9ZeroEmpty, &atV9DupAdj, &atV9DupNonAdj}) {
    tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
    ASSERT_FALSE(pool.add_tx(*txPtr, tvc, false, v9Height));
    ASSERT_TRUE(tvc.m_verification_failed);
    ASSERT_FALSE(tvc.m_added_to_pool);
  }

  // At V9: valid KeyOutput, term > 0 deposit (1-of-1), and distinct-key 2-of-2 multisig are admitted & templated.
  Transaction atV9KeyOut = boost::value_initialized<Transaction>();
  atV9KeyOut.version = TRANSACTION_VERSION_1;
  KeyInput keyIn = boost::value_initialized<KeyInput>();
  keyIn.amount = 10000 + currency.minimumFeeV2();
  keyIn.outputIndexes = {0};
  keyIn.keyImage.data[0] = 8;
  atV9KeyOut.inputs.push_back(keyIn);
  atV9KeyOut.outputs.push_back(TransactionOutput{10000, KeyOutput{key1}});
  atV9KeyOut.signatures.push_back(std::vector<crypto::Signature>(1));

  Transaction atV9Deposit = makeMsigTx({key1}, 1, currency.depositMinTerm(), currency.depositMinAmount(), 9);
  Transaction atV9ValidMsig = makeMsigTx({key1, key2}, 2, 0, 10000, 10);

  for (const Transaction* txPtr : {&atV9KeyOut, &atV9Deposit, &atV9ValidMsig}) {
    tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
    ASSERT_TRUE(pool.add_tx(*txPtr, tvc, false, v9Height));
    ASSERT_FALSE(tvc.m_verification_failed);
    ASSERT_TRUE(tvc.m_added_to_pool);
  }

  Block v9ValidBlock;
  ASSERT_TRUE(pool.fill_block_template(v9ValidBlock, currency.blockGrantedFullRewardZone(),
    std::numeric_limits<size_t>::max(), 0, totalSize, totalFee, atV9Height));
  ASSERT_EQ(3u, v9ValidBlock.transactionHashes.size());

  // At V9: reorg rollback (keptByBlock = true) stays accepted so saveTransactions never fails.
  Transaction reorgZeroReq = makeMsigTx({key1}, 0, 0, 10000, 11);
  Transaction reorgDupKeys = makeMsigTx({key1, key1}, 2, 0, 10000, 12);
  for (const Transaction* txPtr : {&reorgZeroReq, &reorgDupKeys}) {
    tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
    ASSERT_TRUE(pool.add_tx(*txPtr, tvc, true, v9Height));
    ASSERT_FALSE(tvc.m_verification_failed);
    ASSERT_TRUE(tvc.m_added_to_pool);
  }
}

TEST(UpgradeV9MultisigOutputs, ConsensusPushBlockAndPreForkOutputsRemainSpendable) {
  const uint32_t v9Height = 14;
  logging::ConsoleLogger logger;
  Currency currency = CurrencyBuilder(logger)
    .depositMinAmount(10000)
    .depositMinTerm(1)
    .upgradeHeightV9(v9Height)
    .currency();

  boost::filesystem::path dataDir;
  ASSERT_NO_THROW(dataDir = unit_test::createSecureTempDirectory("ccx-v9-msig-outs-"));
  struct DirCleanup {
    boost::filesystem::path path;
    DirCleanup(const DirCleanup&) = delete;
    DirCleanup& operator=(const DirCleanup&) = delete;
    ~DirCleanup() {
      boost::system::error_code ec;
      boost::filesystem::remove_all(path, ec);
    }
  } cleanup{dataDir};

  class ForwardingValidator : public cn::ITransactionValidator {
  public:
    cn::Blockchain* blockchain = nullptr;
    bool checkTransactionInputs(const cn::Transaction& tx, BlockInfo& maxUsedBlock) override {
      return blockchain->checkTransactionInputs(tx, maxUsedBlock);
    }
    bool checkTransactionInputs(const cn::Transaction& tx, BlockInfo& maxUsedBlock, BlockInfo& lastFailed) override {
      return blockchain->checkTransactionInputs(tx, maxUsedBlock, lastFailed);
    }
    bool haveSpentKeyImages(const cn::Transaction& tx) override {
      return blockchain->haveSpentKeyImages(tx);
    }
    bool checkTransactionSize(size_t blobSize) override {
      return blockchain->checkTransactionSize(blobSize);
    }
    bool getDepositCreationHeight(const cn::MultisignatureInput& input, uint32_t& height) override {
      return blockchain->getDepositCreationHeight(input, height);
    }
  };

  ForwardingValidator validator;
  FakeTimeProvider timeProvider;
  tx_memory_pool pool(currency, validator, timeProvider, logger);
  Blockchain blockchain(currency, pool, logger, false, false);
  validator.blockchain = &blockchain;

  ASSERT_TRUE(pool.init(dataDir.string()));
  ASSERT_TRUE(blockchain.init(dataDir.string(), false, false));

  AccountBase miner;
  miner.generate();

  const uint64_t baseTimestamp = static_cast<uint64_t>(time(nullptr)) - 40 * currency.difficultyTarget();
  auto makeEmptyBlock = [&](uint32_t height, uint64_t fee = 0, size_t txsSize = 0) {
    Block b = boost::value_initialized<Block>();
    b.majorVersion = blockchain.get_block_major_version_for_height(height);
    b.minorVersion = BLOCK_MINOR_VERSION_0;
    b.previousBlockHash = blockchain.getTailId();
    b.timestamp = baseTimestamp + height * currency.difficultyTarget();
    EXPECT_TRUE(currency.constructMinerTx(
      height, 0, blockchain.getCoinsInCirculation(), txsSize, fee,
      miner.getAccountKeys().address, b.baseTransaction, BinaryArray(), 11));
    return b;
  };

  auto pushCheckpointedBlock = [&](const Block& b, block_verification_context& bvc) {
    const uint32_t h = blockchain.getCurrentBlockchainHeight();
    Checkpoints cp(logger);
    EXPECT_TRUE(cp.add_checkpoint(h, common::podToHex(get_block_hash(b))));
    blockchain.setCheckpoints(std::move(cp));
    bvc = boost::value_initialized<block_verification_context>();
    const bool ok = blockchain.addNewBlock(b, bvc);
    blockchain.setCheckpoints(Checkpoints(logger));
    return ok;
  };

  // Block 1 (pre-V9): fund spendable 1-of-1 term-0 multisig outputs to power later non-coinbase txs.
  crypto::PublicKey fundPub1, fundPub2, fundPub3, fundPub4, fundPub5;
  crypto::SecretKey fundSec1, fundSec2, fundSec3, fundSec4, fundSec5;
  crypto::generate_keys(fundPub1, fundSec1);
  crypto::generate_keys(fundPub2, fundSec2);
  crypto::generate_keys(fundPub3, fundSec3);
  crypto::generate_keys(fundPub4, fundSec4);
  crypto::generate_keys(fundPub5, fundSec5);

  crypto::PublicKey outPub1, outPub2;
  crypto::SecretKey outSec1, outSec2;
  crypto::generate_keys(outPub1, outSec1);
  crypto::generate_keys(outPub2, outSec2);

  Block fundingBlock = makeEmptyBlock(1);
  uint64_t totalReward = 0;
  for (const auto& out : fundingBlock.baseTransaction.outputs) {
    totalReward += out.amount;
  }
  const uint64_t fundAmount1 = 100000;
  const uint64_t fundAmount2 = 110000;
  const uint64_t fundAmount3 = 120000;
  const uint64_t fundAmount4 = 130000;
  const uint64_t fundAmount5 = 140000;
  const uint64_t allocated = fundAmount1 + fundAmount2 + fundAmount3 + fundAmount4 + fundAmount5;
  ASSERT_GT(totalReward, allocated + 10000);
  const uint64_t remainderAmount = totalReward - allocated;

  fundingBlock.baseTransaction.version = TRANSACTION_VERSION_2;
  fundingBlock.baseTransaction.outputs.clear();
  fundingBlock.baseTransaction.outputs.push_back(TransactionOutput{fundAmount1, MultisignatureOutput{{fundPub1}, 1, 0}});
  fundingBlock.baseTransaction.outputs.push_back(TransactionOutput{fundAmount2, MultisignatureOutput{{fundPub2}, 1, 0}});
  fundingBlock.baseTransaction.outputs.push_back(TransactionOutput{fundAmount3, MultisignatureOutput{{fundPub3}, 1, 0}});
  fundingBlock.baseTransaction.outputs.push_back(TransactionOutput{fundAmount4, MultisignatureOutput{{fundPub4}, 1, 0}});
  fundingBlock.baseTransaction.outputs.push_back(TransactionOutput{fundAmount5, MultisignatureOutput{{fundPub5}, 1, 0}});
  fundingBlock.baseTransaction.outputs.push_back(TransactionOutput{remainderAmount, KeyOutput{outPub1}});

  block_verification_context bvc;
  ASSERT_TRUE(pushCheckpointedBlock(fundingBlock, bvc));
  ASSERT_TRUE(bvc.m_added_to_main_chain);

  // Advance chain past minedMoneyUnlockWindow (1 + 10 = 11) so block 1 outputs are spendable.
  while (blockchain.getCurrentBlockchainHeight() < 12u) {
    const uint32_t h = blockchain.getCurrentBlockchainHeight();
    ASSERT_TRUE(pushCheckpointedBlock(makeEmptyBlock(h), bvc));
    ASSERT_TRUE(bvc.m_added_to_main_chain);
  }
  ASSERT_EQ(12u, blockchain.getCurrentBlockchainHeight());

  auto makeSignedSpendCreatingOutputs = [&](uint64_t inAmount,
                                            const std::vector<std::pair<crypto::PublicKey, crypto::SecretKey>>& signers,
                                            const std::vector<TransactionOutput>& outputs) {
    Transaction tx = boost::value_initialized<Transaction>();
    tx.version = TRANSACTION_VERSION_2;
    tx.inputs.push_back(MultisignatureInput{inAmount, static_cast<uint8_t>(signers.size()), 0, 0});
    tx.outputs = outputs;
    const crypto::Hash prefixHash = getObjectHash(*static_cast<const TransactionPrefix*>(&tx));
    std::vector<crypto::Signature> sigs(signers.size());
    for (size_t i = 0; i < signers.size(); ++i) {
      crypto::generate_signature(prefixHash, signers[i].first, signers[i].second, sigs[i]);
    }
    tx.signatures.push_back(std::move(sigs));
    return tx;
  };

  // Pre-V9 block 12: non-coinbase tx creates zero-req (1 key), zero-req (empty keys[]), and duplicate-key outputs.
  const uint64_t zeroReqAmount = 20000;
  const uint64_t zeroEmptyAmount = 30000;
  const uint64_t dupKeyAmount = 40000;
  Transaction preV9BadShapesTx = makeSignedSpendCreatingOutputs(
    fundAmount1,
    {{fundPub1, fundSec1}},
    {
      TransactionOutput{zeroReqAmount, MultisignatureOutput{{outPub1}, 0, 0}},
      TransactionOutput{zeroEmptyAmount, MultisignatureOutput{{}, 0, 0}},
      TransactionOutput{dupKeyAmount, MultisignatureOutput{{outPub1, outPub1}, 2, 0}},
    });
  tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
  ASSERT_TRUE(pool.add_tx(preV9BadShapesTx, tvc, false, 12));

  Block preV9Block = makeEmptyBlock(
    12, fundAmount1 - (zeroReqAmount + zeroEmptyAmount + dupKeyAmount), getObjectBinarySize(preV9BadShapesTx));
  preV9Block.transactionHashes.push_back(getObjectHash(preV9BadShapesTx));
  ASSERT_TRUE(pushCheckpointedBlock(preV9Block, bvc));
  ASSERT_TRUE(bvc.m_added_to_main_chain);
  ASSERT_EQ(13u, blockchain.getCurrentBlockchainHeight());

  // Slice 4: the withdrawal interest frame is resolved from the block that created the output.
  uint32_t creationHeight = 0;
  ASSERT_TRUE(blockchain.getDepositCreationHeight(MultisignatureInput{fundAmount2, 1, 0, 0}, creationHeight));
  ASSERT_EQ(1u, creationHeight);
  ASSERT_TRUE(validator.getDepositCreationHeight(MultisignatureInput{zeroReqAmount, 1, 0, 0}, creationHeight));
  ASSERT_EQ(12u, creationHeight);
  ASSERT_FALSE(blockchain.getDepositCreationHeight(MultisignatureInput{zeroReqAmount, 1, 1, 0}, creationHeight));
  ASSERT_FALSE(blockchain.getDepositCreationHeight(MultisignatureInput{12345, 1, 0, 0}, creationHeight));

  // Push empty block 13 so next height is 14 (== v9Height).
  ASSERT_TRUE(pushCheckpointedBlock(makeEmptyBlock(13), bvc));
  ASSERT_TRUE(bvc.m_added_to_main_chain);
  ASSERT_EQ(v9Height, blockchain.getCurrentBlockchainHeight());

  // At V9 (height 14): consensus pushBlock rejects non-coinbase txs creating any invalid multisig output shape.
  auto assertV9BlockRejected = [&](const Transaction& tx, uint64_t fee) {
    tx_verification_context keptTvc = boost::value_initialized<tx_verification_context>();
    ASSERT_TRUE(pool.add_tx(tx, keptTvc, true, v9Height));
    Block badBlock = makeEmptyBlock(v9Height, fee, getObjectBinarySize(tx));
    badBlock.transactionHashes.push_back(getObjectHash(tx));
    ASSERT_FALSE(pushCheckpointedBlock(badBlock, bvc));
    ASSERT_TRUE(bvc.m_verification_failed);
    ASSERT_EQ(v9Height, blockchain.getCurrentBlockchainHeight());
  };

  Transaction v9ZeroReqTx = makeSignedSpendCreatingOutputs(
    fundAmount2, {{fundPub2, fundSec2}},
    {TransactionOutput{50000, MultisignatureOutput{{outPub1}, 0, 0}}});
  assertV9BlockRejected(v9ZeroReqTx, fundAmount2 - 50000);

  Transaction v9ZeroEmptyTx = makeSignedSpendCreatingOutputs(
    fundAmount3, {{fundPub3, fundSec3}},
    {TransactionOutput{50000, MultisignatureOutput{{}, 0, 0}}});
  assertV9BlockRejected(v9ZeroEmptyTx, fundAmount3 - 50000);

  Transaction v9DupKeyTx = makeSignedSpendCreatingOutputs(
    fundAmount4, {{fundPub4, fundSec4}},
    {TransactionOutput{50000, MultisignatureOutput{{outPub1, outPub1}, 2, 0}}});
  assertV9BlockRejected(v9DupKeyTx, fundAmount4 - 50000);

  // At V9 (height 14): existing pre-V9 outputs with requiredSignatureCount == 0 or duplicate keys stay SPENDABLE!
  // 1. Spend pre-V9 zero-req (1 key) output with 0 signatures.
  Transaction spendPreV9ZeroReq = makeSignedSpendCreatingOutputs(
    zeroReqAmount, {}, {TransactionOutput{10000, KeyOutput{outPub2}}});
  BlockInfo maxUsed;
  BlockInfo lastFailed;
  ASSERT_TRUE(blockchain.checkTransactionInputs(spendPreV9ZeroReq, maxUsed, lastFailed));

  // 2. Spend pre-V9 zero-req (empty keys[]) output with 0 signatures.
  Transaction spendPreV9ZeroEmpty = makeSignedSpendCreatingOutputs(
    zeroEmptyAmount, {}, {TransactionOutput{20000, KeyOutput{outPub2}}});
  maxUsed.clear();
  lastFailed.clear();
  ASSERT_TRUE(blockchain.checkTransactionInputs(spendPreV9ZeroEmpty, maxUsed, lastFailed));

  // 3. Spend pre-V9 duplicate-key [outPub1, outPub1] (2-of-2) output with 2 signatures from outSec1.
  Transaction spendPreV9DupKey = makeSignedSpendCreatingOutputs(
    dupKeyAmount, {{outPub1, outSec1}, {outPub1, outSec1}}, {TransactionOutput{30000, KeyOutput{outPub2}}});
  maxUsed.clear();
  lastFailed.clear();
  ASSERT_TRUE(blockchain.checkTransactionInputs(spendPreV9DupKey, maxUsed, lastFailed));

  // 4. Create valid 2-of-2 distinct-key term-0 multisig and valid 1-of-1 term > 0 deposit at V9.
  Transaction v9ValidMsigAndDeposit = makeSignedSpendCreatingOutputs(
    fundAmount5,
    {{fundPub5, fundSec5}},
    {
      TransactionOutput{50000, MultisignatureOutput{{outPub1, outPub2}, 2, 0}},
      TransactionOutput{50000, MultisignatureOutput{{outPub2}, 1, currency.depositMinTerm()}},
    });

  // Mine all four valid V9 transactions into block 14!
  const uint64_t totalValidFees =
    (zeroReqAmount - 10000) + (zeroEmptyAmount - 20000) + (dupKeyAmount - 30000) + (fundAmount5 - 100000);
  size_t totalValidSize = 0;
  std::vector<crypto::Hash> validHashes;
  for (const Transaction* txPtr : {&spendPreV9ZeroReq, &spendPreV9ZeroEmpty, &spendPreV9DupKey, &v9ValidMsigAndDeposit}) {
    tvc = boost::value_initialized<tx_verification_context>();
    ASSERT_TRUE(pool.add_tx(*txPtr, tvc, false, v9Height));
    totalValidSize += getObjectBinarySize(*txPtr);
    validHashes.push_back(getObjectHash(*txPtr));
  }

  Block v9ValidBlock = makeEmptyBlock(v9Height, totalValidFees, totalValidSize);
  v9ValidBlock.transactionHashes = validHashes;
  ASSERT_TRUE(pushCheckpointedBlock(v9ValidBlock, bvc));
  ASSERT_TRUE(bvc.m_added_to_main_chain);
  ASSERT_EQ(v9Height + 1, blockchain.getCurrentBlockchainHeight());

  ASSERT_TRUE(blockchain.deinit());
  ASSERT_TRUE(pool.deinit());
}

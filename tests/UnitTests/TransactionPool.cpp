// Copyright (c) 2012-2017 The Cryptonote developers
// Copyright (c) 2018-2023 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "gtest/gtest.h"

#include <algorithm>
#include <unordered_set>

#include <boost/filesystem/operations.hpp>

#include "SecureTempDirectory.h"

#include "CryptoNoteCore/Account.h"
#include "CryptoNoteCore/Blockchain.h"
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

    if (currency.getTransactionFee(*iter->second, 0) > fee)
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

  ASSERT_TRUE(currency.isTransactionFeeValid(zeroFeeTx, v9Height - 1, &fee));
  ASSERT_EQ(0u, fee);
  ASSERT_FALSE(currency.isTransactionFeeValid(zeroFeeTx, v9Height, &fee));
  ASSERT_FALSE(currency.isTransactionFeeValid(zeroFeeTx, v9Height + 1, &fee));

  ASSERT_TRUE(currency.isTransactionFeeValid(belowFloorTx, v9Height - 1, &fee));
  ASSERT_EQ(currency.minimumFeeV2() - 1, fee);
  ASSERT_FALSE(currency.isTransactionFeeValid(belowFloorTx, v9Height, &fee));

  // Pure term==0 multisig spend meeting or exceeding minimumFeeV2 passes at V9.
  Transaction exactFloorTx = makeMultisigSpend(10000, 10000 - currency.minimumFeeV2(), 0, 3);
  Transaction aboveFloorTx = makeMultisigSpend(10000, 10000 - (2 * currency.minimumFeeV2()), 0, 4);
  ASSERT_TRUE(currency.isTransactionFeeValid(exactFloorTx, v9Height, &fee));
  ASSERT_EQ(currency.minimumFeeV2(), fee);
  ASSERT_TRUE(currency.isTransactionFeeValid(aboveFloorTx, v9Height, &fee));
  ASSERT_EQ(2 * currency.minimumFeeV2(), fee);

  // Mixed KeyInput + term==0 MultisignatureInput still requires minimumFeeV2 at V9.
  Transaction mixedKeyAndTermZero = makeMultisigSpend(5000, 10000, 0, 5);
  KeyInput keyIn = boost::value_initialized<KeyInput>();
  keyIn.amount = 5000;
  keyIn.outputIndexes = {0};
  mixedKeyAndTermZero.inputs.push_back(keyIn);
  mixedKeyAndTermZero.signatures.push_back(std::vector<crypto::Signature>(1));
  ASSERT_TRUE(currency.isTransactionFeeValid(mixedKeyAndTermZero, v9Height - 1, &fee));
  ASSERT_FALSE(currency.isTransactionFeeValid(mixedKeyAndTermZero, v9Height, &fee));

  // Deposit withdrawal (term != 0) keeps current fee path, including MINIMUM_FEE shortcut when outputs > inputs.
  Transaction depositWithdraw = makeMultisigSpend(10000, 12000, 21900, 6);
  ASSERT_TRUE(currency.isTransactionFeeValid(depositWithdraw, v9Height, &fee));
  ASSERT_EQ(parameters::MINIMUM_FEE, fee);

  // Mixed term!=0 and term==0 multisig inputs is a deposit withdrawal -> keeps current fee path.
  Transaction mixedWithdraw = depositWithdraw;
  mixedWithdraw.inputs.push_back(MultisignatureInput{5000, 1, 7, 0});
  mixedWithdraw.signatures.push_back(std::vector<crypto::Signature>(1));
  ASSERT_TRUE(currency.isTransactionFeeValid(mixedWithdraw, v9Height, &fee));

  // Key-only 0-fee transaction (e.g. fusion / TTL) stays accepted at V9.
  Transaction keyOnlyZeroFee = boost::value_initialized<Transaction>();
  keyOnlyZeroFee.version = TRANSACTION_VERSION_1;
  keyOnlyZeroFee.inputs.push_back(keyIn);
  keyOnlyZeroFee.outputs.push_back(TransactionOutput{5000, KeyOutput{}});
  keyOnlyZeroFee.signatures.push_back(std::vector<crypto::Signature>(1));
  ASSERT_TRUE(currency.isTransactionFeeValid(keyOnlyZeroFee, v9Height, &fee));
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

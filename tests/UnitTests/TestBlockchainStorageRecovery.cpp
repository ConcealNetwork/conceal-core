// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <cstdint>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <unistd.h>
#endif

#include <boost/filesystem.hpp>

#include "gtest/gtest.h"

#include "Common/StringTools.h"
#include "CryptoNoteCore/Account.h"
#include "CryptoNoteCore/Blockchain.h"
#include "CryptoNoteCore/Checkpoints.h"
#include "CryptoNoteCore/CryptoNoteBasic.h"
#include "CryptoNoteCore/CryptoNoteFormatUtils.h"
#include "CryptoNoteCore/CryptoNoteTools.h"
#include "CryptoNoteCore/Currency.h"
#include "CryptoNoteCore/TransactionPool.h"
#include "Logging/ILogger.h"
#include "SecureTempDirectory.h"

using namespace cn;

namespace {
const uint32_t CHAIN_SIZE = 12;
const uint32_t V9_HEIGHT = 75;
const uint32_t OUTPUTS_HEIGHT = V9_HEIGHT + 1;
const uint32_t UNLOCK_HEIGHT = V9_HEIGHT + 2;
const size_t INDEX_HEADER_SIZE = sizeof(uint64_t);
const size_t INDEX_ENTRY_SIZE = sizeof(uint32_t);
const char BLOCKS_FILE[] = "blocks.dat";
const char INDEXES_FILE[] = "blockindexes.dat";
const char CACHE_FILE[] = "blockscache.dat";
const char CACHE_BACKUP_FILE[] = "blockscache.dat.bkp";
const char TAIL_PREFIX[] = "blocks.dat.tail-";
const char CORRUPT_PREFIX[] = "blockindexes.dat.corrupt-";
const char REBUILD_MESSAGE[] = "rebuilding internal structures";
const char READOPTED_MESSAGE[] = "records removed by an earlier rollback may be in use again";
// A stored block with a coinbase of one input and nothing else, every number in one byte.
const size_t MINIMUM_BLOCK_SIZE = 60;

class RecordingLogger : public logging::ILogger {
public:
  void operator()(const std::string& category, logging::Level level, boost::posix_time::ptime time,
                  const std::string& body) override {
    m_text += body;
    if (level == logging::WARNING) {
      m_warnings += body;
    }
  }

  bool contains(const std::string& text) const { return m_text.find(text) != std::string::npos; }
  bool hasWarning(const std::string& text) const {
    return m_warnings.find(text) != std::string::npos;
  }
  void clear() {
    m_text.clear();
    m_warnings.clear();
  }

private:
  std::string m_text;
  std::string m_warnings;
};

class ChainValidator : public ITransactionValidator {
public:
  Blockchain* m_blockchain = nullptr;

  bool checkTransactionInputs(const Transaction& tx, BlockInfo& maxUsedBlock) override {
    return m_blockchain->checkTransactionInputs(tx, maxUsedBlock);
  }

  bool checkTransactionInputs(const Transaction& tx, BlockInfo& maxUsedBlock,
                              BlockInfo& lastFailed) override {
    return m_blockchain->checkTransactionInputs(tx, maxUsedBlock, lastFailed);
  }

  bool haveSpentKeyImages(const Transaction& tx) override {
    return m_blockchain->haveSpentKeyImages(tx);
  }

  bool checkTransactionSize(size_t blobSize) override {
    return m_blockchain->checkTransactionSize(blobSize);
  }

  bool getDepositCreationHeight(const MultisignatureInput& input, uint32_t& height) override {
    return m_blockchain->getDepositCreationHeight(input, height);
  }
};

class WallClock : public ITimeProvider {
public:
  time_t now() override { return time(nullptr); }
};

class BlockchainStorageRecovery : public ::testing::Test {
protected:
  void SetUp() override {
    m_dataDir = unit_test::createSecureTempDirectory("ccx-storage-recovery-");
    m_currency.reset(new Currency(makeCurrency()));
    m_miner.generate();
    m_baseTimestamp = static_cast<uint64_t>(time(nullptr)) - 1000 * m_currency->difficultyTarget();

    ASSERT_TRUE(openChain(*m_currency, false));
    m_chain.push_back(m_currency->genesisBlock());
    ASSERT_NO_FATAL_FAILURE(buildChain());
    ASSERT_NO_FATAL_FAILURE(closeChain());

    m_blocksFile = readFile(BLOCKS_FILE);
    m_indexesFile = readFile(INDEXES_FILE);
    ASSERT_EQ(INDEX_HEADER_SIZE + INDEX_ENTRY_SIZE * chainSize(), m_indexesFile.size());
    ASSERT_EQ(offsetOf(chainSize()), m_blocksFile.size());
  }

  virtual Currency makeCurrency() { return CurrencyBuilder(m_logger).currency(); }

  // Adds the blocks after genesis to the open chain and to m_chain.
  virtual void buildChain() {
    while (m_chain.size() < CHAIN_SIZE) {
      m_chain.push_back(makeBlock(chainSize()));
      ASSERT_TRUE(addBlock(m_chain.back()));
    }
  }

  uint32_t chainSize() const { return static_cast<uint32_t>(m_chain.size()); }

  void TearDown() override {
    abandonChain();
    boost::system::error_code ec;
    boost::filesystem::remove_all(m_dataDir, ec);
  }

  bool openChain(const Currency& currency, bool loadExisting) {
    m_logger.clear();
    m_pool.reset(new tx_memory_pool(currency, m_validator, m_clock, m_logger));
    m_blockchain.reset(new Blockchain(currency, *m_pool, m_logger, false, false));
    m_validator.m_blockchain = m_blockchain.get();
    return m_pool->init(m_dataDir.string()) &&
           m_blockchain->init(m_dataDir.string(), loadExisting, currency.isTestnet());
  }

  bool reopenChain() { return openChain(*m_currency, true); }

  void closeChain() {
    ASSERT_TRUE(m_blockchain->deinit());
    m_pool->deinit();
    abandonChain();
  }

  // Releases the files without saving a cache.
  void abandonChain() {
    m_blockchain.reset();
    m_pool.reset();
  }

  Block makeBlock(uint32_t height, uint64_t fee = 0, size_t transactionsSize = 0) {
    Block block = boost::value_initialized<Block>();
    block.majorVersion = m_blockchain->get_block_major_version_for_height(height);
    block.minorVersion = BLOCK_MINOR_VERSION_0;
    block.previousBlockHash = m_blockchain->getTailId();
    block.timestamp = m_baseTimestamp + height * m_currency->difficultyTarget();
    EXPECT_TRUE(m_currency->constructMinerTx(
        height, 0, m_blockchain->getCoinsInCirculation(), transactionsSize, fee,
        m_miner.getAccountKeys().address, block.baseTransaction, BinaryArray(), 64));
    return block;
  }

  bool addBlock(const Block& block) {
    block_verification_context bvc = boost::value_initialized<block_verification_context>();
    return m_blockchain->addNewBlock(block, bvc) && bvc.m_added_to_main_chain;
  }

  std::string path(const std::string& name) const { return (m_dataDir / name).string(); }

  std::string readFile(const std::string& name) const {
    std::ifstream file(path(name), std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
  }

  void writeFile(const std::string& name, const std::string& data) const {
    std::ofstream file(path(name), std::ios::binary | std::ios::trunc);
    file.write(data.data(), static_cast<std::streamsize>(data.size()));
    ASSERT_TRUE(file.good());
  }

  std::vector<std::string> filesWithPrefix(const std::string& prefix) const {
    std::vector<std::string> names;
    for (boost::filesystem::directory_iterator it(m_dataDir), end; it != end; ++it) {
      const std::string name = it->path().filename().string();
      if (name.compare(0, prefix.size(), prefix) == 0) {
        names.push_back(name);
      }
    }
    return names;
  }

  // Offset of a record in the undamaged blocks file.
  size_t offsetOf(uint32_t height) const {
    size_t offset = 0;
    for (uint32_t i = 0; i < height; ++i) {
      uint32_t size = 0;
      std::memcpy(&size, &m_indexesFile[INDEX_HEADER_SIZE + INDEX_ENTRY_SIZE * i], sizeof size);
      offset += size;
    }
    return offset;
  }

  template <class T> static std::string withValue(std::string data, size_t offset, T value) {
    std::memcpy(&data[offset], &value, sizeof value);
    return data;
  }

  std::string indexWithCount(uint64_t count) const { return withValue(m_indexesFile, 0, count); }

  static std::string indexWithEntry(const std::string& index, uint32_t height, uint32_t size) {
    return withValue(index, INDEX_HEADER_SIZE + INDEX_ENTRY_SIZE * height, size);
  }

  uint32_t sizeOf(uint32_t height) const {
    return static_cast<uint32_t>(offsetOf(height + 1) - offsetOf(height));
  }

  // Changes the stored copy of the coinbase, which follows the block. The record still parses.
  std::string blocksWithDamagedRecord(uint32_t height) const {
    std::string blocks = m_blocksFile;
    const std::string extra(m_chain[height].baseTransaction.extra.begin(),
                            m_chain[height].baseTransaction.extra.end());
    const size_t stored = blocks.rfind(extra, offsetOf(height + 1) - extra.size());
    EXPECT_NE(std::string::npos, stored);
    EXPECT_GT(stored, offsetOf(height));
    blocks[stored + extra.size() - 1] ^= 1;
    return blocks;
  }

  void expectStoreFiles(const std::string& blocks, const std::string& indexes) const {
    EXPECT_TRUE(blocks == readFile(BLOCKS_FILE));
    EXPECT_TRUE(indexes == readFile(INDEXES_FILE));
  }

  void expectNoSideFiles() const {
    EXPECT_TRUE(filesWithPrefix(TAIL_PREFIX).empty());
    EXPECT_TRUE(filesWithPrefix(CORRUPT_PREFIX).empty());
    EXPECT_TRUE(filesWithPrefix("blockindexes.dat.tmp").empty());
  }

  // Opens a damaged store, expects its first keptBlocks blocks, then syncs the rest again.
  void expectRecovery(uint32_t keptBlocks) {
    ASSERT_TRUE(reopenChain());
    ASSERT_EQ(keptBlocks, m_blockchain->getCurrentBlockchainHeight());
    ASSERT_EQ(get_block_hash(m_chain[keptBlocks - 1]), m_blockchain->getTailId());
    for (uint32_t height = keptBlocks; height < chainSize(); ++height) {
      ASSERT_TRUE(addBlock(m_chain[height])) << height;
    }
    closeChain();
    expectStoreFiles(m_blocksFile, m_indexesFile);

    ASSERT_TRUE(reopenChain());
    ASSERT_EQ(chainSize(), m_blockchain->getCurrentBlockchainHeight());
    ASSERT_EQ(get_block_hash(m_chain.back()), m_blockchain->getTailId());
    ASSERT_FALSE(m_logger.contains(REBUILD_MESSAGE));
  }

  void expectSingleSideFile(const std::string& prefix, const std::string& content) const {
    const std::vector<std::string> names = filesWithPrefix(prefix);
    ASSERT_EQ(1u, names.size());
    EXPECT_TRUE(content == readFile(names.front()));
  }

  // All blocks come back from a damaged index, because blocks.dat is intact.
  void expectAllBlocksKept(const std::string& damagedIndex) {
    writeFile(INDEXES_FILE, damagedIndex);
    ASSERT_NO_FATAL_FAILURE(expectRecovery(chainSize()));
    ASSERT_NO_FATAL_FAILURE(expectSingleSideFile(CORRUPT_PREFIX, damagedIndex));
    EXPECT_TRUE(filesWithPrefix(TAIL_PREFIX).empty());
  }

  // Leaves 10 of the 12 blocks in the index. The other two stay in blocks.dat.
  void rollBackTwoBlocks() {
    ASSERT_TRUE(reopenChain());
    ASSERT_TRUE(m_blockchain->rollbackBlockchainTo(CHAIN_SIZE - 3));
    ASSERT_NO_FATAL_FAILURE(closeChain());
    ASSERT_EQ(indexWithCount(CHAIN_SIZE - 2), readFile(INDEXES_FILE));
    ASSERT_TRUE(m_blocksFile == readFile(BLOCKS_FILE));
  }

  // A damaged index still says how many blocks the rollback left.
  void expectRolledBackBlocksMovedAside(const std::string& damagedIndex) {
    ASSERT_NO_FATAL_FAILURE(rollBackTwoBlocks());
    writeFile(INDEXES_FILE, damagedIndex);
    ASSERT_NO_FATAL_FAILURE(expectRecovery(CHAIN_SIZE - 2));
    ASSERT_NO_FATAL_FAILURE(
        expectSingleSideFile(TAIL_PREFIX, m_blocksFile.substr(offsetOf(CHAIN_SIZE - 2))));
    ASSERT_NO_FATAL_FAILURE(expectSingleSideFile(CORRUPT_PREFIX, damagedIndex));
  }

  // Names and contents of all files.
  std::map<std::string, std::string> readDataDir() const {
    std::map<std::string, std::string> files;
    for (const std::string& name : filesWithPrefix("")) {
      files[name] = readFile(name);
    }
    return files;
  }

  RecordingLogger m_logger;
  WallClock m_clock;
  ChainValidator m_validator;
  std::unique_ptr<Currency> m_currency;
  std::unique_ptr<tx_memory_pool> m_pool;
  std::unique_ptr<Blockchain> m_blockchain;
  boost::filesystem::path m_dataDir;
  AccountBase m_miner;
  uint64_t m_baseTimestamp = 0;
  std::vector<Block> m_chain;
  std::string m_blocksFile;
  std::string m_indexesFile;
};

// A chain across the V9 height that passes every earlier block version first. V9 is height-only:
// its blocks keep major version 8. The last two blocks, which a shortened index loses, hold the V9
// multisig transactions.
class BlockchainStorageRecoveryV9 : public BlockchainStorageRecovery {
protected:
  Currency makeCurrency() override {
    // Version 4 starts early: with fewer than 11 blocks its difficulty is fixed, and later it would
    // round the minimum difficulty of this chain down to 0.
    return CurrencyBuilder(m_logger)
        .testnet(true)
        .upgradeHeightV3(2)
        .upgradeHeightV6(3)
        .upgradeHeightV9(V9_HEIGHT)
        .currency();
  }

  void buildChain() override {
    const uint64_t escrowAmount = 100000;
    const uint64_t fundingAmount = 3000000;
    const uint64_t depositAmount = m_currency->depositMinAmount();
    const KeyPair first = generateKeyPair();
    const KeyPair second = generateKeyPair();

    ASSERT_NO_FATAL_FAILURE(addBlockWithEscrow(escrowAmount, fundingAmount, first, second));
    while (chainSize() < OUTPUTS_HEIGHT) {
      ASSERT_NO_FATAL_FAILURE(addCheckpointedBlock(makeBlock(chainSize())));
    }

    // A term-0 2-of-2 output and a deposit.
    Transaction outputs = makeSpend(fundingAmount, 1);
    outputs.outputs.push_back(
        TransactionOutput{500000, MultisignatureOutput{{first.publicKey, second.publicKey}, 2, 0}});
    outputs.outputs.push_back(TransactionOutput{
        depositAmount, MultisignatureOutput{{first.publicKey}, 1, m_currency->depositMinTermV3()}});
    sign(outputs, {first});
    ASSERT_NO_FATAL_FAILURE(addBlockWith(outputs, fundingAmount - 500000 - depositAmount));

    // Spends the term-0 escrow in the first block that its unlock height allows.
    Transaction unlock = makeSpend(escrowAmount, 2);
    unlock.unlockTime = UNLOCK_HEIGHT;
    unlock.outputs.push_back(TransactionOutput{10000, KeyOutput{first.publicKey}});
    sign(unlock, {first, second});
    ASSERT_NO_FATAL_FAILURE(addBlockWith(unlock, escrowAmount - 10000));

    ASSERT_EQ(UNLOCK_HEIGHT + 1, chainSize());
    for (uint32_t height = V9_HEIGHT; height < chainSize(); ++height) {
      ASSERT_TRUE(m_currency->isUpgradeV9Active(height));
      ASSERT_EQ(BLOCK_MAJOR_VERSION_8, m_chain[height].majorVersion);
    }
  }

  // The checkpoint replaces proof of work for this block only.
  void addCheckpointedBlock(const Block& block) {
    Checkpoints checkpoints(m_logger);
    ASSERT_TRUE(checkpoints.add_checkpoint(chainSize(), common::podToHex(get_block_hash(block))));
    m_blockchain->setCheckpoints(std::move(checkpoints));
    ASSERT_TRUE(addBlock(block)) << chainSize();
    m_blockchain->setCheckpoints(Checkpoints(m_logger));
    m_chain.push_back(block);
  }

  // Splits the coinbase of block 1 into a 2-of-2 escrow, a 1-of-1 output, and the rest.
  void addBlockWithEscrow(uint64_t escrowAmount, uint64_t fundingAmount, const KeyPair& first,
                          const KeyPair& second) {
    Block block = makeBlock(chainSize());
    Transaction& coinbase = block.baseTransaction;
    const uint64_t reward = get_outs_money_amount(coinbase);
    ASSERT_GT(reward, escrowAmount + fundingAmount);
    coinbase.version = TRANSACTION_VERSION_2;
    coinbase.outputs.clear();
    coinbase.outputs.push_back(TransactionOutput{
        escrowAmount, MultisignatureOutput{{first.publicKey, second.publicKey}, 2, 0}});
    coinbase.outputs.push_back(
        TransactionOutput{fundingAmount, MultisignatureOutput{{first.publicKey}, 1, 0}});
    coinbase.outputs.push_back(
        TransactionOutput{reward - escrowAmount - fundingAmount,
                          KeyOutput{m_miner.getAccountKeys().address.spendPublicKey}});
    addCheckpointedBlock(block);
  }

  void addBlockWith(const Transaction& transaction, uint64_t fee) {
    tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
    ASSERT_TRUE(m_pool->add_tx(transaction, tvc, false, chainSize()));
    Block block = makeBlock(chainSize(), fee, getObjectBinarySize(transaction));
    block.transactionHashes.push_back(getObjectHash(transaction));
    addCheckpointedBlock(block);
  }

  // Spends the first term-0 multisig output of this amount.
  static Transaction makeSpend(uint64_t amount, uint8_t signatureCount) {
    Transaction transaction = boost::value_initialized<Transaction>();
    transaction.version = TRANSACTION_VERSION_2;
    transaction.inputs.push_back(MultisignatureInput{amount, signatureCount, 0, 0});
    return transaction;
  }

  static void sign(Transaction& transaction, const std::vector<KeyPair>& signers) {
    const crypto::Hash hash = getObjectHash(static_cast<const TransactionPrefix&>(transaction));
    std::vector<crypto::Signature> signatures(signers.size());
    for (size_t i = 0; i < signers.size(); ++i) {
      crypto::generate_signature(hash, signers[i].publicKey, signers[i].secretKey, signatures[i]);
    }
    transaction.signatures.push_back(signatures);
  }

  void expectMultisigTransactionsKept() {
    for (const uint32_t height : {OUTPUTS_HEIGHT, UNLOCK_HEIGHT}) {
      ASSERT_EQ(1u, m_chain[height].transactionHashes.size());
      EXPECT_TRUE(m_blockchain->haveTransaction(m_chain[height].transactionHashes[0])) << height;
    }
  }
};
} // namespace

TEST_F(BlockchainStorageRecovery, HealthyStoreIsUnchangedAndReusesCache) {
  ASSERT_TRUE(reopenChain());
  ASSERT_EQ(CHAIN_SIZE, m_blockchain->getCurrentBlockchainHeight());
  ASSERT_FALSE(m_logger.contains(REBUILD_MESSAGE));
  abandonChain();
  expectStoreFiles(m_blocksFile, m_indexesFile);
  expectNoSideFiles();
}

TEST_F(BlockchainStorageRecovery, EmptyDirectoryStartsFromGenesis) {
  boost::filesystem::remove(path(BLOCKS_FILE));
  boost::filesystem::remove(path(INDEXES_FILE));
  boost::filesystem::remove(path(CACHE_FILE));
  ASSERT_NO_FATAL_FAILURE(expectRecovery(1));
  expectNoSideFiles();
}

TEST_F(BlockchainStorageRecovery, IndexTruncatedMidEntryKeepsCompleteEntries) {
  expectAllBlocksKept(m_indexesFile.substr(0, m_indexesFile.size() - 6));
}

TEST_F(BlockchainStorageRecovery, IndexWithOnlyAHeaderIsRebuilt) {
  expectAllBlocksKept(m_indexesFile.substr(0, INDEX_HEADER_SIZE));
}

TEST_F(BlockchainStorageRecovery, IndexCountLargerThanFile) {
  const std::string damaged = indexWithCount(UINT64_C(1) << 60);
  writeFile(INDEXES_FILE, damaged);
  ASSERT_TRUE(reopenChain());
  ASSERT_EQ(CHAIN_SIZE, m_blockchain->getCurrentBlockchainHeight());
  EXPECT_TRUE(m_logger.hasWarning(READOPTED_MESSAGE));
  EXPECT_TRUE(m_logger.hasWarning("Kept height: " + std::to_string(CHAIN_SIZE - 1)));
  abandonChain();
  expectStoreFiles(m_blocksFile, m_indexesFile);
  expectSingleSideFile(CORRUPT_PREFIX, damaged);
  EXPECT_TRUE(filesWithPrefix(TAIL_PREFIX).empty());
}

// The largest count that the file could hold is believed, and one more is not.
TEST_F(BlockchainStorageRecovery, IndexCountIsLimitedByTheMinimumBlockSize) {
  const uint64_t largest = m_blocksFile.size() / MINIMUM_BLOCK_SIZE;
  ASSERT_LT(CHAIN_SIZE, largest);

  writeFile(INDEXES_FILE, indexWithCount(largest));
  ASSERT_TRUE(reopenChain());
  EXPECT_EQ(CHAIN_SIZE, m_blockchain->getCurrentBlockchainHeight());
  EXPECT_FALSE(m_logger.contains(READOPTED_MESSAGE));
  abandonChain();

  writeFile(INDEXES_FILE, indexWithCount(largest + 1));
  ASSERT_TRUE(reopenChain());
  EXPECT_EQ(CHAIN_SIZE, m_blockchain->getCurrentBlockchainHeight());
  EXPECT_TRUE(m_logger.hasWarning(READOPTED_MESSAGE));
}

TEST_F(BlockchainStorageRecovery, TruncatedBlocksDropTheIncompleteRecord) {
  writeFile(BLOCKS_FILE, m_blocksFile.substr(0, m_blocksFile.size() - 50));
  ASSERT_NO_FATAL_FAILURE(expectRecovery(CHAIN_SIZE - 1));
}

// The zero entry ends the usable part of the index. The scan finds the rest.
TEST_F(BlockchainStorageRecovery, ZeroSizeEntryEndsTheChain) {
  expectAllBlocksKept(indexWithEntry(m_indexesFile, 8, 0));
}

TEST_F(BlockchainStorageRecovery, OversizedEntryKeepsAllBlocks) {
  expectAllBlocksKept(indexWithEntry(m_indexesFile, 4, sizeOf(4) + 1));
}

TEST_F(BlockchainStorageRecovery, EntryPastTheEndOfTheFileKeepsAllBlocks) {
  expectAllBlocksKept(indexWithEntry(m_indexesFile, 4, UINT32_MAX));
}

TEST_F(BlockchainStorageRecovery, OversizedFirstEntryKeepsAllBlocks) {
  expectAllBlocksKept(indexWithEntry(m_indexesFile, 0, sizeOf(0) + 1));
}

TEST_F(BlockchainStorageRecovery, TruncatedIndexAndDamagedBlockKeepsBlocksBeforeIt) {
  const uint32_t damagedHeight = 9;
  const std::string blocks = blocksWithDamagedRecord(damagedHeight);
  writeFile(BLOCKS_FILE, blocks);
  writeFile(INDEXES_FILE, m_indexesFile.substr(0, INDEX_HEADER_SIZE + INDEX_ENTRY_SIZE * 6 + 2));
  ASSERT_NO_FATAL_FAILURE(expectRecovery(damagedHeight));
  expectSingleSideFile(TAIL_PREFIX, blocks.substr(offsetOf(damagedHeight)));
}

TEST_F(BlockchainStorageRecovery, WrongEntryAndLaterDamagedBlockKeepsBlocksBeforeIt) {
  const uint32_t damagedHeight = 8;
  const std::string blocks = blocksWithDamagedRecord(damagedHeight);
  writeFile(BLOCKS_FILE, blocks);
  writeFile(INDEXES_FILE, indexWithEntry(m_indexesFile, 4, sizeOf(4) + 1));
  ASSERT_NO_FATAL_FAILURE(expectRecovery(damagedHeight));
  expectSingleSideFile(TAIL_PREFIX, blocks.substr(offsetOf(damagedHeight)));
}

TEST_F(BlockchainStorageRecovery, ZeroedTailIsDropped) {
  std::string damaged = m_blocksFile;
  const size_t start = offsetOf(CHAIN_SIZE - 2) + 10;
  damaged.replace(start, damaged.size() - start, damaged.size() - start, '\0');
  writeFile(BLOCKS_FILE, damaged);
  ASSERT_NO_FATAL_FAILURE(expectRecovery(CHAIN_SIZE - 2));
  expectSingleSideFile(TAIL_PREFIX, damaged.substr(offsetOf(CHAIN_SIZE - 2)));
}

TEST_F(BlockchainStorageRecovery, LastRecordWithForeignTransactionIsDropped) {
  writeFile(BLOCKS_FILE, blocksWithDamagedRecord(CHAIN_SIZE - 1));
  ASSERT_NO_FATAL_FAILURE(expectRecovery(CHAIN_SIZE - 1));
}

TEST_F(BlockchainStorageRecovery, MissingIndexIsRebuilt) {
  boost::filesystem::remove(path(INDEXES_FILE));
  ASSERT_TRUE(reopenChain());
  ASSERT_EQ(CHAIN_SIZE, m_blockchain->getCurrentBlockchainHeight());
  ASSERT_FALSE(m_logger.contains(REBUILD_MESSAGE));
  abandonChain();
  expectStoreFiles(m_blocksFile, m_indexesFile);
  expectNoSideFiles();
}

TEST_F(BlockchainStorageRecoveryV9, V9BlocksSurviveMissingIndex) {
  boost::filesystem::remove(path(INDEXES_FILE));
  ASSERT_NO_FATAL_FAILURE(expectRecovery(chainSize()));
  expectNoSideFiles();
  expectMultisigTransactionsKept();
}

// Six bytes are the last entry and half of the one before it.
TEST_F(BlockchainStorageRecoveryV9, V9BlocksSurviveTruncatedIndex) {
  ASSERT_NO_FATAL_FAILURE(expectAllBlocksKept(m_indexesFile.substr(0, m_indexesFile.size() - 6)));
  expectMultisigTransactionsKept();
}

TEST_F(BlockchainStorageRecovery, ShortIndexHeaderIsRebuilt) {
  const std::string damaged = m_indexesFile.substr(0, 4);
  writeFile(INDEXES_FILE, damaged);
  ASSERT_NO_FATAL_FAILURE(expectRecovery(CHAIN_SIZE));
  expectSingleSideFile(CORRUPT_PREFIX, damaged);
  EXPECT_TRUE(filesWithPrefix(TAIL_PREFIX).empty());
}

TEST_F(BlockchainStorageRecovery, RebuildStopsAtDamageAndKeepsTheSuffixAside) {
  const uint32_t damagedHeight = 6;
  const std::string damaged = blocksWithDamagedRecord(damagedHeight);
  writeFile(BLOCKS_FILE, damaged);
  boost::filesystem::remove(path(INDEXES_FILE));
  ASSERT_NO_FATAL_FAILURE(expectRecovery(damagedHeight));
  expectSingleSideFile(TAIL_PREFIX, damaged.substr(offsetOf(damagedHeight)));
}

TEST_F(BlockchainStorageRecovery, IndexWithoutAnyBlockBytesStartsFromGenesis) {
  writeFile(BLOCKS_FILE, "");
  ASSERT_NO_FATAL_FAILURE(expectRecovery(1));
  expectSingleSideFile(CORRUPT_PREFIX, m_indexesFile);
  EXPECT_TRUE(filesWithPrefix(TAIL_PREFIX).empty());
}

TEST_F(BlockchainStorageRecovery, RolledBackBlocksAreNotAdopted) {
  ASSERT_NO_FATAL_FAILURE(rollBackTwoBlocks());
  ASSERT_TRUE(reopenChain());
  ASSERT_EQ(CHAIN_SIZE - 2, m_blockchain->getCurrentBlockchainHeight());
  abandonChain();
  expectStoreFiles(m_blocksFile, indexWithCount(CHAIN_SIZE - 2));
  expectNoSideFiles();
}

TEST_F(BlockchainStorageRecovery, RolledBackBlocksAreNotAdoptedAfterAWrongEntry) {
  expectRolledBackBlocksMovedAside(
      indexWithEntry(indexWithCount(CHAIN_SIZE - 2), 5, sizeOf(5) + 1));
}

TEST_F(BlockchainStorageRecovery, RolledBackBlocksAreNotAdoptedAfterATruncatedIndex) {
  expectRolledBackBlocksMovedAside(
      indexWithCount(CHAIN_SIZE - 2).substr(0, INDEX_HEADER_SIZE + INDEX_ENTRY_SIZE * 7 + 2));
}

// Without an index nothing tells rolled-back blocks from current ones.
TEST_F(BlockchainStorageRecovery, MissingIndexAfterRollbackReadoptsWithWarning) {
  ASSERT_NO_FATAL_FAILURE(rollBackTwoBlocks());
  boost::filesystem::remove(path(INDEXES_FILE));
  ASSERT_TRUE(reopenChain());
  ASSERT_EQ(CHAIN_SIZE, m_blockchain->getCurrentBlockchainHeight());
  EXPECT_TRUE(m_logger.hasWarning(READOPTED_MESSAGE));
  EXPECT_TRUE(m_logger.hasWarning("Kept height: " + std::to_string(CHAIN_SIZE - 1)));
  abandonChain();
  expectStoreFiles(m_blocksFile, m_indexesFile);
  expectNoSideFiles();
}

TEST_F(BlockchainStorageRecovery, PlanReportsTheRepairWithoutWriting) {
  const uint32_t damagedHeight = 9;
  writeFile(BLOCKS_FILE, blocksWithDamagedRecord(damagedHeight));
  writeFile(INDEXES_FILE, m_indexesFile.substr(0, INDEX_HEADER_SIZE + INDEX_ENTRY_SIZE * 6 + 2));
  const std::map<std::string, std::string> before = readDataDir();

  m_pool.reset(new tx_memory_pool(*m_currency, m_validator, m_clock, m_logger));
  m_blockchain.reset(new Blockchain(*m_currency, *m_pool, m_logger, false, false));
  swapped_vector::RepairPlan plan;
  ASSERT_TRUE(m_blockchain->planStorageRepair(m_dataDir.string(), plan));
  EXPECT_TRUE(plan.isDamaged);
  EXPECT_TRUE(plan.hasListedCount);
  EXPECT_EQ(damagedHeight, plan.sizes.size());
  EXPECT_EQ(6u, plan.indexedCount);
  EXPECT_EQ(CHAIN_SIZE - damagedHeight, plan.droppedCount());
  EXPECT_EQ(offsetOf(damagedHeight), plan.end);

  m_blockchain->setStorageReadOnly();
  EXPECT_FALSE(m_blockchain->init(m_dataDir.string(), true, false));
  abandonChain();
  EXPECT_TRUE(before == readDataDir());
}

TEST_F(BlockchainStorageRecovery, ReadOnlyStorageIsLoadedButNotChanged) {
  const std::map<std::string, std::string> before = readDataDir();
  m_pool.reset(new tx_memory_pool(*m_currency, m_validator, m_clock, m_logger));
  m_blockchain.reset(new Blockchain(*m_currency, *m_pool, m_logger, false, false));
  m_blockchain->setStorageReadOnly();
  ASSERT_TRUE(m_blockchain->init(m_dataDir.string(), true, false));
  EXPECT_EQ(CHAIN_SIZE, m_blockchain->getCurrentBlockchainHeight());
  EXPECT_FALSE(m_blockchain->rollbackBlockchainTo(CHAIN_SIZE - 3));
  EXPECT_FALSE(m_blockchain->rebuildBlocks());
  abandonChain();
  EXPECT_TRUE(before == readDataDir());
}

#ifndef _WIN32
TEST_F(BlockchainStorageRecovery, InaccessibleFilesAreNotModified) {
  if (geteuid() == 0) {
    return; // Permissions do not bind root.
  }
  using boost::filesystem::permissions;

  permissions(path(INDEXES_FILE), boost::filesystem::owner_read);
  EXPECT_FALSE(reopenChain());
  abandonChain();
  expectStoreFiles(m_blocksFile, m_indexesFile);

  const std::string damaged = m_indexesFile.substr(0, m_indexesFile.size() - 6);
  permissions(path(INDEXES_FILE), boost::filesystem::owner_read | boost::filesystem::owner_write);
  writeFile(INDEXES_FILE, damaged);
  permissions(path(BLOCKS_FILE), boost::filesystem::owner_read);
  EXPECT_FALSE(reopenChain());
  abandonChain();
  expectStoreFiles(m_blocksFile, damaged);

  boost::filesystem::remove(path(INDEXES_FILE));
  EXPECT_FALSE(reopenChain());
  abandonChain();
  EXPECT_FALSE(boost::filesystem::exists(path(INDEXES_FILE)));
  expectStoreFiles(m_blocksFile, "");
  expectNoSideFiles();
}
#endif

TEST_F(BlockchainStorageRecovery, ChainFromAnotherNetworkIsNotModified) {
  const Currency testnet = CurrencyBuilder(m_logger).testnet(true).currency();
  ASSERT_NE(m_currency->genesisBlockHash(), testnet.genesisBlockHash());

  const std::string damaged = m_indexesFile.substr(0, m_indexesFile.size() - 6);
  writeFile(INDEXES_FILE, damaged);
  EXPECT_FALSE(openChain(testnet, true));
  abandonChain();
  expectStoreFiles(m_blocksFile, damaged);

  boost::filesystem::remove(path(INDEXES_FILE));
  EXPECT_FALSE(openChain(testnet, true));
  abandonChain();
  EXPECT_FALSE(boost::filesystem::exists(path(INDEXES_FILE)));
  expectStoreFiles(m_blocksFile, "");
  expectNoSideFiles();
}

TEST_F(BlockchainStorageRecovery, NotLoadingExistingSkipsRecovery) {
  const std::string damaged = m_indexesFile.substr(0, m_indexesFile.size() - 6);
  writeFile(INDEXES_FILE, damaged);
  EXPECT_FALSE(openChain(*m_currency, false));
  abandonChain();
  expectStoreFiles(m_blocksFile, damaged);

  boost::filesystem::remove(path(INDEXES_FILE));
  ASSERT_TRUE(openChain(*m_currency, false));
  EXPECT_EQ(1u, m_blockchain->getCurrentBlockchainHeight());
  expectNoSideFiles();
}

TEST_F(BlockchainStorageRecovery, MatchingBackupCacheIsUsedAfterRepair) {
  ASSERT_TRUE(reopenChain());
  ASSERT_TRUE(m_blockchain->rollbackBlockchainTo(CHAIN_SIZE - 2));
  // The rollback leaves the deposit index one block long, so store a rebuilt cache.
  ASSERT_TRUE(m_blockchain->rebuildCache());
  closeChain();
  boost::filesystem::rename(path(CACHE_FILE), path(CACHE_BACKUP_FILE));

  writeFile(INDEXES_FILE, m_indexesFile);
  writeFile(BLOCKS_FILE, m_blocksFile.substr(0, m_blocksFile.size() - 50));
  ASSERT_TRUE(reopenChain());
  ASSERT_EQ(CHAIN_SIZE - 1, m_blockchain->getCurrentBlockchainHeight());
  ASSERT_FALSE(m_logger.contains(REBUILD_MESSAGE));
  ASSERT_TRUE(addBlock(m_chain.back()));
}

// The backup shares transactionsmap.dat and spentkeys.dat with the newer cache.
TEST_F(BlockchainStorageRecovery, BackupCacheWithNewerMapsIsRebuilt) {
  ASSERT_TRUE(reopenChain());
  ASSERT_TRUE(m_blockchain->rollbackBlockchainTo(CHAIN_SIZE - 2));
  ASSERT_TRUE(m_blockchain->rebuildCache());
  ASSERT_TRUE(m_blockchain->storeCache());
  boost::filesystem::rename(path(CACHE_FILE), path(CACHE_BACKUP_FILE));
  ASSERT_TRUE(addBlock(m_chain.back()));
  closeChain();

  writeFile(BLOCKS_FILE, m_blocksFile.substr(0, m_blocksFile.size() - 50));
  ASSERT_TRUE(reopenChain());
  ASSERT_EQ(CHAIN_SIZE - 1, m_blockchain->getCurrentBlockchainHeight());
  ASSERT_TRUE(m_logger.contains(REBUILD_MESSAGE));
  ASSERT_FALSE(m_blockchain->haveTransaction(getObjectHash(m_chain.back().baseTransaction)));
  ASSERT_TRUE(addBlock(m_chain.back()));
}

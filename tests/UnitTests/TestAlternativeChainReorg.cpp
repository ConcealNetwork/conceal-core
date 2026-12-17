// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <ctime>
#include <list>
#include <memory>
#include <unordered_set>
#include <vector>

#include <boost/filesystem/operations.hpp>

#include "gtest/gtest.h"

#include "crypto/crypto.h"
#include "CryptoNoteCore/Account.h"
#include "CryptoNoteCore/Blockchain.h"
#include "CryptoNoteCore/CryptoNoteFormatUtils.h"
#include "CryptoNoteCore/CryptoNoteTools.h"
#include "CryptoNoteCore/Currency.h"
#include "CryptoNoteCore/TransactionPool.h"
#include "Logging/ConsoleLogger.h"
#include "SecureTempDirectory.h"

using namespace cn;

namespace
{
  const size_t FUNDING_OUTPUT_COUNT = 8;
  const uint64_t TX_FEE = 1000;
  const uint64_t WITHDRAWAL_RETAINER = parameters::MINIMUM_FEE;
  const uint32_t PRE_V9_HEIGHT = 1000;
  const uint32_t FUNDED_CHAIN_SIZE = 12;
  const uint32_t DEPOSIT_TERM = 4;
  const uint32_t DEPOSIT_HEIGHT = FUNDED_CHAIN_SIZE;
  const uint32_t WITHDRAWAL_HEIGHT = DEPOSIT_HEIGHT + DEPOSIT_TERM + 1;
  const uint32_t DEPOSIT_V9_HEIGHT = WITHDRAWAL_HEIGHT + 1;

  class ForwardingValidator : public ITransactionValidator
  {
  public:
    Blockchain *m_blockchain = nullptr;

    bool checkTransactionInputs(const Transaction &tx, BlockInfo &maxUsedBlock) override
    {
      return m_blockchain->checkTransactionInputs(tx, maxUsedBlock);
    }

    bool checkTransactionInputs(const Transaction &tx, BlockInfo &maxUsedBlock, BlockInfo &lastFailed) override
    {
      return m_blockchain->checkTransactionInputs(tx, maxUsedBlock, lastFailed);
    }

    bool haveSpentKeyImages(const Transaction &tx) override
    {
      return m_blockchain->haveSpentKeyImages(tx);
    }

    bool checkTransactionSize(size_t blobSize) override
    {
      return m_blockchain->checkTransactionSize(blobSize);
    }

    bool getDepositCreationHeight(const MultisignatureInput &input, uint32_t &height) override
    {
      return m_blockchain->getDepositCreationHeight(input, height);
    }
  };

  class SystemTimeProvider : public ITimeProvider
  {
  public:
    time_t now() override { return time(nullptr); }
  };

  struct FundingOutput
  {
    crypto::PublicKey publicKey;
    crypto::SecretKey secretKey;
    uint64_t amount;
  };

  class AltChainReorg : public ::testing::Test
  {
  protected:
    AltChainReorg() : m_logger(logging::WARNING) {}

    void TearDown() override
    {
      if (m_blockchain)
      {
        m_blockchain->deinit();
      }
      if (m_pool)
      {
        m_pool->deinit();
      }
      m_blockchain.reset();
      m_pool.reset();
      if (!m_dataDir.empty())
      {
        boost::system::error_code ec;
        boost::filesystem::remove_all(m_dataDir, ec);
      }
    }

    // Main chain of FUNDED_CHAIN_SIZE blocks; block 1 pays FUNDING_OUTPUT_COUNT known key outputs
    // with distinct amounts, each spendable from height FUNDED_CHAIN_SIZE with global index 0.
    void initChain(uint32_t v9Height)
    {
      initChain(CurrencyBuilder(m_logger).upgradeHeightV9(v9Height).currency());
    }

    void initChain(const Currency &currency)
    {
      m_dataDir = unit_test::createSecureTempDirectory("ccx-alt-reorg-");
      m_currency.reset(new Currency(currency));
      m_pool.reset(new tx_memory_pool(*m_currency, m_validator, m_timeProvider, m_logger));
      m_blockchain.reset(new Blockchain(*m_currency, *m_pool, m_logger, false, false));
      m_validator.m_blockchain = m_blockchain.get();
      ASSERT_TRUE(m_pool->init(m_dataDir.string()));
      ASSERT_TRUE(m_blockchain->init(m_dataDir.string(), false, false));

      m_miner.generate();
      m_baseTimestamp = static_cast<uint64_t>(time(nullptr)) - 1000 * m_currency->difficultyTarget();

      Block fundingBlock = makeBlock(m_blockchain->getTailId(), 1, {});
      uint64_t totalReward = get_outs_money_amount(fundingBlock.baseTransaction);
      fundingBlock.baseTransaction.outputs.clear();
      for (size_t i = 0; i < FUNDING_OUTPUT_COUNT; ++i)
      {
        FundingOutput funding;
        crypto::generate_keys(funding.publicKey, funding.secretKey);
        funding.amount = static_cast<uint64_t>(i + 1) * 1000000 + TX_FEE;
        ASSERT_GT(totalReward, funding.amount);
        totalReward -= funding.amount;
        fundingBlock.baseTransaction.outputs.push_back(TransactionOutput{funding.amount, KeyOutput{funding.publicKey}});
        m_funding.push_back(funding);
      }
      crypto::PublicKey changeKey;
      crypto::SecretKey changeSecret;
      crypto::generate_keys(changeKey, changeSecret);
      fundingBlock.baseTransaction.outputs.push_back(TransactionOutput{totalReward, KeyOutput{changeKey}});
      ASSERT_TRUE(addBlock(fundingBlock));

      while (m_blockchain->getCurrentBlockchainHeight() < FUNDED_CHAIN_SIZE)
      {
        ASSERT_TRUE(addBlock(makeBlock(m_blockchain->getTailId(), m_blockchain->getCurrentBlockchainHeight(), {})));
      }
    }

    Block makeBlock(const crypto::Hash &previousBlockHash, uint32_t height, const std::vector<Transaction> &txs)
    {
      Block block = boost::value_initialized<Block>();
      block.majorVersion = m_blockchain->get_block_major_version_for_height(height);
      block.minorVersion = BLOCK_MINOR_VERSION_0;
      block.previousBlockHash = previousBlockHash;
      block.timestamp = m_baseTimestamp + height * m_currency->difficultyTarget();

      uint64_t fee = 0;
      size_t txsSize = 0;
      for (const Transaction &tx : txs)
      {
        fee += m_currency->getTransactionFee(tx, height, Currency::DepositHeightLookup());
        txsSize += getObjectBinarySize(tx);
        block.transactionHashes.push_back(getObjectHash(tx));
      }

      EXPECT_TRUE(m_currency->constructMinerTx(height, 0, m_blockchain->getCoinsInCirculation(), txsSize, fee,
                                               m_miner.getAccountKeys().address, block.baseTransaction, BinaryArray(), 64));
      return block;
    }

    // Each call uses a fresh output key, so two spends of one funding output differ by hash but share the key image.
    Transaction makeSpend(size_t fundingIndex, const std::vector<uint64_t> &outputAmounts)
    {
      std::vector<TransactionOutput> outputs;
      for (uint64_t amount : outputAmounts)
      {
        crypto::PublicKey outKey;
        crypto::SecretKey outSecret;
        crypto::generate_keys(outKey, outSecret);
        outputs.push_back(TransactionOutput{amount, KeyOutput{outKey}});
      }
      return makeSpendTo(fundingIndex, TRANSACTION_VERSION_1, outputs);
    }

    Transaction makeSpendTo(size_t fundingIndex, uint8_t version, const std::vector<TransactionOutput> &outputs)
    {
      const FundingOutput &funding = m_funding[fundingIndex];
      Transaction tx = boost::value_initialized<Transaction>();
      tx.version = version;

      KeyInput input = boost::value_initialized<KeyInput>();
      input.amount = funding.amount;
      input.outputIndexes = {0};
      crypto::generate_key_image(funding.publicKey, funding.secretKey, input.keyImage);
      tx.inputs.push_back(input);
      tx.outputs = outputs;

      const crypto::Hash prefixHash = getObjectHash(*static_cast<const TransactionPrefix *>(&tx));
      std::vector<const crypto::PublicKey *> ring = {&funding.publicKey};
      std::vector<crypto::Signature> signatures(1);
      crypto::generate_ring_signature(prefixHash, input.keyImage, ring, funding.secretKey, 0, signatures.data());
      tx.signatures.push_back(std::move(signatures));
      return tx;
    }

    Transaction makeStandardSpend(size_t fundingIndex)
    {
      return makeSpend(fundingIndex, {static_cast<uint64_t>(fundingIndex + 1) * 1000000});
    }

    // Deposit at DEPOSIT_HEIGHT (the V3 height), mined and matured; the next height is WITHDRAWAL_HEIGHT.
    // Withdrawn at WITHDRAWAL_HEIGHT it is v3 priced; from DEPOSIT_V9_HEIGHT the creation-height
    // lookup prices it with the legacy formula.
    void initMaturedDeposit()
    {
      ASSERT_NO_FATAL_FAILURE(initChain(CurrencyBuilder(m_logger)
                                            .upgradeHeightV9(DEPOSIT_V9_HEIGHT)
                                            .depositMinTerm(1)
                                            .depositMinTermV3(DEPOSIT_TERM)
                                            .depositHeightV3(DEPOSIT_HEIGHT)
                                            .currency()));

      crypto::generate_keys(m_depositKey, m_depositSecret);
      m_depositAmount = m_funding[0].amount - TX_FEE;
      const Transaction depositTx = makeSpendTo(
          0, TRANSACTION_VERSION_2,
          {TransactionOutput{m_depositAmount, MultisignatureOutput{{m_depositKey}, 1, DEPOSIT_TERM}}});
      ASSERT_NO_FATAL_FAILURE(addToPool(depositTx, false));
      ASSERT_TRUE(addBlock(makeBlock(m_blockchain->getTailId(), DEPOSIT_HEIGHT, {depositTx})));
      ASSERT_TRUE(m_bvc.m_added_to_main_chain);
      while (m_blockchain->getCurrentBlockchainHeight() < WITHDRAWAL_HEIGHT)
      {
        ASSERT_TRUE(addBlock(makeBlock(m_blockchain->getTailId(), m_blockchain->getCurrentBlockchainHeight(), {})));
      }
    }

    // Withdraws principal plus v3 interest less the retainer, as pretty key outputs.
    Transaction makeV3Withdrawal()
    {
      const uint64_t v3Interest = m_currency->calculateInterest(m_depositAmount, DEPOSIT_TERM, WITHDRAWAL_HEIGHT - DEPOSIT_TERM);
      const uint64_t legacyInterest = m_currency->calculateInterest(m_depositAmount, DEPOSIT_TERM, DEPOSIT_HEIGHT);
      EXPECT_GT(v3Interest, legacyInterest + WITHDRAWAL_RETAINER);

      Transaction tx = boost::value_initialized<Transaction>();
      tx.version = TRANSACTION_VERSION_2;
      tx.inputs.push_back(MultisignatureInput{m_depositAmount, 1, 0, DEPOSIT_TERM});
      auto addOutput = [&tx](uint64_t amount)
      {
        crypto::PublicKey outKey;
        crypto::SecretKey outSecret;
        crypto::generate_keys(outKey, outSecret);
        tx.outputs.push_back(TransactionOutput{amount, KeyOutput{outKey}});
      };
      decompose_amount_into_digits(m_depositAmount + v3Interest - WITHDRAWAL_RETAINER, 0, addOutput, addOutput);

      const crypto::Hash prefixHash = getObjectHash(*static_cast<const TransactionPrefix *>(&tx));
      crypto::Signature signature;
      crypto::generate_signature(prefixHash, m_depositKey, m_depositSecret, signature);
      tx.signatures.push_back({signature});
      return tx;
    }

    bool addBlock(const Block &block)
    {
      m_bvc = boost::value_initialized<block_verification_context>();
      return m_blockchain->addNewBlock(block, m_bvc);
    }

    void addToPool(const Transaction &tx, bool keptByBlock)
    {
      tx_verification_context tvc = boost::value_initialized<tx_verification_context>();
      ASSERT_TRUE(m_pool->add_tx(tx, tvc, keptByBlock, m_blockchain->getCurrentBlockchainHeight()));
      ASSERT_TRUE(m_pool->have_tx(getObjectHash(tx)));
    }

    // Runs the pool's chain-spent sweep, as a new main-chain block does.
    bool sweepChainSpentTransactions()
    {
      return m_pool->on_blockchain_inc(m_blockchain->getCurrentBlockchainHeight(), m_blockchain->getTailId());
    }

    std::unordered_set<crypto::Hash> alternativeBlockHashes()
    {
      std::list<Block> blocks;
      m_blockchain->getAlternativeBlocks(blocks);
      std::unordered_set<crypto::Hash> hashes;
      for (const Block &block : blocks)
      {
        hashes.insert(get_block_hash(block));
      }
      return hashes;
    }

    logging::ConsoleLogger m_logger;
    std::unique_ptr<Currency> m_currency;
    ForwardingValidator m_validator;
    SystemTimeProvider m_timeProvider;
    std::unique_ptr<tx_memory_pool> m_pool;
    std::unique_ptr<Blockchain> m_blockchain;
    boost::filesystem::path m_dataDir;
    AccountBase m_miner;
    uint64_t m_baseTimestamp = 0;
    std::vector<FundingOutput> m_funding;
    crypto::PublicKey m_depositKey;
    crypto::SecretKey m_depositSecret;
    uint64_t m_depositAmount = 0;
    block_verification_context m_bvc;
  };
}

TEST_F(AltChainReorg, HeavierAltChainOmittingDisplacedTxSwitches)
{
  ASSERT_NO_FATAL_FAILURE(initChain(PRE_V9_HEIGHT));
  const crypto::Hash parent = m_blockchain->getTailId();

  const Transaction txMainOnly = makeStandardSpend(0);
  const Transaction txShared = makeStandardSpend(1);
  const crypto::Hash txMainOnlyHash = getObjectHash(txMainOnly);
  const crypto::Hash txSharedHash = getObjectHash(txShared);
  ASSERT_NO_FATAL_FAILURE(addToPool(txMainOnly, false));
  ASSERT_NO_FATAL_FAILURE(addToPool(txShared, false));

  const Block m1 = makeBlock(parent, 12, {txMainOnly, txShared});
  ASSERT_TRUE(addBlock(m1));
  ASSERT_TRUE(m_bvc.m_added_to_main_chain);
  const Block m2 = makeBlock(get_block_hash(m1), 13, {});
  ASSERT_TRUE(addBlock(m2));
  ASSERT_FALSE(m_pool->have_tx(txSharedHash));

  // A1 re-mines only the shared transaction, which is cached from the main chain.
  const Block a1 = makeBlock(parent, 12, {txShared});
  ASSERT_TRUE(addBlock(a1));
  ASSERT_FALSE(m_bvc.m_added_to_main_chain);
  ASSERT_EQ(1u, m_blockchain->altTxCacheCount());
  const Block a2 = makeBlock(get_block_hash(a1), 13, {});
  ASSERT_TRUE(addBlock(a2));
  ASSERT_FALSE(m_bvc.m_added_to_main_chain);

  const Block a3 = makeBlock(get_block_hash(a2), 14, {});
  ASSERT_TRUE(addBlock(a3));
  ASSERT_TRUE(m_bvc.m_switched_to_alt_chain);
  ASSERT_EQ(get_block_hash(a3), m_blockchain->getTailId());
  ASSERT_EQ(15u, m_blockchain->getCurrentBlockchainHeight());

  ASSERT_TRUE(m_pool->have_tx(txMainOnlyHash));
  ASSERT_FALSE(m_pool->have_tx(txSharedHash));
  ASSERT_TRUE(m_blockchain->haveTransaction(txSharedHash));
  ASSERT_FALSE(m_blockchain->haveTransaction(txMainOnlyHash));

  const std::unordered_set<crypto::Hash> expectedAlt = {get_block_hash(m1), get_block_hash(m2)};
  ASSERT_EQ(expectedAlt, alternativeBlockHashes());
  ASSERT_EQ(2u, m_blockchain->altTxCacheCount());
  ASSERT_EQ(getObjectBinarySize(txMainOnly) + getObjectBinarySize(txShared), m_blockchain->altTxCacheBytes());
}

TEST_F(AltChainReorg, ConflictingAltSpendSurvivesChainSpentSweep)
{
  ASSERT_NO_FATAL_FAILURE(initChain(PRE_V9_HEIGHT));
  const crypto::Hash parent = m_blockchain->getTailId();

  const Transaction txMainSpend = makeStandardSpend(2);
  const Transaction txAltSpend = makeStandardSpend(2);
  const crypto::Hash txMainSpendHash = getObjectHash(txMainSpend);
  const crypto::Hash txAltSpendHash = getObjectHash(txAltSpend);
  ASSERT_NE(txMainSpendHash, txAltSpendHash);

  ASSERT_NO_FATAL_FAILURE(addToPool(txMainSpend, false));
  const Block m1 = makeBlock(parent, 12, {txMainSpend});
  ASSERT_TRUE(addBlock(m1));
  ASSERT_TRUE(m_bvc.m_added_to_main_chain);

  ASSERT_NO_FATAL_FAILURE(addToPool(txAltSpend, true));
  const Block a1 = makeBlock(parent, 12, {txAltSpend});
  ASSERT_TRUE(addBlock(a1));
  ASSERT_FALSE(m_bvc.m_added_to_main_chain);
  ASSERT_EQ(1u, m_blockchain->altTxCacheCount());

  ASSERT_TRUE(sweepChainSpentTransactions());
  ASSERT_FALSE(m_pool->have_tx(txAltSpendHash));
  ASSERT_EQ(1u, m_blockchain->altTxCacheCount());
  ASSERT_EQ(getObjectBinarySize(txAltSpend), m_blockchain->altTxCacheBytes());

  const Block a2 = makeBlock(get_block_hash(a1), 13, {});
  ASSERT_TRUE(addBlock(a2));
  ASSERT_TRUE(m_bvc.m_switched_to_alt_chain);
  ASSERT_EQ(get_block_hash(a2), m_blockchain->getTailId());
  ASSERT_TRUE(m_blockchain->haveTransaction(txAltSpendHash));
  ASSERT_FALSE(m_blockchain->haveTransaction(txMainSpendHash));
  ASSERT_TRUE(m_pool->have_tx(txMainSpendHash));
  ASSERT_FALSE(m_pool->have_tx(txAltSpendHash));

  // Displaced M1 is alternative now and caches its transaction; A1's entry was released.
  const std::unordered_set<crypto::Hash> expectedAlt = {get_block_hash(m1)};
  ASSERT_EQ(expectedAlt, alternativeBlockHashes());
  ASSERT_EQ(1u, m_blockchain->altTxCacheCount());
  ASSERT_EQ(getObjectBinarySize(txMainSpend), m_blockchain->altTxCacheBytes());

  ASSERT_TRUE(sweepChainSpentTransactions());
  ASSERT_FALSE(m_pool->have_tx(txMainSpendHash));
}

TEST_F(AltChainReorg, FailedFirstAltBlockAtV9RollsBack)
{
  const uint32_t v9Height = FUNDED_CHAIN_SIZE;
  ASSERT_NO_FATAL_FAILURE(initChain(v9Height));
  const crypto::Hash parent = m_blockchain->getTailId();

  const Transaction unrelatedTx = makeStandardSpend(3);
  ASSERT_NO_FATAL_FAILURE(addToPool(unrelatedTx, false));

  const Block m1 = makeBlock(parent, v9Height, {});
  ASSERT_TRUE(addBlock(m1));
  ASSERT_TRUE(m_bvc.m_added_to_main_chain);

  // Zero outputs: valid before V9, rejected by consensus from V9.
  const Transaction zeroOutputTx = makeSpend(4, {});
  ASSERT_NO_FATAL_FAILURE(addToPool(zeroOutputTx, true));
  const Block a1 = makeBlock(parent, v9Height, {zeroOutputTx});
  ASSERT_TRUE(addBlock(a1));
  ASSERT_FALSE(m_bvc.m_added_to_main_chain);
  ASSERT_EQ(1u, m_blockchain->altTxCacheCount());

  const Block a2 = makeBlock(get_block_hash(a1), v9Height + 1, {});
  ASSERT_FALSE(addBlock(a2));
  ASSERT_TRUE(m_bvc.m_verification_failed);
  ASSERT_FALSE(m_bvc.m_switched_to_alt_chain);

  ASSERT_EQ(get_block_hash(m1), m_blockchain->getTailId());
  ASSERT_EQ(v9Height + 1, m_blockchain->getCurrentBlockchainHeight());
  ASSERT_TRUE(m_pool->have_tx(getObjectHash(unrelatedTx)));
  ASSERT_TRUE(m_pool->have_tx(getObjectHash(zeroOutputTx)));
  ASSERT_FALSE(m_blockchain->haveTransaction(getObjectHash(zeroOutputTx)));
  ASSERT_TRUE(alternativeBlockHashes().empty());
  ASSERT_EQ(0u, m_blockchain->altTxCacheCount());
  ASSERT_EQ(0u, m_blockchain->altTxCacheBytes());
}

TEST_F(AltChainReorg, FailedSecondAltBlockAtV9RollsBackChainAndPool)
{
  const uint32_t v9Height = FUNDED_CHAIN_SIZE + 1;
  ASSERT_NO_FATAL_FAILURE(initChain(v9Height));
  const crypto::Hash parent = m_blockchain->getTailId();

  const Transaction unrelatedTx = makeStandardSpend(3);
  const Transaction txShared = makeStandardSpend(1);
  const Transaction txMainSpend = makeStandardSpend(2);
  const Transaction txAltOnly = makeStandardSpend(2);
  const crypto::Hash txSharedHash = getObjectHash(txShared);
  const crypto::Hash txMainSpendHash = getObjectHash(txMainSpend);
  const crypto::Hash txAltOnlyHash = getObjectHash(txAltOnly);
  ASSERT_NO_FATAL_FAILURE(addToPool(unrelatedTx, false));
  ASSERT_NO_FATAL_FAILURE(addToPool(txShared, false));
  ASSERT_NO_FATAL_FAILURE(addToPool(txMainSpend, false));

  const Block m1 = makeBlock(parent, FUNDED_CHAIN_SIZE, {txShared, txMainSpend});
  ASSERT_TRUE(addBlock(m1));
  ASSERT_TRUE(m_bvc.m_added_to_main_chain);

  ASSERT_NO_FATAL_FAILURE(addToPool(txAltOnly, true));
  const Block a1 = makeBlock(parent, FUNDED_CHAIN_SIZE, {txShared, txAltOnly});
  ASSERT_TRUE(addBlock(a1));
  ASSERT_FALSE(m_bvc.m_added_to_main_chain);
  ASSERT_EQ(2u, m_blockchain->altTxCacheCount());

  // The sweep drops the conflicting alt spend from the pool; only the cache still holds it.
  ASSERT_TRUE(sweepChainSpentTransactions());
  ASSERT_FALSE(m_pool->have_tx(txAltOnlyHash));

  // A1 (pre-V9) connects; A2 at the V9 height carries a non-decomposed key output.
  const Transaction nonPrettyTx = makeSpend(4, {1234});
  ASSERT_NO_FATAL_FAILURE(addToPool(nonPrettyTx, true));
  const Block a2 = makeBlock(get_block_hash(a1), v9Height, {nonPrettyTx});
  ASSERT_FALSE(addBlock(a2));
  ASSERT_TRUE(m_bvc.m_verification_failed);

  // M1 was re-pushed from the pool, including the transaction A1 had taken and returned.
  ASSERT_EQ(get_block_hash(m1), m_blockchain->getTailId());
  ASSERT_EQ(FUNDED_CHAIN_SIZE + 1, m_blockchain->getCurrentBlockchainHeight());
  ASSERT_TRUE(m_blockchain->haveTransaction(txSharedHash));
  ASSERT_TRUE(m_blockchain->haveTransaction(txMainSpendHash));
  ASSERT_FALSE(m_blockchain->haveTransaction(txAltOnlyHash));

  ASSERT_TRUE(m_pool->have_tx(getObjectHash(unrelatedTx)));
  ASSERT_TRUE(m_pool->have_tx(getObjectHash(nonPrettyTx)));
  ASSERT_FALSE(m_pool->have_tx(txAltOnlyHash));
  ASSERT_FALSE(m_pool->have_tx(txSharedHash));
  ASSERT_FALSE(m_pool->have_tx(txMainSpendHash));

  // A2 is erased with its cache reference; A1 stays a valid alternative block.
  const std::unordered_set<crypto::Hash> expectedAlt = {get_block_hash(a1)};
  ASSERT_EQ(expectedAlt, alternativeBlockHashes());
  ASSERT_EQ(2u, m_blockchain->altTxCacheCount());
  ASSERT_EQ(getObjectBinarySize(txShared) + getObjectBinarySize(txAltOnly), m_blockchain->altTxCacheBytes());
}

// The displaced block's transactions return to the pool priced at that block's height.
// One height later is V9: the creation-height lookup would move this withdrawal from v3
// to the legacy formula, its outputs would exceed its inputs, and the switch would fail.
TEST_F(AltChainReorg, DisplacedWithdrawalBeforeV9ReturnsToPoolAtItsOwnHeight)
{
  ASSERT_NO_FATAL_FAILURE(initMaturedDeposit());
  const Transaction withdrawalTx = makeV3Withdrawal();
  const crypto::Hash withdrawalHash = getObjectHash(withdrawalTx);

  const crypto::Hash parent = m_blockchain->getTailId();
  ASSERT_NO_FATAL_FAILURE(addToPool(withdrawalTx, false));
  const Block m1 = makeBlock(parent, WITHDRAWAL_HEIGHT, {withdrawalTx});
  ASSERT_TRUE(addBlock(m1));
  ASSERT_TRUE(m_bvc.m_added_to_main_chain);
  ASSERT_TRUE(m_blockchain->haveTransaction(withdrawalHash));

  const Block a1 = makeBlock(parent, WITHDRAWAL_HEIGHT, {});
  ASSERT_TRUE(addBlock(a1));
  ASSERT_FALSE(m_bvc.m_added_to_main_chain);
  const Block a2 = makeBlock(get_block_hash(a1), DEPOSIT_V9_HEIGHT, {});
  ASSERT_TRUE(addBlock(a2));
  ASSERT_TRUE(m_bvc.m_switched_to_alt_chain);

  ASSERT_EQ(get_block_hash(a2), m_blockchain->getTailId());
  ASSERT_FALSE(m_blockchain->haveTransaction(withdrawalHash));
  ASSERT_TRUE(m_pool->have_tx(withdrawalHash));
}

// Admitted before V9 with v3 interest, the withdrawal reaches an alternative block at V9,
// where the creation-height lookup gives legacy interest. The switch pushes that block
// without the pool or semantic checks, so pushBlock itself must refuse the overspend.
TEST_F(AltChainReorg, AltBlockAtV9WithOverspendingWithdrawalIsRejected)
{
  ASSERT_NO_FATAL_FAILURE(initMaturedDeposit());
  const Transaction withdrawalTx = makeV3Withdrawal();
  const crypto::Hash withdrawalHash = getObjectHash(withdrawalTx);
  Blockchain &blockchain = *m_blockchain;
  const Currency::DepositHeightLookup creationHeight = [&blockchain](const MultisignatureInput &input, uint32_t &height)
  {
    return blockchain.getDepositCreationHeight(input, height);
  };
  ASSERT_GT(get_outs_money_amount(withdrawalTx),
            m_currency->getTransactionAllInputsAmount(withdrawalTx, DEPOSIT_V9_HEIGHT, creationHeight));

  const crypto::Hash parent = m_blockchain->getTailId();
  ASSERT_NO_FATAL_FAILURE(addToPool(withdrawalTx, false));
  const Block m1 = makeBlock(parent, WITHDRAWAL_HEIGHT, {});
  ASSERT_TRUE(addBlock(m1));
  ASSERT_TRUE(m_bvc.m_added_to_main_chain);

  const Block a1 = makeBlock(parent, WITHDRAWAL_HEIGHT, {});
  ASSERT_TRUE(addBlock(a1));
  ASSERT_FALSE(m_bvc.m_added_to_main_chain);
  const Block a2 = makeBlock(get_block_hash(a1), DEPOSIT_V9_HEIGHT, {withdrawalTx});
  ASSERT_FALSE(addBlock(a2));
  ASSERT_TRUE(m_bvc.m_verification_failed);
  ASSERT_FALSE(m_bvc.m_switched_to_alt_chain);

  ASSERT_EQ(get_block_hash(m1), m_blockchain->getTailId());
  ASSERT_FALSE(m_blockchain->haveTransaction(withdrawalHash));
}

TEST_F(AltChainReorg, SharedAltTxIsCachedOnceAndRefcounted)
{
  ASSERT_NO_FATAL_FAILURE(initChain(PRE_V9_HEIGHT));
  const crypto::Hash parent = m_blockchain->getTailId();

  const Block m1 = makeBlock(parent, 12, {});
  ASSERT_TRUE(addBlock(m1));

  const Transaction txShared = makeStandardSpend(5);
  const size_t txSharedSize = getObjectBinarySize(txShared);
  ASSERT_NO_FATAL_FAILURE(addToPool(txShared, false));

  const Block b1 = makeBlock(parent, 12, {txShared});
  ASSERT_TRUE(addBlock(b1));
  const Block b2 = makeBlock(parent, 12, {txShared});
  ASSERT_TRUE(addBlock(b2));
  ASSERT_EQ(2u, alternativeBlockHashes().size());
  ASSERT_EQ(1u, m_blockchain->altTxCacheCount());
  ASSERT_EQ(txSharedSize, m_blockchain->altTxCacheBytes());

  // Switching onto B1 releases its reference; B2 still holds the entry.
  const Block b1Child = makeBlock(get_block_hash(b1), 13, {});
  ASSERT_TRUE(addBlock(b1Child));
  ASSERT_TRUE(m_bvc.m_switched_to_alt_chain);
  ASSERT_TRUE(m_blockchain->haveTransaction(getObjectHash(txShared)));
  const std::unordered_set<crypto::Hash> expectedAlt = {get_block_hash(b2), get_block_hash(m1)};
  ASSERT_EQ(expectedAlt, alternativeBlockHashes());
  ASSERT_EQ(1u, m_blockchain->altTxCacheCount());
  ASSERT_EQ(txSharedSize, m_blockchain->altTxCacheBytes());

  ASSERT_TRUE(m_blockchain->resetAndSetGenesisBlock(m_currency->genesisBlock()));
  ASSERT_TRUE(alternativeBlockHashes().empty());
  ASSERT_EQ(0u, m_blockchain->altTxCacheCount());
  ASSERT_EQ(0u, m_blockchain->altTxCacheBytes());
}

TEST_F(AltChainReorg, DuplicateTxHashInAltBlockReleasesCleanly)
{
  ASSERT_NO_FATAL_FAILURE(initChain(PRE_V9_HEIGHT));
  const crypto::Hash parent = m_blockchain->getTailId();

  const Block m1 = makeBlock(parent, 12, {});
  ASSERT_TRUE(addBlock(m1));

  const Transaction tx = makeStandardSpend(6);
  ASSERT_NO_FATAL_FAILURE(addToPool(tx, false));
  const Block d1 = makeBlock(parent, 12, {tx, tx});
  ASSERT_TRUE(addBlock(d1));
  ASSERT_EQ(1u, m_blockchain->altTxCacheCount());
  ASSERT_EQ(getObjectBinarySize(tx), m_blockchain->altTxCacheBytes());

  // The duplicate spend fails validation; erasing D1 must release the single reference.
  const Block d2 = makeBlock(get_block_hash(d1), 13, {});
  ASSERT_FALSE(addBlock(d2));
  ASSERT_TRUE(m_bvc.m_verification_failed);
  ASSERT_EQ(get_block_hash(m1), m_blockchain->getTailId());
  ASSERT_TRUE(m_pool->have_tx(getObjectHash(tx)));
  ASSERT_TRUE(alternativeBlockHashes().empty());
  ASSERT_EQ(0u, m_blockchain->altTxCacheCount());
  ASSERT_EQ(0u, m_blockchain->altTxCacheBytes());
}

TEST_F(AltChainReorg, ByteCapBoundsCacheWithoutBlockingSwitch)
{
  ASSERT_NO_FATAL_FAILURE(initChain(PRE_V9_HEIGHT));
  const crypto::Hash parent = m_blockchain->getTailId();

  const Block m1 = makeBlock(parent, 12, {});
  ASSERT_TRUE(addBlock(m1));

  const Transaction txA = makeStandardSpend(5);
  const Transaction txB = makeStandardSpend(6);
  const size_t txASize = getObjectBinarySize(txA);
  ASSERT_NO_FATAL_FAILURE(addToPool(txA, false));
  ASSERT_NO_FATAL_FAILURE(addToPool(txB, false));

  m_blockchain->setAltTxCacheMaxBytes(txASize);
  const Block c1 = makeBlock(parent, 12, {txA, txB});
  ASSERT_TRUE(addBlock(c1));
  ASSERT_EQ(1u, m_blockchain->altTxCacheCount());
  ASSERT_EQ(txASize, m_blockchain->altTxCacheBytes());

  m_blockchain->setAltTxCacheMaxBytes(0);
  const Block c2 = makeBlock(parent, 12, {txB});
  ASSERT_TRUE(addBlock(c2));
  ASSERT_EQ(1u, m_blockchain->altTxCacheCount());
  ASSERT_EQ(txASize, m_blockchain->altTxCacheBytes());

  // txB was never cached; the switch still resolves it from the pool.
  const Block c1Child = makeBlock(get_block_hash(c1), 13, {});
  ASSERT_TRUE(addBlock(c1Child));
  ASSERT_TRUE(m_bvc.m_switched_to_alt_chain);
  ASSERT_TRUE(m_blockchain->haveTransaction(getObjectHash(txA)));
  ASSERT_TRUE(m_blockchain->haveTransaction(getObjectHash(txB)));
  ASSERT_FALSE(m_pool->have_tx(getObjectHash(txB)));
  ASSERT_EQ(0u, m_blockchain->altTxCacheCount());
  ASSERT_EQ(0u, m_blockchain->altTxCacheBytes());
}

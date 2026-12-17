// Copyright (c) 2012-2017 The Cryptonote developers
// Copyright (c) 2018-2023 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "gtest/gtest.h"

#include <limits>

#include "crypto/crypto.h"
#include "CryptoNoteCore/Currency.h"
#include "CryptoNoteCore/TransactionApi.h"
#include "Logging/ConsoleLogger.h"

#include "TransactionApiHelpers.h"

using namespace cn;

namespace {

class CurrencyTest : public testing::Test {
public:
  // Above every uint32 lock height, so the legacy cases below (which include a
  // uint32_t(-1) lock) keep testing the pre-V5 formulas.
  static constexpr uint64_t NO_INTEREST_END = UINT64_C(1) << 32;
  const uint64_t fixed_amount = 1000;
  const uint32_t fixed_term = 400;
  CurrencyTest() :
        builder(m_logger),
        defaultCurrency(builder.currency()), fixedCurrency(builder.depositHeightV5(NO_INTEREST_END)
                                                               .depositMaxTotalRate(10)
                                                               .depositMinTotalRateFactor(10)
                                                               .depositMinTerm(1)
                                                               .depositMaxTerm(401)
                                                               .currency()) {
  }
  void setupTransactionInputs(int inputs = 1) {
    while (inputs --> 0) {
      transaction.inputs.emplace_back(MultisignatureInput{fixed_amount, 1, 4, fixed_term});
    }
  }
  void setupTransactionOutputs(int outputs = 1) {
    while (outputs --> 0) {
      transaction.outputs.push_back(TransactionOutput{fixed_amount, MultisignatureOutput{{}, 1, fixed_term}});
    }
  }

  logging::ConsoleLogger m_logger;
  CurrencyBuilder builder;
  Transaction transaction;
  Currency defaultCurrency;
  Currency fixedCurrency;
  uint64_t fee;

  const std::vector<uint32_t> heights = {
      0 + fixed_term,
      parameters::END_MULTIPLIER_BLOCK - 1 + fixed_term,
      parameters::END_MULTIPLIER_BLOCK + fixed_term,
      parameters::END_MULTIPLIER_BLOCK + 1 + fixed_term,
      static_cast<uint32_t>(-1)};
  uint64_t multiplier(uint32_t h) const { return h <= parameters::END_MULTIPLIER_BLOCK ? parameters::MULTIPLIER_FACTOR : 1; }
};

TEST_F(CurrencyTest, calculateInterestZero) {
  auto currency = builder.depositMaxTotalRate(1).depositMinTotalRateFactor(0).depositMinTerm(0).depositMaxTerm(1).currency();
  for (auto h : heights){
	ASSERT_TRUE(currency.calculateInterest(0, 1, h) == 0);
  }
}

TEST_F(CurrencyTest, calculateInterestReal) {
  for (auto h : heights){
	ASSERT_EQ(fixedCurrency.calculateInterest(fixed_amount, fixed_term, h), 99*multiplier(h));
  }
}

TEST_F(CurrencyTest, calculateInterestNoOverflow) {
  auto currency = builder.depositMaxTotalRate(100).depositMinTotalRateFactor(0).depositMaxTerm(100000).currency();  
  for (auto h : heights){
	ASSERT_EQ(currency.calculateInterest(0xffffffffffff, 100000, h), 0xffffffffffff*multiplier(h));
  }
}

TEST_F(CurrencyTest, calculateTotalTransactionInterestEmpty) {
  auto currency = builder.depositMaxTotalRate(0).depositMinTotalRateFactor(0).depositMaxTerm(1).currency();
  for (auto h : heights){
	ASSERT_EQ(currency.calculateTotalTransactionInterest(transaction, h, Currency::DepositHeightLookup()), 0);
  }
}

TEST_F(CurrencyTest, calculateTotalTransactionInterestOneTransaction)
{
  setupTransactionInputs();
  ASSERT_EQ(transaction.inputs.size(), 1);
  for (auto h : heights)
  {
    ASSERT_EQ(fixedCurrency.calculateTotalTransactionInterest(transaction, h, Currency::DepositHeightLookup()), 99 * multiplier(h - fixed_term));
  }
}

TEST_F(CurrencyTest, calculateTotalTransactionInterestThreeTransactions)
{
  setupTransactionInputs(3);
  ASSERT_EQ(transaction.inputs.size(), 3);
  for (auto h : heights)
  {
    ASSERT_EQ(fixedCurrency.calculateTotalTransactionInterest(transaction, h, Currency::DepositHeightLookup()), 99 * 3 * multiplier(h - fixed_term));
  }
}

TEST_F(CurrencyTest, calculateTotalTransactionInterestNonDepositInput)
{
  transaction.inputs.emplace_back(MultisignatureInput{1, 2, 4, 0});
  ASSERT_EQ(transaction.inputs.size(), 1);
  for (auto h : heights)
  {
    ASSERT_EQ(fixedCurrency.calculateTotalTransactionInterest(transaction, h, Currency::DepositHeightLookup()), 0);
  }
}

TEST_F(CurrencyTest, calculateTotalTransactionInterestMixedInput)
{
  setupTransactionInputs(10);
  transaction.inputs.emplace_back(MultisignatureInput{1, 2, 4, 0});
  transaction.inputs.emplace_back(MultisignatureInput{1, 2, 4, 0});
  ASSERT_EQ(transaction.inputs.size(), 12);
  for (auto h : heights)
  {
    ASSERT_EQ(fixedCurrency.calculateTotalTransactionInterest(transaction, h, Currency::DepositHeightLookup()), 99 * 10 * multiplier(h - fixed_term));
  }
}

TEST_F(CurrencyTest, getTransactionInputAmountInputToKey) {
	for (auto h : heights){
		ASSERT_EQ(defaultCurrency.getTransactionInputAmount(KeyInput{10, {}, {}}, h, Currency::DepositHeightLookup()), 10);
	}
}

TEST_F(CurrencyTest, getTransactionInputAmountMultisignature) {
	for (auto h : heights){
		ASSERT_EQ(defaultCurrency.getTransactionInputAmount(MultisignatureInput{10, 1, 2, 0}, h, Currency::DepositHeightLookup()), 10);
	}
}

TEST_F(CurrencyTest, getTransactionInputAmountDeposit)
{
  for (auto h : heights)
  {
    ASSERT_EQ(fixedCurrency.getTransactionInputAmount(MultisignatureInput{fixed_amount, 1, 2, fixed_term}, h, Currency::DepositHeightLookup()), fixed_amount + 99 * multiplier(h - fixed_term));
  }
}

TEST_F(CurrencyTest, getTransactionAllInputsAmountZero) {
	for (auto h : heights){
	  ASSERT_EQ(fixedCurrency.getTransactionAllInputsAmount(transaction, h, Currency::DepositHeightLookup()), 0);
	}
}

TEST_F(CurrencyTest, getTransactionAllInputsAmountThreeDeposits)
{
  setupTransactionInputs(3);
  for (auto h : heights)
  {
    ASSERT_EQ(fixedCurrency.getTransactionAllInputsAmount(transaction, h, Currency::DepositHeightLookup()), (fixed_amount + 99 * multiplier(h - fixed_term)) * 3);
  }
}

TEST_F(CurrencyTest, getTransactionAllInputsAmountMixedInput)
{
  setupTransactionInputs(3);
  transaction.inputs.emplace_back(MultisignatureInput{10, 2, 3, 0});
  transaction.inputs.emplace_back(MultisignatureInput{11, 2, 3, 0});
  for (auto h : heights)
  {
    ASSERT_EQ(fixedCurrency.getTransactionAllInputsAmount(transaction, h, Currency::DepositHeightLookup()), (fixed_amount + 99 * multiplier(h - fixed_term)) * 3 + 10 + 11);
  }
}

TEST_F(CurrencyTest, getTransactionFeeZero) {
  for (auto h : heights){
	ASSERT_EQ(fixedCurrency.getTransactionFee(transaction, h, Currency::DepositHeightLookup()), 0);
  }
}

TEST_F(CurrencyTest, getTransactionFeeOnlyOutputs) {
  setupTransactionInputs(0);
  setupTransactionOutputs(2);
  for (auto h : heights){
	ASSERT_EQ(fixedCurrency.getTransactionFee(transaction, h, Currency::DepositHeightLookup()), 0);
  }
}

TEST_F(CurrencyTest, getTransactionFeeRefOnlyOutputs) {
  setupTransactionInputs(0);
  setupTransactionOutputs(2);
  for (auto h : heights){
	ASSERT_FALSE(fixedCurrency.getTransactionFee(transaction, fee, h, Currency::DepositHeightLookup()));
  }
}

TEST_F(CurrencyTest, getTransactionFeeEqualInputsOutputs)
{
  setupTransactionInputs(2);
  setupTransactionOutputs(2);
  for (auto h : heights)
  {
    ASSERT_EQ(fixedCurrency.getTransactionFee(transaction, h + fixed_term, Currency::DepositHeightLookup()), fixedCurrency.calculateInterest(fixed_amount, fixed_term, h) * 2);
  }
}

TEST_F(CurrencyTest, getTransactionFeeRefEqualInputsOutputs)
{
  setupTransactionInputs(2);
  setupTransactionOutputs(2);
  for (auto h : heights)
  {
    ASSERT_TRUE(fixedCurrency.getTransactionFee(transaction, fee, h + fixed_term, Currency::DepositHeightLookup()));
    ASSERT_EQ(fee, fixedCurrency.calculateInterest(fixed_amount, fixed_term, h) * 2);
  }
}

TEST_F(CurrencyTest, getTransactionFeeOnlyInputs)
{
  setupTransactionInputs(2);
  setupTransactionOutputs(0);
  for (auto h : heights)
  {
    ASSERT_EQ(fixedCurrency.getTransactionFee(transaction, h + fixed_term, Currency::DepositHeightLookup()), (fixedCurrency.calculateInterest(fixed_amount, fixed_term, h) + fixed_amount) * 2);
  }
}

TEST_F(CurrencyTest, getTransactionFeeRefOnlyInputs)
{
  setupTransactionInputs(2);
  setupTransactionOutputs(0);
  for (auto h : heights)
  {
    ASSERT_TRUE(fixedCurrency.getTransactionFee(transaction, fee, h + fixed_term, Currency::DepositHeightLookup()));
    ASSERT_EQ(fee, (fixedCurrency.calculateInterest(fixed_amount, fixed_term, h) + fixed_amount) * 2);
  }
}

TEST_F(CurrencyTest, getTransactionFeeBaseTransaction)
{
  transaction.inputs.emplace_back(BaseInput{});
  transaction.outputs.emplace_back(TransactionOutput{6000000000, KeyOutput{}});
  for (auto h : heights)
  {
    ASSERT_EQ(fixedCurrency.getTransactionFee(transaction, h, Currency::DepositHeightLookup()), 0);
  }
}

// --- Deposit / checkpoint inflation hardening ---

// Supply-inflation vector: a MultisignatureInput carrying a near-uint32-max
// term must yield zero interest
TEST_F(CurrencyTest, overlongDepositTermYieldsNoInterest)
{
  const uint32_t forgedTerm = 4294590000u; // far above depositMaxTermV1
  Transaction tx;
  tx.inputs.emplace_back(MultisignatureInput{defaultCurrency.depositMinAmount() * 6, 1, 4, forgedTerm});
  for (auto h : heights)
  {
    ASSERT_EQ(defaultCurrency.calculateTotalTransactionInterest(tx, h, Currency::DepositHeightLookup()), 0);
  }
}

// The spendable input amount must not gain interest for an out-of-range term.
TEST_F(CurrencyTest, overlongDepositTermInputAmountHasNoInterest)
{
  const uint32_t forgedTerm = 4294590000u;
  const uint64_t amount = defaultCurrency.depositMinAmount() * 6;
  for (auto h : heights)
  {
    ASSERT_EQ(defaultCurrency.getTransactionInputAmount(MultisignatureInput{amount, 1, 4, forgedTerm}, h, Currency::DepositHeightLookup()), amount);
  }
}

// A legal deposit term (<= depositMaxTermV1) is unaffected by the gate.
TEST_F(CurrencyTest, legalDepositTermInterestUnchanged)
{
  auto currency = builder.depositMaxTotalRate(10).depositMinTotalRateFactor(10).depositMinTerm(1).depositMaxTerm(501).depositMaxTermV1(500).currency();
  Transaction tx;
  tx.inputs.emplace_back(MultisignatureInput{fixed_amount, 1, 4, 400});
  for (auto h : heights)
  {
    ASSERT_EQ(currency.calculateTotalTransactionInterest(tx, h, Currency::DepositHeightLookup()), currency.calculateInterest(fixed_amount, 400, h - 400));
    ASSERT_GT(currency.calculateInterest(fixed_amount, 400, h - 400), 0u);
  }
}

// calculateInterest clamps an out-of-range term to depositMaxTermV1 rather than
// scaling interest linearly with the forged term.
TEST_F(CurrencyTest, calculateInterestClampsOverlongTerm)
{
  auto currency = builder.depositMaxTotalRate(10).depositMinTotalRateFactor(10).depositMinTerm(1).depositMaxTerm(501).depositMaxTermV1(500).currency();
  for (auto h : heights)
  {
    ASSERT_EQ(currency.calculateInterest(fixed_amount, 600, h), currency.calculateInterest(fixed_amount, 500, h));
    ASSERT_EQ(currency.calculateInterest(fixed_amount, 4294590000u, h), currency.calculateInterest(fixed_amount, 500, h));
  }
}

// Coinbase-creation gap: a deposit (multisignature) output with an illegal term
// must be rejected by validateOutput, which prevalidate_miner_transaction now
// enforces on the coinbase as well.
TEST_F(CurrencyTest, validateOutputRejectsIllegalDepositTerm)
{
  const uint32_t height = 2115000; // post depositHeightV4
  const uint64_t amount = defaultCurrency.depositMinAmount() * 6;

  // Forged near-uint32-max term -> rejected.
  ASSERT_FALSE(defaultCurrency.validateOutput(amount, MultisignatureOutput{{}, 1, 4294590000u}, height));

  // Legal one-year term -> accepted.
  ASSERT_TRUE(defaultCurrency.validateOutput(amount, MultisignatureOutput{{}, 1, defaultCurrency.depositMaxTermV3()}, height));

  // Non-deposit output (term 0) -> accepted.
  ASSERT_TRUE(defaultCurrency.validateOutput(amount, MultisignatureOutput{{}, 1, 0}, height));
}

TEST_F(CurrencyTest, upgradeHeightV9DefaultsAndInclusiveGate)
{
  ASSERT_EQ(defaultCurrency.upgradeHeightV9(), parameters::UPGRADE_HEIGHT_V9);
  ASSERT_FALSE(defaultCurrency.isUpgradeV9Active(parameters::UPGRADE_HEIGHT_V9 - 1));
  ASSERT_TRUE(defaultCurrency.isUpgradeV9Active(parameters::UPGRADE_HEIGHT_V9));
  ASSERT_TRUE(defaultCurrency.isUpgradeV9Active(parameters::UPGRADE_HEIGHT_V9 + 1));

  Currency testnetCurrency = CurrencyBuilder(m_logger).testnet(true).currency();
  ASSERT_EQ(testnetCurrency.upgradeHeightV9(), parameters::TESTNET_UPGRADE_HEIGHT_V9);
  ASSERT_FALSE(testnetCurrency.isUpgradeV9Active(parameters::TESTNET_UPGRADE_HEIGHT_V9 - 1));
  ASSERT_TRUE(testnetCurrency.isUpgradeV9Active(parameters::TESTNET_UPGRADE_HEIGHT_V9));

  Currency customCurrency = CurrencyBuilder(m_logger).upgradeHeightV9(500).currency();
  ASSERT_EQ(customCurrency.upgradeHeightV9(), 500u);
  ASSERT_FALSE(customCurrency.isUpgradeV9Active(499));
  ASSERT_TRUE(customCurrency.isUpgradeV9Active(500));
}

// --- Slice 4: interest v4 and end of interest ---

const uint64_t INTEREST_TEST_COIN = parameters::COIN;
const uint64_t DELTA_AMOUNT = 20001 * INTEREST_TEST_COIN; // v3 and v4 differ on this amount

uint64_t referenceInterestV4(uint64_t amount, uint32_t months)
{
  const uint64_t coins = amount / INTEREST_TEST_COIN;
  const uint64_t rate = coins >= 20000 ? 49 : (coins >= 10000 ? 39 : 29);
  return amount * months * (rate + months - 1) / 12000;
}

Currency::DepositHeightLookup createdAt(uint32_t creationHeight)
{
  return [creationHeight](const MultisignatureInput &, uint32_t &height) {
    height = creationHeight;
    return true;
  };
}

uint64_t withdrawalInputAmount(const Currency &currency, uint64_t amount, uint32_t term, uint32_t creationHeight, uint32_t spendHeight)
{
  return currency.getTransactionInputAmount(MultisignatureInput{amount, 1, 4, term}, spendHeight, createdAt(creationHeight));
}

TEST_F(CurrencyTest, interestV4MatchesIntegerFormulaOnEveryLegalTerm)
{
  const std::vector<uint64_t> amounts = {
      1 * INTEREST_TEST_COIN, 9999999999, 10000 * INTEREST_TEST_COIN, 19999999999,
      20000 * INTEREST_TEST_COIN, DELTA_AMOUNT, 123456789012, parameters::MONEY_SUPPLY};
  const Currency testnetCurrency = CurrencyBuilder(m_logger).testnet(true).currency();
  const std::vector<const Currency *> currencies = {&defaultCurrency, &testnetCurrency};

  for (const Currency *currency : currencies)
  {
    const uint32_t lockHeight = static_cast<uint32_t>(currency->upgradeHeightV9());
    for (uint32_t months = 1; months <= 12; ++months)
    {
      const uint32_t term = months * currency->depositMinTermV3();
      for (uint64_t amount : amounts)
      {
        ASSERT_EQ(currency->calculateInterest(amount, term, lockHeight), referenceInterestV4(amount, months))
            << "amount " << amount << " months " << months << " minTerm " << currency->depositMinTermV3();
      }
    }
  }
}

TEST_F(CurrencyTest, interestV4TierEdgesAndCeiling)
{
  ASSERT_EQ(defaultCurrency.calculateInterestV4(1 * INTEREST_TEST_COIN, 1), 2416u);
  ASSERT_EQ(defaultCurrency.calculateInterestV4(9999999999, 12), 399999999u);
  ASSERT_EQ(defaultCurrency.calculateInterestV4(10000 * INTEREST_TEST_COIN, 12), 500000000u);
  ASSERT_EQ(defaultCurrency.calculateInterestV4(19999999999, 12), 999999999u);
  ASSERT_EQ(defaultCurrency.calculateInterestV4(20000 * INTEREST_TEST_COIN, 12), 1200000000u);

  // Full emission ceiling at the largest factor (12 months, rate 49): fits uint64.
  ASSERT_EQ(defaultCurrency.calculateInterestV4(parameters::MONEY_SUPPLY, 12), UINT64_C(12000000000000));

  ASSERT_EQ(defaultCurrency.calculateInterestV4(DELTA_AMOUNT, 0), 0u);
  ASSERT_EQ(defaultCurrency.calculateInterestV4(DELTA_AMOUNT, 13), 0u);
}

TEST_F(CurrencyTest, interestV4DiffersFromV3ByOneFinalDivision)
{
  const uint32_t term = defaultCurrency.depositMaxTermV3();
  ASSERT_EQ(defaultCurrency.calculateInterestV3(DELTA_AMOUNT, term), 1200059904u);
  ASSERT_EQ(defaultCurrency.calculateInterestV4(DELTA_AMOUNT, 12), 1200060000u);
}

TEST_F(CurrencyTest, interestV4GateIsInclusiveAtV9)
{
  const uint32_t v9 = static_cast<uint32_t>(defaultCurrency.upgradeHeightV9());
  const uint32_t term = defaultCurrency.depositMaxTermV3();
  const uint64_t v3 = defaultCurrency.calculateInterestV3(DELTA_AMOUNT, term);
  const uint64_t v4 = referenceInterestV4(DELTA_AMOUNT, 12);

  ASSERT_EQ(defaultCurrency.calculateInterest(DELTA_AMOUNT, term, v9 - 1), v3);
  ASSERT_EQ(defaultCurrency.calculateInterest(DELTA_AMOUNT, term, v9), v4);
  ASSERT_EQ(defaultCurrency.calculateInterest(DELTA_AMOUNT, term, v9 + 1), v4);
}

TEST_F(CurrencyTest, interestV4OnlyForTheTwelveMonthTerms)
{
  const uint32_t v9 = static_cast<uint32_t>(defaultCurrency.upgradeHeightV9());
  const uint32_t thirteenMonths = 13 * defaultCurrency.depositMinTermV3();

  // Outside the table: falls through to v3, and is not a legal deposit output.
  ASSERT_EQ(defaultCurrency.calculateInterest(DELTA_AMOUNT, thirteenMonths, v9), defaultCurrency.calculateInterestV3(DELTA_AMOUNT, thirteenMonths));
  ASSERT_FALSE(defaultCurrency.validateOutput(DELTA_AMOUNT, MultisignatureOutput{{}, 1, thirteenMonths}, v9));

  // Investments and weekly deposits stay on v2.
  ASSERT_EQ(defaultCurrency.calculateInterest(DELTA_AMOUNT, 64800, v9), defaultCurrency.calculateInterestV2(DELTA_AMOUNT, 64800));
  ASSERT_EQ(defaultCurrency.calculateInterest(DELTA_AMOUNT, 5040, v9), defaultCurrency.calculateInterestV2(DELTA_AMOUNT, 5040));
}

TEST_F(CurrencyTest, depositHeightV5DefaultsAndBarrier)
{
  ASSERT_EQ(defaultCurrency.depositHeightV5(), 7883456u);
  ASSERT_EQ(CurrencyBuilder(m_logger).testnet(true).currency().depositHeightV5(), 7883456u);

  const uint32_t v5 = static_cast<uint32_t>(defaultCurrency.depositHeightV5());
  const uint32_t term = defaultCurrency.depositMaxTermV3();
  ASSERT_EQ(defaultCurrency.calculateInterest(DELTA_AMOUNT, term, v5 - 1), referenceInterestV4(DELTA_AMOUNT, 12));
  ASSERT_EQ(defaultCurrency.calculateInterest(DELTA_AMOUNT, term, v5), 0u);
  ASSERT_EQ(defaultCurrency.calculateInterest(DELTA_AMOUNT, term, v5 + 1), 0u);
  ASSERT_EQ(defaultCurrency.calculateInterest(DELTA_AMOUNT, 64800, v5), 0u);

  // A deposit is still a legal time lock after the end of interest.
  ASSERT_TRUE(defaultCurrency.validateOutput(DELTA_AMOUNT, MultisignatureOutput{{}, 1, term}, v5));
}

// The five success checks. Each is a withdrawal: the input amount the chain
// allows is principal plus the interest of the frame the deposit was created in.
TEST_F(CurrencyTest, withdrawalCreatedAndSpentBeforeV9PaysV3)
{
  const uint32_t v9 = static_cast<uint32_t>(defaultCurrency.upgradeHeightV9());
  const uint32_t term = defaultCurrency.depositMaxTermV3();
  const uint64_t v3 = defaultCurrency.calculateInterestV3(DELTA_AMOUNT, term);
  ASSERT_NE(v3, referenceInterestV4(DELTA_AMOUNT, 12));

  const uint32_t creation = v9 - 2 * term - 1000;
  const uint32_t spend = creation + term;
  ASSERT_LT(spend, v9);
  ASSERT_EQ(withdrawalInputAmount(defaultCurrency, DELTA_AMOUNT, term, creation, spend), DELTA_AMOUNT + v3);
}

TEST_F(CurrencyTest, withdrawalMaturedBeforeV9SpentAfterV9PaysV3)
{
  const uint32_t v9 = static_cast<uint32_t>(defaultCurrency.upgradeHeightV9());
  const uint32_t term = defaultCurrency.depositMaxTermV3();
  const uint64_t v3 = defaultCurrency.calculateInterestV3(DELTA_AMOUNT, term);
  const uint64_t v4 = referenceInterestV4(DELTA_AMOUNT, 12);

  const uint32_t creation = v9 - term - 1000;
  ASSERT_LT(creation + term, v9);

  ASSERT_EQ(withdrawalInputAmount(defaultCurrency, DELTA_AMOUNT, term, creation, v9 + 5000), DELTA_AMOUNT + v3);

  // Withdrawn so late that spendHeight - term is past V9: the creation height still decides.
  const uint32_t lateSpend = v9 + term + 5000;
  ASSERT_EQ(withdrawalInputAmount(defaultCurrency, DELTA_AMOUNT, term, creation, lateSpend), DELTA_AMOUNT + v3);
  ASSERT_EQ(defaultCurrency.getTransactionInputAmount(MultisignatureInput{DELTA_AMOUNT, 1, 4, term}, lateSpend, Currency::DepositHeightLookup()), DELTA_AMOUNT + v4);
}

TEST_F(CurrencyTest, withdrawalCreatedBeforeV9MaturingAfterV9PaysV3)
{
  const uint32_t v9 = static_cast<uint32_t>(defaultCurrency.upgradeHeightV9());
  const uint32_t term = defaultCurrency.depositMaxTermV3();
  const uint64_t v3 = defaultCurrency.calculateInterestV3(DELTA_AMOUNT, term);

  const uint32_t creation = v9 - 1000;
  ASSERT_GT(creation + term, v9);
  ASSERT_EQ(withdrawalInputAmount(defaultCurrency, DELTA_AMOUNT, term, creation, creation + term), DELTA_AMOUNT + v3);
  ASSERT_EQ(withdrawalInputAmount(defaultCurrency, DELTA_AMOUNT, term, creation, creation + 3 * term), DELTA_AMOUNT + v3);
}

TEST_F(CurrencyTest, withdrawalCreatedAtOrAfterV9PaysV4)
{
  const uint32_t v9 = static_cast<uint32_t>(defaultCurrency.upgradeHeightV9());
  const uint32_t v5 = static_cast<uint32_t>(defaultCurrency.depositHeightV5());
  const uint32_t term = defaultCurrency.depositMaxTermV3();
  const uint64_t v4 = referenceInterestV4(DELTA_AMOUNT, 12);

  for (uint32_t creation : {v9, v9 + 1, v5 - 1})
  {
    ASSERT_EQ(withdrawalInputAmount(defaultCurrency, DELTA_AMOUNT, term, creation, creation + term), DELTA_AMOUNT + v4) << "creation " << creation;
  }
  ASSERT_EQ(withdrawalInputAmount(defaultCurrency, DELTA_AMOUNT, term, v9, v9 + 5 * term), DELTA_AMOUNT + v4);
}

TEST_F(CurrencyTest, withdrawalKeepsCreationFrameAcrossV5)
{
  const uint32_t v9 = static_cast<uint32_t>(defaultCurrency.upgradeHeightV9());
  const uint32_t v5 = static_cast<uint32_t>(defaultCurrency.depositHeightV5());
  const uint32_t term = defaultCurrency.depositMaxTermV3();
  const uint64_t v3 = defaultCurrency.calculateInterestV3(DELTA_AMOUNT, term);
  const uint64_t v4 = referenceInterestV4(DELTA_AMOUNT, 12);

  // Created before V9, withdrawn after the end of interest. spendHeight - term alone would be past V5.
  const uint32_t lateSpend = v5 + term + 1000;
  ASSERT_EQ(withdrawalInputAmount(defaultCurrency, DELTA_AMOUNT, term, v9 - 1000, lateSpend), DELTA_AMOUNT + v3);
  ASSERT_EQ(defaultCurrency.getTransactionInputAmount(MultisignatureInput{DELTA_AMOUNT, 1, 4, term}, lateSpend, Currency::DepositHeightLookup()), DELTA_AMOUNT);

  // Created in the v4 frame, withdrawn long after the end of interest.
  ASSERT_EQ(withdrawalInputAmount(defaultCurrency, DELTA_AMOUNT, term, v5 - 1, v5 - 1 + term + 100000), DELTA_AMOUNT + v4);

  // Created at the end of interest: principal only.
  ASSERT_EQ(withdrawalInputAmount(defaultCurrency, DELTA_AMOUNT, term, v5, v5 + term), DELTA_AMOUNT);
}

TEST_F(CurrencyTest, withdrawalFallsBackToSpendMinusTermWhenCreationUnknown)
{
  const uint32_t v9 = static_cast<uint32_t>(defaultCurrency.upgradeHeightV9());
  const uint32_t term = defaultCurrency.depositMaxTermV3();
  const Currency::DepositHeightLookup unknown = [](const MultisignatureInput &, uint32_t &) { return false; };

  ASSERT_EQ(defaultCurrency.getTransactionInputAmount(MultisignatureInput{DELTA_AMOUNT, 1, 4, term}, v9 + term, unknown),
            DELTA_AMOUNT + referenceInterestV4(DELTA_AMOUNT, 12));
}

// check_tx_semantic retries a pre-V4 spend at height 0 or uint32 max, with no lookup.
// The wrapped lock height must keep the v3 / v2 interest it was accepted with.
TEST_F(CurrencyTest, withdrawalSemanticRetryHeightsKeepPreV9Interest)
{
  const uint32_t term = defaultCurrency.depositMaxTermV3();
  const uint32_t weekly = 5040;
  const uint64_t v3 = defaultCurrency.calculateInterestV3(DELTA_AMOUNT, term);
  const uint64_t v2 = defaultCurrency.calculateInterestV2(DELTA_AMOUNT, weekly);
  ASSERT_NE(v3, 0u);
  ASSERT_NE(v3, referenceInterestV4(DELTA_AMOUNT, 12));
  ASSERT_NE(v2, 0u);

  for (uint32_t retryHeight : {uint32_t(0), std::numeric_limits<uint32_t>::max()})
  {
    ASSERT_EQ(defaultCurrency.getTransactionInputAmount(MultisignatureInput{DELTA_AMOUNT, 1, 4, term}, retryHeight, Currency::DepositHeightLookup()),
              DELTA_AMOUNT + v3) << "retry height " << retryHeight;
    ASSERT_EQ(defaultCurrency.getTransactionInputAmount(MultisignatureInput{DELTA_AMOUNT, 1, 4, weekly}, retryHeight, Currency::DepositHeightLookup()),
              DELTA_AMOUNT + v2) << "retry height " << retryHeight;
  }

  // A real lock height at the end of interest still earns nothing.
  const uint32_t v5 = static_cast<uint32_t>(defaultCurrency.depositHeightV5());
  ASSERT_EQ(defaultCurrency.getTransactionInputAmount(MultisignatureInput{DELTA_AMOUNT, 1, 4, term}, v5 + term, Currency::DepositHeightLookup()), DELTA_AMOUNT);
}

const size_t TEST_FUSION_TX_MAX_SIZE = 6000;
const size_t TEST_FUSION_TX_MIN_INPUT_COUNT = 6;
const size_t TEST_FUSION_TX_MIN_IN_OUT_COUNT_RATIO = 3;
const uint64_t TEST_DUST_THRESHOLD = UINT64_C(1000000);
const uint64_t TEST_AMOUNT = 370 * TEST_DUST_THRESHOLD;

class Currency_isFusionTransactionTest : public ::testing::Test {
public:
  Currency_isFusionTransactionTest() :
    m_currency(CurrencyBuilder(m_logger).
      defaultDustThreshold(TEST_DUST_THRESHOLD).
      fusionTxMaxSize(TEST_FUSION_TX_MAX_SIZE).
      fusionTxMinInputCount(TEST_FUSION_TX_MIN_INPUT_COUNT).
      fusionTxMinInOutCountRatio(TEST_FUSION_TX_MIN_IN_OUT_COUNT_RATIO).
      currency()) {
  }

protected:
  logging::ConsoleLogger m_logger;
  Currency m_currency;
};
}

TEST_F(Currency_isFusionTransactionTest, succeedsOnFusionTransaction) {
  auto tx = FusionTransactionBuilder(m_currency, TEST_AMOUNT).buildTx();
  ASSERT_TRUE(m_currency.isFusionTransaction(tx));
}

TEST_F(Currency_isFusionTransactionTest, succeedsIfFusionTransactionSizeEqMaxSize) {
  FusionTransactionBuilder builder(m_currency, TEST_AMOUNT);
  auto tx = builder.createFusionTransactionBySize(m_currency.fusionTxMaxSize());
  ASSERT_EQ(m_currency.fusionTxMaxSize(), getObjectBinarySize(tx));
  ASSERT_TRUE(m_currency.isFusionTransaction(tx));
}

TEST_F(Currency_isFusionTransactionTest, failsIfFusionTransactionSizeGreaterThanMaxSize) {
  FusionTransactionBuilder builder(m_currency, TEST_AMOUNT);
  auto tx = builder.createFusionTransactionBySize(m_currency.fusionTxMaxSize() + 1);
  ASSERT_EQ(m_currency.fusionTxMaxSize() + 1, getObjectBinarySize(tx));
  ASSERT_FALSE(m_currency.isFusionTransaction(tx));
}

TEST_F(Currency_isFusionTransactionTest, failsIfTransactionInputsCountIsNotEnought) {
  FusionTransactionBuilder builder(m_currency, TEST_AMOUNT);
  builder.setInputCount(m_currency.fusionTxMinInputCount() - 1);
  auto tx = builder.buildTx();
  ASSERT_EQ(m_currency.fusionTxMinInputCount() - 1, tx.inputs.size());
  ASSERT_FALSE(m_currency.isFusionTransaction(tx));
}

TEST_F(Currency_isFusionTransactionTest, failsIfTransactionInputOutputCountRatioIsLessThenNecessary) {
  FusionTransactionBuilder builder(m_currency, 3710 * m_currency.defaultDustThreshold());
  auto tx = builder.buildTx();
  ASSERT_EQ(3, tx.outputs.size());
  ASSERT_GT(tx.outputs.size() * m_currency.fusionTxMinInOutCountRatio(), tx.inputs.size());
  ASSERT_FALSE(m_currency.isFusionTransaction(tx));
}

TEST_F(Currency_isFusionTransactionTest, failsIfTransactionHasNotExponentialOutput) {
  FusionTransactionBuilder builder(m_currency, TEST_AMOUNT);
  builder.setFirstOutput(TEST_AMOUNT);
  auto tx = builder.buildTx();
  ASSERT_EQ(1, tx.outputs.size());
  ASSERT_FALSE(m_currency.isFusionTransaction(tx));
}

TEST_F(Currency_isFusionTransactionTest, failsIfTransactionHasOutputsWithTheSameExponent) {
  FusionTransactionBuilder builder(m_currency, 130 * m_currency.defaultDustThreshold());
  builder.setFirstOutput(70 * m_currency.defaultDustThreshold());
  auto tx = builder.buildTx();
  ASSERT_EQ(2, tx.outputs.size());
  ASSERT_FALSE(m_currency.isFusionTransaction(tx));
}

TEST_F(Currency_isFusionTransactionTest, succeedsIfTransactionHasDustOutput) {
  FusionTransactionBuilder builder(m_currency, 11 * m_currency.defaultDustThreshold());
  auto tx = builder.buildTx();
  ASSERT_EQ(2, tx.outputs.size());
  ASSERT_EQ(m_currency.defaultDustThreshold(), tx.outputs[0].amount);
  ASSERT_TRUE(m_currency.isFusionTransaction(tx));
}

TEST_F(Currency_isFusionTransactionTest, failsIfTransactionFeeIsNotZero) {
  FusionTransactionBuilder builder(m_currency, 370 * m_currency.defaultDustThreshold());
  builder.setFee(70 * m_currency.defaultDustThreshold());
  auto tx = builder.buildTx();
  ASSERT_FALSE(m_currency.isFusionTransaction(tx));
}

TEST_F(Currency_isFusionTransactionTest, succedsIfTransactionHasInputEqualsDustThreshold) {
  FusionTransactionBuilder builder(m_currency, TEST_AMOUNT);
  builder.setFirstInput(m_currency.defaultDustThreshold());
  auto tx = builder.buildTx();
  ASSERT_TRUE(m_currency.isFusionTransaction(tx));
}

TEST_F(Currency_isFusionTransactionTest, failsIfTransactionHasInputLessThanDustThreshold) {
  FusionTransactionBuilder builder(m_currency, TEST_AMOUNT);
  builder.setFirstInput(m_currency.defaultDustThreshold() - 1);
  auto tx = builder.buildTx();
  ASSERT_FALSE(m_currency.isFusionTransaction(tx));
}

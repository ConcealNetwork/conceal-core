// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

// Deposits and transactions refer to each other by list position. These tests check that the
// positions stay correct after a rescan and after transactions are dropped on save.

#include "gtest/gtest.h"

#include <chrono>
#include <cstdint>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include <boost/filesystem.hpp>

#include <System/Dispatcher.h>
#include <System/Timer.h>

#include "Common/StringTools.h"
#include "CryptoNoteCore/Currency.h"
#include "INodeStubs.h"
#include "Logging/StreamLogger.h"
#include "SecureTempDirectory.h"
#include "TestBlockchainGenerator.h"
#include "Wallet/WalletGreen.h"

namespace {

// Throwaway password for wallets created in a temporary directory. It protects no real data.
const char* const TEST_WALLET_PASSWORD = "pass"; // NOSONAR test-only value

const uint32_t DEPOSIT_TERM = 20;
const uint64_t DEPOSIT_AMOUNT = cn::parameters::DEPOSIT_MIN_AMOUNT;
const uint64_t FUNDING_AMOUNT = 2 * DEPOSIT_AMOUNT;

class WalletGreenDepositIdentity : public ::testing::Test {
public:
  WalletGreenDepositIdentity()
      : logger(log), currency(cn::CurrencyBuilder(logger).depositMinTerm(DEPOSIT_TERM).currency()),
        generator(currency), node(generator) {}

  ~WalletGreenDepositIdentity() override {
    boost::system::error_code ignore;
    boost::filesystem::remove_all(dir, ignore);
  }

protected:
  // Runs the dispatcher until the condition holds, or fails after a timeout.
  bool waitFor(const std::function<bool()>& condition) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (!condition()) {
      if (std::chrono::steady_clock::now() > deadline) {
        return false;
      }
      platform_system::Timer(dispatcher).sleep(std::chrono::milliseconds(5));
    }
    return true;
  }

  // Waits until the wallet has processed every generated block.
  bool sync(cn::WalletGreen& wallet) {
    node.updateObservers();
    return waitFor([&] { return wallet.getBlockCount() == generator.getBlockchainCopy().size(); });
  }

  bool mine(cn::WalletGreen& wallet, size_t blockCount) {
    generator.generateEmptyBlocks(blockCount);
    return sync(wallet);
  }

  void fund(cn::WalletGreen& wallet, const std::string& address) {
    cn::AccountPublicAddress publicAddress;
    ASSERT_TRUE(currency.parseAccountAddressString(address, publicAddress));
    ASSERT_TRUE(generator.getSingleOutputTransaction(publicAddress, FUNDING_AMOUNT));
    ASSERT_TRUE(mine(wallet, 2));
    ASSERT_GE(wallet.getActualBalance(address), FUNDING_AMOUNT);
  }

  // Leaves a transaction in the CREATED state: it is made but never sent.
  void makeUnsentTransaction(cn::WalletGreen& wallet, const std::string& address) {
    cn::TransactionParameters parameters;
    parameters.sourceAddresses = {address};
    parameters.destinations = {{address, DEPOSIT_AMOUNT}};
    parameters.changeDestination = address;
    parameters.fee = currency.minimumFee();
    parameters.mixIn = cn::parameters::MINIMUM_MIXIN;
    unsentId = wallet.makeTransaction(parameters);
    ASSERT_EQ(cn::WalletTransactionState::CREATED, wallet.getTransaction(unsentId).state);
  }

  // Creates and confirms one deposit, and records what must not change later.
  void createDeposit(cn::WalletGreen& wallet, const std::string& address) {
    const size_t depositId = wallet.getWalletDepositCount();
    wallet.createDeposit(DEPOSIT_AMOUNT, DEPOSIT_TERM, address, address, depositHash);
    ASSERT_TRUE(mine(wallet, 2));
    ASSERT_EQ(depositId + 1, wallet.getWalletDepositCount());
    before = wallet.getDeposit(depositId);
    lockedBalance = wallet.getLockedDepositBalance();
    ASSERT_GT(before.interest, 0u);
    ASSERT_GT(lockedBalance, 0u);
    checkLinks(wallet, depositId);
  }

  // Withdraws the matured deposit and waits until the withdrawal is confirmed.
  void withdraw(cn::WalletGreen& wallet, size_t depositId) {
    std::string hash;
    ASSERT_NO_THROW(wallet.withdrawDeposit(depositId, hash));
    ASSERT_TRUE(mine(wallet, 2));
    withdrawalHash = hash;
    checkSpendingLink(wallet, depositId);
  }

  static std::string hashOfTransaction(const cn::WalletGreen& wallet, size_t transactionId) {
    return transactionId < wallet.getTransactionCount()
               ? common::podToHex(wallet.getTransaction(transactionId).hash)
               : "no transaction with this ID";
  }

  // The deposit and the transaction that created it point at each other.
  void checkLinks(const cn::WalletGreen& wallet, size_t depositId) const {
    const cn::Deposit deposit = wallet.getDeposit(depositId);
    EXPECT_EQ(depositHash, common::podToHex(deposit.transactionHash));
    EXPECT_EQ(depositHash, hashOfTransaction(wallet, deposit.creatingTransactionId));

    size_t found = 0;
    for (size_t i = 0; i < wallet.getTransactionCount(); ++i) {
      const cn::WalletTransaction transaction = wallet.getTransaction(i);
      if (common::podToHex(transaction.hash) == depositHash) {
        ++found;
        EXPECT_EQ(depositId, transaction.firstDepositId);
      }
    }
    EXPECT_EQ(1u, found);
  }

  void checkSpendingLink(const cn::WalletGreen& wallet, size_t depositId) const {
    EXPECT_EQ(withdrawalHash,
              hashOfTransaction(wallet, wallet.getDeposit(depositId).spendingTransactionId));
  }

  void checkDepositUnchanged(const cn::WalletGreen& wallet, size_t depositId) const {
    const cn::Deposit deposit = wallet.getDeposit(depositId);
    EXPECT_EQ(before.amount, deposit.amount);
    EXPECT_EQ(before.interest, deposit.interest);
    EXPECT_EQ(before.term, deposit.term);
    EXPECT_EQ(before.height, deposit.height);
    EXPECT_EQ(before.unlockHeight, deposit.unlockHeight);
    EXPECT_EQ(before.locked, deposit.locked);
    EXPECT_EQ(before.outputInTransaction, deposit.outputInTransaction);
    EXPECT_EQ(lockedBalance, wallet.getLockedDepositBalance());
  }

  // Everything the reloaded wallet must get right for its only deposit, including the withdrawal.
  void checkDepositAndWithdraw(cn::WalletGreen& wallet) {
    ASSERT_EQ(1u, wallet.getWalletDepositCount());
    checkLinks(wallet, 0);
    checkDepositUnchanged(wallet, 0);

    ASSERT_TRUE(mine(wallet, DEPOSIT_TERM + 1));
    ASSERT_FALSE(wallet.getDeposit(0).locked);
    withdraw(wallet, 0);
    checkLinks(wallet, 0);
  }

  std::ostringstream log;
  logging::StreamLogger logger;
  platform_system::Dispatcher dispatcher;
  cn::Currency currency;
  TestBlockchainGenerator generator;
  INodeTrivialRefreshStub node;
  boost::filesystem::path dir = unit_test::createSecureTempDirectory("wallet-deposit-");
  std::string path = (dir / "wallet").string();

  size_t unsentId = cn::WALLET_INVALID_TRANSACTION_ID;
  std::string depositHash;
  std::string withdrawalHash;
  cn::Deposit before;
  uint64_t lockedBalance = 0;
};

TEST_F(WalletGreenDepositIdentity, CreateAddressListWithResetKeepsDepositLinks) {
  cn::WalletGreen wallet(dispatcher, currency, node, logger);
  wallet.initialize(path, TEST_WALLET_PASSWORD);
  const std::string address = wallet.createAddress();
  ASSERT_NO_FATAL_FAILURE(fund(wallet, address));
  ASSERT_NO_FATAL_FAILURE(fund(wallet, address));
  ASSERT_NO_FATAL_FAILURE(makeUnsentTransaction(wallet, address));
  ASSERT_NO_FATAL_FAILURE(createDeposit(wallet, address));
  ASSERT_LT(unsentId, before.creatingTransactionId);
  ASSERT_EQ(cn::WalletTransactionState::CREATED, wallet.getTransaction(unsentId).state);

  crypto::PublicKey publicKey;
  crypto::SecretKey secretKey;
  crypto::generate_keys(publicKey, secretKey);
  wallet.createAddressList({secretKey}, true);
  ASSERT_EQ(2u, wallet.getAddressCount());
  ASSERT_TRUE(sync(wallet));

  checkDepositAndWithdraw(wallet);
  wallet.shutdown();
}

TEST_F(WalletGreenDepositIdentity, ExportKeysAndTransactionsKeepsDepositLinks) {
  const std::string exported = (dir / "exported").string();
  {
    cn::WalletGreen wallet(dispatcher, currency, node, logger);
    wallet.initialize(path, TEST_WALLET_PASSWORD);
    const std::string address = wallet.createAddress();
    ASSERT_NO_FATAL_FAILURE(fund(wallet, address));
    ASSERT_NO_FATAL_FAILURE(fund(wallet, address));
    ASSERT_NO_FATAL_FAILURE(makeUnsentTransaction(wallet, address));
    ASSERT_NO_FATAL_FAILURE(createDeposit(wallet, address));
    ASSERT_LT(unsentId, before.creatingTransactionId);
    ASSERT_EQ(cn::WalletTransactionState::CREATED, wallet.getTransaction(unsentId).state);

    wallet.exportWallet(exported, cn::WalletSaveLevel::SAVE_KEYS_AND_TRANSACTIONS);

    // The export must not renumber the wallet that is still open.
    EXPECT_EQ(before.creatingTransactionId, wallet.getDeposit(0).creatingTransactionId);
    checkLinks(wallet, 0);
    wallet.shutdown();
  }

  cn::WalletGreen wallet(dispatcher, currency, node, logger);
  wallet.load(exported, TEST_WALLET_PASSWORD);
  ASSERT_TRUE(sync(wallet));
  checkDepositAndWithdraw(wallet);
  wallet.shutdown();
}

TEST_F(WalletGreenDepositIdentity, SaveAllAfterDeleteAddressKeepsDepositLinks) {
  {
    cn::WalletGreen wallet(dispatcher, currency, node, logger);
    wallet.initialize(path, TEST_WALLET_PASSWORD);
    const std::string address = wallet.createAddress();
    const std::string deletedAddress = wallet.createAddress();
    ASSERT_NO_FATAL_FAILURE(fund(wallet, deletedAddress));
    ASSERT_NO_FATAL_FAILURE(fund(wallet, address));
    ASSERT_NO_FATAL_FAILURE(createDeposit(wallet, address));

    wallet.deleteAddress(deletedAddress);
    ASSERT_EQ(cn::WalletTransactionState::DELETED, wallet.getTransaction(0).state);
    wallet.save(cn::WalletSaveLevel::SAVE_ALL);
    wallet.shutdown();
  }

  cn::WalletGreen wallet(dispatcher, currency, node, logger);
  wallet.load(path, TEST_WALLET_PASSWORD);
  ASSERT_TRUE(sync(wallet));
  checkDepositAndWithdraw(wallet);
  wallet.shutdown();
}

// The withdrawal is also a list position, and it moves when an earlier transaction is dropped.
TEST_F(WalletGreenDepositIdentity, SaveAllAfterDeleteAddressKeepsSpendingLink) {
  {
    cn::WalletGreen wallet(dispatcher, currency, node, logger);
    wallet.initialize(path, TEST_WALLET_PASSWORD);
    const std::string address = wallet.createAddress();
    const std::string deletedAddress = wallet.createAddress();
    ASSERT_NO_FATAL_FAILURE(fund(wallet, deletedAddress));
    ASSERT_NO_FATAL_FAILURE(fund(wallet, address));
    ASSERT_NO_FATAL_FAILURE(createDeposit(wallet, address));
    ASSERT_TRUE(mine(wallet, DEPOSIT_TERM + 1));
    ASSERT_NO_FATAL_FAILURE(withdraw(wallet, 0));

    wallet.deleteAddress(deletedAddress);
    wallet.save(cn::WalletSaveLevel::SAVE_ALL);
    wallet.shutdown();
  }

  cn::WalletGreen wallet(dispatcher, currency, node, logger);
  wallet.load(path, TEST_WALLET_PASSWORD);
  ASSERT_EQ(1u, wallet.getWalletDepositCount());
  checkLinks(wallet, 0);
  checkSpendingLink(wallet, 0);
  wallet.shutdown();
}

// A deposit whose own transaction is dropped must not point at an unrelated transaction.
TEST_F(WalletGreenDepositIdentity, DepositOfDeletedAddressHasNoCreatingTransaction) {
  {
    cn::WalletGreen wallet(dispatcher, currency, node, logger);
    wallet.initialize(path, TEST_WALLET_PASSWORD);
    const std::string address = wallet.createAddress();
    const std::string deletedAddress = wallet.createAddress();
    ASSERT_NO_FATAL_FAILURE(fund(wallet, deletedAddress));
    ASSERT_NO_FATAL_FAILURE(createDeposit(wallet, deletedAddress));
    // Enough later transactions for the old position to stay in range.
    for (int i = 0; i < 3; ++i) {
      ASSERT_NO_FATAL_FAILURE(fund(wallet, address));
    }

    wallet.deleteAddress(deletedAddress);
    wallet.save(cn::WalletSaveLevel::SAVE_ALL);
    wallet.shutdown();
  }

  cn::WalletGreen wallet(dispatcher, currency, node, logger);
  wallet.load(path, TEST_WALLET_PASSWORD);
  ASSERT_EQ(3u, wallet.getTransactionCount());
  ASSERT_EQ(1u, wallet.getWalletDepositCount());
  EXPECT_EQ(cn::WALLET_INVALID_TRANSACTION_ID, wallet.getDeposit(0).creatingTransactionId);
  EXPECT_EQ(cn::WALLET_INVALID_TRANSACTION_ID, wallet.getDeposit(0).spendingTransactionId);
  wallet.shutdown();
}

} // namespace

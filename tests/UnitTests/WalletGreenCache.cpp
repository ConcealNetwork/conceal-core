// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "gtest/gtest.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>

#include <boost/filesystem.hpp>

#include <System/Dispatcher.h>

#include "Common/StringOutputStream.h"
#include "CryptoNoteCore/CryptoNoteSerialization.h"
#include "CryptoNoteCore/Currency.h"
#include "INodeStubs.h"
#include "Logging/StreamLogger.h"
#include "SecureTempDirectory.h"
#include "Serialization/BinaryInputStreamSerializer.h"
#include "Serialization/BinaryOutputStreamSerializer.h"
#include "TestBlockchainGenerator.h"
#include "Transfers/BlockchainSynchronizer.h"
#include "Transfers/TransfersSynchronizer.h"
#include "Wallet/WalletErrors.h"
#include "Wallet/WalletGreen.h"

namespace cn {
// Defined in TransfersContainer.cpp. Reused so that the test writes the production format.
void serialize(TransactionInformation& ti, ISerializer& s);
}

namespace {

// Throwaway passwords for wallets created in a temporary directory by these tests. They protect no
// real data.
const char* const TEST_WALLET_PASSWORD = "pass";      // NOSONAR test-only value
const char* const TEST_WALLET_NEW_PASSWORD = "pass2"; // NOSONAR test-only value

// Runs load and returns the message of the std::runtime_error it throws, or an empty string.
template <class Load> std::string runtimeErrorMessage(const Load& load) {
  try {
    load();
  } catch (const std::runtime_error& e) { // NOSONAR the serializer throws plain std::runtime_error;
                                          // the message is what is checked
    return e.what();
  }
  return std::string();
}

class CacheTestWallet : public cn::WalletGreen {
public:
  using cn::WalletGreen::WalletGreen;
  using cn::WalletGreen::encryptAndSaveContainerData;
  using cn::WalletGreen::getWalletRecord;
  using cn::WalletGreen::loadAndDecryptContainerData;
  using cn::WalletGreen::saveWalletCache;
  using cn::WalletGreen::stopBlockchainSynchronizer;

  static const size_t PREFIX_SIZE = sizeof(ContainerStoragePrefix);
};

class WalletGreenCache : public ::testing::Test {
public:
  WalletGreenCache()
      : logger(log), currency(cn::CurrencyBuilder(logger).currency()), generator(currency),
        node(generator) {}

  ~WalletGreenCache() override {
    boost::system::error_code ignore;
    boost::filesystem::remove_all(dir, ignore);
  }

protected:
  static void openStorage(cn::ContainerStorage& storage, const std::string& file) {
    storage.open(file, common::FileMappedVectorOpenMode::OPEN, static_cast<uint64_t>(CacheTestWallet::PREFIX_SIZE));
  }

  static crypto::chacha8_key makeKey(const std::string& password) {
    crypto::cn_context context;
    crypto::chacha8_key key;
    crypto::generate_chacha8_key(context, password, key);
    return key;
  }

  static cn::BinaryArray readCache(cn::ContainerStorage& storage, const crypto::chacha8_key& key) {
    cn::BinaryArray data;
    CacheTestWallet::loadAndDecryptContainerData(storage, key, data);
    return data;
  }

  // The save level is the first byte of the decrypted cache.
  static cn::WalletSaveLevel saveLevelOf(const cn::BinaryArray& data) {
    return static_cast<cn::WalletSaveLevel>(data.at(0));
  }

  // Loads the file in a new wallet, checks that the address survived, and returns extra.
  std::string loadAndCheckAddress(const std::string& file, const std::string& address,
                                  const std::string& password = TEST_WALLET_PASSWORD) {
    CacheTestWallet wallet(dispatcher, currency, node, logger);
    std::string extra;
    wallet.load(file, password, extra);
    EXPECT_EQ(1u, wallet.getAddressCount());
    EXPECT_EQ(address, wallet.getAddress(0));
    wallet.shutdown();
    return extra;
  }

  // Creates a wallet, damages its saved cache, and returns its address.
  template <class Damage> std::string createWalletWithDamagedCache(const Damage& damage) {
    CacheTestWallet wallet(dispatcher, currency, node, logger);
    wallet.initialize(path, TEST_WALLET_PASSWORD);
    const std::string address = wallet.createAddress();
    wallet.save();
    wallet.shutdown();

    cn::ContainerStorage storage;
    openStorage(storage, path);
    damage(storage);
    return address;
  }

  // The saved cache has one extra byte.
  std::string createWalletWithPaddedCache() {
    return createWalletWithDamagedCache([](cn::ContainerStorage& storage) { storage.resizeSuffix(storage.suffixSize() + 1); });
  }

  // Loading falls back to a rescan, and changing the password drops the cache.
  void checkUnreadableCacheIsDropped(const std::string& address, const std::string& reason) {
    ASSERT_GT(suffixSizeOnDisk(), 0u);
    {
      CacheTestWallet wallet(dispatcher, currency, node, logger);
      wallet.load(path, TEST_WALLET_PASSWORD);
      EXPECT_EQ(address, wallet.getAddress(0));
      EXPECT_TRUE(logged("Failed to load cache: " + reason));
      ASSERT_NO_THROW(wallet.changePassword(TEST_WALLET_PASSWORD, TEST_WALLET_NEW_PASSWORD));
      wallet.shutdown();
    }
    EXPECT_TRUE(logged("Unreadable wallet cache dropped while changing the password: " + reason +
                       "; the cache will be rebuilt by a resync"));
    EXPECT_EQ(0u, suffixSizeOnDisk());
    EXPECT_FALSE(boost::filesystem::exists(path + ".tmp"));
    EXPECT_FALSE(boost::filesystem::exists(path + ".bak"));

    EXPECT_EQ(make_error_code(cn::error::WRONG_PASSWORD), loadError(TEST_WALLET_PASSWORD));

    log.str(std::string());
    loadAndCheckAddress(path, address, TEST_WALLET_NEW_PASSWORD);
    EXPECT_FALSE(logged("Failed to load cache"));
  }

  std::error_code loadError(const std::string& password) {
    CacheTestWallet wallet(dispatcher, currency, node, logger);
    try {
      wallet.load(path, password);
      wallet.shutdown();
    } catch (const std::system_error& e) {
      return e.code();
    }
    return std::error_code();
  }

  uint64_t suffixSizeOnDisk() {
    cn::ContainerStorage storage;
    openStorage(storage, path);
    return storage.suffixSize();
  }

  static cn::TransactionInformation makeTransaction(uint32_t index) {
    cn::TransactionInformation info = {};
    std::memcpy(&info.transactionHash, &index, sizeof(index));
    info.timestamp = index;
    info.totalAmountOut = index;
    info.extra.resize(64 * 1024);
    for (size_t i = 0; i < info.extra.size(); ++i) {
      info.extra[i] = static_cast<uint8_t>((index + i) % 128); // below 128, so one byte each when encoded
    }
    return info;
  }

  // The saved state of a transfers container that holds only transactions.
  static std::string makeContainerState(uint32_t transactionCount) {
    std::string state;
    common::StringOutputStream stream(state);
    cn::BinaryOutputStreamSerializer s(stream);
    uint32_t version = 1;
    uint32_t height = 0;
    s(version, "version");
    s(height, "height");
    size_t count = transactionCount;
    s.beginArray(count, "transactions");
    for (uint32_t i = 0; i < transactionCount; ++i) {
      cn::TransactionInformation info = makeTransaction(i);
      s(info, "");
    }
    size_t none = 0;
    s.beginArray(none, "unconfirmedTransfers");
    s.beginArray(none, "availableTransfers");
    s.beginArray(none, "spentTransfers");
    s.beginArray(none, "transfersUnlockJobs");
    return state;
  }

  bool logged(const std::string& text) const {
    return log.str().find(text) != std::string::npos;
  }

  std::ostringstream log;
  logging::StreamLogger logger;
  platform_system::Dispatcher dispatcher;
  cn::Currency currency;
  TestBlockchainGenerator generator;
  INodeTrivialRefreshStub node;
  boost::filesystem::path dir = unit_test::createSecureTempDirectory("wallet-cache-");
  std::string path = (dir / "wallet").string();
};

TEST_F(WalletGreenCache, CacheOverLimitIsSavedAsKeysOnly) {
  const std::string exported = (dir / "exported").string();
  CacheTestWallet wallet(dispatcher, currency, node, logger);
  wallet.initialize(path, TEST_WALLET_PASSWORD);
  const std::string address = wallet.createAddress();
  wallet.exportWallet(exported, cn::WalletSaveLevel::SAVE_ALL, true, "note");
  wallet.stopBlockchainSynchronizer(); // save() does this before it writes the cache

  const crypto::chacha8_key key = makeKey(TEST_WALLET_PASSWORD);
  {
    cn::ContainerStorage storage;
    openStorage(storage, exported);

    wallet.saveWalletCache(storage, key, cn::WalletSaveLevel::SAVE_ALL, "note");
    const uint64_t fullSize = readCache(storage, key).size();

    // Exactly at the limit, the full cache is still written.
    wallet.saveWalletCache(storage, key, cn::WalletSaveLevel::SAVE_ALL, "note", fullSize);
    EXPECT_EQ(cn::WalletSaveLevel::SAVE_ALL, saveLevelOf(readCache(storage, key)));

    // One byte over, only the keys are.
    EXPECT_NO_THROW(wallet.saveWalletCache(storage, key, cn::WalletSaveLevel::SAVE_ALL, "note", fullSize - 1));
    const cn::BinaryArray data = readCache(storage, key);
    EXPECT_EQ(cn::WalletSaveLevel::SAVE_KEYS_ONLY, saveLevelOf(data));
    EXPECT_LT(data.size(), fullSize);
  }
  wallet.shutdown();

  EXPECT_TRUE(logged("cache not saved, the wallet cache will be rebuilt by a resync"));
  EXPECT_EQ("note", loadAndCheckAddress(exported, address));
  EXPECT_FALSE(logged("Failed to load cache"));
}

TEST_F(WalletGreenCache, KeysOnlyDataOverLimitLeavesEmptySuffix) {
  const std::string exported = (dir / "exported").string();
  CacheTestWallet wallet(dispatcher, currency, node, logger);
  wallet.initialize(path, TEST_WALLET_PASSWORD);
  const std::string address = wallet.createAddress();
  wallet.exportWallet(exported, cn::WalletSaveLevel::SAVE_ALL);
  wallet.stopBlockchainSynchronizer(); // save() does this before it writes the cache
  {
    cn::ContainerStorage storage;
    openStorage(storage, exported);
    ASSERT_GT(storage.suffixSize(), 0u);
    EXPECT_NO_THROW(wallet.saveWalletCache(storage, makeKey(TEST_WALLET_PASSWORD),
                                           cn::WalletSaveLevel::SAVE_ALL, "", 1));
    EXPECT_EQ(0u, storage.suffixSize());
  }
  wallet.shutdown();

  loadAndCheckAddress(exported, address);
  EXPECT_FALSE(logged("Failed to load cache"));
}

TEST_F(WalletGreenCache, PaddedSuffixFallsBackAndLogsReason) {
  const std::string address = createWalletWithPaddedCache();
  loadAndCheckAddress(path, address);
  EXPECT_TRUE(logged("Failed to load cache: Trailing wallet cache data"));
}

TEST_F(WalletGreenCache, ChangePasswordDropsUnreadableCache) {
  checkUnreadableCacheIsDropped(createWalletWithPaddedCache(), "Trailing wallet cache data");
}

TEST_F(WalletGreenCache, ChangePasswordDropsCacheOneByteShort) {
  const std::string address = createWalletWithDamagedCache(
      [](cn::ContainerStorage& storage) { storage.resizeSuffix(storage.suffixSize() - 1); });
  checkUnreadableCacheIsDropped(address, "Wallet cache cannot be decoded: Reading from IInputStream failed");
}

TEST_F(WalletGreenCache, ChangePasswordDropsCacheShorterThanIv) {
  const std::string address = createWalletWithDamagedCache(
      [](cn::ContainerStorage& storage) { storage.resizeSuffix(sizeof(crypto::chacha8_iv) - 1); });
  checkUnreadableCacheIsDropped(address, "Wallet cache is shorter than its header");
}

TEST_F(WalletGreenCache, ChangePasswordDropsCacheWithBadVarint) {
  const std::string address = createWalletWithDamagedCache([](cn::ContainerStorage& storage) {
    // A length of zero written in two bytes, right after the IV.
    uint8_t* length = storage.suffix() + sizeof(crypto::chacha8_iv);
    length[0] = 0x80;
    length[1] = 0x00;
  });
  checkUnreadableCacheIsDropped(address, "Wallet cache cannot be decoded: readVarint, unrepresentable value");
}

TEST_F(WalletGreenCache, WrongOldPasswordIsRejectedWithUnreadableCache) {
  const std::string address = createWalletWithPaddedCache();
  const uint64_t suffixSize = suffixSizeOnDisk();
  {
    CacheTestWallet wallet(dispatcher, currency, node, logger);
    wallet.load(path, TEST_WALLET_PASSWORD);
    try {
      wallet.changePassword("wrong", TEST_WALLET_NEW_PASSWORD);
      ADD_FAILURE() << "changePassword accepted a wrong old password";
    } catch (const std::system_error& e) {
      EXPECT_EQ(make_error_code(cn::error::WRONG_PASSWORD), e.code());
    }
    wallet.shutdown();
  }
  EXPECT_FALSE(logged("Unreadable wallet cache dropped"));
  EXPECT_EQ(suffixSize, suffixSizeOnDisk());
  loadAndCheckAddress(path, address);
}

TEST_F(WalletGreenCache, SaveAndChangePasswordAbove128MiB) {
  // extra is the last field of the cache, so it sets the size and can be found at the end.
  const std::string extra(static_cast<size_t>(128ULL * 1024 * 1024 + 1), 'x');
  {
    CacheTestWallet wallet(dispatcher, currency, node, logger);
    wallet.initialize(path, TEST_WALLET_PASSWORD);
    wallet.createAddress();
    wallet.save(cn::WalletSaveLevel::SAVE_ALL, extra);
    ASSERT_NO_THROW(wallet.changePassword(TEST_WALLET_PASSWORD, TEST_WALLET_NEW_PASSWORD));
    wallet.shutdown();
  }

  cn::ContainerStorage storage;
  openStorage(storage, path);
  const cn::BinaryArray data = readCache(storage, makeKey(TEST_WALLET_NEW_PASSWORD));
  EXPECT_EQ(cn::WalletSaveLevel::SAVE_ALL, saveLevelOf(data));
  ASSERT_GT(data.size(), extra.size());
  EXPECT_TRUE(std::equal(extra.begin(), extra.end(), data.end() - static_cast<std::ptrdiff_t>(extra.size())));
}

TEST_F(WalletGreenCache, SynchronizerStateAbove128MiBLoadsWithoutRescan) {
  const uint32_t transactionCount = 2060; // just over 128 MiB at 64 KiB each
  std::string address;
  {
    CacheTestWallet wallet(dispatcher, currency, node, logger);
    wallet.initialize(path, TEST_WALLET_PASSWORD);
    address = wallet.createAddress();
    wallet.stopBlockchainSynchronizer();
    {
      std::string state = makeContainerState(transactionCount);
      ASSERT_GT(state.size(), cn::BINARY_INPUT_MAX_SIZE);
      std::stringstream stream(state);
      std::string().swap(state);
      wallet.getWalletRecord(address).container->load(stream);
    }
    wallet.save();
    wallet.shutdown();
  }
  EXPECT_FALSE(logged("cache not saved"));

  CacheTestWallet wallet(dispatcher, currency, node, logger);
  wallet.load(path, TEST_WALLET_PASSWORD);
  wallet.stopBlockchainSynchronizer();
  EXPECT_TRUE(logged("Container cache loaded"));
  EXPECT_FALSE(logged("Failed to load cache"));

  ASSERT_EQ(address, wallet.getAddress(0));
  const cn::ITransfersContainer& container = *wallet.getWalletRecord(address).container;
  ASSERT_EQ(transactionCount, container.transactionsCount());
  for (uint32_t i = 0; i < transactionCount; ++i) {
    const cn::TransactionInformation expected = makeTransaction(i);
    cn::TransactionInformation info;
    ASSERT_TRUE(container.getTransactionInformation(expected.transactionHash, info));
    ASSERT_EQ(expected.timestamp, info.timestamp);
    ASSERT_EQ(expected.totalAmountOut, info.totalAmountOut);
    ASSERT_TRUE(expected.extra == info.extra);
  }
  wallet.shutdown();
}

TEST_F(WalletGreenCache, InnerStringLargerThanCacheFallsBack) {
  CacheTestWallet wallet(dispatcher, currency, node, logger);
  wallet.initialize(path, TEST_WALLET_PASSWORD);
  const std::string address = wallet.createAddress();
  wallet.shutdown();
  {
    // A tiny cache whose synchronizer state claims 1 MiB.
    std::string data;
    common::StringOutputStream stream(data);
    cn::BinaryOutputStreamSerializer s(stream);
    auto saveLevel = static_cast<uint8_t>(cn::WalletSaveLevel::SAVE_ALL);
    uint64_t zero = 0;
    uint64_t declaredSize = 1024 * 1024;
    s(saveLevel, "saveLevel");
    s(zero, "walletCount");
    s(zero, "transactionCount");
    s(zero, "transferCount");
    s(zero, "depositCount");
    s(declaredSize, "transfersSynchronizer");

    cn::ContainerStorage storage;
    openStorage(storage, path);
    CacheTestWallet::encryptAndSaveContainerData(storage, makeKey(TEST_WALLET_PASSWORD),
                                                 data.data(), data.size());
  }

  loadAndCheckAddress(path, address);
  // This message comes from the size check, which runs before the string is allocated.
  EXPECT_TRUE(logged("Failed to load cache: string size is too big"));
}

// The legacy wallet and the V1 wallet format call load(stream), which keeps the default limit.
TEST_F(WalletGreenCache, SynchronizerLoadKeepsDefaultLimit) {
  cn::BlockchainSynchronizer blockchainSynchronizer(node, currency.genesisBlockHash());
  cn::TransfersSyncronizer synchronizer(currency, logger, blockchainSynchronizer, node);

  std::stringstream header;
  blockchainSynchronizer.save(header);
  std::string state = header.str();
  common::StringOutputStream stream(state);
  cn::BinaryOutputStreamSerializer s(stream);
  uint32_t version = 0;
  size_t consumerCount = 1;
  crypto::PublicKey viewKey = {};
  uint64_t declaredSize = cn::BINARY_INPUT_MAX_SIZE + 1;
  s(version, "version");
  s.beginArray(consumerCount, "consumers");
  s(viewKey, "view_key");
  s(declaredSize, "state");

  std::stringstream defaultInput(state);
  EXPECT_EQ("string size is too big",
            runtimeErrorMessage([&] { synchronizer.load(defaultInput); }));

  // With a higher limit, the same state passes the size check and fails on the missing data.
  std::stringstream raisedInput(state);
  EXPECT_EQ("Reading from IInputStream failed",
            runtimeErrorMessage([&] { synchronizer.load(raisedInput, declaredSize); }));
}

} // namespace

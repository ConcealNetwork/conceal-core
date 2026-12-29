// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "gtest/gtest.h"

#include <algorithm>
#include <cstdint>
#include <sstream>
#include <string>

#include <boost/filesystem.hpp>

#include <System/Dispatcher.h>

#include "CryptoNoteCore/Currency.h"
#include "INodeStubs.h"
#include "Logging/StreamLogger.h"
#include "SecureTempDirectory.h"
#include "TestBlockchainGenerator.h"
#include "Wallet/WalletGreen.h"

namespace {

class CacheTestWallet : public cn::WalletGreen {
public:
  using cn::WalletGreen::WalletGreen;
  using cn::WalletGreen::loadAndDecryptContainerData;
  using cn::WalletGreen::saveWalletCache;
  using cn::WalletGreen::stopBlockchainSynchronizer;

  static const size_t PREFIX_SIZE = sizeof(ContainerStoragePrefix);
};

class WalletGreenCache : public ::testing::Test {
public:
  WalletGreenCache()
      : logger(log), currency(cn::CurrencyBuilder(logger).currency()), generator(currency), node(generator),
        dir(unit_test::createSecureTempDirectory("wallet-cache-")), path((dir / "wallet").string()) {
  }

  ~WalletGreenCache() override {
    boost::system::error_code ignore;
    boost::filesystem::remove_all(dir, ignore);
  }

protected:
  void openStorage(cn::ContainerStorage& storage, const std::string& file) {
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
  std::string loadAndCheckAddress(const std::string& file, const std::string& address) {
    CacheTestWallet wallet(dispatcher, currency, node, logger);
    std::string extra;
    wallet.load(file, "pass", extra);
    EXPECT_EQ(1u, wallet.getAddressCount());
    EXPECT_EQ(address, wallet.getAddress(0));
    wallet.shutdown();
    return extra;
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
  boost::filesystem::path dir;
  std::string path;
};

TEST_F(WalletGreenCache, CacheOverLimitIsSavedAsKeysOnly) {
  const std::string exported = (dir / "exported").string();
  CacheTestWallet wallet(dispatcher, currency, node, logger);
  wallet.initialize(path, "pass");
  const std::string address = wallet.createAddress();
  wallet.exportWallet(exported, cn::WalletSaveLevel::SAVE_ALL, true, "note");
  wallet.stopBlockchainSynchronizer(); // save() does this before it writes the cache

  const crypto::chacha8_key key = makeKey("pass");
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

  EXPECT_TRUE(logged("cache not saved, the wallet will resync on next start"));
  EXPECT_EQ("note", loadAndCheckAddress(exported, address));
  EXPECT_FALSE(logged("Failed to load cache"));
}

TEST_F(WalletGreenCache, KeysOnlyDataOverLimitLeavesEmptySuffix) {
  const std::string exported = (dir / "exported").string();
  CacheTestWallet wallet(dispatcher, currency, node, logger);
  wallet.initialize(path, "pass");
  const std::string address = wallet.createAddress();
  wallet.exportWallet(exported, cn::WalletSaveLevel::SAVE_ALL);
  wallet.stopBlockchainSynchronizer(); // save() does this before it writes the cache
  {
    cn::ContainerStorage storage;
    openStorage(storage, exported);
    ASSERT_GT(storage.suffixSize(), 0u);
    EXPECT_NO_THROW(wallet.saveWalletCache(storage, makeKey("pass"), cn::WalletSaveLevel::SAVE_ALL, "", 1));
    EXPECT_EQ(0u, storage.suffixSize());
  }
  wallet.shutdown();

  loadAndCheckAddress(exported, address);
  EXPECT_FALSE(logged("Failed to load cache"));
}

TEST_F(WalletGreenCache, PaddedSuffixFallsBackAndLogsReason) {
  CacheTestWallet wallet(dispatcher, currency, node, logger);
  wallet.initialize(path, "pass");
  const std::string address = wallet.createAddress();
  wallet.save();
  wallet.shutdown();
  {
    cn::ContainerStorage storage;
    openStorage(storage, path);
    storage.resizeSuffix(storage.suffixSize() + 1);
  }

  loadAndCheckAddress(path, address);
  EXPECT_TRUE(logged("Failed to load cache: Trailing wallet cache data"));
}

TEST_F(WalletGreenCache, SaveAndChangePasswordAbove128MiB) {
  // extra is the last field of the cache, so it sets the size and can be found at the end.
  const std::string extra(static_cast<size_t>(128ULL * 1024 * 1024 + 1), 'x');
  {
    CacheTestWallet wallet(dispatcher, currency, node, logger);
    wallet.initialize(path, "pass");
    wallet.createAddress();
    wallet.save(cn::WalletSaveLevel::SAVE_ALL, extra);
    ASSERT_NO_THROW(wallet.changePassword("pass", "pass2"));
    wallet.shutdown();
  }

  cn::ContainerStorage storage;
  openStorage(storage, path);
  const cn::BinaryArray data = readCache(storage, makeKey("pass2"));
  EXPECT_EQ(cn::WalletSaveLevel::SAVE_ALL, saveLevelOf(data));
  ASSERT_GT(data.size(), extra.size());
  EXPECT_TRUE(std::equal(extra.begin(), extra.end(), data.end() - static_cast<std::ptrdiff_t>(extra.size())));
}

} // namespace

// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "gtest/gtest.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "Common/MemoryInputStream.h"
#include "Common/StringOutputStream.h"
#include "CryptoNoteCore/CryptoNoteSerialization.h"
#include "Serialization/BinaryInputStreamSerializer.h"
#include "Serialization/BinaryOutputStreamSerializer.h"
#include "Serialization/SerializationOverloads.h"
#include "Wallet/WalletCacheReader.h"

namespace {

void appendVarint(std::vector<uint8_t>& bytes, uint64_t value) {
  while (value >= 0x80) {
    bytes.push_back(static_cast<uint8_t>((value & 0x7f) | 0x80));
    value >>= 7;
  }
  bytes.push_back(static_cast<uint8_t>(value));
}

std::vector<uint8_t> encodeCache(const std::vector<uint8_t>& values) {
  std::vector<uint8_t> encoded;
  encoded.reserve(values.size() + 10);
  appendVarint(encoded, static_cast<uint64_t>(values.size()));
  for (uint8_t value : values) {
    appendVarint(encoded, value);
  }
  return encoded;
}

// Writes a suffix the way WalletGreen::encryptAndSaveContainerData does.
std::string writeSuffix(crypto::chacha8_iv iv, std::vector<uint8_t>& values) {
  std::string suffix;
  common::StringOutputStream stream(suffix);
  cn::BinaryOutputStreamSerializer serializer(stream);
  serializer(iv, "suffixIv");
  serializer(values, "encryptedContainer");
  return suffix;
}

// Reads a suffix the way WalletGreen::loadAndDecryptContainerData does.
std::vector<uint8_t> readSuffix(const std::string& suffix, crypto::chacha8_iv& iv) {
  common::MemoryInputStream stream(suffix.data(), suffix.size());
  cn::BinaryInputStreamSerializer serializer(stream);
  serializer(iv, "suffixIv");
  std::vector<uint8_t> output;
  cn::readWalletCacheBytes(stream, suffix.size() - stream.getPosition(), output);
  return output;
}

void expectSuffixRoundTrip(std::vector<uint8_t>& values) {
  const crypto::chacha8_iv iv = {{1, 2, 3, 4, 5, 6, 7, 0xff}};
  const std::string suffix = writeSuffix(iv, values);
  crypto::chacha8_iv readIv = {};
  const std::vector<uint8_t> output = readSuffix(suffix, readIv);
  EXPECT_TRUE(std::equal(iv.data, iv.data + sizeof(iv.data), readIv.data));
  EXPECT_TRUE(values == output); // not EXPECT_EQ: a failure would print the whole payload
}

void expectFormatError(const std::vector<uint8_t>& encoded, size_t remainingSize, const std::string& reason) {
  common::MemoryInputStream stream(encoded.data(), encoded.size());
  std::vector<uint8_t> output;
  EXPECT_THROW(
      {
        try {
          cn::readWalletCacheBytes(stream, remainingSize, output);
        } catch (const std::exception& e) {
          EXPECT_EQ(reason, e.what());
          throw;
        }
      },
      cn::WalletCacheFormatError);
}

TEST(WalletCacheReader, DecodesSmallAndEmptyCaches) {
  const std::vector<uint8_t> values = {0, 1, 127, 128, 255};
  const std::vector<uint8_t> encoded = encodeCache(values);
  common::MemoryInputStream stream(encoded.data(), encoded.size());
  std::vector<uint8_t> output;
  cn::readWalletCacheBytes(stream, encoded.size(), output);
  EXPECT_EQ(values, output);
  EXPECT_EQ(encoded.size(), stream.getPosition());

  const std::vector<uint8_t> empty = encodeCache(std::vector<uint8_t>());
  common::MemoryInputStream emptyStream(empty.data(), empty.size());
  cn::readWalletCacheBytes(emptyStream, empty.size(), output);
  EXPECT_TRUE(output.empty());
  EXPECT_EQ(empty.size(), emptyStream.getPosition());
}

TEST(WalletCacheReader, RejectsMalformedAndOversizedCaches) {
  auto expectThrows = [](const std::vector<uint8_t>& encoded, size_t remainingSize) {
    common::MemoryInputStream stream(encoded.data(), encoded.size());
    std::vector<uint8_t> output;
    EXPECT_THROW(cn::readWalletCacheBytes(stream, remainingSize, output), std::runtime_error);
  };

  expectThrows({}, 0);
  expectThrows({0x80}, 1);
  expectThrows({1, 0x80}, 2);
  // A byte value of 256 cannot be represented by varint<uint8_t>.
  expectThrows({1, 0x80, 0x02}, 3);
  // Declared count exceeds encoded bytes.
  expectThrows({2, 0x2a}, 2);

  // Declared count is one past the 512 MiB limit (must reject before allocating).
  std::vector<uint8_t> tooLarge;
  appendVarint(tooLarge, 512ULL * 1024 * 1024 + 1);
  expectThrows(tooLarge, tooLarge.size());

  // Trailing data inside remainingSize is rejected, while data beyond remainingSize is untouched.
  std::vector<uint8_t> trailing = encodeCache({7});
  const size_t firstRecordSize = trailing.size();
  trailing.push_back(9);
  expectThrows(trailing, trailing.size());

  common::MemoryInputStream boundedStream(trailing.data(), trailing.size());
  std::vector<uint8_t> output;
  cn::readWalletCacheBytes(boundedStream, firstRecordSize, output);
  EXPECT_EQ(std::vector<uint8_t>({7}), output);
  EXPECT_EQ(firstRecordSize, boundedStream.getPosition());
}

TEST(WalletCacheReader, DecodesCacheAbove128MiB) {
  const auto count = static_cast<size_t>(128ULL * 1024 * 1024 + 1);
  std::vector<uint8_t> encoded;
  appendVarint(encoded, static_cast<uint64_t>(count));
  const size_t prefixSize = encoded.size();
  encoded.resize(prefixSize + count, 0);

  common::MemoryInputStream stream(encoded.data(), encoded.size());
  std::vector<uint8_t> output;
  cn::readWalletCacheBytes(stream, encoded.size(), output);
  ASSERT_EQ(count, output.size());
  EXPECT_EQ(0u, output.front());
  EXPECT_EQ(0u, output.back());
  EXPECT_TRUE(std::equal(output.begin(), output.end(), encoded.begin() + prefixSize));
  EXPECT_EQ(encoded.size(), stream.getPosition());
}

TEST(WalletCacheReader, ErrorPathsThrowWalletCacheFormatError) {
  std::vector<uint8_t> overLimit;
  appendVarint(overLimit, cn::WALLET_CACHE_MAX_BYTES + 1);
  // The declared remaining size is consistent with the count, so only the limit can reject it.
  expectFormatError(overLimit, overLimit.size() + static_cast<size_t>(cn::WALLET_CACHE_MAX_BYTES + 1), "Invalid wallet cache length");

  // The length prefix is longer than the remaining size.
  expectFormatError({0x80, 0x01}, 1, "Invalid wallet cache length");

  expectFormatError({2, 42}, 2, "Invalid wallet cache size");
  // A zero count followed by data.
  expectFormatError({0, 0}, 2, "Invalid wallet cache size");

  expectFormatError({1, 7, 9}, 3, "Trailing wallet cache data");
}

TEST(WalletCacheReader, AcceptsCountAtLimit) {
  std::vector<uint8_t> prefix;
  appendVarint(prefix, cn::WALLET_CACHE_MAX_BYTES);
  const size_t encodedSize = prefix.size() + static_cast<size_t>(cn::WALLET_CACHE_MAX_BYTES);

  // calloc instead of a vector: pages that are only read normally stay unbacked, so
  // the encoded side adds almost no memory to the 512 MiB output.
  auto freeBuffer = [](uint8_t* buffer) { std::free(buffer); };      // NOSONAR pairs with calloc
  auto* zeroed = static_cast<uint8_t*>(std::calloc(encodedSize, 1)); // NOSONAR see above
  std::unique_ptr<uint8_t, decltype(freeBuffer)> encoded(zeroed, freeBuffer);
  ASSERT_NE(nullptr, encoded.get());
  std::copy(prefix.begin(), prefix.end(), encoded.get());

  common::MemoryInputStream stream(encoded.get(), encodedSize);
  std::vector<uint8_t> output;
  cn::readWalletCacheBytes(stream, encodedSize, output);
  EXPECT_EQ(cn::WALLET_CACHE_MAX_BYTES, output.size());
  EXPECT_EQ(encodedSize, stream.getPosition());
}

TEST(WalletCacheReader, AcceptsTwoBytesPerValueAndRejectsOneMore) {
  std::vector<uint8_t> values;
  for (int value = 128; value < 256; ++value) {
    values.push_back(static_cast<uint8_t>(value));
  }

  std::vector<uint8_t> encoded = encodeCache(values);
  ASSERT_EQ(2 + 2 * values.size(), encoded.size()); // a count of 128 takes two bytes itself
  common::MemoryInputStream stream(encoded.data(), encoded.size());
  std::vector<uint8_t> output;
  cn::readWalletCacheBytes(stream, encoded.size(), output);
  EXPECT_EQ(values, output);

  encoded.push_back(0);
  expectFormatError(encoded, encoded.size(), "Invalid wallet cache size");
}

TEST(WalletCacheReader, RejectsOverlongVarints) {
  // The varint decoder itself rejects these, with its own std::runtime_error.
  auto expectThrows = [](const std::vector<uint8_t>& encoded) {
    common::MemoryInputStream stream(encoded.data(), encoded.size());
    std::vector<uint8_t> output;
    EXPECT_THROW(cn::readWalletCacheBytes(stream, encoded.size(), output), std::runtime_error);
  };

  expectThrows({0x80, 0x00});       // count 0 in two bytes
  expectThrows({0x81, 0x00, 7});    // count 1 in two bytes
  expectThrows({1, 0x87, 0x00});    // element 7 in two bytes
}

TEST(WalletCacheReader, RoundTripsProductionEncoding) {
  std::vector<uint8_t> values;
  expectSuffixRoundTrip(values);

  for (int value = 0; value < 256; ++value) {
    values.push_back(static_cast<uint8_t>(value));
  }
  expectSuffixRoundTrip(values);
}

TEST(WalletCacheReader, RoundTripsProductionEncodingAbove128MiB) {
  std::vector<uint8_t> values(static_cast<size_t>(128ULL * 1024 * 1024 + 1));
  for (size_t i = 0; i < values.size(); ++i) {
    values[i] = static_cast<uint8_t>(i * 31 + (i >> 8));
  }
  expectSuffixRoundTrip(values);
}

TEST(WalletCacheReader, RejectsPaddedSuffix) {
  std::vector<uint8_t> values = {1, 2, 3, 4};
  crypto::chacha8_iv iv = {};
  std::string suffix = writeSuffix(iv, values);
  EXPECT_EQ(values, readSuffix(suffix, iv));

  suffix.push_back('\0');
  EXPECT_THROW(readSuffix(suffix, iv), cn::WalletCacheFormatError);
}

// The larger limit belongs to the wallet cache alone. The general serializer, which also
// decodes data from other nodes, keeps 128 MiB for arrays and strings.
TEST(WalletCacheReader, GeneralSerializerLimitIsUnchanged) {
  std::vector<uint8_t> encoded;
  appendVarint(encoded, 128ULL * 1024 * 1024 + 1);

  common::MemoryInputStream arrayStream(encoded.data(), encoded.size());
  cn::BinaryInputStreamSerializer arraySerializer(arrayStream);
  size_t size = 0;
  EXPECT_THROW(arraySerializer.beginArray(size, "array"), std::runtime_error);

  common::MemoryInputStream stringStream(encoded.data(), encoded.size());
  cn::BinaryInputStreamSerializer stringSerializer(stringStream);
  std::string value;
  EXPECT_THROW(stringSerializer(value, "string"), std::runtime_error);

  std::vector<uint8_t> atLimit;
  appendVarint(atLimit, 128ULL * 1024 * 1024);
  common::MemoryInputStream atLimitStream(atLimit.data(), atLimit.size());
  cn::BinaryInputStreamSerializer atLimitSerializer(atLimitStream);
  EXPECT_NO_THROW(atLimitSerializer.beginArray(size, "array"));
  EXPECT_EQ(128U * 1024 * 1024, size);
}

TEST(WalletCacheReader, RaisedStringLimitIsEnforced) {
  auto expectError = [](const std::vector<uint8_t>& encoded, const std::string& reason) {
    common::MemoryInputStream stream(encoded.data(), encoded.size());
    cn::BinaryInputStreamSerializer serializer(stream, cn::WALLET_CACHE_MAX_BYTES);
    std::string value;
    EXPECT_THROW(
        {
          try {
            serializer(value, "string");
          } catch (const std::exception& e) {
            EXPECT_EQ(reason, e.what());
            throw;
          }
        },
        std::runtime_error);
    EXPECT_TRUE(value.empty());
  };

  std::vector<uint8_t> overLimit;
  appendVarint(overLimit, cn::WALLET_CACHE_MAX_BYTES + 1);
  expectError(overLimit, "string size is too big");

  // Under the limit but longer than the data.
  expectError({100, 1, 2, 3}, "Reading from IInputStream failed");
}

TEST(WalletCacheReader, RaisedStringLimitDoesNotApplyToArrays) {
  std::vector<uint8_t> encoded;
  appendVarint(encoded, cn::BINARY_INPUT_MAX_SIZE + 1);
  common::MemoryInputStream stream(encoded.data(), encoded.size());
  cn::BinaryInputStreamSerializer serializer(stream, cn::WALLET_CACHE_MAX_BYTES);
  size_t size = 0;
  EXPECT_THROW(serializer.beginArray(size, "array"), std::runtime_error);
}

} // namespace

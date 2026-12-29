// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "gtest/gtest.h"

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "Common/MemoryInputStream.h"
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
  for (size_t i = 0; i < values.size(); ++i) {
    appendVarint(encoded, values[i]);
  }
  return encoded;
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
  const size_t count = static_cast<size_t>(128ULL * 1024 * 1024 + 1);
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

} // namespace

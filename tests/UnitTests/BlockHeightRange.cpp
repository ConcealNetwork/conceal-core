// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "gtest/gtest.h"

#include <cstdint>
#include <limits>
#include <vector>

#include "Rpc/BlockHeightRange.h"

namespace {

TEST(BlockHeightRange, AboveChainIsRejected) {
  std::vector<uint32_t> heights;
  EXPECT_FALSE(cn::appendBlockHeightRange(10000000, 10000010, 5000, heights));
  EXPECT_TRUE(heights.empty());
}

TEST(BlockHeightRange, HalfOpenInsideChain) {
  std::vector<uint32_t> heights;
  EXPECT_TRUE(cn::appendBlockHeightRange(10, 15, 100, heights));
  EXPECT_EQ(std::vector<uint32_t>({10, 11, 12, 13, 14}), heights);
}

TEST(BlockHeightRange, ClampedToChainHeight) {
  std::vector<uint32_t> heights;
  EXPECT_TRUE(cn::appendBlockHeightRange(10, 15, 12, heights));
  EXPECT_EQ(std::vector<uint32_t>({10, 11}), heights);
}

TEST(BlockHeightRange, StartAtChainHeightIsEmpty) {
  std::vector<uint32_t> heights;
  EXPECT_TRUE(cn::appendBlockHeightRange(12, 20, 12, heights));
  EXPECT_TRUE(heights.empty());
}

TEST(BlockHeightRange, EmptyChainEmptyRange) {
  std::vector<uint32_t> heights;
  EXPECT_TRUE(cn::appendBlockHeightRange(0, 0, 0, heights));
  EXPECT_TRUE(heights.empty());
}

TEST(BlockHeightRange, EmptyChainRejectsStart) {
  std::vector<uint32_t> heights;
  EXPECT_FALSE(cn::appendBlockHeightRange(1, 2, 0, heights));
  EXPECT_TRUE(heights.empty());
}

TEST(BlockHeightRange, NearMaximumEmitsOneHeight) {
  const uint32_t kMax = std::numeric_limits<uint32_t>::max();
  std::vector<uint32_t> heights;
  EXPECT_TRUE(cn::appendBlockHeightRange(kMax - 1, kMax, kMax, heights));
  EXPECT_EQ(std::vector<uint32_t>(1, kMax - 1), heights);
}

}

// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "gtest/gtest.h"

#include "Common/DnsTools.h"
#include "CryptoNoteConfig.h"

#include <algorithm>
#include <string>
#include <vector>

namespace {

bool hasRecord(const std::vector<std::string>& records, const char* expected)
{
  return std::find(records.begin(), records.end(), expected) != records.end();
}

}

TEST(DnsCheckpointTxt, RejectsEmptyTrustAnchor)
{
  std::vector<std::string> records;
  records.push_back("stale");
  ASSERT_FALSE(common::fetchDnsTxtSecure("testpoints.conceal.id", "", records));
  EXPECT_TRUE(records.empty());
}

#if defined(HAVE_UNBOUND)

TEST(DnsCheckpointTxt, AcceptsSignedTestnetPins)
{
  std::vector<std::string> records;
  // A runner often cannot finish a recursive DNSSEC lookup. No secure answer
  // skips the test. An answer that lacks the expected pins still fails it.
  if (!common::fetchDnsTxtSecure(
          "testpoints.conceal.id", cn::DNSSEC_CHECKPOINT_TRUST_ANCHOR, records)) {
    GTEST_SKIP() << "no secure TXT answer for testpoints.conceal.id";
  }
  EXPECT_TRUE(hasRecord(records, "548795:4ff8069ea514863bca81284ed6398d3fbfee8ddaef271608f7609ce6474b656c"));
  EXPECT_TRUE(hasRecord(records, "551320:182df6e77d84fe9d7e61c93ab78c768cab8ffd116ce7e01c0c283012c5b69f70"));
}

TEST(DnsCheckpointTxt, RejectsWrongTrustAnchor)
{
  std::vector<std::string> records;
  ASSERT_FALSE(common::fetchDnsTxtSecure(
      "testpoints.conceal.id",
      "conceal.id. IN DS 1615 13 2 0000000000000000000000000000000000000000000000000000000000000000",
      records));
  EXPECT_TRUE(records.empty());
}

#endif

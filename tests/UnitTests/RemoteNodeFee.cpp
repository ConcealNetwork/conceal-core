// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
//
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "ConcealWallet/RemoteNodeFee.h"

#include "CryptoNoteCore/Currency.h"
#include "Logging/ConsoleLogger.h"

#include <System/Dispatcher.h>
#include <gtest/gtest.h>

using namespace cn;

namespace {

const std::string NODE_FEE_ADDRESS = "ccx7NodeFeeAddress";
const std::string UNRESOLVABLE_HOST = "conceal-remote-node-fee.invalid";

class RemoteNodeFee : public testing::Test {
public:
  platform_system::Dispatcher dispatcher;
};

TEST_F(RemoteNodeFee, loopbackHostsAreLocal) {
  EXPECT_TRUE(isLocalOrLanHost(dispatcher, "127.0.0.1"));
  EXPECT_TRUE(isLocalOrLanHost(dispatcher, "127.10.20.30"));
  EXPECT_TRUE(isLocalOrLanHost(dispatcher, "localhost"));
}

TEST_F(RemoteNodeFee, privateRangesAreLan) {
  EXPECT_TRUE(isLocalOrLanHost(dispatcher, "10.0.0.1"));
  EXPECT_TRUE(isLocalOrLanHost(dispatcher, "172.16.0.1"));
  EXPECT_TRUE(isLocalOrLanHost(dispatcher, "172.31.255.254"));
  EXPECT_TRUE(isLocalOrLanHost(dispatcher, "192.168.1.10"));
}

TEST_F(RemoteNodeFee, publicAddressesAreWan) {
  EXPECT_FALSE(isLocalOrLanHost(dispatcher, "1.2.3.4"));
  EXPECT_FALSE(isLocalOrLanHost(dispatcher, "11.0.0.1"));
  EXPECT_FALSE(isLocalOrLanHost(dispatcher, "172.32.0.1"));
  EXPECT_FALSE(isLocalOrLanHost(dispatcher, "192.169.0.1"));
}

TEST_F(RemoteNodeFee, unresolvableHostIsWan) {
  EXPECT_FALSE(isLocalOrLanHost(dispatcher, UNRESOLVABLE_HOST));
}

TEST_F(RemoteNodeFee, publishedFeeAddressIsKept) {
  EXPECT_EQ(NODE_FEE_ADDRESS, selectNodeFeeAddress(dispatcher, "1.2.3.4", NODE_FEE_ADDRESS));
  EXPECT_EQ(NODE_FEE_ADDRESS, selectNodeFeeAddress(dispatcher, "127.0.0.1", NODE_FEE_ADDRESS));
  EXPECT_EQ(NODE_FEE_ADDRESS,
            selectNodeFeeAddress(dispatcher, UNRESOLVABLE_HOST, NODE_FEE_ADDRESS));
}

TEST_F(RemoteNodeFee, publishedFeeAddressSkipsResolution) {
  dispatcher.interrupt();
  EXPECT_EQ(NODE_FEE_ADDRESS, selectNodeFeeAddress(dispatcher, "1.2.3.4", NODE_FEE_ADDRESS));
  EXPECT_TRUE(dispatcher.interrupted());
}

TEST_F(RemoteNodeFee, interruptedResolutionCountsAsWan) {
  dispatcher.interrupt();
  EXPECT_FALSE(isLocalOrLanHost(dispatcher, "127.0.0.1"));
}

TEST_F(RemoteNodeFee, localOrLanWithoutFeeAddressPaysNoFee) {
  EXPECT_EQ("", selectNodeFeeAddress(dispatcher, "localhost", ""));
  EXPECT_EQ("", selectNodeFeeAddress(dispatcher, "192.168.1.10", ""));
}

TEST_F(RemoteNodeFee, wanWithoutFeeAddressUsesDonationAddress) {
  EXPECT_EQ(CONCEAL_DONATION_ADDRESS, selectNodeFeeAddress(dispatcher, "1.2.3.4", ""));
  EXPECT_EQ(CONCEAL_DONATION_ADDRESS, selectNodeFeeAddress(dispatcher, UNRESOLVABLE_HOST, ""));
}

TEST_F(RemoteNodeFee, donationAddressParsesOnMainnetAndTestnet) {
  logging::ConsoleLogger logger;
  AccountPublicAddress address;
  EXPECT_TRUE(CurrencyBuilder(logger).currency().parseAccountAddressString(CONCEAL_DONATION_ADDRESS,
                                                                           address));
  EXPECT_TRUE(CurrencyBuilder(logger).testnet(true).currency().parseAccountAddressString(
      CONCEAL_DONATION_ADDRESS, address));
}

} // namespace

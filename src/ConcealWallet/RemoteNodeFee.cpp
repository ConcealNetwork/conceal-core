// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
//
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "RemoteNodeFee.h"

#include <System/Dispatcher.h>
#include <System/Ipv4Address.h>
#include <System/Ipv4Resolver.h>

#include <exception>

namespace cn {

bool isLocalOrLanHost(platform_system::Dispatcher& dispatcher, const std::string& host) {
  try {
    platform_system::Ipv4Address address = platform_system::Ipv4Resolver(dispatcher).resolve(host);
    return address.isLoopback() || address.isPrivate();
  } catch (const std::exception&) {
    return false;
  }
}

std::string selectNodeFeeAddress(platform_system::Dispatcher& dispatcher, const std::string& host,
                                 const std::string& nodeFeeAddress) {
  if (!nodeFeeAddress.empty() || isLocalOrLanHost(dispatcher, host)) {
    return nodeFeeAddress;
  }
  return CONCEAL_DONATION_ADDRESS;
}

} // namespace cn

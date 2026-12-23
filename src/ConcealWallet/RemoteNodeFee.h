// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
//
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#pragma once

#include <string>

namespace platform_system {
class Dispatcher;
}

namespace cn {

const char CONCEAL_DONATION_ADDRESS[] = "ccx7V4LeUXy2eZ9waDXgsLS7Uc11e2CpNSCWVdxEqSRFAm6P6NQhSb7XMG"
                                        "1D6VAZKmJeaJP37WYQg84zbNrPduTX2whZ5pacfj";

// True when the host resolves to a loopback or private IPv4 address. A host that does not resolve
// is not local.
bool isLocalOrLanHost(platform_system::Dispatcher& dispatcher, const std::string& host);

// Fee address to pay the node at host. Empty means no node fee. A WAN node that gave no fee address
// is paid through the donation address.
std::string selectNodeFeeAddress(platform_system::Dispatcher& dispatcher, const std::string& host,
                                 const std::string& nodeFeeAddress);

} // namespace cn

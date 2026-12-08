// Copyright (c) 2011-2017 The Cryptonote developers
// Copyright (c) 2017-2018 The Circle Foundation & Conceal Devs
// Copyright (c) 2018-2020 Karbo developers
// Copyright (c) 2018-2023 Conceal Network & Conceal Devs
//
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#pragma once

#include <string>
#include <vector>

namespace common {
  bool fetch_dns_txt(const std::string domain, std::vector<std::string>&records);

  /* Accept TXT records only when they validate against trustAnchor.
     trustAnchor is one zone-file DS or DNSKEY line. On failure, records is empty. */
  bool fetchDnsTxtSecure(const std::string& domain, const std::string& trustAnchor, std::vector<std::string>& records);
}

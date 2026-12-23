// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>

namespace cn {

// Inbound request body on HttpServer. Requests are a hash list or one transaction.
const uint64_t HTTP_MAX_REQUEST_BODY_BYTES = 16 * 1024 * 1024;
// One reply read by HttpClient. A 1000-block /getblocks.bin reply is a few MiB on mainnet today.
const uint64_t HTTP_MAX_RESPONSE_BODY_BYTES = 512ull * 1024 * 1024;
// Method, target and version together.
const size_t HTTP_MAX_START_LINE_BYTES = 8 * 1024;
// Name, colon and value of one header line.
const size_t HTTP_MAX_HEADER_FIELD_BYTES = 8 * 1024;
const size_t HTTP_MAX_HEADER_LINES = 100;
const size_t HTTP_MAX_SERVER_CONNECTIONS = 32;
// No new socket bytes for this long closes an HttpServer connection.
const std::chrono::seconds HTTP_SERVER_READ_SILENCE(60);
// Whole-request limit for wallet requests to a remote node, including the wait for the shared
// connection. It covers the full reply, so it must fit a large block batch on a slow link.
const std::chrono::seconds HTTP_CLIENT_REQUEST_TIMEOUT(30);
}

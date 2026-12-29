// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#pragma once

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "Common/MemoryInputStream.h"
#include "Common/StreamTools.h"

namespace cn {

// Only the local wallet suffix uses this larger limit. Keep the existing
// vector<uint8_t> encoding, including the varint for each individual byte.
inline void readWalletCacheBytes(common::MemoryInputStream& stream, size_t remainingSize,
                                 std::vector<uint8_t>& output) {
  constexpr uint64_t maxCacheBytes = 512ULL * 1024 * 1024;
  const size_t start = stream.getPosition();
  const uint64_t count = common::readVarint<uint64_t>(stream);
  const size_t prefix = stream.getPosition() - start;
  if (prefix > remainingSize || count > maxCacheBytes) {
    throw std::runtime_error("Invalid wallet cache length");
  }

  // Each byte occupies one or two bytes on disk. Check before allocating.
  const size_t encoded = remainingSize - prefix;
  if (encoded < count || encoded > 2 * count) {
    throw std::runtime_error("Invalid wallet cache size");
  }

  std::vector<uint8_t> bytes(static_cast<size_t>(count));
  for (auto& byte : bytes) {
    common::readVarint(stream, byte);
  }
  if (stream.getPosition() - start != remainingSize) {
    throw std::runtime_error("Trailing wallet cache data");
  }
  output.swap(bytes);
}

} // namespace cn

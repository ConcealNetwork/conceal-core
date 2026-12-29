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

// Largest wallet cache, in decoded bytes, that is written to or read from a
// container suffix. Saving and loading must share this value: a larger cache
// could be written but never loaded.
constexpr uint64_t WALLET_CACHE_MAX_BYTES = 512ULL * 1024 * 1024;

class WalletCacheFormatError : public std::runtime_error {
public:
  using std::runtime_error::runtime_error;
};

// Only the local wallet suffix uses this larger limit. Keep the existing
// vector<uint8_t> encoding, including the varint for each individual byte.
inline void readWalletCacheBytes(common::MemoryInputStream& stream, size_t remainingSize,
                                 std::vector<uint8_t>& output) {
  const size_t start = stream.getPosition();
  const uint64_t count = common::readVarint<uint64_t>(stream);
  const size_t prefix = stream.getPosition() - start;
  if (prefix > remainingSize || count > WALLET_CACHE_MAX_BYTES) {
    throw WalletCacheFormatError("Invalid wallet cache length");
  }

  // Each byte occupies one or two bytes on disk. Check before allocating.
  {
    // Own block to limit the scope of encoded: if-with-initializer needs C++17.
    const size_t encoded = remainingSize - prefix;
    if (encoded < count || encoded > 2 * count) {
      throw WalletCacheFormatError("Invalid wallet cache size");
    }
  }

  std::vector<uint8_t> bytes(static_cast<size_t>(count));
  for (auto& byte : bytes) {
    common::readVarint(stream, byte);
  }
  // Deliberately stricter than the old loader, which ignored trailing bytes. A
  // save writes the suffix exactly, so extra bytes mean a padded or damaged file
  // and the wallet should rescan instead of trusting it.
  if (stream.getPosition() - start != remainingSize) {
    throw WalletCacheFormatError("Trailing wallet cache data");
  }
  output.swap(bytes);
}

} // namespace cn

// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace cn {

// Half-open block heights [start, min(end, chainHeight)).
// A start above the chain is not a valid range.
inline bool appendBlockHeightRange(uint32_t start, uint32_t end, uint32_t chainHeight,
                                    std::vector<uint32_t>& heights) {
  const uint32_t upperBound = std::min(end, chainHeight);
  if (start > upperBound) {
    return false;
  }
  const uint32_t count = upperBound - start;
  heights.reserve(heights.size() + count);
  for (uint32_t i = 0; i < count; ++i) {
    heights.push_back(start + i);
  }
  return true;
}

}

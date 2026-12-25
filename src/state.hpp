// Creative Channel Suite — host state blob
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The blob stores every parameter value, including blocks of models that are
// not currently picked, so flipping models back and forth restores settings
// and automation on hidden parameters survives a model change.  CLAP state
// and LV2 state use this same blob.
#pragma once

#include <cstdint>
#include <cstring>
#include <string>

#include "params.hpp"

namespace ccs {

inline constexpr char kStateMagic[4] = {'C', 'C', 'S', '1'};
inline constexpr uint32_t kStateVersion = 1;

inline std::string serializeState(const Shared& s) {
  std::string out;
  out.resize(12 + static_cast<size_t>(P_COUNT) * 8);
  std::memcpy(out.data(), kStateMagic, 4);
  const uint32_t version = kStateVersion;
  const uint32_t count = P_COUNT;
  std::memcpy(out.data() + 4, &version, 4);
  std::memcpy(out.data() + 8, &count, 4);
  for (uint32_t p = 0; p < P_COUNT; ++p) {
    const double v = s.get(p);
    std::memcpy(out.data() + 12 + static_cast<size_t>(p) * 8, &v, 8);
  }
  return out;
}

inline bool deserializeState(Shared& s, const char* data, size_t size) {
  if (!data || size != 12 + static_cast<size_t>(P_COUNT) * 8) {
    return false;
  }
  if (std::memcmp(data, kStateMagic, 4) != 0) {
    return false;
  }
  uint32_t version = 0;
  uint32_t count = 0;
  std::memcpy(&version, data + 4, 4);
  std::memcpy(&count, data + 8, 4);
  if (version != kStateVersion || count != P_COUNT) {
    return false;
  }
  for (uint32_t p = 0; p < P_COUNT; ++p) {
    double v = 0.0;
    std::memcpy(&v, data + 12 + static_cast<size_t>(p) * 8, 8);
    s.setFromHost(p, v);
  }
  return true;
}

} // namespace ccs

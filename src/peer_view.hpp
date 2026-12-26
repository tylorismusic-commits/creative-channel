// Creative Channel Suite — Suite Control peer surface view
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Suite Control peer protocol carries at most 128 parameters per strip.
// Creative Channel has 245 parameters, but at any moment only the currently
// selected colour, compressor and EQ models are visible (at most ~80
// controls).  This class packs those visible controls into the 128 peer slots,
// publishes matching ParamMeta and formatted readouts, and maps peer writes
// back onto the real parameter ids.  Suite Control can therefore render and
// edit every model of every bay generically, without changing the v6 peer
// layout shared with the other Suite plug-ins.
#pragma once

#include <array>
#include <cstdio>
#include <cstring>

#include "params.hpp"
#include "peer.hpp"
#include "value_text.hpp"

namespace ccs {

class PeerView {
public:
  static constexpr int kSlots = static_cast<int>(kPeerPrefix);

  // Adopts any writes Suite Control sent to the packed peer slots.
  void adopt(suite::peer::Client& peer, Shared& shared) noexcept {
    for (int slot = 0; slot < kSlots; ++slot) {
      double value = 0.0;
      if (!peer.takeRemote(slot, &value)) continue;
      const int raw = map_[static_cast<size_t>(slot)];
      if (raw >= 0) {
        shared.set(static_cast<uint32_t>(raw), value);
      }
    }
  }

  // Publishes the packed values, owner-formatted readouts and metadata
  // (metadata is republished whenever a model picker changes).
  void publish(suite::peer::Client& peer, const Shared& shared) noexcept {
    const int eq = shared.eqModel();
    const int comp = shared.compModel();
    const int colour = shared.colourModel();
    if (!built_ || eq != eq_ || comp != comp_ || colour != colour_) {
      eq_ = eq;
      comp_ = comp;
      colour_ = colour;
      buildMap(shared);
      peer.publishMeta(meta_.data(), static_cast<uint32_t>(kSlots));
      built_ = true;
      for (int slot = 0; slot < kSlots; ++slot) {
        if (map_[static_cast<size_t>(slot)] < 0) peer.publish(slot, 0.0);
      }
    }
    for (int slot = 0; slot < kSlots; ++slot) {
      const int raw = map_[static_cast<size_t>(slot)];
      if (raw < 0) {
        peer.publishText(slot, "");
        continue;
      }
      const double value = shared.get(static_cast<uint32_t>(raw));
      peer.publish(slot, value);
      const std::string text =
          formatParamValue(shared, static_cast<uint32_t>(raw), value);
      peer.publishText(slot, text.c_str());
    }
  }

  // Raw Creative Channel parameter id shown in a packed slot, or -1.
  int rawParam(int slot) const noexcept {
    if (slot < 0 || slot >= kSlots) return -1;
    return map_[static_cast<size_t>(slot)];
  }

  int activeCount() const noexcept { return count_; }

  void reset() noexcept {
    built_ = false;
    eq_ = comp_ = colour_ = -1;
    count_ = 0;
    map_.fill(-1);
  }

private:
  void buildMap(const Shared& shared) noexcept {
    map_.fill(-1);
    for (auto& m : meta_) m = suite::peer::ParamMeta{};
    for (auto& m : meta_) m.flags = suite::peer::kMetaHidden;
    count_ = 0;
    const int eq = shared.eqModel();
    const int comp = shared.compModel();
    const int colour = shared.colourModel();
    for (uint32_t p = 0; p < P_COUNT && count_ < kSlots; ++p) {
      if (!paramAppliesToPicks(p, eq, comp, colour)) continue;
      const ParamSpec& sp = spec(p);
      if (sp.hidden) continue;
      const int slot = count_++;
      map_[static_cast<size_t>(slot)] = static_cast<int>(p);
      suite::peer::ParamMeta& m = meta_[static_cast<size_t>(slot)];
      std::snprintf(m.symbol, sizeof(m.symbol), "%s",
                    sp.symbol ? sp.symbol : "");
      std::snprintf(m.name, sizeof(m.name), "%s", sp.name ? sp.name : "");
      std::snprintf(m.group, sizeof(m.group), "%s",
                    sp.module ? sp.module : "");
      std::snprintf(m.unit, sizeof(m.unit), "%s", sp.unit ? sp.unit : "");
      m.min = static_cast<float>(sp.min);
      m.max = static_cast<float>(sp.max);
      m.def = static_cast<float>(sp.def);
      const bool toggle =
          sp.toggled ||
          (sp.stepped && sp.labels.count == 2 && p != P_COLOR_AMOUNT);
      uint32_t flags = 0;
      if (sp.stepped) flags |= suite::peer::kMetaStepped;
      if (toggle) flags |= suite::peer::kMetaToggle;
      m.flags = flags;
      const int lc = sp.labels.count;
      if (lc > 0 && lc <= suite::peer::kMaxLabels) {
        m.labelCount = static_cast<uint32_t>(lc);
        for (int k = 0; k < lc; ++k) {
          std::snprintf(m.label[k], suite::peer::kLabelBytes, "%s",
                        sp.labels.names[k] ? sp.labels.names[k] : "");
          m.labelValue[k] = static_cast<float>(sp.min + k);
        }
      }
    }
  }

  bool built_ = false;
  int eq_ = -1, comp_ = -1, colour_ = -1;
  int count_ = 0;
  std::array<int, kSlots> map_{};
  std::array<suite::peer::ParamMeta, kSlots> meta_{};
};

} // namespace ccs

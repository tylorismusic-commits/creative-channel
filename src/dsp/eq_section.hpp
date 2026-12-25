// Creative Channel Suite — EQ section
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Eight EQ models from EQ Suite.  One pinned eqs::Engine per model, each with
// its internal oversampler off (the strip's oversampler wraps the whole
// chain), so model changes crossfade over 10 ms and the parameter mapping is
// the same table EQ Suite itself uses.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>

#include "../../third_party/suite-pool/eq/dsp/engine.hpp"
#include "../params.hpp"

namespace ccs {

class EqSection {
public:
  static constexpr int kChunk = 1024;

  void prepare(float sampleRate) noexcept {
    rate_ = sampleRate > 0.0f ? sampleRate : 48000.0f;
    if (!engines_) {
      engines_ = std::make_unique<eqs::Engine[]>(8);
    }
    for (int i = 0; i < 8; ++i) {
      engines_[i].prepare(rate_, 0.0f);  // Off: strip oversampler is outside
    }
    fadeStep_ = 1.0f / std::max(1.0f, 0.010f * rate_);
    active_ = -1;
    prev_ = -1;
    fade_ = 1.0f;
  }

  void reset() noexcept {
    for (int i = 0; i < 8; ++i) {
      engines_[i].reset();
    }
    prev_ = -1;
    fade_ = 1.0f;
  }

  void setControls(const Shared& s) noexcept {
    s_ = &s;
    const int next = s.eqModel();
    if (active_ < 0) {
      active_ = next;
      prev_ = -1;
      fade_ = 1.0f;
    } else if (next != active_) {
      prev_ = active_;
      active_ = next;
      fade_ = 0.0f;
      engines_[next].reset();
    }
    for (int i = 0; i < 8; ++i) {
      engines_[i].setControls(makeEqControls(s, i));
    }
  }

  void process(float* left, float* right, int frames) noexcept {
    if (frames <= 0) {
      return;
    }
    for (int start = 0; start < frames; start += kChunk) {
      const int n = std::min(kChunk, frames - start);
      float* l = left + start;
      float* r = right + start;
      eqs::Meters m;
      if (prev_ < 0 || fade_ >= 0.9999f) {
        engines_[active_].process(l, r, n, m);
        continue;
      }
      std::memcpy(scratchL_.data(), l, sizeof(float) * static_cast<size_t>(n));
      std::memcpy(scratchR_.data(), r, sizeof(float) * static_cast<size_t>(n));
      eqs::Meters ma;
      eqs::Meters mp;
      engines_[active_].process(l, r, n, ma);
      engines_[prev_].process(scratchL_.data(), scratchR_.data(), n, mp);
      for (int i = 0; i < n; ++i) {
        const float f = fade_;
        fade_ = std::min(1.0f, fade_ + fadeStep_);
        l[i] = scratchL_[i] * (1.0f - f) + l[i] * f;
        r[i] = scratchR_[i] * (1.0f - f) + r[i] * f;
      }
      if (fade_ >= 1.0f) {
        prev_ = -1;
      }
    }
  }

private:
  static eqs::Controls makeEqControls(const Shared& s, int model) noexcept {
    eqs::Controls c;
    c.model = model;
    c.enabled = s.get(P_EQ_IN) > 0.5;
    c.output = 0.5f;
    c.mix = static_cast<float>(s.get(P_EQ_MIX));
    c.oversample = 0.0f;
    const auto v = [&s](int k) {
      return static_cast<float>(s.get(P_EQ_BASE + static_cast<uint32_t>(k)));
    };

    for (int i = 0; i < 10; ++i) {
      c.g560[i] = v(i);
    }
    c.pultecLowBoost = v(10);
    c.pultecLowCut = v(11);
    c.pultecLowFreq = v(12);
    c.pultecHighBoost = v(13);
    c.pultecHighCut = v(14);
    c.pultecHighFreq = v(15);
    c.pultecHighCutFreq = v(16);
    c.pultecBandwidth = v(17);

    c.sslLfFreq = v(18);
    c.sslLfGain = v(19);
    c.sslLfBell = v(20);
    c.sslLmfFreq = v(21);
    c.sslLmfGain = v(22);
    c.sslLmfQ = v(23);
    c.sslLmfDiv3 = v(24);
    c.sslHmfFreq = v(25);
    c.sslHmfGain = v(26);
    c.sslHmfQ = v(27);
    c.sslHmfMul3 = v(28);
    c.sslHfFreq = v(29);
    c.sslHfGain = v(30);
    c.sslHfBell = v(31);
    c.sslHpf = v(32);
    c.sslLpf = v(33);

    c.n1073Hpf = v(34);
    c.n1073LowFreq = v(35);
    c.n1073LowGain = v(36);
    c.n1073MidFreq = v(37);
    c.n1073MidGain = v(38);
    c.n1073HighGain = v(39);
    c.n1073Xfmr = v(40);
    c.n1073Drive = v(41);

    c.maagSub = v(42);
    c.maag40 = v(43);
    c.maag160 = v(44);
    c.maag650 = v(45);
    c.maag2500 = v(46);
    c.maagAirGain = v(47);
    c.maagAirFreq = v(48);

    c.n88rHpf = v(49);
    c.n88rLpf = v(50);
    c.n88rLfFreq = v(51);
    c.n88rLfGain = v(52);
    c.n88rLfShelf = v(53);
    c.n88rLfHiQ = v(54);
    c.n88rLmfFreq = v(55);
    c.n88rLmfGain = v(56);
    c.n88rLmfQ = v(57);
    c.n88rHmfFreq = v(58);
    c.n88rHmfGain = v(59);
    c.n88rHmfQ = v(60);
    c.n88rHfFreq = v(61);
    c.n88rHfGain = v(62);
    c.n88rHfShelf = v(63);
    c.n88rHfHiQ = v(64);

    c.api550aLfFreq = v(65);
    c.api550aLfGain = v(66);
    c.api550aLfShelf = v(67);
    c.api550aMfFreq = v(68);
    c.api550aMfGain = v(69);
    c.api550aHfFreq = v(70);
    c.api550aHfGain = v(71);
    c.api550aHfShelf = v(72);
    c.api550aBp = v(73);

    for (int b = 0; b < 4; ++b) {
      const int base = 74 + b * 5;
      c.mppMode[b] = v(base + 0);
      c.mppFreq[b] = v(base + 1);
      c.mppGain[b] = v(base + 2);
      c.mppShelf[b] = v(base + 3);
      c.mppBw[b] = v(base + 4);
    }
    c.mppHpf = v(94);
    c.mppLpf = v(95);
    return c;
  }

  const Shared* s_ = nullptr;
  float rate_ = 48000.0f;
  std::unique_ptr<eqs::Engine[]> engines_;
  int active_ = -1;
  int prev_ = -1;
  float fade_ = 1.0f;
  float fadeStep_ = 0.001f;
  std::array<float, kChunk> scratchL_{};
  std::array<float, kChunk> scratchR_{};
};

} // namespace ccs

// Creative Channel Suite — EQ section
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Ten EQ models: EQ Suite's eight (one pinned eqs::Engine per model), the
// Focus Channel equaliser and the Suite Channel 4K EQ.  Each model keeps its
// own instance and the section crossfades over 10 ms on a picker change.  The
// strip-wide oversampler is outside, so every model runs its internal
// oversampler off (eqs engines at factor 1, Focus EQ / 4K at mode 0).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>

#include "../../third_party/suite-pool/eq/dsp/engine.hpp"
#include "../../third_party/suite-pool/focus/focus_eq.hpp"
#include "../../third_party/suite-pool/suite-channel/dsp/eq4k.hpp"
#include "../params.hpp"

namespace ccs {

class EqSection {
public:
  static constexpr int kChunk = 1024;
  static constexpr int kEqSuiteModels = 8;
  static constexpr int kModelCount = 10;
  static constexpr int kFocusModel = 8;
  static constexpr int k4kModel = 9;

  void prepare(float sampleRate) noexcept {
    rate_ = sampleRate > 0.0f ? sampleRate : 48000.0f;
    if (!engines_) {
      engines_ = std::make_unique<eqs::Engine[]>(kEqSuiteModels);
    }
    for (int i = 0; i < kEqSuiteModels; ++i) {
      engines_[i].prepare(rate_, 0.0f);  // Off: strip oversampler is outside
    }
    focusEq_.prepare(rate_, 1024, 0);
    eq4k_.prepare(rate_, 1024, 0);
    fadeStep_ = 1.0f / std::max(1.0f, 0.010f * rate_);
    enableSmooth_.setTime(10.0f, rate_);
    mixSmooth_.setTime(10.0f, rate_);
    active_ = -1;
    prev_ = -1;
    fade_ = 1.0f;
    primed_ = false;
  }

  void reset() noexcept {
    for (int i = 0; i < kEqSuiteModels; ++i) {
      engines_[i].reset();
    }
    focusEq_.reset();
    eq4k_.reset();
    prev_ = -1;
    fade_ = 1.0f;
    primed_ = false;
  }

  void setControls(const Shared& s) noexcept {
    s_ = &s;
    const int next = std::clamp(s.eqModel(), 0, kModelCount - 1);
    if (active_ < 0) {
      active_ = next;
      prev_ = -1;
      fade_ = 1.0f;
    } else if (next != active_) {
      prev_ = active_;
      active_ = next;
      fade_ = 0.0f;
      resetModel(next);
    }
    for (int i = 0; i < kEqSuiteModels; ++i) {
      engines_[i].setControls(makeEqControls(s, i));
    }
    focusEq_.setControls(makeFocusEqControls(s));
    eq4k_.setControls(make4kControls(s));
    enableSmooth_.setTarget(s.get(P_EQ_IN) > 0.5 ? 1.0f : 0.0f);
    mixSmooth_.setTarget(static_cast<float>(s.get(P_EQ_MIX)));
    if (!primed_) {
      primed_ = true;
      enableSmooth_.snap();
      mixSmooth_.snap();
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
      if (prev_ < 0 || fade_ >= 0.9999f) {
        processModel(active_, l, r, n);
        continue;
      }
      std::memcpy(scratchL_.data(), l, sizeof(float) * static_cast<size_t>(n));
      std::memcpy(scratchR_.data(), r, sizeof(float) * static_cast<size_t>(n));
      processModel(active_, l, r, n);
      processModel(prev_, scratchL_.data(), scratchR_.data(), n);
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
  void resetModel(int model) noexcept {
    if (model < kEqSuiteModels) {
      engines_[model].reset();
    } else if (model == kFocusModel) {
      focusEq_.reset();
    } else {
      eq4k_.reset();
    }
  }

  void processModel(int model, float* l, float* r, int n) noexcept {
    if (model < kEqSuiteModels) {
      eqs::Meters m;
      engines_[model].process(l, r, n, m);
      return;
    }
    // Focus EQ and 4K EQ do not carry their own wet/dry bypass, so EQ IN and
    // EQ MIX are applied here with the same smoothing as the EQ Suite engine.
    std::memcpy(dryL_.data(), l, sizeof(float) * static_cast<size_t>(n));
    std::memcpy(dryR_.data(), r, sizeof(float) * static_cast<size_t>(n));
    if (model == kFocusModel) {
      focusEq_.processBlock(l, r, n);
    } else {
      eq4k_.processBlock(l, r, n);
    }
    for (int i = 0; i < n; ++i) {
      const float en = enableSmooth_.next();
      const float mix = mixSmooth_.next();
      const float wet = en * mix;
      l[i] = dryL_[i] + wet * (l[i] - dryL_[i]);
      r[i] = dryR_[i] + wet * (r[i] - dryR_[i]);
    }
  }

  static suite::Controls makeFocusEqControls(const Shared& s) noexcept {
    suite::Controls c;
    const auto v = [&s](uint32_t p) {
      return static_cast<float>(s.get(p));
    };
    c.eqType = static_cast<int>(std::lround(s.get(P_FEQ_TYPE)));
    c.allEq = s.get(P_FEQ_ALL) > 0.5;
    c.lfIn = s.get(P_FEQ_LF_IN) > 0.5;
    c.lfGain = v(P_FEQ_LF_GAIN);
    c.lfFreq = v(P_FEQ_LF_FREQ);
    c.lfBell = s.get(P_FEQ_LF_BELL) > 0.5;
    c.lmIn = s.get(P_FEQ_LM_IN) > 0.5;
    c.lmGain = v(P_FEQ_LM_GAIN);
    c.lmFreq = v(P_FEQ_LM_FREQ);
    c.lmQ = v(P_FEQ_LM_Q);
    c.lmX3 = s.get(P_FEQ_LM_X3) > 0.5;
    c.hmIn = s.get(P_FEQ_HM_IN) > 0.5;
    c.hmGain = v(P_FEQ_HM_GAIN);
    c.hmFreq = v(P_FEQ_HM_FREQ);
    c.hmQ = v(P_FEQ_HM_Q);
    c.hmX3 = s.get(P_FEQ_HM_X3) > 0.5;
    c.hfIn = s.get(P_FEQ_HF_IN) > 0.5;
    c.hfGain = v(P_FEQ_HF_GAIN);
    c.hfFreq = v(P_FEQ_HF_FREQ);
    c.hfBell = s.get(P_FEQ_HF_BELL) > 0.5;
    c.peakIn = s.get(P_FEQ_PEAK_IN) > 0.5;
    c.peakGain = v(P_FEQ_PEAK_GAIN);
    c.peakFreq = v(P_FEQ_PEAK_FREQ);
    c.peakX10 = s.get(P_FEQ_PEAK_X10) > 0.5;
    c.hpf = v(P_FEQ_HPF);
    c.lpf = v(P_FEQ_LPF);
    c.hpfX3 = s.get(P_FEQ_HPF_X3) > 0.5;
    c.lpfDiv3 = s.get(P_FEQ_LPF_DIV3) > 0.5;
    return c;
  }

  static sch::Controls make4kControls(const Shared& s) noexcept {
    sch::Controls c;
    const auto v = [&s](uint32_t p) {
      return static_cast<float>(s.get(p));
    };
    c.eqType = static_cast<int>(std::lround(s.get(P_4K_TYPE)));
    c.eqIn = s.get(P_EQ_IN) > 0.5;
    c.hpf = v(P_4K_HPF);
    c.lpf = v(P_4K_LPF);
    c.lfGain = v(P_RES_LF_GAIN);
    c.lfFreq = v(P_RES_LF_FREQ);
    c.lfBell = s.get(P_RES_LF_BELL) > 0.5;
    c.lmGain = v(P_RES_LM_GAIN);
    c.lmFreq = v(P_RES_LM_FREQ);
    c.lmQ = v(P_RES_LM_Q);
    c.hmGain = v(P_RES_HM_GAIN);
    c.hmFreq = v(P_RES_HM_FREQ);
    c.hmQ = v(P_RES_HM_Q);
    c.hfGain = v(P_RES_HF_GAIN);
    c.hfFreq = v(P_RES_HF_FREQ);
    c.hfBell = s.get(P_RES_HF_BELL) > 0.5;
    c.oversample = 0.0f;  // strip-wide oversampler is outside
    return c;
  }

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
  suite::FocusEq focusEq_;
  sch::Eq4k eq4k_;
  int active_ = -1;
  int prev_ = -1;
  float fade_ = 1.0f;
  float fadeStep_ = 0.001f;
  bool primed_ = false;
  hdsp::Smoothed enableSmooth_;
  hdsp::Smoothed mixSmooth_;
  std::array<float, kChunk> scratchL_{};
  std::array<float, kChunk> scratchR_{};
  std::array<float, kChunk> dryL_{};
  std::array<float, kChunk> dryR_{};
};

} // namespace ccs

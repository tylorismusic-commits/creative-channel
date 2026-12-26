// Creative Channel Suite — compressor section
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Eleven compressor models: Comp Suite's ten (one pinned comp::Engine per
// model so model changes crossfade without disturbing state) plus Suite
// Channel Focus's continuous VCA/FET compressor.  Comp Suite's own output
// limiter, true-peak stage and oversampler stay off: the strip owns output,
// limiting and oversampling.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>

#include <hdsp/hdsp.hpp>

#include <hdsp/modules/channel4comp.hpp>

#include "../../third_party/suite-pool/comp/engine.hpp"
#include "../../third_party/suite-pool/focus/controls.hpp"
#include "../params.hpp"
#include "focus_comp.hpp"

namespace ccs {

class CompSection {
public:
  static constexpr int kChunk = 1024;

  void prepare(float sampleRate) noexcept {
    rate_ = sampleRate > 0.0f ? sampleRate : 48000.0f;
    if (!engines_) {
      engines_ = std::make_unique<comp::Engine[]>(10);
    }
    for (int i = 0; i < 10; ++i) {
      engines_[i].prepare(rate_, 0.0f);  // Off: the strip oversampler is outside
    }
    focus_.prepare(rate_);
    channel4_.prepare(rate_);
    fadeStep_ = 1.0f / std::max(1.0f, 0.010f * rate_);
    active_ = -1;
    prev_ = -1;
    fade_ = 1.0f;
    grMax_ = 0.0f;
  }

  void reset() noexcept {
    for (int i = 0; i < 10; ++i) {
      engines_[i].reset();
    }
    focus_.reset();
    channel4_.reset();
    prev_ = -1;
    fade_ = 1.0f;
    grMax_ = 0.0f;
  }

  void setControls(const Shared& s) noexcept {
    s_ = &s;
    compIn_ = s.get(P_COMP_IN) > 0.5;
    const int next = s.compModel();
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
    for (int i = 0; i < 10; ++i) {
      engines_[i].setControls(makeSuiteControls(s, i));
    }
    focus_.setControls(makeFocusControls(s));
    channel4_.setControls(makeChannel4Controls(s));
  }

  // Processes one block.  scReady is true only when the host side-chain key
  // is patched and carrying signal.  Only Comp Suite models use it.
  void process(float* left, float* right, int frames, bool scReady,
               const float* scLeft, const float* scRight) noexcept {
    grMax_ = 0.0f;
    if (frames <= 0) {
      return;
    }
    for (int start = 0; start < frames; start += kChunk) {
      const int n = std::min(kChunk, frames - start);
      float* l = left + start;
      float* r = right + start;
      const float* sl = scReady && scLeft ? scLeft + start : nullptr;
      const float* sr = scReady && scRight ? scRight + start : nullptr;
      if (prev_ < 0 || fade_ >= 0.9999f) {
        processModel(active_, l, r, n, sl, sr);
        continue;
      }
      std::memcpy(scratchL_.data(), l, sizeof(float) * static_cast<size_t>(n));
      std::memcpy(scratchR_.data(), r, sizeof(float) * static_cast<size_t>(n));
      processModel(active_, l, r, n, sl, sr);
      processModel(prev_, scratchL_.data(), scratchR_.data(), n, sl, sr);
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

  float lastGrDb() const noexcept { return grMax_; }

private:
  static comp::Controls makeSuiteControls(const Shared& s, int model) noexcept {
    comp::Controls c;
    c.model = model;
    c.enabled = s.get(P_COMP_IN) > 0.5;
    c.input = static_cast<float>(s.get(P_COMP_INPUT));
    c.threshold = static_cast<float>(s.get(P_COMP_THRESHOLD));
    c.ratio = static_cast<float>(s.get(P_COMP_RATIO));
    c.attack = static_cast<float>(s.get(P_COMP_ATTACK));
    c.release = static_cast<float>(s.get(P_COMP_RELEASE));
    c.makeup = static_cast<float>(s.get(P_COMP_MAKEUP));
    c.output = static_cast<float>(s.get(P_COMP_OUTPUT));
    c.mix = static_cast<float>(s.get(P_COMP_MIX));
    c.sidechainHpf = static_cast<float>(s.get(P_COMP_SC_HPF));
    c.distortion = static_cast<float>(s.get(P_COMP_DISTORTION) / 3.0);
    c.limiterOn = false;
    c.limitThreshold = 0.5f;
    c.autoMakeup = s.get(P_COMP_AUTO) > 0.5;
    c.externalSidechain = s.get(P_COMP_SC_SOURCE) > 0.5;
    c.truePeak = false;
    c.link = static_cast<float>(s.get(P_COMP_VCA_LINK));
    c.vcaAutoRelease = s.get(P_COMP_VCA_AUTO) > 0.5;
    c.knee = static_cast<float>(s.get(P_COMP_KNEE));
    c.satDrive = static_cast<float>(s.get(P_COMP_SAT_DRIVE));
    c.attackMode = static_cast<float>(s.get(P_COMP_ATTACK_MODE));
    c.stereoMode = static_cast<float>(s.get(P_COMP_STEREO_MODE));
    c.beef = static_cast<float>(s.get(P_COMP_BEEF));
    c.air = static_cast<float>(s.get(P_COMP_AIR));
    c.drumType = static_cast<float>(s.get(P_COMP_DRUM_TYPE));
    c.easyMode = static_cast<float>(s.get(P_COMP_EASY_MODE));
    c.easyChar = static_cast<float>(s.get(P_COMP_EASY_CHAR));
    c.satType = static_cast<float>(s.get(P_COMP_SAT_TYPE));
    c.oversample = 0.0f;
    c.msMode = static_cast<int>(std::lround(s.get(P_COMP_MS_MODE)));
    return c;
  }

  static suite::Controls makeFocusControls(const Shared& s) noexcept {
    suite::Controls f;
    f.compType = static_cast<int>(std::lround(s.get(P_COMP_TYPE)));
    f.compIn = s.get(P_COMP_IN) > 0.5;
    f.compThreshold = static_cast<float>(s.get(P_COMP_THRESHOLD));
    f.compMakeup = static_cast<float>(s.get(P_COMP_MAKEUP));
    f.compFast = s.get(P_COMP_FAST) > 0.5;
    f.compAuto = s.get(P_COMP_AUTO) > 0.5;
    // Shared ratio is Comp Suite's 9-step ladder; Focus's continuous ratio is
    // logarithmic from 1.2 to 20.  Place the stepped ratio on that curve so
    // the typed value and the sound agree ("4:1" is 4:1 on both models).
    const int step = std::clamp(
        static_cast<int>(std::lround(s.get(P_COMP_RATIO))), 0, 8);
    static constexpr float kRatios[9] = {1.5f, 2.0f, 3.0f, 4.0f, 6.0f,
                                         8.0f, 12.0f, 20.0f, 20.0f};
    const float ratio = kRatios[step];
    f.compRatio = std::log(ratio / 1.2f) / std::log(20.0f / 1.2f);
    f.compAttack = static_cast<float>(s.get(P_COMP_ATTACK));
    f.compRelease = static_cast<float>(s.get(P_COMP_RELEASE));
    return f;
  }

  static hdsp::modules::Channel4CompControls makeChannel4Controls(
      const Shared& s) noexcept {
    hdsp::modules::Channel4CompControls c;
    c.ratio = static_cast<float>(s.get(P_C4C_RATIO));
    c.threshold = static_cast<float>(s.get(P_C4C_THRESHOLD));
    c.release = static_cast<float>(s.get(P_C4C_RELEASE));
    c.fastAttack = s.get(P_C4C_FAST) > 0.5;
    c.autoRelease = s.get(P_C4C_REL) > 0.5;
    c.enabled = s.get(P_COMP_IN) > 0.5;
    c.makeup = 0.5f;  // no make-up on the console channel compressor
    return c;
  }

  void resetModel(int model) noexcept {
    if (model >= 11) {
      channel4_.reset();
    } else if (model == 10) {
      focus_.reset();
    } else if (engines_ && model >= 0) {
      engines_[model].reset();
    }
  }

  void processModel(int model, float* l, float* r, int n, const float* scL,
                    const float* scR) noexcept {
    if (model >= 11) {
      // Channel 4 Comp: console channel VCA compressor (no sidechain, no
      // make-up; COMP IN bypass is handled inside the module).
      float gr = 0.0f;
      for (int i = 0; i < n; ++i) {
        gr = std::max(gr, channel4_.process(l[i], r[i]));
      }
      grMax_ = std::max(grMax_, gr);
      return;
    }
    if (model >= 10) {
      if (!compIn_) {
        return;
      }
      float gr = 0.0f;
      for (int i = 0; i < n; ++i) {
        gr = std::max(gr, focus_.process(l[i], r[i]));
      }
      grMax_ = std::max(grMax_, gr);
      return;
    }
    comp::Meters m;
    engines_[model].process(l, r, n, m, scL, scR);
    grMax_ = std::max(grMax_, m.grDb);
  }

  const Shared* s_ = nullptr;
  float rate_ = 48000.0f;
  bool compIn_ = true;
  std::unique_ptr<comp::Engine[]> engines_;
  FocusComp focus_;
  hdsp::modules::Channel4Comp channel4_;
  int active_ = -1;
  int prev_ = -1;
  float fade_ = 1.0f;
  float fadeStep_ = 0.001f;
  float grMax_ = 0.0f;
  std::array<float, kChunk> scratchL_{};
  std::array<float, kChunk> scratchR_{};
};

} // namespace ccs

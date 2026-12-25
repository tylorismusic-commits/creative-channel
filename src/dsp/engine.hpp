// Creative Channel Suite — engine.hpp
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Input/polarity → Colour (picked) → Gate → Comp (picked) → De-esser → THD →
// strip HPF/LPF → EQ (picked) → Output → safety limiter.
// DYN POST moves gate + comp + de-esser + THD after the EQ block.  A single
// Off/2x/4x oversampler wraps the whole chain so latency is one number no
// matter which models are picked.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

#include <hdsp/hdsp.hpp>

#include "../../third_party/suite-pool/focus/controls.hpp"
#include "../../third_party/suite-pool/focus/deesser.hpp"
#include "../../third_party/suite-pool/focus/gate.hpp"
#include "../params.hpp"
#include "colour_section.hpp"
#include "comp_section.hpp"
#include "eq_section.hpp"

namespace ccs {

struct Meters {
  float compGrDb = 0.0f;
  float gateGrDb = 0.0f;
  float deessGrDb = 0.0f;
  float inPeakLDb = -120.0f;
  float inPeakRDb = -120.0f;
  float outPeakLDb = -120.0f;
  float outPeakRDb = -120.0f;
  float inPeakDb = -120.0f;
  float outPeakDb = -120.0f;
  float scPeakDb = -120.0f;
  bool scActive = false;
};

class Engine {
public:
  static constexpr int kInternalChunk = 1024;

  static int factorForMode(float mode) noexcept {
    const int m = std::clamp(static_cast<int>(mode + 0.5f), 0, 2);
    return m == 0 ? 1 : (m == 1 ? 2 : 4);
  }

  void prepare(float sampleRate, float oversampleMode = -1.0f) noexcept {
    baseRate_ = sampleRate > 0.0f ? sampleRate : 48000.0f;
    if (oversampleMode >= 0.0f) {
      controls_.oversample = oversampleMode;
    }
    configureRate(factorForMode(controls_.oversample));
    primed_ = false;
    if (source_) {
      applyControls();
    }
  }

  // CLAP defers oversampling changes until the host reactivates the plugin.
  void setDeferOversample(bool defer) noexcept { deferOversample_ = defer; }

  void setControls(const Shared& s) noexcept {
    source_ = &s;
    Controls c;
    c.enabled = s.get(P_ENABLED) > 0.5;
    c.input = static_cast<float>(s.get(P_INPUT));
    c.polarity = s.get(P_POLARITY) > 0.5;
    c.colourIn = s.get(P_COLOUR_IN) > 0.5;
    c.hpf = static_cast<float>(s.get(P_HPF));
    c.lpf = static_cast<float>(s.get(P_LPF));
    c.eqIn = s.get(P_EQ_IN) > 0.5;
    c.eqMix = static_cast<float>(s.get(P_EQ_MIX));
    c.compIn = s.get(P_COMP_IN) > 0.5;
    c.gateIn = s.get(P_GATE_IN) > 0.5;
    c.gateThreshold = static_cast<float>(s.get(P_GATE_THRESHOLD));
    c.gateRange = static_cast<float>(s.get(P_GATE_RANGE));
    c.gateRelease = static_cast<float>(s.get(P_GATE_RELEASE));
    c.gateHold = static_cast<float>(s.get(P_GATE_HOLD));
    c.gateFast = s.get(P_GATE_FAST) > 0.5;
    c.gateMode = static_cast<int>(std::lround(s.get(P_GATE_MODE)));
    c.dynPost = s.get(P_DYN_POST) > 0.5;
    c.output = static_cast<float>(s.get(P_OUTPUT));
    c.oversample = static_cast<float>(s.get(P_OVERSAMPLE));
    c.limiterOn = s.get(P_LIMITER_ON) > 0.5;
    c.deessIn = s.get(P_DEESS_IN) > 0.5;
    c.deessSens = static_cast<float>(s.get(P_DEESS_SENS));
    c.deessMix = static_cast<float>(s.get(P_DEESS_MIX));
    c.deessFreq = static_cast<float>(s.get(P_DEESS_FREQ));
    c.deessListen = s.get(P_DEESS_LISTEN) > 0.5;
    c.thd = s.get(P_THD) > 0.5;
    controls_ = c;

    const int requested = factorForMode(c.oversample);
    if (!deferOversample_ && requested != factor_) {
      configureRate(requested);
      primed_ = false;
    }
    applyControls();
  }

  int latencySamples() const noexcept { return os_.latencySamples(); }

  void resetSidechainLatch() noexcept { sidechainSeen_ = false; }

  void reset() noexcept {
    colour_.reset();
    comp_.reset();
    eq_.reset();
    gate_.reset();
    deesser_.reset();
    thdShaper_[0].reset();
    thdShaper_[1].reset();
    hpf_[0].reset();
    hpf_[1].reset();
    lpf_[0].reset();
    lpf_[1].reset();
    os_.reset();
    scOs_.reset();
    sidechainSeen_ = false;
    primed_ = false;
    if (source_) {
      applyControls();
      primed_ = false;
      applyControls();
    }
  }

  void process(float* left, float* right, int frames, Meters& meters,
               const float* scLeft = nullptr,
               const float* scRight = nullptr) noexcept {
    meters = Meters{};
    Stats st;
    if (frames <= 0) {
      finishMeters(meters, st, false);
      return;
    }
    // A host may hand over a silent buffer for an unpatched side-chain key.
    // Treat the key as connected only after it carries signal somewhere, as
    // Suite Channel and Focus do.
    if (scLeft && scRight && !sidechainSeen_) {
      for (int i = 0; i < frames; ++i) {
        if (std::fabs(scLeft[i]) > 1.0e-6f ||
            std::fabs(scRight[i]) > 1.0e-6f) {
          sidechainSeen_ = true;
          break;
        }
      }
    }
    const bool scReady = scLeft && scRight && sidechainSeen_;

    const int block = hdsp::Oversampler::kMaxBaseFrames;
    for (int start = 0; start < frames; start += block) {
      const int n = std::min(block, frames - start);
      float* l = left + start;
      float* r = right + start;
      for (int i = 0; i < n; ++i) {
        dryL_[i] = l[i];
        dryR_[i] = r[i];
      }
      const float* sl = scReady ? scLeft + start : nullptr;
      const float* sr = scReady ? scRight + start : nullptr;
      if (factor_ == 1) {
        processInternal(l, r, n, sl, sr, scReady, st);
      } else {
        os_.up(l, r, n, osL_.data(), osR_.data());
        if (scReady) {
          scOs_.up(sl, sr, n, osScL_.data(), osScR_.data());
        }
        processInternal(osL_.data(), osR_.data(), n * factor_,
                        scReady ? osScL_.data() : nullptr,
                        scReady ? osScR_.data() : nullptr, scReady, st);
        os_.down(osL_.data(), osR_.data(), n, l, r);
      }
      // Base-rate output stage: fader, safety ceiling, click-free PWR bypass.
      for (int i = 0; i < n; ++i) {
        const float outGain = outputSmooth_.next();
        const float en = enableSmooth_.next();
        float yl = l[i] * outGain;
        float yr = r[i] * outGain;
        if (controls_.limiterOn) {
          yl = safetyClip(yl);
          yr = safetyClip(yr);
        }
        const float yyl = dryL_[i] + en * (yl - dryL_[i]);
        const float yyr = dryR_[i] + en * (yr - dryR_[i]);
        l[i] = std::isfinite(yyl) ? yyl : 0.0f;
        r[i] = std::isfinite(yyr) ? yyr : 0.0f;
        st.outPeakL = std::max(st.outPeakL, std::fabs(l[i]));
        st.outPeakR = std::max(st.outPeakR, std::fabs(r[i]));
      }
    }
    finishMeters(meters, st, scReady);
    if (sidechainSeen_) {
      meters.scPeakDb = -120.0f;
      if (scLeft && scRight) {
        float peak = 0.0f;
        for (int i = 0; i < frames; ++i) {
          peak = std::max(peak, std::max(std::fabs(scLeft[i]),
                                         std::fabs(scRight[i])));
        }
        meters.scPeakDb = hdsp::gainToDb(peak);
      }
    }
  }

private:
  struct Stats {
    float compGr = 0.0f;
    float gateGr = 0.0f;
    float deessGr = 0.0f;
    float inPeakL = 0.0f;
    float inPeakR = 0.0f;
    float outPeakL = 0.0f;
    float outPeakR = 0.0f;
  };

  struct Controls {
    bool enabled = true;
    float input = 0.5f;
    bool polarity = false;
    bool colourIn = true;
    float hpf = 0.0f;
    float lpf = 0.0f;
    bool eqIn = true;
    float eqMix = 1.0f;
    bool compIn = true;
    bool gateIn = false;
    float gateThreshold = 0.25f;
    float gateRange = 0.6f;
    float gateRelease = 0.5f;
    float gateHold = 0.0f;
    bool gateFast = false;
    int gateMode = 1;
    bool dynPost = false;
    float output = 0.75f;
    float oversample = 2.0f;
    bool limiterOn = true;
    bool deessIn = false;
    float deessSens = 0.45f;
    float deessMix = 0.5f;
    float deessFreq = 0.55f;
    bool deessListen = false;
    bool thd = false;
  };

  static float safetyClip(float x) noexcept {
    constexpr float kCeiling = 0.9772372f;  // -0.2 dBFS
    const float a = std::fabs(x);
    if (a <= kCeiling) {
      return x;
    }
    return std::copysign(kCeiling * std::tanh(a / kCeiling), x);
  }

  void configureRate(int factor) noexcept {
    factor_ = std::max(1, factor);
    rate_ = baseRate_ * static_cast<float>(factor_);
    os_.prepare(factor_);
    scOs_.prepare(factor_);
    colour_.prepare(rate_);
    comp_.prepare(rate_);
    eq_.prepare(rate_);
    gate_.prepare(rate_);
    deesser_.prepare(rate_);
    for (int ch = 0; ch < 2; ++ch) {
      thdShaper_[ch].reset();
      hpf_[ch].reset();
      lpf_[ch].reset();
    }
    inputSmooth_.setTime(15.0f, rate_);
    outputSmooth_.setTime(15.0f, baseRate_);
    enableSmooth_.setTime(10.0f, baseRate_);
    sidechainSeen_ = false;
  }

  void applyControls() noexcept {
    if (!source_) {
      return;
    }
    gate_.setControls(focusControls());
    deesser_.setControls(focusControls());
    colour_.setControls(*source_, controls_.colourIn);
    comp_.setControls(*source_);
    eq_.setControls(*source_);

    if (controls_.hpf > 0.001f) {
      const float hz = suite::hpfHz(controls_.hpf);
      hpf_[0].highPass(hz, 0.7071f, rate_);
      hpf_[1].highPass(hz, 0.7071f, rate_);
      hpfOn_ = true;
    } else {
      hpfOn_ = false;
    }
    if (controls_.lpf > 0.001f) {
      const float hz = suite::lpfHz(controls_.lpf);
      lpf_[0].lowPass(hz, 0.7071f, rate_);
      lpf_[1].lowPass(hz, 0.7071f, rate_);
      lpfOn_ = true;
    } else {
      lpfOn_ = false;
    }

    inputSmooth_.setTarget(hdsp::dbToGain(suite::inputGainDb(controls_.input)));
    outputSmooth_.setTarget(suite::outputGainLinear(controls_.output));
    enableSmooth_.setTarget(controls_.enabled ? 1.0f : 0.0f);
    if (!primed_) {
      primed_ = true;
      inputSmooth_.snap();
      outputSmooth_.snap();
      enableSmooth_.snap();
    }
  }

  suite::Controls focusControls() const noexcept {
    suite::Controls c;
    c.enabled = controls_.enabled;
    c.input = controls_.input;
    c.polarity = controls_.polarity;
    c.hpf = controls_.hpf;
    c.lpf = controls_.lpf;
    c.eqIn = controls_.eqIn;
    c.compIn = controls_.compIn;
    c.gateIn = controls_.gateIn;
    c.gateThreshold = controls_.gateThreshold;
    c.gateRange = controls_.gateRange;
    c.gateRelease = controls_.gateRelease;
    c.gateHold = controls_.gateHold;
    c.gateFast = controls_.gateFast;
    c.gateMode = controls_.gateMode;
    c.dynPost = controls_.dynPost;
    c.output = controls_.output;
    c.oversample = controls_.oversample;
    c.limiterOn = controls_.limiterOn;
    c.deessIn = controls_.deessIn;
    c.deessSens = controls_.deessSens;
    c.deessMix = controls_.deessMix;
    c.deessFreq = controls_.deessFreq;
    c.deessListen = controls_.deessListen;
    c.thd = controls_.thd;
    return c;
  }

  void processInternal(float* left, float* right, int frames, const float* scL,
                       const float* scR, bool scReady, Stats& st) noexcept {
    for (int start = 0; start < frames; start += kInternalChunk) {
      const int n = std::min(kInternalChunk, frames - start);
      float* l = left + start;
      float* r = right + start;
      const float* sl = scL ? scL + start : nullptr;
      const float* sr = scR ? scR + start : nullptr;

      for (int i = 0; i < n; ++i) {
        float xl = l[i];
        float xr = r[i];
        if (controls_.polarity) {
          xl = -xl;
          xr = -xr;
        }
        const float g = inputSmooth_.next();
        xl *= g;
        xr *= g;
        st.inPeakL = std::max(st.inPeakL, std::fabs(xl));
        st.inPeakR = std::max(st.inPeakR, std::fabs(xr));
        l[i] = xl;
        r[i] = xr;
      }

      colour_.process(l, r, n);

      if (!controls_.dynPost) {
        processDynamics(l, r, n, sl, sr, scReady, st);
      }

      if (hpfOn_ || lpfOn_) {
        for (int i = 0; i < n; ++i) {
          if (hpfOn_) {
            l[i] = hpf_[0].process(l[i]);
            r[i] = hpf_[1].process(r[i]);
          }
          if (lpfOn_) {
            l[i] = lpf_[0].process(l[i]);
            r[i] = lpf_[1].process(r[i]);
          }
        }
      }

      eq_.process(l, r, n);

      if (controls_.dynPost) {
        processDynamics(l, r, n, sl, sr, scReady, st);
      }
    }
  }

  void processDynamics(float* l, float* r, int n, const float* scL,
                       const float* scR, bool scReady, Stats& st) noexcept {
    if (controls_.gateIn) {
      for (int i = 0; i < n; ++i) {
        const float gr =
            gate_.process(l[i], r[i], scL ? scL[i] : 0.0f,
                          scR ? scR[i] : 0.0f, scReady);
        st.gateGr = std::max(st.gateGr, gr);
      }
    }
    comp_.process(l, r, n, scReady, scReady ? scL : nullptr,
                  scReady ? scR : nullptr);
    st.compGr = std::max(st.compGr, comp_.lastGrDb());
    if (controls_.deessIn) {
      for (int i = 0; i < n; ++i) {
        const float gr = deesser_.process(l[i], r[i]);
        st.deessGr = std::max(st.deessGr, gr);
      }
    }
    if (controls_.thd) {
      for (int i = 0; i < n; ++i) {
        l[i] = thdShaper_[0].process(l[i], 1.8f, 0.12f) * 0.94f;
        r[i] = thdShaper_[1].process(r[i], 1.8f, 0.12f) * 0.94f;
      }
    }
  }

  void finishMeters(Meters& meters, const Stats& st, bool scReady) noexcept {
    meters.compGrDb = st.compGr;
    meters.gateGrDb = st.gateGr;
    meters.deessGrDb = st.deessGr;
    meters.inPeakLDb = hdsp::gainToDb(st.inPeakL);
    meters.inPeakRDb = hdsp::gainToDb(st.inPeakR);
    meters.outPeakLDb = hdsp::gainToDb(st.outPeakL);
    meters.outPeakRDb = hdsp::gainToDb(st.outPeakR);
    meters.inPeakDb = std::max(meters.inPeakLDb, meters.inPeakRDb);
    meters.outPeakDb = std::max(meters.outPeakLDb, meters.outPeakRDb);
    meters.scActive = scReady;
  }

  const Shared* source_ = nullptr;
  Controls controls_;
  float baseRate_ = 48000.0f;
  float rate_ = 48000.0f;
  int factor_ = 1;
  bool deferOversample_ = false;
  bool primed_ = false;
  bool sidechainSeen_ = false;
  bool hpfOn_ = false;
  bool lpfOn_ = false;

  hdsp::Oversampler os_;
  hdsp::Oversampler scOs_;
  ColourSection colour_;
  CompSection comp_;
  EqSection eq_;
  suite::GateExpander gate_;
  suite::DeEsser deesser_;
  hdsp::Biquad hpf_[2];
  hdsp::Biquad lpf_[2];
  hdsp::AsymShaper thdShaper_[2];
  hdsp::Smoothed inputSmooth_;
  hdsp::Smoothed outputSmooth_;
  hdsp::Smoothed enableSmooth_;

  std::array<float, 1024> dryL_{};
  std::array<float, 1024> dryR_{};
  std::array<float, 1024 * 4> osL_{};
  std::array<float, 1024 * 4> osR_{};
  std::array<float, 1024 * 4> osScL_{};
  std::array<float, 1024 * 4> osScR_{};
};

} // namespace ccs

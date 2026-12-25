// Creative Channel Suite — Focus compressor model
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The eleventh compressor pick: Suite Channel Focus's continuous-threshold
// VCA / FET compressor.  Wraps the vendored Focus BusVca and FetLimiter and
// reproduces the compressor part of Focus's dynamics path (voicing crossfade,
// automatic make-up).  Focus's gate, de-esser and THD are separate fixed
// stages in Creative Channel, not part of this model.
#pragma once

#include <algorithm>
#include <cmath>

#include <hdsp/hdsp.hpp>

#include "../../third_party/suite-pool/focus/comp_fet.hpp"
#include "../../third_party/suite-pool/focus/comp_vca.hpp"
#include "../../third_party/suite-pool/focus/controls.hpp"

namespace ccs {

class FocusComp {
public:
  void prepare(float sampleRate) noexcept {
    rate_ = sampleRate > 0.0f ? sampleRate : 48000.0f;
    vca_.prepare(rate_);
    fet_.prepare(rate_);
    autoCoeff_ = hdsp::timeCoeff(2000.0f, rate_);
    typeFadeStep_ = 1.0f / (0.02f * rate_);
    primed_ = false;
    controls_ = suite::Controls{};
    reset();
  }

  void setControls(const suite::Controls& c) noexcept {
    if (!primed_) {
      // Start directly in the requested voicing; only later voicing changes
      // crossfade.
      primed_ = true;
      controls_ = c;
      typeFrom_ = c.compType;
      typeTarget_ = c.compType;
      typeFade_ = 1.0f;
    } else if (c.compType != controls_.compType) {
      typeFrom_ = controls_.compType;
      typeTarget_ = c.compType;
      typeFade_ = 0.0f;
      if (typeTarget_ == static_cast<int>(suite::CompType::Vca)) {
        vca_.reset();
      } else {
        fet_.reset();
      }
    }
    controls_ = c;
    vca_.setControls(c);
    fet_.setControls(c);
  }

  // Processes one stereo frame in place.  Returns gain reduction in dB.
  float process(float& left, float& right) noexcept {
    float gr = 0.0f;
    if (typeFade_ >= 0.9999f) {
      gr = typeTarget_ == static_cast<int>(suite::CompType::Vca)
               ? vca_.process(left, right)
               : fet_.process(left, right);
    } else {
      float aL = left;
      float aR = right;
      float bL = left;
      float bR = right;
      const float grA = vca_.process(aL, aR);
      const float grB = fet_.process(bL, bR);
      const float f = typeFade_;
      if (typeFrom_ == static_cast<int>(suite::CompType::Vca)) {
        left = aL * (1.0f - f) + bL * f;
        right = aR * (1.0f - f) + bR * f;
        gr = grA * (1.0f - f) + grB * f;
      } else {
        left = bL * (1.0f - f) + aL * f;
        right = bR * (1.0f - f) + aR * f;
        gr = grB * (1.0f - f) + grA * f;
      }
      typeFade_ = std::min(1.0f, typeFade_ + typeFadeStep_);
    }

    if (controls_.compAuto) {
      autoGr_ += (gr - autoGr_) * (1.0f - autoCoeff_);
      const float make = hdsp::dbToGain(std::min(autoGr_, 18.0f));
      left *= make;
      right *= make;
    }
    return gr;
  }

  void reset() noexcept {
    vca_.reset();
    fet_.reset();
    autoGr_ = 0.0f;
    typeFrom_ = controls_.compType;
    typeTarget_ = controls_.compType;
    typeFade_ = 1.0f;
    primed_ = false;
  }

private:
  float rate_ = 48000.0f;
  suite::Controls controls_;
  suite::BusVca vca_;
  suite::FetLimiter fet_;
  float autoGr_ = 0.0f;
  float autoCoeff_ = 0.0f;
  bool primed_ = false;
  int typeFrom_ = 0;
  int typeTarget_ = 0;
  float typeFade_ = 1.0f;
  float typeFadeStep_ = 0.001f;
};

} // namespace ccs

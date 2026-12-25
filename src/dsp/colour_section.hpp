// Creative Channel Suite — colour section
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Sixteen colour models: Patina's five (Patina's own single-band engine) and
// the eleven Suite Rack COLOUR modules from hearth-dsp.  One instance per
// model so model changes can crossfade over 10 ms without disturbing either
// model's state.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>

#include <hdsp/hdsp.hpp>
#include <hdsp/modules/ac1.hpp>
#include <hdsp/modules/bloom.hpp>
#include <hdsp/modules/colour.hpp>
#include <hdsp/modules/crush.hpp>
#include <hdsp/modules/datube.hpp>
#include <hdsp/modules/density.hpp>
#include <hdsp/modules/du_tape.hpp>
#include <hdsp/modules/ember.hpp>
#include <hdsp/modules/fattener.hpp>
#include <hdsp/modules/reel.hpp>
#include <hdsp/modules/tapehead.hpp>
#include <hdsp/modules/tubedriver.hpp>

#include "../../third_party/suite-pool/patina/dsp/saturation.hpp"
#include "../params.hpp"
#include "pool.hpp"

namespace ccs {

class ColourSection {
public:
  static constexpr int kChunk = 1024;

  void prepare(float sampleRate) noexcept {
    rate_ = sampleRate > 0.0f ? sampleRate : 48000.0f;
    for (auto& p : patina_) {
      p.prepare(rate_, 0.0f);  // strip-wide oversampler lives in Engine
    }
    reel_.prepare(rate_);
    ember_.prepare(rate_);
    duTape_.prepare(rate_);
    tapeHead_.prepare(rate_);
    tubeDriver_.prepare(rate_);
    daTube_.prepare(rate_);
    fattener_.prepare(rate_);
    ac1_.prepare(rate_);
    bloom_.prepare(rate_);
    density_.prepare(rate_);
    crush_.prepare(rate_);
    fadeStep_ = 1.0f / std::max(1.0f, 0.010f * rate_);
    active_ = -1;
    prev_ = -1;
    fade_ = 1.0f;
  }

  void reset() noexcept {
    for (auto& p : patina_) {
      p.reset();
    }
    reel_.reset();
    ember_.reset();
    duTape_.reset();
    tapeHead_.reset();
    tubeDriver_.reset();
    daTube_.reset();
    fattener_.reset();
    ac1_.reset();
    bloom_.reset();
    density_.reset();
    crush_.reset();
  }

  // `enabled` is the Colour In bypass from the strip.
  void setControls(const Shared& s, bool enabled) noexcept {
    s_ = &s;
    enabled_ = enabled;
    const int next = s.colourModel();
    if (active_ < 0) {
      active_ = next;
      prev_ = -1;
      fade_ = 1.0f;
    } else if (next != active_) {
      prev_ = active_;
      active_ = next;
      fade_ = 0.0f;
      resetModel(active_);
    }
    updateActive();
  }

  void process(float* left, float* right, int frames) noexcept {
    if (!enabled_ || frames <= 0) {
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
    if (model < 5) {
      patina_[model].reset();
      return;
    }
    switch (static_cast<ColourModel>(model)) {
      case ColourModel::Reel: reel_.reset(); break;
      case ColourModel::Ember: ember_.reset(); break;
      case ColourModel::DuTape: duTape_.reset(); break;
      case ColourModel::TapeHead: tapeHead_.reset(); break;
      case ColourModel::TubeDriver: tubeDriver_.reset(); break;
      case ColourModel::DaTube: daTube_.reset(); break;
      case ColourModel::Fattener: fattener_.reset(); break;
      case ColourModel::AC1: ac1_.reset(); break;
      case ColourModel::Bloom: bloom_.reset(); break;
      case ColourModel::Density: density_.reset(); break;
      case ColourModel::Crush: crush_.reset(); break;
      default: break;
    }
  }

  // Updates every model's controls from the shared parameters.  The shared
  // blocks are small and this runs only when a host parameter arrives.
  void updateActive() noexcept {
    const float amount = static_cast<float>(s_->get(P_COLOR_AMOUNT));
    // Patina: one engine per model, single band.
    for (int m = 0; m < 5; ++m) {
      patina::Controls c;
      c.enabled = true;
      c.multiband = false;
      c.bandCount = 4;
      c.soloBand = -1;
      c.output = 0.5f;
      c.oversample = 0.0f;
      c.autoGain = s_->get(P_COL_PAT_AUTOGAIN) > 0.5;
      c.bands[0].model = m;
      c.bands[0].enabled = true;
      c.bands[0].input = 0.5f;
      c.bands[0].drive = amount;
      c.bands[0].character = static_cast<float>(s_->get(P_COL_PAT_CHARACTER));
      c.bands[0].tone = static_cast<float>(s_->get(P_COL_PAT_TONE));
      c.bands[0].mix = static_cast<float>(s_->get(P_COL_PAT_MIX));
      c.bands[0].level = 0.5f;
      patina_[m].setControls(c);
    }

    hdsp::modules::ReelControls reel;
    reel.type = static_cast<int>(std::lround(amount));
    reel.drive = static_cast<float>(s_->get(P_COL_REEL_DRIVE));
    reel.wow = static_cast<float>(s_->get(P_COL_REEL_WOW));
    reel.mix = static_cast<float>(s_->get(P_COL_REEL_MIX));
    reel_.setControls(reel);

    hdsp::modules::EmberControls ember;
    ember.amount = amount;
    ember.tone = static_cast<float>(s_->get(P_COL_EMBER_TONE));
    ember.mix = static_cast<float>(s_->get(P_COL_EMBER_MIX));
    ember_.setControls(ember);

    hdsp::modules::DuTapeControls du;
    du.input = amount;
    du.output = static_cast<float>(s_->get(P_COL_DUTAPE_OUTPUT));
    du.machine = static_cast<int>(std::lround(s_->get(P_COL_DUTAPE_MACHINE)));
    du.speed = static_cast<int>(std::lround(s_->get(P_COL_DUTAPE_SPEED)));
    du.noiseReduction = static_cast<int>(std::lround(s_->get(P_COL_DUTAPE_NR)));
    du.dithering = s_->get(P_COL_DUTAPE_DITHER) > 0.5;
    duTape_.setControls(du);

    hdsp::modules::TapeHeadControls th;
    th.drive = amount;
    th.trim = static_cast<float>(s_->get(P_COL_TAPEHEAD_TRIM));
    th.color = static_cast<int>(std::lround(s_->get(P_COL_TAPEHEAD_COLOR)));
    th.clip = s_->get(P_COL_TAPEHEAD_CLIP) > 0.5;
    tapeHead_.setControls(th);

    hdsp::modules::TubeDriverControls td;
    td.input = amount;
    td.drive = static_cast<float>(s_->get(P_COL_TUBEDRIVER_DRIVE));
    td.bias = static_cast<float>(s_->get(P_COL_TUBEDRIVER_BIAS));
    td.boost = s_->get(P_COL_TUBEDRIVER_BOOST) > 0.5;
    td.output = static_cast<float>(s_->get(P_COL_TUBEDRIVER_OUTPUT));
    tubeDriver_.setControls(td);

    hdsp::modules::DaTubeControls dt;
    dt.drive = amount;
    dt.balance = static_cast<float>(s_->get(P_COL_DATUBE_BALANCE));
    dt.output = static_cast<float>(s_->get(P_COL_DATUBE_OUTPUT));
    dt.bitReduction = s_->get(P_COL_DATUBE_BITS) > 0.5;
    dt.foldBack = s_->get(P_COL_DATUBE_FOLD) > 0.5;
    daTube_.setControls(dt);

    hdsp::modules::FattenerControls fa;
    fa.fattness = amount;
    fa.color = static_cast<float>(s_->get(P_COL_FATTENER_COLOR));
    fa.gain = static_cast<float>(s_->get(P_COL_FATTENER_GAIN));
    fattener_.setControls(fa);

    hdsp::modules::AC1Controls ac;
    ac.input = amount;
    ac.output = static_cast<float>(s_->get(P_COL_AC1_OUTPUT));
    ac.drive = static_cast<float>(s_->get(P_COL_AC1_DRIVE));
    ac.comp = static_cast<float>(s_->get(P_COL_AC1_COMP));
    ac.attack = static_cast<float>(s_->get(P_COL_AC1_ATTACK));
    ac.release = static_cast<float>(s_->get(P_COL_AC1_RELEASE));
    ac.mode = static_cast<int>(std::lround(s_->get(P_COL_AC1_MODE)));
    ac1_.setControls(ac);

    hdsp::modules::BloomControls bl;
    bl.input = amount;
    bl.effect = static_cast<float>(s_->get(P_COL_BLOOM_EFFECT));
    bl.curve = static_cast<float>(s_->get(P_COL_BLOOM_CURVE));
    bl.output = static_cast<float>(s_->get(P_COL_BLOOM_OUTPUT));
    bl.bandSplit = s_->get(P_COL_BLOOM_SPLIT) > 0.5;
    bl.clip = s_->get(P_COL_BLOOM_CLIP) > 0.5;
    bloom_.setControls(bl);

    hdsp::modules::DensityControls de;
    de.input = amount;
    de.effect = static_cast<float>(s_->get(P_COL_DENSITY_EFFECT));
    de.output = static_cast<float>(s_->get(P_COL_DENSITY_OUTPUT));
    density_.setControls(de);

    hdsp::modules::CrushControls cr;
    cr.bits = amount;
    cr.rate = static_cast<float>(s_->get(P_COL_CRUSH_RATE));
    cr.tone = static_cast<float>(s_->get(P_COL_CRUSH_TONE));
    cr.mix = static_cast<float>(s_->get(P_COL_CRUSH_MIX));
    crush_.setControls(cr);
  }

  void processModel(int model, float* l, float* r, int n) noexcept {
    if (model < 5) {
      patina::Meters m;
      patina_[model].process(l, r, n, m);
      return;
    }
    switch (static_cast<ColourModel>(model)) {
      case ColourModel::Reel:
        for (int i = 0; i < n; ++i) reel_.process(l[i], r[i]);
        break;
      case ColourModel::Ember:
        for (int i = 0; i < n; ++i) ember_.process(l[i], r[i]);
        break;
      case ColourModel::DuTape:
        for (int i = 0; i < n; ++i) duTape_.process(l[i], r[i]);
        break;
      case ColourModel::TapeHead:
        for (int i = 0; i < n; ++i) tapeHead_.process(l[i], r[i]);
        break;
      case ColourModel::TubeDriver:
        for (int i = 0; i < n; ++i) tubeDriver_.process(l[i], r[i]);
        break;
      case ColourModel::DaTube:
        for (int i = 0; i < n; ++i) daTube_.process(l[i], r[i]);
        break;
      case ColourModel::Fattener:
        for (int i = 0; i < n; ++i) fattener_.process(l[i], r[i]);
        break;
      case ColourModel::AC1:
        for (int i = 0; i < n; ++i) ac1_.process(l[i], r[i]);
        break;
      case ColourModel::Bloom:
        for (int i = 0; i < n; ++i) bloom_.process(l[i], r[i]);
        break;
      case ColourModel::Density:
        for (int i = 0; i < n; ++i) density_.process(l[i], r[i]);
        break;
      case ColourModel::Crush:
        for (int i = 0; i < n; ++i) crush_.process(l[i], r[i]);
        break;
      default:
        break;
    }
  }

public:
  // Engine calls setControls(s, enabled) on the audio thread; it also needs a
  // pointer for the per-model parameter reads in updateActive().
  void bind(const Shared* s) noexcept { s_ = s; }

private:
  const Shared* s_ = nullptr;
  float rate_ = 48000.0f;
  bool enabled_ = true;
  int active_ = -1;
  int prev_ = -1;
  float fade_ = 1.0f;
  float fadeStep_ = 0.001f;
  std::array<patina::SaturationEngine, 5> patina_;
  hdsp::modules::Reel reel_;
  hdsp::modules::Ember ember_;
  hdsp::modules::DuTape duTape_;
  hdsp::modules::TapeHead tapeHead_;
  hdsp::modules::TubeDriver tubeDriver_;
  hdsp::modules::DaTube daTube_;
  hdsp::modules::Fattener fattener_;
  hdsp::modules::AC1 ac1_;
  hdsp::modules::Bloom bloom_;
  hdsp::modules::Density density_;
  hdsp::modules::Crush crush_;
  std::array<float, kChunk> scratchL_{};
  std::array<float, kChunk> scratchR_{};
};

} // namespace ccs

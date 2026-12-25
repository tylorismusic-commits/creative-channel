// Creative Channel Suite — LV2 plugin
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Control ports mirror the CLAP parameter ids: port = 4 + ParamId.  Sidechain
// inputs and meter/latency outputs follow the control block.
#include <lv2/core/lv2.h>

#include <cstring>

#include "dsp/engine.hpp"
#include "params.hpp"

namespace {

constexpr const char* kPluginUri =
    "https://github.com/tylorismusic-commits/creative-channel";

enum Port : uint32_t {
  PORT_AUDIO_IN_L = 0,
  PORT_AUDIO_IN_R = 1,
  PORT_AUDIO_OUT_L = 2,
  PORT_AUDIO_OUT_R = 3,
  PORT_FIRST_PARAM = 4,
  PORT_SC_IN_L = PORT_FIRST_PARAM + ccs::P_COUNT,
  PORT_SC_IN_R,
  PORT_COMP_GR = PORT_SC_IN_R + 1,
  PORT_GATE_GR,
  PORT_DEESS_GR,
  PORT_OUT_PEAK_L,
  PORT_OUT_PEAK_R,
  PORT_IN_PEAK_L,
  PORT_IN_PEAK_R,
  PORT_LATENCY,
  PORT_COUNT
};

struct Plugin {
  float sampleRate = 48000.0f;
  float lastPort[ccs::P_COUNT] = {};
  bool portsSeen = false;
  ccs::Shared shared;
  ccs::Engine engine;
  ccs::Meters meters;
  float* ports[PORT_COUNT] = {};

  float* audioInL = nullptr;
  float* audioInR = nullptr;
  float* audioOutL = nullptr;
  float* audioOutR = nullptr;
  float* scInL = nullptr;
  float* scInR = nullptr;
  float* compGr = nullptr;
  float* gateGr = nullptr;
  float* deessGr = nullptr;
  float* outPeakL = nullptr;
  float* outPeakR = nullptr;
  float* inPeakL = nullptr;
  float* inPeakR = nullptr;
  float* latency = nullptr;
};

LV2_Handle instantiate(const LV2_Descriptor*, double rate, const char*,
                       const LV2_Feature* const*) {
  auto* p = new Plugin();
  p->sampleRate = static_cast<float>(rate > 0.0 ? rate : 48000.0);
  p->engine.prepare(p->sampleRate,
                    static_cast<float>(p->shared.get(ccs::P_OVERSAMPLE)));
  p->engine.setControls(p->shared);
  return p;
}

void connectPort(LV2_Handle handle, uint32_t port, void* data) {
  auto* p = static_cast<Plugin*>(handle);
  if (port >= PORT_COUNT) {
    return;
  }
  float* fp = static_cast<float*>(data);
  p->ports[port] = fp;
  switch (port) {
    case PORT_AUDIO_IN_L: p->audioInL = fp; break;
    case PORT_AUDIO_IN_R: p->audioInR = fp; break;
    case PORT_AUDIO_OUT_L: p->audioOutL = fp; break;
    case PORT_AUDIO_OUT_R: p->audioOutR = fp; break;
    case PORT_SC_IN_L: p->scInL = fp; break;
    case PORT_SC_IN_R: p->scInR = fp; break;
    case PORT_COMP_GR: p->compGr = fp; break;
    case PORT_GATE_GR: p->gateGr = fp; break;
    case PORT_DEESS_GR: p->deessGr = fp; break;
    case PORT_OUT_PEAK_L: p->outPeakL = fp; break;
    case PORT_OUT_PEAK_R: p->outPeakR = fp; break;
    case PORT_IN_PEAK_L: p->inPeakL = fp; break;
    case PORT_IN_PEAK_R: p->inPeakR = fp; break;
    case PORT_LATENCY: p->latency = fp; break;
    default: break;
  }
}

void activate(LV2_Handle handle) {
  auto* p = static_cast<Plugin*>(handle);
  p->engine.reset();
  if (p->latency) {
    *p->latency = static_cast<float>(p->engine.latencySamples());
  }
}

void deactivate(LV2_Handle) {}

void run(LV2_Handle handle, uint32_t frames) {
  auto* p = static_cast<Plugin*>(handle);
  if (!p->audioInL || !p->audioOutL) {
    return;
  }
  if (!p->audioInR) p->audioInR = p->audioInL;
  if (!p->audioOutR) p->audioOutR = p->audioOutL;

  bool changed = false;
  for (uint32_t i = 0; i < ccs::P_COUNT; ++i) {
    float* v = p->ports[PORT_FIRST_PARAM + i];
    if (!v) {
      continue;
    }
    if (!p->portsSeen || *v != p->lastPort[i]) {
      p->shared.setFromHost(i, static_cast<double>(*v));
      // Keep the Shared dirty-free; the engine is updated below.
      p->lastPort[i] = *v;
      changed = true;
    }
  }
  p->portsSeen = true;
  // Reading every port each run means an oversampling change also lands
  // here; LV2 applies it immediately (no activate/restart cycle).
  if (changed || true) {
    p->engine.setControls(p->shared);
  }

  if (p->audioOutL != p->audioInL) {
    std::memcpy(p->audioOutL, p->audioInL, frames * sizeof(float));
  }
  if (p->audioOutR != p->audioInR) {
    std::memcpy(p->audioOutR, p->audioInR, frames * sizeof(float));
  }

  const float* scL = p->scInL;
  const float* scR = p->scInR ? p->scInR : p->scInL;
  p->engine.process(p->audioOutL, p->audioOutR, static_cast<int>(frames),
                    p->meters, scL, scR);

  if (p->compGr) *p->compGr = p->meters.compGrDb;
  if (p->gateGr) *p->gateGr = p->meters.gateGrDb;
  if (p->deessGr) *p->deessGr = p->meters.deessGrDb;
  if (p->outPeakL) *p->outPeakL = p->meters.outPeakLDb;
  if (p->outPeakR) *p->outPeakR = p->meters.outPeakRDb;
  if (p->inPeakL) *p->inPeakL = p->meters.inPeakLDb;
  if (p->inPeakR) *p->inPeakR = p->meters.inPeakRDb;
  if (p->latency) {
    *p->latency = static_cast<float>(p->engine.latencySamples());
  }
}

void cleanup(LV2_Handle handle) { delete static_cast<Plugin*>(handle); }

const LV2_Descriptor kDescriptor = {kPluginUri,      instantiate, connectPort,
                                    activate,        run,         deactivate,
                                    cleanup,         nullptr};

} // namespace

LV2_SYMBOL_EXPORT const LV2_Descriptor* lv2_descriptor(uint32_t index) {
  return index == 0 ? &kDescriptor : nullptr;
}

// Creative Channel Suite — CLAP plugin
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Phase 1 shell: parameters (union table with inactive models hidden and
// rescanned on picker changes), host state, audio + sidechain ports, latency,
// and the Suite Control strip peer link.  The editor is added separately.

#include <clap/all.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "dsp/engine.hpp"
#include "params.hpp"
#include "peer.hpp"
#include "state.hpp"
#include "value_text.hpp"
#include "version.hpp"

namespace ccs {
namespace {

constexpr const char* kPluginId = "com.tylorismusic.creativechannel";
constexpr const char* kPluginName = "Creative Channel Suite";
constexpr const char* kVendor = "tylorismusic";

struct Plugin {
  clap_plugin_t plugin{};
  const clap_host_t* host = nullptr;
  Shared shared;
  Engine engine;
  double sampleRate = 48000.0;
  Meters meters;
  std::atomic<float> grForHost{0.0f};
  // The host caches parameter flags and is told to rescan when a picker
  // changes.  rescan() is main-thread only, so the audio thread queues a
  // main-thread callback.
  std::atomic<int> reportedEq{-1};
  std::atomic<int> reportedComp{-1};
  std::atomic<int> reportedColour{-1};
  std::atomic<int> reportedOversample{-1};
  std::atomic<uint32_t> reportedLatency{0xffffffffu};
  std::atomic<bool> rescanQueued{false};
  std::atomic<bool> active{false};
  std::vector<float> monoRight;
  suite::peer::Client peer;
  bool peerRegistered = false;
  std::thread peerThread;
  std::atomic<bool> peerRun{false};
};

const char* const kFeatures[] = {CLAP_PLUGIN_FEATURE_AUDIO_EFFECT,
                                 CLAP_PLUGIN_FEATURE_COMPRESSOR,
                                 CLAP_PLUGIN_FEATURE_EQUALIZER, nullptr};

void writeName(char* dst, size_t size, const char* src) {
  std::strncpy(dst, src, size - 1);
  dst[size - 1] = '\0';
}

Plugin* self(const clap_plugin_t* p) {
  return static_cast<Plugin*>(p->plugin_data);
}

// --- Parameters -------------------------------------------------------------

uint32_t paramsCount(const clap_plugin_t*) { return P_COUNT; }

bool paramsInfo(const clap_plugin_t* p, uint32_t index,
                clap_param_info_t* info) {
  if (index >= P_COUNT) {
    return false;
  }
  const ParamSpec& sp = spec(index);
  const Shared& sh = self(p)->shared;
  std::memset(info, 0, sizeof(*info));
  info->id = index;
  info->flags = CLAP_PARAM_IS_AUTOMATABLE;
  if (sp.stepped) {
    info->flags |= CLAP_PARAM_IS_STEPPED;
  }
  if (sp.hidden || !paramAppliesToPicks(index, sh.eqModel(), sh.compModel(),
                                        sh.colourModel())) {
    info->flags |= CLAP_PARAM_IS_HIDDEN;
  }
  const std::string name = paramDisplayName(index);
  writeName(info->name, sizeof(info->name), name.c_str());
  writeName(info->module, sizeof(info->module), paramGroup(index).c_str());
  info->min_value = sp.min;
  info->max_value = sp.max;
  info->default_value = sp.def;
  return true;
}

bool paramsValue(const clap_plugin_t* p, clap_id id, double* value) {
  if (id >= P_COUNT) {
    return false;
  }
  *value = self(p)->shared.get(id);
  return true;
}

bool paramsValueToText(const clap_plugin_t* p, clap_id id, double value,
                       char* out, uint32_t size) {
  if (id >= P_COUNT) {
    return false;
  }
  const std::string text = formatParamValue(self(p)->shared, id, value);
  std::snprintf(out, size, "%s", text.c_str());
  return true;
}

bool paramsTextToValue(const clap_plugin_t* p, clap_id id, const char* text,
                       double* value) {
  if (!text || id >= P_COUNT) {
    return false;
  }
  return parseParamValue(self(p)->shared, id, text, value);
}

void applyEvents(Plugin* s, const clap_input_events_t* in) {
  if (!in) {
    return;
  }
  const uint32_t count = in->size(in);
  for (uint32_t i = 0; i < count; ++i) {
    const clap_event_header_t* hdr = in->get(in, i);
    if (hdr->space_id != CLAP_CORE_EVENT_SPACE_ID) {
      continue;
    }
    if (hdr->type == CLAP_EVENT_PARAM_VALUE) {
      const auto* pv =
          reinterpret_cast<const clap_event_param_value_t*>(hdr);
      if (pv->param_id < P_COUNT) {
        s->shared.set(static_cast<uint32_t>(pv->param_id), pv->value);
      }
    } else if (hdr->type == CLAP_EVENT_PARAM_MOD) {
      const auto* pm = reinterpret_cast<const clap_event_param_mod_t*>(hdr);
      if (pm->param_id < P_COUNT) {
        const uint32_t id = static_cast<uint32_t>(pm->param_id);
        s->shared.set(id, s->shared.get(id) + pm->amount);
      }
    }
  }
}

void emitDirty(Plugin* s, const clap_output_events_t* out) {
  if (!out) {
    return;
  }
  for (uint32_t p = 0; p < P_COUNT; ++p) {
    if (!s->shared.takeDirty(p)) {
      continue;
    }
    clap_event_param_value_t ev{};
    ev.header.size = sizeof(ev);
    ev.header.time = 0;
    ev.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
    ev.header.type = CLAP_EVENT_PARAM_VALUE;
    ev.header.flags = 0;
    ev.param_id = p;
    ev.note_id = -1;
    ev.port_index = -1;
    ev.channel = -1;
    ev.key = -1;
    ev.value = s->shared.get(p);
    out->try_push(out, &ev.header);
  }
}

// Queue a main-thread callback when a picker changes (parameter-info rescan)
// or the oversampling mode changes (host restart so the new latency applies).
void noteHostChanges(Plugin* s) {
  const int eq = s->shared.eqModel();
  const int comp = s->shared.compModel();
  const int colour = s->shared.colourModel();
  const int os = static_cast<int>(s->shared.get(P_OVERSAMPLE) + 0.5);
  const bool eqChanged =
      s->reportedEq.load(std::memory_order_relaxed) != eq;
  const bool compChanged =
      s->reportedComp.load(std::memory_order_relaxed) != comp;
  const bool colourChanged =
      s->reportedColour.load(std::memory_order_relaxed) != colour;
  const bool osChanged =
      s->reportedOversample.load(std::memory_order_relaxed) != os;
  if (!(eqChanged || compChanged || colourChanged || osChanged)) {
    return;
  }
  if (!s->rescanQueued.exchange(true, std::memory_order_relaxed)) {
    if (s->host && s->host->request_callback) {
      s->host->request_callback(s->host);
    }
  }
}

// Push UI/peer/event changes into the DSP when something actually changed.
void commitIfDirty(Plugin* s) {
  if (!s->shared.anyDirty()) {
    return;
  }
  s->engine.setControls(s->shared);
}

void paramsFlush(const clap_plugin_t* p, const clap_input_events_t* in,
                 const clap_output_events_t* out) {
  Plugin* s = self(p);
  applyEvents(s, in);
  emitDirty(s, out);
  commitIfDirty(s);
  noteHostChanges(s);
}

const clap_plugin_params_t kParamsExt = {
    paramsCount, paramsInfo, paramsValue, paramsValueToText, paramsTextToValue,
    paramsFlush,
};

const clap_plugin_descriptor_t kDescriptor = {
    CLAP_VERSION,
    kPluginId,
    kPluginName,
    kVendor,
    "https://github.com/tylorismusic-commits/creative-channel",
    "",
    "",
    kVersion,
    "Swappable channel strip: pick any EQ from EQ Suite, any compressor from "
    "Comp Suite or Focus, and any colour from Patina or Suite Rack.",
    kFeatures,
};

// --- State ------------------------------------------------------------------

bool stateSave(const clap_plugin_t* p, const clap_ostream_t* stream) {
  Plugin* s = self(p);
  const std::string blob = serializeState(s->shared);
  const uint32_t n = static_cast<uint32_t>(blob.size());
  if (stream->write(stream, &n, sizeof(n)) !=
      static_cast<int64_t>(sizeof(n))) {
    return false;
  }
  return stream->write(stream, blob.data(), n) == static_cast<int64_t>(n);
}

bool stateLoad(const clap_plugin_t* p, const clap_istream_t* stream) {
  Plugin* s = self(p);
  uint32_t n = 0;
  if (stream->read(stream, &n, sizeof(n)) !=
      static_cast<int64_t>(sizeof(n))) {
    return false;
  }
  if (n != 12 + static_cast<uint32_t>(P_COUNT) * 8) {
    return false;
  }
  std::string blob(n, '\0');
  if (stream->read(stream, blob.data(), n) != static_cast<int64_t>(n)) {
    return false;
  }
  if (!deserializeState(s->shared, blob.data(), blob.size())) {
    return false;
  }
  // Force the host to re-read hidden flags and values.
  s->reportedEq.store(-1, std::memory_order_relaxed);
  s->reportedComp.store(-1, std::memory_order_relaxed);
  s->reportedColour.store(-1, std::memory_order_relaxed);
  s->reportedOversample.store(-1, std::memory_order_relaxed);
  commitIfDirty(s);
  noteHostChanges(s);
  return true;
}

const clap_plugin_state_t kStateExt = {stateSave, stateLoad};

// --- Audio ports ------------------------------------------------------------

uint32_t audioPortsCount(const clap_plugin_t*, bool isInput) {
  return isInput ? 2 : 1;
}

bool audioPortsInfo(const clap_plugin_t*, uint32_t index, bool isInput,
                    clap_audio_port_info_t* info) {
  if (isInput ? index > 1 : index != 0) {
    return false;
  }
  std::memset(info, 0, sizeof(*info));
  info->channel_count = 2;
  info->port_type = CLAP_PORT_STEREO;
  info->in_place_pair = CLAP_INVALID_ID;
  if (isInput) {
    if (index == 0) {
      info->id = 0;
      writeName(info->name, sizeof(info->name), "Input");
      info->flags = CLAP_AUDIO_PORT_IS_MAIN;
    } else {
      info->id = 2;
      writeName(info->name, sizeof(info->name), "Sidechain");
      info->flags = 0;
    }
  } else {
    info->id = 1;
    writeName(info->name, sizeof(info->name), "Output");
    info->flags = CLAP_AUDIO_PORT_IS_MAIN;
  }
  return true;
}

const clap_plugin_audio_ports_t kAudioPortsExt = {audioPortsCount,
                                                  audioPortsInfo};

// --- Latency ----------------------------------------------------------------

uint32_t latencyGet(const clap_plugin_t* p) {
  return static_cast<uint32_t>(self(p)->engine.latencySamples());
}

const clap_plugin_latency_t kLatencyExt = {latencyGet};

// --- Plugin lifecycle -------------------------------------------------------

bool pluginInit(const clap_plugin_t*) { return true; }

void pluginDestroy(const clap_plugin_t* p) { delete self(p); }

bool pluginActivate(const clap_plugin_t* p, double sampleRate, uint32_t,
                    uint32_t) {
  Plugin* s = self(p);
  s->sampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
  s->engine.prepare(static_cast<float>(s->sampleRate),
                    static_cast<float>(s->shared.get(P_OVERSAMPLE)));
  s->engine.setControls(s->shared);
  s->active.store(true, std::memory_order_relaxed);

  if (!s->peerRegistered &&
      s->peer.registerSlot(static_cast<uint32_t>(s->shared.get(P_BUS) + 0.5),
                           kPluginName, kPeerPrefix) >= 0) {
    s->peerRegistered = true;
  }
  if (!s->peerRun.exchange(true)) {
    s->peerThread = std::thread([s] {
      while (s->peerRun.load(std::memory_order_relaxed)) {
        if (s->peerRegistered) {
          // Adopt remote writes before publishing so a stale value never
          // overwrites a newer remote request.  Only the first 128
          // parameters are part of the peer prefix.
          for (uint32_t i = 0; i < kPeerPrefix; ++i) {
            double v = 0.0;
            if (s->peer.takeRemote(static_cast<int>(i), &v) &&
                std::fabs(v - s->shared.get(i)) > 1e-12) {
              s->shared.set(i, v);
            }
          }
          for (uint32_t i = 0; i < kPeerPrefix; ++i) {
            s->peer.publish(static_cast<int>(i), s->shared.get(i));
          }
          s->peer.setBus(
              static_cast<uint32_t>(s->shared.get(P_BUS) + 0.5));
          s->peer.beat();
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
      }
    });
  }

  // REAPER picks up a new latency only when the plugin calls changed(); do
  // that once from activate when the value actually differs.
  const uint32_t latencyNow =
      static_cast<uint32_t>(s->engine.latencySamples());
  if (latencyNow != s->reportedLatency.exchange(latencyNow)) {
    if (s->host && s->host->get_extension) {
      const auto* latency = static_cast<const clap_host_latency_t*>(
          s->host->get_extension(s->host, CLAP_EXT_LATENCY));
      if (latency && latency->changed) {
        latency->changed(s->host);
      }
    }
  }
  return true;
}

void pluginDeactivate(const clap_plugin_t* p) {
  Plugin* s = self(p);
  s->active.store(false, std::memory_order_relaxed);
  if (s->peerRun.exchange(false) && s->peerThread.joinable()) {
    s->peerThread.join();
  }
  if (s->peerRegistered) {
    s->peer.unregisterSlot();
    s->peerRegistered = false;
  }
}

bool pluginStartProcessing(const clap_plugin_t*) { return true; }

void pluginStopProcessing(const clap_plugin_t*) {}

void pluginReset(const clap_plugin_t* p) { self(p)->engine.reset(); }

void peerMeters(Plugin* s) {
  if (!s->peerRegistered) {
    return;
  }
  s->peer.publishMeters(s->meters.inPeakLDb, s->meters.inPeakRDb,
                        s->meters.outPeakLDb, s->meters.outPeakRDb,
                        s->meters.compGrDb);
  s->peer.beat();
}

clap_process_status pluginProcess(const clap_plugin_t* p,
                                  const clap_process_t* proc) {
  Plugin* s = self(p);
  const uint32_t frames = proc->frames_count;
  applyEvents(s, proc->in_events);
  emitDirty(s, proc->out_events);
  commitIfDirty(s);
  peerMeters(s);

  if (proc->audio_inputs_count == 0 || proc->audio_outputs_count == 0) {
    noteHostChanges(s);
    return CLAP_PROCESS_CONTINUE;
  }
  const clap_audio_buffer_t& inBuf = proc->audio_inputs[0];
  const clap_audio_buffer_t& outBuf = proc->audio_outputs[0];
  if (!outBuf.data32 || !inBuf.data32 || !outBuf.data32[0] ||
      !inBuf.data32[0]) {
    noteHostChanges(s);
    return CLAP_PROCESS_CONTINUE;
  }
  float* left = outBuf.data32[0];
  float* right = nullptr;
  if (outBuf.channel_count > 1 && outBuf.data32[1]) {
    right = outBuf.data32[1];
  } else {
    if (s->monoRight.size() < frames) {
      s->monoRight.resize(frames);
    }
    right = s->monoRight.data();
  }
  const float* inL = inBuf.data32[0];
  const float* inR =
      inBuf.channel_count > 1 && inBuf.data32[1] ? inBuf.data32[1] : inL;
  if (left != inL) {
    std::memcpy(left, inL, frames * sizeof(float));
  }
  if (right != inR) {
    std::memcpy(right, inR, frames * sizeof(float));
  }

  const float* scL = nullptr;
  const float* scR = nullptr;
  if (proc->audio_inputs_count > 1) {
    const clap_audio_buffer_t& scBuf = proc->audio_inputs[1];
    if (scBuf.data32 && scBuf.data32[0]) {
      scL = scBuf.data32[0];
      scR =
          scBuf.channel_count > 1 && scBuf.data32[1] ? scBuf.data32[1] : scL;
    }
  }
  s->engine.process(left, right, static_cast<int>(frames), s->meters, scL,
                    scR);

  s->grForHost.store(s->meters.compGrDb, std::memory_order_relaxed);
  s->shared.inPeakLDb.store(s->meters.inPeakLDb, std::memory_order_relaxed);
  s->shared.inPeakRDb.store(s->meters.inPeakRDb, std::memory_order_relaxed);
  s->shared.outPeakLDb.store(s->meters.outPeakLDb, std::memory_order_relaxed);
  s->shared.outPeakRDb.store(s->meters.outPeakRDb, std::memory_order_relaxed);
  s->shared.outPeakDb.store(s->meters.outPeakDb, std::memory_order_relaxed);
  s->shared.compGrDb.store(s->meters.compGrDb, std::memory_order_relaxed);
  s->shared.gateGrDb.store(s->meters.gateGrDb, std::memory_order_relaxed);
  s->shared.deessGrDb.store(s->meters.deessGrDb, std::memory_order_relaxed);
  noteHostChanges(s);
  return CLAP_PROCESS_CONTINUE;
}

const void* pluginGetExtension(const clap_plugin_t*, const char* id) {
  if (std::strcmp(id, CLAP_EXT_PARAMS) == 0) return &kParamsExt;
  if (std::strcmp(id, CLAP_EXT_STATE) == 0) return &kStateExt;
  if (std::strcmp(id, CLAP_EXT_AUDIO_PORTS) == 0) return &kAudioPortsExt;
  if (std::strcmp(id, CLAP_EXT_LATENCY) == 0) return &kLatencyExt;
  return nullptr;
}

void pluginOnMainThread(const clap_plugin_t* p) {
  Plugin* s = self(p);
  if (!s->rescanQueued.exchange(false, std::memory_order_relaxed)) {
    return;
  }
  const int eq = s->shared.eqModel();
  const int comp = s->shared.compModel();
  const int colour = s->shared.colourModel();
  const int os = static_cast<int>(s->shared.get(P_OVERSAMPLE) + 0.5);
  const bool picksChanged = s->reportedEq.exchange(eq) != eq ||
                            s->reportedComp.exchange(comp) != comp ||
                            s->reportedColour.exchange(colour) != colour;
  const bool latencyChanged =
      s->reportedOversample.exchange(os) != os;
  if (!s->host || !s->host->get_extension) {
    return;
  }
  if (picksChanged) {
    const auto* params = static_cast<const clap_host_params_t*>(
        s->host->get_extension(s->host, CLAP_EXT_PARAMS));
    if (params && params->rescan) {
      params->rescan(s->host, CLAP_PARAM_RESCAN_INFO);
    }
  }
  if (latencyChanged && s->active.load(std::memory_order_relaxed)) {
    // CLAP only allows latency to change while the plugin is being
    // activated; the new value is reported from pluginActivate() after the
    // engine switches rates.
    if (s->host->request_restart) {
      s->host->request_restart(s->host);
    }
  }
}

Plugin* createPlugin(const clap_host_t* host) {
  Plugin* s = new Plugin();
  s->host = host;
  s->plugin.desc = &kDescriptor;
  s->plugin.plugin_data = s;
  s->plugin.init = pluginInit;
  s->plugin.destroy = pluginDestroy;
  s->plugin.activate = pluginActivate;
  s->plugin.deactivate = pluginDeactivate;
  s->plugin.start_processing = pluginStartProcessing;
  s->plugin.stop_processing = pluginStopProcessing;
  s->plugin.reset = pluginReset;
  s->plugin.process = pluginProcess;
  s->plugin.get_extension = pluginGetExtension;
  s->plugin.on_main_thread = pluginOnMainThread;
  s->engine.prepare(48000.0f);
  // Latency may only change while activating, so an oversampling switch is
  // applied on the host's restart, not mid-block.
  s->engine.setDeferOversample(true);
  return s;
}

// --- Factory and entry ------------------------------------------------------

uint32_t factoryCount(const clap_plugin_factory_t*) { return 1; }

const clap_plugin_descriptor_t* factoryDescriptor(
    const clap_plugin_factory_t*, uint32_t index) {
  return index == 0 ? &kDescriptor : nullptr;
}

const clap_plugin_t* factoryCreate(const clap_plugin_factory_t*,
                                   const clap_host_t* host,
                                   const char* pluginId) {
  if (!host || !pluginId || std::strcmp(pluginId, kPluginId) != 0) {
    return nullptr;
  }
  Plugin* s = createPlugin(host);
  return s ? &s->plugin : nullptr;
}

const clap_plugin_factory_t kFactory = {factoryCount, factoryDescriptor,
                                        factoryCreate};

bool entryInit(const char*) { return true; }

void entryDeinit() {}

const void* entryGetFactory(const char* factoryId) {
  return std::strcmp(factoryId, CLAP_PLUGIN_FACTORY_ID) == 0 ? &kFactory
                                                              : nullptr;
}

} // namespace
} // namespace ccs

extern "C" CLAP_EXPORT const clap_plugin_entry_t clap_entry = {
    CLAP_VERSION, ccs::entryInit, ccs::entryDeinit, ccs::entryGetFactory};

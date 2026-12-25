// Creative Channel Suite — minimal CLAP host smoke test
// SPDX-License-Identifier: GPL-3.0-or-later
#include <clap/all.h>
#include <dlfcn.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "params.hpp"
#include "peer.hpp"
#include <chrono>
#include <thread>

namespace {

int gFailures = 0;
int gRescans = 0;
int gRestartRequests = 0;
int gCallbackRequests = 0;
clap_host_t* gHost = nullptr;

bool check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    ++gFailures;
  }
  return ok;
}

const clap_host_params_t kHostParams = {
    [](const clap_host_t*, clap_param_rescan_flags) { ++gRescans; },
    [](const clap_host_t*, clap_id, clap_param_clear_flags) {},
    [](const clap_host_t*) {},
};

void hostRequestCallback(const clap_host_t*) {
  ++gCallbackRequests;
  if (gHost && gHost->request_callback) {
    // The test drives main-thread callbacks itself after process.
  }
}

const clap_host_t kHost = [] {
  clap_host_t h{};
  h.clap_version = CLAP_VERSION;
  h.name = "creative-channel-test";
  h.vendor = "tylorismusic";
  h.url = "https://example.invalid";
  h.version = "0";
  h.request_callback = hostRequestCallback;
  h.request_process = [](const clap_host_t*) {};
  h.request_restart = [](const clap_host_t*) { ++gRestartRequests; };
  h.get_extension = [](const clap_host_t*, const char* id) -> const void* {
    if (std::strcmp(id, CLAP_EXT_PARAMS) == 0) return &kHostParams;
    return nullptr;
  };
  return h;
}();

constexpr uint32_t kMaxEvents = 4096;
struct EventList {
  clap_input_events_t list{};
  clap_event_param_value_t events[kMaxEvents];
  uint32_t count = 0;
};

uint32_t inSize(const clap_input_events_t* l) {
  return static_cast<const EventList*>(l->ctx)->count;
}
const clap_event_header_t* inGet(const clap_input_events_t* l, uint32_t i) {
  const auto* e = static_cast<const EventList*>(l->ctx);
  return reinterpret_cast<const clap_event_header_t*>(&e->events[i]);
}
bool outPush(const clap_output_events_t*, const clap_event_header_t*) {
  return true;
}

void pushParam(EventList& e, clap_id id, double value) {
  clap_event_param_value_t& ev = e.events[e.count++];
  std::memset(&ev, 0, sizeof(ev));
  ev.header.size = sizeof(ev);
  ev.header.time = 0;
  ev.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
  ev.header.type = CLAP_EVENT_PARAM_VALUE;
  ev.param_id = id;
  ev.note_id = -1;
  ev.port_index = -1;
  ev.channel = -1;
  ev.key = -1;
  ev.value = value;
}

struct MemStream {
  std::vector<char> data;
  size_t pos = 0;
};
int64_t memWrite(const clap_ostream_t* s, const void* buf, uint64_t size) {
  auto* m = static_cast<MemStream*>(s->ctx);
  const char* p = static_cast<const char*>(buf);
  m->data.insert(m->data.end(), p, p + size);
  return static_cast<int64_t>(size);
}
int64_t memRead(const clap_istream_t* s, void* buf, uint64_t size) {
  auto* m = static_cast<MemStream*>(s->ctx);
  const size_t avail = m->data.size() - m->pos;
  const size_t n = static_cast<size_t>(std::min<uint64_t>(size, avail));
  std::memcpy(buf, m->data.data() + m->pos, n);
  m->pos += n;
  return static_cast<int64_t>(n);
}

} // namespace

int main(int argc, char** argv) {
  const char* path = argc > 1 ? argv[1] : "build/CreativeChannelSuite.clap";
  void* lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
  if (!check(lib != nullptr, dlerror())) return 1;
  auto* entry =
      static_cast<const clap_plugin_entry_t*>(dlsym(lib, "clap_entry"));
  if (!check(entry != nullptr, "clap_entry")) return 1;
  if (!check(entry->init(path), "entry init")) return 1;
  const auto* factory = static_cast<const clap_plugin_factory_t*>(
      entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
  if (!check(factory != nullptr, "factory")) return 1;
  const clap_plugin_descriptor_t* desc =
      factory->get_plugin_descriptor(factory, 0);
  if (!check(desc != nullptr, "descriptor")) return 1;
  std::printf("loaded: %s (%s) %s\n", desc->name, desc->id, desc->version);

  gHost = const_cast<clap_host_t*>(&kHost);
  const clap_plugin_t* plugin =
      factory->create_plugin(factory, &kHost, desc->id);
  if (!check(plugin != nullptr, "create_plugin")) return 1;
  if (!check(plugin->init(plugin), "plugin init")) return 1;

  const auto* params = static_cast<const clap_plugin_params_t*>(
      plugin->get_extension(plugin, CLAP_EXT_PARAMS));
  const auto* state = static_cast<const clap_plugin_state_t*>(
      plugin->get_extension(plugin, CLAP_EXT_STATE));
  const auto* latency = static_cast<const clap_plugin_latency_t*>(
      plugin->get_extension(plugin, CLAP_EXT_LATENCY));
  if (!check(params && state && latency, "extensions")) return 1;
  if (!check(params->count(plugin) == ccs::P_COUNT, "parameter count")) {
    return 1;
  }
  std::printf("parameters: %u\n", params->count(plugin));

  // Default pick: API 560 EQ params visible, other EQ models hidden.
  clap_param_info_t info{};
  check(params->get_info(plugin, ccs::P_EQ_BASE, &info), "get_info eq");
  check((info.flags & CLAP_PARAM_IS_HIDDEN) == 0, "API 560 control visible");
  check(params->get_info(plugin, ccs::P_EQ_BASE + 10, &info), "get_info pultec");
  check((info.flags & CLAP_PARAM_IS_HIDDEN) != 0, "Pultec control hidden");
  check(params->get_info(plugin, ccs::P_RES_LF_GAIN, &info), "get_info reserved");
  check((info.flags & CLAP_PARAM_IS_HIDDEN) != 0, "reserved control hidden");
  // Active comp model (76Blue) hides Focus-only controls.
  check(params->get_info(plugin, ccs::P_COMP_TYPE, &info), "get_info type");
  check((info.flags & CLAP_PARAM_IS_HIDDEN) != 0, "Focus type hidden on 76Blue");

  // Value text / typed entry.
  char text[128] = {};
  check(params->value_to_text(plugin, ccs::P_COMP_MODEL, 2.0, text, sizeof(text)),
        "value_to_text");
  check(std::strcmp(text, "2A") == 0, "comp model label text");
  double v = 0.0;
  check(params->text_to_value(plugin, ccs::P_EQ_TYPE, "Neve 1073", &v),
        "text_to_value eq model");
  check(static_cast<int>(v + 0.5) == 3, "Neve 1073 typed index");

  // Activate, process silence + a sine, and check latency at default 4x.
  if (!check(plugin->activate(plugin, 48000.0, 1, 512), "activate")) return 1;
  check(latency->get(plugin) == 45, "default 4x latency is 45");
  plugin->start_processing(plugin);

  // Suite Control peer link: Creative registers a 128-parameter strip slot on
  // the current bucket and publishes the contract controls.
  {
    suite::peer::Client observer;
    int found = -1;
    bool sawParam = false;
    for (int tries = 0; tries < 40 && found < 0; ++tries) {
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
      suite::peer::Segment* seg = observer.segment();
      if (!seg) continue;
      for (int i = 0; i < suite::peer::kSlots; ++i) {
        if (seg->slot[i].used.load(std::memory_order_acquire) &&
            std::strncmp(seg->slot[i].name, "Creative Channel Suite", 31) == 0) {
          found = i;
          sawParam = seg->slot[i].paramCount.load() == 128 &&
                     seg->slot[i].kind.load() == suite::peer::kKindStrip;
          break;
        }
      }
    }
    check(found >= 0, "Creative Channel Suite registers with Suite Control");
    check(sawParam, "peer slot is a strip with the 128-param prefix");
  }

  std::vector<float> l(512), r(512), ol(512), orr(512);
  for (int i = 0; i < 512; ++i) {
    l[i] = r[i] = 0.1f * std::sin(2.0f * 3.14159265f * 1000.0f * i / 48000.0f);
  }
  float* inPtrs[2] = {l.data(), r.data()};
  float* outPtrs[2] = {ol.data(), orr.data()};
  clap_audio_buffer_t in{};
  in.data32 = inPtrs;
  in.channel_count = 2;
  clap_audio_buffer_t out{};
  out.data32 = outPtrs;
  out.channel_count = 2;
  clap_process_t proc{};
  proc.frames_count = 512;
  proc.audio_inputs = &in;
  proc.audio_outputs = &out;
  proc.audio_inputs_count = 1;
  proc.audio_outputs_count = 1;
  EventList ev;
  ev.list.ctx = &ev;
  ev.list.size = inSize;
  ev.list.get = inGet;
  proc.in_events = &ev.list;
  clap_output_events_t outEvents{};
  outEvents.try_push = outPush;
  proc.out_events = &outEvents;
  check(plugin->process(plugin, &proc) == CLAP_PROCESS_CONTINUE, "process");
  for (int i = 0; i < 512; ++i) {
    if (!std::isfinite(ol[i]) || !std::isfinite(orr[i])) {
      check(false, "finite output");
      break;
    }
  }

  // Picker change → param rescan requested on the main thread.
  const int rescansBefore = gRescans;
  pushParam(ev, ccs::P_EQ_TYPE, 1.0);
  pushParam(ev, ccs::P_COMP_MODEL, 2.0);
  pushParam(ev, ccs::P_COLOR_MODEL, 5.0);
  check(plugin->process(plugin, &proc) == CLAP_PROCESS_CONTINUE, "process pick");
  plugin->on_main_thread(plugin);
  check(gRescans > rescansBefore, "picker change rescans parameters");
  check(params->get_info(plugin, ccs::P_EQ_BASE + 10, &info), "get_info pultec 2");
  check((info.flags & CLAP_PARAM_IS_HIDDEN) == 0, "Pultec visible after pick");
  check(params->get_info(plugin, ccs::P_EQ_BASE, &info), "get_info 560 2");
  check((info.flags & CLAP_PARAM_IS_HIDDEN) != 0, "API 560 hidden after pick");
  check(params->get_value(plugin, ccs::P_COLOR_MODEL, &v) && v == 5.0,
        "colour pick applied");

  // State save / load round trip.
  ev.count = 0;
  MemStream mem;
  clap_ostream_t os{&mem, memWrite};
  check(state->save(plugin, &os), "state save");
  check(!mem.data.empty(), "state has bytes");
  pushParam(ev, ccs::P_EQ_TYPE, 7.0);
  pushParam(ev, ccs::P_COLOR_MODEL, 12.0);
  pushParam(ev, ccs::P_COMP_MODEL, 10.0);
  check(plugin->process(plugin, &proc) == CLAP_PROCESS_CONTINUE, "process pick2");
  mem.pos = 0;
  clap_istream_t is{&mem, memRead};
  check(state->load(plugin, &is), "state load");
  params->get_value(plugin, ccs::P_EQ_TYPE, &v);
  check(static_cast<int>(v + 0.5) == 1, "eq pick restored");
  params->get_value(plugin, ccs::P_COLOR_MODEL, &v);
  check(static_cast<int>(v + 0.5) == 5, "colour pick restored");
  params->get_value(plugin, ccs::P_COMP_MODEL, &v);
  check(static_cast<int>(v + 0.5) == 2, "comp pick restored");

  // Oversampling change → host restart requested, then latency applies on
  // the next activate.
  gRestartRequests = 0;
  ev.count = 0;
  pushParam(ev, ccs::P_OVERSAMPLE, 0.0);
  check(plugin->process(plugin, &proc) == CLAP_PROCESS_CONTINUE, "process os");
  plugin->on_main_thread(plugin);
  check(gRestartRequests == 1, "oversampling change requests restart");
  check(latency->get(plugin) == 45, "latency unchanged until restart");
  plugin->stop_processing(plugin);
  plugin->deactivate(plugin);
  check(plugin->activate(plugin, 48000.0, 1, 512), "reactivate");
  check(latency->get(plugin) == 0, "latency 0 after restart in Off mode");

  plugin->deactivate(plugin);
  plugin->destroy(plugin);
  entry->deinit();
  dlclose(lib);
  std::printf("creative_channel_clap_host: %s\n",
              gFailures == 0 ? "ok" : "FAILED");
  return gFailures == 0 ? 0 : 1;
}

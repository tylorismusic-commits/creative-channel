// Creative Channel Suite — CLAP plugin
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Phase 1 shell: parameters (union table with inactive models hidden and
// rescanned on picker changes), host state, audio + sidechain ports, latency,
// and the Suite Control strip peer link.  The editor is added separately.

#include <clap/all.h>

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo-xlib.h>
#include <dlfcn.h>
#include <poll.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "clap/embedded_ui.hpp"
#include "clap/reaper_embed.hpp"
#include "dsp/engine.hpp"
#include "params.hpp"
#include "peer.hpp"
#include "peer_view.hpp"
#include "host_track.hpp"
#include "state.hpp"
#include "ui/geometry.hpp"
#include "ui/panel.hpp"
#include "value_text.hpp"
#include "version.hpp"

namespace ccs {
namespace {

constexpr const char* kPluginId = "com.tylorismusic.creativechannel";
constexpr const char* kPluginName = "Creative Channel Suite";
constexpr const char* kVendor = "tylorismusic";

using ui::clampScale;
using ui::fitScaleForScreen;
using ui::Panel;
using ui::PanelState;
using ui::UiSize;
using ui::sizeForScale;

std::string bundleResourceDir() {
  Dl_info info{};
  if (dladdr(reinterpret_cast<void*>(&bundleResourceDir), &info) &&
      info.dli_fname) {
    std::string path = info.dli_fname;
    const size_t slash = path.rfind('/');
    if (slash != std::string::npos) {
      path = path.substr(0, slash);
    }
    return path + "/CreativeChannelSuite.resources";
  }
  return "CreativeChannelSuite.resources";
}

// ---------------------------------------------------------------------------
// X11 editor.  Owns the window and the Cairo surface and runs on its own
// thread so host audio/main threads never block on drawing.  All Xlib calls
// stay on this thread (no XInitThreads after the host has used Xlib).
// ---------------------------------------------------------------------------
class Editor {
public:
  explicit Editor(Shared& shared) : shared_(shared) {}

  std::function<void()> requestFlush;
  void setResourceDir(std::string dir) { resourceDir_ = std::move(dir); }

  double scale() const { return scale_.load(std::memory_order_relaxed); }
  UiSize size() const { return sizeForScale(scale()); }

  void resize(double sc) {
    scale_.store(clampScale(sc), std::memory_order_relaxed);
    userScaled_ = true;
    resizePending_.store(true, std::memory_order_relaxed);
  }

  bool open(void* parent) {
    std::unique_lock<std::mutex> lock(mutex_);
    if (thread_.joinable()) {
      if (open_.load(std::memory_order_relaxed)) return true;
      lock.unlock();
      thread_.join();
      lock.lock();
    }
    parentWindow_ = parent
                        ? static_cast<unsigned long>(
                              reinterpret_cast<uintptr_t>(parent))
                        : 0;
    open_.store(false, std::memory_order_relaxed);
    quitting_ = false;
    openFailed_ = false;
    thread_ = std::thread([this] { run(); });
    cv_.wait_for(lock, std::chrono::seconds(3),
                 [this] { return open_.load() || openFailed_; });
    return open_.load();
  }

  void close() {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      quitting_ = true;
    }
    if (thread_.joinable()) thread_.join();
    std::lock_guard<std::mutex> lock(mutex_);
    open_.store(false, std::memory_order_relaxed);
  }

  ~Editor() { close(); }

private:
  void flushHost() {
    if (requestFlush) requestFlush();
  }

  void run() {
    Display* dpy = XOpenDisplay(nullptr);
    if (!dpy) {
      openFailed_ = true;
      cv_.notify_all();
      return;
    }
    if (!loadedFont_) {
      panel_.loadFont(resourceDir_);
      loadedFont_ = true;
    }
    if (!userScaled_) {
      scale_.store(fitScaleForScreen(DisplayWidth(dpy, DefaultScreen(dpy)),
                                     DisplayHeight(dpy, DefaultScreen(dpy))),
                   std::memory_order_relaxed);
    }
    UiSize cur = size();
    const Window parent =
        parentWindow_ ? parentWindow_ : RootWindow(dpy, DefaultScreen(dpy));
    XSetWindowAttributes attrs{};
    attrs.event_mask = ExposureMask | StructureNotifyMask | ButtonPressMask |
                       ButtonReleaseMask | PointerMotionMask |
                       Button1MotionMask | ButtonMotionMask | KeyPressMask;
    const Window win = XCreateWindow(dpy, parent, 0, 0,
                                     static_cast<unsigned>(cur.width),
                                     static_cast<unsigned>(cur.height), 0,
                                     CopyFromParent, InputOutput, CopyFromParent,
                                     CWEventMask, &attrs);
    XSizeHints hints{};
    hints.flags = PAspect;
    hints.min_aspect.x = static_cast<int>(ui::kBaseWidth);
    hints.min_aspect.y = static_cast<int>(ui::kBaseHeight);
    hints.max_aspect.x = static_cast<int>(ui::kBaseWidth);
    hints.max_aspect.y = static_cast<int>(ui::kBaseHeight);
    XSetWMNormalHints(dpy, win, &hints);
    XStoreName(dpy, win, kPluginName);
    Atom wmDelete = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(dpy, win, &wmDelete, 1);
    XMapRaised(dpy, win);
    XFlush(dpy);

    XWindowAttributes wa{};
    XGetWindowAttributes(dpy, win, &wa);
    cairo_surface_t* windowSurface = cairo_xlib_surface_create(
        dpy, win, wa.visual, static_cast<int>(cur.width),
        static_cast<int>(cur.height));
    cairo_t* wcr = cairo_create(windowSurface);
    const cairo_format_t fmt =
        wa.depth == 32 ? CAIRO_FORMAT_ARGB32 : CAIRO_FORMAT_RGB24;
    cairo_surface_t* backing = nullptr;
    cairo_t* cr = nullptr;
    double sc = scale();
    auto rebuild = [&]() {
      if (cr) { cairo_destroy(cr); cr = nullptr; }
      if (backing) { cairo_surface_destroy(backing); backing = nullptr; }
      backing = cairo_image_surface_create(fmt, static_cast<int>(cur.width),
                                           static_cast<int>(cur.height));
      cr = cairo_create(backing);
    };
    rebuild();
    {
      std::lock_guard<std::mutex> lock(mutex_);
      open_.store(true, std::memory_order_relaxed);
      cv_.notify_all();
    }
    bool dirty = true;
    auto lastDraw = std::chrono::steady_clock::now() - std::chrono::milliseconds(100);

    while (true) {
      {
        std::lock_guard<std::mutex> lock(mutex_);
        if (quitting_) break;
      }
      if (resizePending_.exchange(false, std::memory_order_relaxed)) {
        const double want = scale();
        if (std::fabs(want - sc) > 1e-6) {
          sc = want;
          cur = sizeForScale(sc);
          XResizeWindow(dpy, win, static_cast<unsigned>(cur.width),
                        static_cast<unsigned>(cur.height));
          cairo_xlib_surface_set_size(windowSurface,
                                      static_cast<int>(cur.width),
                                      static_cast<int>(cur.height));
          rebuild();
          dirty = true;
        }
      }
      while (XPending(dpy) > 0) {
        XEvent ev{};
        XNextEvent(dpy, &ev);
        switch (ev.type) {
          case Expose:
            dirty = true;
            break;
          case ConfigureNotify: {
            const UiSize ns{static_cast<double>(ev.xconfigure.width),
                            static_cast<double>(ev.xconfigure.height)};
            if (ns.width != cur.width || ns.height != cur.height) {
              cur = ns;
              cairo_xlib_surface_set_size(windowSurface,
                                          static_cast<int>(cur.width),
                                          static_cast<int>(cur.height));
              rebuild();
              sc = std::max(ui::kMinScale,
                            std::min(ui::kMaxScale, cur.width / ui::kBaseWidth));
              dirty = true;
            }
            break;
          }
          case ButtonPress: {
            const double lx = ev.xbutton.x / sc;
            const double ly = ev.xbutton.y / sc;
            if (ev.xbutton.button == 4 || ev.xbutton.button == 5) {
              if (panel_.wheel(shared_, state_, lx, ly,
                               ev.xbutton.button == 4 ? 1.0 : -1.0)) {
                dirty = true;
                flushHost();
              }
              break;
            }
            if (panel_.mouseDown(shared_, state_, lx, ly,
                                 ev.xbutton.button == 3 ? 3 : 1)) {
              dirty = true;
              flushHost();
            }
            break;
          }
          case ButtonRelease:
            if (panel_.mouseUp(state_)) {
              dirty = true;
              flushHost();
            }
            break;
          case MotionNotify: {
            const double lx = ev.xmotion.x / sc;
            const double ly = ev.xmotion.y / sc;
            if (panel_.mouseMove(shared_, state_, lx, ly)) {
              dirty = true;
              flushHost();
            }
            break;
          }
          case KeyPress: {
            char buf[8] = {};
            KeySym ks = 0;
            const int n = XLookupString(&ev.xkey, buf, sizeof(buf) - 1, &ks,
                                        nullptr);
            int cp = 0;
            if (ks == XK_BackSpace) cp = 8;
            else if (ks == XK_Return || ks == XK_KP_Enter) cp = 13;
            else if (ks == XK_Escape) cp = 27;
            else if (ks == XK_Up) cp = 1001;
            else if (ks == XK_Down) cp = 1002;
            else if (ks == XK_Page_Up) cp = 1003;
            else if (ks == XK_Page_Down) cp = 1004;
            else if (n > 0) cp = static_cast<unsigned char>(buf[0]);
            if (cp && panel_.key(shared_, state_, cp)) {
              dirty = true;
              flushHost();
            }
            break;
          }
          case ClientMessage:
            if (static_cast<Atom>(ev.xclient.data.l[0]) == wmDelete) {
              std::lock_guard<std::mutex> lock(mutex_);
              quitting_ = true;
            }
            break;
          default:
            break;
        }
      }
      const auto now = std::chrono::steady_clock::now();
      if (dirty || now - lastDraw > std::chrono::milliseconds(40)) {
        lastDraw = now;
        dirty = false;
        cairo_save(cr);
        cairo_scale(cr, sc, sc);
        panel_.draw(cr, shared_, state_);
        cairo_restore(cr);
        cairo_surface_flush(backing);
        // Blit the finished backing image to the X11 window through its own
        // context; drawing it back into the backing context would paint
        // nothing on screen.
        cairo_set_operator(wcr, CAIRO_OPERATOR_SOURCE);
        cairo_set_source_surface(wcr, backing, 0, 0);
        cairo_paint(wcr);
        cairo_surface_flush(windowSurface);
        XFlush(dpy);
      }
      pollfd pfd{ConnectionNumber(dpy), POLLIN, 0};
      poll(&pfd, 1, 12);
    }
    cairo_destroy(wcr);
    cairo_destroy(cr);
    cairo_surface_destroy(backing);
    cairo_surface_destroy(windowSurface);
    XDestroyWindow(dpy, win);
    XCloseDisplay(dpy);
    open_.store(false, std::memory_order_relaxed);
  }

  Shared& shared_;
  std::string resourceDir_;
  Panel panel_;
  PanelState state_;
  std::atomic<double> scale_{1.0};
  std::atomic<bool> open_{false};
  std::atomic<bool> resizePending_{false};
  bool userScaled_ = false;
  bool loadedFont_ = false;
  std::thread thread_;
  std::mutex mutex_;
  std::condition_variable cv_;
  bool quitting_ = false;
  bool openFailed_ = false;
  unsigned long parentWindow_ = 0;
};

struct Plugin {
  Plugin() : editor(shared) {}
  clap_plugin_t plugin{};
  const clap_host_t* host = nullptr;
  suite::HostTrackIdentity hostTrack;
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
  PeerView peerView;
  bool peerRegistered = false;
  std::thread peerThread;
  std::atomic<bool> peerRun{false};
  Editor editor;
  EmbeddedPanel embedded;
  std::atomic<bool> openUiQueued{false};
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


// --- Editor (CLAP GUI, X11) --------------------------------------------------

bool guiIsApiSupported(const clap_plugin_t*, const char* api, bool isFloating) {
  return !isFloating && api && std::strcmp(api, CLAP_WINDOW_API_X11) == 0;
}

bool guiGetPreferredApi(const clap_plugin_t*, const char** api,
                        bool* isFloating) {
  *api = CLAP_WINDOW_API_X11;
  *isFloating = false;
  return true;
}

bool guiCreate(const clap_plugin_t*, const char*, bool) { return true; }

void guiDestroy(const clap_plugin_t* p) { self(p)->editor.close(); }

bool guiSetScale(const clap_plugin_t* p, double scale) {
  self(p)->editor.resize(scale);
  return true;
}

bool guiGetSize(const clap_plugin_t* p, uint32_t* width, uint32_t* height) {
  const UiSize s = self(p)->editor.size();
  *width = static_cast<uint32_t>(s.width);
  *height = static_cast<uint32_t>(s.height);
  return true;
}

bool guiCanResize(const clap_plugin_t*) { return true; }

bool guiGetResizeHints(const clap_plugin_t*, clap_gui_resize_hints_t* hints) {
  hints->can_resize_horizontally = true;
  hints->can_resize_vertically = true;
  hints->preserve_aspect_ratio = true;
  hints->aspect_ratio_width = static_cast<uint32_t>(ui::kBaseWidth);
  hints->aspect_ratio_height = static_cast<uint32_t>(ui::kBaseHeight);
  return true;
}

bool guiAdjustSize(const clap_plugin_t*, uint32_t* width, uint32_t* height) {
  const double s = clampScale(static_cast<double>(*width) / ui::kBaseWidth);
  const UiSize out = sizeForScale(s);
  *width = static_cast<uint32_t>(out.width);
  *height = static_cast<uint32_t>(out.height);
  return true;
}

bool guiSetSize(const clap_plugin_t* p, uint32_t width, uint32_t) {
  self(p)->editor.resize(static_cast<double>(width) / ui::kBaseWidth);
  return true;
}

bool guiSetParent(const clap_plugin_t* p, const clap_window_t* window) {
  return self(p)->editor.open(
      window && window->x11
          ? reinterpret_cast<void*>(static_cast<uintptr_t>(window->x11))
          : nullptr);
}

bool guiSetTransient(const clap_plugin_t*, const clap_window_t*) {
  return false;
}

void guiSuggestTitle(const clap_plugin_t*, const char*) {}

bool guiShow(const clap_plugin_t*) { return true; }

bool guiHide(const clap_plugin_t*) { return true; }

const clap_plugin_gui_t kGuiExt = {
    guiIsApiSupported, guiGetPreferredApi, guiCreate,      guiDestroy,
    guiSetScale,       guiGetSize,        guiCanResize,    guiGetResizeHints,
    guiAdjustSize,     guiSetSize,        guiSetParent,    guiSetTransient,
    guiSuggestTitle,   guiShow,           guiHide};

// --- REAPER embedded MCP/TCP strip -----------------------------------------

reaper::INT_PTR embedInlineEditor(const clap_plugin_t* p, int msg, void* p1,
                                  void* p2) {
  Plugin* s = self(p);
  const reaper::INT_PTR r = s->embedded.handle(s->shared, msg, p1, p2);
  if (s->embedded.consumeOpenUi() &&
      !s->openUiQueued.exchange(true, std::memory_order_relaxed)) {
    if (s->host && s->host->request_callback) {
      s->host->request_callback(s->host);
    }
  }
  return r;
}

const reaper::EmbedUI kEmbedExt = {&embedInlineEditor};

void openFloatingEditor(Plugin* s) {
  if (!s->host || !s->host->get_extension) return;
  const auto* gui = static_cast<const clap_host_gui_t*>(
      s->host->get_extension(s->host, CLAP_EXT_GUI));
  if (gui && gui->request_show) {
    gui->request_show(s->host);
  }
}

// --- Plugin lifecycle -------------------------------------------------------

bool pluginInit(const clap_plugin_t* p) {
  Plugin* s = self(p);
  if (s) s->hostTrack = suite::queryHostTrack(s->host);
  return true;
}

void pluginDestroy(const clap_plugin_t* p) { delete self(p); }

bool pluginActivate(const clap_plugin_t* p, double sampleRate, uint32_t,
                    uint32_t) {
  Plugin* s = self(p);
  s->sampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
  s->engine.prepare(static_cast<float>(s->sampleRate),
                    static_cast<float>(s->shared.get(P_OVERSAMPLE)));
  s->engine.setControls(s->shared);
  s->active.store(true, std::memory_order_relaxed);
  s->hostTrack = suite::queryHostTrack(s->host);

  if (!s->peerRegistered &&
      s->peer.registerSlot(static_cast<uint32_t>(s->shared.get(P_BUS) + 0.5),
                           kPluginName, kPeerPrefix) >= 0) {
    s->peerRegistered = true;
    s->peer.setTrackIdentity(s->hostTrack.name, s->hostTrack.key);
  }
  if (!s->peerRun.exchange(true)) {
    s->peerThread = std::thread([s] {
      int trackTicks = 0;
      while (s->peerRun.load(std::memory_order_relaxed)) {
        if (s->peerRegistered) {
          if (++trackTicks >= 25) {
            trackTicks = 0;
            if (s->host && s->host->request_callback) {
              s->host->request_callback(s->host);
            }
          }
          // Adopt remote writes before publishing so a stale value never
          // overwrites a newer remote request.  The 128-slot v6 peer prefix
          // carries the packed visible-control view (see peer_view.hpp).
          s->peerView.adopt(s->peer, s->shared);
          s->peerView.publish(s->peer, s->shared);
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
    s->peerView.reset();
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
  if (std::strcmp(id, CLAP_EXT_GUI) == 0) return &kGuiExt;
  if (std::strcmp(id, reaper::kExtensionId) == 0) return &kEmbedExt;
  return nullptr;
}

void pluginOnMainThread(const clap_plugin_t* p) {
  Plugin* s = self(p);
  s->hostTrack = suite::queryHostTrack(s->host);
  if (s->peerRegistered) {
    s->peer.setTrackIdentity(s->hostTrack.name, s->hostTrack.key);
  }
  if (s->openUiQueued.exchange(false, std::memory_order_relaxed)) {
    openFloatingEditor(s);
  }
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
  s->editor.setResourceDir(bundleResourceDir());
  s->editor.requestFlush = [s] {
    if (s->host && s->host->request_process) {
      s->host->request_process(s->host);
    }
  };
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

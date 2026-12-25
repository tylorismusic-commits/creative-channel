// Creative Channel Suite — minimal LV2 + LV2 UI host smoke test
// SPDX-License-Identifier: GPL-3.0-or-later
#include <lv2/core/lv2.h>
#include <lv2/ui/ui.h>

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <dlfcn.h>
#include <unistd.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "params.hpp"

namespace {
int gFailures = 0;
bool check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    ++gFailures;
  }
  return ok;
}

struct UiCtx {
  int writes = 0;
  uint32_t lastPort = 0;
  float lastValue = 0.0f;
};
void uiWrite(LV2UI_Handle, uint32_t port, uint32_t size, uint32_t,
             const void* buffer) {
  (void)size;
  (void)buffer;
  (void)port;
}
} // namespace

int main(int argc, char** argv) {
  const std::string bundle = argc > 1 ? argv[1] : "build";
  const std::string so = bundle + "/creative_channel.so";
  const std::string uiSo = bundle + "/creative_channel_ui.so";

  // ------------------------------------------------------------- plugin ---
  void* lib = dlopen(so.c_str(), RTLD_NOW | RTLD_LOCAL);
  if (!check(lib != nullptr, dlerror())) return 1;
  auto* descFn =
      reinterpret_cast<const LV2_Descriptor* (*)(uint32_t)>(dlsym(lib, "lv2_descriptor"));
  if (!check(descFn != nullptr, "lv2_descriptor")) return 1;
  const LV2_Descriptor* desc = descFn(0);
  if (!check(desc != nullptr, "descriptor 0")) return 1;
  std::printf("lv2: %s\n", desc->URI);

  LV2_Handle h = desc->instantiate(desc, 48000.0, bundle.c_str(), nullptr);
  if (!check(h != nullptr, "instantiate")) return 1;

  const uint32_t kAudio = 4;
  const uint32_t kFirstParam = kAudio;
  const uint32_t kScL = kFirstParam + ccs::P_COUNT;
  const uint32_t kScR = kScL + 1;
  const uint32_t kCompGr = kScR + 1;
  const uint32_t kGateGr = kCompGr + 1;
  const uint32_t kDeessGr = kCompGr + 2;
  const uint32_t kOutL = kCompGr + 3;
  const uint32_t kOutR = kCompGr + 4;
  const uint32_t kInL = kCompGr + 5;
  const uint32_t kInR = kCompGr + 6;
  const uint32_t kLatency = kCompGr + 7;
  const uint32_t kPorts = kLatency + 1;
  std::vector<float> ports(kPorts, 0.0f);
  for (uint32_t p = 0; p < ccs::P_COUNT; ++p) {
    ports[kFirstParam + p] = static_cast<float>(ccs::spec(p).def);
  }
  constexpr int kFrames = 512;
  std::vector<float> inL(kFrames), inR(kFrames), outL(kFrames), outR(kFrames);
  for (uint32_t p = 0; p < kPorts; ++p) {
    void* data = &ports[p];
    if (p == 0) data = inL.data();
    else if (p == 1) data = inR.data();
    else if (p == 2) data = outL.data();
    else if (p == 3) data = outR.data();
    desc->connect_port(h, p, data);
  }
  if (desc->activate) desc->activate(h);
  float peak = 0.0f;
  bool finite = true;
  for (int block = 0; block < 8; ++block) {
    for (int i = 0; i < kFrames; ++i) {
      const float v = 0.2f * std::sin(2.0f * 3.14159265f * 440.0f *
                                      (block * kFrames + i) / 48000.0f);
      inL[static_cast<size_t>(i)] = v;
      inR[static_cast<size_t>(i)] = v;
    }
    desc->run(h, kFrames);
    for (int i = 0; i < kFrames; ++i) {
      if (!std::isfinite(outL[static_cast<size_t>(i)]) ||
          !std::isfinite(outR[static_cast<size_t>(i)])) {
        finite = false;
      }
      peak = std::max(peak, std::fabs(outL[static_cast<size_t>(i)]));
    }
  }
  check(finite, "finite LV2 audio output");
  check(peak > 1e-4f, "non-silent LV2 output");
  std::printf("lv2: peak %.4f latency port %.0f comp_gr %.1f\n", peak,
              ports[kLatency], ports[kCompGr]);
  check(std::fabs(ports[kLatency] - 45.0f) < 0.5f, "4x latency reported");
  if (desc->deactivate) desc->deactivate(h);
  desc->cleanup(h);
  dlclose(lib);

  // ------------------------------------------------------------- UI ------
  Display* dpy = XOpenDisplay(nullptr);
  if (!dpy) {
    std::printf("lv2_ui: skipped (no display)\n");
    std::printf("creative_channel_lv2_host: %s\n",
                gFailures == 0 ? "ok" : "FAILED");
    return gFailures == 0 ? 0 : 1;
  }
  void* uilib = dlopen(uiSo.c_str(), RTLD_NOW | RTLD_LOCAL);
  if (!check(uilib != nullptr, dlerror())) return 1;
  auto* uiDescFn = reinterpret_cast<const LV2UI_Descriptor* (*)(uint32_t)>(
      dlsym(uilib, "lv2ui_descriptor"));
  if (!check(uiDescFn != nullptr, "lv2ui_descriptor")) return 1;
  const LV2UI_Descriptor* uiDesc = uiDescFn(0);
  if (!check(uiDesc != nullptr, "ui descriptor")) return 1;
  const Window win = XCreateSimpleWindow(dpy, DefaultRootWindow(dpy), 0, 0,
                                         400, 300, 0, 0, 0);
  XMapWindow(dpy, win);
  XFlush(dpy);
  LV2UI_Widget widget = nullptr;
  const LV2_Feature parentFeature{LV2_UI__parent,
                                  reinterpret_cast<void*>(
                                      static_cast<uintptr_t>(win))};
  UiCtx ctx;
  const LV2_Feature* features[] = {&parentFeature, nullptr};
  LV2UI_Handle uh = uiDesc->instantiate(
      uiDesc, desc->URI, bundle.c_str(), uiWrite, &ctx, &widget, features);
  if (check(uh != nullptr, "ui instantiate")) {
    const auto* idle = static_cast<const LV2UI_Idle_Interface*>(
        uiDesc->extension_data(LV2_UI__idleInterface));
    if (check(idle != nullptr, "ui idle interface")) {
      for (int i = 0; i < 20; ++i) {
        idle->idle(uh);
        usleep(15000);
      }
      // The UI creates its X11 window as a child of the parent; copy it to a
      // pixmap and check that it actually painted (not black).
      XSync(dpy, False);
      Window root = 0, par = 0, *kids = nullptr;
      unsigned nkids = 0;
      if (XQueryTree(dpy, win, &root, &par, &kids, &nkids) && nkids > 0) {
        const Window child = kids[0];
        XWindowAttributes wa{};
        XGetWindowAttributes(dpy, child, &wa);
        if (wa.width > 0 && wa.height > 0) {
          Pixmap pm = XCreatePixmap(dpy, child, wa.width, wa.height, wa.depth);
          GC gc = XCreateGC(dpy, pm, 0, nullptr);
          XCopyArea(dpy, child, pm, gc, 0, 0, wa.width, wa.height, 0, 0);
          XSync(dpy, False);
          XImage* img = XGetImage(dpy, pm, 0, 0, wa.width, wa.height,
                                  AllPlanes, ZPixmap);
          long nonblack = 0;
          if (img) {
            for (int y = 0; y < wa.height; y += 6) {
              for (int x = 0; x < wa.width; x += 6) {
                if ((XGetPixel(img, x, y) & 0xffffff) != 0) ++nonblack;
              }
            }
            XDestroyImage(img);
          }
          XFreeGC(dpy, gc);
          XFreePixmap(dpy, pm);
          if (kids) XFree(kids);
          check(nonblack > 100, "LV2 UI paints non-black content");
          std::printf("lv2_ui: painted samples %ld\n", nonblack);
        }
      }
    }
    // Simulate automation arriving on a parameter port.
    float v = 0.8f;
    uiDesc->port_event(uh, kFirstParam + ccs::P_INPUT, sizeof(float), 0, &v);
    if (idle) idle->idle(uh);
    uiDesc->cleanup(uh);
  }
  XDestroyWindow(dpy, win);
  XCloseDisplay(dpy);
  dlclose(uilib);
  std::printf("creative_channel_lv2_host: %s\n",
              gFailures == 0 ? "ok" : "FAILED");
  return gFailures == 0 ? 0 : 1;
}

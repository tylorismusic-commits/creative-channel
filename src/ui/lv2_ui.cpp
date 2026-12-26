// Creative Channel Suite — LV2 UI (X11 + Cairo)
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The host owns the widget size; the 760x1180 panel is letterboxed into what
// we are given (keeping aspect) and redrawn in the idle callback.  Edits call
// the LV2 write function; port events feed automation and meters back in.
#include <lv2/ui/ui.h>

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo-xlib.h>
#include <poll.h>

#include <cmath>
#include <cstring>
#include <string>

#include "params.hpp"
#include "ui/geometry.hpp"
#include "ui/panel.hpp"

namespace {

constexpr const char* kUiUri =
    "https://github.com/tylorismusic-commits/creative-channel#ui";
constexpr uint32_t kFirstParam = 4;
constexpr uint32_t kCompGrPort = kFirstParam + ccs::P_COUNT + 2;
constexpr uint32_t kGateGrPort = kCompGrPort + 1;
constexpr uint32_t kDeessGrPort = kCompGrPort + 2;
constexpr uint32_t kOutPeakLPort = kCompGrPort + 3;
constexpr uint32_t kOutPeakRPort = kCompGrPort + 4;

struct Ui {
  LV2UI_Write_Function write = nullptr;
  LV2UI_Controller controller = nullptr;
  const LV2UI_Resize* hostResize = nullptr;
  Display* dpy = nullptr;
  Window win = 0;
  int width = 0;
  int height = 0;
  double scale = 1.0;
  cairo_surface_t* windowSurface = nullptr;
  cairo_t* wcr = nullptr;
  cairo_surface_t* backing = nullptr;
  cairo_t* cr = nullptr;
  cairo_format_t format = CAIRO_FORMAT_ARGB32;

  ccs::Shared shared;
  ccs::ui::Panel panel;
  ccs::ui::PanelState state;
  double lastSent[ccs::P_COUNT] = {};
  bool dirty = true;

  void rebuild() {
    if (cr) cairo_destroy(cr);
    if (backing) cairo_surface_destroy(backing);
    backing = cairo_image_surface_create(format, width, height);
    cr = cairo_create(backing);
  }

  void draw() {
    if (!cr) return;
    cairo_save(cr);
    cairo_set_source_rgb(cr, 0.02, 0.02, 0.03);
    cairo_paint(cr);
    cairo_translate(cr, (width - ccs::ui::kBaseWidth * scale) * 0.5,
                    (height - ccs::ui::kBaseHeight * scale) * 0.5);
    cairo_scale(cr, scale, scale);
    panel.draw(cr, shared, state);
    cairo_restore(cr);
    cairo_surface_flush(backing);
    // Blit through the window-surface context: painting the backing surface
    // onto its own context never reaches the X11 window (black UI).
    if (wcr) {
      cairo_set_operator(wcr, CAIRO_OPERATOR_SOURCE);
      cairo_set_source_surface(wcr, backing, 0, 0);
      cairo_paint(wcr);
      cairo_surface_flush(windowSurface);
    }
    XFlush(dpy);
  }

  void flushParams() {
    for (uint32_t p = 0; p < ccs::P_COUNT; ++p) {
      const double v = shared.get(p);
      if (v != lastSent[p]) {
        lastSent[p] = v;
        const float f = static_cast<float>(v);
        if (write) write(controller, kFirstParam + p, sizeof(float), 0, &f);
      }
    }
  }

  int idle() {
    // X events.
    while (XPending(dpy) > 0) {
      XEvent ev{};
      XNextEvent(dpy, &ev);
      switch (ev.type) {
        case Expose:
          dirty = true;
          break;
        case ConfigureNotify: {
          const int nw = ev.xconfigure.width;
          const int nh = ev.xconfigure.height;
          if (nw != width || nh != height) {
            width = nw;
            height = nh;
            cairo_xlib_surface_set_size(windowSurface, width, height);
            scale = std::max(ccs::ui::kMinScale,
                             std::min(ccs::ui::kMaxScale,
                                      std::min(static_cast<double>(width) /
                                                   ccs::ui::kBaseWidth,
                                               static_cast<double>(height) /
                                                   ccs::ui::kBaseHeight)));
            rebuild();
            dirty = true;
          }
          break;
        }
        case ButtonPress: {
          const double lx = (ev.xbutton.x -
                             (width - ccs::ui::kBaseWidth * scale) * 0.5) / scale;
          const double ly = (ev.xbutton.y -
                             (height - ccs::ui::kBaseHeight * scale) * 0.5) / scale;
          if (ev.xbutton.button == 4 || ev.xbutton.button == 5) {
            if (panel.wheel(shared, state, lx, ly,
                            ev.xbutton.button == 4 ? 1.0 : -1.0)) {
              dirty = true;
              flushParams();
            }
            break;
          }
          if (panel.mouseDown(shared, state, lx, ly,
                              ev.xbutton.button == 3 ? 3 : 1)) {
            dirty = true;
            flushParams();
          }
          break;
        }
        case ButtonRelease:
          if (panel.mouseUp(state)) {
            dirty = true;
            flushParams();
          }
          break;
        case MotionNotify: {
          const double lx = (ev.xmotion.x -
                             (width - ccs::ui::kBaseWidth * scale) * 0.5) / scale;
          const double ly = (ev.xmotion.y -
                             (height - ccs::ui::kBaseHeight * scale) * 0.5) / scale;
          if (panel.mouseMove(shared, state, lx, ly)) {
            dirty = true;
            flushParams();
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
          if (cp && panel.key(shared, state, cp)) {
            dirty = true;
            flushParams();
          }
          break;
        }
        default:
          break;
      }
    }
    if (dirty) {
      dirty = false;
      draw();
    }
    return 0;
  }
};

LV2UI_Handle uiInstantiate(const LV2UI_Descriptor*, const char*,
                           const char* bundlePath, LV2UI_Write_Function write,
                           LV2UI_Controller controller, LV2UI_Widget* widget,
                           const LV2_Feature* const* features) {
  void* parent = nullptr;
  const LV2UI_Resize* hostResize = nullptr;
  const float* scaleHint = nullptr;
  for (const LV2_Feature* const* f = features; f && *f; ++f) {
    if (!std::strcmp((*f)->URI, LV2_UI__parent)) {
      parent = (*f)->data;
    } else if (!std::strcmp((*f)->URI, LV2_UI__resize)) {
      hostResize = static_cast<const LV2UI_Resize*>(f[0]->data);
    } else if (!std::strcmp((*f)->URI, LV2_UI__scaleFactor)) {
      scaleHint = static_cast<const float*>(f[0]->data);
    }
  }
  auto* ui = new Ui();
  ui->write = write;
  ui->controller = controller;
  ui->hostResize = hostResize;
  ui->dpy = XOpenDisplay(nullptr);
  if (!ui->dpy) {
    delete ui;
    return nullptr;
  }
  const int screen = DefaultScreen(ui->dpy);
  ui->scale = scaleHint && *scaleHint > 0.0f
                  ? ccs::ui::clampScale(*scaleHint)
                  : 1.0;
  const ccs::ui::UiSize initial = ccs::ui::sizeForScale(ui->scale);
  ui->width = static_cast<int>(initial.width);
  ui->height = static_cast<int>(initial.height);
  const Window parentWindow =
      parent ? static_cast<Window>(reinterpret_cast<uintptr_t>(parent))
             : RootWindow(ui->dpy, screen);
  XSetWindowAttributes attrs{};
  attrs.background_pixel = BlackPixel(ui->dpy, screen);
  attrs.event_mask = ExposureMask | ButtonPressMask | ButtonReleaseMask |
                     PointerMotionMask | Button1MotionMask | ButtonMotionMask |
                     KeyPressMask | StructureNotifyMask;
  ui->win = XCreateWindow(ui->dpy, parentWindow, 0, 0, ui->width, ui->height,
                          0, CopyFromParent, InputOutput, CopyFromParent,
                          CWBackPixel | CWEventMask, &attrs);
  XStoreName(ui->dpy, ui->win, "Creative Channel Suite");
  {
    const ccs::ui::UiSize minSize =
        ccs::ui::sizeForScale(ccs::ui::kMinScale);
    const ccs::ui::UiSize maxSize =
        ccs::ui::sizeForScale(ccs::ui::kMaxScale);
    XSizeHints hints{};
    hints.flags = PMinSize | PMaxSize | PBaseSize | PWinGravity;
    hints.min_width = static_cast<int>(minSize.width);
    hints.min_height = static_cast<int>(minSize.height);
    hints.max_width = static_cast<int>(maxSize.width);
    hints.max_height = static_cast<int>(maxSize.height);
    hints.base_width = static_cast<int>(ccs::ui::kBaseWidth);
    hints.base_height = static_cast<int>(ccs::ui::kBaseHeight);
    hints.win_gravity = NorthWestGravity;
    XSetWMNormalHints(ui->dpy, ui->win, &hints);
  }
  ui->format = DefaultDepth(ui->dpy, screen) == 32 ? CAIRO_FORMAT_ARGB32
                                                   : CAIRO_FORMAT_RGB24;
  ui->windowSurface = cairo_xlib_surface_create(
      ui->dpy, ui->win, DefaultVisual(ui->dpy, screen), ui->width, ui->height);
  ui->wcr = cairo_create(ui->windowSurface);
  ui->rebuild();
  ui->panel.loadFont(bundlePath ? bundlePath : ".");
  for (uint32_t p = 0; p < ccs::P_COUNT; ++p) {
    ui->lastSent[p] = ui->shared.get(p);
  }
  XMapRaised(ui->dpy, ui->win);
  XFlush(ui->dpy);
  if (ui->hostResize && ui->hostResize->ui_resize) {
    ui->hostResize->ui_resize(ui->hostResize->handle, ui->width, ui->height);
  }
  *widget = reinterpret_cast<LV2UI_Widget>(static_cast<uintptr_t>(ui->win));
  return ui;
}

void uiCleanup(LV2UI_Handle handle) {
  auto* ui = static_cast<Ui*>(handle);
  if (ui->wcr) cairo_destroy(ui->wcr);
  if (ui->cr) cairo_destroy(ui->cr);
  if (ui->backing) cairo_surface_destroy(ui->backing);
  if (ui->windowSurface) cairo_surface_destroy(ui->windowSurface);
  if (ui->dpy) {
    XDestroyWindow(ui->dpy, ui->win);
    XCloseDisplay(ui->dpy);
  }
  delete ui;
}

void uiPortEvent(LV2UI_Handle handle, uint32_t port, uint32_t size,
                 uint32_t format, const void* buffer) {
  auto* ui = static_cast<Ui*>(handle);
  if (format != 0 || size != sizeof(float) || !buffer) {
    return;
  }
  const float v = *static_cast<const float*>(buffer);
  if (port >= kFirstParam && port < kFirstParam + ccs::P_COUNT) {
    const uint32_t p = port - kFirstParam;
    ui->shared.setFromHost(p, static_cast<double>(v));
    ui->lastSent[p] = ui->shared.get(p);
    ui->dirty = true;
    return;
  }
  switch (port) {
    case kCompGrPort: ui->shared.compGrDb.store(v); break;
    case kGateGrPort: ui->shared.gateGrDb.store(v); break;
    case kDeessGrPort: ui->shared.deessGrDb.store(v); break;
    case kOutPeakLPort: ui->shared.outPeakLDb.store(v); break;
    case kOutPeakRPort: ui->shared.outPeakRDb.store(v); break;
    default: break;
  }
  ui->dirty = true;
}

int uiIdle(LV2UI_Handle handle) { return static_cast<Ui*>(handle)->idle(); }

const LV2UI_Idle_Interface kIdleInterface = {uiIdle};

const void* uiExtensionData(const char* uri) {
  if (uri && !std::strcmp(uri, LV2_UI__idleInterface)) {
    return &kIdleInterface;
  }
  return nullptr;
}

const LV2UI_Descriptor kUiDescriptor = {kUiUri, uiInstantiate, uiCleanup,
                                        uiPortEvent, uiExtensionData};

} // namespace

LV2_SYMBOL_EXPORT const LV2UI_Descriptor* lv2ui_descriptor(uint32_t index) {
  return index == 0 ? &kUiDescriptor : nullptr;
}

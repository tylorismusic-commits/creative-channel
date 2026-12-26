// Creative Channel Suite — REAPER TCP/MCP embedded strip
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Purpose-built vertical strip for the REAPER mixer (MCP) and track panel
// (TCP): a dark header, then INPUT/COLOUR, GATE, COMPRESSOR, DE-ESS/THD,
// EQUALISER and OUTPUT modules that follow the active colour, compressor and
// EQ picks.  At mixer width the strip is a single scrollable column with
// large controls, labels and live values; at 140 px and wider it uses the
// three-column grid.
#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <cairo.h>

#include "clap/embedded_layout.hpp"
#include "clap/reaper_embed.hpp"
#include "params.hpp"
#include "ui/skins.hpp"
#include "value_text.hpp"

namespace ccs {

namespace embed_detail {

struct Rgb {
  double r, g, b;
};
constexpr Rgb kBg{0.075, 0.088, 0.112};
constexpr Rgb kBox{0.118, 0.133, 0.165};
constexpr Rgb kBoxHi{0.145, 0.165, 0.205};
constexpr Rgb kEdge{0.235, 0.27, 0.33};
constexpr Rgb kText{0.90, 0.89, 0.85};
constexpr Rgb kDim{0.58, 0.62, 0.68};
constexpr Rgb kAccent{0.93, 0.66, 0.22};
constexpr Rgb kGreen{0.47, 0.78, 0.42};
constexpr Rgb kRed{0.85, 0.36, 0.30};
constexpr Rgb kBlue{0.38, 0.58, 0.86};
constexpr double kPi = 3.14159265358979323846;

inline void setRgb(cairo_t* cr, Rgb c, double a = 1.0) {
  cairo_set_source_rgba(cr, c.r, c.g, c.b, a);
}
inline Rgb mix(Rgb a, Rgb b, double t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
          a.b + (b.b - a.b) * t};
}
inline double clamp01(double v) { return std::max(0.0, std::min(1.0, v)); }
inline void roundRect(cairo_t* cr, double x, double y, double w, double h,
                      double r) {
  r = std::min(r, std::min(w, h) * 0.5);
  cairo_new_sub_path(cr);
  cairo_arc(cr, x + w - r, y + r, r, -kPi / 2, 0);
  cairo_arc(cr, x + w - r, y + h - r, r, 0, kPi / 2);
  cairo_arc(cr, x + r, y + h - r, r, kPi / 2, kPi);
  cairo_arc(cr, x + r, y + r, r, kPi, 3 * kPi / 2);
  cairo_close_path(cr);
}
inline double knobAngle(double f) {
  return (135.0 + 270.0 * clamp01(f)) * kPi / 180.0;
}
inline bool isToggle(uint32_t p) {
  const ParamSpec& s = spec(p);
  if (s.toggled) return true;
  if (s.stepped && s.labels.count == 2 && p != P_COLOR_AMOUNT) return true;
  return false;
}
inline bool isSelect(uint32_t p) {
  if (isToggle(p)) return false;
  const ParamSpec& s = spec(p);
  return s.stepped &&
         (s.labels.count > 2 || (s.labels.count == 0 && s.max - s.min > 1.5));
}
inline uint32_t pickerParam(int bay) {
  return bay == 0 ? P_COLOR_MODEL : (bay == 1 ? P_COMP_MODEL : P_EQ_TYPE);
}
inline int pickerCount(int bay) {
  return bay == 0 ? kColourModelCount : (bay == 1 ? kCompModelCount : kEqModelCount);
}
inline const char* pickerCurrentName(const Shared& s, int bay) {
  return bay == 0 ? kColourModelNames[s.colourModel()]
         : bay == 1 ? kCompModelNames[s.compModel()]
                    : kEqModelNames[s.eqModel()];
}

inline void text(cairo_t* cr, cairo_font_face_t* font, double x, double y,
                 double size, Rgb c, const std::string& t, int align = 0) {
  cairo_set_font_face(cr, font);
  cairo_set_font_size(cr, size);
  setRgb(cr, c);
  cairo_text_extents_t te{};
  cairo_text_extents(cr, t.c_str(), &te);
  double tx = x;
  if (align == 0) tx = x - te.x_advance * 0.5;
  else if (align == 1) tx = x - te.x_advance;
  cairo_new_path(cr);
  cairo_move_to(cr, tx, y);
  cairo_show_text(cr, t.c_str());
  cairo_new_path(cr);
}

inline std::string fit(cairo_t* cr, const std::string& in, double maxW) {
  cairo_text_extents_t te{};
  cairo_text_extents(cr, in.c_str(), &te);
  if (te.x_advance <= maxW) return in;
  std::string out = in;
  while (out.size() > 1) {
    out.pop_back();
    cairo_text_extents(cr, (out + "..").c_str(), &te);
    if (te.x_advance <= maxW) return out + "..";
  }
  return out;
}

inline std::string upper(std::string s) {
  for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return s;
}
inline Rgb toRgb(ui::Rgb c) { return {c.r, c.g, c.b}; }
inline const ui::Skin& skinForCell(const embed::Cell& c, const Shared& s) {
  if (c.bay == 0) return ui::colourSkin(s.colourModel());
  if (c.bay == 1) return ui::compSkin(s.compModel());
  if (c.bay == 2) return ui::eqSkin(s.eqModel());
  return ui::kStripSkin;
}

} // namespace embed_detail

class EmbeddedPanel {
public:
  EmbeddedPanel() {
    fallback_ = cairo_toy_font_face_create(
        "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    font_ = fallback_;
  }
  ~EmbeddedPanel() {
    if (font_ && font_ != fallback_) cairo_font_face_destroy(font_);
    if (fallback_) cairo_font_face_destroy(fallback_);
  }
  EmbeddedPanel(const EmbeddedPanel&) = delete;
  EmbeddedPanel& operator=(const EmbeddedPanel&) = delete;

  bool consumeOpenUi() {
    const bool v = openRequested_;
    openRequested_ = false;
    return v;
  }

  void reset() {
    viewW_ = viewH_ = 0.0;
    scrollY_ = 0.0;
    dragParam_ = -1;
    dragCell_ = -1;
    scrollDrag_ = false;
    openRequested_ = false;
  }

  reaper::INT_PTR handle(Shared& shared, int msg, void* p1, void* p2) {
    switch (msg) {
      case reaper::WM_IS_SUPPORTED:
      case reaper::WM_NOBORDER:
      case reaper::WM_SETCURSOR:
        return 1;
      case reaper::WM_CREATE:
        return 0;
      case reaper::WM_DESTROY:
        reset();
        return 0;
      case reaper::WM_HITTEST:
        return 0;
      case reaper::WM_GETMINMAXINFO:
        return sizeHints(p2);
      case reaper::WM_PAINT:
        return paint(shared, p1, p2);
      default:
        break;
    }
    if (msg >= reaper::WM_MOUSEMOVE && msg <= reaper::WM_MOUSEWHEEL) {
      return mouse(shared, msg, p2);
    }
    return 0;
  }

private:
  reaper::INT_PTR sizeHints(void* p2) const {
    auto* hints = static_cast<reaper::SizeHints*>(p2);
    if (!hints) return 0;
    const int context = hints->flags & 15;
    if (context == 2) {  // MCP
      hints->preferred_aspect = 5461;  // 1:12
      hints->minimum_aspect = 3277;    // 1:20
    } else if (context == 1) {  // TCP
      hints->preferred_aspect = 16384;  // 1:4
      hints->minimum_aspect = 10922;    // 1:6
    } else {
      hints->preferred_aspect = 13107;
      hints->minimum_aspect = 9362;
    }
    hints->min_width = 40;
    hints->min_height = 20;
    hints->max_width = 360;
    hints->max_height = 1600;
    return 1;
  }

  // --- geometry helpers ----------------------------------------------------
  void syncView(const Shared& s, double W, double H) {
    if (viewW_ == W && viewH_ == H && layout_.width == W &&
        colour_ == s.colourModel() && comp_ == s.compModel() &&
        eq_ == s.eqModel()) {
      return;
    }
    viewW_ = W;
    viewH_ = H;
    colour_ = s.colourModel();
    comp_ = s.compModel();
    eq_ = s.eqModel();
    layout_ = embed::buildLayout(W, H, s);
    scrollY_ = std::max(0.0, std::min(scrollY_, maxScroll()));
    dragParam_ = -1;
    dragCell_ = -1;
    scrollDrag_ = false;
  }
  double maxScroll() const {
    return std::max(0.0, layout_.height - viewH_);
  }
  bool scrollNeeded() const { return layout_.height > viewH_ + 0.5; }
  double scrollbarW() const {
    return embed::clampd(viewW_ * 0.10, 8.0, 12.0);
  }
  embed::Rect scrollTrack() const {
    const double w = scrollbarW();
    return {viewW_ - w - 1.0, 3.0, w, std::max(1.0, viewH_ - 6.0)};
  }
  embed::Rect scrollThumb() const {
    const embed::Rect t = scrollTrack();
    const double total = std::max(layout_.height, viewH_);
    const double th = std::max(24.0, t.h * (viewH_ / std::max(1.0, total)));
    const double maxY = std::max(0.0, t.h - th);
    const double my = maxScroll() > 0.0 ? maxScroll() : 1.0;
    const double ty = t.y + maxY * embed_detail::clamp01(scrollY_ / my);
    return {t.x, ty, t.w, std::min(th, t.h)};
  }
  static bool inRect(const embed::Rect& r, double x, double y) {
    return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
  }

  // --- painting ------------------------------------------------------------
  reaper::INT_PTR paint(Shared& shared, void* p1, void* p2) {
    auto* bmp = static_cast<reaper::IBitmap*>(p1);
    auto* info = static_cast<reaper::DrawInfo*>(p2);
    if (!bmp || !info) return 0;
    const int W = info->width;
    const int H = info->height;
    if (W <= 0 || H <= 0) return 0;
    if (bmp->getWidth() != W || bmp->getHeight() != H) {
      bmp->resize(W, H);
    }
    syncView(shared, static_cast<double>(W), static_cast<double>(H));
    cairo_surface_t* surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, W, H);
    cairo_t* cr = cairo_create(surf);
    cairo_set_source_rgb(cr, embed_detail::kBg.r, embed_detail::kBg.g,
                         embed_detail::kBg.b);
    cairo_paint(cr);
    drawBackground(cr);
    drawHeader(cr, shared);
    drawSections(cr, shared);
    for (const embed::Cell& c : layout_.cells) {
      drawCell(cr, shared, c);
    }
    drawMeters(cr, shared);
    drawScrollbar(cr);
    cairo_destroy(cr);
    cairo_surface_flush(surf);
    const int stride = cairo_image_surface_get_stride(surf);
    const unsigned char* data = cairo_image_surface_get_data(surf);
    unsigned int* bits = bmp->getBits();
    const int rowSpan = bmp->getRowSpan();
    if (bits && data) {
      for (int yy = 0; yy < H; ++yy) {
        std::memcpy(bits + static_cast<size_t>(yy) * rowSpan,
                    data + static_cast<size_t>(yy) * stride,
                    static_cast<size_t>(W) * 4);
      }
    }
    cairo_surface_destroy(surf);
    return 1;
  }

  void drawBackground(cairo_t* cr) {
    cairo_pattern_t* pat = cairo_pattern_create_linear(0, 0, 0, viewH_);
    cairo_pattern_add_color_stop_rgb(pat, 0.0, 0.095, 0.11, 0.14);
    cairo_pattern_add_color_stop_rgb(pat, 1.0, 0.055, 0.065, 0.085);
    cairo_rectangle(cr, 0, 0, viewW_, viewH_);
    cairo_set_source(cr, pat);
    cairo_fill(cr);
    cairo_pattern_destroy(pat);
  }

  void drawHeader(cairo_t* cr, const Shared& shared) {
    const auto& L = layout_;
    const double cx = L.powerRect.x + L.powerRect.w * 0.5;
    const double cy = L.powerRect.y + L.powerRect.h * 0.5;
    const double r = L.powerRect.w * 0.36;
    const bool on = shared.get(P_ENABLED) > 0.5;
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, r, 0, 2 * embed_detail::kPi);
    embed_detail::setRgb(cr, on ? embed_detail::kGreen : embed_detail::kRed,
                         on ? 0.95 : 0.55);
    cairo_fill(cr);
    // BUS pill.
    const int bus = static_cast<int>(std::lround(shared.get(P_BUS)));
    char busText[16] = "BUS OFF";
    if (bus > 0) std::snprintf(busText, sizeof(busText), "BUS %c", 'A' + std::min(bus - 1, 7));
    const embed::Rect& b = L.busRect;
    embed_detail::roundRect(cr, b.x, b.y, b.w, b.h, b.h * 0.5);
    embed_detail::setRgb(cr, bus > 0 ? embed_detail::kAccent
                                     : embed_detail::Rgb{0.18, 0.20, 0.25});
    cairo_fill(cr);
    embed_detail::text(cr, font_, b.x + b.w * 0.5, b.y + b.h * 0.70,
                       std::max(7.0, b.h * 0.5),
                       bus > 0 ? embed_detail::Rgb{0.08, 0.07, 0.05}
                               : embed_detail::kDim,
                       busText, 0);
    // Title between the power button and the bus pill.
    const double tx = (L.powerRect.x + L.powerRect.w + b.x) * 0.5;
    const double avail = b.x - (L.powerRect.x + L.powerRect.w) - 6.0;
    if (avail > 40.0) {
      embed_detail::text(cr, font_, tx, cy + std::max(3.0, L.headH * 0.14),
                         std::clamp(L.headH * 0.36, 9.0, 13.0),
                         embed_detail::kText,
                         embed_detail::fit(cr, "CREATIVE CHANNEL SUITE", avail),
                         0);
    }
  }

  void drawSections(cairo_t* cr, const Shared& shared) {
    for (const embed::Section& s : layout_.sections) {
      const ui::Skin* baySkin = nullptr;
      if (std::strcmp(s.title, "INPUT / COLOUR") == 0) {
        baySkin = &ui::colourSkin(shared.colourModel());
      } else if (std::strcmp(s.title, "COMPRESSOR") == 0) {
        baySkin = &ui::compSkin(shared.compModel());
      } else if (std::strcmp(s.title, "EQUALISER") == 0) {
        baySkin = &ui::eqSkin(shared.eqModel());
      }
      embed_detail::roundRect(cr, s.x, s.y, s.w, s.h, 5.0);
      embed_detail::Rgb top = embed_detail::kBoxHi;
      embed_detail::Rgb bot = embed_detail::kBox;
      embed_detail::Rgb title = embed_detail::kAccent;
      if (baySkin) {
        top = embed_detail::mix(top, embed_detail::toRgb(baySkin->bodyTop), 0.6);
        bot = embed_detail::mix(bot, embed_detail::toRgb(baySkin->bodyBottom), 0.6);
        title = embed_detail::toRgb(baySkin->lightFace ? baySkin->legend
                                                       : baySkin->accent);
      }
      cairo_pattern_t* pat = cairo_pattern_create_linear(0, s.y, 0, s.y + s.h);
      cairo_pattern_add_color_stop_rgb(pat, 0.0, top.r, top.g, top.b);
      cairo_pattern_add_color_stop_rgb(pat, 1.0, bot.r, bot.g, bot.b);
      cairo_set_source(cr, pat);
      cairo_fill_preserve(cr);
      cairo_pattern_destroy(pat);
      embed_detail::setRgb(cr, embed_detail::kEdge, 0.85);
      cairo_set_line_width(cr, 1.0);
      cairo_stroke(cr);
      embed_detail::text(cr, font_, s.x + 6.0, s.y + 11.5,
                         std::clamp(viewW_ * 0.032, 7.5, 10.0), title, s.title, 2);
    }
  }

  void drawCell(cairo_t* cr, const Shared& shared, const embed::Cell& c) {
    const double y = c.y - scrollY_;
    if (y + c.h < -4.0 || y > viewH_ + 4.0) {
      return;  // clipped by the viewport
    }
    if (c.kind == embed::Kind::Knob) {
      drawKnob(cr, shared, c, y);
    } else if (c.kind == embed::Kind::Fader) {
      drawFader(cr, shared, c, y);
    } else {
      drawPill(cr, shared, c, y);
    }
  }

  void drawKnob(cairo_t* cr, const Shared& shared, const embed::Cell& c,
                double y) {
    cairo_new_path(cr);
    const uint32_t param = c.param;
    const ParamSpec& s = spec(param);
    const double v = shared.get(param);
    const double frac = embed_detail::clamp01(
        (v - s.min) / std::max(1e-9, s.max - s.min));
    const std::string val = formatParamValue(shared, param, v);
    const std::string lab =
        embed_detail::upper(c.label ? c.label : s.name);
    const ui::Skin& sk = embed_detail::skinForCell(c, shared);
    const embed_detail::Rgb legend = embed_detail::toRgb(sk.legend);
    const embed_detail::Rgb dim = embed_detail::toRgb(sk.legendDim);

    if (layout_.listMode) {
      // Large knob on the left, label and live value on the right.
      const double r = std::clamp(c.h * 0.30, 9.0, 15.0);
      const double cx = c.x + r + 5.0;
      const double cy = y + c.h * 0.5;
      drawKnobBody(cr, cx, cy, r, frac, sk);
      const double tx = cx + r + 7.0;
      const double tw = c.x + c.w - tx - 2.0;
      embed_detail::text(cr, font_, tx, cy - 1.5,
                         std::clamp(c.h * 0.26, 8.0, 11.5), dim,
                         embed_detail::fit(cr, lab, tw), 2);
      embed_detail::text(cr, font_, tx, cy + std::clamp(c.h * 0.30, 9.0, 13.0),
                         std::clamp(c.h * 0.28, 8.5, 12.0),
                         embed_detail::toRgb(sk.accent),
                         embed_detail::fit(cr, val, tw), 2);
      return;
    }
    // Grid mode: knob centred, label + value underneath.
    const double r = std::clamp(std::min(c.h * 0.30, c.w * 0.30), 8.0, 15.0);
    const double cx = c.x + c.w * 0.5;
    const double cy = y + c.h * 0.36;
    drawKnobBody(cr, cx, cy, r, frac, sk);
    embed_detail::text(cr, font_, cx, y + c.h - 10.0,
                       std::clamp(c.w * 0.11, 7.0, 9.0), dim,
                       embed_detail::fit(cr, lab, c.w - 2.0), 0);
    embed_detail::text(cr, font_, cx, y + c.h - 0.5,
                       std::clamp(c.w * 0.115, 7.5, 9.5), legend,
                       embed_detail::fit(cr, val, c.w - 2.0), 0);
  }

  void drawKnobBody(cairo_t* cr, double cx, double cy, double r, double frac,
                    const ui::Skin& sk) {
    cairo_new_path(cr);
    const double a0 = 135.0 * embed_detail::kPi / 180.0;
    const double a1 = 405.0 * embed_detail::kPi / 180.0;
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_width(cr, std::max(2.2, r * 0.24));
    cairo_arc(cr, cx, cy, r, a0, a1);
    embed_detail::setRgb(
        cr, embed_detail::mix(embed_detail::toRgb(sk.bodyBottom),
                              {0.0, 0.0, 0.0}, 0.4), 0.95);
    cairo_stroke(cr);
    cairo_arc(cr, cx, cy, r, a0, a0 + (a1 - a0) * frac);
    embed_detail::setRgb(cr, embed_detail::toRgb(sk.accent));
    cairo_stroke(cr);
    const embed_detail::Rgb cap = embed_detail::toRgb(sk.knobCap);
    cairo_pattern_t* pat = cairo_pattern_create_radial(
        cx - r * 0.3, cy - r * 0.35, r * 0.12, cx, cy, r * 0.84);
    const auto hi = embed_detail::mix(cap, {1, 1, 1}, 0.28);
    const auto lo = embed_detail::mix(cap, {0, 0, 0}, 0.38);
    cairo_pattern_add_color_stop_rgb(pat, 0.0, hi.r, hi.g, hi.b);
    cairo_pattern_add_color_stop_rgb(pat, 0.65, cap.r, cap.g, cap.b);
    cairo_pattern_add_color_stop_rgb(pat, 1.0, lo.r, lo.g, lo.b);
    cairo_arc(cr, cx, cy, r * 0.84, 0, 2 * embed_detail::kPi);
    cairo_set_source(cr, pat);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(pat);
    embed_detail::setRgb(cr, embed_detail::toRgb(sk.knobEdge));
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    const double ang = a0 + (a1 - a0) * frac;
    cairo_move_to(cr, cx + std::cos(ang) * r * 0.30, cy + std::sin(ang) * r * 0.30);
    cairo_line_to(cr, cx + std::cos(ang) * r * 0.72, cy + std::sin(ang) * r * 0.72);
    embed_detail::setRgb(cr, embed_detail::toRgb(sk.knobIndicator));
    cairo_set_line_width(cr, 2.0);
    cairo_stroke(cr);
  }

  void drawPill(cairo_t* cr, const Shared& shared, const embed::Cell& c,
                double y) {
    cairo_new_path(cr);
    const ParamSpec& s = spec(c.param);
    const double v = shared.get(c.param);
    const ui::Skin& sk = embed_detail::skinForCell(c, shared);
    std::string textStr;
    bool lit = false;
    bool accentText = false;
    if (c.picker) {
      textStr = std::string(c.label) + ": " +
                embed_detail::pickerCurrentName(shared, c.bay);
      accentText = true;
    } else if (embed_detail::isToggle(c.param)) {
      lit = v > 0.5;
      textStr = c.label && c.label[0] ? std::string(c.label) : s.name;
    } else if (embed_detail::isSelect(c.param)) {
      textStr = c.label && c.label[0]
                    ? std::string(c.label) + ": " +
                          formatParamValue(shared, c.param, v)
                    : formatParamValue(shared, c.param, v);
      accentText = true;
    } else {
      if (c.label && c.label[0]) {
        textStr = std::string(c.label) + ": " +
                  formatParamValue(shared, c.param, v);
      } else {
        textStr = formatParamValue(shared, c.param, v);
      }
      accentText = true;
    }
    const double ph = std::min(c.h, 24.0);
    const double py = y + (c.h - ph) * 0.5;
    embed_detail::roundRect(cr, c.x, py, c.w, ph, std::min(6.0, ph * 0.3));
    const auto offBg = embed_detail::toRgb(sk.btnOff);
    const auto onBg = embed_detail::toRgb(sk.btnOn);
    const auto border = embed_detail::mix(offBg, embed_detail::toRgb(sk.legend), 0.28);
    if (lit) {
      embed_detail::setRgb(cr, onBg);
      cairo_fill_preserve(cr);
    } else {
      embed_detail::setRgb(cr, offBg);
      cairo_fill_preserve(cr);
    }
    embed_detail::setRgb(cr, lit ? embed_detail::mix(onBg, {0, 0, 0}, 0.3) : border,
                         0.95);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    const double fs = std::clamp(c.w * 0.075, 7.5, 11.0);
    embed_detail::Rgb tc;
    if (lit) {
      tc = embed_detail::toRgb(sk.btnTextOn);
    } else if (accentText) {
      tc = embed_detail::toRgb(sk.lightFace ? sk.legend : sk.accent);
    } else {
      tc = embed_detail::toRgb(sk.btnText);
    }
    embed_detail::text(cr, font_, c.x + c.w * 0.5, py + ph * 0.68, fs, tc,
                       embed_detail::fit(cr, textStr, c.w - 6.0), 0);
  }

  void drawFader(cairo_t* cr, const Shared& shared, const embed::Cell& c,
                 double y) {
    cairo_new_path(cr);
    const ParamSpec& s = spec(c.param);
    const double v = shared.get(c.param);
    const double frac = embed_detail::clamp01(
        (v - s.min) / std::max(1e-9, s.max - s.min));
    const double x = c.x + c.w * 0.5;
    const double top = y + 6.0;
    const double bot = y + c.h - 16.0;
    embed_detail::roundRect(cr, x - 3.5, top, 7.0, bot - top, 3.5);
    embed_detail::setRgb(cr, {0.05, 0.06, 0.08});
    cairo_fill(cr);
    embed_detail::roundRect(cr, x - 1.8, bot - (bot - top) * frac, 3.6,
                            (bot - top) * frac, 1.8);
    embed_detail::setRgb(cr, embed_detail::kAccent, 0.7);
    cairo_fill(cr);
    const double ty = bot - (bot - top) * frac;
    embed_detail::roundRect(cr, x - 14.0, ty - 8.0, 28.0, 16.0, 4.0);
    embed_detail::setRgb(cr, {0.40, 0.43, 0.48});
    cairo_fill_preserve(cr);
    embed_detail::setRgb(cr, embed_detail::kAccent);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    embed_detail::text(cr, font_, x, y + c.h - 3.0,
                       std::clamp(c.w * 0.10, 7.5, 10.0), embed_detail::kDim,
                       embed_detail::upper(c.label ? c.label : "OUTPUT"), 0);
  }

  void drawMeters(cairo_t* cr, const Shared& shared) {
    const embed::Rect& r = layout_.meterRect;
    if (r.w <= 4.0) return;
    const double y = r.y - scrollY_;
    embed_detail::roundRect(cr, r.x, y, r.w, r.h, 4.0);
    embed_detail::setRgb(cr, {0.06, 0.07, 0.09});
    cairo_fill_preserve(cr);
    embed_detail::setRgb(cr, embed_detail::kEdge, 0.7);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    const float comp = shared.compGrDb.load(std::memory_order_relaxed);
    const float gate = shared.gateGrDb.load(std::memory_order_relaxed);
    const float deess = shared.deessGrDb.load(std::memory_order_relaxed);
    const float outL = shared.outPeakLDb.load(std::memory_order_relaxed);
    const float outR = shared.outPeakRDb.load(std::memory_order_relaxed);
    const struct { const char* label; float value; } rows[5] = {
        {"CMP", comp}, {"GATE", gate}, {"DS", deess}, {"L", outL}, {"R", outR}};
    const double rowH = (r.h - 10.0) / 5.0;
    for (int i = 0; i < 5; ++i) {
      const double ry = y + 6.0 + i * rowH;
      embed_detail::text(cr, font_, r.x + 4.0, ry + rowH * 0.62,
                         std::clamp(r.w * 0.16, 6.5, 8.5), embed_detail::kDim,
                         rows[i].label, 2);
      const double bx = r.x + std::clamp(r.w * 0.35, 20.0, 30.0);
      const double bw = r.x + r.w - bx - 4.0;
      embed_detail::roundRect(cr, bx, ry + rowH * 0.22, bw, rowH * 0.56, 2.0);
      embed_detail::setRgb(cr, {0.12, 0.13, 0.16});
      cairo_fill(cr);
      double f = 0.0;
      if (i < 3) {
        const float full = i == 0 ? 20.0f : (i == 1 ? 40.0f : 24.0f);
        f = embed_detail::clamp01(rows[i].value / full);
      } else {
        f = embed_detail::clamp01((rows[i].value + 60.0f) / 72.0f);
      }
      if (f > 0.004) {
        embed_detail::roundRect(cr, bx, ry + rowH * 0.22, bw * f,
                                rowH * 0.56, 2.0);
        embed_detail::setRgb(cr, i == 1 ? embed_detail::kGreen
                            : i == 2 ? embed_detail::kBlue
                                     : embed_detail::kAccent);
        cairo_fill(cr);
      }
    }
  }

  void drawScrollbar(cairo_t* cr) {
    if (!scrollNeeded()) return;
    const embed::Rect t = scrollTrack();
    const embed::Rect th = scrollThumb();
    cairo_new_path(cr);
    embed_detail::roundRect(cr, t.x, t.y, t.w, t.h, t.w * 0.5);
    cairo_set_source_rgba(cr, 0.02, 0.025, 0.035, 0.85);
    cairo_fill(cr);
    embed_detail::roundRect(cr, th.x, th.y, th.w, th.h, th.w * 0.5);
    embed_detail::setRgb(cr, {0.58, 0.62, 0.68}, 0.92);
    cairo_fill(cr);
  }

  // --- input ---------------------------------------------------------------
  reaper::INT_PTR mouse(Shared& shared, int msg, void* p2) {
    auto* info = static_cast<reaper::DrawInfo*>(p2);
    if (!info) return 0;
    const double mx = info->mouse_x;
    const double my = info->mouse_y;
    syncView(shared, static_cast<double>(info->width),
             static_cast<double>(info->height));
    if (msg == reaper::WM_MOUSEMOVE) {
      if (scrollDrag_) {
        const embed::Rect t = scrollTrack();
        const embed::Rect th = scrollThumb();
        const double travel = std::max(1.0, t.h - th.h);
        const double dy = my - scrollDragStartY_;
        scrollY_ = std::max(0.0, std::min(maxScroll(),
                                         scrollDragStartScroll_ + dy * maxScroll() / travel));
        return static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE);
      }
      if (dragCell_ >= 0 && dragCell_ < static_cast<int>(layout_.cells.size())) {
        const embed::Cell& c = layout_.cells[static_cast<size_t>(dragCell_)];
        const double ly = my + scrollY_;
        if (c.kind == embed::Kind::Fader) {
          const double top = c.y + 6.0;
          const double bot = c.y + c.h - 16.0;
          const double f = embed_detail::clamp01((bot - ly) / std::max(1.0, bot - top));
          const ParamSpec& s = spec(c.param);
          shared.set(c.param, s.min + f * (s.max - s.min));
        } else {
          const ParamSpec& s = spec(c.param);
          const double perPixel =
              s.stepped ? 1.0 / 18.0 : (s.max - s.min) / 200.0;
          shared.set(c.param, dragStartValue_ + (dragStartY_ - ly) * perPixel);
        }
        return static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE);
      }
      return 0;
    }
    if (msg == reaper::WM_LBUTTONDOWN || msg == reaper::WM_LBUTTONDBLCLK ||
        msg == reaper::WM_RBUTTONDOWN) {
      const bool right = msg == reaper::WM_RBUTTONDOWN;
      const bool dbl = msg == reaper::WM_LBUTTONDBLCLK;
      if (scrollNeeded() && mx >= scrollTrack().x - 4.0) {
        const embed::Rect t = scrollTrack();
        const embed::Rect th = scrollThumb();
        if (my >= th.y && my <= th.y + th.h) {
          scrollDrag_ = true;
          scrollDragStartY_ = my;
          scrollDragStartScroll_ = scrollY_;
        } else {
          const double travel = std::max(1.0, t.h - th.h);
          const double f = embed_detail::clamp01((my - t.y - th.h * 0.5) / travel);
          scrollY_ = f * maxScroll();
        }
        return static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE);
      }
      const bool handled = mouseDown(shared, mx, my + scrollY_, right, dbl);
      if (!handled && dbl) {
        openRequested_ = true;
        return static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE);
      }
      return handled ? static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE) : 0;
    }
    if (msg == reaper::WM_LBUTTONUP || msg == reaper::WM_RBUTTONUP) {
      if (scrollDrag_ || dragParam_ >= 0) {
        scrollDrag_ = false;
        dragParam_ = -1;
        dragCell_ = -1;
        return static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE);
      }
      return 0;
    }
    if (msg == reaper::WM_MOUSEWHEEL) {
      const double steps = info->mousewheel_amt / 120.0;
      if (steps == 0.0) return 0;
      return wheel(shared, mx, my + scrollY_, steps)
                 ? static_cast<reaper::INT_PTR>(reaper::RETNOTIFY_INVALIDATE)
                 : 0;
    }
    return 0;
  }

  bool mouseDown(Shared& shared, double x, double y, bool right, bool dbl) {
    if (inRect(layout_.powerRect, x, y)) {
      shared.set(P_ENABLED, shared.get(P_ENABLED) > 0.5 ? 0.0 : 1.0);
      return true;
    }
    if (inRect(layout_.busRect, x, y)) {
      cycleSelect(shared, P_BUS, right ? -1 : 1);
      return true;
    }
    for (int i = static_cast<int>(layout_.cells.size()) - 1; i >= 0; --i) {
      const embed::Cell& c = layout_.cells[static_cast<size_t>(i)];
      if (!inRect({c.x, c.y, c.w, c.h}, x, y)) continue;
      if (c.kind == embed::Kind::Pill) {
        if (c.picker) {
          const int n = embed_detail::pickerCount(c.bay);
          const int cur = static_cast<int>(
              std::lround(shared.get(embed_detail::pickerParam(c.bay))));
          const int next = ((cur + (right ? -1 : 1)) % n + n) % n;
          shared.set(embed_detail::pickerParam(c.bay), static_cast<double>(next));
        } else if (embed_detail::isToggle(c.param)) {
          shared.set(c.param, shared.get(c.param) > 0.5 ? 0.0 : 1.0);
        } else {
          cycleSelect(shared, c.param, right ? -1 : 1);
        }
        return true;
      }
      const auto now = std::chrono::steady_clock::now();
      const bool twice =
          dbl || (lastClickParam_ == c.param &&
                  now - lastClickTime_ < std::chrono::milliseconds(350));
      lastClickParam_ = twice ? 0xffffffffu : c.param;
      lastClickTime_ = now;
      if (twice) {
        shared.set(c.param, spec(c.param).def);
        dragParam_ = -1;
        dragCell_ = -1;
        return true;
      }
      dragParam_ = static_cast<int>(c.param);
      dragCell_ = i;
      dragStartY_ = y;
      dragStartValue_ = shared.get(c.param);
      if (c.kind == embed::Kind::Fader) {
        const double top = c.y + 6.0;
        const double bot = c.y + c.h - 16.0;
        const double f = embed_detail::clamp01((bot - y) / std::max(1.0, bot - top));
        const ParamSpec& s = spec(c.param);
        shared.set(c.param, s.min + f * (s.max - s.min));
      }
      return true;
    }
    return false;
  }

  bool wheel(Shared& shared, double x, double y, double steps) {
    const int dir = steps > 0 ? 1 : -1;
    if (layout_.listMode && scrollNeeded()) {
      const double before = scrollY_;
      const double step = embed::clampd(viewH_ * 0.20, 24.0, 72.0);
      scrollY_ = std::max(0.0, std::min(maxScroll(), scrollY_ - steps * step));
      if (scrollY_ != before) return true;
    }
    for (const embed::Cell& c : layout_.cells) {
      if (c.kind == embed::Kind::Pill || !inRect({c.x, c.y, c.w, c.h}, x, y)) {
        continue;
      }
      const ParamSpec& s = spec(c.param);
      if (s.stepped) {
        shared.set(c.param, shared.get(c.param) + dir);
      } else {
        shared.set(c.param,
                   shared.get(c.param) - steps * (s.max - s.min) * 0.01);
      }
      return true;
    }
    if (scrollNeeded()) {
      const double before = scrollY_;
      const double step = embed::clampd(viewH_ * 0.12, 24.0, 64.0);
      scrollY_ = std::max(0.0, std::min(maxScroll(), scrollY_ - steps * step));
      return scrollY_ != before;
    }
    return false;
  }

  void cycleSelect(Shared& shared, uint32_t param, int dir) {
    const ParamSpec& s = spec(param);
    const int lo = static_cast<int>(std::lround(s.min));
    const int hi = static_cast<int>(std::lround(s.max));
    int cur = std::clamp(static_cast<int>(std::lround(shared.get(param))), lo, hi);
    cur += dir;
    if (cur > hi) cur = lo;
    if (cur < lo) cur = hi;
    shared.set(param, static_cast<double>(cur));
  }

  cairo_font_face_t* font_ = nullptr;
  cairo_font_face_t* fallback_ = nullptr;
  embed::Layout layout_;
  double viewW_ = 0.0, viewH_ = 0.0;
  double scrollY_ = 0.0;
  int colour_ = -1, comp_ = -1, eq_ = -1;

  int dragParam_ = -1;
  int dragCell_ = -1;
  double dragStartY_ = 0.0;
  double dragStartValue_ = 0.0;
  uint32_t lastClickParam_ = 0xffffffffu;
  std::chrono::steady_clock::time_point lastClickTime_{};
  bool scrollDrag_ = false;
  double scrollDragStartY_ = 0.0;
  double scrollDragStartScroll_ = 0.0;
  bool openRequested_ = false;
};

} // namespace ccs

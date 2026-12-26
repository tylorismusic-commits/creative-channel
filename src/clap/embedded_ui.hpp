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
inline double srgbLinear(double c) {
  return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}
inline double luminance(const Rgb& c) {
  return 0.2126 * srgbLinear(c.r) + 0.7152 * srgbLinear(c.g) +
         0.0722 * srgbLinear(c.b);
}
inline double contrast(const Rgb& a, const Rgb& b) {
  const double la = luminance(a);
  const double lb = luminance(b);
  return la > lb ? (la + 0.05) / (lb + 0.05) : (lb + 0.05) / (la + 0.05);
}
// Keep pill / title text legible on every skin: use the intended ink when it
// already has strong contrast, otherwise fall back to near-white or near-black
// (whichever reads better on the background colour).
inline Rgb readableText(const Rgb& bg, const Rgb& preferred) {
  if (contrast(preferred, bg) >= 4.5) return preferred;
  const Rgb dark{0.035, 0.04, 0.045};
  const Rgb light{0.97, 0.97, 0.95};
  return contrast(dark, bg) >= contrast(light, bg) ? dark : light;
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
    const double headerBottom = layout_.headY + layout_.headH + 3.0;
    cairo_save(cr);
    cairo_rectangle(cr, 0, headerBottom, W, H - headerBottom);
    cairo_clip(cr);
    drawSections(cr, shared);
    for (const embed::Cell& c : layout_.cells) {
      drawCell(cr, shared, c);
    }
    drawMeters(cr, shared);
    cairo_restore(cr);
    drawHeader(cr, shared);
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
    const double hb = L.headY + L.headH + 3.0;
    // Opaque header band so scrolled content never shows through.
    cairo_new_path(cr);
    cairo_pattern_t* bar = cairo_pattern_create_linear(0, 0, 0, hb);
    cairo_pattern_add_color_stop_rgb(bar, 0.0, 0.125, 0.138, 0.165);
    cairo_pattern_add_color_stop_rgb(bar, 1.0, 0.068, 0.076, 0.092);
    cairo_rectangle(cr, 0, 0, viewW_, hb);
    cairo_set_source(cr, bar);
    cairo_fill(cr);
    cairo_pattern_destroy(bar);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.55);
    cairo_set_line_width(cr, 1.0);
    cairo_move_to(cr, 0, hb - 0.5);
    cairo_line_to(cr, viewW_, hb - 0.5);
    cairo_stroke(cr);
    // Power button: Comp Suite glyph in a dark socket.
    const double cx = L.powerRect.x + L.powerRect.w * 0.5;
    const double cy = L.powerRect.y + L.powerRect.h * 0.5;
    const double r = L.powerRect.w * 0.36;
    const bool on = shared.get(P_ENABLED) > 0.5;
    cairo_new_path(cr);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.45);
    cairo_arc(cr, cx, cy + 1.0, r + 1.0, 0, 2 * embed_detail::kPi);
    cairo_fill(cr);
    cairo_pattern_t* pw = cairo_pattern_create_linear(0, cy - r, 0, cy + r);
    cairo_pattern_add_color_stop_rgb(pw, 0.0, 0.22, 0.23, 0.26);
    cairo_pattern_add_color_stop_rgb(pw, 1.0, 0.09, 0.10, 0.12);
    cairo_arc(cr, cx, cy, r, 0, 2 * embed_detail::kPi);
    cairo_set_source(cr, pw);
    cairo_fill(cr);
    cairo_pattern_destroy(pw);
    cairo_new_path(cr);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.18);
    cairo_set_line_width(cr, 1.0);
    cairo_arc(cr, cx, cy, r - 0.5, 0, 2 * embed_detail::kPi);
    cairo_stroke(cr);
    if (on) {
      cairo_new_path(cr);
      cairo_set_source_rgba(cr, 0.30, 0.78, 1.0, 0.25);
      cairo_set_line_width(cr, std::max(3.0, r * 0.32));
      cairo_arc(cr, cx, cy, r * 0.47, -embed_detail::kPi / 2 + 0.6,
                -embed_detail::kPi / 2 + 2 * embed_detail::kPi - 0.6);
      cairo_stroke(cr);
    }
    embed_detail::setRgb(cr, on ? embed_detail::Rgb{0.42, 0.88, 1.0}
                                : embed_detail::Rgb{0.44, 0.46, 0.50});
    cairo_new_path(cr);
    cairo_set_line_width(cr, std::max(1.6, r * 0.15));
    cairo_arc(cr, cx, cy, r * 0.47, -embed_detail::kPi / 2 + 0.6,
              -embed_detail::kPi / 2 + 2 * embed_detail::kPi - 0.6);
    cairo_stroke(cr);
    cairo_move_to(cr, cx, cy - r * 0.60);
    cairo_line_to(cr, cx, cy - r * 0.07);
    cairo_stroke(cr);
    // BUS pill.
    const int bus = static_cast<int>(std::lround(shared.get(P_BUS)));
    char busText[16] = "BUS OFF";
    if (bus > 0) std::snprintf(busText, sizeof(busText), "BUS %c", 'A' + std::min(bus - 1, 7));
    const embed::Rect& b = L.busRect;
    embed_detail::roundRect(cr, b.x, b.y, b.w, b.h, 4.0);
    embed_detail::setRgb(cr, bus > 0 ? embed_detail::kAccent
                                     : embed_detail::Rgb{0.15, 0.17, 0.20});
    cairo_fill_preserve(cr);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.35);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    embed_detail::text(cr, font_, b.x + b.w * 0.5, b.y + b.h * 0.70,
                       std::max(7.0, b.h * 0.5),
                       bus > 0 ? embed_detail::Rgb{1.0, 1.0, 1.0}
                               : embed_detail::kDim,
                       busText, 0);
    // Wordmark between the power button and the bus pill.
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
    for (const embed::Section& sec : layout_.sections) {
      const double sy = sec.y - scrollY_;
      if (sy + sec.h < -4.0 || sy > viewH_ + 4.0) continue;
      const ui::Skin* baySkin = nullptr;
      if (sec.skin == 0) baySkin = &ui::colourSkin(shared.colourModel());
      else if (sec.skin == 1) baySkin = &ui::compSkin(shared.compModel());
      else if (sec.skin == 2) baySkin = &ui::eqSkin(shared.eqModel());
      embed_detail::roundRect(cr, sec.x, sy, sec.w, sec.h, 5.0);
      embed_detail::Rgb top = embed_detail::kBoxHi;
      embed_detail::Rgb bot = embed_detail::kBox;
      embed_detail::Rgb title = embed_detail::kAccent;
      if (baySkin) {
        top = embed_detail::mix(top, embed_detail::toRgb(baySkin->bodyTop), 0.62);
        bot = embed_detail::mix(bot, embed_detail::toRgb(baySkin->bodyBottom), 0.62);
        title = embed_detail::toRgb(baySkin->lightFace ? baySkin->legend
                                                       : baySkin->accent);
      }
      cairo_pattern_t* pat = cairo_pattern_create_linear(0, sy, 0, sy + sec.h);
      cairo_pattern_add_color_stop_rgb(pat, 0.0, top.r, top.g, top.b);
      cairo_pattern_add_color_stop_rgb(pat, 1.0, bot.r, bot.g, bot.b);
      cairo_set_source(cr, pat);
      cairo_fill_preserve(cr);
      cairo_pattern_destroy(pat);
      embed_detail::setRgb(cr, embed_detail::kEdge, 0.85);
      cairo_set_line_width(cr, 1.0);
      cairo_stroke(cr);
      const embed_detail::Rgb cardBg =
          embed_detail::mix(top, bot, 0.35);
      const embed_detail::Rgb titleInk =
          embed_detail::readableText(cardBg, title);
      embed_detail::text(cr, font_, sec.x + 6.0,
                         sy + std::max(12.0, layout_.secHeadH - 2.5),
                         std::clamp(viewW_ * 0.032, 7.8, 10.0), titleInk,
                         embed_detail::fit(cr, sec.title, sec.w - 10.0), 2);
    }
  }

  void drawCell(cairo_t* cr, const Shared& shared, const embed::Cell& c) {
    const double y = c.y - scrollY_;
    if (y + c.h < layout_.headY + layout_.headH + 3.0 || y > viewH_ + 4.0) {
      return;  // clipped by the viewport / hidden under the header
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
        embed_detail::upper(c.label.empty() ? s.name : c.label);
    const ui::Skin sk = ui::themedSkin(
        embed_detail::skinForCell(c, shared), c.bay,
        c.bay == 2 ? shared.eqModel() : -1, param,
        shared.get(P_4K_TYPE) > 0.5);
    const embed_detail::Rgb cardBg = embed_detail::mix(
        embed_detail::mix(embed_detail::kBoxHi,
                          embed_detail::toRgb(sk.bodyTop), 0.62),
        embed_detail::mix(embed_detail::kBox,
                          embed_detail::toRgb(sk.bodyBottom), 0.62),
        0.45);
    const embed_detail::Rgb legend =
        embed_detail::readableText(cardBg, embed_detail::toRgb(sk.legend));
    const embed_detail::Rgb dim =
        embed_detail::readableText(cardBg, embed_detail::toRgb(sk.legendDim));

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
    // Grid mode: knob near the top, its own label + value underneath with
    // clear space below the tick ring.
    const double r = std::clamp(std::min(c.h * 0.26, c.w * 0.30), 8.0, 15.0);
    const double cx = c.x + c.w * 0.5;
    const double cy = y + std::max(r * 1.25 + 2.0, c.h * 0.31);
    drawKnobBody(cr, cx, cy, r, frac, sk);
    embed_detail::text(cr, font_, cx, y + c.h - 11.0,
                       std::clamp(c.w * 0.10, 7.0, 9.0), dim,
                       embed_detail::fit(cr, lab, c.w - 2.0), 0);
    embed_detail::text(cr, font_, cx, y + c.h - 1.0,
                       std::clamp(c.w * 0.105, 7.5, 9.5), legend,
                       embed_detail::fit(cr, val, c.w - 2.0), 0);
  }

  void drawKnobBody(cairo_t* cr, double cx, double cy, double r, double frac,
                    const ui::Skin& sk) {
    cairo_new_path(cr);
    const double a0 = 135.0 * embed_detail::kPi / 180.0;
    const double a1 = 405.0 * embed_detail::kPi / 180.0;
    const embed_detail::Rgb legendDim = embed_detail::toRgb(sk.legendDim);
    // Scale tick ring, as on the editor and source hardware panels.
    embed_detail::setRgb(cr, legendDim, 0.55);
    cairo_set_line_width(cr, 1.0);
    for (int i = 0; i <= 10; ++i) {
      const double a = a0 + (a1 - a0) * i / 10.0;
      cairo_move_to(cr, cx + std::cos(a) * r * 1.12, cy + std::sin(a) * r * 1.12);
      cairo_line_to(cr, cx + std::cos(a) * r * 1.24, cy + std::sin(a) * r * 1.24);
      cairo_stroke(cr);
    }
    // Drop shadow then dark skirt.
    cairo_new_path(cr);
    cairo_arc(cr, cx + 0.5, cy + 1.5, r * 1.02, 0, 2 * embed_detail::kPi);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.22);
    cairo_fill(cr);
    const embed_detail::Rgb skirt = embed_detail::mix(
        embed_detail::toRgb(sk.bodyBottom), {0.02, 0.02, 0.03}, 0.45);
    cairo_pattern_t* body = cairo_pattern_create_linear(0, cy - r, 0, cy + r);
    const auto sTop = embed_detail::mix(skirt, {1, 1, 1}, 0.16);
    const auto sBot = embed_detail::mix(skirt, {0, 0, 0}, 0.30);
    cairo_pattern_add_color_stop_rgb(body, 0.0, sTop.r, sTop.g, sTop.b);
    cairo_pattern_add_color_stop_rgb(body, 1.0, sBot.r, sBot.g, sBot.b);
    cairo_arc(cr, cx, cy, r, 0, 2 * embed_detail::kPi);
    cairo_set_source(cr, body);
    cairo_fill(cr);
    cairo_pattern_destroy(body);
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
      const char* modelName = embed_detail::pickerCurrentName(shared, c.bay);
      if (layout_.listMode && c.w < 96.0) {
        textStr = modelName;
      } else {
        textStr = c.label + ": " + modelName;
      }
      accentText = true;
    } else if (embed_detail::isToggle(c.param)) {
      lit = v > 0.5;
      textStr = !c.label.empty() ? c.label : s.name;
    } else if (embed_detail::isSelect(c.param)) {
      textStr = !c.label.empty()
                    ? c.label + ": " + formatParamValue(shared, c.param, v)
                    : formatParamValue(shared, c.param, v);
      accentText = true;
    } else {
      if (!c.label.empty()) {
        textStr = c.label + ": " + formatParamValue(shared, c.param, v);
      } else {
        textStr = formatParamValue(shared, c.param, v);
      }
      accentText = true;
    }
    const double ph = std::min(c.h, 26.0);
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
    const double fs = std::clamp(std::min(c.w * 0.105, ph * 0.50), 8.6, 11.5);
    const embed_detail::Rgb pillBg = lit ? onBg : offBg;
    embed_detail::Rgb preferred;
    if (lit) {
      preferred = embed_detail::toRgb(sk.btnTextOn);
    } else if (accentText) {
      preferred = embed_detail::toRgb(sk.lightFace ? sk.legend : sk.accent);
    } else {
      preferred = embed_detail::toRgb(sk.btnText);
    }
    // Pickers show the selected module name (Density, 76Blue, ...) across
    // wildly different skin button colours; guarantee high contrast there and
    // on every other pill too.
    const embed_detail::Rgb tc =
        embed_detail::readableText(pillBg, preferred);
    embed_detail::text(cr, font_, c.x + c.w * 0.5, py + ph * 0.68, fs, tc,
                       embed_detail::fit(cr, textStr, c.w - 8.0), 0);
  }

  void drawFader(cairo_t* cr, const Shared& shared, const embed::Cell& c,
                 double y) {
    cairo_new_path(cr);
    const ParamSpec& s = spec(c.param);
    const double v = shared.get(c.param);
    const double frac = embed_detail::clamp01(
        (v - s.min) / std::max(1e-9, s.max - s.min));
    const embed_detail::Rgb legend = embed_detail::toRgb(ui::kStripSkin.legend);
    const embed_detail::Rgb dim =
        embed_detail::toRgb(ui::kStripSkin.legendDim);
    const double cx = c.x + c.w * 0.52;
    const double top = y + 10.0;
    const double bottom = y + c.h - 14.0;
    const double hy = bottom - frac * (bottom - top);
    // Left scale line with ticks.
    cairo_set_source_rgba(cr, 1, 1, 1, 0.14);
    cairo_set_line_width(cr, 1.0);
    cairo_move_to(cr, cx - 24.0, top);
    cairo_line_to(cr, cx - 24.0, bottom);
    cairo_stroke(cr);
    for (int i = 0; i <= 8; ++i) {
      const double ty = bottom - (i / 8.0) * (bottom - top);
      const double len = (i == 4) ? 7.0 : 4.0;
      cairo_move_to(cr, cx - 24.0, ty);
      cairo_line_to(cr, cx - 24.0 + len, ty);
      cairo_stroke(cr);
    }
    // Groove.
    embed_detail::roundRect(cr, cx - 5.0, top, 10.0, bottom - top, 3.0);
    embed_detail::setRgb(cr, {0.035, 0.038, 0.045}, 0.98);
    cairo_fill(cr);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.9);
    cairo_move_to(cr, cx, top + 3);
    cairo_line_to(cr, cx, bottom - 3);
    cairo_stroke(cr);
    // Thumb: dark cap with a light ribbed grip.
    const double kH = std::min(40.0, c.h * 0.35);
    embed_detail::roundRect(cr, cx - 11.0, hy - kH * 0.5, 22.0, kH, 3.0);
    cairo_pattern_t* cap = cairo_pattern_create_linear(0, hy - kH * 0.5, 0,
                                                       hy + kH * 0.5);
    cairo_pattern_add_color_stop_rgb(cap, 0.0, 0.22, 0.23, 0.25);
    cairo_pattern_add_color_stop_rgb(cap, 1.0, 0.075, 0.08, 0.09);
    cairo_set_source(cr, cap);
    cairo_fill(cr);
    cairo_pattern_destroy(cap);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.20);
    cairo_set_line_width(cr, 1.0);
    embed_detail::roundRect(cr, cx - 10.5, hy - kH * 0.5 + 0.5, 21.0, kH - 1.0, 3.0);
    cairo_stroke(cr);
    embed_detail::roundRect(cr, cx - 6.0, hy - kH * 0.30, 12.0, kH * 0.60, 2.0);
    embed_detail::setRgb(cr, {0.80, 0.82, 0.84}, 0.98);
    cairo_fill(cr);
    embed_detail::setRgb(cr, {0.12, 0.13, 0.14}, 0.7);
    for (int i = -4; i <= 4; ++i) {
      const double ly = hy + i * (kH * 0.065);
      cairo_move_to(cr, cx - 4.0, ly);
      cairo_line_to(cr, cx + 4.0, ly);
      cairo_stroke(cr);
    }
    // Right-hand gain marks.
    const struct {
      const char* label;
      double value;
    } marks[] = {{"+12", 1.0},    {"+6", 0.875},   {"0", 0.75},
                 {"-12", 0.4732}, {"-24", 0.2986}, {"OFF", 0.0}};
    for (const auto& mk : marks) {
      const double ty = bottom - mk.value * (bottom - top);
      if (ty >= top - 1.0) {
        embed_detail::text(cr, font_, cx + 15.0, ty + 2.5, 6.4, dim, mk.label, 2);
      }
    }
    embed_detail::text(cr, font_, c.x + c.w * 0.5, y + c.h - 2.5, 7.6, legend,
                       formatParamValue(shared, c.param, v), 0);
  }

  void drawMeters(cairo_t* cr, const Shared& shared) {
    const embed::Rect& r = layout_.meterRect;
    if (r.w <= 4.0) return;
    const double y = r.y - scrollY_;
    cairo_new_path(cr);
    embed_detail::roundRect(cr, r.x, y, r.w, r.h, 4.0);
    embed_detail::setRgb(cr, {0.06, 0.07, 0.09});
    cairo_fill_preserve(cr);
    embed_detail::setRgb(cr, embed_detail::kEdge, 0.7);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    const float outL = shared.outPeakLDb.load(std::memory_order_relaxed);
    const float outR = shared.outPeakRDb.load(std::memory_order_relaxed);
    const float comp = shared.compGrDb.load(std::memory_order_relaxed);
    const float gate = shared.gateGrDb.load(std::memory_order_relaxed);
    const float deess = shared.deessGrDb.load(std::memory_order_relaxed);
    const double top = y + 5.0;
    const double bottom = y + r.h - 14.0;
    const double H = std::max(10.0, bottom - top);
    const int segs = std::clamp(static_cast<int>(H / 8.0), 10, 48);
    const double segH = H / segs;
    const bool wide = r.w >= 56.0;
    const double barW = wide ? 8.0 : 7.0;
    const double gap = wide ? 3.0 : 2.0;
    auto peakBar = [&](double bx, float db) {
      for (int i = 0; i < segs; ++i) {
        const double sy = bottom - (i + 1) * segH;
        const double segDb = -60.0 + 72.0 * (i + 1) / segs;
        const bool lit = db >= segDb;
        cairo_new_path(cr);
        embed_detail::roundRect(cr, bx, sy + 0.7, barW, segH - 1.4, 1.0);
        if (lit) {
          if (segDb >= -1.0) embed_detail::setRgb(cr, {0.96, 0.30, 0.22}, 0.98);
          else if (segDb >= -6.0) embed_detail::setRgb(cr, {0.96, 0.78, 0.25}, 0.98);
          else embed_detail::setRgb(cr, {0.35, 0.84, 0.42}, 0.98);
        } else {
          embed_detail::setRgb(cr, {0.07, 0.08, 0.09}, 0.9);
        }
        cairo_fill(cr);
      }
    };
    auto grBar = [&](double bx, float db, float full, embed_detail::Rgb col) {
      const double f = embed_detail::clamp01(db / full);
      for (int i = 0; i < segs; ++i) {
        const double sy = bottom - (i + 1) * segH;
        const bool lit = f >= static_cast<double>(i + 1) / segs;
        cairo_new_path(cr);
        embed_detail::roundRect(cr, bx, sy + 0.7, barW, segH - 1.4, 1.0);
        if (lit) embed_detail::setRgb(cr, col, 0.95);
        else embed_detail::setRgb(cr, {0.07, 0.08, 0.09}, 0.9);
        cairo_fill(cr);
      }
    };
    const double x0 = r.x + 4.0;
    peakBar(x0, outL);
    peakBar(x0 + barW + gap, outR);
    embed_detail::text(cr, font_, x0 + barW + gap * 0.5, bottom + 9.5,
                       std::clamp(r.w * 0.09, 5.8, 7.5),
                       embed_detail::toRgb(ui::kStripSkin.legendDim), "OUT", 0);
    if (wide) {
      const double gx = x0 + 2.0 * (barW + gap) + 4.0;
      grBar(gx, comp, 20.0f, {0.96, 0.62, 0.20});
      grBar(gx + barW + gap, gate, 40.0f, {0.35, 0.84, 0.42});
      grBar(gx + 2.0 * (barW + gap), deess, 24.0f, {0.35, 0.62, 0.92});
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

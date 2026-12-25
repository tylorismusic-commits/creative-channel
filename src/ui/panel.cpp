// Creative Channel Suite — editor panel
// SPDX-License-Identifier: GPL-3.0-or-later
#include "panel.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

#include <cairo-ft.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include "../value_text.hpp"
#include "geometry.hpp"

namespace ccs::ui {
namespace {

constexpr double kPi = 3.14159265358979323846;

struct Rgb {
  double r, g, b;
};

constexpr Rgb kBg0{0.055, 0.065, 0.085};
constexpr Rgb kBg1{0.085, 0.098, 0.125};
constexpr Rgb kBox{0.118, 0.133, 0.165};
constexpr Rgb kBoxHi{0.145, 0.165, 0.205};
constexpr Rgb kEdge{0.235, 0.27, 0.33};
constexpr Rgb kText{0.90, 0.89, 0.85};
constexpr Rgb kDim{0.58, 0.62, 0.68};
constexpr Rgb kAccent{0.93, 0.66, 0.22};
constexpr Rgb kGreen{0.47, 0.78, 0.42};
constexpr Rgb kRed{0.85, 0.36, 0.30};
constexpr Rgb kBlue{0.38, 0.58, 0.86};

void setRgb(cairo_t* cr, Rgb c, double a = 1.0) {
  cairo_set_source_rgba(cr, c.r, c.g, c.b, a);
}

Rgb mix(Rgb a, Rgb b, double t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
          a.b + (b.b - a.b) * t};
}

double clamp01(double v) { return std::max(0.0, std::min(1.0, v)); }

uint32_t pickerParam(int bay) {
  return bay == 0 ? P_COLOR_MODEL : (bay == 1 ? P_COMP_MODEL : P_EQ_TYPE);
}

int pickerCount(int bay) {
  return bay == 0 ? kColourModelCount : (bay == 1 ? kCompModelCount : kEqModelCount);
}

} // namespace

// ---------------------------------------------------------------------------
// Classification used by both the editor and the embedded strip.
// ---------------------------------------------------------------------------

bool isToggleKind(uint32_t param) {
  const ParamSpec& s = spec(param);
  if (s.toggled) return true;
  if (s.stepped && s.labels.count == 2 && param != P_COLOR_AMOUNT) return true;
  return false;
}

bool isSelectKind(uint32_t param) {
  if (isToggleKind(param)) return false;
  const ParamSpec& s = spec(param);
  if (!s.stepped) return false;
  return s.labels.count > 2 || (s.labels.count == 0 && s.max - s.min > 1.5);
}

CellKind kindFor(uint32_t param) {
  if (isToggleKind(param)) return CellKind::Toggle;
  if (isSelectKind(param)) return CellKind::Select;
  return CellKind::Knob;
}

struct Panel::Impl {
  cairo_font_face_t* font = nullptr;
  cairo_font_face_t* fallback = nullptr;
  FT_Library ft = nullptr;
  FT_Face face = nullptr;
  std::vector<Cell> cells;
  std::vector<ModelRow> rows;
  Rect sheet;
  bool sheetOpen = false;
};

Panel::Panel() : impl_(new Impl()) {
  impl_->fallback = cairo_toy_font_face_create(
      "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
  impl_->font = impl_->fallback;
}

Panel::~Panel() {
  if (impl_->font && impl_->font != impl_->fallback) {
    cairo_font_face_destroy(impl_->font);
  }
  if (impl_->fallback) {
    cairo_font_face_destroy(impl_->fallback);
  }
  if (impl_->face) FT_Done_Face(impl_->face);
  if (impl_->ft) FT_Done_FreeType(impl_->ft);
  delete impl_;
}

void Panel::loadFont(const std::string& resourceDir) {
  if (!impl_->ft && FT_Init_FreeType(&impl_->ft) != 0) {
    return;
  }
  const std::string path = resourceDir + "/Jost-ExtraBold.ttf";
  if (FT_New_Face(impl_->ft, path.c_str(), 0, &impl_->face) != 0) {
    return;
  }
  cairo_font_face_t* cf = cairo_ft_font_face_create_for_ft_face(impl_->face, 0);
  if (impl_->font && impl_->font != impl_->fallback) {
    cairo_font_face_destroy(impl_->font);
  }
  impl_->font = cf;
}

void Panel::roundRect(cairo_t* cr, double x, double y, double w, double h,
                      double r) {
  r = std::min(r, std::min(w, h) * 0.5);
  cairo_new_sub_path(cr);
  cairo_arc(cr, x + w - r, y + r, r, -kPi / 2, 0);
  cairo_arc(cr, x + w - r, y + h - r, r, 0, kPi / 2);
  cairo_arc(cr, x + r, y + h - r, r, kPi / 2, kPi);
  cairo_arc(cr, x + r, y + r, r, kPi, 3 * kPi / 2);
  cairo_close_path(cr);
}

std::string Panel::upper(const std::string& s) {
  std::string out = s;
  for (char& c : out) {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  }
  return out;
}

std::string Panel::fitText(cairo_t* cr, const std::string& text, double maxW) {
  cairo_text_extents_t te{};
  cairo_text_extents(cr, text.c_str(), &te);
  if (te.x_advance <= maxW) return text;
  std::string out = text;
  while (out.size() > 1) {
    out.pop_back();
    const std::string test = out + "..";
    cairo_text_extents(cr, test.c_str(), &te);
    if (te.x_advance <= maxW) return test;
  }
  return out;
}

namespace {

void drawText(cairo_t* cr, cairo_font_face_t* font, double x, double y,
              double size, Rgb colour, const char* text, int align = 0,
              double alpha = 1.0) {
  cairo_set_font_face(cr, font);
  cairo_set_font_size(cr, size);
  setRgb(cr, colour, alpha);
  cairo_text_extents_t te{};
  cairo_text_extents(cr, text, &te);
  double tx = x;
  if (align == 0) tx = x - te.x_advance * 0.5;
  else if (align == 1) tx = x - te.x_advance;
  cairo_new_path(cr);
  cairo_move_to(cr, tx, y);
  cairo_show_text(cr, text);
  cairo_new_path(cr);
}

} // namespace

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

void Panel::rebuildLayout(const Shared& shared, PanelState& state) {
  impl_->cells.clear();
  impl_->rows.clear();
  impl_->sheetOpen = state.openPicker >= 0;
  auto add = [&](CellKind kind, uint32_t param, const char* label, double x,
                 double y, double w, double h, int bay = -1) {
    Cell c;
    c.kind = kind;
    c.param = param;
    c.label = label;
    c.bay = bay;
    c.r = {x, y, w, h};
    impl_->cells.push_back(c);
  };
  auto addParam = [&](uint32_t param, const char* label, double x, double y,
                      double w, double h) {
    CellKind kind = kindFor(param);
    if (param == P_COLOR_AMOUNT && shared.colourModel() == 5) {
      // Reel's first control is the stepped Type selector (Reel / Cassette).
      kind = CellKind::Toggle;
    }
    add(kind, param, label, x, y, w, h);
  };

  // Header cells.
  add(CellKind::Toggle, P_ENABLED, "PWR", 14, 10, 46, 38);
  add(CellKind::Select, P_OVERSAMPLE, "OS", 680, 16, 66, 28);
  add(CellKind::Select, P_BUS, "BUS", 604, 16, 70, 28);

  // INPUT box.
  add(CellKind::Knob, P_INPUT, "INPUT", 24, 78, 86, 66);
  add(CellKind::Toggle, P_POLARITY, "POLARITY", 112, 84, 72, 44);
  add(CellKind::Toggle, P_COLOUR_IN, "COLOUR IN", 112, 138, 72, 44);

  // GATE box: 2 rows x 5.
  {
    const struct { uint32_t p; const char* l; } gate[] = {
        {P_GATE_THRESHOLD, "THRESH"}, {P_GATE_RANGE, "RANGE"},
        {P_GATE_RELEASE, "RELEASE"},  {P_GATE_HOLD, "HOLD"},
        {P_GATE_MODE, "MODE"},        {P_GATE_IN, "GATE IN"},
        {P_GATE_FAST, "F.ATK"}};
    for (int i = 0; i < 7; ++i) {
      const int col = i % 5;
      const int row = i / 5;
      addParam(gate[i].p, gate[i].l, 22 + col * 144, 236 + row * 50, 140, 50);
    }
  }

  // DE-ESSER / THD box: one row of six.
  {
    const struct { uint32_t p; const char* l; } row[] = {
        {P_DEESS_IN, "DE-ESS"}, {P_DEESS_SENS, "SENS"},
        {P_DEESS_MIX, "MIX"},   {P_DEESS_FREQ, "FREQ"},
        {P_DEESS_LISTEN, "LISTEN"}, {P_THD, "THD"}};
    for (int i = 0; i < 6; ++i) {
      addParam(row[i].p, row[i].l, 22 + i * 121, 596, 118, 52);
    }
  }

  // OUTPUT box: fader, meters, three pills.
  add(CellKind::Fader, P_OUTPUT, "OUTPUT", 26, 1024, 108, 130);
  addParam(P_DYN_POST, "DYN POST", 352, 1030, 170, 58);
  addParam(P_LIMITER_ON, "LIMIT", 530, 1030, 170, 58);

  // Colour bay panel.
  layoutBayControls(shared, 0, {204, 56, 542, 156}, "COLOUR", 98);
  // Compressor bay panel.
  layoutBayControls(shared, 1, {14, 348, 732, 224}, "COMPRESSOR", 392);
  // EQ bay panel.
  {
    // Strip filter row: HPF, LPF, EQ IN, EQ MIX.
    add(CellKind::Knob, P_HPF, "HPF", 22, 694, 176, 54);
    add(CellKind::Knob, P_LPF, "LPF", 200, 694, 176, 54);
    add(CellKind::Toggle, P_EQ_IN, "EQ IN", 378, 694, 176, 54);
    add(CellKind::Knob, P_EQ_MIX, "EQ MIX", 556, 694, 176, 54);
    {
      Cell c;
      c.kind = CellKind::Picker;
      c.param = P_EQ_TYPE;
      c.bay = 2;
      c.r = {500, 668, 236, 23};
      impl_->cells.push_back(c);
    }
    // Model-specific controls.
    const int model = shared.eqModel();
    const int first = kEqModelFirst[model];
    const int count = kEqModelControls[model];
    const double cw = 120.0;
    for (int i = 0; i < count; ++i) {
      const int col = i % 6;
      const int row = i / 6;
      const uint32_t param = P_EQ_BASE + static_cast<uint32_t>(first + i);
      const ParamSpec& s = spec(param);
      // Short label: the param name without the model prefix (it is the
      // model's own control name).
      addParam(param, s.name, 22 + col * cw, 750 + row * 59, cw, 57);
    }
  }

  // Picker sheet rows.
  if (state.openPicker >= 0) {
    const int bay = state.openPicker;
    const int n = pickerCount(bay);
    const double rowH = bay == 0 ? 26.0 : (bay == 1 ? 33.0 : 38.0);
    const double sheetX = 100.0;
    const double sheetW = 560.0;
    const double headerH = 40.0;
    const double sheetH = headerH + n * rowH + 12.0;
    double sheetY = bay == 0 ? 104.0 : (bay == 1 ? 196.0 : 316.0);
    impl_->sheet = {sheetX, sheetY, sheetW, sheetH};
    for (int i = 0; i < n; ++i) {
      ModelRow row;
      row.bay = bay;
      row.index = i;
      row.r = {sheetX + 8, sheetY + headerH + i * rowH, sheetW - 16, rowH};
      impl_->rows.push_back(row);
    }
  }
}

void Panel::layoutBayControls(const Shared& shared, int bay, const Rect& box,
                              const char* title, double top) {
  (void)title;
  (void)box;
  const int model = bay == 0 ? shared.colourModel()
                             : (bay == 1 ? shared.compModel() : shared.eqModel());
  const BayControls bc =
      bay == 0 ? kColourModelControlParams[model]
               : (bay == 1 ? kCompModelControlParams[model] : BayControls{});
  const double x0 = bay == 0 ? 214.0 : 22.0;
  const double avail = bay == 0 ? 522.0 : 716.0;
  const int cols = bay == 0 ? 5 : 6;
  const double cw = avail / cols;
  const double rowH = bay == 0 ? 54.0 : 56.0;
  int i = 0;
  if (bay == 1) {
    Cell c;
    c.kind = CellKind::Toggle;
    c.param = P_COMP_IN;
    c.label = "COMP IN";
    c.r = {x0, top, cw, rowH};
    impl_->cells.push_back(c);
    ++i;
  }
  for (int k = 0; k < bc.count; ++k, ++i) {
    const int col = i % cols;
    const int row = i / cols;
    const uint32_t p = bc.items[k].param;
    Cell c;
    c.kind = kindFor(p);
    if (p == P_COLOR_AMOUNT && model == 5) c.kind = CellKind::Toggle;
    c.param = p;
    c.label = bc.items[k].label;
    c.r = {x0 + col * cw, top + row * rowH, cw, rowH};
    if (p == P_COLOR_MODEL || p == P_COMP_MODEL || p == P_EQ_TYPE) {
      c.kind = CellKind::Picker;
    }
    impl_->cells.push_back(c);
  }
  // The picker cells are added here so they sit over the section header.
  if (bay == 0) {
    Cell c;
    c.kind = CellKind::Picker;
    c.param = P_COLOR_MODEL;
    c.bay = 0;
    c.r = {204 + 542 - 226, 62, 216, 23};
    impl_->cells.push_back(c);
  } else if (bay == 1) {
    Cell c;
    c.kind = CellKind::Picker;
    c.param = P_COMP_MODEL;
    c.bay = 1;
    c.r = {14 + 732 - 246, 354, 236, 23};
    impl_->cells.push_back(c);
  } else {
    Cell c;
    c.kind = CellKind::Picker;
    c.param = P_EQ_TYPE;
    c.bay = 2;
    c.r = {14 + 732 - 246, 666, 236, 23};
    impl_->cells.push_back(c);
  }
}

const Cell* Panel::hit(double x, double y) const {
  for (size_t i = impl_->cells.size(); i-- > 0;) {
    if (impl_->cells[i].r.contains(x, y)) {
      return &impl_->cells[i];
    }
  }
  return nullptr;
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void Panel::drawFace(cairo_t* cr) {
  cairo_pattern_t* pat = cairo_pattern_create_linear(0, 0, 0, kBaseHeight);
  cairo_pattern_add_color_stop_rgb(pat, 0.0, kBg1.r, kBg1.g, kBg1.b);
  cairo_pattern_add_color_stop_rgb(pat, 1.0, kBg0.r, kBg0.g, kBg0.b);
  cairo_rectangle(cr, 0, 0, kBaseWidth, kBaseHeight);
  cairo_set_source(cr, pat);
  cairo_fill(cr);
  cairo_pattern_destroy(pat);
}

void Panel::drawSection(cairo_t* cr, const Rect& r, const char* title,
                        const Shared& shared) {
  (void)shared;
  roundRect(cr, r.x, r.y, r.w, r.h, 7.0);
  cairo_pattern_t* pat = cairo_pattern_create_linear(0, r.y, 0, r.y + r.h);
  cairo_pattern_add_color_stop_rgb(pat, 0.0, kBoxHi.r, kBoxHi.g, kBoxHi.b);
  cairo_pattern_add_color_stop_rgb(pat, 1.0, kBox.r, kBox.g, kBox.b);
  cairo_set_source(cr, pat);
  cairo_fill_preserve(cr);
  cairo_pattern_destroy(pat);
  setRgb(cr, kEdge, 0.85);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  // Title strip.
  drawText(cr, impl_->font, r.x + 11, r.y + 17, 10.5, kAccent,
           upper(title).c_str(), 0 + 2);
  cairo_set_source_rgba(cr, 1, 1, 1, 0.06);
  cairo_rectangle(cr, r.x + 8, r.y + 23, r.w - 16, 1.0);
  cairo_fill(cr);
}

void Panel::drawHeader(cairo_t* cr, const Shared& shared, PanelState& state) {
  (void)state;
  cairo_new_path(cr);
  cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
  // PWR button.
  const bool on = shared.get(P_ENABLED) > 0.5;
  cairo_arc(cr, 37, 29, 15, 0, 2 * kPi);
  setRgb(cr, on ? kGreen : kRed, on ? 0.95 : 0.55);
  cairo_fill(cr);
  cairo_arc(cr, 37, 29, 15, 0, 2 * kPi);
  setRgb(cr, {0.05, 0.06, 0.08});
  cairo_set_line_width(cr, 1.5);
  cairo_stroke(cr);
  drawText(cr, impl_->font, 37, 48, 8.5, kDim, "PWR", 0);

  // Wordmark.
  drawText(cr, impl_->font, 380, 37, 23, kText, "CREATIVE CHANNEL SUITE", 0);
  drawText(cr, impl_->font, 380, 50, 8.0, kDim,
           "EQ SUITE  ·  COMP SUITE / FOCUS  ·  PATINA / SUITE RACK", 0, 0.8);

  // BUS pill.
  const int bus = static_cast<int>(std::lround(shared.get(P_BUS)));
  char busText[24] = "BUS OFF";
  if (bus > 0) std::snprintf(busText, sizeof(busText), "BUS %c", 'A' + std::min(bus - 1, 7));
  roundRect(cr, 604, 16, 70, 24, 12);
  setRgb(cr, bus > 0 ? kAccent : Rgb{0.18, 0.20, 0.25}, bus > 0 ? 0.9 : 1.0);
  cairo_fill(cr);
  drawText(cr, impl_->font, 639, 32, 10, bus > 0 ? Rgb{0.08, 0.07, 0.05} : kDim,
           busText, 0);

  // OS pill.
  const int os = static_cast<int>(std::lround(shared.get(P_OVERSAMPLE)));
  const char* osText = os == 0 ? "OS OFF" : (os == 1 ? "OS 2x" : "OS 4x");
  roundRect(cr, 680, 16, 66, 24, 12);
  setRgb(cr, {0.18, 0.20, 0.25});
  cairo_fill(cr);
  drawText(cr, impl_->font, 713, 32, 10, kText, osText, 0);
}

void Panel::drawKnob(cairo_t* cr, const Cell& c, const Shared& shared) {
  cairo_new_path(cr);
  const ParamSpec& s = spec(c.param);
  const double v = shared.get(c.param);
  const double frac = clamp01((v - s.min) / std::max(1e-9, s.max - s.min));
  const double cx = c.r.x + c.r.w * 0.5;
  const double cy = c.r.y + c.r.h * 0.40;
  const double r = std::clamp(c.r.h * 0.28, 11.0, 17.0);
  const double a0 = 135.0 * kPi / 180.0;
  const double a1 = 405.0 * kPi / 180.0;
  // Track ring.
  cairo_set_line_width(cr, 3.4);
  cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
  cairo_arc(cr, cx, cy, r, a0, a1);
  setRgb(cr, {0.07, 0.08, 0.10});
  cairo_stroke(cr);
  // Value arc.
  cairo_arc(cr, cx, cy, r, a0, a0 + (a1 - a0) * frac);
  setRgb(cr, kAccent);
  cairo_stroke(cr);
  // Knob cap.
  cairo_pattern_t* pat = cairo_pattern_create_radial(
      cx - r * 0.3, cy - r * 0.35, r * 0.15, cx, cy, r * 0.86);
  cairo_pattern_add_color_stop_rgb(pat, 0.0, 0.33, 0.36, 0.42);
  cairo_pattern_add_color_stop_rgb(pat, 1.0, 0.15, 0.17, 0.21);
  cairo_arc(cr, cx, cy, r * 0.86, 0, 2 * kPi);
  cairo_set_source(cr, pat);
  cairo_fill_preserve(cr);
  cairo_pattern_destroy(pat);
  setRgb(cr, {0.04, 0.05, 0.07});
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  // Pointer.
  const double ang = a0 + (a1 - a0) * frac;
  cairo_move_to(cr, cx + std::cos(ang) * r * 0.30, cy + std::sin(ang) * r * 0.30);
  cairo_line_to(cr, cx + std::cos(ang) * r * 0.72, cy + std::sin(ang) * r * 0.72);
  setRgb(cr, kText);
  cairo_set_line_width(cr, 2.0);
  cairo_stroke(cr);

  // Label + value.
  cairo_set_font_face(cr, impl_->font);
  cairo_set_font_size(cr, 9.0);
  const std::string label = c.label ? c.label : s.name;
  const std::string l = fitText(cr, upper(label), c.r.w - 6);
  drawText(cr, impl_->font, cx, c.r.y + c.r.h - 12, 9.0, kDim, l.c_str(), 0);
  const std::string val = fitText(
      cr, formatParamValue(shared, c.param, v), c.r.w - 4);
  drawText(cr, impl_->font, cx, c.r.y + c.r.h - 1, 9.5, kText, val.c_str(), 0);
  (void)kindFor;
}

void Panel::drawPill(cairo_t* cr, const Cell& c, const Shared& shared,
                     bool toggle) {
  cairo_new_path(cr);
  const double v = shared.get(c.param);
  const double w = std::min(c.r.w - 8.0, 108.0);
  const double x = c.r.x + (c.r.w - w) * 0.5;
  const double y = c.r.y + 5.0;
  const double h = 21.0;
  bool lit = toggle ? (v > 0.5) : false;
  roundRect(cr, x, y, w, h, 6.0);
  if (toggle) {
    setRgb(cr, lit ? kAccent : Rgb{0.15, 0.17, 0.21});
  } else {
    setRgb(cr, Rgb{0.17, 0.19, 0.24});
  }
  cairo_fill_preserve(cr);
  setRgb(cr, lit ? kAccent : kEdge, 0.9);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  std::string text = formatParamValue(shared, c.param, v);
  text = fitText(cr, text, w - 8);
  Rgb tc = toggle ? (lit ? Rgb{0.08, 0.07, 0.05} : kText) : kAccent;
  drawText(cr, impl_->font, x + w * 0.5, y + h * 0.70, 10.5, tc, text.c_str(), 0);
  if (c.label && c.label[0]) {
    const std::string l = fitText(cr, upper(c.label), c.r.w - 4);
    if (c.r.h >= 40.0) {
      drawText(cr, impl_->font, c.r.x + c.r.w * 0.5, c.r.y + 41.0, 8.5,
               kDim, l.c_str(), 0);
    }
  }
}

void Panel::drawFader(cairo_t* cr, const Cell& c, const Shared& shared) {
  cairo_new_path(cr);
  const ParamSpec& s = spec(c.param);
  const double v = shared.get(c.param);
  const double frac = clamp01((v - s.min) / std::max(1e-9, s.max - s.min));
  const double x = c.r.x + c.r.w * 0.5;
  const double top = c.r.y + 8;
  const double bot = c.r.y + c.r.h - 22;
  roundRect(cr, x - 4.0, top, 8.0, bot - top, 4.0);
  setRgb(cr, {0.05, 0.06, 0.08});
  cairo_fill(cr);
  // Metered accent up to the thumb.
  roundRect(cr, x - 2.0, bot - (bot - top) * frac, 4.0, (bot - top) * frac,
            2.0);
  setRgb(cr, kAccent, 0.65);
  cairo_fill(cr);
  const double ty = bot - (bot - top) * frac;
  roundRect(cr, x - 17.0, ty - 9.0, 34.0, 18.0, 4.0);
  cairo_pattern_t* pat = cairo_pattern_create_linear(0, ty - 9, 0, ty + 9);
  cairo_pattern_add_color_stop_rgb(pat, 0.0, 0.55, 0.58, 0.63);
  cairo_pattern_add_color_stop_rgb(pat, 0.5, 0.32, 0.35, 0.40);
  cairo_pattern_add_color_stop_rgb(pat, 1.0, 0.20, 0.22, 0.26);
  cairo_set_source(cr, pat);
  cairo_fill_preserve(cr);
  cairo_pattern_destroy(pat);
  setRgb(cr, kAccent);
  cairo_rectangle(cr, x - 12.0, ty - 1.0, 24.0, 2.0);
  cairo_fill(cr);
  drawText(cr, impl_->font, x, c.r.y + c.r.h - 9, 9.0, kDim,
           upper(c.label ? c.label : "OUTPUT").c_str(), 0);
  const std::string val =
      fitText(cr, formatParamValue(shared, c.param, v), c.r.w - 4);
  drawText(cr, impl_->font, x, c.r.y + c.r.h + 1, 9.5, kText, val.c_str(), 0);
}

void Panel::drawMeters(cairo_t* cr, const Rect& r, const Shared& shared) {
  cairo_new_path(cr);
  roundRect(cr, r.x, r.y, r.w, r.h, 5.0);
  setRgb(cr, {0.06, 0.07, 0.09});
  cairo_fill_preserve(cr);
  setRgb(cr, kEdge, 0.7);
  cairo_stroke(cr);
  const float comp = shared.compGrDb.load(std::memory_order_relaxed);
  const float gate = shared.gateGrDb.load(std::memory_order_relaxed);
  const float deess = shared.deessGrDb.load(std::memory_order_relaxed);
  const float outL = shared.outPeakLDb.load(std::memory_order_relaxed);
  const float outR = shared.outPeakRDb.load(std::memory_order_relaxed);
  auto bar = [&](int idx, const char* label, float value, float full,
                 Rgb colour, bool peakMode) {
    const double y = r.y + 10 + idx * 22;
    drawText(cr, impl_->font, r.x + 8, y + 9, 8.0, kDim, label, 2);
    const double bx = r.x + 58;
    const double bw = r.w - 66;
    roundRect(cr, bx, y, bw, 10, 3.0);
    setRgb(cr, {0.12, 0.13, 0.16});
    cairo_fill(cr);
    double frac = 0.0;
    if (peakMode) {
      frac = clamp01((value + 60.0f) / 72.0f);
    } else {
      frac = clamp01(value / full);
    }
    if (frac > 0.004) {
      roundRect(cr, bx, y, bw * frac, 10, 3.0);
      setRgb(cr, colour);
      cairo_fill(cr);
    }
  };
  bar(0, "COMP", comp, 20.0f, kAccent, false);
  bar(1, "GATE", gate, 40.0f, kGreen, false);
  bar(2, "DE-ESS", deess, 24.0f, kBlue, false);
  bar(3, "OUT L", outL, 0.0f, kAccent, true);
  bar(4, "OUT R", outR, 0.0f, kAccent, true);
}

void Panel::drawCell(cairo_t* cr, const Cell& c, const Shared& shared,
                     PanelState& state) {
  (void)state;
  switch (c.kind) {
    case CellKind::Knob:
      drawKnob(cr, c, shared);
      break;
    case CellKind::Toggle:
      if (c.param == P_ENABLED) break;  // drawn in the header
      if (c.r.h <= 30.0 && (c.param == P_OVERSAMPLE || c.param == P_BUS)) {
        break;  // drawn in the header
      }
      drawPill(cr, c, shared, true);
      break;
    case CellKind::Select:
      if (c.param == P_OVERSAMPLE || c.param == P_BUS) break;
      drawPill(cr, c, shared, false);
      break;
    case CellKind::Fader:
      drawFader(cr, c, shared);
      break;
    case CellKind::Picker: {
      const int model = c.bay == 0 ? shared.colourModel()
                                   : (c.bay == 1 ? shared.compModel()
                                                 : shared.eqModel());
      const char* bayName =
          c.bay == 0 ? "COLOUR" : (c.bay == 1 ? "COMP" : "EQ");
      const char* modelName =
          c.bay == 0 ? kColourModelNames[model]
                     : (c.bay == 1 ? kCompModelNames[model]
                                   : kEqModelNames[model]);
      roundRect(cr, c.r.x, c.r.y, c.r.w, c.r.h, 6.0);
      setRgb(cr, {0.10, 0.12, 0.15});
      cairo_fill_preserve(cr);
      setRgb(cr, kAccent, 0.9);
      cairo_set_line_width(cr, 1.2);
      cairo_stroke(cr);
      const std::string txt =
          fitText(cr, std::string(bayName) + " · " + modelName + "  v",
                  c.r.w - 14);
      drawText(cr, impl_->font, c.r.x + 8, c.r.y + 16, 10.5, kAccent,
               txt.c_str(), 2);
      break;
    }
  }
}

void Panel::drawPickerSheet(cairo_t* cr, const Shared& shared,
                            PanelState& state) {
  if (!impl_->sheetOpen) return;
  cairo_set_source_rgba(cr, 0, 0, 0, 0.62);
  cairo_rectangle(cr, 0, 0, kBaseWidth, kBaseHeight);
  cairo_fill(cr);
  const Rect& s = impl_->sheet;
  roundRect(cr, s.x, s.y, s.w, s.h, 10.0);
  setRgb(cr, {0.10, 0.115, 0.145});
  cairo_fill_preserve(cr);
  setRgb(cr, kAccent, 0.9);
  cairo_set_line_width(cr, 1.4);
  cairo_stroke(cr);
  const int bay = state.openPicker;
  const char* bayName = bay == 0 ? "SELECT COLOUR" : (bay == 1 ? "SELECT COMPRESSOR" : "SELECT EQUALISER");
  drawText(cr, impl_->font, s.x + 16, s.y + 25, 13.0, kAccent, bayName, 2);
  drawText(cr, impl_->font, s.x + s.w - 14, s.y + 24, 9.0, kDim,
           "CLICK TO CHOOSE  ·  ESC TO CLOSE", 1);
  cairo_set_source_rgba(cr, 1, 1, 1, 0.08);
  cairo_rectangle(cr, s.x + 8, s.y + 33, s.w - 16, 1.0);
  cairo_fill(cr);
  const int current = bay == 0 ? shared.colourModel()
                               : (bay == 1 ? shared.compModel() : shared.eqModel());
  for (const ModelRow& row : impl_->rows) {
    const int i = row.index;
    const bool sel = i == current;
    roundRect(cr, row.r.x, row.r.y + 1, row.r.w, row.r.h - 2, 5.0);
    if (sel) {
      setRgb(cr, kAccent, 0.22);
      cairo_fill_preserve(cr);
      setRgb(cr, kAccent, 0.9);
      cairo_set_line_width(cr, 1.0);
      cairo_stroke(cr);
    } else {
      setRgb(cr, {0.13, 0.145, 0.18}, 0.7);
      cairo_fill(cr);
    }
    const char* name = bay == 0 ? kColourModelNames[i]
                                : (bay == 1 ? kCompModelNames[i] : kEqModelNames[i]);
    const char* source = bay == 0 ? kColourModelSources[i]
                                  : (bay == 1 ? kCompModelSources[i]
                                              : kEqModelSources[i]);
    const char* note = bay == 0 ? kColourModelNotes[i]
                                : (bay == 1 ? kCompModelNotes[i]
                                            : kEqModelNotes[i]);
    if (bay == 0) {
      drawText(cr, impl_->font, row.r.x + 10, row.r.y + 18, 11.0,
               sel ? kAccent : kText, name, 2);
      drawText(cr, impl_->font, row.r.x + row.r.w - 10, row.r.y + 18, 9.0,
               kDim, source, 1);
    } else {
      const double line1 = row.r.y + (bay == 1 ? 15 : 15);
      drawText(cr, impl_->font, row.r.x + 10, line1, 11.5,
               sel ? kAccent : kText, name, 2);
      drawText(cr, impl_->font, row.r.x + row.r.w - 10, line1, 9.0, kDim,
               source, 1);
      const double line2 = row.r.y + (bay == 1 ? 27 : 28);
      drawText(cr, impl_->font, row.r.x + 10, line2, 8.5, kDim, note, 2);
    }
  }
}

void Panel::drawEditOverlay(cairo_t* cr, const Shared& shared,
                            PanelState& state) {
  if (state.editParam < 0) return;
  const Rect box{170, 1090, 420, 40};
  roundRect(cr, box.x, box.y, box.w, box.h, 8.0);
  setRgb(cr, {0.08, 0.09, 0.12});
  cairo_fill_preserve(cr);
  setRgb(cr, kAccent);
  cairo_set_line_width(cr, 1.5);
  cairo_stroke(cr);
  const std::string name = paramDisplayName(state.editParam);
  drawText(cr, impl_->font, box.x + 12, box.y + 16, 8.5, kDim,
           upper(name).c_str(), 2);
  drawText(cr, impl_->font, box.x + 12, box.y + 32, 12.0, kText,
           (state.editText + "_").c_str(), 2);
}

void Panel::draw(cairo_t* cr, const Shared& shared, PanelState& state) {
  rebuildLayout(shared, state);
  cairo_save(cr);
  drawFace(cr);

  // Section frames (titles drawn separately to leave room for picker pills).
  drawSection(cr, {14, 56, 182, 156}, "INPUT", shared);
  drawSection(cr, {204, 56, 542, 156}, "", shared);
  drawSection(cr, {14, 218, 732, 124}, "GATE", shared);
  drawSection(cr, {14, 348, 732, 224}, "", shared);
  drawSection(cr, {14, 578, 732, 76}, "DE-ESSER / THD", shared);
  drawSection(cr, {14, 660, 732, 336}, "", shared);
  drawSection(cr, {14, 1002, 732, 170}, "OUTPUT", shared);

  // Section titles that share their row with a picker pill.
  drawText(cr, impl_->font, 214, 73, 10.5, kAccent, "COLOUR", 2);
  drawText(cr, impl_->font, 24, 365, 10.5, kAccent, "COMPRESSOR", 2);
  drawText(cr, impl_->font, 24, 681, 10.5, kAccent, "EQUALISER", 2);
  // Model notes under the picker rows.
  {
    const int cm = shared.colourModel();
    drawText(cr, impl_->font, 218, 97, 9.0, kDim,
             (std::string(kColourModelSources[cm]) + " · " +
              kColourModelNotes[cm]).c_str(), 2, 0.9);
    const int pm = shared.compModel();
    drawText(cr, impl_->font, 24, 381, 9.0, kDim,
             (std::string(kCompModelSources[pm]) + " · " +
              kCompModelNotes[pm]).c_str(), 2, 0.9);
    const int em = shared.eqModel();
    drawText(cr, impl_->font, 200, 681, 9.0, kDim,
             (std::string(kEqModelSources[em]) + " · " +
              kEqModelNotes[em]).c_str(), 2, 0.9);
  }

  drawHeader(cr, shared, state);
  drawMeters(cr, {146, 1026, 190, 126}, shared);

  for (const Cell& c : impl_->cells) {
    drawCell(cr, c, shared, state);
  }

  drawPickerSheet(cr, shared, state);
  drawEditOverlay(cr, shared, state);
  cairo_restore(cr);
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

void Panel::cycleSelect(Shared& shared, uint32_t param, int dir) {
  const ParamSpec& s = spec(param);
  const int lo = static_cast<int>(std::lround(s.min));
  const int hi = static_cast<int>(std::lround(s.max));
  int cur = std::clamp(static_cast<int>(std::lround(shared.get(param))), lo, hi);
  cur += dir;
  if (cur > hi) cur = lo;
  if (cur < lo) cur = hi;
  shared.set(param, static_cast<double>(cur));
}

bool Panel::pickModel(Shared& shared, int bay, int model) {
  if (bay < 0 || bay > 2) return false;
  if (model < 0 || model >= pickerCount(bay)) return false;
  shared.set(pickerParam(bay), static_cast<double>(model));
  return true;
}

void Panel::commitEdit(Shared& shared, PanelState& state, bool apply) {
  if (apply && state.editParam >= 0) {
    double v = 0.0;
    if (parseParamValue(shared, state.editParam, state.editText, &v)) {
      shared.set(state.editParam, v);
    }
  }
  state.editParam = -1;
  state.editText.clear();
}

bool Panel::mouseDown(Shared& shared, PanelState& state, double x, double y,
                      int button) {
  rebuildLayout(shared, state);
  // Typed entry captures the next click: commit first.
  if (state.editParam >= 0) {
    commitEdit(shared, state, true);
    editFocus_ = false;
    return true;
  }
  if (state.openPicker >= 0) {
    for (const ModelRow& row : impl_->rows) {
      if (row.r.contains(x, y)) {
        pickModel(shared, row.bay, row.index);
        state.openPicker = -1;
        return true;
      }
    }
    state.openPicker = -1;
    return true;
  }
  const Cell* c = hit(x, y);
  if (!c) return false;
  if (button == 3) {
    if (c->kind == CellKind::Picker || c->kind == CellKind::Fader ||
        c->kind == CellKind::Knob || c->kind == CellKind::Toggle ||
        c->kind == CellKind::Select) {
      state.editParam = static_cast<int>(c->param);
      state.editText =
          formatEditValue(shared, c->param, shared.get(c->param));
      editFocus_ = true;
      return true;
    }
    return false;
  }
  if (c->kind == CellKind::Picker) {
    state.openPicker = c->bay;
    return true;
  }
  if (c->kind == CellKind::Toggle) {
    shared.set(c->param, shared.get(c->param) > 0.5 ? 0.0 : 1.0);
    return true;
  }
  if (c->kind == CellKind::Select) {
    cycleSelect(shared, c->param, 1);
    return true;
  }
  // Knob or Fader: double-click resets, otherwise begin a drag.
  const auto now = std::chrono::steady_clock::now();
  const bool twice =
      state.lastClickParam == c->param &&
      now - state.lastClickTime < std::chrono::milliseconds(350);
  state.lastClickParam = twice ? 0xffffffffu : c->param;
  state.lastClickTime = now;
  if (twice) {
    shared.set(c->param, spec(c->param).def);
    state.dragParam = -1;
    return true;
  }
  state.dragParam = static_cast<int>(c->param);
  state.dragFader = c->kind == CellKind::Fader;
  state.dragStartY = y;
  state.dragStartValue = shared.get(c->param);
  if (state.dragFader) {
    const double top = c->r.y + 8;
    const double bot = c->r.y + c->r.h - 22;
    const double f = clamp01((bot - y) / std::max(1.0, bot - top));
    const ParamSpec& s = spec(c->param);
    shared.set(c->param, s.min + f * (s.max - s.min));
  }
  return true;
}

bool Panel::mouseMove(Shared& shared, PanelState& state, double x, double y) {
  if (state.dragParam < 0) return false;
  rebuildLayout(shared, state);
  const Cell* c = nullptr;
  for (const Cell& cell : impl_->cells) {
    if (static_cast<int>(cell.param) == state.dragParam &&
        (cell.kind == CellKind::Knob || cell.kind == CellKind::Fader)) {
      c = &cell;
      break;
    }
  }
  if (!c) {
    // The dragged model's control vanished (picker changed) — end the drag.
    state.dragParam = -1;
    return false;
  }
  if (state.dragFader) {
    const double top = c->r.y + 8;
    const double bot = c->r.y + c->r.h - 22;
    const double f = clamp01((bot - y) / std::max(1.0, bot - top));
    const ParamSpec& s = spec(c->param);
    shared.set(c->param, s.min + f * (s.max - s.min));
    return true;
  }
  const ParamSpec& s = spec(c->param);
  const double perPixel =
      s.stepped ? 1.0 / 18.0 : (s.max - s.min) / 200.0;
  const double v = state.dragStartValue + (state.dragStartY - y) * perPixel;
  shared.set(c->param, v);
  return true;
}

bool Panel::mouseUp(PanelState& state) {
  if (state.dragParam >= 0) {
    state.dragParam = -1;
    return true;
  }
  return false;
}

bool Panel::wheel(Shared& shared, PanelState& state, double x, double y,
                  double steps) {
  if (steps == 0.0) return false;
  rebuildLayout(shared, state);
  if (state.openPicker >= 0 || state.editParam >= 0) return false;
  const Cell* c = hit(x, y);
  if (!c) return false;
  const int dir = steps > 0 ? 1 : -1;
  if (c->kind == CellKind::Select || c->kind == CellKind::Toggle) {
    if (c->kind == CellKind::Toggle) {
      shared.set(c->param, shared.get(c->param) > 0.5 ? 0.0 : 1.0);
    } else {
      cycleSelect(shared, c->param, dir);
    }
    return true;
  }
  if (c->kind == CellKind::Knob || c->kind == CellKind::Fader) {
    const ParamSpec& s = spec(c->param);
    if (s.stepped) {
      shared.set(c->param, shared.get(c->param) + dir);
    } else {
      shared.set(c->param,
                 shared.get(c->param) + steps * (s.max - s.min) * 0.02);
    }
    return true;
  }
  return false;
}

bool Panel::key(Shared& shared, PanelState& state, int cp) {
  if (state.openPicker >= 0) {
    if (cp == 27) {
      state.openPicker = -1;
      return true;
    }
    return false;
  }
  if (state.editParam < 0) return false;
  if (cp == 27) {
    commitEdit(shared, state, false);
    editFocus_ = false;
    return true;
  }
  if (cp == 13 || cp == 10) {
    commitEdit(shared, state, true);
    editFocus_ = false;
    return true;
  }
  if (cp == 8 || cp == 127) {
    if (!state.editText.empty()) state.editText.pop_back();
    return true;
  }
  if (cp >= 32 && cp < 127) {
    if (state.editText.size() < 32) {
      state.editText.push_back(static_cast<char>(cp));
    }
    return true;
  }
  return false;
}

} // namespace ccs::ui

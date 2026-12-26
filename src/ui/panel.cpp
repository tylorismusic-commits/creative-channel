// Creative Channel Suite — editor panel
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Three 500-series bays (COLOUR / COMPRESSOR / EQUALISER) in a rack frame,
// each drawn in the faceplate palette and control grouping of the selected
// hardware/source model, followed by the fixed channel strip in Suite Channel
// and Focus Channel style.
#include "panel.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>

#include <cairo-ft.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include "../presets.hpp"
#include "../state.hpp"
#include "../value_text.hpp"
#include "geometry.hpp"
#include "skins.hpp"

namespace ccs::ui {
namespace {

constexpr double kPi = 3.14159265358979323846;

void setRgb(cairo_t* cr, Rgb c, double a = 1.0) {
  cairo_set_source_rgba(cr, c.r, c.g, c.b, a);
}
Rgb mixc(Rgb a, Rgb b, double t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
          a.b + (b.b - a.b) * t};
}
double clamp01(double v) { return std::max(0.0, std::min(1.0, v)); }

uint32_t pickerParam(int bay) {
  return bay == 0 ? P_COLOR_MODEL : (bay == 1 ? P_COMP_MODEL : P_EQ_TYPE);
}
int pickerCount(int bay) {
  return bay == 0 ? kColourModelCount
                  : (bay == 1 ? kCompModelCount : kEqModelCount);
}

void text(cairo_t* cr, cairo_font_face_t* font, double x, double y,
          double size, Rgb c, const char* s, int align = 0, double alpha = 1.0) {
  cairo_set_font_face(cr, font);
  cairo_set_font_size(cr, size);
  setRgb(cr, c, alpha);
  cairo_text_extents_t te{};
  cairo_text_extents(cr, s, &te);
  double tx = x;
  if (align == 0) tx = x - te.x_advance * 0.5;
  else if (align == 1) tx = x - te.x_advance;
  cairo_new_path(cr);
  cairo_move_to(cr, tx, y);
  cairo_show_text(cr, s);
  cairo_new_path(cr);
}

// Short label for the API 560 faders: "31 Hz" -> "31", "1 kHz" -> "1K".
std::string faderShortName(const char* name) {
  std::string s = name ? name : "";
  const size_t sp = s.find(' ');
  if (sp != std::string::npos) {
    const bool khz = s.find("kHz") != std::string::npos;
    s = s.substr(0, sp);
    if (khz) s += "K";
  }
  return s;
}

std::string replaceAll(std::string s, const char* from, const char* to) {
  const std::string f = from;
  const size_t n = f.size();
  size_t pos = 0;
  while ((pos = s.find(f, pos)) != std::string::npos) {
    s.replace(pos, n, to);
    pos += std::strlen(to);
  }
  return s;
}

std::string shortCompLabel(const char* raw) {
  std::string s = raw ? raw : "";
  s = replaceAll(s, "Threshold", "Thresh");
  s = replaceAll(s, "Distortion", "Dist");
  s = replaceAll(s, "Saturation", "Sat");
  s = replaceAll(s, "Character", "Char");
  s = replaceAll(s, "Intensity", "Int");
  s = replaceAll(s, "Sidechain", "SC");
  s = replaceAll(s, "Auto Makeup", "Auto Mk");
  s = replaceAll(s, "Auto Rel.", "Auto Rel");
  s = replaceAll(s, "Attack Mode", "Atk Mode");
  s = replaceAll(s, "Stereo Mode", "St Mode");
  s = replaceAll(s, "Drum Type", "Drum");
  s = replaceAll(s, "Sat Drive", "Sat Drv");
  s = replaceAll(s, "Noise Red.", "Noise Red");
  s = replaceAll(s, "Peak Red.", "Peak Red");
  return s;
}

std::string fixedLabel(uint32_t p) {
  switch (p) {
    case P_INPUT: return "Input";
    case P_POLARITY: return "Polarity";
    case P_COLOUR_IN: return "Colour In";
    case P_DEESS_SENS: return "Sens";
    case P_DEESS_MIX: return "Mix";
    case P_DEESS_FREQ: return "Freq";
    case P_DEESS_IN: return "De-Ess";
    case P_DEESS_LISTEN: return "Listen";
    case P_THD: return "THD";
    case P_GATE_THRESHOLD: return "Thresh";
    case P_GATE_RANGE: return "Range";
    case P_GATE_RELEASE: return "Release";
    case P_GATE_HOLD: return "Hold";
    case P_GATE_IN: return "Gate In";
    case P_GATE_FAST: return "F.Atk";
    case P_GATE_MODE: return "Mode";
    default: return spec(p).name ? spec(p).name : "";
  }
}

// Concise bay legend for the EQ model controls: "Band 2 Frequency" -> "FREQ".
std::string shortEqLabel(uint32_t param) {
  switch (param) {
    case P_FEQ_TYPE: return "Slope";
    case P_FEQ_ALL: return "All EQ";
    case P_FEQ_LF_GAIN: case P_FEQ_LM_GAIN: case P_FEQ_HM_GAIN:
    case P_FEQ_HF_GAIN: case P_RES_LF_GAIN: case P_RES_LM_GAIN:
    case P_RES_HM_GAIN: case P_RES_HF_GAIN: return "Gain";
    case P_FEQ_LF_FREQ: case P_FEQ_LM_FREQ: case P_FEQ_HM_FREQ:
    case P_FEQ_HF_FREQ: case P_FEQ_PEAK_FREQ: case P_RES_LF_FREQ:
    case P_RES_LM_FREQ: case P_RES_HM_FREQ: case P_RES_HF_FREQ: return "Freq";
    case P_FEQ_LM_Q: case P_FEQ_HM_Q: case P_RES_LM_Q: case P_RES_HM_Q:
      return "Q";
    case P_FEQ_LF_IN: case P_FEQ_LM_IN: case P_FEQ_HM_IN: case P_FEQ_HF_IN:
      return "In";
    case P_FEQ_LF_BELL: case P_FEQ_HF_BELL: case P_RES_LF_BELL:
    case P_RES_HF_BELL: return "Bell";
    case P_FEQ_LM_X3: case P_FEQ_HM_X3: return "x3";
    case P_FEQ_PEAK_GAIN: return "Peak";
    case P_FEQ_PEAK_IN: return "Peak In";
    case P_FEQ_PEAK_X10: return "x10";
    case P_FEQ_HPF: case P_4K_HPF: return "HPF";
    case P_FEQ_LPF: case P_4K_LPF: return "LPF";
    case P_FEQ_HPF_X3: return "HPF x3";
    case P_FEQ_LPF_DIV3: return "LPF /3";
    case P_4K_TYPE: return "EQ Type";
    default: break;
  }
  std::string s = spec(param).name ? spec(param).name : "";
  if (s.rfind("Band ", 0) == 0 && s.size() > 7 && s[5] >= '1' && s[5] <= '4') {
    s = s.substr(7);
  }
  s = replaceAll(s, "High Pass Filter", "HPF");
  s = replaceAll(s, "Low Pass Filter", "LPF");
  s = replaceAll(s, "Low Boost", "Boost");
  s = replaceAll(s, "Low Atten", "Atten");
  s = replaceAll(s, "Low Freq", "Freq");
  s = replaceAll(s, "High Boost", "Boost");
  s = replaceAll(s, "High Atten", "Atten");
  s = replaceAll(s, "Atten Select", "Cut Freq");
  s = replaceAll(s, "High Freq", "Freq");
  s = replaceAll(s, "Frequency", "Freq");
  s = replaceAll(s, "Bandwidth", "BW");
  s = replaceAll(s, "Peak Gain", "Peak");
  s = replaceAll(s, "Input Transformer", "Xfmr");
  s = replaceAll(s, "Transformer Drive", "Drive");
  s = replaceAll(s, "Treble", "High");
  return s;
}

const Rect kRack{12, 12 + kHeaderH, 852, 676};
const Rect kBayColour{24, 48 + kHeaderH, 204, 604};
const Rect kBayComp{238, 48 + kHeaderH, 250, 604};
const Rect kBayEq{498, 48 + kHeaderH, 356, 604};
const Rect kStrip{874, 12 + kHeaderH, 242, 676};
const Rect kSheetNeutral{0, 0, 0, 0};

// Suite Channel's coloured accents per Patina colour; Suite Rack colours use
// their module accent.
Rgb stripAccentFor(const Shared& shared) {
  static const Rgb patina[5] = {{0.90, 0.55, 0.22}, {0.30, 0.76, 0.66},
                                {0.40, 0.62, 0.92}, {0.72, 0.48, 0.88},
                                {0.38, 0.66, 0.54}};
  const int m = shared.colourModel();
  if (m < 5) return patina[m];
  return colourSkin(m).btnOn;
}

bool isC4cGateParam(uint32_t p) {
  return p == P_GATE_IN || p == P_GATE_THRESHOLD || p == P_GATE_RANGE ||
         p == P_GATE_RELEASE || p == P_GATE_FAST || p == P_GATE_MODE ||
         p == P_GATE_HOLD;
}

struct KnobPal {
  Rgb cap, edge, ind;
};
// Suite Channel knob caps: gate green, filters light grey, the rest blue.
KnobPal stripPalette(uint32_t p) {
  switch (p) {
    case P_GATE_THRESHOLD:
    case P_GATE_RANGE:
    case P_GATE_RELEASE:
    case P_GATE_HOLD:
      return {{0.26, 0.56, 0.30}, {0.06, 0.22, 0.09}, {0.90, 1.0, 0.88}};
    case P_HPF:
    case P_LPF:
      return {{0.72, 0.74, 0.76}, {0.40, 0.42, 0.45}, {0.10, 0.11, 0.12}};
    default:
      return {{0.20, 0.52, 0.82}, {0.07, 0.27, 0.46}, {0.92, 0.96, 1.0}};
  }
}

} // namespace

// ---------------------------------------------------------------------------
// Classification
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
  std::deque<std::string> labelStore;
  std::vector<Caption> captions;
  struct StripSection {
    Rect r;
    std::string title;
  };
  std::vector<StripSection> stripSections;
  Rect meterRect;
  std::vector<ModelRow> rows;
  Rect sheet;
  bool sheetOpen = false;
  // Presets.
  struct PresetRow {
    int row = 0;
    int kind = 0;  // 0 category, 1 factory, 2 user
    int index = 0;
    std::string text;
    std::string detail;
  };
  std::vector<PresetRow> presetRows;
  int presetRowCount = 0;
  Rect presetSheet, presetListRect, presetSaveRect, presetCloseRect;
  Rect presetTrackRect;
  std::array<double, P_COUNT> baseline{};
  bool baselineInit = false;
  std::vector<std::string> userNames;
  std::vector<std::string> userPaths;
  std::vector<std::string> userDetails;
};

namespace {
constexpr int kPresetVisibleRows = 17;
constexpr double kPresetRowH = 26.0;

std::string presetDir() {
  const char* xdg = std::getenv("XDG_CONFIG_HOME");
  std::string base = (xdg && *xdg) ? std::string(xdg)
                                   : (std::string(std::getenv("HOME") ? std::getenv("HOME") : ".") +
                                      "/.config");
  return base + "/creativechannel/presets";
}

// Comp Suite-style power button glyph in a dark socket.
void drawPowerGlyph(cairo_t* cr, double x, double y, double r, bool on) {
  cairo_new_path(cr);
  setRgb(cr, rgb(0, 0, 0), 0.45);
  cairo_arc(cr, x, y + 1.0, r + 1.0, 0, 2 * kPi);
  cairo_fill(cr);
  cairo_pattern_t* pw = cairo_pattern_create_linear(0, y - r, 0, y + r);
  cairo_pattern_add_color_stop_rgb(pw, 0.0, 0.22, 0.23, 0.26);
  cairo_pattern_add_color_stop_rgb(pw, 1.0, 0.09, 0.10, 0.12);
  cairo_arc(cr, x, y, r, 0, 2 * kPi);
  cairo_set_source(cr, pw);
  cairo_fill(cr);
  cairo_pattern_destroy(pw);
  cairo_new_path(cr);
  cairo_set_line_width(cr, 1.0);
  cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.18);
  cairo_arc(cr, x, y, r - 0.5, 0, 2 * kPi);
  cairo_stroke(cr);
  if (on) {
    cairo_new_path(cr);
    cairo_set_source_rgba(cr, 0.30, 0.78, 1.0, 0.25);
    cairo_set_line_width(cr, 4.5);
    cairo_arc(cr, x, y, r * 0.47, -kPi / 2 + 0.6, -kPi / 2 + 2 * kPi - 0.6);
    cairo_stroke(cr);
  }
  setRgb(cr, on ? rgb(0.42, 0.88, 1.0) : rgb(0.44, 0.46, 0.50));
  cairo_new_path(cr);
  cairo_set_line_width(cr, 2.2);
  cairo_arc(cr, x, y, r * 0.47, -kPi / 2 + 0.6, -kPi / 2 + 2 * kPi - 0.6);
  cairo_stroke(cr);
  cairo_move_to(cr, x, y - r * 0.60);
  cairo_line_to(cr, x, y - r * 0.07);
  cairo_stroke(cr);
}
} // namespace

static const Skin& skinOf(const Cell& c) {
  if (c.style < 0) return kStripSkin;
  if (c.bay == 0) return colourSkin(c.style);
  if (c.bay == 1) return compSkin(c.style);
  return eqSkin(c.style);
}

Panel::Panel() : impl_(new Impl()) {
  impl_->fallback = cairo_toy_font_face_create(
      "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
  impl_->font = impl_->fallback;
}

Panel::~Panel() {
  if (impl_->font && impl_->font != impl_->fallback) {
    cairo_font_face_destroy(impl_->font);
  }
  if (impl_->fallback) cairo_font_face_destroy(impl_->fallback);
  if (impl_->face) FT_Done_Face(impl_->face);
  if (impl_->ft) FT_Done_FreeType(impl_->ft);
  delete impl_;
}

void Panel::loadFont(const std::string& resourceDir) {
  if (!impl_->ft && FT_Init_FreeType(&impl_->ft) != 0) return;
  const std::string path = resourceDir + "/Jost-ExtraBold.ttf";
  if (FT_New_Face(impl_->ft, path.c_str(), 0, &impl_->face) != 0) return;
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

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------
void Panel::rebuildLayout(const Shared& shared, PanelState& state) {
  impl_->cells.clear();
  impl_->labelStore.clear();
  impl_->captions.clear();
  impl_->stripSections.clear();
  impl_->rows.clear();
  impl_->meterRect = {0, 0, 0, 0};
  impl_->sheetOpen = state.openPicker >= 0;
  // Plugin header: power button, preset bar, bus and oversampling.
  {
    Cell p;
    p.kind = CellKind::Toggle;
    p.param = P_ENABLED;
    p.label = "PWR";
    p.r = {14, 8, 48, 46};
    impl_->cells.push_back(p);
    Cell prev;
    prev.kind = CellKind::PresetPrev;
    prev.r = {74, 13, 26, 34};
    impl_->cells.push_back(prev);
    Cell open;
    open.kind = CellKind::PresetOpen;
    open.r = {100, 13, 296, 34};
    impl_->cells.push_back(open);
    Cell next;
    next.kind = CellKind::PresetNext;
    next.r = {396, 13, 26, 34};
    impl_->cells.push_back(next);
    Cell save;
    save.kind = CellKind::PresetSave;
    save.r = {426, 16, 52, 28};
    impl_->cells.push_back(save);
    Cell bus;
    bus.kind = CellKind::Select;
    bus.param = P_BUS;
    bus.r = {994, 12, 88, 22};
    impl_->cells.push_back(bus);
    Cell os;
    os.kind = CellKind::Select;
    os.param = P_OVERSAMPLE;
    os.r = {994, 36, 88, 20};
    impl_->cells.push_back(os);
  }
  layoutBay(shared, 0, kBayColour);
  layoutBay(shared, 1, kBayComp);
  layoutBay(shared, 2, kBayEq);
  layoutStrip(shared);
  if (state.presetBrowserOpen) {
    layoutPresetBrowser(shared, state);
  }

  if (state.openPicker >= 0) {
    const int bay = state.openPicker;
    const int n = pickerCount(bay);
    const double rowH = bay == 0 ? 30.0 : (bay == 1 ? 36.0 : 42.0);
    const double sheetX = (kBaseWidth - 620.0) * 0.5;
    const double sheetW = 620.0;
    const double headerH = 44.0;
    const double sheetY = bay == 0 ? 56.0 : (bay == 1 ? 96.0 : 140.0);
    const double sheetH = headerH + n * rowH + 14.0;
    impl_->sheet = {sheetX, sheetY, sheetW, sheetH};
    for (int i = 0; i < n; ++i) {
      ModelRow row;
      row.bay = bay;
      row.index = i;
      row.r = {sheetX + 10, sheetY + headerH + i * rowH, sheetW - 20, rowH - 2};
      impl_->rows.push_back(row);
    }
  }
}

void Panel::layoutBay(const Shared& shared, int bay, const Rect& box) {
  const int model = bay == 0 ? shared.colourModel()
                             : (bay == 1 ? shared.compModel() : shared.eqModel());
  // Dynamic block list: the COLOUR module also carries INPUT and the
  // DE-ESSER / THD stage; the COMPRESSOR module carries the GATE at the
  // bottom; the EQUALISER module is just the picked EQ.
  std::vector<BlockDef> blocks;
  if (bay == 0) {
    blocks.push_back(kColourInputBlock);
    for (int b = 0; b < 4 && kColourBlocks[model][b].title; ++b) {
      blocks.push_back(kColourBlocks[model][b]);
    }
    blocks.push_back(kColourDeEssBlock);
  } else if (bay == 1) {
    // COMP IN button at the top for every compressor model except Channel 4
    // Comp, which carries it in its own reference-style layout.
    if (model != 11) blocks.push_back(kCompInBlock);
    for (int b = 0; b < 5 && kCompBlocks[model][b].title; ++b) {
      blocks.push_back(kCompBlocks[model][b]);
    }
    blocks.push_back(kCompGateBlock);
  } else {
    for (int b = 0; b < 7 && kEqBlocks[model][b].title; ++b) {
      blocks.push_back(kEqBlocks[model][b]);
    }
  }
  const int maxBlocks = static_cast<int>(blocks.size());

  // Nameplate is the picker.
  Cell pick;
  pick.kind = CellKind::Picker;
  pick.param = pickerParam(bay);
  pick.bay = bay;
  pick.style = model;
  pick.r = {box.x + 6, box.y + 6, box.w - 12, 42};
  impl_->cells.push_back(pick);

  const double bodyTop = box.y + 50.0;
  const double bodyBottom = box.y + box.h - 26.0;
  const double innerX = box.x + 10.0;
  // Channel 4 Comp reserves a narrow column on the right for its GR LED
  // ladder, as on the 500-series module reference.
  const double ledW = (bay == 1 && model == 11) ? 26.0 : 0.0;
  const double innerW = box.w - 20.0 - ledW;
  const bool faderMode = (bay == 2 && model == 0);  // API 560 graphic faders

  if (bay == 1 && model == 11) {
    // Channel 4 Comp: reproduce the 500-series console channel dynamics
    // reference layout (SSL E-DYN style) control for control.
    auto X = [&](double rx) {
      return box.x + (rx - 108.0) / 172.0 * box.w;
    };
    auto Y = [&](double ry) {
      return box.y + 50.0 + (ry - 60.0) * ((box.h - 76.0) / 573.0);
    };
    auto knob = [&](uint32_t param, const char* label, double cx,
                    double cy, bool small) {
      Cell c;
      c.kind = CellKind::Knob;
      c.param = param;
      c.bay = bay;
      c.style = model;
      impl_->labelStore.push_back(label);
      c.label = impl_->labelStore.back().c_str();
      const double off = small ? 16.0 : 34.0;
      const double halfW = small ? 24.0 : 37.0;
      const double h = small ? 54.0 : 78.0;
      c.r = {cx - halfW, cy - off, halfW * 2.0, h};
      impl_->cells.push_back(c);
    };
    auto button = [&](uint32_t param, const char* label, CellKind kind,
                      double x, double y, double w, double h) {
      Cell c;
      c.kind = kind;
      c.param = param;
      c.bay = bay;
      c.style = model;
      impl_->labelStore.push_back(label);
      c.label = impl_->labelStore.back().c_str();
      c.r = {x, y, w, h};
      impl_->cells.push_back(c);
    };
    knob(P_C4C_RATIO, "RATIO", X(163), Y(98), false);
    knob(P_C4C_THRESHOLD, "THRESH", X(232), Y(158), false);
    knob(P_C4C_RELEASE, "RELEASE", X(163), Y(225), false);
    button(P_C4C_REL, "REL", CellKind::Toggle, X(152) - 57, Y(166) - 17, 72,
           34);
    button(P_C4C_FAST, "FAST ATTK", CellKind::Toggle, X(232) - 15,
           Y(234) - 17, 78, 34);
    button(P_COMP_IN, "IN", CellKind::Toggle, X(158) - 31, Y(312) - 21, 62,
           42);
    knob(P_GATE_RANGE, "RANGE", X(163), Y(421), false);
    knob(P_GATE_THRESHOLD, "THRESH", X(232), Y(488), false);
    knob(P_GATE_RELEASE, "RELEASE", X(163), Y(555), false);
    knob(P_GATE_HOLD, "HOLD", X(196), Y(555), true);
    button(P_GATE_IN, "GATE IN", CellKind::Toggle, X(158) - 57, Y(487) - 17,
           72, 34);
    button(P_GATE_FAST, "FAST ATTK", CellKind::Toggle, X(232) - 15,
           Y(557) - 17, 78, 34);
    button(P_GATE_MODE, "MODE", CellKind::StepKnob, X(197) - 18, Y(600) - 16,
           36, 38);
    return;
  }

  if (faderMode) {
    // API 560: ten horizontal band sliders stacked down the module.
    Caption cap;
    cap.r = {innerX, bodyTop + 1, innerW, 13};
    cap.text = "GRAPHIC EQUALISER";
    cap.style = model;
    cap.size = 8.0;
    impl_->captions.push_back(cap);
    const double top = bodyTop + 18.0;
    const double rowH = (bodyBottom - top) / 10.0;
    for (int i = 0; i < 10; ++i) {
      // 500-series reference order: 16 kHz at the top, 31 Hz at the bottom.
      const uint32_t param =
          P_EQ_BASE + static_cast<uint32_t>(9 - i);
      Cell c;
      c.kind = CellKind::HFader;
      c.param = param;
      c.bay = bay;
      c.style = model;
      impl_->labelStore.push_back(faderShortName(spec(param).name));
      c.label = impl_->labelStore.back().c_str();
      c.r = {innerX, top + i * rowH, innerW, rowH};
      impl_->cells.push_back(c);
    }
    return;
  }

  int totalRows = 0;
  int titleCount = 0;
  for (int b = 0; b < maxBlocks; ++b) {
    const BlockDef& blk = blocks[static_cast<size_t>(b)];
    totalRows += (blk.n + blk.cols - 1) / blk.cols;
    if (blk.title[0]) ++titleCount;
  }
  const double gapH = maxBlocks > 1 ? (maxBlocks - 1) * 5.0 : 0.0;
  const double titleH = titleCount * 17.0;
  const double avail = bodyBottom - bodyTop - titleH - gapH - totalRows * 2.0;
  const double maxCell = bay == 0 ? 104.0 : (bay == 1 ? 92.0 : 86.0);
  const double cellH = std::clamp(avail / std::max(1, totalRows), 32.0, maxCell);
  const double used = titleH + gapH + totalRows * (cellH + 2.0);
  double cursor = bodyTop + std::max(0.0, (bodyBottom - bodyTop - used) * 0.5);

  for (int b = 0; b < maxBlocks; ++b) {
    const BlockDef& blk = blocks[static_cast<size_t>(b)];
    if (b > 0) cursor += 5.0;
    if (blk.title[0]) {
      Caption cap;
      cap.r = {innerX, cursor + 1, innerW, 13};
      cap.text = upper(blk.title);
      cap.style = model;
      cap.size = 8.0;
      cap.align = 0;
      impl_->captions.push_back(cap);
      cursor += 17.0;
    }
    const int rows = (blk.n + blk.cols - 1) / blk.cols;
    const double cellW = innerW / blk.cols;
    for (int row = 0; row < rows; ++row) {
      const int first = row * blk.cols;
      const int count = std::min(blk.cols, blk.n - first);
      const double offset = (blk.cols - count) * cellW * 0.5;
      for (int j = 0; j < count; ++j) {
        const uint32_t param = blk.p[first + j];
        Cell c;
        c.param = param;
        c.bay = bay;
        c.style = model;
        std::string lab;
        if (bay == 2) {
          lab = shortEqLabel(param);
        } else if (bay == 1) {
          const bool gateFixed =
              param == P_GATE_HOLD ||
              (param >= P_GATE_IN && param <= P_GATE_MODE);
          lab = gateFixed ? fixedLabel(param)
                          : shortCompLabel(bayControlLabel(bay, model, param));
        } else {
          const bool fixed = (param == P_INPUT || param == P_POLARITY ||
                              param == P_COLOUR_IN ||
                              (param >= P_DEESS_IN && param <= P_THD));
          lab = fixed ? fixedLabel(param)
                      : std::string(bayControlLabel(bay, model, param));
        }
        impl_->labelStore.push_back(lab);
        c.label = impl_->labelStore.back().c_str();
        c.kind = kindFor(param);
        // Multi-position stepped controls on the modules are detented rotary
        // knobs (Pultec, 550A, ratio/attack switches, AIR band, ...), not
        // flat pills; only the strip keeps selector pills for gate mode etc.
        if (c.kind == CellKind::Select) {
          c.kind = CellKind::StepKnob;
        }
        if (param == P_COLOR_AMOUNT && bay == 0 && model == 5) {
          c.kind = CellKind::Toggle;  // Reel Type selector
        }
        c.r = {innerX + offset + j * cellW + 2, cursor, cellW - 4, cellH};
        impl_->cells.push_back(c);
      }
      cursor += cellH + 2.0;
    }
  }
}

void Panel::layoutStrip(const Shared& shared) {
  (void)shared;
  auto add = [&](CellKind kind, uint32_t param, const char* label, double x,
                 double y, double w, double h) {
    Cell c;
    c.kind = kind;
    c.param = param;
    c.bay = -1;
    c.style = -1;
    c.label = label;
    c.r = {x, y, w, h};
    impl_->cells.push_back(c);
  };
  const double innerX = 884.0;
  const double innerW = 222.0;
  double y = kStrip.y + 10.0;
  const int nBlocks = static_cast<int>(sizeof(kStripBlocks) /
                                       sizeof(kStripBlocks[0]));
  for (int b = 0; b < nBlocks; ++b) {
    const BlockDef& blk = kStripBlocks[b];
    const int rows = (blk.n + blk.cols - 1) / blk.cols;
    const double secH = 28.0 + rows * 46.0 + 2.0;
    Impl::StripSection sec;
    sec.r = {880, y, 230, secH};
    sec.title = blk.title;
    impl_->stripSections.push_back(sec);
    const double cellW = innerW / blk.cols;
    double cy = y + 28.0;
    for (int row = 0; row < rows; ++row) {
      const int first = row * blk.cols;
      const int count = std::min(blk.cols, blk.n - first);
      const double offset = (blk.cols - count) * cellW * 0.5;
      for (int j = 0; j < count; ++j) {
        const uint32_t param = blk.p[first + j];
        const char* label = nullptr;
        switch (param) {
          case P_INPUT: label = "INPUT"; break;
          case P_POLARITY: label = "POLARITY"; break;
          case P_COLOUR_IN: label = "COLOUR IN"; break;
          case P_GATE_THRESHOLD: label = "THRESH"; break;
          case P_GATE_RANGE: label = "RANGE"; break;
          case P_GATE_RELEASE: label = "RELEASE"; break;
          case P_GATE_HOLD: label = "HOLD"; break;
          case P_GATE_IN: label = "GATE IN"; break;
          case P_GATE_FAST: label = "F.ATK"; break;
          case P_GATE_MODE: label = "MODE"; break;
          case P_DEESS_SENS: label = "SENS"; break;
          case P_DEESS_MIX: label = "MIX"; break;
          case P_DEESS_FREQ: label = "FREQ"; break;
          case P_DEESS_IN: label = "DE-ESS"; break;
          case P_DEESS_LISTEN: label = "LISTEN"; break;
          case P_THD: label = "THD"; break;
          case P_HPF: label = "HPF"; break;
          case P_LPF: label = "LPF"; break;
          case P_EQ_MIX: label = "EQ MIX"; break;
          case P_EQ_IN: label = "EQ IN"; break;
          case P_DYN_POST: label = "DYN POST"; break;
          default: label = spec(param).name; break;
        }
        add(kindFor(param), param, label, innerX + offset + j * cellW + 1,
            cy, cellW - 2, 45);
      }
      cy += 46.0;
    }
    y += secH + 4.0;
  }

  // Output section fills the remaining strip height.
  const double outY = y;
  const double outH = 686.0 - outY;
  Impl::StripSection sec;
  sec.r = {880, outY, 230, outH};
  sec.title = "OUTPUT";
  impl_->stripSections.push_back(sec);
  add(CellKind::Toggle, P_LIMITER_ON, "LIMIT", 1036, outY + 6, 66, 24);
  const double faderTop = outY + 30.0;
  const double faderH = std::max(48.0, 684.0 - faderTop);
  add(CellKind::Fader, P_OUTPUT, "OUTPUT", 886, faderTop, 74, faderH);
  impl_->meterRect = {962, faderTop, 144, faderH};
}

const Cell* Panel::hit(double x, double y) const {
  for (size_t i = impl_->cells.size(); i-- > 0;) {
    if (impl_->cells[i].r.contains(x, y)) return &impl_->cells[i];
  }
  return nullptr;
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------
void Panel::drawFace(cairo_t* cr) {
  cairo_pattern_t* pat = cairo_pattern_create_linear(0, 0, 0, kBaseHeight);
  cairo_pattern_add_color_stop_rgb(pat, 0.0, 0.10, 0.11, 0.13);
  cairo_pattern_add_color_stop_rgb(pat, 1.0, 0.045, 0.05, 0.06);
  cairo_rectangle(cr, 0, 0, kBaseWidth, kBaseHeight);
  cairo_set_source(cr, pat);
  cairo_fill(cr);
  cairo_pattern_destroy(pat);
}

void Panel::drawRackFrame(cairo_t* cr) {
  cairo_new_path(cr);
  // Rack cabinet.
  roundRect(cr, kRack.x, kRack.y, kRack.w, kRack.h, 8.0);
  cairo_pattern_t* pat = cairo_pattern_create_linear(0, kRack.y, 0, kRack.y + kRack.h);
  cairo_pattern_add_color_stop_rgb(pat, 0.0, 0.19, 0.20, 0.225);
  cairo_pattern_add_color_stop_rgb(pat, 0.5, 0.115, 0.12, 0.135);
  cairo_pattern_add_color_stop_rgb(pat, 1.0, 0.075, 0.078, 0.09);
  cairo_set_source(cr, pat);
  cairo_fill_preserve(cr);
  cairo_pattern_destroy(pat);
  setRgb(cr, rgb(0.26, 0.27, 0.30));
  cairo_set_line_width(cr, 1.2);
  cairo_stroke(cr);

  // Top and bottom rack rails (brushed aluminium) with threaded holes.
  const Rect rails[2] = {{16, kRack.y + 4, 844, 26},
                         {16, kRack.y + kRack.h - 30, 844, 26}};
  const Rect bays[3] = {kBayColour, kBayComp, kBayEq};
  for (const Rect& rail : rails) {
    cairo_new_path(cr);
    roundRect(cr, rail.x, rail.y, rail.w, rail.h, 3.0);
    cairo_pattern_t* rp = cairo_pattern_create_linear(0, rail.y, 0, rail.y + rail.h);
    cairo_pattern_add_color_stop_rgb(rp, 0.0, 0.52, 0.54, 0.57);
    cairo_pattern_add_color_stop_rgb(rp, 0.28, 0.36, 0.375, 0.40);
    cairo_pattern_add_color_stop_rgb(rp, 0.62, 0.25, 0.26, 0.28);
    cairo_pattern_add_color_stop_rgb(rp, 1.0, 0.40, 0.42, 0.45);
    cairo_set_source(cr, rp);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(rp);
    setRgb(cr, rgb(0.08, 0.085, 0.095));
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    // Rack holes.
    for (const Rect& bay : bays) {
      for (int h = 0; h < 3; ++h) {
        const double hx = bay.x + bay.w * (0.22 + 0.28 * h);
        const double hy = rail.y + rail.h * 0.5;
        cairo_new_path(cr);
        cairo_arc(cr, hx, hy, 4.6, 0, 2 * kPi);
        setRgb(cr, rgb(0.07, 0.075, 0.085));
        cairo_fill(cr);
        cairo_new_path(cr);
        cairo_arc(cr, hx, hy, 4.6, 0, 2 * kPi);
        setRgb(cr, rgb(0.62, 0.64, 0.67), 0.35);
        cairo_set_line_width(cr, 1.0);
        cairo_stroke(cr);
      }
    }
  }
}

void Panel::drawBay(cairo_t* cr, int bay, const Rect& box, const Shared& shared,
                    PanelState& state) {
  cairo_new_path(cr);
  const int model = bay == 0 ? shared.colourModel()
                             : (bay == 1 ? shared.compModel() : shared.eqModel());
  const Skin& sk = bay == 0 ? colourSkin(model)
                            : (bay == 1 ? compSkin(model) : eqSkin(model));
  // Faceplate.
  roundRect(cr, box.x, box.y, box.w, box.h, 4.0);
  cairo_pattern_t* pat = cairo_pattern_create_linear(0, box.y, 0, box.y + box.h);
  cairo_pattern_add_color_stop_rgb(pat, 0.0, sk.bodyTop.r, sk.bodyTop.g, sk.bodyTop.b);
  cairo_pattern_add_color_stop_rgb(pat, 0.55, mixc(sk.bodyTop, sk.bodyBottom, 0.45).r,
                                   mixc(sk.bodyTop, sk.bodyBottom, 0.45).g,
                                   mixc(sk.bodyTop, sk.bodyBottom, 0.45).b);
  cairo_pattern_add_color_stop_rgb(pat, 1.0, sk.bodyBottom.r, sk.bodyBottom.g, sk.bodyBottom.b);
  cairo_set_source(cr, pat);
  cairo_fill_preserve(cr);
  cairo_pattern_destroy(pat);
  setRgb(cr, mixc(sk.bodyBottom, rgb(0, 0, 0), 0.55));
  cairo_set_line_width(cr, 1.2);
  cairo_stroke(cr);
  // FET Blue: 500-series reference has a bright blue stripe across the top
  // of the module behind the nameplate.
  const bool blueBand = (bay == 1 && model == 0);
  if (blueBand) {
    cairo_save(cr);
    roundRect(cr, box.x, box.y, box.w, box.h, 4.0);
    cairo_clip(cr);
    cairo_pattern_t* bp = cairo_pattern_create_linear(0, box.y, 0, box.y + 50.0);
    cairo_pattern_add_color_stop_rgb(bp, 0.0, 0.19, 0.37, 0.84);
    cairo_pattern_add_color_stop_rgb(bp, 1.0, 0.09, 0.21, 0.58);
    cairo_rectangle(cr, box.x, box.y, box.w, 50.0);
    cairo_set_source(cr, bp);
    cairo_fill(cr);
    cairo_pattern_destroy(bp);
    cairo_restore(cr);
  }
  // Diode: PUMP-style cyan accent bus down the left edge with coloured dots.
  if (bay == 1 && model == 4) {
    const double lx = box.x + 6.5;
    const double ly0 = box.y + 72.0;
    const double ly1 = box.y + box.h - 36.0;
    cairo_new_path(cr);
    cairo_move_to(cr, lx, ly0);
    cairo_line_to(cr, lx, ly1);
    setRgb(cr, sk.accent, 0.75);
    cairo_set_line_width(cr, 1.4);
    cairo_stroke(cr);
    const Rgb dotCols[4] = {rgb(0.30, 0.78, 0.38), rgb(0.92, 0.84, 0.20),
                            rgb(0.96, 0.56, 0.16), rgb(0.88, 0.24, 0.18)};
    for (int k = 0; k < 8; ++k) {
      const double dy = ly0 + (ly1 - ly0) * (0.06 + 0.125 * k);
      cairo_new_path(cr);
      cairo_arc(cr, lx, dy, 2.2, 0, 2 * kPi);
      setRgb(cr, dotCols[k % 4]);
      cairo_fill(cr);
    }
  }
  // Top bevel highlight and inner shadow at the bottom.
  cairo_new_path(cr);
  cairo_move_to(cr, box.x + 5, box.y + 1.5);
  cairo_line_to(cr, box.x + box.w - 5, box.y + 1.5);
  setRgb(cr, sk.lightFace ? rgb(1, 1, 1) : rgb(1, 1, 1), sk.lightFace ? 0.35 : 0.14);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);

  // Mounting screws.
  const double sx[2] = {box.x + 10, box.x + box.w - 10};
  const double sy[2] = {box.y + 10, box.y + box.h - 10};
  for (int i = 0; i < 2; ++i) {
    for (int j = 0; j < 2; ++j) {
      const double cx = sx[i], cy = sy[j];
      cairo_new_path(cr);
      cairo_arc(cr, cx, cy, 4.4, 0, 2 * kPi);
      setRgb(cr, mixc(sk.screw, rgb(0, 0, 0), 0.45));
      cairo_fill(cr);
      cairo_new_path(cr);
      cairo_arc(cr, cx, cy, 3.4, 0, 2 * kPi);
      setRgb(cr, sk.screw);
      cairo_fill(cr);
      cairo_new_path(cr);
      cairo_move_to(cr, cx - 2.6, cy - 1.4);
      cairo_line_to(cr, cx + 2.6, cy + 1.4);
      setRgb(cr, mixc(sk.screw, rgb(0, 0, 0), 0.55));
      cairo_set_line_width(cr, 1.1);
      cairo_stroke(cr);
    }
  }

  // Channel 4 Comp: reference face graphics — white COMP and GATE / EXP
  // bars and the 20 / 14 / 10 / 6 / 3 dB LED ladder with dual dots.
  if (bay == 1 && model == 11) {
    auto X = [&](double rx) {
      return box.x + (rx - 108.0) / 172.0 * box.w;
    };
    auto Y = [&](double ry) {
      return box.y + 50.0 + (ry - 60.0) * ((box.h - 76.0) / 573.0);
    };
    auto bar = [&](double x0, double x1, double ry, const char* txt) {
      const double h = 14.0;
      const double y = Y(ry) - h * 0.5;
      cairo_new_path(cr);
      roundRect(cr, x0, y, x1 - x0, h, 1.5);
      setRgb(cr, rgb(0.90, 0.91, 0.90));
      cairo_fill_preserve(cr);
      setRgb(cr, rgb(0.22, 0.23, 0.23), 0.85);
      cairo_set_line_width(cr, 1.0);
      cairo_stroke(cr);
      text(cr, impl_->font, (x0 + x1) * 0.5, y + 10.2, 8.2,
           rgb(0.08, 0.09, 0.09), txt, 0);
    };
    bar(X(114), X(205), 271, "COMP");
    bar(X(114), X(205), 361, "GATE / EXP");

    const float gr = shared.compGrDb.load(std::memory_order_relaxed);
    const bool compOn = shared.get(P_COMP_IN) > 0.5;
    const double marks[5] = {20.0, 14.0, 10.0, 6.0, 3.0};
    const Rgb cols[5] = {rgb(0.86, 0.20, 0.16), rgb(0.86, 0.28, 0.16),
                         rgb(0.90, 0.76, 0.20), rgb(0.80, 0.88, 0.22),
                         rgb(0.26, 0.82, 0.28)};
    const double x1 = X(208.5);
    const double x2 = X(234.0);
    const double lx = X(246.0);
    const double y0 = Y(277.0);
    const double dy = Y(302.0) - Y(277.0);
    for (int i = 0; i < 5; ++i) {
      const double y = y0 + i * dy;
      const Rgb base = cols[i];
      // Left dot: green signal/ready indicator.
      const bool leftLit = compOn && gr >= marks[i] * 0.35;
      const Rgb leftCol = leftLit ? rgb(0.24, 0.80, 0.26)
                                  : mixc(rgb(0.24, 0.80, 0.26),
                                         rgb(0.07, 0.10, 0.07), 0.72);
      cairo_new_path(cr);
      cairo_arc(cr, x1, y, 4.0, 0, 2 * kPi);
      setRgb(cr, leftCol);
      cairo_fill_preserve(cr);
      setRgb(cr, rgb(0.05, 0.06, 0.06), 0.9);
      cairo_set_line_width(cr, 1.0);
      cairo_stroke(cr);
      // Right dot: gain-reduction LED; green at 3/6 dB up to red at 20 dB.
      const bool lit = gr >= marks[i] - 0.05;
      const Rgb rightCol = lit
                               ? base
                               : mixc(base, rgb(0.07, 0.07, 0.06), 0.70);
      cairo_new_path(cr);
      cairo_arc(cr, x2, y, 4.0, 0, 2 * kPi);
      setRgb(cr, rightCol);
      cairo_fill_preserve(cr);
      setRgb(cr, rgb(0.05, 0.06, 0.06), 0.9);
      cairo_set_line_width(cr, 1.0);
      cairo_stroke(cr);
      char lbl[8];
      std::snprintf(lbl, sizeof(lbl), "%.0f", marks[i]);
      text(cr, impl_->font, lx, y + 2.6, 7.6, rgb(0.90, 0.91, 0.90), lbl, 2);
    }
  }

  // Separators under the nameplate and above the footer note.
  if (!(bay == 1 && model == 11)) {
    cairo_new_path(cr);
    cairo_move_to(cr, box.x + 8, box.y + 49.5);
    cairo_line_to(cr, box.x + box.w - 8, box.y + 49.5);
    setRgb(cr, blueBand ? rgb(1, 1, 1) : sk.legendDim, blueBand ? 0.4 : 0.4);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    cairo_new_path(cr);
    cairo_move_to(cr, box.x + 8, box.y + box.h - 25.5);
    cairo_line_to(cr, box.x + box.w - 8, box.y + box.h - 25.5);
    setRgb(cr, sk.legendDim, 0.3);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
  }
  (void)state;
  drawBayHeader(cr, bay, box, shared, state);
}

void Panel::drawBayHeader(cairo_t* cr, int bay, const Rect& box,
                          const Shared& shared, PanelState& state) {
  const int model = bay == 0 ? shared.colourModel()
                             : (bay == 1 ? shared.compModel() : shared.eqModel());
  const Skin& sk = bay == 0 ? colourSkin(model)
                            : (bay == 1 ? compSkin(model) : eqSkin(model));
  const char* typeLine = bay == 0 ? "500 SERIES  ·  COLOUR"
                                  : (bay == 1 ? "500 SERIES  ·  COMPRESSOR"
                                              : "500 SERIES  ·  EQUALISER");
  const char* name = bay == 0 ? kColourModelNames[model]
                              : (bay == 1 ? kCompModelNames[model]
                                          : kEqModelNames[model]);
  const char* note = bay == 0 ? kColourModelNotes[model]
                              : (bay == 1 ? kCompModelNotes[model]
                                          : kEqModelNotes[model]);
  if (bay == 1 && model == 11) {
    // Console channel dynamics nameplate: "CHANNEL 4" left, "E-DYN" right,
    // black round model selector centre (the reference's trim button spot).
    text(cr, impl_->font, box.x + 15, box.y + 31, 15.0,
         rgb(0.95, 0.95, 0.94), fitText(cr, "CHANNEL 4", 108).c_str(), 2);
    text(cr, impl_->font, box.x + box.w - 13, box.y + 32, 17.5,
         rgb(0.97, 0.97, 0.96), "E-DYN", 1);
    const double cx = box.x + box.w * 0.5;
    const double cy = box.y + 27.0;
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, 11.5, 0, 2 * kPi);
    cairo_pattern_t* bp = cairo_pattern_create_radial(
        cx - 3, cy - 4, 1.0, cx, cy, 12.0);
    cairo_pattern_add_color_stop_rgb(bp, 0.0, 0.16, 0.17, 0.18);
    cairo_pattern_add_color_stop_rgb(bp, 0.7, 0.055, 0.06, 0.065);
    cairo_pattern_add_color_stop_rgb(bp, 1.0, 0.02, 0.02, 0.025);
    cairo_set_source(cr, bp);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(bp);
    setRgb(cr, state.openPicker == bay ? sk.accent : rgb(0.34, 0.36, 0.37),
           state.openPicker == bay ? 0.95 : 0.7);
    cairo_set_line_width(cr, state.openPicker == bay ? 1.6 : 1.0);
    cairo_stroke(cr);
    text(cr, impl_->font, cx, cy + 3.4, 9.0, rgb(0.90, 0.91, 0.90),
         "\u25be", 0);
    text(cr, impl_->font, box.x + 14, box.y + box.h - 10, 7.2,
         rgb(0.78, 0.79, 0.78), "500 SERIES", 2);
    text(cr, impl_->font, box.x + box.w - 14, box.y + box.h - 10, 7.2,
         rgb(0.66, 0.67, 0.66), "VCA COMPRESSOR", 1);
    return;
  }
  const bool blueBand = (bay == 1 && model == 0);
  const Rgb headDim = blueBand ? rgb(0.84, 0.90, 1.0) : sk.legendDim;
  const Rgb headInk = blueBand ? rgb(1.0, 1.0, 1.0) : sk.legend;
  text(cr, impl_->font, box.x + 16, box.y + 19, 7.8, headDim, typeLine, 2);
  cairo_set_font_face(cr, impl_->font);
  text(cr, impl_->font, box.x + 16, box.y + 38, box.w < 220 ? 15.0 : 17.0,
       headInk, fitText(cr, name, box.w - 96).c_str(), 2);
  cairo_set_font_face(cr, impl_->font);
  text(cr, impl_->font, box.x + box.w * 0.5, box.y + box.h - 10, 8.0,
       sk.legendDim, fitText(cr, note, box.w - 30).c_str(), 0);

  // Model selector pill.
  const Rect pill{box.x + box.w - 78, box.y + 12, 66, 20};
  const bool open = state.openPicker == bay;
  cairo_new_path(cr);
  roundRect(cr, pill.x, pill.y, pill.w, pill.h, 5.0);
  setRgb(cr, blueBand ? rgb(0.06, 0.12, 0.30) : sk.btnOff);
  cairo_fill_preserve(cr);
  setRgb(cr, blueBand ? rgb(0.70, 0.82, 1.0)
                      : (open ? sk.accent : mixc(sk.btnOff, sk.legend, 0.35)));
  cairo_set_line_width(cr, open ? 1.6 : 1.0);
  cairo_stroke(cr);
  text(cr, impl_->font, pill.x + pill.w * 0.5, pill.y + 14.0, 8.4,
       blueBand ? rgb(1, 1, 1) : sk.btnText, "MODEL \u25BE", 0);
}

void Panel::drawCaption(cairo_t* cr, const Caption& cap) {
  const double fs = cap.size;
  text(cr, impl_->font, cap.r.x + cap.r.w * 0.5, cap.r.y + cap.r.h - 2, fs,
       cap.style < 0 ? kStripSkin.legendDim : colourSkin(0).legendDim, "", 0);
  (void)fs;
}

void Panel::drawKnob(cairo_t* cr, const Cell& c, const Shared& shared) {
  cairo_new_path(cr);
  const Skin sk = themedSkin(skinOf(c), c.bay, c.style, c.param,
                             shared.get(P_4K_TYPE) > 0.5);
  const ParamSpec& s = spec(c.param);
  const double v = shared.get(c.param);
  const double frac = clamp01((v - s.min) / std::max(1e-9, s.max - s.min));
  const double cx = c.r.x + c.r.w * 0.5;
  const double r = std::clamp(std::min(c.r.h * 0.28, c.r.w * 0.34), 10.0, 24.0);
  const double cy = c.r.y + std::min(c.r.h * 0.40, r + 14.0);
  const double a0 = 135.0 * kPi / 180.0;
  const double a1 = 405.0 * kPi / 180.0;

  // Scale tick ring around the knob, as on the source hardware panels.  A
  // stepped control shows one detent tick per position (capped at 11).
  int ticks = 10;
  if (c.kind == CellKind::StepKnob) {
    const int steps = s.labels.count > 1
                          ? s.labels.count
                          : static_cast<int>(std::lround(s.max - s.min)) + 1;
    ticks = std::clamp(steps - 1, 4, 11);
  }
  setRgb(cr, sk.legendDim, 0.55);
  cairo_set_line_width(cr, 1.0);
  for (int i = 0; i <= ticks; ++i) {
    const double a = a0 + (a1 - a0) * i / ticks;
    cairo_new_path(cr);
    cairo_move_to(cr, cx + std::cos(a) * r * 1.12, cy + std::sin(a) * r * 1.12);
    cairo_line_to(cr, cx + std::cos(a) * r * 1.22, cy + std::sin(a) * r * 1.22);
    cairo_stroke(cr);
  }
  // Drop shadow.
  cairo_new_path(cr);
  cairo_arc(cr, cx + 0.5, cy + 1.5, r * 1.02, 0, 2 * kPi);
  cairo_set_source_rgba(cr, 0, 0, 0, 0.22);
  cairo_fill(cr);
  // Dark cylindrical skirt.
  const Rgb skirt = mixc(sk.bodyBottom, rgb(0.02, 0.02, 0.03), 0.45);
  cairo_pattern_t* body = cairo_pattern_create_linear(0, cy - r, 0, cy + r);
  const Rgb top = mixc(skirt, rgb(1, 1, 1), 0.16);
  const Rgb bot = mixc(skirt, rgb(0, 0, 0), 0.30);
  cairo_pattern_add_color_stop_rgb(body, 0.0, top.r, top.g, top.b);
  cairo_pattern_add_color_stop_rgb(body, 1.0, bot.r, bot.g, bot.b);
  cairo_arc(cr, cx, cy, r, 0, 2 * kPi);
  cairo_set_source(cr, body);
  cairo_fill(cr);
  cairo_pattern_destroy(body);
  // Coloured cap.
  cairo_pattern_t* pat = cairo_pattern_create_radial(
      cx - r * 0.35, cy - r * 0.40, r * 0.05, cx, cy, r * 0.98);
  const Rgb hi = mixc(sk.knobCap, rgb(1, 1, 1), 0.24);
  cairo_pattern_add_color_stop_rgb(pat, 0.0, hi.r, hi.g, hi.b);
  cairo_pattern_add_color_stop_rgb(pat, 0.75, sk.knobCap.r, sk.knobCap.g,
                                   sk.knobCap.b);
  cairo_pattern_add_color_stop_rgb(pat, 1.0, sk.knobEdge.r, sk.knobEdge.g,
                                   sk.knobEdge.b);
  cairo_arc(cr, cx, cy, r * 0.82, 0, 2 * kPi);
  cairo_set_source(cr, pat);
  cairo_fill_preserve(cr);
  cairo_pattern_destroy(pat);
  setRgb(cr, mixc(sk.knobEdge, rgb(0, 0, 0), 0.35), 0.7);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  // Pointer.
  const double ang = a0 + (a1 - a0) * frac;
  cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
  cairo_move_to(cr, cx + std::cos(ang) * r * 0.26, cy + std::sin(ang) * r * 0.26);
  cairo_line_to(cr, cx + std::cos(ang) * r * 0.78, cy + std::sin(ang) * r * 0.78);
  setRgb(cr, sk.knobIndicator);
  cairo_set_line_width(cr, std::clamp(r * 0.14, 1.8, 3.0));
  cairo_stroke(cr);
  cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);

  const double narrow = c.r.w < 70.0 ? 8.2 : 10.0;
  const double labelSize = std::min(std::clamp(r * 0.50, 7.8, 9.6), narrow);
  const double valueSize = std::min(std::clamp(r * 0.58, 8.6, 11.0), narrow + 1.4);
  const std::string l = fitText(cr, upper(c.label ? c.label : s.name), c.r.w - 3);
  text(cr, impl_->font, cx, c.r.y + c.r.h - 11, labelSize, sk.legendDim,
       l.c_str(), 0);
  const std::string val =
      fitText(cr, formatParamValue(shared, c.param, v), c.r.w - 2);
  text(cr, impl_->font, cx, c.r.y + c.r.h - 1, valueSize, sk.legend,
       val.c_str(), 0);
}

void Panel::drawPill(cairo_t* cr, const Cell& c, const Shared& shared,
                     bool toggle) {
  cairo_new_path(cr);
  const Skin& sk = skinOf(c);
  const double v = shared.get(c.param);
  const bool lit = toggle ? (v > 0.5) : false;
  const double w = std::max(20.0, c.r.w - 8.0);
  const double x = c.r.x + (c.r.w - w) * 0.5;
  const double h = 21.0;
  const double y = c.r.y + 4.0;
  roundRect(cr, x, y, w, h, 5.0);
  setRgb(cr, lit ? sk.btnOn : sk.btnOff);
  cairo_fill_preserve(cr);
  setRgb(cr, lit ? mixc(sk.btnOn, rgb(0, 0, 0), 0.35)
                 : mixc(sk.btnOff, sk.legend, 0.28), 0.95);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  std::string txt = formatParamValue(shared, c.param, v);
  txt = fitText(cr, txt, w - 8);
  const double fs = std::clamp(w * 0.14, 7.8, 10.5);
  text(cr, impl_->font, x + w * 0.5, y + h * 0.68, fs,
       lit ? sk.btnTextOn : sk.btnText, txt.c_str(), 0);
  if (c.label && c.label[0] && c.r.h >= 40.0) {
    const std::string l = fitText(cr, upper(c.label), c.r.w - 3);
    const double labelY =
        c.r.h > 60.0 ? y + h + 13.0 : c.r.y + c.r.h - 9.0;
    text(cr, impl_->font, c.r.x + c.r.w * 0.5, labelY, c.r.h > 60.0 ? 8.6 : 7.8,
         sk.legendDim, l.c_str(), 0);
  }
}

void Panel::drawSuiteKnob(cairo_t* cr, const Cell& c, const Shared& shared) {
  cairo_new_path(cr);
  const ParamSpec& s = spec(c.param);
  const double v = shared.get(c.param);
  const double frac = clamp01((v - s.min) / std::max(1e-9, s.max - s.min));
  const KnobPal pal = stripPalette(c.param);
  const Rgb legend = kStripSkin.legend;
  const Rgb legendDim = kStripSkin.legendDim;
  const double cx = c.r.x + c.r.w * 0.5;
  const double cy = c.r.y + c.r.h * 0.36 + 2.0;
  const double r = std::clamp(std::min(c.r.h * 0.30, c.r.w * 0.34), 9.0, 14.0);
  const double a0 = 135.0 * kPi / 180.0;
  const double a1 = 405.0 * kPi / 180.0;
  setRgb(cr, legendDim, 0.55);
  cairo_set_line_width(cr, 1.0);
  for (int i = 0; i <= 10; ++i) {
    const double a = a0 + (a1 - a0) * i / 10.0;
    cairo_new_path(cr);
    cairo_move_to(cr, cx + std::cos(a) * r * 1.10, cy + std::sin(a) * r * 1.10);
    cairo_line_to(cr, cx + std::cos(a) * r * 1.19, cy + std::sin(a) * r * 1.19);
    cairo_stroke(cr);
  }
  cairo_new_path(cr);
  cairo_arc(cr, cx + 0.5, cy + 1.5, r * 1.03, 0, 2 * kPi);
  cairo_set_source_rgba(cr, 0, 0, 0, 0.20);
  cairo_fill(cr);
  const Rgb skirt{0.10, 0.12, 0.14};
  cairo_pattern_t* body = cairo_pattern_create_linear(0, cy - r, 0, cy + r);
  const Rgb top = mixc(skirt, rgb(1, 1, 1), 0.16);
  const Rgb bot = mixc(skirt, rgb(0, 0, 0), 0.30);
  cairo_pattern_add_color_stop_rgb(body, 0.0, top.r, top.g, top.b);
  cairo_pattern_add_color_stop_rgb(body, 1.0, bot.r, bot.g, bot.b);
  cairo_arc(cr, cx, cy, r, 0, 2 * kPi);
  cairo_set_source(cr, body);
  cairo_fill_preserve(cr);
  cairo_pattern_destroy(body);
  cairo_set_source_rgba(cr, 0, 0, 0, 0.45);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  cairo_pattern_t* cap = cairo_pattern_create_radial(
      cx - r * 0.35, cy - r * 0.40, r * 0.05, cx, cy, r * 0.98);
  const Rgb hi = mixc(pal.cap, rgb(1, 1, 1), 0.24);
  cairo_pattern_add_color_stop_rgb(cap, 0.0, hi.r, hi.g, hi.b);
  cairo_pattern_add_color_stop_rgb(cap, 0.75, pal.cap.r, pal.cap.g, pal.cap.b);
  cairo_pattern_add_color_stop_rgb(cap, 1.0, pal.edge.r, pal.edge.g, pal.edge.b);
  cairo_arc(cr, cx, cy, r * 0.82, 0, 2 * kPi);
  cairo_set_source(cr, cap);
  cairo_fill(cr);
  cairo_pattern_destroy(cap);
  const double ang = a0 + (a1 - a0) * frac;
  cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
  cairo_move_to(cr, cx + std::cos(ang) * r * 0.26, cy + std::sin(ang) * r * 0.26);
  cairo_line_to(cr, cx + std::cos(ang) * r * 0.78, cy + std::sin(ang) * r * 0.78);
  setRgb(cr, pal.ind);
  cairo_set_line_width(cr, 2.0);
  cairo_stroke(cr);
  cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
  const std::string l = fitText(cr, upper(c.label ? c.label : s.name), c.r.w - 3);
  text(cr, impl_->font, cx, c.r.y + c.r.h - 11, 8.4, legend, l.c_str(), 0);
  const std::string val =
      fitText(cr, formatParamValue(shared, c.param, v), c.r.w - 2);
  text(cr, impl_->font, cx, c.r.y + c.r.h - 1, 8.2, legendDim, val.c_str(), 0);
}

void Panel::drawHFader(cairo_t* cr, const Cell& c, const Shared& shared) {
  cairo_new_path(cr);
  const Skin& sk = skinOf(c);
  const ParamSpec& s = spec(c.param);
  const double v = shared.get(c.param);
  const double frac = clamp01((v - s.min) / std::max(1e-9, s.max - s.min));
  const double cy = c.r.y + c.r.h * 0.5;
  const double labelW = 32.0;
  const double valW = 48.0;
  const double tx0 = c.r.x + labelW;
  const double tx1 = c.r.x + c.r.w - valW;
  text(cr, impl_->font, c.r.x + labelW - 6, cy + 3.2, 8.6, sk.legend,
       c.label ? c.label : "", 1);
  roundRect(cr, tx0, cy - 3.0, tx1 - tx0, 6.0, 3.0);
  setRgb(cr, sk.lightFace ? mixc(sk.bodyBottom, rgb(0, 0, 0), 0.55)
                          : mixc(sk.bodyTop, rgb(1, 1, 1), 0.15));
  cairo_fill(cr);
  // Scale marks: ends and 0 dB centre.
  for (double t : {0.0, 0.5, 1.0}) {
    const double x = tx0 + (tx1 - tx0) * t;
    cairo_new_path(cr);
    cairo_move_to(cr, x, cy - (t == 0.5 ? 9.0 : 6.0));
    cairo_line_to(cr, x, cy + (t == 0.5 ? 9.0 : 6.0));
    setRgb(cr, sk.legendDim, 0.6);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
  }
  const double px = tx0 + (tx1 - tx0) * frac;
  roundRect(cr, px - 6.0, cy - 10.0, 12.0, 20.0, 2.5);
  cairo_pattern_t* pat = cairo_pattern_create_linear(0, cy - 10, 0, cy + 10);
  const Rgb hi = mixc(sk.knobCap, rgb(1, 1, 1), 0.30);
  const Rgb lo = mixc(sk.knobCap, rgb(0, 0, 0), 0.40);
  cairo_pattern_add_color_stop_rgb(pat, 0.0, hi.r, hi.g, hi.b);
  cairo_pattern_add_color_stop_rgb(pat, 0.5, sk.knobCap.r, sk.knobCap.g,
                                   sk.knobCap.b);
  cairo_pattern_add_color_stop_rgb(pat, 1.0, lo.r, lo.g, lo.b);
  cairo_set_source(cr, pat);
  cairo_fill_preserve(cr);
  cairo_pattern_destroy(pat);
  setRgb(cr, mixc(sk.knobCap, rgb(0, 0, 0), 0.55), 0.9);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  cairo_new_path(cr);
  cairo_rectangle(cr, px - 4.0, cy - 1.3, 8.0, 2.6);
  setRgb(cr, sk.accent);
  cairo_fill(cr);
  text(cr, impl_->font, c.r.x + c.r.w - 2, cy + 3.2, 8.4, sk.legend,
       formatParamValue(shared, c.param, v).c_str(), 1);
}

void Panel::drawFader(cairo_t* cr, const Cell& c, const Shared& shared) {
  cairo_new_path(cr);
  const Rgb legend = kStripSkin.legend;
  const Rgb legendDim = kStripSkin.legendDim;
  const ParamSpec& s = spec(c.param);
  const double v = shared.get(c.param);
  const double frac = clamp01((v - s.min) / std::max(1e-9, s.max - s.min));
  const double cx = c.r.x + c.r.w * 0.50;
  const double top = c.r.y + 12.0;
  const double bottom = c.r.y + c.r.h - 30.0;
  const double hy = bottom - frac * (bottom - top);
  // Left scale line with ticks (Suite Channel long fader).
  cairo_set_source_rgba(cr, 1, 1, 1, 0.14);
  cairo_set_line_width(cr, 1.0);
  cairo_move_to(cr, cx - 26.0, top);
  cairo_line_to(cr, cx - 26.0, bottom);
  cairo_stroke(cr);
  for (int i = 0; i <= 8; ++i) {
    const double ty = bottom - (i / 8.0) * (bottom - top);
    const double len = (i == 4) ? 7.0 : 4.0;
    cairo_move_to(cr, cx - 26.0, ty);
    cairo_line_to(cr, cx - 26.0 + len, ty);
    cairo_stroke(cr);
  }
  // Groove.
  roundRect(cr, cx - 5.0, top, 10.0, bottom - top, 3.0);
  setRgb(cr, rgb(0.035, 0.038, 0.045), 0.98);
  cairo_fill(cr);
  cairo_set_source_rgba(cr, 1, 1, 1, 0.08);
  cairo_set_line_width(cr, 1.0);
  cairo_move_to(cr, cx - 4.5, top + 3);
  cairo_line_to(cr, cx - 4.5, bottom - 3);
  cairo_stroke(cr);
  cairo_set_source_rgba(cr, 0, 0, 0, 0.9);
  cairo_move_to(cr, cx, top + 3);
  cairo_line_to(cr, cx, bottom - 3);
  cairo_stroke(cr);
  // Thumb: dark cap with a light ribbed grip.
  const double kH = 36.0;
  roundRect(cr, cx - 11.0, hy - kH * 0.5, 22.0, kH, 3.0);
  cairo_pattern_t* cap = cairo_pattern_create_linear(0, hy - kH * 0.5, 0,
                                                     hy + kH * 0.5);
  cairo_pattern_add_color_stop_rgb(cap, 0.0, 0.22, 0.23, 0.25);
  cairo_pattern_add_color_stop_rgb(cap, 1.0, 0.075, 0.08, 0.09);
  cairo_set_source(cr, cap);
  cairo_fill(cr);
  cairo_pattern_destroy(cap);
  cairo_set_source_rgba(cr, 1, 1, 1, 0.20);
  roundRect(cr, cx - 10.5, hy - kH * 0.5 + 0.5, 21.0, kH - 1.0, 3.0);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  roundRect(cr, cx - 6.0, hy - 12.0, 12.0, 24.0, 2.0);
  cairo_set_source_rgba(cr, 0.80, 0.82, 0.84, 0.98);
  cairo_fill(cr);
  cairo_set_source_rgba(cr, 0.12, 0.13, 0.14, 0.7);
  for (int i = -4; i <= 4; ++i) {
    const double ly = hy + i * 2.6;
    cairo_move_to(cr, cx - 4.0, ly);
    cairo_line_to(cr, cx + 4.0, ly);
    cairo_stroke(cr);
  }
  // Right-hand marks.
  const struct {
    const char* label;
    double value;
  } marks[] = {{"+12", 1.0},    {"+6", 0.875},   {"0", 0.75},
               {"-12", 0.4732}, {"-24", 0.2986}, {"OFF", 0.0}};
  for (const auto& mk : marks) {
    const double ty = bottom - mk.value * (bottom - top);
    text(cr, impl_->font, cx + 15.0, ty + 2.6, 6.6, legendDim, mk.label, 2);
  }
  const std::string val =
      fitText(cr, formatParamValue(shared, c.param, v), c.r.w + 8);
  text(cr, impl_->font, c.r.x + c.r.w * 0.5, c.r.y + c.r.h - 5.0, 8.4,
       legend, val.c_str(), 0);
}

void Panel::drawVFader(cairo_t* cr, const Cell& c, const Shared& shared) {
  cairo_new_path(cr);
  const Skin& sk = skinOf(c);
  const ParamSpec& s = spec(c.param);
  const double v = shared.get(c.param);
  const double frac = clamp01((v - s.min) / std::max(1e-9, s.max - s.min));
  const double x = c.r.x + c.r.w * 0.5;
  const double top = c.r.y + 10.0;
  const double bot = c.r.y + c.r.h - 26.0;
  // Slot.
  roundRect(cr, x - 2.5, top, 5.0, bot - top, 2.5);
  setRgb(cr, mixc(sk.bodyBottom, rgb(0, 0, 0), 0.55));
  cairo_fill(cr);
  // Scale ticks at 0 dB and the ends.
  for (double t : {0.0, 0.5, 1.0}) {
    const double yy = bot - (bot - top) * t;
    cairo_new_path(cr);
    cairo_move_to(cr, x - 9, yy);
    cairo_line_to(cr, x - 5, yy);
    cairo_move_to(cr, x + 5, yy);
    cairo_line_to(cr, x + 9, yy);
    setRgb(cr, sk.legendDim, 0.55);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
  }
  // Fader cap with a colour stripe (console fader style).
  const double ty = bot - (bot - top) * frac;
  const double cw = std::min(c.r.w - 4.0, 22.0);
  roundRect(cr, x - cw * 0.5, ty - 8.0, cw, 16.0, 2.5);
  cairo_pattern_t* pat = cairo_pattern_create_linear(0, ty - 8, 0, ty + 8);
  cairo_pattern_add_color_stop_rgb(pat, 0.0, mixc(sk.knobCap, rgb(1, 1, 1), 0.30).r,
                                   mixc(sk.knobCap, rgb(1, 1, 1), 0.30).g,
                                   mixc(sk.knobCap, rgb(1, 1, 1), 0.30).b);
  cairo_pattern_add_color_stop_rgb(pat, 0.5, sk.knobCap.r, sk.knobCap.g, sk.knobCap.b);
  cairo_pattern_add_color_stop_rgb(pat, 1.0, mixc(sk.knobCap, rgb(0, 0, 0), 0.4).r,
                                   mixc(sk.knobCap, rgb(0, 0, 0), 0.4).g,
                                   mixc(sk.knobCap, rgb(0, 0, 0), 0.4).b);
  cairo_set_source(cr, pat);
  cairo_fill_preserve(cr);
  cairo_pattern_destroy(pat);
  setRgb(cr, mixc(sk.knobCap, rgb(0, 0, 0), 0.5));
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  cairo_new_path(cr);
  cairo_rectangle(cr, x - cw * 0.5 + 2.0, ty - 1.2, cw - 4.0, 2.4);
  setRgb(cr, sk.accent);
  cairo_fill(cr);
  // Label under the fader.
  text(cr, impl_->font, x, c.r.y + c.r.h - 6, 8.2, sk.legendDim,
       faderShortName(s.name).c_str(), 0);
}


void Panel::drawC4cCell(cairo_t* cr, const Cell& c, const Shared& shared) {
  const ParamSpec& s = spec(c.param);
  const double v = shared.get(c.param);
  const Rgb ink = rgb(0.94, 0.95, 0.94);
  const Rgb dim = rgb(0.82, 0.83, 0.82);

  auto drawSquare = [&](double x, double y, double w, double h, bool lit) {
    cairo_new_path(cr);
    roundRect(cr, x + 0.8, y + 2.2, w, h, 2.5);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.42);
    cairo_fill(cr);
    cairo_new_path(cr);
    roundRect(cr, x, y, w, h, 2.5);
    cairo_pattern_t* p = cairo_pattern_create_linear(0, y, 0, y + h);
    if (lit) {
      cairo_pattern_add_color_stop_rgb(p, 0.0, 0.95, 0.96, 0.95);
      cairo_pattern_add_color_stop_rgb(p, 0.55, 0.82, 0.83, 0.82);
      cairo_pattern_add_color_stop_rgb(p, 1.0, 0.68, 0.69, 0.68);
    } else {
      cairo_pattern_add_color_stop_rgb(p, 0.0, 0.80, 0.81, 0.80);
      cairo_pattern_add_color_stop_rgb(p, 0.55, 0.66, 0.67, 0.66);
      cairo_pattern_add_color_stop_rgb(p, 1.0, 0.52, 0.53, 0.52);
    }
    cairo_set_source(cr, p);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(p);
    setRgb(cr, rgb(0.10, 0.11, 0.11), 0.95);
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);
    cairo_new_path(cr);
    cairo_move_to(cr, x + 3.0, y + 1.6);
    cairo_line_to(cr, x + w - 3.0, y + 1.6);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.45);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
  };

  if (c.kind == CellKind::Toggle) {
    const bool lit = v > 0.5;
    if (c.param == P_COMP_IN) {
      drawSquare(c.r.x + 5, c.r.y + 4, c.r.w - 10, c.r.h - 8, lit);
      text(cr, impl_->font, c.r.x + c.r.w * 0.5, c.r.y + c.r.h * 0.5 + 4.2,
           12.0, rgb(0.08, 0.09, 0.09), "IN", 0);
    } else if (c.param == P_C4C_FAST || c.param == P_GATE_FAST) {
      drawSquare(c.r.x, c.r.y + 2, 30.0, 30.0, lit);
      text(cr, impl_->font, c.r.x + 36.0, c.r.y + 14.5, 7.4, ink, "FAST", 2);
      text(cr, impl_->font, c.r.x + 36.0, c.r.y + 25.5, 7.4, ink, "ATTK", 2);
    } else if (c.param == P_C4C_REL) {
      const double sx = c.r.x + c.r.w - 30.0;
      drawSquare(sx, c.r.y + 2, 30.0, 30.0, lit);
      text(cr, impl_->font, sx - 6.0, c.r.y + 21.5, 8.2, ink, "REL", 1);
    } else {  // GATE IN
      const double sx = c.r.x + c.r.w - 30.0;
      drawSquare(sx, c.r.y + 2, 30.0, 30.0, lit);
      text(cr, impl_->font, sx - 6.0, c.r.y + 15.0, 7.0, ink, "GATE", 1);
      text(cr, impl_->font, sx - 6.0, c.r.y + 26.0, 7.0, ink, "IN", 1);
    }
    return;
  }

  if (c.param == P_GATE_MODE) {
    const double cx = c.r.x + c.r.w * 0.5;
    const double cy = c.r.y + 15.0;
    const double r = 9.5;
    const int steps = 3;
    const int idx = std::clamp(
        static_cast<int>(std::lround((v - s.min) / std::max(1e-9, s.max - s.min) *
                                     (steps - 1))),
        0, steps - 1);
    const double a0 = 135.0 * kPi / 180.0;
    const double a1 = 405.0 * kPi / 180.0;
    cairo_new_path(cr);
    cairo_arc(cr, cx + 0.6, cy + 1.4, r, 0, 2 * kPi);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.45);
    cairo_fill(cr);
    cairo_pattern_t* p = cairo_pattern_create_radial(
        cx - 3, cy - 3.5, 0.5, cx, cy, r + 1.0);
    cairo_pattern_add_color_stop_rgb(p, 0.0, 0.18, 0.19, 0.20);
    cairo_pattern_add_color_stop_rgb(p, 0.7, 0.07, 0.075, 0.08);
    cairo_pattern_add_color_stop_rgb(p, 1.0, 0.025, 0.025, 0.03);
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, r, 0, 2 * kPi);
    cairo_set_source(cr, p);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(p);
    setRgb(cr, rgb(0.32, 0.34, 0.35), 0.85);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    const double ang = a0 + (a1 - a0) * idx / static_cast<double>(steps - 1);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(cr, cx + std::cos(ang) * r * 0.20,
                  cy + std::sin(ang) * r * 0.20);
    cairo_line_to(cr, cx + std::cos(ang) * r * 0.70,
                  cy + std::sin(ang) * r * 0.70);
    setRgb(cr, rgb(0.94, 0.95, 0.94));
    cairo_set_line_width(cr, 1.8);
    cairo_stroke(cr);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
    const std::string val = fitText(cr, formatParamValue(shared, c.param, v),
                                    c.r.w - 1.0);
    text(cr, impl_->font, cx, c.r.y + 35.0, 6.4, dim, val.c_str(), 0);
    return;
  }

  const bool small = (c.param == P_GATE_HOLD);
  const bool green = isC4cGateParam(c.param);
  const double r = small ? 10.5 : 21.5;
  const double cx = c.r.x + c.r.w * 0.5;
  const double cy = c.r.y + (small ? 16.0 : 34.0);
  const double frac = clamp01((v - s.min) / std::max(1e-9, s.max - s.min));
  const double a0 = 135.0 * kPi / 180.0;
  const double a1 = 405.0 * kPi / 180.0;

  // White detent dots around the knob, as on the reference faceplate.
  const int dots = 11;
  for (int i = 0; i < dots; ++i) {
    const double a = a0 + (a1 - a0) * i / (dots - 1);
    cairo_new_path(cr);
    cairo_arc(cr, cx + std::cos(a) * r * 1.30,
              cy + std::sin(a) * r * 1.30, small ? 1.0 : 1.35, 0, 2 * kPi);
    setRgb(cr, rgb(0.92, 0.93, 0.92), 0.92);
    cairo_fill(cr);
  }

  // Drop shadow, knurled outer ring and light grey / green cap.
  cairo_new_path(cr);
  cairo_arc(cr, cx + 0.7, cy + 1.7, r * 1.08, 0, 2 * kPi);
  cairo_set_source_rgba(cr, 0, 0, 0, 0.42);
  cairo_fill(cr);
  const Rgb capCol = green ? rgb(0.36, 0.56, 0.34) : rgb(0.66, 0.67, 0.68);
  const Rgb edgeCol = green ? rgb(0.15, 0.27, 0.15) : rgb(0.34, 0.36, 0.37);
  cairo_pattern_t* ring = cairo_pattern_create_linear(0, cy - r * 1.08,
                                                      0, cy + r * 1.08);
  cairo_pattern_add_color_stop_rgb(ring, 0.0, 0.42, 0.44, 0.45);
  cairo_pattern_add_color_stop_rgb(ring, 0.5, 0.20, 0.21, 0.22);
  cairo_pattern_add_color_stop_rgb(ring, 1.0, 0.10, 0.11, 0.12);
  cairo_new_path(cr);
  cairo_arc(cr, cx, cy, r * 1.06, 0, 2 * kPi);
  cairo_set_source(cr, ring);
  cairo_fill(cr);
  cairo_pattern_destroy(ring);
  cairo_pattern_t* cap = cairo_pattern_create_radial(
      cx - r * 0.32, cy - r * 0.42, r * 0.08, cx, cy, r * 0.95);
  const Rgb hi = mixc(capCol, rgb(1, 1, 1), 0.34);
  cairo_pattern_add_color_stop_rgb(cap, 0.0, hi.r, hi.g, hi.b);
  cairo_pattern_add_color_stop_rgb(cap, 0.72, capCol.r, capCol.g, capCol.b);
  cairo_pattern_add_color_stop_rgb(cap, 1.0, edgeCol.r, edgeCol.g, edgeCol.b);
  cairo_new_path(cr);
  cairo_arc(cr, cx, cy, r * 0.90, 0, 2 * kPi);
  cairo_set_source(cr, cap);
  cairo_fill_preserve(cr);
  cairo_pattern_destroy(cap);
  setRgb(cr, mixc(edgeCol, rgb(0, 0, 0), 0.35), 0.8);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);

  // White pointer line.
  const double ang = a0 + (a1 - a0) * frac;
  cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
  cairo_move_to(cr, cx + std::cos(ang) * r * 0.14,
                cy + std::sin(ang) * r * 0.14);
  cairo_line_to(cr, cx + std::cos(ang) * r * 0.74,
                cy + std::sin(ang) * r * 0.74);
  cairo_set_source_rgba(cr, 0, 0, 0, 0.45);
  cairo_set_line_width(cr, small ? 3.0 : 4.4);
  cairo_stroke(cr);
  cairo_move_to(cr, cx + std::cos(ang) * r * 0.14,
                cy + std::sin(ang) * r * 0.14);
  cairo_line_to(cr, cx + std::cos(ang) * r * 0.74,
                cy + std::sin(ang) * r * 0.74);
  setRgb(cr, rgb(0.97, 0.97, 0.96));
  cairo_set_line_width(cr, small ? 1.8 : 2.8);
  cairo_stroke(cr);
  cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);

  // Label above, value below.
  const std::string lab = fitText(cr, c.label ? c.label : s.name, c.r.w - 2);
  text(cr, impl_->font, cx, cy - r - (small ? 6.0 : 11.0), small ? 6.2 : 8.2,
       ink, lab.c_str(), 0);
  const std::string val =
      fitText(cr, formatParamValue(shared, c.param, v), c.r.w - 2);
  text(cr, impl_->font, cx, cy + r + (small ? 10.0 : 16.0), small ? 6.2 : 8.4,
       dim, val.c_str(), 0);

  // Reference scale end labels printed around the knob.
  const char* leftTag = nullptr;
  const char* rightTag = nullptr;
  switch (c.param) {
    case P_C4C_RATIO: leftTag = "1"; rightTag = "\u221e"; break;
    case P_C4C_THRESHOLD: leftTag = "+4"; rightTag = "-26"; break;
    case P_C4C_RELEASE: leftTag = ".1"; rightTag = "4"; break;
    case P_GATE_RANGE: leftTag = "0"; rightTag = "40"; break;
    case P_GATE_THRESHOLD: leftTag = "-30"; rightTag = "+10"; break;
    case P_GATE_RELEASE: leftTag = ".1"; rightTag = "4"; break;
    default: break;
  }
  if (leftTag) {
    const double ty = cy + r * 0.74 + 3.0;
    text(cr, impl_->font, cx - r * 1.16 - 3.0, ty, 7.0, dim, leftTag, 1);
    text(cr, impl_->font, cx + r * 1.16 + 3.0, ty, 7.0, dim, rightTag, 2);
  }
}

void Panel::drawCell(cairo_t* cr, const Cell& c, const Shared& shared,
                     PanelState& state) {
  (void)state;
  if (c.bay == 1 && c.style == 11 && c.kind != CellKind::Picker) {
    drawC4cCell(cr, c, shared);
    return;
  }
  switch (c.kind) {
    case CellKind::Knob:
      if (c.style < 0) drawSuiteKnob(cr, c, shared);
      else drawKnob(cr, c, shared);
      break;
    case CellKind::StepKnob:
      drawKnob(cr, c, shared);
      break;
    case CellKind::Toggle:
      if (c.param == P_ENABLED) break;
      drawPill(cr, c, shared, true);
      break;
    case CellKind::Select:
      if (c.param == P_OVERSAMPLE || c.param == P_BUS) break;
      drawPill(cr, c, shared, false);
      break;
    case CellKind::Fader: drawFader(cr, c, shared); break;
    case CellKind::VFader: drawVFader(cr, c, shared); break;
    case CellKind::HFader: drawHFader(cr, c, shared); break;
    case CellKind::Picker: break;  // drawn as part of drawBayHeader
  }
}

void Panel::drawTopHeader(cairo_t* cr, const Shared& shared,
                          PanelState& state) {
  cairo_new_path(cr);
  // Comp Suite-style plugin header bar.
  cairo_pattern_t* bar = cairo_pattern_create_linear(0, 0, 0, kHeaderH);
  cairo_pattern_add_color_stop_rgb(bar, 0.0, 0.125, 0.138, 0.165);
  cairo_pattern_add_color_stop_rgb(bar, 1.0, 0.068, 0.076, 0.092);
  cairo_rectangle(cr, 0, 0, kBaseWidth, kHeaderH);
  cairo_set_source(cr, bar);
  cairo_fill(cr);
  cairo_pattern_destroy(bar);
  cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.08);
  cairo_set_line_width(cr, 1.0);
  cairo_move_to(cr, 0, 0.5);
  cairo_line_to(cr, kBaseWidth, 0.5);
  cairo_stroke(cr);
  cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.55);
  cairo_move_to(cr, 0, kHeaderH - 0.5);
  cairo_line_to(cr, kBaseWidth, kHeaderH - 0.5);
  cairo_stroke(cr);

  // Power button (Comp Suite glyph).
  drawPowerGlyph(cr, 38, 29, 15.0, shared.get(P_ENABLED) > 0.5);

  // Preset bar.
  cairo_new_path(cr);
  roundRect(cr, 74, 13, 404, 34, 4.0);
  cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.35);
  cairo_fill_preserve(cr);
  cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.12);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  text(cr, impl_->font, 87, 36, 20, rgb(0.72, 0.75, 0.78), "\u2039", 0);
  text(cr, impl_->font, 409, 36, 20, rgb(0.72, 0.75, 0.78), "\u203a", 0);
  if (state.namingPreset) {
    cairo_new_path(cr);
    roundRect(cr, 100, 17, 294, 26, 3.0);
    setRgb(cr, rgb(0.025, 0.03, 0.04), 0.98);
    cairo_fill_preserve(cr);
    setRgb(cr, stripAccentFor(shared), 0.9);
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);
    const std::string shown =
        state.saveName.empty() ? "Preset name..." : state.saveName + "_";
    text(cr, impl_->font, 107, 35, 12.5,
         state.saveName.empty() ? rgb(0.45, 0.48, 0.52) : rgb(0.93, 0.92, 0.88),
         fitText(cr, shown, 280).c_str(), 2);
  } else {
    std::string label = "Init";
    if (state.presetIndex >= 0) {
      if (state.presetIndex < kFactoryPresetCount) {
        label = kFactoryPresets[state.presetIndex].name;
      } else {
        const size_t ui = static_cast<size_t>(state.presetIndex - kFactoryPresetCount);
        if (ui < impl_->userNames.size()) label = impl_->userNames[ui];
      }
    }
    if (state.presetDirty) label += " *";
    text(cr, impl_->font, 251, 36, 13.5, rgb(0.90, 0.92, 0.94),
         fitText(cr, label, 284).c_str(), 0);
  }
  cairo_new_path(cr);
  roundRect(cr, 426, 17, 50, 26, 4.0);
  setRgb(cr, rgb(0.13, 0.15, 0.185));
  cairo_fill_preserve(cr);
  setRgb(cr, rgb(1, 1, 1), 0.16);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  text(cr, impl_->font, 451, 34, 8.2, rgb(0.82, 0.85, 0.88), "SAVE", 0);

  // Wordmark and subtitle.
  text(cr, impl_->font, 668, 37, 20.5, rgb(0.80, 0.82, 0.84),
       "CREATIVE CHANNEL SUITE", 0);
  text(cr, impl_->font, 668, 51, 7.3, rgb(0.52, 0.56, 0.62),
       "3-BAY CHANNEL STRIP  \u00b7  COLOUR  \u00b7  COMPRESSOR  \u00b7  EQUALISER",
       0);

  // BUS and OS pills on the right.
  const Rgb acc = stripAccentFor(shared);
  const int bus = static_cast<int>(std::lround(shared.get(P_BUS)));
  char busText[24] = "BUS OFF";
  if (bus > 0) {
    std::snprintf(busText, sizeof(busText), "BUS %c", 'A' + std::min(bus - 1, 7));
  }
  cairo_new_path(cr);
  roundRect(cr, 994, 12, 88, 22, 4.0);
  setRgb(cr, bus > 0 ? acc : rgb(0.15, 0.17, 0.20));
  cairo_fill_preserve(cr);
  cairo_set_source_rgba(cr, 0, 0, 0, 0.35);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  text(cr, impl_->font, 1038, 27, 9.0,
       bus > 0 ? rgb(1, 1, 1) : rgb(0.72, 0.76, 0.80), busText, 0);
  const int os = static_cast<int>(std::lround(shared.get(P_OVERSAMPLE)));
  const char* osText = os == 0 ? "OS OFF" : (os == 1 ? "OS 2x" : "OS 4x");
  cairo_new_path(cr);
  roundRect(cr, 994, 36, 88, 20, 4.0);
  setRgb(cr, rgb(0.15, 0.17, 0.20));
  cairo_fill_preserve(cr);
  cairo_set_source_rgba(cr, 0, 0, 0, 0.35);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  text(cr, impl_->font, 1038, 50, 8.8, rgb(0.72, 0.76, 0.80), osText, 0);
}

void Panel::drawStrip(cairo_t* cr, const Shared& shared, PanelState& state) {
  (void)state;
  cairo_new_path(cr);
  roundRect(cr, kStrip.x, kStrip.y, kStrip.w, kStrip.h, 6.0);
  cairo_pattern_t* pat = cairo_pattern_create_linear(0, kStrip.y, 0, kStrip.y + kStrip.h);
  cairo_pattern_add_color_stop_rgb(pat, 0.0, 0.20, 0.22, 0.26);
  cairo_pattern_add_color_stop_rgb(pat, 1.0, 0.10, 0.11, 0.14);
  cairo_set_source(cr, pat);
  cairo_fill_preserve(cr);
  cairo_pattern_destroy(pat);
  setRgb(cr, rgb(0.04, 0.045, 0.055));
  cairo_set_line_width(cr, 1.2);
  cairo_stroke(cr);
  cairo_new_path(cr);
  cairo_move_to(cr, kStrip.x + 4, kStrip.y + 1.5);
  cairo_line_to(cr, kStrip.x + kStrip.w - 4, kStrip.y + 1.5);
  setRgb(cr, rgb(1, 1, 1), 0.16);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  for (double sx : {kStrip.x + 10.0, kStrip.x + kStrip.w - 10.0}) {
    for (double sy : {kStrip.y + 10.0, kStrip.y + kStrip.h - 10.0}) {
      cairo_new_path(cr);
      cairo_arc(cr, sx, sy, 4.0, 0, 2 * kPi);
      setRgb(cr, kStripSkin.screw, 0.9);
      cairo_fill(cr);
    }
  }
  for (const Impl::StripSection& sec : impl_->stripSections) {
    cairo_new_path(cr);
    roundRect(cr, sec.r.x, sec.r.y, sec.r.w, sec.r.h, 5.0);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.16);
    cairo_fill_preserve(cr);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.07);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    text(cr, impl_->font, sec.r.x + 10, sec.r.y + 18, 10.2, kStripSkin.legend,
         sec.title.c_str(), 2);
    cairo_new_path(cr);
    cairo_move_to(cr, sec.r.x + 10, sec.r.y + 26.5);
    cairo_line_to(cr, sec.r.x + (sec.title == "OUTPUT" ? 86.0 : sec.r.w - 10),
                  sec.r.y + 26.5);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.10);
    cairo_stroke(cr);
  }
  drawMeters(cr, impl_->meterRect, shared);
}

void Panel::drawMeters(cairo_t* cr, const Rect& r, const Shared& shared) {
  if (r.w <= 4.0 || r.h < 40.0) return;
  cairo_new_path(cr);
  const Rgb legendDim = kStripSkin.legendDim;
  const float outL = shared.outPeakLDb.load(std::memory_order_relaxed);
  const float outR = shared.outPeakRDb.load(std::memory_order_relaxed);
  const float comp = shared.compGrDb.load(std::memory_order_relaxed);
  const float gate = shared.gateGrDb.load(std::memory_order_relaxed);
  const float deess = shared.deessGrDb.load(std::memory_order_relaxed);
  const double top = r.y + 6.0;
  const double bottom = r.y + r.h - 16.0;
  const double H = bottom - top;
  const int segs = std::clamp(static_cast<int>(H / 9.0), 14, 56);
  const double segH = H / segs;
  // Peak LED ladder bars (green / amber / red by level).
  auto peakBar = [&](double bx, float db) {
    for (int i = 0; i < segs; ++i) {
      const double sy = bottom - (i + 1) * segH;
      const double segDb = -60.0 + 72.0 * (i + 1) / segs;
      const bool lit = db >= segDb;
      cairo_new_path(cr);
      roundRect(cr, bx, sy + 0.8, 11.0, segH - 1.6, 1.2);
      if (lit) {
        if (segDb >= -1.0) setRgb(cr, rgb(0.96, 0.30, 0.22), 0.98);
        else if (segDb >= -6.0) setRgb(cr, rgb(0.96, 0.78, 0.25), 0.98);
        else setRgb(cr, rgb(0.35, 0.84, 0.42), 0.98);
      } else {
        setRgb(cr, rgb(0.07, 0.08, 0.09), 0.9);
      }
      cairo_fill(cr);
    }
  };
  // Gain-reduction LED bars (single colour, lit from the bottom).
  auto grBar = [&](double bx, float db, float full, Rgb col) {
    const double f = clamp01(db / full);
    for (int i = 0; i < segs; ++i) {
      const double sy = bottom - (i + 1) * segH;
      const bool lit = f >= static_cast<double>(i + 1) / segs;
      cairo_new_path(cr);
      roundRect(cr, bx, sy + 0.8, 11.0, segH - 1.6, 1.2);
      if (lit) setRgb(cr, col, 0.95);
      else setRgb(cr, rgb(0.07, 0.08, 0.09), 0.9);
      cairo_fill(cr);
    }
  };
  peakBar(r.x, outL);
  peakBar(r.x + 14.0, outR);
  // Output ladder scale marks.
  for (double mark : {0.0, -12.0, -24.0, -48.0}) {
    const double f = (mark + 60.0) / 72.0;
    const double ly = bottom - f * H;
    cairo_new_path(cr);
    cairo_move_to(cr, r.x + 25.0, ly);
    cairo_line_to(cr, r.x + 28.0, ly);
    setRgb(cr, rgb(1, 1, 1), 0.30);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    char lbl[12];
    std::snprintf(lbl, sizeof(lbl), "%.0f", mark);
    text(cr, impl_->font, r.x + 29.0, ly + 2.3, 6.2, legendDim, lbl, 2);
  }
  // Output GR LED ladders: COMP / GATE / DE-ESS.
  const double grX = r.x + 48.0;
  grBar(grX, comp, 20.0f, rgb(0.96, 0.62, 0.20));
  grBar(grX + 15.0, gate, 40.0f, rgb(0.35, 0.84, 0.42));
  grBar(grX + 30.0, deess, 24.0f, rgb(0.35, 0.62, 0.92));
  text(cr, impl_->font, r.x + 12.5, r.y + r.h - 4.0, 6.4, legendDim, "OUT", 0);
  text(cr, impl_->font, grX + 5.5, r.y + r.h - 4.0, 5.8, legendDim, "CMP", 0);
  text(cr, impl_->font, grX + 20.5, r.y + r.h - 4.0, 5.8, legendDim, "GAT", 0);
  text(cr, impl_->font, grX + 35.5, r.y + r.h - 4.0, 5.8, legendDim, "DES", 0);
}

void Panel::drawPickerSheet(cairo_t* cr, const Shared& shared,
                            PanelState& state) {
  if (!impl_->sheetOpen) return;
  cairo_new_path(cr);
  cairo_set_source_rgba(cr, 0, 0, 0, 0.66);
  cairo_rectangle(cr, 0, 0, kBaseWidth, kBaseHeight);
  cairo_fill(cr);
  const Rect& s = impl_->sheet;
  cairo_new_path(cr);
  roundRect(cr, s.x, s.y, s.w, s.h, 10.0);
  setRgb(cr, rgb(0.09, 0.10, 0.13));
  cairo_fill_preserve(cr);
  setRgb(cr, rgb(0.93, 0.66, 0.22), 0.9);
  cairo_set_line_width(cr, 1.4);
  cairo_stroke(cr);
  const int bay = state.openPicker;
  const char* bayName = bay == 0 ? "SELECT COLOUR"
                                 : (bay == 1 ? "SELECT COMPRESSOR"
                                             : "SELECT EQUALISER");
  text(cr, impl_->font, s.x + 18, s.y + 27, 14.0, rgb(0.93, 0.66, 0.22),
       bayName, 2);
  text(cr, impl_->font, s.x + s.w - 16, s.y + 26, 8.5, rgb(0.58, 0.62, 0.68),
       "CLICK TO LOAD INTO THE BAY  ·  ESC TO CLOSE", 1);
  cairo_new_path(cr);
  cairo_rectangle(cr, s.x + 10, s.y + 36, s.w - 20, 1.0);
  cairo_set_source_rgba(cr, 1, 1, 1, 0.08);
  cairo_fill(cr);
  const int current = bay == 0 ? shared.colourModel()
                               : (bay == 1 ? shared.compModel() : shared.eqModel());
  for (const ModelRow& row : impl_->rows) {
    const int i = row.index;
    const bool sel = i == current;
    cairo_new_path(cr);
    roundRect(cr, row.r.x, row.r.y + 1, row.r.w, row.r.h - 2, 5.0);
    if (sel) {
      setRgb(cr, rgb(0.93, 0.66, 0.22), 0.22);
      cairo_fill_preserve(cr);
      setRgb(cr, rgb(0.93, 0.66, 0.22), 0.9);
      cairo_set_line_width(cr, 1.0);
      cairo_stroke(cr);
    } else {
      setRgb(cr, rgb(0.125, 0.14, 0.175), 0.75);
      cairo_fill(cr);
    }
    const char* name = bay == 0 ? kColourModelNames[i]
                                : (bay == 1 ? kCompModelNames[i]
                                            : kEqModelNames[i]);
    const char* source = bay == 0 ? kColourModelSources[i]
                                  : (bay == 1 ? kCompModelSources[i]
                                              : kEqModelSources[i]);
    const char* note = bay == 0 ? kColourModelNotes[i]
                                : (bay == 1 ? kCompModelNotes[i]
                                            : kEqModelNotes[i]);
    if (bay == 0) {
      text(cr, impl_->font, row.r.x + 12, row.r.y + 20, 11.5,
           sel ? rgb(0.93, 0.66, 0.22) : rgb(0.90, 0.89, 0.85), name, 2);
      text(cr, impl_->font, row.r.x + row.r.w - 12, row.r.y + 20, 9.0,
           rgb(0.58, 0.62, 0.68), source, 1);
    } else {
      const double line1 = row.r.y + 15;
      text(cr, impl_->font, row.r.x + 12, line1, 11.5,
           sel ? rgb(0.93, 0.66, 0.22) : rgb(0.90, 0.89, 0.85), name, 2);
      text(cr, impl_->font, row.r.x + row.r.w - 12, line1, 9.0,
           rgb(0.58, 0.62, 0.68), source, 1);
      text(cr, impl_->font, row.r.x + 12, row.r.y + (bay == 1 ? 28 : 30), 8.8,
           rgb(0.58, 0.62, 0.68), note, 2);
    }
  }
}

void Panel::drawEditOverlay(cairo_t* cr, const Shared& shared,
                            PanelState& state) {
  if (state.editParam < 0) return;
  cairo_new_path(cr);
  const Rect box{364, kBaseHeight - 92, 400, 40};
  roundRect(cr, box.x, box.y, box.w, box.h, 8.0);
  setRgb(cr, rgb(0.08, 0.09, 0.12));
  cairo_fill_preserve(cr);
  setRgb(cr, rgb(0.93, 0.66, 0.22));
  cairo_set_line_width(cr, 1.5);
  cairo_stroke(cr);
  const std::string name = paramDisplayName(state.editParam);
  text(cr, impl_->font, box.x + 14, box.y + 16, 8.2, rgb(0.58, 0.62, 0.68),
       upper(name).c_str(), 2);
  text(cr, impl_->font, box.x + 14, box.y + 32, 12.5, rgb(0.94, 0.93, 0.90),
       (state.editText + "_").c_str(), 2);
  (void)shared;
}

void Panel::draw(cairo_t* cr, const Shared& shared, PanelState& state) {
  refreshPresetDirty(shared, state);
  rebuildLayout(shared, state);
  cairo_save(cr);
  drawFace(cr);
  drawTopHeader(cr, shared, state);
  drawRackFrame(cr);
  for (int bay = 0; bay < 3; ++bay) {
    const Rect box = bay == 0 ? kBayColour : (bay == 1 ? kBayComp : kBayEq);
    drawBay(cr, bay, box, shared, state);
  }
  // Block captions (bay group headings), using each block's skin legend.
  for (const Caption& cap : impl_->captions) {
    const int bay = cap.r.x < kBayComp.x ? 0 : (cap.r.x < kBayEq.x ? 1 : 2);
    const int model = bay == 0 ? shared.colourModel()
                               : (bay == 1 ? shared.compModel() : shared.eqModel());
    const Skin& sk = bay == 0 ? colourSkin(model)
                              : (bay == 1 ? compSkin(model) : eqSkin(model));
    text(cr, impl_->font, cap.r.x + cap.r.w * 0.5, cap.r.y + cap.r.h - 2,
         cap.size, sk.legendDim, cap.text.c_str(), 0);
  }
  drawStrip(cr, shared, state);
  for (const Cell& c : impl_->cells) {
    drawCell(cr, c, shared, state);
  }
  // Bay footers/notes are drawn by drawBayHeader; draw headers last so the
  // picker pill sits above everything.
  for (int bay = 0; bay < 3; ++bay) {
    const Rect box = bay == 0 ? kBayColour : (bay == 1 ? kBayComp : kBayEq);
    drawBayHeader(cr, bay, box, shared, state);
  }
  drawPickerSheet(cr, shared, state);
  drawPresetBrowser(cr, shared, state);
  drawEditOverlay(cr, shared, state);
  cairo_restore(cr);
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// Presets (factory + user) and the preset browser
// ---------------------------------------------------------------------------
void Panel::reloadUserPresets() {
  namespace fs = std::filesystem;
  Impl& I = *impl_;
  I.userNames.clear();
  I.userPaths.clear();
  I.userDetails.clear();
  std::error_code ec;
  const fs::path dir = presetDir();
  if (!fs::exists(dir, ec)) return;
  std::vector<fs::path> files;
  for (const auto& e : fs::directory_iterator(dir, ec)) {
    if (e.is_regular_file() && e.path().extension() == ".ccs") {
      files.push_back(e.path());
    }
  }
  std::sort(files.begin(), files.end());
  for (const fs::path& f : files) {
    std::ifstream in(f, std::ios::binary);
    const std::string blob((std::istreambuf_iterator<char>(in)),
                           std::istreambuf_iterator<char>());
    if (blob.size() != 12 + static_cast<size_t>(P_COUNT) * 8) continue;
    Shared tmp;
    if (!deserializeState(tmp, blob.data(), blob.size())) continue;
    I.userNames.push_back(f.stem().string());
    I.userPaths.push_back(f.string());
    I.userDetails.push_back(std::string(kColourModelNames[tmp.colourModel()]) +
                            " / " + kCompModelNames[tmp.compModel()] + " / " +
                            kEqModelNames[tmp.eqModel()]);
  }
}

void Panel::refreshPresetDirty(const Shared& shared, PanelState& state) {
  Impl& I = *impl_;
  if (!I.baselineInit) {
    for (uint32_t p = 0; p < P_COUNT; ++p) I.baseline[p] = shared.get(p);
    I.baselineInit = true;
    state.presetDirty = false;
    return;
  }
  for (uint32_t p = 0; p < P_COUNT; ++p) {
    if (std::fabs(I.baseline[static_cast<size_t>(p)] - shared.get(p)) >
        1.0e-9) {
      state.presetDirty = true;
      break;
    }
  }
}

bool Panel::applyPreset(Shared& shared, PanelState& state, int listIndex) {
  Impl& I = *impl_;
  std::array<double, P_COUNT> snap{};
  const int total = kFactoryPresetCount + static_cast<int>(I.userNames.size());
  if (listIndex < 0 || listIndex >= total) return false;
  if (listIndex < kFactoryPresetCount) {
    factoryPresetValues(kFactoryPresets[listIndex], snap.data());
  } else {
    const size_t ui = static_cast<size_t>(listIndex - kFactoryPresetCount);
    if (ui >= I.userPaths.size()) return false;
    std::ifstream in(I.userPaths[ui], std::ios::binary);
    const std::string blob((std::istreambuf_iterator<char>(in)),
                           std::istreambuf_iterator<char>());
    Shared tmp;
    if (!deserializeState(tmp, blob.data(), blob.size())) {
      state.presetNotice = "Could not load that preset";
      return false;
    }
    for (uint32_t p = 0; p < P_COUNT; ++p) snap[p] = tmp.get(p);
  }
  for (uint32_t p = 0; p < P_COUNT; ++p) {
    const double v = snap[p];
    if (std::fabs(shared.get(p) - v) > 1.0e-12) {
      shared.set(p, v);
    }
  }
  I.baseline = snap;
  I.baselineInit = true;
  state.presetIndex = listIndex;
  state.presetDirty = false;
  state.presetNotice.clear();
  return true;
}

void Panel::stepPreset(Shared& shared, PanelState& state, int dir) {
  Impl& I = *impl_;
  const int total = kFactoryPresetCount + static_cast<int>(I.userNames.size());
  if (total <= 0) return;
  int next = state.presetIndex;
  if (next < 0) {
    next = dir > 0 ? 0 : total - 1;
  } else {
    next = (next + dir + total) % total;
  }
  applyPreset(shared, state, next);
}

void Panel::saveUserPreset(Shared& shared, PanelState& state) {
  Impl& I = *impl_;
  namespace fs = std::filesystem;
  std::string name = state.saveName;
  // Trim and strip path separators.
  while (!name.empty() &&
         std::isspace(static_cast<unsigned char>(name.front()))) {
    name.erase(name.begin());
  }
  while (!name.empty() &&
         std::isspace(static_cast<unsigned char>(name.back()))) {
    name.pop_back();
  }
  for (char& c : name) {
    if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' ||
        c == '"' || c == '<' || c == '>' || c == '|') {
      c = '_';
    }
  }
  if (name.empty()) name = "My Preset";
  std::error_code ec;
  const fs::path dir = presetDir();
  fs::create_directories(dir, ec);
  const fs::path path = dir / (name + ".ccs");
  const std::string blob = serializeState(shared);
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  if (!out) {
    state.presetNotice = "Could not save preset";
    return;
  }
  out.write(blob.data(), static_cast<std::streamsize>(blob.size()));
  out.close();
  reloadUserPresets();
  for (size_t i = 0; i < I.userNames.size(); ++i) {
    if (I.userNames[i] == name) {
      state.presetIndex = kFactoryPresetCount + static_cast<int>(i);
      break;
    }
  }
  for (uint32_t p = 0; p < P_COUNT; ++p) I.baseline[p] = shared.get(p);
  I.baselineInit = true;
  state.presetDirty = false;
  state.presetNotice.clear();
}

void Panel::deleteUserPreset(PanelState& state, int userIndex) {
  Impl& I = *impl_;
  namespace fs = std::filesystem;
  if (userIndex < 0 || userIndex >= static_cast<int>(I.userPaths.size())) {
    return;
  }
  std::error_code ec;
  fs::remove(I.userPaths[static_cast<size_t>(userIndex)], ec);
  const int removedList = kFactoryPresetCount + userIndex;
  if (state.presetIndex == removedList) {
    state.presetIndex = -1;
  } else if (state.presetIndex > removedList) {
    --state.presetIndex;
  }
  reloadUserPresets();
}

void Panel::layoutPresetBrowser(const Shared& shared, PanelState& state) {
  (void)shared;
  Impl& I = *impl_;
  I.presetSheet = {204, 80, 720, 600};
  I.presetListRect = {I.presetSheet.x + 10, I.presetSheet.y + 50,
                      I.presetSheet.w - 20, kPresetVisibleRows * kPresetRowH};
  I.presetSaveRect = {I.presetSheet.x + 16, I.presetSheet.y + 600 - 46, 210, 30};
  I.presetCloseRect = {I.presetSheet.x + 720 - 16 - 96,
                       I.presetSheet.y + 600 - 46, 96, 30};
  I.presetRows.clear();
  int row = 0;
  const char* lastCat = nullptr;
  for (int i = 0; i < kFactoryPresetCount; ++i) {
    const Preset& p = kFactoryPresets[i];
    if (!lastCat || std::strcmp(lastCat, p.category) != 0) {
      lastCat = p.category;
      Impl::PresetRow r;
      r.row = row++;
      r.kind = 0;
      r.text = p.category;
      I.presetRows.push_back(r);
    }
    std::array<double, P_COUNT> snap{};
    factoryPresetValues(p, snap.data());
    Impl::PresetRow r;
    r.row = row++;
    r.kind = 1;
    r.index = i;
    r.text = p.name;
    r.detail = std::string(kColourModelNames[clampColourModel(
                   static_cast<int>(snap[P_COLOR_MODEL] + 0.5))]) +
               " / " + kCompModelNames[clampCompModel(
                             static_cast<int>(snap[P_COMP_MODEL] + 0.5))] +
               " / " + kEqModelNames[clampEqModel(
                             static_cast<int>(snap[P_EQ_TYPE] + 0.5))];
    I.presetRows.push_back(r);
  }
  if (!I.userNames.empty()) {
    Impl::PresetRow h;
    h.row = row++;
    h.kind = 0;
    h.text = "USER";
    I.presetRows.push_back(h);
    for (size_t u = 0; u < I.userNames.size(); ++u) {
      Impl::PresetRow r;
      r.row = row++;
      r.kind = 2;
      r.index = static_cast<int>(u);
      r.text = I.userNames[u];
      r.detail = I.userDetails[u];
      I.presetRows.push_back(r);
    }
  }
  I.presetRowCount = row;
  const int maxScroll = std::max(0, row - kPresetVisibleRows);
  state.presetScroll = std::clamp(state.presetScroll, 0, maxScroll);
  I.presetTrackRect = row > kPresetVisibleRows
                          ? Rect{I.presetListRect.x + I.presetListRect.w - 6,
                                 I.presetListRect.y, 18,
                                 I.presetListRect.h}
                          : Rect{};
}

void Panel::drawPresetBrowser(cairo_t* cr, const Shared& shared,
                              PanelState& state) {
  if (!state.presetBrowserOpen) return;
  Impl& I = *impl_;
  cairo_new_path(cr);
  cairo_set_source_rgba(cr, 0, 0, 0, 0.66);
  cairo_rectangle(cr, 0, 0, kBaseWidth, kBaseHeight);
  cairo_fill(cr);
  const Rect& sh = I.presetSheet;
  cairo_new_path(cr);
  roundRect(cr, sh.x, sh.y, sh.w, sh.h, 9.0);
  setRgb(cr, rgb(0.085, 0.095, 0.12));
  cairo_fill_preserve(cr);
  setRgb(cr, stripAccentFor(shared), 0.85);
  cairo_set_line_width(cr, 1.3);
  cairo_stroke(cr);
  text(cr, impl_->font, sh.x + 16, sh.y + 27, 14.0, stripAccentFor(shared),
       "PRESET BROWSER", 2);
  text(cr, impl_->font, sh.x + sh.w - 16, sh.y + 26, 8.4, rgb(0.58, 0.62, 0.68),
       "CLICK TO LOAD  \u00b7  RIGHT-CLICK A USER PRESET TO DELETE  \u00b7  ESC TO CLOSE",
       1);
  cairo_new_path(cr);
  cairo_rectangle(cr, sh.x + 10, sh.y + 40, sh.w - 20, 1.0);
  cairo_set_source_rgba(cr, 1, 1, 1, 0.08);
  cairo_fill(cr);
  // Rows (clipped to the list viewport so scrolling never bleeds).
  const Rect& lr = I.presetListRect;
  cairo_save(cr);
  cairo_new_path(cr);
  cairo_rectangle(cr, lr.x, lr.y, lr.w, lr.h);
  cairo_clip(cr);
  const int listIndex = state.presetIndex;
  for (const Impl::PresetRow& r : I.presetRows) {
    const double y = lr.y + (r.row - state.presetScroll) * kPresetRowH;
    if (y + kPresetRowH < lr.y || y > lr.y + lr.h) continue;
    if (r.kind == 0) {
      text(cr, impl_->font, lr.x + 12, y + 17, 10.2, rgb(0.52, 0.66, 0.80),
           upper(r.text).c_str(), 2);
    } else {
      const int li = r.kind == 1 ? r.index : kFactoryPresetCount + r.index;
      const bool sel = li == listIndex;
      cairo_new_path(cr);
      roundRect(cr, lr.x + 4, y + 1, lr.w - 8, kPresetRowH - 2, 4.0);
      if (sel) {
        setRgb(cr, stripAccentFor(shared), 0.85);
        cairo_fill(cr);
      } else {
        cairo_set_source_rgba(cr, 1, 1, 1, 0.035);
        cairo_fill(cr);
      }
      const Rgb ink = sel ? rgb(0.08, 0.07, 0.05) : rgb(0.90, 0.89, 0.85);
      text(cr, impl_->font, lr.x + 18, y + 18, 12.0, ink,
           fitText(cr, r.text, lr.w * 0.45).c_str(), 2);
      text(cr, impl_->font, lr.x + lr.w - 14, y + 18, 8.8,
           sel ? rgb(0.16, 0.13, 0.08) : rgb(0.58, 0.62, 0.68),
           fitText(cr, r.detail, lr.w * 0.48).c_str(), 1);
    }
  }
  cairo_restore(cr);
  if (I.presetRowCount > kPresetVisibleRows) {
    const double trackX = lr.x + lr.w + 2;
    const double frac = static_cast<double>(kPresetVisibleRows) /
                        static_cast<double>(I.presetRowCount);
    const double thumbH = std::max(20.0, lr.h * frac);
    const int maxScroll = I.presetRowCount - kPresetVisibleRows;
    const double ty = lr.y + (lr.h - thumbH) *
                                  (maxScroll > 0 ? static_cast<double>(state.presetScroll) /
                                                       static_cast<double>(maxScroll)
                                                 : 0.0);
    cairo_new_path(cr);
    roundRect(cr, trackX, lr.y, 4, lr.h, 2);
    setRgb(cr, rgb(0.05, 0.06, 0.08));
    cairo_fill(cr);
    cairo_new_path(cr);
    roundRect(cr, trackX, ty, 4, thumbH, 2);
    setRgb(cr, rgb(0.58, 0.62, 0.68), 0.9);
    cairo_fill(cr);
  }
  // Footer buttons.
  const struct {
    Rect r;
    const char* label;
    bool lit;
  } buttons[2] = {{I.presetSaveRect, "SAVE CURRENT...", false},
                  {I.presetCloseRect, "CLOSE", true}};
  for (const auto& b : buttons) {
    cairo_new_path(cr);
    roundRect(cr, b.r.x, b.r.y, b.r.w, b.r.h, 4.0);
    setRgb(cr, b.lit ? stripAccentFor(shared) : rgb(0.14, 0.16, 0.20));
    cairo_fill_preserve(cr);
    setRgb(cr, rgb(1, 1, 1), 0.16);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    text(cr, impl_->font, b.r.x + b.r.w * 0.5, b.r.y + 19.5, 9.2,
         b.lit ? rgb(0.08, 0.07, 0.05) : rgb(0.86, 0.88, 0.90), b.label, 0);
  }
  if (!state.presetNotice.empty()) {
    text(cr, impl_->font, I.presetSaveRect.x + I.presetSaveRect.w + 14,
         I.presetSaveRect.y + 20, 9.0, rgb(0.86, 0.55, 0.40),
         state.presetNotice.c_str(), 2);
  }
}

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
  if (state.namingPreset) {
    if (!state.saveName.empty()) saveUserPreset(shared, state);
    state.namingPreset = false;
    state.saveName.clear();
    return true;
  }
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
  if (state.presetBrowserOpen) {
    Impl& I = *impl_;
    if (state.presetScrollDrag) return true;
    const int maxScroll =
        std::max(0, I.presetRowCount - kPresetVisibleRows);
    if (maxScroll > 0 && I.presetTrackRect.contains(x, y)) {
      const double frac = static_cast<double>(kPresetVisibleRows) /
                          static_cast<double>(I.presetRowCount);
      const double thumbH = std::max(20.0, I.presetListRect.h * frac);
      const double ty = I.presetListRect.y +
                        (I.presetListRect.h - thumbH) *
                            static_cast<double>(state.presetScroll) /
                            static_cast<double>(maxScroll);
      state.presetScrollDrag = true;
      if (y >= ty && y <= ty + thumbH) {
        state.presetScrollGrab = y - ty;
      } else {
        state.presetScrollGrab = thumbH * 0.5;
      }
      return true;
    } else if (I.presetSaveRect.contains(x, y)) {
      state.presetBrowserOpen = false;
      state.namingPreset = true;
      state.saveName = "My Preset";
      return true;
    }
    if (I.presetCloseRect.contains(x, y)) {
      state.presetBrowserOpen = false;
      return true;
    }
    const Rect& lr = I.presetListRect;
    if (lr.contains(x, y)) {
      const int row = state.presetScroll +
                      static_cast<int>((y - lr.y) / kPresetRowH);
      for (const Impl::PresetRow& r : I.presetRows) {
        if (r.row != row) continue;
        if (r.kind == 1) {
          applyPreset(shared, state, r.index);
          state.presetBrowserOpen = false;
          return true;
        }
        if (r.kind == 2) {
          if (button == 3) {
            deleteUserPreset(state, r.index);
            layoutPresetBrowser(shared, state);
            return true;
          }
          applyPreset(shared, state, kFactoryPresetCount + r.index);
          state.presetBrowserOpen = false;
          return true;
        }
        return true;
      }
      return true;
    }
    if (!I.presetSheet.contains(x, y)) {
      state.presetBrowserOpen = false;
      return true;
    }
    return true;
  }
  const Cell* c = hit(x, y);
  if (!c) return false;
  if (c->kind == CellKind::PresetPrev) {
    stepPreset(shared, state, -1);
    return true;
  }
  if (c->kind == CellKind::PresetNext) {
    stepPreset(shared, state, 1);
    return true;
  }
  if (c->kind == CellKind::PresetSave) {
    state.namingPreset = true;
    state.saveName = "My Preset";
    return true;
  }
  if (c->kind == CellKind::PresetOpen) {
    reloadUserPresets();
    state.presetBrowserOpen = true;
    layoutPresetBrowser(shared, state);
    return true;
  }
  if (button == 3) {
    const bool editable =
        c->kind == CellKind::Knob || c->kind == CellKind::StepKnob ||
        c->kind == CellKind::Toggle || c->kind == CellKind::Select ||
        c->kind == CellKind::Fader || c->kind == CellKind::VFader ||
        c->kind == CellKind::HFader;
    if (!editable) return false;
    state.editParam = static_cast<int>(c->param);
    state.editText = formatEditValue(shared, c->param, shared.get(c->param));
    editFocus_ = true;
    return true;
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
  if (c->kind == CellKind::HFader) {
    state.dragParam = static_cast<int>(c->param);
    state.dragFader = false;
    state.dragStartY = y;
    state.dragStartValue = shared.get(c->param);
    const ParamSpec& s = spec(c->param);
    const double tx0 = c->r.x + 32.0;
    const double tx1 = c->r.x + c->r.w - 48.0;
    const double f = clamp01((x - tx0) / std::max(1.0, tx1 - tx0));
    shared.set(c->param, s.min + f * (s.max - s.min));
    return true;
  }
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
    const ParamSpec& s = spec(c->param);
    const double top = c->r.y + 8.0;
    const double bot = c->r.y + c->r.h - 26.0;
    const double f = clamp01((bot - y) / std::max(1.0, bot - top));
    shared.set(c->param, s.min + f * (s.max - s.min));
  }
  return true;
}

bool Panel::mouseMove(Shared& shared, PanelState& state, double x, double y) {
  if (state.presetScrollDrag && state.presetBrowserOpen) {
    rebuildLayout(shared, state);
    Impl& I = *impl_;
    const int maxScroll =
        std::max(0, I.presetRowCount - kPresetVisibleRows);
    if (maxScroll > 0) {
      const double frac = static_cast<double>(kPresetVisibleRows) /
                          static_cast<double>(I.presetRowCount);
      const double thumbH = std::max(20.0, I.presetListRect.h * frac);
      const double travel = std::max(1.0, I.presetListRect.h - thumbH);
      const double t = (y - state.presetScrollGrab - I.presetListRect.y) /
                       travel;
      state.presetScroll = std::clamp(
          static_cast<int>(std::lround(t * maxScroll)), 0, maxScroll);
    }
    return true;
  }
  (void)x;
  if (state.dragParam < 0) return false;
  rebuildLayout(shared, state);
  const Cell* c = nullptr;
  for (const Cell& cell : impl_->cells) {
    if (static_cast<int>(cell.param) == state.dragParam &&
        (cell.kind == CellKind::Knob || cell.kind == CellKind::StepKnob ||
         cell.kind == CellKind::Fader || cell.kind == CellKind::VFader ||
         cell.kind == CellKind::HFader)) {
      c = &cell;
      break;
    }
  }
  if (!c) {
    state.dragParam = -1;
    return false;
  }
  const ParamSpec& s = spec(c->param);
  if (state.dragFader) {
    const double top = c->r.y + 8.0;
    const double bot = c->r.y + c->r.h - 26.0;
    const double f = clamp01((bot - y) / std::max(1.0, bot - top));
    shared.set(c->param, s.min + f * (s.max - s.min));
    return true;
  }
  if (c->kind == CellKind::VFader) {
    const double top = c->r.y + 10.0;
    const double bot = c->r.y + c->r.h - 26.0;
    const double f = clamp01((bot - y) / std::max(1.0, bot - top));
    shared.set(c->param, s.min + f * (s.max - s.min));
    return true;
  }
  if (c->kind == CellKind::HFader) {
    const double tx0 = c->r.x + 32.0;
    const double tx1 = c->r.x + c->r.w - 48.0;
    const double f = clamp01((x - tx0) / std::max(1.0, tx1 - tx0));
    shared.set(c->param, s.min + f * (s.max - s.min));
    return true;
  }
  const double perPixel = s.stepped ? 1.0 / 18.0 : (s.max - s.min) / 200.0;
  const double v = state.dragStartValue + (state.dragStartY - y) * perPixel;
  shared.set(c->param, v);
  return true;
}

bool Panel::mouseUp(PanelState& state) {
  if (state.presetScrollDrag) {
    state.presetScrollDrag = false;
    return true;
  }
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
  if (state.presetBrowserOpen) {
    const int maxScroll =
        std::max(0, impl_->presetRowCount - kPresetVisibleRows);
    state.presetScroll = std::clamp(
        state.presetScroll + (steps > 0 ? -1 : 1), 0, maxScroll);
    return true;
  }
  if (state.openPicker >= 0 || state.editParam >= 0 || state.namingPreset) {
    return false;
  }
  const Cell* c = hit(x, y);
  if (!c) return false;
  const int dir = steps > 0 ? 1 : -1;
  if (c->kind == CellKind::Toggle) {
    shared.set(c->param, shared.get(c->param) > 0.5 ? 0.0 : 1.0);
    return true;
  }
  if (c->kind == CellKind::Select) {
    cycleSelect(shared, c->param, dir);
    return true;
  }
  if (c->kind == CellKind::Knob || c->kind == CellKind::StepKnob ||
      c->kind == CellKind::Fader || c->kind == CellKind::VFader ||
      c->kind == CellKind::HFader) {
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
  if (state.namingPreset) {
    if (cp == 27) {
      state.namingPreset = false;
      state.saveName.clear();
      return true;
    }
    if (cp == 13 || cp == 10) {
      if (!state.saveName.empty()) saveUserPreset(shared, state);
      state.namingPreset = false;
      state.saveName.clear();
      return true;
    }
    if (cp == 8 || cp == 127) {
      if (!state.saveName.empty()) state.saveName.pop_back();
      return true;
    }
    if (cp >= 32 && cp < 127) {
      if (state.saveName.size() < 40) {
        state.saveName.push_back(static_cast<char>(cp));
      }
      return true;
    }
    return false;
  }
  if (state.presetBrowserOpen) {
    if (cp == 27) {
      state.presetBrowserOpen = false;
      return true;
    }
    const int maxScroll =
        std::max(0, impl_->presetRowCount - kPresetVisibleRows);
    if (cp == 1001) {  // Up
      state.presetScroll = std::clamp(state.presetScroll - 1, 0, maxScroll);
      return true;
    }
    if (cp == 1002) {  // Down
      state.presetScroll = std::clamp(state.presetScroll + 1, 0, maxScroll);
      return true;
    }
    if (cp == 1003) {  // Page Up
      state.presetScroll = std::clamp(state.presetScroll - 10, 0, maxScroll);
      return true;
    }
    if (cp == 1004) {  // Page Down
      state.presetScroll = std::clamp(state.presetScroll + 10, 0, maxScroll);
      return true;
    }
    return false;
  }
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

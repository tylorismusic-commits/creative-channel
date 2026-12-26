// Creative Channel Suite — editor panel
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Three 500-series bays (COLOUR / COMPRESSOR / EQUALISER) in a rack frame,
// each drawn in the faceplate palette and control grouping of the selected
// hardware/source model, followed by the fixed channel strip in Suite Channel
// and Focus Channel style.
#include "panel.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>

#include <cairo-ft.h>
#include <ft2build.h>
#include FT_FREETYPE_H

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

// Concise bay legend for the EQ model controls: "Band 2 Frequency" -> "FREQ".
std::string shortEqLabel(uint32_t param) {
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

const Rect kRack{12, 12, 852, 676};
const Rect kBayColour{24, 48, 204, 604};
const Rect kBayComp{238, 48, 250, 604};
const Rect kBayEq{498, 48, 356, 604};
const Rect kStrip{874, 12, 242, 676};
const Rect kSheetNeutral{0, 0, 0, 0};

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
};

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
  layoutBay(shared, 0, kBayColour);
  layoutBay(shared, 1, kBayComp);
  layoutBay(shared, 2, kBayEq);
  layoutStrip(shared);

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
  const BlockDef* blocks = bay == 0 ? kColourBlocks[model]
                                    : (bay == 1 ? kCompBlocks[model]
                                                : kEqBlocks[model]);
  const int maxBlocks = bay == 0 ? 4 : (bay == 1 ? 5 : 6);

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
  const double innerW = box.w - 20.0;
  const bool faderMode = (bay == 2 && model == 0);  // API 560 graphic faders

  int totalRows = 0;
  int titleCount = 0;
  for (int b = 0; b < maxBlocks && blocks[b].title; ++b) {
    const BlockDef& blk = blocks[b];
    totalRows += (blk.n + blk.cols - 1) / blk.cols;
    if (blk.title[0]) ++titleCount;
  }
  int blockCount = 0;
  for (int b = 0; b < maxBlocks && blocks[b].title; ++b) ++blockCount;
  const double gapH = blockCount > 1 ? (blockCount - 1) * 6.0 : 0.0;
  const double titleH = titleCount * 18.0;
  const double avail = bodyBottom - bodyTop - titleH - gapH - totalRows * 2.0;
  const double maxCell = bay == 0 ? 118.0 : (bay == 1 ? 98.0 : 86.0);
  double cellH = faderMode ? avail
                           : std::clamp(avail / std::max(1, totalRows), 40.0, maxCell);
  double used = titleH + gapH + totalRows * (cellH + 2.0);
  double cursor = bodyTop + std::max(0.0, (bodyBottom - bodyTop - used) * 0.5);

  for (int b = 0; b < maxBlocks && blocks[b].title; ++b) {
    const BlockDef& blk = blocks[b];
    if (b > 0) cursor += 6.0;
    if (blk.title[0]) {
      Caption cap;
      cap.r = {innerX, cursor + 1, innerW, 13};
      cap.text = upper(blk.title);
      cap.style = model;
      cap.size = 8.0;
      cap.align = 0;
      impl_->captions.push_back(cap);
      cursor += 18.0;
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
        impl_->labelStore.push_back(
            bay == 2 ? shortEqLabel(param)
                     : (bay == 1 ? shortCompLabel(
                                       bayControlLabel(bay, model, param))
                                 : std::string(
                                       bayControlLabel(bay, model, param))));
        c.label = impl_->labelStore.back().c_str();
        c.kind = faderMode ? CellKind::VFader : kindFor(param);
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
  add(CellKind::Toggle, P_ENABLED, "PWR", 884, 18, 36, 34);
  add(CellKind::Select, P_BUS, "", 1010, 18, 96, 24);
  add(CellKind::Select, P_OVERSAMPLE, "", 1010, 44, 96, 22);

  const double innerX = 884.0;
  const double innerW = 222.0;
  double y = 72.0;
  const int nBlocks = static_cast<int>(sizeof(kStripBlocks) /
                                       sizeof(kStripBlocks[0]));
  for (int b = 0; b < nBlocks; ++b) {
    const BlockDef& blk = kStripBlocks[b];
    const int rows = (blk.n + blk.cols - 1) / blk.cols;
    const double secH = 16.0 + rows * 47.0 + 4.0;
    Impl::StripSection sec;
    sec.r = {880, y, 230, secH};
    sec.title = blk.title;
    impl_->stripSections.push_back(sec);
    const double cellW = innerW / blk.cols;
    double cy = y + 16.0;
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
            cy, cellW - 2, 46);
      }
      cy += 47.0;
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
  add(CellKind::Toggle, P_LIMITER_ON, "LIMIT", 1032, outY + 3, 70, 24);
  const double faderTop = outY + 22.0;
  const double faderH = std::max(48.0, 684.0 - faderTop);
  add(CellKind::Fader, P_OUTPUT, "OUTPUT", 888, faderTop, 62, faderH);
  impl_->meterRect = {954, faderTop + 2, 152, faderH - 4};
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
  const Rect rails[2] = {{16, 16, 844, 26}, {16, 658, 844, 26}};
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

  // Separators under the nameplate and above the footer note.
  cairo_new_path(cr);
  cairo_move_to(cr, box.x + 8, box.y + 49.5);
  cairo_line_to(cr, box.x + box.w - 8, box.y + 49.5);
  setRgb(cr, sk.legendDim, 0.4);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  cairo_new_path(cr);
  cairo_move_to(cr, box.x + 8, box.y + box.h - 25.5);
  cairo_line_to(cr, box.x + box.w - 8, box.y + box.h - 25.5);
  setRgb(cr, sk.legendDim, 0.3);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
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
  text(cr, impl_->font, box.x + 16, box.y + 19, 7.8, sk.legendDim, typeLine, 2);
  cairo_set_font_face(cr, impl_->font);
  text(cr, impl_->font, box.x + 16, box.y + 38, box.w < 220 ? 15.0 : 17.0,
       sk.legend, fitText(cr, name, box.w - 96).c_str(), 2);
  cairo_set_font_face(cr, impl_->font);
  text(cr, impl_->font, box.x + box.w * 0.5, box.y + box.h - 10, 8.0,
       sk.legendDim, fitText(cr, note, box.w - 30).c_str(), 0);

  // Model selector pill.
  const Rect pill{box.x + box.w - 78, box.y + 12, 66, 20};
  const bool open = state.openPicker == bay;
  cairo_new_path(cr);
  roundRect(cr, pill.x, pill.y, pill.w, pill.h, 5.0);
  setRgb(cr, sk.btnOff);
  cairo_fill_preserve(cr);
  setRgb(cr, open ? sk.accent : mixc(sk.btnOff, sk.legend, 0.35));
  cairo_set_line_width(cr, open ? 1.6 : 1.0);
  cairo_stroke(cr);
  text(cr, impl_->font, pill.x + pill.w * 0.5, pill.y + 14.0, 8.4, sk.btnText,
       "MODEL \u25BE", 0);
}

void Panel::drawCaption(cairo_t* cr, const Caption& cap) {
  const double fs = cap.size;
  text(cr, impl_->font, cap.r.x + cap.r.w * 0.5, cap.r.y + cap.r.h - 2, fs,
       cap.style < 0 ? kStripSkin.legendDim : colourSkin(0).legendDim, "", 0);
  (void)fs;
}

void Panel::drawKnob(cairo_t* cr, const Cell& c, const Shared& shared) {
  cairo_new_path(cr);
  const Skin& sk = skinOf(c);
  const ParamSpec& s = spec(c.param);
  const double v = shared.get(c.param);
  const double frac = clamp01((v - s.min) / std::max(1e-9, s.max - s.min));
  const bool stripCell = c.style < 0;
  const double cx = c.r.x + c.r.w * 0.5;
  const double r = stripCell
                       ? std::clamp(std::min(c.r.h * 0.30, c.r.w * 0.34), 9.0, 14.0)
                       : std::clamp(std::min(c.r.h * 0.28, c.r.w * 0.36), 10.0, 26.0);
  const double cy = c.r.y + (stripCell ? c.r.h * 0.36 + 2.0
                                       : std::min(c.r.h * 0.40, r + 14.0));
  const double a0 = 135.0 * kPi / 180.0;
  const double a1 = 405.0 * kPi / 180.0;
  cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
  cairo_set_line_width(cr, std::clamp(r * 0.19, 2.2, 4.2));
  cairo_arc(cr, cx, cy, r, a0, a1);
  setRgb(cr, mixc(sk.bodyBottom, rgb(0, 0, 0), 0.35), 0.95);
  cairo_stroke(cr);
  cairo_arc(cr, cx, cy, r, a0, a0 + (a1 - a0) * frac);
  setRgb(cr, sk.accent);
  cairo_stroke(cr);
  // Cap.
  cairo_pattern_t* pat = cairo_pattern_create_radial(
      cx - r * 0.3, cy - r * 0.35, r * 0.12, cx, cy, r * 0.86);
  cairo_pattern_add_color_stop_rgb(pat, 0.0, mixc(sk.knobCap, rgb(1, 1, 1), 0.28).r,
                                   mixc(sk.knobCap, rgb(1, 1, 1), 0.28).g,
                                   mixc(sk.knobCap, rgb(1, 1, 1), 0.28).b);
  cairo_pattern_add_color_stop_rgb(pat, 0.65, sk.knobCap.r, sk.knobCap.g, sk.knobCap.b);
  cairo_pattern_add_color_stop_rgb(pat, 1.0, mixc(sk.knobCap, rgb(0, 0, 0), 0.4).r,
                                   mixc(sk.knobCap, rgb(0, 0, 0), 0.4).g,
                                   mixc(sk.knobCap, rgb(0, 0, 0), 0.4).b);
  cairo_arc(cr, cx, cy, r * 0.82, 0, 2 * kPi);
  cairo_set_source(cr, pat);
  cairo_fill_preserve(cr);
  cairo_pattern_destroy(pat);
  setRgb(cr, sk.knobEdge);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  const double ang = a0 + (a1 - a0) * frac;
  cairo_move_to(cr, cx + std::cos(ang) * r * 0.28, cy + std::sin(ang) * r * 0.28);
  cairo_line_to(cr, cx + std::cos(ang) * r * 0.70, cy + std::sin(ang) * r * 0.70);
  setRgb(cr, sk.knobIndicator);
  cairo_set_line_width(cr, std::clamp(r * 0.14, 1.8, 3.0));
  cairo_stroke(cr);

  cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
  const double narrow = c.r.w < 70.0 ? 8.2 : 10.0;
  const double labelSize =
      stripCell ? 8.0 : std::min(std::clamp(r * 0.60, 7.8, 10.0), narrow);
  const double valueSize =
      stripCell ? 8.8 : std::min(std::clamp(r * 0.70, 8.8, 11.5), narrow + 1.4);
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

void Panel::drawFader(cairo_t* cr, const Cell& c, const Shared& shared) {
  cairo_new_path(cr);
  const Skin& sk = skinOf(c);
  const ParamSpec& s = spec(c.param);
  const double v = shared.get(c.param);
  const double frac = clamp01((v - s.min) / std::max(1e-9, s.max - s.min));
  const double x = c.r.x + c.r.w * 0.5;
  const double top = c.r.y + 8.0;
  const double bot = c.r.y + c.r.h - 26.0;
  roundRect(cr, x - 4.0, top, 8.0, bot - top, 4.0);
  setRgb(cr, rgb(0.04, 0.05, 0.065));
  cairo_fill(cr);
  roundRect(cr, x - 2.0, bot - (bot - top) * frac, 4.0, (bot - top) * frac, 2.0);
  setRgb(cr, sk.accent, 0.75);
  cairo_fill(cr);
  const double ty = bot - (bot - top) * frac;
  roundRect(cr, x - 17.0, ty - 9.0, 34.0, 18.0, 4.0);
  cairo_pattern_t* pat = cairo_pattern_create_linear(0, ty - 9, 0, ty + 9);
  cairo_pattern_add_color_stop_rgb(pat, 0.0, 0.62, 0.65, 0.70);
  cairo_pattern_add_color_stop_rgb(pat, 0.5, 0.36, 0.39, 0.44);
  cairo_pattern_add_color_stop_rgb(pat, 1.0, 0.22, 0.24, 0.28);
  cairo_set_source(cr, pat);
  cairo_fill_preserve(cr);
  cairo_pattern_destroy(pat);
  setRgb(cr, rgb(0.06, 0.07, 0.09));
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  cairo_new_path(cr);
  cairo_rectangle(cr, x - 12.0, ty - 1.0, 24.0, 2.0);
  setRgb(cr, sk.accent);
  cairo_fill(cr);
  text(cr, impl_->font, x, c.r.y + c.r.h - 15, 8.2, sk.legendDim,
       upper(c.label ? c.label : "OUTPUT").c_str(), 0);
  const std::string val =
      fitText(cr, formatParamValue(shared, c.param, v), c.r.w + 14);
  text(cr, impl_->font, x, c.r.y + c.r.h - 4, 9.2, sk.legend, val.c_str(), 0);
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

void Panel::drawCell(cairo_t* cr, const Cell& c, const Shared& shared,
                     PanelState& state) {
  (void)state;
  switch (c.kind) {
    case CellKind::Knob: drawKnob(cr, c, shared); break;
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
    case CellKind::Picker: break;  // drawn as part of drawBayHeader
  }
}

void Panel::drawStripHeader(cairo_t* cr, const Shared& shared) {
  cairo_new_path(cr);
  // PWR LED button.
  const bool on = shared.get(P_ENABLED) > 0.5;
  cairo_arc(cr, 902, 35, 14, 0, 2 * kPi);
  setRgb(cr, on ? rgb(0.47, 0.78, 0.42) : rgb(0.85, 0.36, 0.30), on ? 0.95 : 0.55);
  cairo_fill(cr);
  cairo_arc(cr, 902, 35, 14, 0, 2 * kPi);
  setRgb(cr, rgb(0.04, 0.05, 0.07));
  cairo_set_line_width(cr, 1.4);
  cairo_stroke(cr);
  text(cr, impl_->font, 902, 58, 7.6, kStripSkin.legendDim, "PWR", 0);
  text(cr, impl_->font, 926, 34, 13.5, kStripSkin.legend, "CHANNEL", 2);
  text(cr, impl_->font, 926, 48, 8.4, kStripSkin.legendDim, "STRIP", 2);

  // BUS pill.
  const int bus = static_cast<int>(std::lround(shared.get(P_BUS)));
  char busText[24] = "BUS OFF";
  if (bus > 0) std::snprintf(busText, sizeof(busText), "BUS %c", 'A' + std::min(bus - 1, 7));
  cairo_new_path(cr);
  roundRect(cr, 1010, 20, 96, 22, 11.0);
  setRgb(cr, bus > 0 ? kStripSkin.btnOn : kStripSkin.btnOff);
  cairo_fill_preserve(cr);
  setRgb(cr, bus > 0 ? mixc(kStripSkin.btnOn, rgb(0, 0, 0), 0.35)
                     : mixc(kStripSkin.btnOff, kStripSkin.legend, 0.25));
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  text(cr, impl_->font, 1058, 35, 9.2,
       bus > 0 ? kStripSkin.btnTextOn : kStripSkin.btnText, busText, 0);

  // OS pill.
  const int os = static_cast<int>(std::lround(shared.get(P_OVERSAMPLE)));
  const char* osText = os == 0 ? "OS OFF" : (os == 1 ? "OS 2x" : "OS 4x");
  cairo_new_path(cr);
  roundRect(cr, 1010, 45, 96, 21, 10.0);
  setRgb(cr, kStripSkin.btnOff);
  cairo_fill_preserve(cr);
  setRgb(cr, mixc(kStripSkin.btnOff, kStripSkin.legend, 0.25));
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  text(cr, impl_->font, 1058, 59.5, 9.0, kStripSkin.btnText, osText, 0);
}

void Panel::drawStrip(cairo_t* cr, const Shared& shared, PanelState& state) {
  (void)state;
  cairo_new_path(cr);
  roundRect(cr, kStrip.x, kStrip.y, kStrip.w, kStrip.h, 8.0);
  cairo_pattern_t* pat = cairo_pattern_create_linear(0, kStrip.y, 0, kStrip.y + kStrip.h);
  cairo_pattern_add_color_stop_rgb(pat, 0.0, 0.135, 0.155, 0.20);
  cairo_pattern_add_color_stop_rgb(pat, 0.5, 0.085, 0.098, 0.128);
  cairo_pattern_add_color_stop_rgb(pat, 1.0, 0.055, 0.063, 0.083);
  cairo_set_source(cr, pat);
  cairo_fill_preserve(cr);
  cairo_pattern_destroy(pat);
  setRgb(cr, rgb(0.24, 0.28, 0.35));
  cairo_set_line_width(cr, 1.2);
  cairo_stroke(cr);

  for (const Impl::StripSection& sec : impl_->stripSections) {
    cairo_new_path(cr);
    roundRect(cr, sec.r.x, sec.r.y, sec.r.w, sec.r.h, 5.0);
    cairo_pattern_t* sp = cairo_pattern_create_linear(0, sec.r.y, 0, sec.r.y + sec.r.h);
    cairo_pattern_add_color_stop_rgb(sp, 0.0, 0.135, 0.155, 0.20);
    cairo_pattern_add_color_stop_rgb(sp, 1.0, 0.075, 0.088, 0.115);
    cairo_set_source(cr, sp);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(sp);
    setRgb(cr, rgb(0.24, 0.27, 0.33), 0.9);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    text(cr, impl_->font, sec.r.x + 7, sec.r.y + 11.5, 8.8,
         kStripSkin.accent, sec.title.c_str(), 2);
  }
  drawStripHeader(cr, shared);
  drawMeters(cr, impl_->meterRect, shared);
}

void Panel::drawMeters(cairo_t* cr, const Rect& r, const Shared& shared) {
  if (r.w <= 4.0) return;
  cairo_new_path(cr);
  roundRect(cr, r.x, r.y, r.w, r.h, 5.0);
  setRgb(cr, rgb(0.055, 0.065, 0.085));
  cairo_fill_preserve(cr);
  setRgb(cr, rgb(0.20, 0.23, 0.29), 0.8);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  const float comp = shared.compGrDb.load(std::memory_order_relaxed);
  const float gate = shared.gateGrDb.load(std::memory_order_relaxed);
  const float deess = shared.deessGrDb.load(std::memory_order_relaxed);
  const float outL = shared.outPeakLDb.load(std::memory_order_relaxed);
  const float outR = shared.outPeakRDb.load(std::memory_order_relaxed);
  const struct {
    const char* label;
    float value;
    float full;
    bool peak;
    Rgb colour;
  } rows[5] = {{"COMP", comp, 20.0f, false, kStripSkin.accent},
               {"GATE", gate, 40.0f, false, rgb(0.47, 0.78, 0.42)},
               {"DE-ESS", deess, 24.0f, false, rgb(0.38, 0.58, 0.86)},
               {"OUT L", outL, 0.0f, true, kStripSkin.accent},
               {"OUT R", outR, 0.0f, true, kStripSkin.accent}};
  const double rowH = (r.h - 8.0) / 5.0;
  for (int i = 0; i < 5; ++i) {
    const double y = r.y + 4.0 + i * rowH;
    text(cr, impl_->font, r.x + 6, y + rowH * 0.66, 7.2, kStripSkin.legendDim,
         rows[i].label, 2);
    const double bx = r.x + 46;
    const double bw = r.w - 52;
    cairo_new_path(cr);
    roundRect(cr, bx, y + rowH * 0.22, bw, std::max(4.0, rowH * 0.52), 2.0);
    setRgb(cr, rgb(0.11, 0.125, 0.155));
    cairo_fill(cr);
    double f = 0.0;
    if (rows[i].peak) {
      f = clamp01((rows[i].value + 60.0f) / 72.0f);
    } else {
      f = clamp01(rows[i].value / rows[i].full);
    }
    if (f > 0.004) {
      cairo_new_path(cr);
      roundRect(cr, bx, y + rowH * 0.22, bw * f, std::max(4.0, rowH * 0.52), 2.0);
      setRgb(cr, rows[i].colour);
      cairo_fill(cr);
    }
  }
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
  const Rect box{364, 610, 400, 40};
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
  rebuildLayout(shared, state);
  cairo_save(cr);
  drawFace(cr);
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
  (void)x;
  if (state.dragParam < 0) return false;
  rebuildLayout(shared, state);
  const Cell* c = nullptr;
  for (const Cell& cell : impl_->cells) {
    if (static_cast<int>(cell.param) == state.dragParam &&
        (cell.kind == CellKind::Knob || cell.kind == CellKind::Fader ||
         cell.kind == CellKind::VFader)) {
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
  const double perPixel = s.stepped ? 1.0 / 18.0 : (s.max - s.min) / 200.0;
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
  if (c->kind == CellKind::Toggle) {
    shared.set(c->param, shared.get(c->param) > 0.5 ? 0.0 : 1.0);
    return true;
  }
  if (c->kind == CellKind::Select) {
    cycleSelect(shared, c->param, dir);
    return true;
  }
  if (c->kind == CellKind::Knob || c->kind == CellKind::Fader ||
      c->kind == CellKind::VFader) {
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

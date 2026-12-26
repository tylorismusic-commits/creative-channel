// Creative Channel Suite — REAPER TCP/MCP embedded layout
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Geometry-only layout for the mixer-strip view, built from the same picks
// and bay blocks as the editor: COLOUR MODULE (input + colour + de-esser /
// THD), COMPRESSOR MODULE (compressor + gate), EQUALISER MODULE and OUTPUT.
// Wide slots (>= 140 px) use three columns per knob row; narrow mixer strips
// use one large control per row with label and live value beside it and a
// scrollable virtual height.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <initializer_list>
#include <string>
#include <vector>

#include "params.hpp"
#include "ui/skins.hpp"

namespace ccs::embed {

enum class Kind { Knob, Pill, Fader };
constexpr double kListThreshold = 140.0;

struct Cell {
  Kind kind = Kind::Knob;
  uint32_t param = 0;
  std::string label;
  bool picker = false;
  int bay = -1;  // 0 colour, 1 comp, 2 eq (skin + picker bay), -1 strip
  double x = 0.0, y = 0.0, w = 0.0, h = 0.0;
};
struct Section {
  std::string title;
  int skin = -1;  // 0 colour, 1 comp, 2 eq, -1 strip
  double x = 0.0, y = 0.0, w = 0.0, h = 0.0;
};
struct Rect {
  double x = 0.0, y = 0.0, w = 0.0, h = 0.0;
};
struct Layout {
  double width = 0.0, height = 0.0, pad = 0.0;
  double headY = 0.0, headH = 0.0;
  double boxX = 0.0, boxW = 0.0, secHeadH = 16.0;
  bool listMode = false;
  Rect powerRect, busRect, meterRect;
  std::vector<Cell> cells;
  std::vector<Section> sections;
};

inline double clampd(double v, double lo, double hi) {
  return std::max(lo, std::min(v, hi));
}

inline std::string up(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  }
  return s;
}

inline std::string repl(std::string s, const char* from, const char* to) {
  const std::string f = from;
  size_t pos = 0;
  while ((pos = s.find(f, pos)) != std::string::npos) {
    s.replace(pos, f.size(), to);
    pos += std::char_traits<char>::length(to);
  }
  return s;
}

// Short legends for the EQ bay controls, matching the editor.
inline std::string shortEqLabel(uint32_t param) {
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
  if (param >= P_EQ_BASE + 74 && param <= P_EQ_BASE + 93) {
    static const char* kBand[5] = {"Mode", "Freq", "Gain", "Shelf", "BW"};
    return kBand[(param - (P_EQ_BASE + 74)) % 5];
  }
  if (s.rfind("Band ", 0) == 0 && s.size() > 7 && s[5] >= '1' && s[5] <= '4') {
    s = s.substr(7);
  }
  s = repl(s, "High Pass Filter", "HPF");
  s = repl(s, "Low Pass Filter", "LPF");
  s = repl(s, "Frequency", "Freq");
  s = repl(s, "Bandwidth", "BW");
  return s;
}

inline std::string fixedLabel(uint32_t p) {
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

inline bool isTogglePill(uint32_t p) {
  if (p == P_COLOR_AMOUNT) return false;
  const ParamSpec& s = spec(p);
  if (s.toggled) return true;
  return s.stepped && s.labels.count == 2;
}

inline bool isSelectPill(uint32_t p) {
  if (isTogglePill(p)) return false;
  const ParamSpec& s = spec(p);
  return s.stepped && (s.labels.count > 2 || (s.labels.count == 0 && s.max - s.min > 1.5));
}

struct RowItem {
  uint32_t param = 0;
  std::string label;
  bool picker = false;
  int bay = -1;
};

inline RowItem knob(uint32_t p, std::string l, int bay) {
  return {p, std::move(l), false, bay};
}
inline RowItem pill(uint32_t p, std::string l, int bay) {
  return {p, std::move(l), false, bay};
}
inline RowItem picker(uint32_t p, std::string l, int bay) {
  return {p, std::move(l), true, bay};
}

inline Layout buildLayout(double W, double viewH, const Shared& s) {
  Layout L;
  L.width = W;
  L.listMode = W < kListThreshold;
  const bool list = L.listMode;
  L.pad = clampd(W * 0.035, 3.0, 9.0);
  L.boxX = L.pad;
  L.boxW = std::max(10.0, W - 2.0 * L.pad - (list ? 10.0 : 0.0));
  L.headY = L.pad * 0.6;
  L.headH = clampd(W * 0.11, 22.0, 32.0);
  L.powerRect = {L.boxX, L.headY, L.headH, L.headH};
  {
    const double bh = clampd(L.headH * 0.62, 14.0, 20.0);
    const double bw = clampd(L.boxW * 0.34, 38.0, 56.0);
    L.busRect = {L.boxX + L.boxW - bw, L.headY + (L.headH - bh) * 0.5, bw, bh};
  }

  const double boxPad = clampd(W * 0.02, 1.5, 3.0);
  const double cx = L.boxX + boxPad;
  const double cw = L.boxW - 2.0 * boxPad;
  const double secHeadH = clampd(W * 0.075, 13.0, 17.0);
  L.secHeadH = secHeadH;
  const double pillH = list ? clampd(W * 0.23, 19.0, 24.0)
                            : clampd(W * 0.13, 17.0, 23.0);
  const double rowGap = clampd(W * 0.014, 1.0, 2.5);
  const double sectionGap = clampd(W * 0.025, 2.0, 4.0);
  const double knobH = list ? clampd(W * 0.40, 30.0, 42.0)
                            : clampd(W * 0.15, 46.0, 58.0);
  const double faderMin = clampd(W * 1.25, 80.0, 150.0);
  const int cols = list ? 1 : (W < 215.0 ? 2 : 3);
  const double colGap = clampd(W * 0.012, 1.0, 2.5);
  const double cellW = (cw - colGap * (cols - 1)) / cols;

  double y = L.headY + L.headH + L.pad * 0.6;
  auto section = [&](const char* title, int skin) {
    Section sec;
    sec.title = title;
    sec.skin = skin;
    sec.x = L.boxX;
    sec.y = y;
    sec.w = L.boxW;
    L.sections.push_back(sec);
    y += secHeadH + 4.0;
  };
  auto endSection = [&]() {
    L.sections.back().h = y - L.sections.back().y + boxPad;
    y = L.sections.back().y + L.sections.back().h + sectionGap;
  };
  auto pills = [&](std::vector<RowItem> all) {
    const double gap = clampd(W * 0.008, 1.0, 2.0);
    size_t pos = 0;
    const size_t maxPerRow = list ? (W < 112.0 ? 1 : 2) : all.size();
    while (pos < all.size()) {
      size_t rowN = all.size() - pos;
      if (list && rowN > maxPerRow) rowN = maxPerRow;
      const double pw = (cw - gap * (rowN - 1)) / rowN;
      for (size_t i = 0; i < rowN; ++i) {
        const RowItem& it = all[pos + i];
        Cell c;
        c.kind = Kind::Pill;
        c.param = it.param;
        c.label = it.label;
        c.picker = it.picker;
        c.bay = it.bay;
        c.x = cx + i * (pw + gap);
        c.y = y;
        c.w = pw;
        c.h = pillH;
        L.cells.push_back(std::move(c));
      }
      y += pillH + rowGap;
      pos += rowN;
    }
  };
  auto knobs = [&](const std::vector<RowItem>& items) {
    const int n = static_cast<int>(items.size());
    const int rows = (n + cols - 1) / cols;
    for (int i = 0; i < n; ++i) {
      const int col = i % cols;
      const int row = i / cols;
      Cell c;
      c.kind = Kind::Knob;
      c.param = items[static_cast<size_t>(i)].param;
      c.label = items[static_cast<size_t>(i)].label;
      c.bay = items[static_cast<size_t>(i)].bay;
      c.x = cx + col * (cellW + colGap);
      c.y = y + row * (knobH + rowGap);
      c.w = cellW;
      c.h = knobH;
      L.cells.push_back(std::move(c));
    }
    y += rows * (knobH + rowGap);
  };

  const int colour = s.colourModel();
  const int comp = s.compModel();
  const int eq = s.eqModel();

  // 1. COLOUR MODULE: picker, input/polarity/colour in, input knob + colour
  //    model controls.  Skin follows the colour model.
  section("COLOUR", 0);
  pills({picker(P_COLOR_MODEL, "Colour", 0)});
  pills({pill(P_POLARITY, "Polarity", 0), pill(P_COLOUR_IN, "Colour In", 0)});
  {
    std::vector<RowItem> k;
    k.push_back(knob(P_INPUT, "Input", 0));
    const BayControls bc = kColourModelControlParams[colour];
    for (int i = 0; i < bc.count; ++i) {
      k.push_back(knob(bc.items[i].param, bc.items[i].label, 0));
    }
    knobs(k);
  }
  endSection();

  // 2. DE-ESSER / THD (part of the COLOUR module, same skin).
  section("DE-ESSER / THD", 0);
  pills({pill(P_DEESS_IN, "De-Ess", 0), pill(P_DEESS_LISTEN, "Listen", 0),
         pill(P_THD, "THD", 0)});
  knobs({knob(P_DEESS_SENS, "Sens", 0), knob(P_DEESS_MIX, "Mix", 0),
         knob(P_DEESS_FREQ, "Freq", 0)});
  endSection();

  // 3. COMPRESSOR MODULE: picker, comp in (+ auto where it applies) and the
  //    comp model's controls; toggle controls (Channel 4 Comp FAST ATK /
  //    REL) render as pills like COMP IN.
  section("COMPRESSOR", 1);
  pills({picker(P_COMP_MODEL, "Comp", 1)});
  {
    std::vector<RowItem> toggles;
    toggles.push_back(pill(P_COMP_IN, "Comp In", 1));
    if (comp != 11) toggles.push_back(pill(P_COMP_AUTO, "Auto", 1));
    std::vector<RowItem> k;
    const BayControls bc = kCompModelControlParams[comp];
    for (int i = 0; i < bc.count; ++i) {
      const uint32_t p = bc.items[i].param;
      if (p == P_COMP_AUTO || p == P_COMP_IN) continue;
      if (isTogglePill(p)) {
        toggles.push_back(pill(p, bc.items[i].label, 1));
      } else {
        k.push_back({p, bc.items[i].label, false, 1});
      }
    }
    pills(toggles);
    knobs(k);
  }
  endSection();

  // 4. GATE (bottom of the COMPRESSOR module, same skin).
  section("GATE", 1);
  pills({pill(P_GATE_IN, "Gate In", 1), pill(P_GATE_FAST, "F.Atk", 1),
         pill(P_GATE_MODE, "Mode", 1)});
  knobs({knob(P_GATE_THRESHOLD, "Thresh", 1), knob(P_GATE_RANGE, "Range", 1),
         knob(P_GATE_RELEASE, "Release", 1), knob(P_GATE_HOLD, "Hold", 1)});
  endSection();

  // 5. EQUALISER MODULE: picker and the picked EQ model's own controls.
  section("EQUALISER", 2);
  pills({picker(P_EQ_TYPE, "EQ", 2)});
  {
    std::vector<RowItem> k;
    // Same hardware-grouped blocks as the editor (console EQs HF-first, etc.).
    for (int b = 0; b < 7 && ui::kEqBlocks[eq][b].title; ++b) {
      const ui::BlockDef& blk = ui::kEqBlocks[eq][b];
      if (eq == 0) {
        // Graphic 10: 16 kHz at the top down to 31 Hz, like the editor.
        for (int i = blk.n - 1; i >= 0; --i) {
          k.push_back(knob(blk.p[i], shortEqLabel(blk.p[i]), 2));
        }
      } else {
        for (int i = 0; i < blk.n; ++i) {
          k.push_back(knob(blk.p[i], shortEqLabel(blk.p[i]), 2));
        }
      }
    }
    knobs(k);
  }
  endSection();

  // 6. FILTERS / ROUTING (end-strip controls, strip skin): HPF/LPF/EQ mix
  //    have their own section instead of crowding the EQ module.
  section("FILTERS / ROUTING", -1);
  pills({pill(P_EQ_IN, "EQ In", -1), pill(P_DYN_POST, "Dyn Post", -1)});
  knobs({knob(P_HPF, "HPF", -1), knob(P_LPF, "LPF", -1),
         knob(P_EQ_MIX, "EQ Mix", -1)});
  endSection();

  // 7. OUTPUT: os/limit pills, fader and meter bay.
  {
    const double pad = L.pad;
    const double bodyTop = y;
    const double outStripsH = 2.0 * (pillH + rowGap);
    const double fixed = secHeadH + boxPad * 0.5 + outStripsH + pad;
    double faderH = faderMin;
    const double natural = bodyTop + fixed + faderMin + pad;
    if (viewH > natural) {
      faderH += std::min(viewH - natural, 600.0);
    }
    section("OUTPUT", -1);
    pills({pill(P_OVERSAMPLE, "Os", -1), pill(P_LIMITER_ON, "Limit", -1)});
    Cell f;
    f.kind = Kind::Fader;
    f.param = P_OUTPUT;
    f.label = "Output";
    f.bay = -1;
    f.x = cx;
    f.y = y;
    f.w = cw * 0.50;
    f.h = faderH;
    L.cells.push_back(std::move(f));
    const double mg = clampd(W * 0.02, 1.5, 4.0);
    L.meterRect = {cx + cw * 0.50 + mg, y, cw * 0.50 - mg, faderH};
    y += faderH + rowGap;
    endSection();
    y += pad;
  }

  L.height = std::max(y, viewH);
  return L;
}

} // namespace ccs::embed

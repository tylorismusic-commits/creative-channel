// Creative Channel Suite — REAPER TCP/MCP embedded layout
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Geometry-only layout for the mixer-strip view, built from the picks in the
// Shared parameters so the embedded strip always shows the active colour,
// compressor and EQ models.  Wide slots (>= 140 px) use three columns per
// knob row; narrow mixer strips use one large control per row with label and
// live value beside it and a scrollable virtual height.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "params.hpp"

namespace ccs::embed {

enum class Kind { Knob, Pill, Fader };
constexpr double kListThreshold = 140.0;

struct Cell {
  Kind kind = Kind::Knob;
  uint32_t param = 0;
  const char* label = "";
  bool picker = false;
  int bay = -1;
  double x = 0.0, y = 0.0, w = 0.0, h = 0.0;
};
struct Section {
  const char* title = "";
  double x = 0.0, y = 0.0, w = 0.0, h = 0.0;
};
struct Rect {
  double x = 0.0, y = 0.0, w = 0.0, h = 0.0;
};
struct Layout {
  double width = 0.0, height = 0.0, pad = 0.0;
  double headY = 0.0, headH = 0.0;
  double boxX = 0.0, boxW = 0.0;
  bool listMode = false;
  Rect powerRect, busRect, meterRect;
  std::vector<Cell> cells;
  std::vector<Section> sections;
};

inline double clampd(double v, double lo, double hi) {
  return std::max(lo, std::min(v, hi));
}

struct Item {
  uint32_t param;
  const char* label;
  bool picker = false;
  int bay = -1;
};

inline Item knob(uint32_t p, const char* l) { return {p, l, false, -1}; }
inline Item pill(uint32_t p, const char* l) { return {p, l, false, -1}; }
inline Item picker(uint32_t p, const char* l, int bay) { return {p, l, true, bay}; }

inline Layout buildLayout(double W, double viewH, const Shared& s) {
  Layout L;
  L.width = W;
  L.listMode = W < kListThreshold;
  const bool list = L.listMode;
  L.pad = clampd(W * 0.035, 3.0, 9.0);
  L.boxX = L.pad;
  // In the narrow column reserve a gutter for the scrollbar so labels never
  // sit underneath it.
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
  const double secHeadH = clampd(W * 0.07, 11.0, 15.0);
  const double pillH = list ? clampd(W * 0.20, 16.0, 22.0) : clampd(W * 0.13, 15.0, 22.0);
  const double rowGap = clampd(W * 0.014, 1.0, 2.5);
  const double sectionGap = clampd(W * 0.025, 2.0, 4.0);
  const double knobH = list ? clampd(W * 0.40, 30.0, 42.0)
                            : clampd(W * 0.135, 34.0, 54.0);
  const double faderMin = clampd(W * 1.05, 64.0, 120.0);
  const int cols = list ? 1 : 3;
  const double colGap = clampd(W * 0.012, 1.0, 2.5);
  const double cellW = (cw - colGap * (cols - 1)) / cols;

  double y = L.headY + L.headH + L.pad * 0.6;
  auto section = [&](const char* title) {
    Section sec;
    sec.title = title;
    sec.x = L.boxX;
    sec.y = y;
    sec.w = L.boxW;
    sec.h = 0.0;
    L.sections.push_back(sec);
    y += secHeadH + boxPad * 0.5;
  };
  auto endSection = [&]() {
    L.sections.back().h = y - L.sections.back().y + boxPad;
    y = L.sections.back().y + L.sections.back().h + sectionGap;
  };
  auto pills = [&](std::initializer_list<Item> items) {
    const double gap = clampd(W * 0.008, 1.0, 2.0);
    std::vector<Item> all(items);
    // Narrow column: never squeeze more than two pills into a row.
    size_t pos = 0;
    while (pos < all.size()) {
      size_t rowN = all.size() - pos;
      if (list && rowN > 2) rowN = 2;
      const double pw = (cw - gap * (rowN - 1)) / rowN;
      for (size_t i = 0; i < rowN; ++i) {
        const Item& it = all[pos + i];
        L.cells.push_back({Kind::Pill, it.param, it.label, it.picker, it.bay,
                           cx + i * (pw + gap), y, pw, pillH});
      }
      y += pillH + rowGap;
      pos += rowN;
    }
  };
  auto knobs = [&](const std::vector<Item>& items) {
    const int n = static_cast<int>(items.size());
    const int rows = (n + cols - 1) / cols;
    for (int i = 0; i < n; ++i) {
      const int col = i % cols;
      const int row = i / cols;
      L.cells.push_back({Kind::Knob, items[static_cast<size_t>(i)].param,
                         items[static_cast<size_t>(i)].label, false,
                         items[static_cast<size_t>(i)].bay,
                         cx + col * (cellW + colGap),
                         y + row * (knobH + rowGap), cellW, knobH});
    }
    y += rows * (knobH + rowGap);
  };

  const int colour = s.colourModel();
  const int comp = s.compModel();
  const int eq = s.eqModel();

  // INPUT / COLOUR
  section("INPUT / COLOUR");
  pills({picker(P_COLOR_MODEL, "COLOUR", 0)});
  pills({pill(P_COLOUR_IN, "COLOUR IN"), pill(P_POLARITY, "PHASE")});
  {
    std::vector<Item> k;
    k.push_back(knob(P_INPUT, "INPUT"));
    const BayControls bc = kColourModelControlParams[colour];
    for (int i = 0; i < bc.count; ++i) {
      k.push_back({bc.items[i].param, bc.items[i].label, false, 0});
    }
    knobs(k);
  }
  endSection();

  // GATE
  section("GATE");
  knobs({knob(P_GATE_THRESHOLD, "THRESH"), knob(P_GATE_RANGE, "RANGE"),
         knob(P_GATE_RELEASE, "RELEASE"), knob(P_GATE_HOLD, "HOLD")});
  pills({pill(P_GATE_IN, "GATE"), pill(P_GATE_FAST, "F.ATK"),
         pill(P_GATE_MODE, "MODE")});
  endSection();

  // COMPRESSOR
  section("COMPRESSOR");
  pills({picker(P_COMP_MODEL, "COMP", 1)});
  pills({pill(P_COMP_IN, "COMP IN"), pill(P_COMP_AUTO, "AUTO")});
  {
    std::vector<Item> k;
    const BayControls bc = kCompModelControlParams[comp];
    for (int i = 0; i < bc.count; ++i) {
      if (bc.items[i].param == P_COMP_AUTO) continue;  // already in the strip
      k.push_back({bc.items[i].param, bc.items[i].label, false, 1});
    }
    knobs(k);
  }
  endSection();

  // DE-ESS / THD
  section("DE-ESS / THD");
  knobs({knob(P_DEESS_SENS, "SENS"), knob(P_DEESS_MIX, "MIX"),
         knob(P_DEESS_FREQ, "FREQ")});
  pills({pill(P_DEESS_IN, "DE-ESS"), pill(P_DEESS_LISTEN, "LISTEN"),
         pill(P_THD, "THD")});
  endSection();

  // EQUALISER
  section("EQUALISER");
  pills({picker(P_EQ_TYPE, "EQ", 2)});
  pills({pill(P_EQ_IN, "EQ IN")});
  {
    std::vector<Item> k;
    k.push_back(knob(P_HPF, "HPF"));
    k.push_back(knob(P_LPF, "LPF"));
    k.push_back(knob(P_EQ_MIX, "EQ MIX"));
    const ParamSpec* first = &kEqSpecs[static_cast<size_t>(kEqModelFirst[eq])];
    const int count = kEqModelControls[eq];
    for (int i = 0; i < count; ++i) {
      k.push_back({P_EQ_BASE + static_cast<uint32_t>(kEqModelFirst[eq] + i),
                   first[i].name, false, 2});
    }
    knobs(k);
  }
  endSection();

  // OUTPUT: fader stretches to fill a taller slot.
  {
    const double pad = L.pad;
    const double bodyTop = y;
    const double fixedOutput = secHeadH + boxPad * 0.5 + 2.0 * (pillH + rowGap) + pad;
    double faderH = faderMin;
    const double natural = bodyTop + fixedOutput + faderMin + pad;
    if (viewH > natural) {
      faderH += std::min(viewH - natural, 400.0);
    }
    section("OUTPUT");
    L.cells.push_back({Kind::Fader, P_OUTPUT, "OUTPUT", false, -1, cx, y,
                       cw * 0.46, faderH});
    const double mg = clampd(W * 0.02, 1.5, 4.0);
    L.meterRect = {cx + cw * 0.46 + mg, y, cw * 0.54 - mg, faderH};
    y += faderH + rowGap;
    pills({pill(P_DYN_POST, "DYN POST"), pill(P_LIMITER_ON, "LIMIT"),
           pill(P_OVERSAMPLE, "OS")});
    endSection();
    y += pad;
  }

  L.height = std::max(y, viewH);
  return L;
}

} // namespace ccs::embed

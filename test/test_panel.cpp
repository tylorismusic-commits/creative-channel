// Creative Channel Suite — editor panel interaction test
// SPDX-License-Identifier: GPL-3.0-or-later
#include <cairo.h>

#include <cmath>
#include <cstdio>
#include <string>

#include "params.hpp"
#include "ui/geometry.hpp"
#include "ui/panel.hpp"

using namespace ccs;
using namespace ccs::ui;

static int gFailures = 0;
#define CHECK(cond, msg)                                              \
  do {                                                                \
    if (!(cond)) {                                                    \
      std::printf("FAIL %s:%d: %s (%s)\n", __FILE__, __LINE__, #cond, \
                  msg);                                               \
      ++gFailures;                                                    \
    }                                                                 \
  } while (0)

int main(int argc, char** argv) {
  const std::string fontDir = argc > 1 ? argv[1] : "assets/fonts";
  Shared s;
  PanelState state;
  Panel panel;
  panel.loadFont(fontDir);
  cairo_surface_t* surf = cairo_image_surface_create(
      CAIRO_FORMAT_ARGB32,
      static_cast<int>(kBaseWidth), static_cast<int>(kBaseHeight));
  cairo_t* cr = cairo_create(surf);
  panel.draw(cr, s, state);

  // Open the colour picker sheet and choose Reel (index 5).
  CHECK(panel.mouseDown(s, state, 600.0, 72.0, 1), "open colour picker");
  CHECK(state.openPicker == 0, "colour sheet open");
  panel.draw(cr, s, state);
  // Sheet geometry: x 100, y 104, header 40, row height 26 -> row 5 centre.
  const double rowY = 104.0 + 40.0 + 5.0 * 26.0 + 13.0;
  CHECK(panel.mouseDown(s, state, 300.0, rowY, 1), "click Reel row");
  CHECK(state.openPicker == -1, "sheet closed after pick");
  CHECK(s.colourModel() == 5, "colour model is Reel");
  panel.draw(cr, s, state);

  // Reel's first colour control is its Type selector: a click cycles it from
  // Reel (0) to Cassette (1) via the shared P_COLOR_AMOUNT slot.
  CHECK(s.get(P_COLOR_AMOUNT) < 0.5, "Reel type starts at Reel");
  // First control of the colour bay: x = 214, y = 98, w = 522/5.
  CHECK(panel.mouseDown(s, state, 214.0 + 50.0, 98.0 + 14.0, 1),
        "click Reel type pill");
  CHECK(s.get(P_COLOR_AMOUNT) > 0.5, "Reel type cycled to Cassette");

  // Drag the INPUT knob upward: value increases.
  const double inputBefore = s.get(P_INPUT);
  CHECK(panel.mouseDown(s, state, 60.0, 104.0, 1), "grab input knob");
  CHECK(panel.mouseMove(s, state, 60.0, 54.0), "drag input knob");
  CHECK(panel.mouseUp(state), "release input knob");
  CHECK(s.get(P_INPUT) > inputBefore + 0.05, "input knob increased");

  // Toggle POLARITY.
  CHECK(panel.mouseDown(s, state, 148.0, 96.0, 1), "click polarity");
  CHECK(s.get(P_POLARITY) > 0.5, "polarity on");

  // Gate mode selector cycles Expander -> Gate (default Gate, so 1 -> 2).
  CHECK(panel.mouseDown(s, state, 660.0, 250.0, 1), "click gate mode");
  CHECK(static_cast<int>(s.get(P_GATE_MODE) + 0.5) == 2,
        "gate mode cycled to Ducker");

  // Right-click typed entry on the input knob: -6 dB.
  CHECK(panel.mouseDown(s, state, 60.0, 104.0, 3), "right-click input");
  CHECK(state.editParam == static_cast<int>(P_INPUT), "edit field opened");
  for (int i = 0; i < 12; ++i) panel.key(s, state, 8);  // clear old text
  for (char ch : std::string("-6 dB")) panel.key(s, state, ch);
  CHECK(panel.key(s, state, 13), "enter commits typed value");
  CHECK(state.editParam == -1, "edit field closed");
  CHECK(std::fabs(s.get(P_INPUT) - (12.0 / 36.0)) < 0.01,
        "typed -6 dB stored as normalised input");

  // Open the EQ picker and choose API 550A (index 6), then verify its panel
  // is laid out and a control can be dragged.
  CHECK(panel.mouseDown(s, state, 600.0, 679.0, 1), "open EQ picker");
  CHECK(state.openPicker == 2, "EQ sheet open");
  panel.draw(cr, s, state);
  const double eqRowY = 316.0 + 40.0 + 6.0 * 38.0 + 19.0;
  CHECK(panel.mouseDown(s, state, 300.0, eqRowY, 1), "click API 550A row");
  CHECK(s.eqModel() == 6, "EQ model is API 550A");
  panel.draw(cr, s, state);
  // API 550A's controls are stepped, so its panel is all pills: clicking the
  // second control (LF Gain) cycles to the next gain step.
  const double before = s.get(P_EQ_BASE + kEqModelFirst[6] + 1);
  CHECK(panel.mouseDown(s, state, 22.0 + 180.0, 750.0 + 14.0, 1),
        "click 550A stepped control");
  CHECK(std::fabs(s.get(P_EQ_BASE + kEqModelFirst[6] + 1) - before) > 0.001,
        "550A stepped control changed");

  // Typed entry Escape cancels without changing the value.
  CHECK(panel.mouseDown(s, state, 60.0, 104.0, 3), "right-click input again");
  panel.key(s, state, '9');
  CHECK(panel.key(s, state, 27), "escape cancels");
  CHECK(state.editParam == -1, "edit closed after escape");

  cairo_destroy(cr);
  cairo_surface_destroy(surf);
  if (gFailures == 0) {
    std::printf("creative-channel panel tests: all passed\n");
    return 0;
  }
  std::printf("creative-channel panel tests: %d failure(s)\n", gFailures);
  return 1;
}

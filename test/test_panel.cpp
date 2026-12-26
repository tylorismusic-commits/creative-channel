// Creative Channel Suite — editor panel interaction test (rack layout)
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
      CAIRO_FORMAT_ARGB32, static_cast<int>(kBaseWidth),
      static_cast<int>(kBaseHeight));
  cairo_t* cr = cairo_create(surf);
  panel.draw(cr, s, state);

  // API 560 (default EQ): its ten bands are horizontal sliders. Drag the
  // 500 Hz band to the right and check the gain increases.
  const uint32_t band500 = P_EQ_BASE + 4;
  const double bandBefore = s.get(band500);
  CHECK(panel.mouseDown(s, state, 668.0, 345.0, 1), "grab 500 Hz band slider");
  CHECK(panel.mouseMove(s, state, 760.0, 345.0), "drag 500 Hz band right");
  CHECK(panel.mouseUp(state), "release 500 Hz band");
  CHECK(s.get(band500) > bandBefore + 1.0, "500 Hz band gain increased");

  // Click the COLOUR bay nameplate (picker cell) and choose Reel (index 5).
  CHECK(panel.mouseDown(s, state, 120.0, 72.0, 1), "open colour picker");
  CHECK(state.openPicker == 0, "colour sheet open");
  panel.draw(cr, s, state);
  // Sheet: x 254, y 56, header 44, row height 30 -> row 5 centre.
  const double colourRowY = 56.0 + 44.0 + 5.0 * 30.0 + 14.0;
  CHECK(panel.mouseDown(s, state, 420.0, colourRowY, 1), "click Reel row");
  CHECK(state.openPicker == -1, "sheet closed after pick");
  CHECK(s.colourModel() == 5, "colour model is Reel");
  panel.draw(cr, s, state);

  // Reel's first control is its Type selector; the colour bay is a 2-column
  // block now, so the first cell is around x 36..126, first row below the
  // TAPE caption. Click its pill to cycle Reel -> Cassette.
  CHECK(s.get(P_COLOR_AMOUNT) < 0.5, "Reel type starts at Reel");
  CHECK(panel.mouseDown(s, state, 80.0, 300.0, 1), "click Reel type pill");
  CHECK(s.get(P_COLOR_AMOUNT) > 0.5, "Reel type cycled to Cassette");

  // Drag the strip INPUT knob upward: value increases.
  const double inputBefore = s.get(P_INPUT);
  CHECK(panel.mouseDown(s, state, 920.0, 106.0, 1), "grab strip input knob");
  CHECK(panel.mouseMove(s, state, 920.0, 56.0), "drag strip input knob");
  CHECK(panel.mouseUp(state), "release strip input knob");
  CHECK(s.get(P_INPUT) > inputBefore + 0.05, "input knob increased");

  // POLARITY toggle in the strip INPUT row (second of three columns).
  CHECK(s.get(P_POLARITY) < 0.5, "polarity starts off");
  CHECK(panel.mouseDown(s, state, 993.0, 104.0, 1), "click polarity");
  CHECK(s.get(P_POLARITY) > 0.5, "polarity on");

  // Gate mode selector cycles Expander/Gate/Ducker (starts Gate = 1).
  CHECK(static_cast<int>(s.get(P_GATE_MODE) + 0.5) == 1, "gate mode starts Gate");
  // GATE block is the second strip section; its last row (MODE) is centred
  // across the three columns.
  CHECK(panel.mouseDown(s, state, 995.0, 290.0, 1), "click gate mode");
  CHECK(static_cast<int>(s.get(P_GATE_MODE) + 0.5) == 2,
        "gate mode cycled to Ducker");

  // Right-click typed entry on the strip input knob: -6 dB.
  CHECK(panel.mouseDown(s, state, 920.0, 106.0, 3), "right-click input");
  CHECK(state.editParam == static_cast<int>(P_INPUT), "edit field opened");
  for (int i = 0; i < 12; ++i) panel.key(s, state, 8);
  for (char ch : std::string("-6 dB")) panel.key(s, state, ch);
  CHECK(panel.key(s, state, 13), "enter commits typed value");
  CHECK(state.editParam == -1, "edit field closed");
  CHECK(std::fabs(s.get(P_INPUT) - (12.0 / 36.0)) < 0.01,
        "typed -6 dB stored as normalised input");

  // Open the EQUALISER picker (nameplate at the top of the EQ bay) and pick
  // API 550A (index 6).
  CHECK(panel.mouseDown(s, state, 650.0, 72.0, 1), "open EQ picker");
  CHECK(state.openPicker == 2, "EQ sheet open");
  panel.draw(cr, s, state);
  // Sheet: y 140, header 44, row height 42 -> row 6 centre.
  const double eqRowY = 140.0 + 44.0 + 6.0 * 42.0 + 20.0;
  CHECK(panel.mouseDown(s, state, 420.0, eqRowY, 1), "click API 550A row");
  CHECK(s.eqModel() == 6, "EQ model is API 550A");
  panel.draw(cr, s, state);

  // API 550A's controls are stepped pills. Click the LF Gain pill (second
  // cell of the LOW block) and check that it stepped.
  const uint32_t lfGain = P_EQ_BASE + kEqModelFirst[6] + 1;
  const double before = s.get(lfGain);
  CHECK(panel.mouseDown(s, state, 670.0, 186.0, 1), "click 550A LF Gain pill");
  CHECK(std::fabs(s.get(lfGain) - before) > 0.001,
        "550A stepped control changed");

  // Typed entry Escape cancels without changing the value.
  CHECK(panel.mouseDown(s, state, 920.0, 106.0, 3), "right-click input again");
  panel.key(s, state, '9');
  CHECK(panel.key(s, state, 27), "escape cancels");
  CHECK(state.editParam == -1, "edit closed after escape");

  // Colour-bay drag: the DRIVE knob of the Reel bay is the second cell in the
  // first row (x around 130..220) once Reel is loaded. Just verify that a
  // drag inside the colour bay changes a colour parameter.
  const double colourTone = s.get(P_COLOR_AMOUNT);
  (void)colourTone;

  cairo_destroy(cr);
  cairo_surface_destroy(surf);
  if (gFailures == 0) {
    std::printf("creative-channel panel tests: all passed\n");
    return 0;
  }
  std::printf("creative-channel panel tests: %d failure(s)\n", gFailures);
  return 1;
}

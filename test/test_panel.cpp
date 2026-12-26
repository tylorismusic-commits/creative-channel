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

  // COLOUR module now carries INPUT: drag its INPUT knob upward.
  const double inputBefore = s.get(P_INPUT);
  CHECK(panel.mouseDown(s, state, 64.0, 150.0, 1), "grab colour-bay input knob");
  CHECK(panel.mouseMove(s, state, 64.0, 100.0), "drag colour-bay input knob");
  CHECK(panel.mouseUp(state), "release colour-bay input knob");
  CHECK(s.get(P_INPUT) > inputBefore + 0.05, "input knob increased");

  // POLARITY toggle (second control of the COLOUR INPUT block).
  CHECK(s.get(P_POLARITY) < 0.5, "polarity starts off");
  CHECK(panel.mouseDown(s, state, 127.0, 130.0, 1), "click polarity");
  CHECK(s.get(P_POLARITY) > 0.5, "polarity on");

  // Right-click typed entry on the INPUT knob: -6 dB.
  CHECK(panel.mouseDown(s, state, 64.0, 150.0, 3), "right-click input");
  CHECK(state.editParam == static_cast<int>(P_INPUT), "edit field opened");
  for (int i = 0; i < 12; ++i) panel.key(s, state, 8);
  for (char ch : std::string("-6 dB")) panel.key(s, state, ch);
  CHECK(panel.key(s, state, 13), "enter commits typed value");
  CHECK(state.editParam == -1, "edit field closed");
  CHECK(std::fabs(s.get(P_INPUT) - (12.0 / 36.0)) < 0.01,
        "typed -6 dB stored as normalised input");

  // GATE lives at the bottom of the COMPRESSOR module. Its MODE selector is
  // the third cell of the second gate row (Expander/Gate/Ducker; starts Gate).
  CHECK(static_cast<int>(s.get(P_GATE_MODE) + 0.5) == 1, "gate mode starts Gate");
  CHECK(panel.mouseDown(s, state, 420.0, 550.0, 1), "click gate mode");
  CHECK(static_cast<int>(s.get(P_GATE_MODE) + 0.5) == 2,
        "gate mode cycled to Ducker");

  // Click the COLOUR bay nameplate and choose Reel (index 5).
  CHECK(panel.mouseDown(s, state, 120.0, 72.0, 1), "open colour picker");
  CHECK(state.openPicker == 0, "colour sheet open");
  panel.draw(cr, s, state);
  const double colourRowY = 56.0 + 44.0 + 5.0 * 30.0 + 14.0;
  CHECK(panel.mouseDown(s, state, 420.0, colourRowY, 1), "click Reel row");
  CHECK(state.openPicker == -1, "sheet closed after pick");
  CHECK(s.colourModel() == 5, "colour model is Reel");
  panel.draw(cr, s, state);

  // Reel's first control is its Type selector; click its pill to cycle
  // Reel -> Cassette (first row of the TAPE block in the colour bay).
  CHECK(s.get(P_COLOR_AMOUNT) < 0.5, "Reel type starts at Reel");
  CHECK(panel.mouseDown(s, state, 80.0, 262.0, 1), "click Reel type pill");
  CHECK(s.get(P_COLOR_AMOUNT) > 0.5, "Reel type cycled to Cassette");

  // Open the EQUALISER picker and choose API 550A (index 6).
  CHECK(panel.mouseDown(s, state, 650.0, 72.0, 1), "open EQ picker");
  CHECK(state.openPicker == 2, "EQ sheet open");
  panel.draw(cr, s, state);
  const double eqRowY = 140.0 + 44.0 + 6.0 * 42.0 + 20.0;
  CHECK(panel.mouseDown(s, state, 420.0, eqRowY, 1), "click API 550A row");
  CHECK(s.eqModel() == 6, "EQ model is API 550A");
  panel.draw(cr, s, state);

  const uint32_t lfGain = P_EQ_BASE + kEqModelFirst[6] + 1;
  const double before = s.get(lfGain);
  CHECK(panel.mouseDown(s, state, 670.0, 186.0, 1), "click 550A LF Gain pill");
  CHECK(std::fabs(s.get(lfGain) - before) > 0.001,
        "550A stepped control changed");

  // Focus EQ (index 8): pick it and drag its LF Gain knob.
  CHECK(panel.mouseDown(s, state, 650.0, 72.0, 1), "open EQ picker 2");
  panel.draw(cr, s, state);
  const double focusRowY = 140.0 + 44.0 + 8.0 * 42.0 + 20.0;
  CHECK(panel.mouseDown(s, state, 420.0, focusRowY, 1), "click Focus EQ row");
  CHECK(s.eqModel() == 8, "EQ model is Focus EQ");
  panel.draw(cr, s, state);
  const double lfBefore = s.get(P_FEQ_LF_GAIN);
  CHECK(panel.mouseDown(s, state, 550.0, 205.0, 1), "grab Focus LF Gain");
  CHECK(panel.mouseMove(s, state, 550.0, 165.0), "drag Focus LF Gain");
  CHECK(panel.mouseUp(state), "release Focus LF Gain");
  CHECK(s.get(P_FEQ_LF_GAIN) > lfBefore + 0.05, "Focus LF Gain increased");

  // 4K EQ (index 9): pick it, click its EQ Type pill (Brown -> Black) and
  // drag its HPF knob from Off.
  CHECK(panel.mouseDown(s, state, 650.0, 72.0, 1), "open EQ picker 3");
  panel.draw(cr, s, state);
  const double k4RowY = 140.0 + 44.0 + 9.0 * 42.0 + 20.0;
  CHECK(panel.mouseDown(s, state, 420.0, k4RowY, 1), "click 4K EQ row");
  CHECK(s.eqModel() == 9, "EQ model is 4K EQ");
  panel.draw(cr, s, state);
  CHECK(s.get(P_4K_TYPE) < 0.5, "4K type starts Brown");
  CHECK(panel.mouseDown(s, state, 566.0, 132.0, 1), "click 4K EQ Type pill");
  CHECK(s.get(P_4K_TYPE) > 0.5, "4K type cycled to Black");
  CHECK(panel.mouseDown(s, state, 680.0, 135.0, 1), "grab 4K HPF knob");
  CHECK(panel.mouseMove(s, state, 680.0, 95.0), "drag 4K HPF knob");
  CHECK(panel.mouseUp(state), "release 4K HPF knob");
  CHECK(s.get(P_4K_HPF) > 0.05, "4K HPF turned up");

  // Typed entry Escape cancels without changing the value.
  CHECK(panel.mouseDown(s, state, 64.0, 150.0, 3), "right-click input again");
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

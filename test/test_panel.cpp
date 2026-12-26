// Creative Channel Suite — editor panel interaction test (rack + header)
// SPDX-License-Identifier: GPL-3.0-or-later
#include <cairo.h>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>

#include "params.hpp"
#include "presets.hpp"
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

static constexpr double kY = kHeaderH;  // bays/strip sit below the header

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

  // --- header: comp-suite-style power button ----------------------------
  CHECK(s.get(P_ENABLED) > 0.5, "power starts on");
  CHECK(panel.mouseDown(s, state, 38.0, 30.0, 1), "click header power button");
  CHECK(s.get(P_ENABLED) < 0.5, "header power button toggles power");
  panel.mouseDown(s, state, 38.0, 30.0, 1);
  CHECK(s.get(P_ENABLED) > 0.5, "power back on");

  // --- API 560 (default EQ): horizontal band sliders --------------------
  const uint32_t band500 = P_EQ_BASE + 4;
  const double bandBefore = s.get(band500);
  // Graphic 10 is HF-first: 500 Hz sits in row 5 (16K, 8K, 4K, 2K, 1K, 500).
  CHECK(panel.mouseDown(s, state, 668.0, 456.0, 1), "grab 500 Hz band");
  CHECK(panel.mouseMove(s, state, 760.0, 456.0), "drag 500 Hz band");
  CHECK(panel.mouseUp(state), "release 500 Hz band");
  CHECK(s.get(band500) > bandBefore + 1.0, "500 Hz band gain increased");

  // --- COLOUR module carries INPUT, POLARITY, COLOUR IN -----------------
  const double inputBefore = s.get(P_INPUT);
  CHECK(panel.mouseDown(s, state, 64.0, 212.0, 1), "grab colour input");
  CHECK(panel.mouseMove(s, state, 64.0, 162.0), "drag colour input");
  CHECK(panel.mouseUp(state), "release colour input");
  CHECK(s.get(P_INPUT) > inputBefore + 0.05, "input knob increased");

  CHECK(s.get(P_POLARITY) < 0.5, "polarity starts off");
  CHECK(panel.mouseDown(s, state, 127.0, 190.0, 1), "click polarity");
  CHECK(s.get(P_POLARITY) > 0.5, "polarity on");

  // DE-ESSER / THD at the bottom of the COLOUR module.
  CHECK(s.get(P_DEESS_IN) < 0.5, "de-ess starts off");
  CHECK(panel.mouseDown(s, state, 64.0, 620.0, 1), "click de-ess pill");
  CHECK(s.get(P_DEESS_IN) > 0.5, "de-ess toggled on");

  // Right-click typed entry on the INPUT knob: -6 dB.
  CHECK(panel.mouseDown(s, state, 64.0, 212.0, 3), "right-click input");
  CHECK(state.editParam == static_cast<int>(P_INPUT), "edit field opened");
  for (int i = 0; i < 12; ++i) panel.key(s, state, 8);
  for (char ch : std::string("-6 dB")) panel.key(s, state, ch);
  CHECK(panel.key(s, state, 13), "enter commits typed value");
  CHECK(state.editParam == -1, "edit field closed");
  CHECK(std::fabs(s.get(P_INPUT) - (12.0 / 36.0)) < 0.01,
        "typed -6 dB stored as normalised input");

  // --- COMPRESSOR module: ratio selector, AUTO toggle, GATE at bottom ---
  const double ratioBefore = s.get(P_COMP_RATIO);
  CHECK(panel.mouseDown(s, state, 335.0, 295.0, 1), "grab comp ratio knob");
  CHECK(panel.mouseMove(s, state, 335.0, 255.0), "drag comp ratio knob");
  CHECK(panel.mouseUp(state), "release comp ratio knob");
  CHECK(std::fabs(s.get(P_COMP_RATIO) - ratioBefore) > 0.5,
        "comp ratio stepped");
  CHECK(s.get(P_COMP_AUTO) < 0.5, "comp auto starts off");
  CHECK(panel.mouseDown(s, state, 306.0, 444.0, 1), "click comp auto");
  CHECK(s.get(P_COMP_AUTO) > 0.5, "comp auto toggled on");

  CHECK(static_cast<int>(s.get(P_GATE_MODE) + 0.5) == 1, "gate starts Gate");
  CHECK(panel.mouseDown(s, state, 421.0, 645.0, 1), "grab gate mode knob");
  CHECK(panel.mouseMove(s, state, 421.0, 610.0), "drag gate mode knob");
  CHECK(panel.mouseUp(state), "release gate mode knob");
  CHECK(static_cast<int>(s.get(P_GATE_MODE) + 0.5) == 2,
        "gate mode stepped to Ducker");
  CHECK(s.get(P_GATE_IN) < 0.5, "gate starts off");
  CHECK(panel.mouseDown(s, state, 306.0, 615.0, 1), "click gate in");
  CHECK(s.get(P_GATE_IN) > 0.5, "gate toggled on");

  // --- Channel 4 Comp (index 11): reference-style layout + controls -----
  CHECK(panel.mouseDown(s, state, 360.0, 135.0, 1), "open comp picker");
  CHECK(state.openPicker == 1, "comp sheet open");
  panel.draw(cr, s, state);
  // Comp sheet: y 96, header 44, row height 36 -> index 11 centre.
  const double c4RowY = 96.0 + 44.0 + 11.0 * 36.0 + 18.0;
  CHECK(panel.mouseDown(s, state, 420.0, c4RowY, 1), "click Channel 4 Comp");
  CHECK(s.compModel() == 11, "comp model is Channel 4 Comp");
  panel.draw(cr, s, state);
  const double c4Ratio = s.get(P_C4C_RATIO);
  CHECK(panel.mouseDown(s, state, 301.0, 230.0, 1), "grab Channel 4 Ratio");
  CHECK(panel.mouseMove(s, state, 301.0, 190.0), "drag Channel 4 Ratio");
  CHECK(panel.mouseUp(state), "release Channel 4 Ratio");
  CHECK(s.get(P_C4C_RATIO) > c4Ratio + 0.1, "Channel 4 Ratio raised");
  CHECK(s.get(P_C4C_FAST) < 0.5, "Fast Atk starts off");
  CHECK(panel.mouseDown(s, state, 418.0, 318.0, 1), "click Fast Atk");
  CHECK(s.get(P_C4C_FAST) > 0.5, "Fast Atk on");
  CHECK(s.get(P_C4C_REL) < 0.5, "REL starts off");
  CHECK(panel.mouseDown(s, state, 302.0, 256.0, 1), "click REL");
  CHECK(s.get(P_C4C_REL) > 0.5, "REL on");
  CHECK(s.get(P_COMP_IN) > 0.5, "comp in starts on");
  CHECK(panel.mouseDown(s, state, 311.0, 390.0, 1), "click Channel 4 comp in");
  CHECK(s.get(P_COMP_IN) < 0.5, "comp in toggled off");
  CHECK(panel.mouseDown(s, state, 311.0, 390.0, 1), "click comp in again");
  CHECK(s.get(P_COMP_IN) > 0.5, "comp in back on");

  // --- end strip: DYN POST + OUTPUT fader --------------------------------
  CHECK(s.get(P_DYN_POST) < 0.5, "dyn post starts off");
  CHECK(panel.mouseDown(s, state, 1030.0, 170.0, 1), "click dyn post");
  CHECK(s.get(P_DYN_POST) > 0.5, "dyn post toggled on");

  const double outBefore = s.get(P_OUTPUT);
  CHECK(panel.mouseDown(s, state, 923.0, 350.0, 1), "grab output fader");
  CHECK(panel.mouseMove(s, state, 923.0, 300.0), "drag output fader");
  CHECK(panel.mouseUp(state), "release output fader");
  CHECK(s.get(P_OUTPUT) > outBefore + 0.05, "output fader raised");

  // --- colour picker: Reel (index 5) and its Type selector --------------
  CHECK(panel.mouseDown(s, state, 120.0, 135.0, 1), "open colour picker");
  CHECK(state.openPicker == 0, "colour sheet open");
  panel.draw(cr, s, state);
  const double colourRowY = 56.0 + 44.0 + 5.0 * 30.0 + 14.0;
  CHECK(panel.mouseDown(s, state, 420.0, colourRowY, 1), "click Reel row");
  CHECK(state.openPicker == -1, "sheet closed after pick");
  CHECK(s.colourModel() == 5, "colour model is Reel");
  panel.draw(cr, s, state);
  // Reel layout: INPUT block (1 row), TAPE block (2 rows), DE-ESSER (2 rows).
  CHECK(s.get(P_COLOR_AMOUNT) < 0.5, "Reel type starts at Reel");
  CHECK(panel.mouseDown(s, state, 80.0, 322.0, 1), "click Reel type pill");
  CHECK(s.get(P_COLOR_AMOUNT) > 0.5, "Reel type cycled to Cassette");

  // --- EQ picker: Stepped 3-Band (index 6) -------------------------------
  CHECK(panel.mouseDown(s, state, 650.0, 135.0, 1), "open EQ picker");
  CHECK(state.openPicker == 2, "EQ sheet open");
  panel.draw(cr, s, state);
  const double eqRowY = 140.0 + 44.0 + 6.0 * 42.0 + 20.0;
  CHECK(panel.mouseDown(s, state, 420.0, eqRowY, 1), "click Stepped row");
  CHECK(s.eqModel() == 6, "EQ model is Stepped 3-Band");
  panel.draw(cr, s, state);
  const uint32_t lfGain = P_EQ_BASE + kEqModelFirst[6] + 1;
  const double before = s.get(lfGain);
  CHECK(panel.mouseDown(s, state, 670.0, 495.0, 1), "grab 550A LF Gain knob");
  CHECK(panel.mouseMove(s, state, 670.0, 465.0), "drag 550A LF Gain knob");
  CHECK(panel.mouseUp(state), "release 550A LF Gain knob");
  CHECK(std::fabs(s.get(lfGain) - before) > 0.001,
        "stepped 3-band knob changed");

  // --- Channel EQ (index 8) and 4K Console (index 9) ---------------------
  CHECK(panel.mouseDown(s, state, 650.0, 135.0, 1), "open EQ picker 2");
  panel.draw(cr, s, state);
  const double chRowY = 140.0 + 44.0 + 8.0 * 42.0 + 20.0;
  CHECK(panel.mouseDown(s, state, 420.0, chRowY, 1), "click Channel EQ row");
  CHECK(s.eqModel() == 8, "EQ model is Channel EQ");
  panel.draw(cr, s, state);
  const double lfEqBefore = s.get(P_FEQ_LF_GAIN);
  CHECK(panel.mouseDown(s, state, 550.0, 270.0, 1), "grab Channel LF Gain");
  CHECK(panel.mouseMove(s, state, 550.0, 230.0), "drag Channel LF Gain");
  CHECK(panel.mouseUp(state), "release Channel LF Gain");
  CHECK(s.get(P_FEQ_LF_GAIN) > lfEqBefore + 0.05, "Channel EQ LF gain rose");

  CHECK(panel.mouseDown(s, state, 650.0, 135.0, 1), "open EQ picker 3");
  panel.draw(cr, s, state);
  const double k4RowY = 140.0 + 44.0 + 9.0 * 42.0 + 20.0;
  CHECK(panel.mouseDown(s, state, 420.0, k4RowY, 1), "click 4K row");
  CHECK(s.eqModel() == 9, "EQ model is 4K Console");
  panel.draw(cr, s, state);
  CHECK(s.get(P_4K_TYPE) < 0.5, "4K type starts Brown");
  CHECK(panel.mouseDown(s, state, 566.0, 190.0, 1), "click 4K EQ Type");
  CHECK(s.get(P_4K_TYPE) > 0.5, "4K type cycled to Black");
  CHECK(panel.mouseDown(s, state, 680.0, 208.0, 1), "grab 4K HPF");
  CHECK(panel.mouseMove(s, state, 680.0, 158.0), "drag 4K HPF");
  CHECK(panel.mouseUp(state), "release 4K HPF");
  CHECK(s.get(P_4K_HPF) > 0.05, "4K HPF turned up");

  // --- preset browser, dirty marker, prev/next, save + delete user ------
  panel.draw(cr, s, state);
  CHECK(state.presetDirty, "edits mark the preset dirty");
  CHECK(panel.mouseDown(s, state, 250.0, 30.0, 1), "open preset browser");
  CHECK(state.presetBrowserOpen, "preset browser open");
  panel.draw(cr, s, state);
  // Wheel and scrollbar scrolling inside the preset sheet.
  CHECK(state.presetScroll == 0, "preset list starts at top");
  CHECK(panel.wheel(s, state, 500.0, 300.0, -1.0), "wheel down preset list");
  CHECK(state.presetScroll == 1, "preset list scrolled down");
  CHECK(panel.wheel(s, state, 500.0, 300.0, 1.0), "wheel up preset list");
  CHECK(state.presetScroll == 0, "preset list scrolled back");
  // Dragging the scrollbar thumb scrolls the sheet.
  const double trackX = 204.0 + 10.0 + 700.0 - 2.0;
  CHECK(panel.mouseDown(s, state, trackX, 140.0, 1), "grab preset scrollbar");
  CHECK(panel.mouseMove(s, state, trackX, 400.0), "drag preset scrollbar");
  CHECK(panel.mouseUp(state), "release preset scrollbar");
  CHECK(state.presetScroll > 0, "scrollbar drag scrolled list");
  state.presetScroll = 0;
  panel.draw(cr, s, state);
  // Rows: Vocal header (0), Vocal Air (1), Vocal Presence (2).
  const double presetRowY = 130.0 + 2 * 26.0 + 13.0;
  CHECK(panel.mouseDown(s, state, 500.0, presetRowY, 1),
        "click Vocal Presence");
  CHECK(state.presetBrowserOpen == false, "browser closed after load");
  CHECK(state.presetIndex == 1, "preset index is Vocal Presence");
  CHECK(state.presetDirty == false, "loading clears the dirty flag");
  CHECK(s.eqModel() == 8 && s.compModel() == 10 && s.colourModel() == 1,
        "preset picks applied");
  CHECK(std::fabs(s.get(P_FEQ_HM_GAIN) - 0.60) < 1e-9,
        "preset values applied");
  // Prev/next arrows step through factory presets.
  CHECK(panel.mouseDown(s, state, 409.0, 30.0, 1), "click next preset");
  CHECK(state.presetIndex == 2, "next went to Vocal Warm");
  CHECK(s.eqModel() == 1 && s.compModel() == 3 && s.colourModel() == 4,
        "next preset picks applied");
  CHECK(panel.mouseDown(s, state, 87.0, 30.0, 1), "click previous preset");
  CHECK(state.presetIndex == 1, "previous went back to Vocal Presence");
  CHECK(s.eqModel() == 8 && s.compModel() == 10, "previous picks restored");

  // Save the current state as a user preset through the header SAVE field.
  const std::string testName = "CCS Panel Test Preset";
  CHECK(panel.mouseDown(s, state, 452.0, 30.0, 1), "click header SAVE");
  CHECK(state.namingPreset, "naming preset active");
  for (int i = 0; i < 40; ++i) panel.key(s, state, 8);
  for (char ch : testName) panel.key(s, state, ch);
  CHECK(panel.key(s, state, 13), "enter saves user preset");
  CHECK(state.namingPreset == false, "naming closed");
  {
    namespace fs = std::filesystem;
    const char* xdg = std::getenv("XDG_CONFIG_HOME");
    const std::string dir = (xdg && *xdg)
                                ? std::string(xdg) + "/creativechannel/presets"
                                : std::string(std::getenv("HOME")) +
                                      "/.config/creativechannel/presets";
    CHECK(fs::exists(dir + "/" + testName + ".ccs"), "user preset file written");
  }

  // Open the browser again, scroll to the USER section and right-click the
  // user preset to delete it.
  CHECK(panel.mouseDown(s, state, 250.0, 30.0, 1), "reopen preset browser");
  state.presetScroll = 10;
  panel.draw(cr, s, state);
  // USER header is row 25, the user preset row 26.
  const double userRowY = 130.0 + (26 - 10) * 26.0 + 13.0;
  CHECK(panel.mouseDown(s, state, 500.0, userRowY, 3),
        "right-click user preset to delete");
  {
    namespace fs = std::filesystem;
    const char* xdg = std::getenv("XDG_CONFIG_HOME");
    const std::string dir = (xdg && *xdg)
                                ? std::string(xdg) + "/creativechannel/presets"
                                : std::string(std::getenv("HOME")) +
                                      "/.config/creativechannel/presets";
    CHECK(!fs::exists(dir + "/" + testName + ".ccs"),
          "user preset file removed");
  }
  CHECK(panel.key(s, state, 27), "escape closes browser");
  CHECK(state.presetBrowserOpen == false, "browser closed after escape");

  cairo_destroy(cr);
  cairo_surface_destroy(surf);
  if (gFailures == 0) {
    std::printf("creative-channel panel tests: all passed\n");
    return 0;
  }
  std::printf("creative-channel panel tests: %d failure(s)\n", gFailures);
  return 1;
}

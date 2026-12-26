// Creative Channel Suite — offscreen panel previews
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Renders the editor at 1.0x for a set of picks into PNG files so the layout
// can be reviewed without a host.  Usage: ccs_ui_preview <fontdir> <outdir>
#include <cairo.h>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "params.hpp"
#include "ui/geometry.hpp"
#include "ui/panel.hpp"

using namespace ccs;

static bool render(const std::string& fontDir, const std::string& path,
                   int colour, int comp, int eq, int openPicker,
                   bool edit = false, int headerMode = 0) {
  Shared s;
  s.set(P_COLOR_MODEL, colour);
  s.set(P_COMP_MODEL, comp);
  s.set(P_EQ_TYPE, eq);
  if (comp == 11) s.compGrDb.store(7.5f);  // show the GR ladder lit
  ccs::ui::Panel panel;
  panel.loadFont(fontDir);
  ccs::ui::PanelState state;
  state.openPicker = openPicker;
  if (edit) {
    state.editParam = P_COMP_THRESHOLD;
    state.editText = "-12 dB";
  }
  if (headerMode == 1) state.presetBrowserOpen = true;
  if (headerMode == 2) {
    state.namingPreset = true;
    state.saveName = "My Preset";
  }
  cairo_surface_t* surf =
      cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
                                 static_cast<int>(ccs::ui::kBaseWidth),
                                 static_cast<int>(ccs::ui::kBaseHeight));
  cairo_t* cr = cairo_create(surf);
  panel.draw(cr, s, state);
  cairo_destroy(cr);
  const cairo_status_t st = cairo_surface_write_to_png(surf, path.c_str());
  cairo_surface_destroy(surf);
  if (st != CAIRO_STATUS_SUCCESS) {
    std::fprintf(stderr, "ccs_ui_preview: cannot write %s\n", path.c_str());
    return false;
  }
  return true;
}

int main(int argc, char** argv) {
  const std::string fontDir = argc > 1 ? argv[1] : "assets/fonts";
  const std::string outDir = argc > 2 ? argv[2] : "/tmp/ccs-preview";
  bool ok = true;
  ok &= render(fontDir, outDir + "/ccs-default.png", 1, 0, 0, -1);
  ok &= render(fontDir, outDir + "/ccs-ssl-vca-console.png", 1, 5, 2, -1);
  ok &= render(fontDir, outDir + "/ccs-massive-focus-ac1.png", 12, 10, 7, -1);
  ok &= render(fontDir, outDir + "/ccs-560-easy-crush.png", 15, 9, 0, -1);
  ok &= render(fontDir, outDir + "/ccs-1073-76blue-valve.png", 0, 0, 3, -1);
  ok &= render(fontDir, outDir + "/ccs-pultec-red-bus.png", 2, 8, 1, -1);
  ok &= render(fontDir, outDir + "/ccs-focus-eq.png", 3, 10, 8, -1);
  ok &= render(fontDir, outDir + "/ccs-4k-eq.png", 1, 5, 9, -1);
  ok &= render(fontDir, outDir + "/ccs-air-eq.png", 0, 0, 4, -1);
  ok &= render(fontDir, outDir + "/ccs-stepped.png", 0, 4, 6, -1);
  ok &= render(fontDir, outDir + "/ccs-channel4comp.png", 10, 11, 2, -1);
  ok &= render(fontDir, outDir + "/ccs-picker-colour.png", 1, 0, 0, 0);
  ok &= render(fontDir, outDir + "/ccs-picker-eq.png", 1, 0, 3, 2);
  ok &= render(fontDir, outDir + "/ccs-typed-entry.png", 1, 0, 0, -1, true);
  ok &= render(fontDir, outDir + "/ccs-preset-browser.png", 1, 0, 0, -1,
               false, 1);
  ok &= render(fontDir, outDir + "/ccs-preset-save.png", 1, 0, 0, -1, false,
               2);
  std::printf("ccs_ui_preview: %s -> %s\n", ok ? "ok" : "FAILED",
              outDir.c_str());
  return ok ? 0 : 1;
}

// Creative Channel Suite — editor panel
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Cairo-drawn vertical strip.  The layout and hit-testing tables are built
// from the same parameter and bay tables the DSP uses, so every model swap
// changes the panel controls without a second source of truth.
#pragma once

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include <cairo.h>

#include "params.hpp"

namespace ccs::ui {

enum class CellKind { Knob, Toggle, Select, Fader, Picker };

struct Rect {
  double x = 0.0, y = 0.0, w = 0.0, h = 0.0;
  bool contains(double px, double py) const {
    return px >= x && px <= x + w && py >= y && py <= y + h;
  }
};

struct Cell {
  CellKind kind = CellKind::Knob;
  uint32_t param = 0;
  int bay = -1;  // Picker only: 0 Colour, 1 Compressor, 2 EQ
  const char* label = "";
  Rect r;
};

struct PanelState {
  int openPicker = -1;  // 0 colour, 1 compressor, 2 EQ
  int dragParam = -1;
  bool dragFader = false;
  double dragStartY = 0.0;
  double dragStartValue = 0.0;
  int editParam = -1;
  std::string editText;
  uint32_t lastClickParam = 0xffffffffu;
  std::chrono::steady_clock::time_point lastClickTime{};
};

// Classifies a parameter into the faceplate control that edits it.
bool isToggleKind(uint32_t param);
bool isSelectKind(uint32_t param);
CellKind kindFor(uint32_t param);

class Panel {
public:
  Panel();
  ~Panel();
  Panel(const Panel&) = delete;
  Panel& operator=(const Panel&) = delete;

  void loadFont(const std::string& resourceDir);

  // Draws in logical base units (760 x 1180); the caller scales the context.
  void draw(cairo_t* cr, const Shared& shared, PanelState& state);

  // Input in logical base units.  Return true when the interaction changed a
  // parameter or the panel state (the editor then asks the host to flush).
  bool mouseDown(Shared& shared, PanelState& state, double x, double y,
                 int button);
  bool mouseMove(Shared& shared, PanelState& state, double x, double y);
  bool mouseUp(PanelState& state);
  bool wheel(Shared& shared, PanelState& state, double x, double y,
             double steps);
  // Typed entry: codepoint 8 = backspace, 13 = enter, 27 = escape.
  bool key(Shared& shared, PanelState& state, int codepoint);
  bool editing() const { return editFocus_; }

  // Pick (bay = 0 colour, 1 comp, 2 eq) from the open picker sheet.
  bool pickModel(Shared& shared, int bay, int model);

private:
  struct ModelRow {
    int bay = 0;
    int index = 0;
    Rect r;
  };

  void rebuildLayout(const Shared& shared, PanelState& state);
  void layoutBayControls(const Shared& shared, int bay, const Rect& box,
                         const char* title, double y);
  const Cell* hit(double x, double y) const;
  void commitEdit(Shared& shared, PanelState& state, bool apply);
  void cycleSelect(Shared& shared, uint32_t param, int dir);

  void drawFace(cairo_t* cr);
  void drawHeader(cairo_t* cr, const Shared& shared, PanelState& state);
  void drawSection(cairo_t* cr, const Rect& r, const char* title,
                   const Shared& shared);
  void drawCell(cairo_t* cr, const Cell& c, const Shared& shared,
                PanelState& state);
  void drawKnob(cairo_t* cr, const Cell& c, const Shared& shared);
  void drawPill(cairo_t* cr, const Cell& c, const Shared& shared,
                bool toggle);
  void drawFader(cairo_t* cr, const Cell& c, const Shared& shared);
  void drawMeters(cairo_t* cr, const Rect& r, const Shared& shared);
  void drawPickerSheet(cairo_t* cr, const Shared& shared, PanelState& state);
  void drawEditOverlay(cairo_t* cr, const Shared& shared, PanelState& state);

  // Vector helpers shared with the embedded strip.
public:
  static void roundRect(cairo_t* cr, double x, double y, double w, double h,
                        double r);
  static std::string upper(const std::string& s);
  static std::string fitText(cairo_t* cr, const std::string& text, double maxW);

private:
  struct Impl;
  Impl* impl_ = nullptr;
  bool editFocus_ = false;
};

} // namespace ccs::ui

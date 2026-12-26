// Creative Channel Suite — editor panel (3-bay 500-series rack + channel strip)
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Three rack bays (COLOUR, COMPRESSOR, EQUALISER) each wear the palette and
// control grouping of the selected hardware/source model, followed by an end
// strip of fixed channel controls in Suite Channel / Focus style.
#pragma once

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include <cairo.h>

#include "params.hpp"

namespace ccs::ui {

enum class CellKind { Knob, StepKnob, Toggle, Select, Fader, VFader, HFader,
                      Picker, PresetOpen, PresetPrev, PresetNext, PresetSave };

struct Rect {
  double x = 0.0, y = 0.0, w = 0.0, h = 0.0;
  bool contains(double px, double py) const {
    return px >= x && px <= x + w && py >= y && py <= y + h;
  }
};

struct Cell {
  CellKind kind = CellKind::Knob;
  uint32_t param = 0;
  int bay = -1;    // 0 Colour, 1 Compressor, 2 EQ, -1 strip/header
  int style = -1;  // model index whose skin draws this cell, -1 strip skin
  const char* label = "";
  Rect r;
};

struct PanelState {
  int openPicker = -1;  // 0 colour, 1 compressor, 2 EQ
  bool presetBrowserOpen = false;
  int presetIndex = -1;  // factory index or kFactoryPresetCount + user index
  bool presetDirty = false;
  bool namingPreset = false;
  std::string saveName;
  int presetScroll = 0;
  bool presetScrollDrag = false;
  double presetScrollGrab = 0.0;
  std::string presetNotice;
  int dragParam = -1;
  bool dragFader = false;
  double dragStartY = 0.0;
  double dragStartValue = 0.0;
  int editParam = -1;
  std::string editText;
  uint32_t lastClickParam = 0xffffffffu;
  std::chrono::steady_clock::time_point lastClickTime{};
};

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

  // Draws in logical base units (1128 x 700); the caller scales the context.
  void draw(cairo_t* cr, const Shared& shared, PanelState& state);

  bool mouseDown(Shared& shared, PanelState& state, double x, double y,
                 int button);
  bool mouseMove(Shared& shared, PanelState& state, double x, double y);
  bool mouseUp(PanelState& state);
  bool wheel(Shared& shared, PanelState& state, double x, double y,
             double steps);
  bool key(Shared& shared, PanelState& state, int codepoint);
  bool editing() const { return editFocus_; }

  bool pickModel(Shared& shared, int bay, int model);

  static void roundRect(cairo_t* cr, double x, double y, double w, double h,
                        double r);
  static std::string upper(const std::string& s);
  static std::string fitText(cairo_t* cr, const std::string& text, double maxW);

private:
  struct ModelRow {
    int bay = 0;
    int index = 0;
    Rect r;
  };
  struct Caption {
    Rect r;
    std::string text;
    int style = -1;  // skin to use, -1 strip
    double size = 8.5;
    int align = 0;  // 0 centre, 1 right, 2 left
  };

  void rebuildLayout(const Shared& shared, PanelState& state);
  void layoutBay(const Shared& shared, int bay, const Rect& box);
  void layoutStrip(const Shared& shared);
  void layoutPresetBrowser(const Shared& shared, PanelState& state);
  void refreshPresetDirty(const Shared& shared, PanelState& state);
  void reloadUserPresets();
  bool applyPreset(Shared& shared, PanelState& state, int listIndex);
  void saveUserPreset(Shared& shared, PanelState& state);
  void deleteUserPreset(PanelState& state, int userIndex);
  void stepPreset(Shared& shared, PanelState& state, int dir);
  const Cell* hit(double x, double y) const;
  void commitEdit(Shared& shared, PanelState& state, bool apply);
  void cycleSelect(Shared& shared, uint32_t param, int dir);

  void drawFace(cairo_t* cr);
  void drawRackFrame(cairo_t* cr);
  void drawC4cCell(cairo_t* cr, const Cell& c, const Shared& shared);
  void drawBay(cairo_t* cr, int bay, const Rect& box, const Shared& shared,
               PanelState& state);
  void drawBayHeader(cairo_t* cr, int bay, const Rect& box,
                     const Shared& shared, PanelState& state);
  void drawStrip(cairo_t* cr, const Shared& shared, PanelState& state);
  void drawTopHeader(cairo_t* cr, const Shared& shared, PanelState& state);
  void drawPresetBrowser(cairo_t* cr, const Shared& shared, PanelState& state);
  void drawMeters(cairo_t* cr, const Rect& r, const Shared& shared);
  void drawCaption(cairo_t* cr, const Caption& cap);
  void drawCell(cairo_t* cr, const Cell& c, const Shared& shared,
                PanelState& state);
  void drawKnob(cairo_t* cr, const Cell& c, const Shared& shared);
  void drawPill(cairo_t* cr, const Cell& c, const Shared& shared, bool toggle);
  void drawFader(cairo_t* cr, const Cell& c, const Shared& shared);
  void drawVFader(cairo_t* cr, const Cell& c, const Shared& shared);
  void drawHFader(cairo_t* cr, const Cell& c, const Shared& shared);
  void drawSuiteKnob(cairo_t* cr, const Cell& c, const Shared& shared);
  void drawPickerSheet(cairo_t* cr, const Shared& shared, PanelState& state);
  void drawEditOverlay(cairo_t* cr, const Shared& shared, PanelState& state);

  struct Impl;
  Impl* impl_ = nullptr;
  bool editFocus_ = false;
};

} // namespace ccs::ui

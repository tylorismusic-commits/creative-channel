// Creative Channel Suite — 500-series bay skins and hardware-style block layouts
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Each bay's faceplate takes the palette of the hardware/source plugin it is
// standing in for: Patina's five skins and Suite Rack's colour-module styles
// for COLOUR, Comp Suite's ten model skins plus the blue-slate Focus strip
// for COMPRESSOR, and EQ Suite's eight model skins for EQUALISER.  The block
// tables group controls the way the hardware/source panel groups them.
#pragma once

#include <cstdint>

#include "params.hpp"

namespace ccs::ui {

struct Rgb {
  double r = 0, g = 0, b = 0;
};

struct Skin {
  Rgb bodyTop, bodyBottom;
  Rgb legend, legendDim;
  Rgb accent;
  Rgb knobCap, knobEdge, knobIndicator;
  Rgb btnOff, btnOn, btnText, btnTextOn;
  Rgb screw;
  bool lightFace = false;
};

inline constexpr Rgb rgb(double r, double g, double b) { return {r, g, b}; }

// ---------------------------------------------------------------- skins ----
inline constexpr Skin kColourSkins[16] = {
    // 0 Valve — Patina (cream face, oxblood cap, gold skirt)
    {rgb(0.84, 0.80, 0.68), rgb(0.68, 0.61, 0.46), rgb(0.11, 0.08, 0.05),
     rgb(0.36, 0.30, 0.22), rgb(0.74, 0.55, 0.25), rgb(0.78, 0.72, 0.58),
     rgb(0.43, 0.34, 0.22), rgb(0.88, 0.84, 0.72), rgb(0.22, 0.16, 0.10),
     rgb(0.92, 0.82, 0.56), rgb(0.94, 0.89, 0.76), rgb(0.16, 0.10, 0.06),
     rgb(0.42, 0.36, 0.26), true},
    // 1 Console — Patina (graphite, silver cap)
    {rgb(0.22, 0.23, 0.25), rgb(0.12, 0.13, 0.15), rgb(0.88, 0.90, 0.92),
     rgb(0.54, 0.58, 0.62), rgb(0.58, 0.90, 1.0), rgb(0.82, 0.84, 0.86),
     rgb(0.42, 0.45, 0.48), rgb(0.05, 0.06, 0.07), rgb(0.10, 0.11, 0.13),
     rgb(0.44, 0.48, 0.53), rgb(0.90, 0.92, 0.94), rgb(0.05, 0.06, 0.07),
     rgb(0.50, 0.54, 0.58), false},
    // 2 Bus — Patina (blue, blue cap)
    {rgb(0.12, 0.19, 0.29), rgb(0.06, 0.10, 0.17), rgb(0.82, 0.89, 0.96),
     rgb(0.43, 0.55, 0.67), rgb(0.35, 0.78, 1.0), rgb(0.74, 0.81, 0.87),
     rgb(0.26, 0.40, 0.54), rgb(0.04, 0.07, 0.11), rgb(0.08, 0.13, 0.19),
     rgb(0.32, 0.58, 0.80), rgb(0.86, 0.91, 0.96), rgb(0.05, 0.09, 0.13),
     rgb(0.38, 0.47, 0.56), false},
    // 3 Tape — Patina (tan face, tape-brown cap)
    {rgb(0.67, 0.57, 0.42), rgb(0.47, 0.37, 0.24), rgb(0.14, 0.09, 0.05),
     rgb(0.38, 0.30, 0.19), rgb(0.59, 0.30, 0.20), rgb(0.70, 0.60, 0.44),
     rgb(0.34, 0.24, 0.14), rgb(0.15, 0.09, 0.05), rgb(0.18, 0.12, 0.07),
     rgb(0.94, 0.82, 0.58), rgb(0.90, 0.85, 0.72), rgb(0.12, 0.07, 0.04),
     rgb(0.40, 0.32, 0.21), true},
    // 4 Transformer — Patina (teal, green-grey cap)
    {rgb(0.13, 0.27, 0.25), rgb(0.07, 0.16, 0.15), rgb(0.82, 0.92, 0.86),
     rgb(0.48, 0.64, 0.57), rgb(0.76, 0.48, 0.22), rgb(0.72, 0.84, 0.76),
     rgb(0.30, 0.50, 0.42), rgb(0.04, 0.09, 0.08), rgb(0.08, 0.17, 0.15),
     rgb(0.38, 0.66, 0.54), rgb(0.84, 0.94, 0.88), rgb(0.05, 0.10, 0.09),
     rgb(0.42, 0.56, 0.49), false},
    // 5 Reel — Suite Rack
    {rgb(0.30, 0.25, 0.17), rgb(0.19, 0.155, 0.105), rgb(0.95, 0.90, 0.78),
     rgb(0.70, 0.63, 0.48), rgb(0.92, 0.78, 0.54), rgb(0.96, 0.90, 0.78),
     rgb(0.36, 0.29, 0.19), rgb(0.14, 0.115, 0.08), rgb(0.92, 0.78, 0.54),
     rgb(0.96, 0.90, 0.78), rgb(0.10, 0.08, 0.055), rgb(0.14, 0.115, 0.08),
     rgb(0.36, 0.30, 0.21), false},
    // 6 Ember
    {rgb(0.16, 0.125, 0.09), rgb(0.09, 0.07, 0.05), rgb(0.94, 0.88, 0.76),
     rgb(0.64, 0.54, 0.40), rgb(0.98, 0.74, 0.30), rgb(0.92, 0.86, 0.72),
     rgb(0.30, 0.22, 0.15), rgb(0.07, 0.055, 0.04), rgb(0.98, 0.74, 0.30),
     rgb(0.92, 0.86, 0.72), rgb(0.08, 0.06, 0.045), rgb(0.07, 0.055, 0.04),
     rgb(0.30, 0.23, 0.16), false},
    // 7 DuTape
    {rgb(0.21, 0.17, 0.13), rgb(0.13, 0.105, 0.08), rgb(0.94, 0.90, 0.82),
     rgb(0.66, 0.58, 0.45), rgb(0.96, 0.78, 0.50), rgb(0.94, 0.90, 0.82),
     rgb(0.32, 0.26, 0.19), rgb(0.10, 0.08, 0.06), rgb(0.96, 0.78, 0.50),
     rgb(0.94, 0.90, 0.82), rgb(0.09, 0.07, 0.05), rgb(0.10, 0.08, 0.06),
     rgb(0.31, 0.25, 0.19), false},
    // 8 Tape Head
    {rgb(0.29, 0.24, 0.16), rgb(0.18, 0.145, 0.10), rgb(0.95, 0.90, 0.80),
     rgb(0.70, 0.62, 0.46), rgb(0.92, 0.76, 0.50), rgb(0.95, 0.89, 0.76),
     rgb(0.36, 0.29, 0.19), rgb(0.14, 0.115, 0.075), rgb(0.92, 0.76, 0.50),
     rgb(0.95, 0.89, 0.76), rgb(0.10, 0.08, 0.055), rgb(0.14, 0.115, 0.075),
     rgb(0.36, 0.30, 0.21), false},
    // 9 Tube Driver
    {rgb(0.31, 0.18, 0.095), rgb(0.19, 0.105, 0.055), rgb(0.96, 0.90, 0.80),
     rgb(0.72, 0.58, 0.42), rgb(0.98, 0.64, 0.26), rgb(0.95, 0.88, 0.74),
     rgb(0.37, 0.22, 0.10), rgb(0.14, 0.08, 0.04), rgb(0.98, 0.64, 0.26),
     rgb(0.95, 0.88, 0.74), rgb(0.10, 0.06, 0.03), rgb(0.14, 0.08, 0.04),
     rgb(0.37, 0.24, 0.13), false},
    // 10 DaTube
    {rgb(0.32, 0.14, 0.08), rgb(0.20, 0.085, 0.05), rgb(0.96, 0.88, 0.80),
     rgb(0.72, 0.55, 0.42), rgb(0.98, 0.48, 0.22), rgb(0.95, 0.84, 0.74),
     rgb(0.38, 0.17, 0.09), rgb(0.15, 0.07, 0.04), rgb(0.98, 0.48, 0.22),
     rgb(0.95, 0.84, 0.74), rgb(0.10, 0.05, 0.03), rgb(0.15, 0.07, 0.04),
     rgb(0.38, 0.19, 0.11), false},
    // 11 Fattener
    {rgb(0.31, 0.125, 0.125), rgb(0.18, 0.07, 0.07), rgb(0.96, 0.88, 0.84),
     rgb(0.72, 0.54, 0.50), rgb(0.98, 0.40, 0.32), rgb(0.94, 0.82, 0.78),
     rgb(0.38, 0.15, 0.13), rgb(0.14, 0.06, 0.06), rgb(0.98, 0.40, 0.32),
     rgb(0.94, 0.82, 0.78), rgb(0.10, 0.04, 0.04), rgb(0.14, 0.06, 0.06),
     rgb(0.38, 0.16, 0.14), false},
    // 12 AC-1
    {rgb(0.20, 0.215, 0.255), rgb(0.11, 0.12, 0.15), rgb(0.92, 0.93, 0.96),
     rgb(0.64, 0.68, 0.76), rgb(0.64, 0.74, 0.96), rgb(0.88, 0.90, 0.94),
     rgb(0.31, 0.33, 0.39), rgb(0.09, 0.10, 0.125), rgb(0.64, 0.74, 0.96),
     rgb(0.88, 0.90, 0.94), rgb(0.07, 0.075, 0.09), rgb(0.09, 0.10, 0.125),
     rgb(0.31, 0.33, 0.39), false},
    // 13 Bloom
    {rgb(0.27, 0.18, 0.29), rgb(0.16, 0.105, 0.18), rgb(0.95, 0.90, 0.95),
     rgb(0.69, 0.58, 0.71), rgb(0.92, 0.60, 0.98), rgb(0.94, 0.90, 0.94),
     rgb(0.35, 0.23, 0.39), rgb(0.11, 0.07, 0.12), rgb(0.92, 0.60, 0.98),
     rgb(0.94, 0.90, 0.94), rgb(0.065, 0.045, 0.07), rgb(0.11, 0.07, 0.12),
     rgb(0.34, 0.24, 0.38), false},
    // 14 Density
    {rgb(0.15, 0.135, 0.12), rgb(0.08, 0.075, 0.07), rgb(0.93, 0.89, 0.80),
     rgb(0.62, 0.56, 0.46), rgb(0.92, 0.72, 0.34), rgb(0.90, 0.84, 0.72),
     rgb(0.25, 0.21, 0.17), rgb(0.07, 0.06, 0.055), rgb(0.92, 0.72, 0.34),
     rgb(0.90, 0.84, 0.72), rgb(0.04, 0.04, 0.035), rgb(0.07, 0.06, 0.055),
     rgb(0.24, 0.20, 0.16), false},
    // 15 Crush
    {rgb(0.31, 0.15, 0.095), rgb(0.19, 0.09, 0.055), rgb(0.96, 0.89, 0.80),
     rgb(0.72, 0.57, 0.43), rgb(0.98, 0.56, 0.24), rgb(0.94, 0.86, 0.72),
     rgb(0.37, 0.19, 0.10), rgb(0.14, 0.07, 0.04), rgb(0.98, 0.56, 0.24),
     rgb(0.94, 0.86, 0.72), rgb(0.10, 0.05, 0.03), rgb(0.14, 0.07, 0.04),
     rgb(0.37, 0.20, 0.11), false}};

inline constexpr Skin kCompSkins[12] = {
    // 0 76Blue — Comp Suite (brushed silver, blue-stripe meter block)
    {rgb(0.85, 0.87, 0.89), rgb(0.70, 0.73, 0.76), rgb(0.08, 0.08, 0.08),
     rgb(0.25, 0.25, 0.25), rgb(0.18, 0.42, 0.62), rgb(0.82, 0.84, 0.87),
     rgb(0.45, 0.48, 0.52), rgb(0.05, 0.05, 0.05), rgb(0.08, 0.08, 0.08),
     rgb(0.94, 0.94, 0.94), rgb(0.92, 0.92, 0.92), rgb(0.05, 0.05, 0.05),
     rgb(0.35, 0.37, 0.40), true},
    // 1 76Black
    {rgb(0.13, 0.13, 0.13), rgb(0.05, 0.05, 0.05), rgb(0.91, 0.91, 0.91),
     rgb(0.55, 0.55, 0.55), rgb(0.42, 0.44, 0.48), rgb(0.83, 0.84, 0.86),
     rgb(0.40, 0.42, 0.45), rgb(0.02, 0.02, 0.02), rgb(0.06, 0.06, 0.06),
     rgb(0.94, 0.94, 0.94), rgb(0.92, 0.92, 0.92), rgb(0.05, 0.05, 0.05),
     rgb(0.45, 0.45, 0.45), false},
    // 2 2A — Comp Suite (warm grey face, cream meter)
    {rgb(0.87, 0.87, 0.85), rgb(0.76, 0.76, 0.74), rgb(0.10, 0.10, 0.10),
     rgb(0.33, 0.33, 0.33), rgb(0.42, 0.30, 0.16), rgb(0.84, 0.84, 0.82),
     rgb(0.40, 0.40, 0.39), rgb(0.05, 0.05, 0.05), rgb(0.22, 0.22, 0.22),
     rgb(0.90, 0.90, 0.88), rgb(0.86, 0.86, 0.84), rgb(0.06, 0.06, 0.05),
     rgb(0.45, 0.45, 0.45), true},
    // 3 3A
    {rgb(0.08, 0.08, 0.08), rgb(0.03, 0.03, 0.03), rgb(0.93, 0.93, 0.93),
     rgb(0.60, 0.60, 0.60), rgb(0.55, 0.58, 0.62), rgb(0.81, 0.83, 0.86),
     rgb(0.45, 0.47, 0.50), rgb(0.04, 0.04, 0.04), rgb(0.07, 0.07, 0.07),
     rgb(0.93, 0.93, 0.93), rgb(0.90, 0.90, 0.90), rgb(0.05, 0.05, 0.05),
     rgb(0.40, 0.40, 0.40), false},
    // 4 Diode — 500-series PUMP-style reference: black face, white legends,
    // black knobs with white pointers, cyan/teal accent and buttons.
    {rgb(0.11, 0.115, 0.125), rgb(0.04, 0.045, 0.052), rgb(0.95, 0.96, 0.97),
     rgb(0.68, 0.78, 0.82), rgb(0.22, 0.78, 0.86), rgb(0.11, 0.12, 0.13),
     rgb(0.30, 0.33, 0.35), rgb(0.96, 0.97, 0.97), rgb(0.065, 0.075, 0.085),
     rgb(0.20, 0.77, 0.85), rgb(0.96, 0.97, 0.97), rgb(0.03, 0.08, 0.09),
     rgb(0.24, 0.26, 0.29), false},
    // 5 VCA — Comp Suite (blue LED)
    {rgb(0.18, 0.20, 0.24), rgb(0.11, 0.12, 0.15), rgb(0.84, 0.87, 0.91),
     rgb(0.49, 0.53, 0.58), rgb(0.35, 0.72, 1.0), rgb(0.18, 0.56, 0.88),
     rgb(0.07, 0.29, 0.49), rgb(0.91, 0.96, 1.0), rgb(0.13, 0.15, 0.18),
     rgb(0.35, 0.72, 1.0), rgb(0.74, 0.80, 0.88), rgb(0.05, 0.10, 0.14),
     rgb(0.30, 0.34, 0.40), false},
    // 6 Clean — Comp Suite (indigo digital)
    {rgb(0.19, 0.25, 0.35), rgb(0.13, 0.17, 0.25), rgb(0.90, 0.91, 0.89),
     rgb(0.62, 0.66, 0.70), rgb(0.45, 0.75, 1.0), rgb(0.76, 0.78, 0.81),
     rgb(0.45, 0.48, 0.53), rgb(0.08, 0.09, 0.11), rgb(0.22, 0.27, 0.34),
     rgb(0.32, 0.58, 0.88), rgb(0.86, 0.89, 0.93), rgb(0.98, 0.99, 1.0),
     rgb(0.55, 0.58, 0.62), false},
    // 7 Molot — Comp Suite (olive, red LED)
    {rgb(0.31, 0.32, 0.20), rgb(0.24, 0.25, 0.15), rgb(0.89, 0.87, 0.74),
     rgb(0.63, 0.61, 0.49), rgb(0.80, 0.62, 0.25), rgb(0.16, 0.16, 0.14),
     rgb(0.42, 0.42, 0.36), rgb(0.86, 0.84, 0.70), rgb(0.18, 0.18, 0.14),
     rgb(0.55, 0.16, 0.12), rgb(0.80, 0.78, 0.66), rgb(0.95, 0.92, 0.82),
     rgb(0.35, 0.35, 0.30), false},
    // 8 Red — Comp Suite (oxblood)
    {rgb(0.58, 0.12, 0.11), rgb(0.46, 0.08, 0.08), rgb(0.94, 0.91, 0.82),
     rgb(0.70, 0.62, 0.55), rgb(0.95, 0.80, 0.55), rgb(0.80, 0.80, 0.78),
     rgb(0.48, 0.48, 0.46), rgb(0.10, 0.08, 0.07), rgb(0.36, 0.09, 0.09),
     rgb(0.72, 0.18, 0.13), rgb(0.86, 0.82, 0.74), rgb(0.99, 0.96, 0.90),
     rgb(0.55, 0.52, 0.48), false},
    // 9 Easy — Comp Suite (ocean blue, red buttons)
    {rgb(0.16, 0.42, 0.52), rgb(0.10, 0.30, 0.38), rgb(0.92, 0.94, 0.93),
     rgb(0.62, 0.72, 0.74), rgb(0.90, 0.95, 1.0), rgb(0.78, 0.80, 0.82),
     rgb(0.45, 0.48, 0.50), rgb(0.90, 0.95, 1.0), rgb(0.14, 0.30, 0.36),
     rgb(0.85, 0.25, 0.18), rgb(0.90, 0.94, 0.95), rgb(1.0, 0.96, 0.92),
     rgb(0.55, 0.60, 0.62), false},
    // 10 Focus — blue slate panel, warm yellow knobs, red/green LED switches
    {rgb(0.24, 0.30, 0.46), rgb(0.17, 0.22, 0.36), rgb(0.95, 0.93, 0.86),
     rgb(0.78, 0.80, 0.86), rgb(0.94, 0.72, 0.22), rgb(0.93, 0.77, 0.28),
     rgb(0.46, 0.34, 0.08), rgb(0.14, 0.10, 0.03), rgb(0.12, 0.15, 0.24),
     rgb(0.86, 0.24, 0.16), rgb(0.92, 0.91, 0.86), rgb(1.0, 0.96, 0.90),
     rgb(0.62, 0.64, 0.68), false},
    // 11 Channel 4 Comp — 500-series console channel dynamics reference: dark
    // charcoal face, white legends, grey metal knobs with white pointers,
    // light grey square buttons with dark text.
    {rgb(0.245, 0.25, 0.26), rgb(0.14, 0.145, 0.155), rgb(0.95, 0.96, 0.97),
     rgb(0.76, 0.79, 0.82), rgb(0.86, 0.88, 0.90), rgb(0.60, 0.63, 0.66),
     rgb(0.24, 0.26, 0.28), rgb(0.97, 0.97, 0.97), rgb(0.56, 0.58, 0.61),
     rgb(0.88, 0.90, 0.92), rgb(0.08, 0.09, 0.10), rgb(0.05, 0.06, 0.07),
     rgb(0.36, 0.38, 0.40), false}};

inline constexpr Skin kEqSkins[10] = {
    // 0 Graphic 10 — 500-series reference: black face, blue legends, silver
    // horizontal fader caps (red centre stripe), blue pills.
    {rgb(0.10, 0.10, 0.115), rgb(0.035, 0.035, 0.045), rgb(0.86, 0.90, 0.96),
     rgb(0.36, 0.58, 0.88), rgb(0.82, 0.20, 0.16), rgb(0.86, 0.88, 0.90),
     rgb(0.25, 0.27, 0.30), rgb(0.12, 0.13, 0.15), rgb(0.10, 0.11, 0.13),
     rgb(0.24, 0.46, 0.82), rgb(0.85, 0.90, 0.96), rgb(0.98, 0.98, 1.0),
     rgb(0.32, 0.34, 0.37), false},
    // 1 Passive Program — 500-series reference: muted steel blue face, cream
    // legends, black knurled-style knobs with white pointers.
    {rgb(0.44, 0.58, 0.72), rgb(0.29, 0.41, 0.55), rgb(0.96, 0.95, 0.90),
     rgb(0.80, 0.84, 0.88), rgb(0.92, 0.36, 0.30), rgb(0.10, 0.11, 0.13),
     rgb(0.45, 0.50, 0.56), rgb(0.95, 0.95, 0.92), rgb(0.16, 0.22, 0.30),
     rgb(0.25, 0.42, 0.60), rgb(0.94, 0.94, 0.92), rgb(0.98, 0.97, 0.92),
     rgb(0.60, 0.66, 0.72), false},
    // 2 SSL 4000 G — charcoal console, colour-coded bands, blue switches
    {rgb(0.17, 0.18, 0.20), rgb(0.09, 0.10, 0.12), rgb(0.92, 0.93, 0.95),
     rgb(0.62, 0.65, 0.69), rgb(0.18, 0.44, 0.78), rgb(0.16, 0.18, 0.21),
     rgb(0.20, 0.45, 0.78), rgb(0.90, 0.92, 0.95), rgb(0.16, 0.18, 0.21),
     rgb(0.20, 0.45, 0.78), rgb(0.90, 0.92, 0.95), rgb(1.0, 1.0, 1.0),
     rgb(0.45, 0.47, 0.50), false},
    // 3 Neve 1073 — navy module, red band knobs, grey rings
    {rgb(0.09, 0.13, 0.22), rgb(0.05, 0.08, 0.14), rgb(0.94, 0.91, 0.84),
     rgb(0.66, 0.66, 0.64), rgb(0.72, 0.16, 0.12), rgb(0.72, 0.16, 0.12),
     rgb(0.42, 0.10, 0.08), rgb(0.96, 0.92, 0.82), rgb(0.13, 0.14, 0.17),
     rgb(0.20, 0.44, 0.70), rgb(0.90, 0.91, 0.90), rgb(0.98, 0.95, 0.86),
     rgb(0.56, 0.54, 0.48), false},
    // 4 AIR EQ — 500-series reference: bright blue face, white legends,
    // band-coloured knobs (colours applied per control in eqKnobOverride).
    {rgb(0.17, 0.43, 0.80), rgb(0.10, 0.29, 0.60), rgb(0.97, 0.98, 1.0),
     rgb(0.82, 0.90, 0.99), rgb(0.98, 0.78, 0.20), rgb(0.90, 0.92, 0.95),
     rgb(0.16, 0.24, 0.38), rgb(0.97, 0.98, 1.0), rgb(0.09, 0.11, 0.15),
     rgb(0.10, 0.16, 0.28), rgb(0.95, 0.97, 1.0), rgb(0.98, 0.98, 1.0),
     rgb(0.56, 0.68, 0.84), false},
    // 5 Neve 88R — dark blue-grey, cream legends, black knobs
    {rgb(0.13, 0.16, 0.20), rgb(0.065, 0.08, 0.10), rgb(0.92, 0.91, 0.87),
     rgb(0.62, 0.65, 0.69), rgb(0.24, 0.62, 0.44), rgb(0.10, 0.11, 0.12),
     rgb(0.32, 0.34, 0.37), rgb(0.95, 0.94, 0.90), rgb(0.13, 0.14, 0.17),
     rgb(0.20, 0.45, 0.66), rgb(0.90, 0.90, 0.88), rgb(1.0, 0.96, 0.86),
     rgb(0.45, 0.47, 0.50), false},
    // 6 Stepped 3-Band — 500-series reference: black face, blue legends,
    // white pointer knobs with blue rings, blue switches.
    {rgb(0.09, 0.09, 0.10), rgb(0.035, 0.035, 0.045), rgb(0.92, 0.95, 1.0),
     rgb(0.42, 0.62, 0.92), rgb(0.22, 0.44, 0.80), rgb(0.93, 0.94, 0.96),
     rgb(0.20, 0.42, 0.78), rgb(0.24, 0.46, 0.82), rgb(0.10, 0.11, 0.13),
     rgb(0.22, 0.44, 0.80), rgb(0.90, 0.93, 0.98), rgb(0.98, 0.98, 1.0),
     rgb(0.34, 0.36, 0.40), false},
    // 7 Massive Passive — champagne face, black knobs, green/red LEDs
    {rgb(0.78, 0.72, 0.59), rgb(0.60, 0.54, 0.43), rgb(0.11, 0.09, 0.07),
     rgb(0.34, 0.30, 0.24), rgb(0.24, 0.56, 0.34), rgb(0.11, 0.10, 0.09),
     rgb(0.38, 0.34, 0.28), rgb(0.95, 0.90, 0.78), rgb(0.14, 0.12, 0.10),
     rgb(0.24, 0.56, 0.34), rgb(0.92, 0.88, 0.78), rgb(0.98, 0.96, 0.88),
     rgb(0.50, 0.46, 0.37), true},
    // 8 Focus EQ — the Focus blue-slate panel, warm yellow knobs, LED switches
    {rgb(0.24, 0.30, 0.46), rgb(0.17, 0.22, 0.36), rgb(0.95, 0.93, 0.86),
     rgb(0.78, 0.80, 0.86), rgb(0.94, 0.72, 0.22), rgb(0.93, 0.77, 0.28),
     rgb(0.46, 0.34, 0.08), rgb(0.14, 0.10, 0.03), rgb(0.12, 0.15, 0.24),
     rgb(0.86, 0.24, 0.16), rgb(0.92, 0.91, 0.86), rgb(1.0, 0.96, 0.90),
     rgb(0.62, 0.64, 0.68), false},
    // 9 4K EQ — Suite Channel console face, blue caps, orange accent
    {rgb(0.20, 0.22, 0.26), rgb(0.10, 0.11, 0.14), rgb(0.84, 0.87, 0.91),
     rgb(0.48, 0.52, 0.58), rgb(0.90, 0.55, 0.22), rgb(0.20, 0.52, 0.82),
     rgb(0.07, 0.27, 0.46), rgb(0.92, 0.96, 1.0), rgb(0.15, 0.17, 0.20),
     rgb(0.90, 0.55, 0.22), rgb(0.72, 0.76, 0.80), rgb(1.0, 1.0, 1.0),
     rgb(0.38, 0.40, 0.44), false}};

// Suite Channel / Focus style end strip (dark slate, amber ring knobs).
inline constexpr Skin kStripSkin = {
    rgb(0.13, 0.15, 0.19), rgb(0.075, 0.085, 0.11), rgb(0.90, 0.89, 0.85),
    rgb(0.58, 0.62, 0.68), rgb(0.90, 0.55, 0.22), rgb(0.27, 0.30, 0.35),
    rgb(0.07, 0.08, 0.10), rgb(0.95, 0.70, 0.25), rgb(0.16, 0.19, 0.24),
    rgb(0.90, 0.55, 0.22), rgb(0.86, 0.87, 0.82), rgb(0.10, 0.08, 0.04),
    rgb(0.42, 0.45, 0.50), false};


// Hardware-accurate knob colours for the two console EQs, matching how they
// are displayed in their original plugins:
//   Console G (eq model 2) — EQ Suite's band accents: LF grey, LMF blue,
//     HMF green, HF pink, filters near-white.
//   4K Console (eq model 9) — Suite Channel's 4K palette: LF amber (black
//     in Black voicing), LMF blue, HMF green, HF red, filters grey.
inline bool eqKnobOverride(int eqModel, uint32_t param, bool black4k,
                           Rgb* cap, Rgb* edge, Rgb* ind) noexcept {
  const auto mixc = [](Rgb a, Rgb b, double t) {
    return rgb(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
               a.b + (b.b - a.b) * t);
  };
  const auto luminance = [](Rgb c) {
    return 0.299 * c.r + 0.587 * c.g + 0.114 * c.b;
  };
  if (eqModel == 2) {
    // EQ Suite SSL 4000 G band accents.
    const Rgb kLf = rgb(0.72, 0.74, 0.78);
    const Rgb kLmf = rgb(0.18, 0.44, 0.78);
    const Rgb kHmf = rgb(0.20, 0.62, 0.36);
    const Rgb kHf = rgb(0.80, 0.26, 0.55);
    const Rgb kFilter = rgb(0.93, 0.94, 0.95);
    if (param < P_EQ_BASE) return false;
    const uint32_t off = param - P_EQ_BASE;
    Rgb c = kLf;
    switch (off) {
      case 18: case 19: c = kLf; break;                 // LF freq / gain
      case 21: case 22: case 23: c = kLmf; break;       // LMF
      case 25: case 26: case 27: c = kHmf; break;       // HMF
      case 29: case 30: c = kHf; break;                 // HF
      case 32: case 33: c = kFilter; break;             // HPF / LPF
      default: return false;
    }
    // Convert the EQ Suite param id to the Creative block offset once.
    *cap = c;
    *edge = mixc(c, rgb(0, 0, 0), 0.35);
    *ind = luminance(c) > 0.56 ? rgb(0.08, 0.09, 0.10)
                               : rgb(0.96, 0.96, 0.94);
    return true;
  }
  if (eqModel == 4) {
    // AIR EQ (500-series Maag-style reference): coloured band knobs.
    struct P { Rgb cap, edge, ind; };
    const P airBand{rgb(0.10, 0.30, 0.66), rgb(0.04, 0.14, 0.36),
                    rgb(0.95, 0.97, 1.0)};
    const P airGain{rgb(0.94, 0.83, 0.20), rgb(0.48, 0.40, 0.06),
                    rgb(0.12, 0.10, 0.03)};
    const P b2500{rgb(0.94, 0.44, 0.13), rgb(0.46, 0.18, 0.04),
                  rgb(0.12, 0.07, 0.02)};
    const P b650{rgb(0.84, 0.16, 0.14), rgb(0.40, 0.05, 0.05),
                 rgb(0.98, 0.92, 0.90)};
    const P b160{rgb(0.15, 0.56, 0.24), rgb(0.04, 0.24, 0.08),
                 rgb(0.92, 1.0, 0.92)};
    const P b40{rgb(0.32, 0.54, 0.76), rgb(0.12, 0.24, 0.40),
                rgb(0.95, 0.97, 1.0)};
    const P sub{rgb(0.08, 0.085, 0.10), rgb(0.28, 0.30, 0.34),
                rgb(0.94, 0.95, 0.97)};
    const P* p = nullptr;
    switch (param) {
      case P_EQ_BASE + 48: p = &airBand; break;
      case P_EQ_BASE + 47: p = &airGain; break;
      case P_EQ_BASE + 46: p = &b2500; break;
      case P_EQ_BASE + 45: p = &b650; break;
      case P_EQ_BASE + 44: p = &b160; break;
      case P_EQ_BASE + 43: p = &b40; break;
      case P_EQ_BASE + 42: p = &sub; break;
      default: return false;
    }
    *cap = p->cap;
    *edge = p->edge;
    *ind = p->ind;
    return true;
  }
  if (eqModel == 9) {
    // Suite Channel 4K palette (Black voicing darkens the LF band).
    struct P { Rgb cap, edge, ind; };
    const P lfAmber{rgb(0.64, 0.42, 0.16), rgb(0.28, 0.16, 0.05),
                    rgb(1.0, 0.92, 0.78)};
    const P lfBlack{rgb(0.13, 0.13, 0.14), rgb(0.035, 0.035, 0.045),
                    rgb(0.88, 0.88, 0.86)};
    const P lmf{rgb(0.22, 0.42, 0.72), rgb(0.06, 0.16, 0.34),
                rgb(0.86, 0.93, 1.0)};
    const P hmf{rgb(0.24, 0.58, 0.28), rgb(0.06, 0.24, 0.09),
                rgb(0.90, 1.0, 0.88)};
    const P hf{rgb(0.72, 0.20, 0.16), rgb(0.34, 0.06, 0.05),
               rgb(1.0, 0.90, 0.84)};
    const P filt{rgb(0.72, 0.74, 0.76), rgb(0.40, 0.42, 0.45),
                 rgb(0.10, 0.11, 0.12)};
    const P* p = nullptr;
    switch (param) {
      case P_RES_LF_FREQ: case P_RES_LF_GAIN: case P_RES_LF_BELL:
        p = black4k ? &lfBlack : &lfAmber;
        break;
      case P_RES_LM_FREQ: case P_RES_LM_GAIN: case P_RES_LM_Q:
        p = &lmf; break;
      case P_RES_HM_FREQ: case P_RES_HM_GAIN: case P_RES_HM_Q:
        p = &hmf; break;
      case P_RES_HF_FREQ: case P_RES_HF_GAIN: case P_RES_HF_BELL:
        p = &hf; break;
      case P_4K_HPF: case P_4K_LPF: p = &filt; break;
      default: return false;
    }
    *cap = p->cap;
    *edge = p->edge;
    *ind = p->ind;
    return true;
  }
  return false;
}

inline Skin themedSkin(const Skin& base, int bay, int eqModel, uint32_t param,
                       bool black4k) noexcept {
  if (bay != 2) return base;
  Skin s = base;
  Rgb cap, edge, ind;
  if (eqKnobOverride(eqModel, param, black4k, &cap, &edge, &ind)) {
    s.knobCap = cap;
    s.knobEdge = edge;
    s.knobIndicator = ind;
  }
  return s;
}

inline const Skin& colourSkin(int model) {
  return kColourSkins[clampColourModel(model)];
}
inline const Skin& compSkin(int model) {
  return kCompSkins[clampCompModel(model)];
}
inline const Skin& eqSkin(int model) {
  return kEqSkins[clampEqModel(model)];
}

// ------------------------------------------------------- block layouts ----
// A block is a titled group of controls laid out in `cols` columns, mirroring
// the grouping on the source hardware/source-plugin panel.
struct BlockDef {
  const char* title = nullptr;
  uint32_t p[12] = {};
  int n = 0;
  int cols = 3;
};

template <typename... T>
constexpr BlockDef blk(const char* title, int cols, T... ps) {
  return BlockDef{title, {static_cast<uint32_t>(ps)...},
                  static_cast<int>(sizeof...(ps)), cols};
}

inline constexpr BlockDef kColourBlocks[16][4] = {
    // Valve / Console / Bus / Tape / Transformer share Patina's one row.
    {blk("SATURATION", 2, P_COLOR_AMOUNT, P_COL_PAT_CHARACTER, P_COL_PAT_TONE,
         P_COL_PAT_MIX),
     blk("", 2, P_COL_PAT_AUTOGAIN)},
    {blk("SATURATION", 2, P_COLOR_AMOUNT, P_COL_PAT_CHARACTER, P_COL_PAT_TONE,
         P_COL_PAT_MIX),
     blk("", 2, P_COL_PAT_AUTOGAIN)},
    {blk("SATURATION", 2, P_COLOR_AMOUNT, P_COL_PAT_CHARACTER, P_COL_PAT_TONE,
         P_COL_PAT_MIX),
     blk("", 2, P_COL_PAT_AUTOGAIN)},
    {blk("SATURATION", 2, P_COLOR_AMOUNT, P_COL_PAT_CHARACTER, P_COL_PAT_TONE,
         P_COL_PAT_MIX),
     blk("", 2, P_COL_PAT_AUTOGAIN)},
    {blk("SATURATION", 2, P_COLOR_AMOUNT, P_COL_PAT_CHARACTER, P_COL_PAT_TONE,
         P_COL_PAT_MIX),
     blk("", 2, P_COL_PAT_AUTOGAIN)},
    // Reel
    {blk("TAPE", 2, P_COLOR_AMOUNT, P_COL_REEL_DRIVE, P_COL_REEL_WOW,
         P_COL_REEL_MIX)},
    // Ember
    {blk("FINISH", 2, P_COLOR_AMOUNT, P_COL_EMBER_TONE, P_COL_EMBER_MIX)},
    // DuTape
    {blk("TRANSPORT", 2, P_COLOR_AMOUNT, P_COL_DUTAPE_OUTPUT),
     blk("MACHINE", 2, P_COL_DUTAPE_MACHINE, P_COL_DUTAPE_SPEED),
     blk("NOISE", 2, P_COL_DUTAPE_NR, P_COL_DUTAPE_DITHER)},
    // Tape Head
    {blk("TAPE HEAD", 2, P_COLOR_AMOUNT, P_COL_TAPEHEAD_TRIM),
     blk("COLOR / CLIP", 2, P_COL_TAPEHEAD_COLOR, P_COL_TAPEHEAD_CLIP)},
    // Tube Driver
    {blk("STAGE", 2, P_COLOR_AMOUNT, P_COL_TUBEDRIVER_DRIVE),
     blk("BIAS / OUTPUT", 2, P_COL_TUBEDRIVER_BIAS, P_COL_TUBEDRIVER_OUTPUT),
     blk("", 2, P_COL_TUBEDRIVER_BOOST)},
    // DaTube
    {blk("TUBE", 2, P_COLOR_AMOUNT, P_COL_DATUBE_BALANCE),
     blk("OUTPUT / BITS", 2, P_COL_DATUBE_OUTPUT, P_COL_DATUBE_BITS),
     blk("", 2, P_COL_DATUBE_FOLD)},
    // Fattener
    {blk("FATTENER", 3, P_COLOR_AMOUNT, P_COL_FATTENER_COLOR,
         P_COL_FATTENER_GAIN)},
    // AC-1
    {blk("CONSOLE", 2, P_COLOR_AMOUNT, P_COL_AC1_OUTPUT),
     blk("COMPRESSOR", 2, P_COL_AC1_COMP, P_COL_AC1_DRIVE),
     blk("TIMING", 2, P_COL_AC1_ATTACK, P_COL_AC1_RELEASE),
     blk("MODE", 2, P_COL_AC1_MODE)},
    // Bloom
    {blk("ENHANCER", 2, P_COLOR_AMOUNT, P_COL_BLOOM_EFFECT),
     blk("SHAPE", 2, P_COL_BLOOM_CURVE, P_COL_BLOOM_OUTPUT),
     blk("SPLIT / CLIP", 2, P_COL_BLOOM_SPLIT, P_COL_BLOOM_CLIP)},
    // Density
    {blk("DENSITY", 3, P_COLOR_AMOUNT, P_COL_DENSITY_EFFECT,
         P_COL_DENSITY_OUTPUT)},
    // Crush
    {blk("CRUSH", 2, P_COLOR_AMOUNT, P_COL_CRUSH_RATE),
     blk("TONE / MIX", 2, P_COL_CRUSH_TONE, P_COL_CRUSH_MIX)}};

inline constexpr BlockDef kCompBlocks[12][5] = {
    // 76Blue / 76Black
    {blk("INPUT / TIMING", 4, P_COMP_INPUT, P_COMP_RATIO, P_COMP_ATTACK,
         P_COMP_RELEASE),
     blk("OUTPUT", 3, P_COMP_MAKEUP, P_COMP_OUTPUT, P_COMP_MIX),
     blk("", 2, P_COMP_AUTO, P_COMP_SC_SOURCE)},
    {blk("INPUT / TIMING", 4, P_COMP_INPUT, P_COMP_RATIO, P_COMP_ATTACK,
         P_COMP_RELEASE),
     blk("OUTPUT", 3, P_COMP_MAKEUP, P_COMP_OUTPUT, P_COMP_MIX),
     blk("", 2, P_COMP_AUTO, P_COMP_SC_SOURCE)},
    // 2A
    {blk("LEVELER", 3, P_COMP_THRESHOLD, P_COMP_RATIO, P_COMP_MAKEUP),
     blk("OUTPUT", 2, P_COMP_OUTPUT, P_COMP_MIX),
     blk("", 2, P_COMP_AUTO, P_COMP_SC_SOURCE)},
    // 3A
    {blk("LEVELER", 2, P_COMP_THRESHOLD, P_COMP_MAKEUP),
     blk("OUTPUT", 2, P_COMP_OUTPUT, P_COMP_MIX),
     blk("", 2, P_COMP_AUTO, P_COMP_SC_SOURCE)},
    // Xpress
    {blk("INPUT / TIMING", 3, P_COMP_INPUT, P_COMP_RATIO, P_COMP_ATTACK),
     blk("COLOUR / OUTPUT", 3, P_COMP_RELEASE, P_COMP_DISTORTION,
         P_COMP_OUTPUT),
     blk("SIDECHAIN", 3, P_COMP_MIX, P_COMP_SC_HPF, P_COMP_AUTO),
     blk("", 1, P_COMP_SC_SOURCE)},
    // VCA
    {blk("BUS COMPRESSOR", 4, P_COMP_THRESHOLD, P_COMP_RATIO, P_COMP_ATTACK,
         P_COMP_RELEASE),
     blk("MAKEUP / MIX", 4, P_COMP_MAKEUP, P_COMP_MIX, P_COMP_VCA_LINK,
         P_COMP_SC_HPF),
     blk("", 3, P_COMP_VCA_AUTO, P_COMP_AUTO, P_COMP_SC_SOURCE)},
    // Clean
    {blk("COMPRESSOR", 4, P_COMP_INPUT, P_COMP_THRESHOLD, P_COMP_RATIO,
         P_COMP_ATTACK),
     blk("", 4, P_COMP_RELEASE, P_COMP_KNEE, P_COMP_MAKEUP, P_COMP_OUTPUT),
     blk("COLOUR / SC", 4, P_COMP_MIX, P_COMP_SC_HPF, P_COMP_DISTORTION,
         P_COMP_AUTO),
     blk("", 1, P_COMP_SC_SOURCE)},
    // Molot
    {blk("COMPRESSOR", 4, P_COMP_INPUT, P_COMP_THRESHOLD, P_COMP_RATIO,
         P_COMP_ATTACK),
     blk("", 4, P_COMP_RELEASE, P_COMP_MAKEUP, P_COMP_MIX, P_COMP_KNEE),
     blk("COLOUR", 4, P_COMP_DISTORTION, P_COMP_SAT_DRIVE, P_COMP_ATTACK_MODE,
         P_COMP_STEREO_MODE),
     blk("SIDECHAIN", 2, P_COMP_SC_HPF, P_COMP_AUTO),
     blk("", 1, P_COMP_SC_SOURCE)},
    // Red
    {blk("COMPRESSOR", 4, P_COMP_INPUT, P_COMP_THRESHOLD, P_COMP_RATIO,
         P_COMP_ATTACK),
     blk("", 4, P_COMP_RELEASE, P_COMP_KNEE, P_COMP_MAKEUP, P_COMP_OUTPUT),
     blk("SIDECHAIN", 4, P_COMP_MIX, P_COMP_SC_HPF, P_COMP_VCA_AUTO,
         P_COMP_AUTO),
     blk("", 1, P_COMP_SC_SOURCE)},
    // Easy
    {blk("INPUT / OUTPUT", 4, P_COMP_INPUT, P_COMP_THRESHOLD, P_COMP_OUTPUT,
         P_COMP_MIX),
     blk("TONE", 4, P_COMP_BEEF, P_COMP_AIR, P_COMP_SAT_DRIVE, P_COMP_SC_HPF),
     blk("DRUM", 3, P_COMP_DRUM_TYPE, P_COMP_EASY_MODE, P_COMP_EASY_CHAR),
     blk("", 3, P_COMP_SAT_TYPE, P_COMP_VCA_LINK, P_COMP_AUTO),
     blk("", 1, P_COMP_SC_SOURCE)},
    // Focus
    {blk("CHANNEL COMPRESSOR", 4, P_COMP_THRESHOLD, P_COMP_RATIO, P_COMP_ATTACK,
         P_COMP_RELEASE),
     blk("MAKEUP / VOICE", 3, P_COMP_MAKEUP, P_COMP_FAST, P_COMP_TYPE),
     blk("", 2, P_COMP_AUTO)},
    // Channel 4 Comp — reference layout: RATIO / THRESH, RELEASE / FAST ATK,
    // REL / COMP IN, with the GR LED column drawn beside the knobs.
    {blk("COMPRESSOR", 2, P_C4C_RATIO, P_C4C_THRESHOLD),
     blk("", 2, P_C4C_RELEASE, P_C4C_FAST),
     blk("", 2, P_C4C_REL, P_COMP_IN)}};

#define CCS_EQP(i) (P_EQ_BASE + static_cast<uint32_t>(i))

inline constexpr BlockDef kEqBlocks[10][7] = {
    // API 560: ten graphic faders
    {blk("GRAPHIC EQUALISER", 10, CCS_EQP(0), CCS_EQP(1), CCS_EQP(2),
         CCS_EQP(3), CCS_EQP(4), CCS_EQP(5), CCS_EQP(6), CCS_EQP(7),
         CCS_EQP(8), CCS_EQP(9))},
    // Pultec EQP-1A (high section above low section, as on the hardware)
    {blk("HIGH FREQUENCY", 5, CCS_EQP(13), CCS_EQP(14), CCS_EQP(15),
         CCS_EQP(16), CCS_EQP(17)),
     blk("LOW FREQUENCY", 3, CCS_EQP(10), CCS_EQP(11), CCS_EQP(12))},
    // SSL 4000 G — console order: filters at the top, then HF, HMF, LMF,
    // LF at the bottom.
    {blk("FILTERS", 2, CCS_EQP(32), CCS_EQP(33)),
     blk("HF", 3, CCS_EQP(29), CCS_EQP(30), CCS_EQP(31)),
     blk("HMF", 4, CCS_EQP(25), CCS_EQP(26), CCS_EQP(27), CCS_EQP(28)),
     blk("LMF", 4, CCS_EQP(21), CCS_EQP(22), CCS_EQP(23), CCS_EQP(24)),
     blk("LF", 3, CCS_EQP(18), CCS_EQP(19), CCS_EQP(20))},
    // Neve 1073
    {blk("INPUT", 3, CCS_EQP(34), CCS_EQP(40), CCS_EQP(41)),
     blk("EQUALISER", 5, CCS_EQP(35), CCS_EQP(36), CCS_EQP(37), CCS_EQP(38),
         CCS_EQP(39))},
    // AIR EQ — vertical reference order: AIR BAND at the top, then 2.5 kHz,
    // 650 Hz, 160 Hz, 40 Hz and SUB at the bottom.
    {blk("AIR BAND", 2, CCS_EQP(48), CCS_EQP(47)),
     blk("2.5 kHz  /  650 Hz", 2, CCS_EQP(46), CCS_EQP(45)),
     blk("160 Hz  /  40 Hz", 2, CCS_EQP(44), CCS_EQP(43)),
     blk("SUB", 2, CCS_EQP(42))},
    // Neve 88R
    {blk("FILTERS", 2, CCS_EQP(49), CCS_EQP(50)),
     blk("LF", 4, CCS_EQP(51), CCS_EQP(52), CCS_EQP(53), CCS_EQP(54)),
     blk("LMF", 3, CCS_EQP(55), CCS_EQP(56), CCS_EQP(57)),
     blk("HMF", 3, CCS_EQP(58), CCS_EQP(59), CCS_EQP(60)),
     blk("HF", 4, CCS_EQP(61), CCS_EQP(62), CCS_EQP(63), CCS_EQP(64))},
    // Stepped 3-Band — vertical reference order: HIGH at the top, then MID,
    // LOW at the bottom, filter switch below.
    {blk("HIGH", 3, CCS_EQP(70), CCS_EQP(71), CCS_EQP(72)),
     blk("MID", 2, CCS_EQP(68), CCS_EQP(69)),
     blk("LOW", 3, CCS_EQP(65), CCS_EQP(66), CCS_EQP(67)),
     blk("", 1, CCS_EQP(73))},
    // Massive Passive
    {blk("BAND 1", 5, CCS_EQP(74), CCS_EQP(75), CCS_EQP(76), CCS_EQP(77),
         CCS_EQP(78)),
     blk("BAND 2", 5, CCS_EQP(79), CCS_EQP(80), CCS_EQP(81), CCS_EQP(82),
         CCS_EQP(83)),
     blk("BAND 3", 5, CCS_EQP(84), CCS_EQP(85), CCS_EQP(86), CCS_EQP(87),
         CCS_EQP(88)),
     blk("BAND 4", 5, CCS_EQP(89), CCS_EQP(90), CCS_EQP(91), CCS_EQP(92),
         CCS_EQP(93)),
     blk("FILTERS", 2, CCS_EQP(94), CCS_EQP(95))},
    // Focus EQ
    {blk("VOICING", 2, P_FEQ_TYPE, P_FEQ_ALL),
     blk("LF", 4, P_FEQ_LF_GAIN, P_FEQ_LF_FREQ, P_FEQ_LF_BELL, P_FEQ_LF_IN),
     blk("LMF", 5, P_FEQ_LM_GAIN, P_FEQ_LM_FREQ, P_FEQ_LM_Q, P_FEQ_LM_IN,
         P_FEQ_LM_X3),
     blk("HMF", 5, P_FEQ_HM_GAIN, P_FEQ_HM_FREQ, P_FEQ_HM_Q, P_FEQ_HM_IN,
         P_FEQ_HM_X3),
     blk("HF", 4, P_FEQ_HF_GAIN, P_FEQ_HF_FREQ, P_FEQ_HF_BELL, P_FEQ_HF_IN),
     blk("PEAK", 4, P_FEQ_PEAK_GAIN, P_FEQ_PEAK_FREQ, P_FEQ_PEAK_IN,
         P_FEQ_PEAK_X10),
     blk("FILTERS", 4, P_FEQ_HPF, P_FEQ_LPF, P_FEQ_HPF_X3, P_FEQ_LPF_DIV3)},
    // 4K Console — console order: voicing/filters at the top, then HF, HMF,
    // LMF and LF at the bottom.
    {blk("CONSOLE", 3, P_4K_TYPE, P_4K_HPF, P_4K_LPF),
     blk("HF", 3, P_RES_HF_FREQ, P_RES_HF_GAIN, P_RES_HF_BELL),
     blk("HMF", 3, P_RES_HM_FREQ, P_RES_HM_GAIN, P_RES_HM_Q),
     blk("LMF", 3, P_RES_LM_FREQ, P_RES_LM_GAIN, P_RES_LM_Q),
     blk("LF", 3, P_RES_LF_FREQ, P_RES_LF_GAIN, P_RES_LF_BELL)}};

#undef CCS_EQP

// End-strip block in Suite Channel / Focus style (no bay skin).  The input,
// gate and de-esser controls live in the colour and compressor modules now.
inline constexpr BlockDef kStripBlocks[] = {
    blk("FILTERS / ROUTING", 3, P_HPF, P_LPF, P_EQ_MIX, P_EQ_IN, P_DYN_POST)};

// Blocks added to the bay layouts: the colour module also shows input and
// the de-esser/THD stage, the compressor module shows the gate at the bottom.
inline constexpr BlockDef kColourInputBlock =
    blk("INPUT", 3, P_INPUT, P_POLARITY, P_COLOUR_IN);
inline constexpr BlockDef kColourDeEssBlock =
    blk("DE-ESSER / THD", 3, P_DEESS_SENS, P_DEESS_MIX, P_DEESS_FREQ, P_DEESS_IN,
        P_DEESS_LISTEN, P_THD);
inline constexpr BlockDef kCompGateBlock =
    blk("GATE", 4, P_GATE_THRESHOLD, P_GATE_RANGE, P_GATE_RELEASE, P_GATE_HOLD,
        P_GATE_IN, P_GATE_FAST, P_GATE_MODE);
inline constexpr BlockDef kCompInBlock = blk("", 3, P_COMP_IN);

inline const char* bayControlLabel(int bay, int model, uint32_t param) {
  if (bay == 0) {
    const BayControls bc = kColourModelControlParams[clampColourModel(model)];
    for (int i = 0; i < bc.count; ++i) {
      if (bc.items[i].param == param) return bc.items[i].label;
    }
  } else if (bay == 1) {
    const BayControls bc = kCompModelControlParams[clampCompModel(model)];
    for (int i = 0; i < bc.count; ++i) {
      if (bc.items[i].param == param) return bc.items[i].label;
    }
  }
  return spec(param).name;
}

} // namespace ccs::ui

// Creative Channel Suite — model pool identifiers
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Three swappable bays: Colour (16), Compressor (11), EQ (8).
// The numeric values are stored in host automation and state, so never
// reorder existing entries; only append.  Control tables live in params.hpp
// because their parameter ids are part of the append-only enum.
#pragma once

#include <cstdint>

#include "params.hpp"

namespace ccs {

enum class CompModel : int {
  Blue76 = 0,
  Black76,
  Opto2A,
  Opto3A,
  Xpress,
  Vca,
  Clean,
  Molot,
  Red,
  Easy,
  Focus,
  Channel4Comp,
  Count
};

inline constexpr int kCompModelCount = static_cast<int>(CompModel::Count);

// Comp Suite-sourced models use the names Comp Suite currently displays;
// the Focus-derived model is "Channel Comp".
inline constexpr const char* kCompModelNames[] = {
    "76Blue", "76Black", "2A", "3A", "Xpress", "VCA",
    "Clean",  "Molot",   "Red", "Easy", "Channel Comp", "Channel 4 Comp"};

inline constexpr const char* kCompModelSources[] = {
    "Comp Suite", "Comp Suite", "Comp Suite", "Comp Suite", "Comp Suite",
    "Comp Suite", "Comp Suite", "Comp Suite", "Comp Suite", "Comp Suite",
    "Focus Channel", "Channel 4"};

inline constexpr const char* kCompModelNotes[] = {
    "Blue-stripe FET limiter",
    "Black-face FET limiter",
    "Optical leveler",
    "Faster optical leveler",
    "Diode-bridge character compressor",
    "Stereo bus VCA compressor",
    "Transparent digital compressor",
    "Character compressor with saturation",
    "Class-A VCA, compression then limiting",
    "Drum character compressor",
    "Continuous VCA / FET channel compressor",
    "Console channel VCA, soft knee, REL / FAST ATTK"};

enum class EqModel : int {
  Api560 = 0,
  PultecEqp1a,
  Ssl4000G,
  Neve1073,
  MaagEq4,
  Neve88R,
  Api550A,
  MassivePassive,
  FocusEq,
  Eq4k,
  Count
};

inline constexpr int kEqModelCount = static_cast<int>(EqModel::Count);

// EQ Suite-sourced models use the names EQ Suite currently displays, except
// the two console EQs: Suite 4kG (G-series) and Dusk 4kE (Dusk 4K core).
inline constexpr const char* kEqModelNames[] = {
    "Graphic 10", "Passive Program", "Suite 4kG", "Classic 3-Band",
    "AIR EQ", "Console 4-Band", "Stepped 3-Band", "Parallel Passive",
    "Channel EQ", "Dusk 4kE"};

inline constexpr const char* kEqModelSources[] = {
    "EQ Suite", "EQ Suite", "EQ Suite", "EQ Suite",
    "EQ Suite", "EQ Suite", "EQ Suite", "EQ Suite",
    "Focus Channel", "Suite Channel"};

inline constexpr const char* kEqModelNotes[] = {
    "10-band graphic EQ, proportional Q",
    "Passive boost/cut with transformer colour",
    "4-band console EQ with HPF/LPF",
    "3-band inductor EQ with HPF and transformer",
    "5 fixed bands plus air-band shelf",
    "4-band parametric with HPF/LPF",
    "3-band stepped proportional-Q EQ",
    "4-band parallel passive EQ with HPF/LPF",
    "Classic-voiced 4-band EQ with Peak filter",
    "Console EQ with Brown / Black voicings"};

enum class ColourModel : int {
  Valve = 0,
  Console,
  Bus,
  Tape,
  Transformer,
  Reel,
  Ember,
  DuTape,
  TapeHead,
  TubeDriver,
  DaTube,
  Fattener,
  AC1,
  Bloom,
  Density,
  Crush,
  Count
};

inline constexpr int kColourModelCount = static_cast<int>(ColourModel::Count);

inline constexpr const char* kColourModelNames[] = {
    "Valve",  "Console",  "Bus",       "Tape",    "Transformer",
    "Reel",   "Ember",    "Dual Tape", "Tape Sat", "Valve Drive",
    "Tube Drive", "Fatten", "Console Ch", "Bloom", "Density",
    "Crush"};

inline constexpr const char* kColourModelSources[] = {
    "Patina", "Patina", "Patina", "Patina", "Patina",
    "Suite Rack", "Suite Rack", "Suite Rack", "Suite Rack", "Suite Rack",
    "Suite Rack", "Suite Rack", "Suite Rack", "Suite Rack", "Suite Rack",
    "Suite Rack"};

inline constexpr const char* kColourModelNotes[] = {
    "Two-stage tube warmth",
    "Channel-strip saturation, dual mono",
    "Stereo-linked even-order glue",
    "Head bump, soft compression and HF loss",
    "Iron low-end saturation, dark and thick",
    "Reel / cassette tape stage",
    "One-knob mastering finish",
    "Tape machine with machine, speed and NR",
    "Tape saturation with trim and colour",
    "Valve saturation with bias and boost",
    "Tube saturation with bit/fold extras",
    "Soft clipper with colour and gain",
    "Console channel with compressor",
    "Harmonic enhancer with band split",
    "Harmonic density",
    "Bitcrusher and sample-rate reducer"};

} // namespace ccs

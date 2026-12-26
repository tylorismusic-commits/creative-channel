// Creative Channel Suite — factory presets
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Each preset is a list of parameter overrides on top of the parameter
// defaults; picks (COLOUR / COMP / EQ) are ordinary parameters, so a preset
// snapshot is simply defaults + overrides for every id.  User presets are
// saved state blobs in ~/.config/CreativeChannel/presets.
#pragma once

#include <cstdint>

#include "params.hpp"

namespace ccs {

struct PresetOverride {
  uint32_t param;
  double value;
};

struct Preset {
  const char* name;
  const char* category;
  const PresetOverride* overrides;
  int count;
};

template <size_t N>
constexpr Preset makePreset(const char* name, const char* category,
                            const PresetOverride (&arr)[N]) {
  return {name, category, arr, static_cast<int>(N)};
}

// --- shared pick/value fragments -------------------------------------------
#define CCS_PICK(colour, comp, eq) \
  {P_COLOR_MODEL, colour}, {P_COMP_MODEL, comp}, {P_EQ_TYPE, eq}

inline constexpr PresetOverride kPatValve[] = {
    {P_COLOR_AMOUNT, 0.40}, {P_COL_PAT_CHARACTER, 0.50},
    {P_COL_PAT_TONE, 0.50}, {P_COL_PAT_MIX, 0.65}, {P_COL_PAT_AUTOGAIN, 1.0}};
inline constexpr PresetOverride kPatConsole[] = {
    {P_COLOR_AMOUNT, 0.35}, {P_COL_PAT_CHARACTER, 0.50},
    {P_COL_PAT_TONE, 0.55}, {P_COL_PAT_MIX, 0.60}, {P_COL_PAT_AUTOGAIN, 1.0}};
inline constexpr PresetOverride kPatBus[] = {
    {P_COLOR_AMOUNT, 0.30}, {P_COL_PAT_CHARACTER, 0.45},
    {P_COL_PAT_TONE, 0.50}, {P_COL_PAT_MIX, 0.55}, {P_COL_PAT_AUTOGAIN, 1.0}};
inline constexpr PresetOverride kPatTape[] = {
    {P_COLOR_AMOUNT, 0.35}, {P_COL_PAT_CHARACTER, 0.50},
    {P_COL_PAT_TONE, 0.55}, {P_COL_PAT_MIX, 0.60}, {P_COL_PAT_AUTOGAIN, 1.0}};
inline constexpr PresetOverride kPatXfmr[] = {
    {P_COLOR_AMOUNT, 0.35}, {P_COL_PAT_CHARACTER, 0.50},
    {P_COL_PAT_TONE, 0.45}, {P_COL_PAT_MIX, 0.60}, {P_COL_PAT_AUTOGAIN, 1.0}};

// --- Vocal -----------------------------------------------------------------
inline constexpr PresetOverride kVocalAir[] = {
    CCS_PICK(0, 2, 4),
    {P_COLOR_AMOUNT, 0.40}, {P_COL_PAT_CHARACTER, 0.50}, {P_COL_PAT_TONE, 0.55},
    {P_COL_PAT_MIX, 0.65}, {P_COL_PAT_AUTOGAIN, 1.0},
    {P_COMP_IN, 1}, {P_COMP_THRESHOLD, 0.55}, {P_COMP_RATIO, 2}, {P_COMP_MAKEUP, 0.58},
    {P_COMP_OUTPUT, 0.5}, {P_COMP_MIX, 1.0}, {P_COMP_AUTO, 0},
    {P_DEESS_IN, 1}, {P_DEESS_SENS, 0.5}, {P_DEESS_MIX, 0.5}, {P_DEESS_FREQ, 0.55},
    {P_EQ_IN, 1}, {P_EQ_MIX, 1.0}, {P_EQ_BASE + 47, 0.38}, {P_EQ_BASE + 48, 2.0},
    {P_EQ_BASE + 42, 0.53}, {P_EQ_BASE + 46, 0.45},
    {P_HPF, 0.22}, {P_OUTPUT, 0.75}, {P_LIMITER_ON, 1}};

inline constexpr PresetOverride kVocalPresence[] = {
    CCS_PICK(1, 10, 8),
    {P_COLOR_AMOUNT, 0.35}, {P_COL_PAT_CHARACTER, 0.5}, {P_COL_PAT_TONE, 0.55},
    {P_COL_PAT_MIX, 0.55}, {P_COL_PAT_AUTOGAIN, 1.0},
    {P_COMP_IN, 1}, {P_COMP_THRESHOLD, 0.56}, {P_COMP_RATIO, 4}, {P_COMP_ATTACK, 0.35},
    {P_COMP_RELEASE, 0.5}, {P_COMP_MAKEUP, 0.58}, {P_COMP_FAST, 0}, {P_COMP_AUTO, 0},
    {P_DEESS_IN, 1}, {P_DEESS_SENS, 0.55}, {P_DEESS_MIX, 0.45}, {P_DEESS_FREQ, 0.6},
    {P_EQ_IN, 1}, {P_EQ_MIX, 1.0},
    {P_FEQ_LF_GAIN, 0.54}, {P_FEQ_LM_GAIN, 0.45}, {P_FEQ_LM_FREQ, 0.42},
    {P_FEQ_HM_GAIN, 0.60}, {P_FEQ_HM_FREQ, 0.52}, {P_FEQ_HF_GAIN, 0.55},
    {P_FEQ_HPF, 0.2},
    {P_HPF, 0.2}, {P_OUTPUT, 0.75}};

inline constexpr PresetOverride kVocalWarm[] = {
    CCS_PICK(4, 3, 1),
    {P_COLOR_AMOUNT, 0.35}, {P_COL_PAT_CHARACTER, 0.5}, {P_COL_PAT_TONE, 0.45},
    {P_COL_PAT_MIX, 0.55}, {P_COL_PAT_AUTOGAIN, 1.0},
    {P_COMP_IN, 1}, {P_COMP_THRESHOLD, 0.56}, {P_COMP_MAKEUP, 0.56},
    {P_COMP_OUTPUT, 0.5}, {P_COMP_MIX, 1.0}, {P_COMP_AUTO, 0},
    {P_EQ_IN, 1}, {P_EQ_MIX, 1.0},
    {P_EQ_BASE + 10, 0.28}, {P_EQ_BASE + 12, 1.0},
    {P_EQ_BASE + 13, 0.32}, {P_EQ_BASE + 15, 2.0}, {P_EQ_BASE + 17, 0.4},
    {P_DEESS_IN, 1}, {P_DEESS_SENS, 0.45},
    {P_OUTPUT, 0.75}};

// --- Drums -----------------------------------------------------------------
inline constexpr PresetOverride kDrumPunch[] = {
    CCS_PICK(1, 9, 0),
    {P_COLOR_AMOUNT, 0.4}, {P_COL_PAT_CHARACTER, 0.5}, {P_COL_PAT_TONE, 0.55},
    {P_COL_PAT_MIX, 0.5}, {P_COL_PAT_AUTOGAIN, 1.0},
    {P_COMP_IN, 1}, {P_COMP_INPUT, 0.55}, {P_COMP_THRESHOLD, 0.55},
    {P_COMP_OUTPUT, 0.55}, {P_COMP_MIX, 0.8}, {P_COMP_BEEF, 0.45},
    {P_COMP_AIR, 0.25}, {P_COMP_DRUM_TYPE, 1}, {P_COMP_EASY_MODE, 1},
    {P_COMP_EASY_CHAR, 0}, {P_COMP_SAT_TYPE, 1}, {P_COMP_SAT_DRIVE, 0.45},
    {P_COMP_SC_HPF, 0.1},
    {P_GATE_IN, 1}, {P_GATE_THRESHOLD, 0.35}, {P_GATE_RANGE, 0.5},
    {P_GATE_RELEASE, 0.2}, {P_GATE_HOLD, 0.2}, {P_GATE_FAST, 1},
    {P_GATE_MODE, 1},
    {P_EQ_IN, 1}, {P_EQ_MIX, 1.0},
    {P_EQ_BASE + 1, 10.0}, {P_EQ_BASE + 2, 9.0}, {P_EQ_BASE + 4, 7.0},
    {P_EQ_BASE + 7, 10.0}, {P_EQ_BASE + 9, 9.0},
    {P_OUTPUT, 0.75}};

inline constexpr PresetOverride kDrumRoom[] = {
    CCS_PICK(3, 0, 2),
    {P_COLOR_AMOUNT, 0.35}, {P_COL_PAT_CHARACTER, 0.5}, {P_COL_PAT_TONE, 0.55},
    {P_COL_PAT_MIX, 0.55}, {P_COL_PAT_AUTOGAIN, 1.0},
    {P_COMP_IN, 1}, {P_COMP_INPUT, 0.55}, {P_COMP_RATIO, 3}, {P_COMP_ATTACK, 0.4},
    {P_COMP_RELEASE, 0.5}, {P_COMP_MAKEUP, 0.55}, {P_COMP_OUTPUT, 0.5},
    {P_COMP_MIX, 0.85},
    {P_EQ_IN, 1}, {P_EQ_MIX, 1.0},
    {P_EQ_BASE + 30, 0.56}, {P_EQ_BASE + 26, 0.54}, {P_EQ_BASE + 19, 0.52},
    {P_EQ_BASE + 30, 0.57},
    {P_OUTPUT, 0.75}};

inline constexpr PresetOverride kDrumCrunch[] = {
    CCS_PICK(15, 4, 6),
    {P_COLOR_AMOUNT, 0.80}, {P_COL_CRUSH_RATE, 0.9}, {P_COL_CRUSH_TONE, 0.7},
    {P_COL_CRUSH_MIX, 0.3},
    {P_COMP_IN, 1}, {P_COMP_INPUT, 0.6}, {P_COMP_RATIO, 4}, {P_COMP_ATTACK, 0.35},
    {P_COMP_RELEASE, 0.5}, {P_COMP_OUTPUT, 0.5}, {P_COMP_MIX, 0.8},
    {P_COMP_DISTORTION, 1}, {P_COMP_SC_HPF, 0.1},
    {P_EQ_IN, 1}, {P_EQ_MIX, 1.0},
    {P_EQ_BASE + 66, 0.65}, {P_EQ_BASE + 69, 0.43}, {P_EQ_BASE + 71, 0.6},
    {P_OUTPUT, 0.75}};

// --- Bass ------------------------------------------------------------------
inline constexpr PresetOverride kBassDi[] = {
    CCS_PICK(4, 3, 3),
    {P_COLOR_AMOUNT, 0.35}, {P_COL_PAT_CHARACTER, 0.5}, {P_COL_PAT_TONE, 0.45},
    {P_COL_PAT_MIX, 0.5}, {P_COL_PAT_AUTOGAIN, 1.0},
    {P_COMP_IN, 1}, {P_COMP_THRESHOLD, 0.56}, {P_COMP_MAKEUP, 0.56},
    {P_COMP_OUTPUT, 0.5}, {P_COMP_MIX, 1.0}, {P_COMP_AUTO, 0},
    {P_EQ_IN, 1}, {P_EQ_MIX, 1.0},
    {P_EQ_BASE + 36, 0.58}, {P_EQ_BASE + 38, 0.44}, {P_EQ_BASE + 39, 0.5},
    {P_EQ_BASE + 34, 0.25},
    {P_OUTPUT, 0.75}};

inline constexpr PresetOverride kBassGrowl[] = {
    CCS_PICK(9, 0, 9),
    {P_COLOR_AMOUNT, 0.5}, {P_COL_TUBEDRIVER_DRIVE, 0.35},
    {P_COL_TUBEDRIVER_BIAS, 0.55}, {P_COL_TUBEDRIVER_OUTPUT, 0.5},
    {P_COL_TUBEDRIVER_BOOST, 0},
    {P_COMP_IN, 1}, {P_COMP_INPUT, 0.55}, {P_COMP_RATIO, 3}, {P_COMP_ATTACK, 0.4},
    {P_COMP_RELEASE, 0.5}, {P_COMP_MAKEUP, 0.55}, {P_COMP_OUTPUT, 0.5},
    {P_COMP_MIX, 0.8},
    {P_EQ_IN, 1}, {P_EQ_MIX, 1.0},
    {P_4K_TYPE, 0}, {P_RES_LF_GAIN, 0.57}, {P_RES_LM_GAIN, 0.43},
    {P_RES_HM_GAIN, 0.5}, {P_RES_HF_GAIN, 0.53}, {P_RES_LF_FREQ, 0.45},
    {P_RES_LM_FREQ, 0.5}, {P_RES_HM_FREQ, 0.5}, {P_RES_HF_FREQ, 0.6},
    {P_OUTPUT, 0.75}};

inline constexpr PresetOverride kBassRound[] = {
    CCS_PICK(0, 2, 5),
    {P_COLOR_AMOUNT, 0.4}, {P_COL_PAT_CHARACTER, 0.5}, {P_COL_PAT_TONE, 0.5},
    {P_COL_PAT_MIX, 0.55}, {P_COL_PAT_AUTOGAIN, 1.0},
    {P_COMP_IN, 1}, {P_COMP_THRESHOLD, 0.54}, {P_COMP_RATIO, 2}, {P_COMP_MAKEUP, 0.57},
    {P_COMP_OUTPUT, 0.5}, {P_COMP_MIX, 1.0},
    {P_EQ_IN, 1}, {P_EQ_MIX, 1.0},
    {P_EQ_BASE + 52, 0.55}, {P_EQ_BASE + 56, 0.46}, {P_EQ_BASE + 59, 0.48},
    {P_EQ_BASE + 62, 0.53}, {P_EQ_BASE + 49, 0.2},
    {P_OUTPUT, 0.75}};

// --- Guitars ---------------------------------------------------------------
inline constexpr PresetOverride kGtrClean[] = {
    CCS_PICK(1, 6, 4),
    {P_COLOR_AMOUNT, 0.35}, {P_COL_PAT_CHARACTER, 0.5}, {P_COL_PAT_TONE, 0.55},
    {P_COL_PAT_MIX, 0.6}, {P_COL_PAT_AUTOGAIN, 1.0},
    {P_COMP_IN, 1}, {P_COMP_INPUT, 0.55}, {P_COMP_THRESHOLD, 0.5},
    {P_COMP_RATIO, 3}, {P_COMP_ATTACK, 0.4}, {P_COMP_RELEASE, 0.5},
    {P_COMP_KNEE, 0.55}, {P_COMP_MAKEUP, 0.52}, {P_COMP_OUTPUT, 0.5},
    {P_COMP_MIX, 1.0},
    {P_EQ_IN, 1}, {P_EQ_MIX, 1.0},
    {P_EQ_BASE + 47, 0.22}, {P_EQ_BASE + 48, 3.0}, {P_EQ_BASE + 46, 0.52},
    {P_OUTPUT, 0.75}};

inline constexpr PresetOverride kGtrCrunch[] = {
    CCS_PICK(15, 4, 6),
    {P_COLOR_AMOUNT, 0.75}, {P_COL_CRUSH_RATE, 0.95}, {P_COL_CRUSH_TONE, 0.75},
    {P_COL_CRUSH_MIX, 0.25},
    {P_COMP_IN, 1}, {P_COMP_INPUT, 0.6}, {P_COMP_RATIO, 4}, {P_COMP_ATTACK, 0.35},
    {P_COMP_RELEASE, 0.45}, {P_COMP_OUTPUT, 0.52}, {P_COMP_MIX, 0.85},
    {P_COMP_DISTORTION, 2}, {P_COMP_SC_HPF, 0.15},
    {P_EQ_IN, 1}, {P_EQ_MIX, 1.0},
    {P_EQ_BASE + 66, 0.58}, {P_EQ_BASE + 69, 0.47}, {P_EQ_BASE + 71, 0.57},
    {P_OUTPUT, 0.75}};

inline constexpr PresetOverride kGtrChorus[] = {
    CCS_PICK(5, 10, 8),
    {P_COLOR_AMOUNT, 0.0}, {P_COL_REEL_DRIVE, 0.3}, {P_COL_REEL_WOW, 0.18},
    {P_COL_REEL_MIX, 0.3},
    {P_COMP_IN, 1}, {P_COMP_THRESHOLD, 0.55}, {P_COMP_RATIO, 3}, {P_COMP_ATTACK, 0.4},
    {P_COMP_RELEASE, 0.5}, {P_COMP_MAKEUP, 0.55}, {P_COMP_FAST, 0}, {P_COMP_AUTO, 0},
    {P_EQ_IN, 1}, {P_EQ_MIX, 1.0},
    {P_FEQ_LF_GAIN, 0.52}, {P_FEQ_LM_GAIN, 0.47}, {P_FEQ_HM_GAIN, 0.54},
    {P_FEQ_HF_GAIN, 0.57}, {P_FEQ_HM_X3, 1}, {P_FEQ_PEAK_IN, 1},
    {P_FEQ_PEAK_GAIN, 0.56}, {P_FEQ_PEAK_FREQ, 0.3},
    {P_OUTPUT, 0.75}};

// --- Mix Bus ---------------------------------------------------------------
inline constexpr PresetOverride kBusGlue[] = {
    CCS_PICK(2, 5, 9),
    {P_COLOR_AMOUNT, 0.3}, {P_COL_PAT_CHARACTER, 0.45}, {P_COL_PAT_TONE, 0.5},
    {P_COL_PAT_MIX, 0.5}, {P_COL_PAT_AUTOGAIN, 1.0},
    {P_COMP_IN, 1}, {P_COMP_THRESHOLD, 0.52}, {P_COMP_RATIO, 5}, {P_COMP_ATTACK, 0.35},
    {P_COMP_RELEASE, 0.45}, {P_COMP_MAKEUP, 0.53}, {P_COMP_MIX, 0.9},
    {P_COMP_SC_HPF, 0.25}, {P_COMP_VCA_LINK, 1.0}, {P_COMP_AUTO, 0},
    {P_EQ_IN, 1}, {P_EQ_MIX, 1.0},
    {P_4K_TYPE, 0}, {P_RES_LF_GAIN, 0.53}, {P_RES_LM_GAIN, 0.48},
    {P_RES_HM_GAIN, 0.52}, {P_RES_HF_GAIN, 0.55},
    {P_OUTPUT, 0.75}};

inline constexpr PresetOverride kBusOpen[] = {
    CCS_PICK(4, 5, 4),
    {P_COLOR_AMOUNT, 0.35}, {P_COL_PAT_CHARACTER, 0.5}, {P_COL_PAT_TONE, 0.45},
    {P_COL_PAT_MIX, 0.5}, {P_COL_PAT_AUTOGAIN, 1.0},
    {P_COMP_IN, 1}, {P_COMP_THRESHOLD, 0.52}, {P_COMP_RATIO, 4}, {P_COMP_ATTACK, 0.38},
    {P_COMP_RELEASE, 0.45}, {P_COMP_MAKEUP, 0.53}, {P_COMP_MIX, 0.85},
    {P_COMP_SC_HPF, 0.2}, {P_COMP_VCA_LINK, 1.0},
    {P_EQ_IN, 1}, {P_EQ_MIX, 1.0},
    {P_EQ_BASE + 47, 0.45}, {P_EQ_BASE + 48, 3.0}, {P_EQ_BASE + 46, 0.53},
    {P_OUTPUT, 0.75}};

inline constexpr PresetOverride kBusTape[] = {
    CCS_PICK(3, 5, 7),
    {P_COLOR_AMOUNT, 0.3}, {P_COL_PAT_CHARACTER, 0.5}, {P_COL_PAT_TONE, 0.5},
    {P_COL_PAT_MIX, 0.45}, {P_COL_PAT_AUTOGAIN, 1.0},
    {P_COMP_IN, 1}, {P_COMP_THRESHOLD, 0.53}, {P_COMP_RATIO, 4}, {P_COMP_ATTACK, 0.4},
    {P_COMP_RELEASE, 0.45}, {P_COMP_MAKEUP, 0.53}, {P_COMP_MIX, 0.9},
    {P_COMP_SC_HPF, 0.2}, {P_COMP_VCA_LINK, 1.0},
    {P_EQ_IN, 1}, {P_EQ_MIX, 1.0},
    {P_EQ_BASE + 74 + 0, 1}, {P_EQ_BASE + 74 + 3, 0.8}, {P_EQ_BASE + 74 + 4, 0.57},
    {P_EQ_BASE + 74 + 5, 1}, {P_EQ_BASE + 74 + 7, 0.56},
    {P_EQ_BASE + 74 + 8, 0.46}, {P_EQ_BASE + 74 + 10, 1},
    {P_EQ_BASE + 74 + 15, 0.53},
    {P_OUTPUT, 0.75}};

// --- Utility ---------------------------------------------------------------
inline constexpr PresetOverride kLineTrim[] = {
    CCS_PICK(1, 6, 4),
    {P_COLOUR_IN, 0}, {P_COMP_IN, 0}, {P_EQ_IN, 0},
    {P_INPUT, 0.5}, {P_OUTPUT, 0.75}, {P_LIMITER_ON, 1}};

inline constexpr PresetOverride kColourOnly[] = {
    CCS_PICK(1, 6, 4),
    {P_COLOUR_IN, 1}, {P_COLOR_AMOUNT, 0.5}, {P_COL_PAT_CHARACTER, 0.5},
    {P_COL_PAT_TONE, 0.55}, {P_COL_PAT_MIX, 0.7}, {P_COL_PAT_AUTOGAIN, 1.0},
    {P_COMP_IN, 0}, {P_EQ_IN, 0}, {P_OUTPUT, 0.75}};

inline constexpr PresetOverride kCompOnly[] = {
    CCS_PICK(1, 0, 4),
    {P_COLOUR_IN, 0}, {P_COMP_IN, 1}, {P_COMP_INPUT, 0.55}, {P_COMP_RATIO, 3},
    {P_COMP_ATTACK, 0.4}, {P_COMP_RELEASE, 0.5}, {P_COMP_MAKEUP, 0.55},
    {P_COMP_OUTPUT, 0.5}, {P_COMP_MIX, 0.85}, {P_EQ_IN, 0}, {P_OUTPUT, 0.75}};

inline constexpr PresetOverride kEqOnly[] = {
    CCS_PICK(1, 6, 9),
    {P_COLOUR_IN, 0}, {P_COMP_IN, 0}, {P_EQ_IN, 1}, {P_EQ_MIX, 1.0},
    {P_4K_TYPE, 0}, {P_RES_LF_GAIN, 0.54}, {P_RES_LM_GAIN, 0.47},
    {P_RES_HM_GAIN, 0.53}, {P_RES_HF_GAIN, 0.55}, {P_OUTPUT, 0.75}};

inline constexpr Preset kFactoryPresets[] = {
    makePreset("Vocal Air", "Vocal", kVocalAir),
    makePreset("Vocal Presence", "Vocal", kVocalPresence),
    makePreset("Vocal Warm", "Vocal", kVocalWarm),
    makePreset("Drum Punch", "Drums", kDrumPunch),
    makePreset("Drum Room", "Drums", kDrumRoom),
    makePreset("Drum Crunch", "Drums", kDrumCrunch),
    makePreset("Bass DI", "Bass", kBassDi),
    makePreset("Bass Growl", "Bass", kBassGrowl),
    makePreset("Bass Round", "Bass", kBassRound),
    makePreset("Gtr Clean", "Guitars", kGtrClean),
    makePreset("Gtr Crunch", "Guitars", kGtrCrunch),
    makePreset("Gtr Chorus", "Guitars", kGtrChorus),
    makePreset("Bus Glue", "Mix Bus", kBusGlue),
    makePreset("Bus Open", "Mix Bus", kBusOpen),
    makePreset("Bus Tape", "Mix Bus", kBusTape),
    makePreset("Line Trim", "Utility", kLineTrim),
    makePreset("Colour Only", "Utility", kColourOnly),
    makePreset("Comp Only", "Utility", kCompOnly),
    makePreset("EQ Only", "Utility", kEqOnly)};

inline constexpr int kFactoryPresetCount =
    static_cast<int>(sizeof(kFactoryPresets) / sizeof(kFactoryPresets[0]));

#undef CCS_PICK

// Builds the full parameter snapshot for a factory preset.
inline void factoryPresetValues(const Preset& p, double* out) noexcept {
  for (uint32_t i = 0; i < P_COUNT; ++i) {
    out[i] = spec(i).def;
  }
  for (int i = 0; i < p.count; ++i) {
    const PresetOverride& o = p.overrides[i];
    if (o.param < P_COUNT) {
      out[o.param] = snapParamValue(o.param, o.value);
    }
  }
}

} // namespace ccs

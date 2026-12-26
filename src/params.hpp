// Creative Channel Suite — params.hpp
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One parameter table drives the DSP, the CLAP parameters, the LV2 ports, the
// editor and the generated LV2 metadata.  Order is append-only: the first 39
// ids are the Suite Control strip contract copied from Suite Channel Focus.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../third_party/suite-pool/eq/params.hpp"

namespace ccs {

// Parameter ids are the CLAP parameter ids, the index into Shared::values and
// the ordering of the LV2 control ports (port = 4 + id).  Append only.
enum ParamId : uint32_t {
  // --- Suite Control strip contract, indices 0..38 ------------------------
  P_ENABLED = 0,
  P_INPUT,
  P_POLARITY,
  P_COLOR_MODEL,
  P_COLOR_AMOUNT,
  P_HPF,
  P_LPF,
  P_EQ_TYPE,
  P_EQ_IN,
  P_RES_LF_GAIN,
  P_RES_LF_FREQ,
  P_RES_LF_BELL,
  P_RES_LM_GAIN,
  P_RES_LM_FREQ,
  P_RES_LM_Q,
  P_RES_HM_GAIN,
  P_RES_HM_FREQ,
  P_RES_HM_Q,
  P_RES_HF_GAIN,
  P_RES_HF_FREQ,
  P_RES_HF_BELL,
  P_COMP_TYPE,
  P_COMP_IN,
  P_COMP_THRESHOLD,
  P_COMP_MAKEUP,
  P_COMP_FAST,
  P_COMP_AUTO,
  P_GATE_IN,
  P_GATE_THRESHOLD,
  P_GATE_RANGE,
  P_GATE_RELEASE,
  P_GATE_FAST,
  P_GATE_MODE,
  P_DYN_POST,
  P_OUTPUT,
  P_OVERSAMPLE,
  P_GATE_HOLD,
  P_LIMITER_ON,
  P_BUS,

  // --- shared backbone and comp controls, appended after the contract -----
  P_COMP_MODEL,
  P_COLOUR_IN,
  P_EQ_MIX,
  P_COMP_INPUT,
  P_COMP_RATIO,
  P_COMP_ATTACK,
  P_COMP_RELEASE,
  P_COMP_OUTPUT,
  P_COMP_MIX,
  P_COMP_SC_HPF,
  P_COMP_SC_SOURCE,
  P_COMP_DISTORTION,
  P_COMP_VCA_LINK,
  P_COMP_VCA_AUTO,
  P_COMP_KNEE,
  P_COMP_SAT_DRIVE,
  P_COMP_ATTACK_MODE,
  P_COMP_STEREO_MODE,
  P_COMP_MS_MODE,
  P_COMP_BEEF,
  P_COMP_AIR,
  P_COMP_DRUM_TYPE,
  P_COMP_EASY_MODE,
  P_COMP_EASY_CHAR,
  P_COMP_SAT_TYPE,
  P_DEESS_IN,
  P_DEESS_SENS,
  P_DEESS_MIX,
  P_DEESS_FREQ,
  P_DEESS_LISTEN,
  P_THD,

  // --- EQ blocks: the 96 model controls of EQ Suite -----------------------
  P_EQ_BASE,
  P_EQ_LAST = P_EQ_BASE + 95,

  // --- colour blocks: every colour control except control 0 (P_COLOR_AMOUNT)
  P_COL_BASE,
  P_COL_PAT_CHARACTER = P_COL_BASE,
  P_COL_PAT_TONE,
  P_COL_PAT_MIX,
  P_COL_PAT_AUTOGAIN,
  P_COL_REEL_DRIVE,
  P_COL_REEL_WOW,
  P_COL_REEL_MIX,
  P_COL_EMBER_TONE,
  P_COL_EMBER_MIX,
  P_COL_DUTAPE_OUTPUT,
  P_COL_DUTAPE_MACHINE,
  P_COL_DUTAPE_SPEED,
  P_COL_DUTAPE_NR,
  P_COL_DUTAPE_DITHER,
  P_COL_TAPEHEAD_TRIM,
  P_COL_TAPEHEAD_COLOR,
  P_COL_TAPEHEAD_CLIP,
  P_COL_TUBEDRIVER_DRIVE,
  P_COL_TUBEDRIVER_BIAS,
  P_COL_TUBEDRIVER_BOOST,
  P_COL_TUBEDRIVER_OUTPUT,
  P_COL_DATUBE_BALANCE,
  P_COL_DATUBE_OUTPUT,
  P_COL_DATUBE_BITS,
  P_COL_DATUBE_FOLD,
  P_COL_FATTENER_COLOR,
  P_COL_FATTENER_GAIN,
  P_COL_AC1_OUTPUT,
  P_COL_AC1_DRIVE,
  P_COL_AC1_COMP,
  P_COL_AC1_ATTACK,
  P_COL_AC1_RELEASE,
  P_COL_AC1_MODE,
  P_COL_BLOOM_EFFECT,
  P_COL_BLOOM_CURVE,
  P_COL_BLOOM_OUTPUT,
  P_COL_BLOOM_SPLIT,
  P_COL_BLOOM_CLIP,
  P_COL_DENSITY_EFFECT,
  P_COL_DENSITY_OUTPUT,
  P_COL_CRUSH_RATE,
  P_COL_CRUSH_TONE,
  P_COL_CRUSH_MIX,

  // --- Focus Channel EQ model (appended) ---------------------------------
  P_FEQ_BASE,
  P_FEQ_TYPE = P_FEQ_BASE,
  P_FEQ_ALL,
  P_FEQ_LF_GAIN,
  P_FEQ_LF_FREQ,
  P_FEQ_LF_BELL,
  P_FEQ_LF_IN,
  P_FEQ_LM_GAIN,
  P_FEQ_LM_FREQ,
  P_FEQ_LM_Q,
  P_FEQ_LM_IN,
  P_FEQ_LM_X3,
  P_FEQ_HM_GAIN,
  P_FEQ_HM_FREQ,
  P_FEQ_HM_Q,
  P_FEQ_HM_IN,
  P_FEQ_HM_X3,
  P_FEQ_HF_GAIN,
  P_FEQ_HF_FREQ,
  P_FEQ_HF_BELL,
  P_FEQ_HF_IN,
  P_FEQ_PEAK_GAIN,
  P_FEQ_PEAK_FREQ,
  P_FEQ_PEAK_IN,
  P_FEQ_PEAK_X10,
  P_FEQ_HPF,
  P_FEQ_LPF,
  P_FEQ_HPF_X3,
  P_FEQ_LPF_DIV3,

  // --- 4K EQ extra controls (bands reuse reserved slots 9..20) ------------
  P_4K_HPF,
  P_4K_LPF,
  P_4K_TYPE,

  // --- Channel 4 Comp (console channel VCA compressor, appended) ----------
  P_C4C_BASE,
  P_C4C_RATIO = P_C4C_BASE,
  P_C4C_THRESHOLD,
  P_C4C_RELEASE,
  P_C4C_FAST,
  P_C4C_REL,
  P_COUNT
};

inline constexpr uint32_t kEqParamCount = 96;
inline constexpr uint32_t kEqParamBase = static_cast<uint32_t>(P_EQ_BASE);
inline constexpr uint32_t kColourExtraCount = 43;
inline constexpr uint32_t kColourExtraBase = static_cast<uint32_t>(P_COL_BASE);
inline constexpr uint32_t kFrontCount = static_cast<uint32_t>(P_EQ_BASE);
inline constexpr uint32_t kFocusEqCount = static_cast<uint32_t>(P_4K_HPF) -
                                          static_cast<uint32_t>(P_FEQ_BASE);
inline constexpr uint32_t kEq4kExtraCount = 3;
inline constexpr uint32_t kChannel4CompCount =
    static_cast<uint32_t>(P_COUNT) - static_cast<uint32_t>(P_C4C_BASE);
inline constexpr uint32_t kPeerPrefix = 128;  // Suite Control v6 parameter cap

static_assert(P_COUNT == 245, "parameter table and enum must stay in sync");
static_assert(kChannel4CompCount == 5, "Channel 4 Comp block is 5 params");
static_assert(kFocusEqCount == 28, "Focus EQ block must cover 28 controls");
static_assert(kFrontCount == 70, "front block must cover indices 0..69");
static_assert(P_EQ_LAST == P_EQ_BASE + 95, "EQ block is 96 parameters");
static_assert(P_FEQ_BASE - P_COL_BASE == kColourExtraCount,
              "colour block must cover every extra colour control");

// Contract positions used by Suite Control.  Never move these.
static_assert(P_INPUT == 1 && P_EQ_IN == 8 && P_COMP_IN == 22 &&
                  P_COMP_THRESHOLD == 23 && P_COMP_MAKEUP == 24 &&
                  P_OUTPUT == 34 && P_BUS == 38,
              "Suite Control strip contract positions moved");
static_assert(P_OUTPUT < kPeerPrefix && P_BUS < kPeerPrefix,
              "mirrored controls must sit inside the peer prefix");

struct Labels {
  const char* const* names = nullptr;
  int count = 0;
};

template <size_t N>
constexpr Labels labels(const char* const (&arr)[N]) noexcept {
  return Labels{arr, static_cast<int>(N)};
}

struct ParamSpec {
  const char* symbol;
  const char* name;
  const char* module;
  double min;
  double max;
  double def;
  bool stepped;
  bool hidden;
  bool toggled;
  const char* unit;
  Labels labels;
};

inline constexpr const char* kColourLabels[] = {
    "Valve",  "Console",  "Bus",       "Tape",    "Transformer",
    "Reel",   "Ember",    "Dual Tape", "Tape Sat", "Valve Drive",
    "Tube Drive", "Fatten", "Console Ch", "Bloom", "Density",
    "Crush"};
inline constexpr const char* kCompModelLabels[] = {
    "76Blue", "76Black", "2A", "3A", "Xpress", "VCA",
    "Clean",  "Molot",   "Red", "Easy", "Channel Comp",
    "Channel 4 Comp"};
inline constexpr const char* kEqModelLabels[] = {
    "Graphic 10", "Passive Program", "Suite 4kG", "Classic 3-Band",
    "AIR EQ", "Console 4-Band", "Stepped 3-Band", "Parallel Passive",
    "Channel EQ", "Dusk 4kE"};
inline constexpr const char* kFeqSlopeLabels[] = {"ISA", "Wide"};
inline constexpr const char* k4kTypeLabels[] = {"Brown", "Black"};
inline constexpr const char* kCompTypeLabels[] = {"VCA", "FET"};
inline constexpr const char* kGateModeLabels[] = {"Expander", "Gate", "Ducker"};
inline constexpr const char* kOversampleLabels[] = {"Off", "2x", "4x"};
inline constexpr const char* kAttackModeLabels[] = {"Alpha", "Sigma"};
inline constexpr const char* kStereoModeLabels[] = {
    "Mono", "Dual Mono", "M", "S", "M/S", "Stereo"};
inline constexpr const char* kDrumTypeLabels[] = {"Toms", "Kick", "Snare",
                                                  "Room", "OH", "Parallel"};
inline constexpr const char* kEasyModeLabels[] = {"Squish", "Lift"};
inline constexpr const char* kEasyCharLabels[] = {"Normal", "Extreme"};
inline constexpr const char* kSatTypeLabels[] = {"Soft", "Tape", "Hard"};
inline constexpr const char* kDistortionLabels[] = {"Off", "Dist 2", "Dist 3",
                                                    "Clip"};
inline constexpr const char* kScSourceLabels[] = {"Internal", "External"};
inline constexpr const char* kMsModeLabels[] = {"Stereo", "M/S", "Mid", "Side"};
inline constexpr const char* kReelTypeLabels[] = {"Reel", "Cassette"};
inline constexpr const char* kTapeColorLabels[] = {"Normal", "Medium", "Bright"};
inline constexpr const char* kDuTapeMachineLabels[] = {
    "Ideal Tape", "80s 2 Tk.", "70s 24Tk.", "60s 2 Tk.", "60s Tube",
    "1/2 M.Tk."};
inline constexpr const char* kDuTapeSpeedLabels[] = {"30 ips", "15 ips",
                                                     "7 1/2 ips"};
inline constexpr const char* kDuTapeNrLabels[] = {"Off", "Type 1", "Type 2",
                                                  "Noiseless"};
inline constexpr const char* kAC1ModeLabels[] = {"AC1", "AC101"};

// --- front block, indices 0..69 -------------------------------------------
inline constexpr ParamSpec kFrontSpecs[kFrontCount] = {
    {"power", "Power", "Global", 0.0, 1.0, 1.0, true, false, true, nullptr, {}},
    {"input", "Input", "Input", 0.0, 1.0, 0.5, false, false, false, "dB", {}},
    {"polarity", "Polarity", "Input", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"color_model", "Colour", "Colour", 0.0, 15.0, 1.0, true, false, false,
     nullptr, labels(kColourLabels)},
    {"color_amount", "Colour Amount", "Colour", 0.0, 1.0, 0.35, false, false,
     false, nullptr, {}},
    {"hpf", "HPF", "Filters", 0.0, 1.0, 0.0, false, false, false, "Hz", {}},
    {"lpf", "LPF", "Filters", 0.0, 1.0, 0.0, false, false, false, "Hz", {}},
    {"eq_type", "EQ Model", "EQ", 0.0, 9.0, 0.0, true, false, false, nullptr,
     labels(kEqModelLabels)},
    {"eq_in", "EQ In", "EQ", 0.0, 1.0, 1.0, true, false, true, nullptr, {}},
    // 4K EQ band slots carried by the contract; applicable only when the
    // 4K EQ model is loaded.
    {"res_lf_gain", "LF Gain", "Dusk 4kE", 0.0, 1.0, 0.5, false, false, false,
     "dB", {}},
    {"res_lf_freq", "LF Freq", "Dusk 4kE", 0.0, 1.0, 0.7, false, false, false,
     "Hz", {}},
    {"res_lf_bell", "LF Bell", "Dusk 4kE", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"res_lm_gain", "LMF Gain", "Dusk 4kE", 0.0, 1.0, 0.5, false, false, false,
     "dB", {}},
    {"res_lm_freq", "LMF Freq", "Dusk 4kE", 0.0, 1.0, 0.637, false, false, false,
     "Hz", {}},
    {"res_lm_q", "LMF Q", "Dusk 4kE", 0.0, 1.0, 0.4, false, false, false,
     nullptr, {}},
    {"res_hm_gain", "HMF Gain", "Dusk 4kE", 0.0, 1.0, 0.5, false, false, false,
     "dB", {}},
    {"res_hm_freq", "HMF Freq", "Dusk 4kE", 0.0, 1.0, 0.655, false, false, false,
     "Hz", {}},
    {"res_hm_q", "HMF Q", "Dusk 4kE", 0.0, 1.0, 0.4, false, false, false,
     nullptr, {}},
    {"res_hf_gain", "HF Gain", "Dusk 4kE", 0.0, 1.0, 0.5, false, false, false,
     "dB", {}},
    {"res_hf_freq", "HF Freq", "Dusk 4kE", 0.0, 1.0, 0.707, false, false, false,
     "Hz", {}},
    {"res_hf_bell", "HF Bell", "Dusk 4kE", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"comp_type", "Comp Type", "Comp", 0.0, 1.0, 0.0, true, false, false,
     nullptr, labels(kCompTypeLabels)},
    {"comp_in", "Comp In", "Comp", 0.0, 1.0, 1.0, true, false, true, nullptr,
     {}},
    {"comp_threshold", "Comp Threshold", "Comp", 0.0, 1.0, 0.5, false, false,
     false, nullptr, {}},
    {"comp_makeup", "Comp Makeup", "Comp", 0.0, 1.0, 0.5, false, false, false,
     "dB", {}},
    {"comp_fast", "Comp Fast", "Comp", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"comp_auto", "Comp Auto", "Comp", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"gate_in", "Gate In", "Gate", 0.0, 1.0, 0.0, true, false, true, nullptr,
     {}},
    {"gate_threshold", "Gate Threshold", "Gate", 0.0, 1.0, 0.25, false, false,
     false, "dB", {}},
    {"gate_range", "Gate Range", "Gate", 0.0, 1.0, 0.6, false, false, false,
     "dB", {}},
    {"gate_release", "Gate Release", "Gate", 0.0, 1.0, 0.5, false, false,
     false, "ms", {}},
    {"gate_fast", "Gate Fast", "Gate", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"gate_mode", "Gate Mode", "Gate", 0.0, 2.0, 1.0, true, false, false,
     nullptr, labels(kGateModeLabels)},
    {"dyn_post", "Dyn Post", "Dynamics", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"output", "Output", "Output", 0.0, 1.0, 0.75, false, false, false, "dB",
     {}},
    {"oversample", "Oversampling", "Output", 0.0, 2.0, 2.0, true, false, false,
     nullptr, labels(kOversampleLabels)},
    {"gate_hold", "Gate Hold", "Gate", 0.0, 1.0, 0.0, false, false, false,
     "ms", {}},
    {"limiter_on", "Limiter", "Output", 0.0, 1.0, 1.0, true, false, true,
     nullptr, {}},
    {"bus", "Control Bus", "Global", 0.0, 8.0, 0.0, true, false, false, nullptr,
     {}},

    // Appended after the contract.
    {"comp_model", "Compressor", "Comp", 0.0, 11.0, 0.0, true, false, false,
     nullptr, labels(kCompModelLabels)},
    {"colour_in", "Colour In", "Colour", 0.0, 1.0, 1.0, true, false, true,
     nullptr, {}},
    {"eq_mix", "EQ Mix", "EQ", 0.0, 1.0, 1.0, false, false, false, nullptr, {}},
    {"comp_input", "Comp Input", "Comp", 0.0, 1.0, 0.6, false, false, false,
     nullptr, {}},
    {"comp_ratio", "Comp Ratio", "Comp", 0.0, 8.0, 3.0, true, false, false,
     nullptr, {}},
    {"comp_attack", "Comp Attack", "Comp", 0.0, 1.0, 0.5, false, false, false,
     nullptr, {}},
    {"comp_release", "Comp Release", "Comp", 0.0, 1.0, 0.5, false, false,
     false, nullptr, {}},
    {"comp_output", "Comp Output", "Comp", 0.0, 1.0, 0.5, false, false, false,
     nullptr, {}},
    {"comp_mix", "Comp Mix", "Comp", 0.0, 1.0, 1.0, false, false, false,
     nullptr, {}},
    {"comp_sc_hpf", "Sidechain HPF", "Comp", 0.0, 1.0, 0.0, false, false, false,
     nullptr, {}},
    {"comp_sc_source", "Sidechain", "Comp", 0.0, 1.0, 0.0, true, false, false,
     nullptr, labels(kScSourceLabels)},
    {"comp_distortion", "Distortion", "Comp", 0.0, 3.0, 0.0, true, false, false,
     nullptr, labels(kDistortionLabels)},
    {"comp_vca_link", "Link", "Comp", 0.0, 1.0, 1.0, false, false, false,
     nullptr, {}},
    {"comp_vca_auto", "Auto Release", "Comp", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"comp_knee", "Knee", "Comp", 0.0, 1.0, 0.5, false, false, false, nullptr,
     {}},
    {"comp_sat_drive", "Sat Drive", "Comp", 0.0, 1.0, 0.5, false, false, false,
     nullptr, {}},
    {"comp_attack_mode", "Attack Mode", "Comp", 0.0, 1.0, 0.0, true, false,
     false, nullptr, labels(kAttackModeLabels)},
    {"comp_stereo_mode", "Stereo Mode", "Comp", 0.0, 5.0, 5.0, true, false,
     false, nullptr, labels(kStereoModeLabels)},
    {"comp_ms_mode", "Stereo Mode", "Comp Output", 0.0, 3.0, 0.0, true, false,
     false, nullptr, labels(kMsModeLabels)},
    {"comp_beef", "Beef", "Comp", 0.0, 1.0, 0.35, false, false, false, nullptr,
     {}},
    {"comp_air", "Air", "Comp", 0.0, 1.0, 0.2, false, false, false, nullptr, {}},
    {"comp_drum_type", "Drum Type", "Comp", 0.0, 5.0, 2.0, true, false, false,
     nullptr, labels(kDrumTypeLabels)},
    {"comp_easy_mode", "Character", "Comp", 0.0, 1.0, 0.0, true, false, false,
     nullptr, labels(kEasyModeLabels)},
    {"comp_easy_char", "Intensity", "Comp", 0.0, 1.0, 0.0, true, false, false,
     nullptr, labels(kEasyCharLabels)},
    {"comp_sat_type", "Saturation", "Comp", 0.0, 2.0, 1.0, true, false, false,
     nullptr, labels(kSatTypeLabels)},
    {"deess_in", "De-Ess In", "De-Ess", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"deess_sens", "De-Ess Sens", "De-Ess", 0.0, 1.0, 0.45, false, false, false,
     nullptr, {}},
    {"deess_mix", "De-Ess Mix", "De-Ess", 0.0, 1.0, 0.5, false, false, false,
     nullptr, {}},
    {"deess_freq", "De-Ess Freq", "De-Ess", 0.0, 1.0, 0.55, false, false, false,
     "Hz", {}},
    {"deess_listen", "De-Ess Listen", "De-Ess", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"thd", "THD", "THD", 0.0, 1.0, 0.0, true, false, true, nullptr, {}},
};

// --- EQ block, adapted from EQ Suite's own model parameter table ----------
constexpr std::array<ParamSpec, kEqParamCount> makeEqSpecs() {
  std::array<ParamSpec, kEqParamCount> out{};
  for (uint32_t i = 0; i < kEqParamCount; ++i) {
    const eqs::ParamSpec& s =
        eqs::kParamSpecs[static_cast<uint32_t>(eqs::P_560_31) + i];
    ParamSpec p{};
    p.symbol = s.symbol;
    p.name = s.name;
    // The G-series console EQ is displayed as "Suite 4kG".
    p.module = (i >= 18 && i < 34) ? "Suite 4kG" : s.module;
    p.min = s.min;
    p.max = s.max;
    p.def = s.def;
    p.stepped = s.stepped;
    p.hidden = s.hidden;
    p.toggled = s.toggled;
    p.unit = s.unit;
    p.labels = Labels{s.labels.names, s.labels.count};
    out[i] = p;
  }
  return out;
}

inline constexpr std::array<ParamSpec, kEqParamCount> kEqSpecs = makeEqSpecs();

// --- colour blocks, every colour control except control 0 -----------------
inline constexpr ParamSpec kColourSpecs[kColourExtraCount] = {
    {"col_pat_character", "Character", "Patina", 0.0, 1.0, 0.5, false, false,
     false, nullptr, {}},
    {"col_pat_tone", "Tone", "Patina", 0.0, 1.0, 0.5, false, false, false,
     nullptr, {}},
    {"col_pat_mix", "Mix", "Patina", 0.0, 1.0, 1.0, false, false, false,
     nullptr, {}},
    {"col_pat_autogain", "Auto Gain", "Patina", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"col_reel_drive", "Drive", "Reel", 0.0, 1.0, 0.2, false, false, false,
     nullptr, {}},
    {"col_reel_wow", "Wow", "Reel", 0.0, 1.0, 0.1, false, false, false, nullptr,
     {}},
    {"col_reel_mix", "Mix", "Reel", 0.0, 1.0, 0.25, false, false, false, nullptr,
     {}},
    {"col_ember_tone", "Tone", "Ember", 0.0, 1.0, 0.5, false, false, false,
     nullptr, {}},
    {"col_ember_mix", "Mix", "Ember", 0.0, 1.0, 1.0, false, false, false,
     nullptr, {}},
    {"col_dutape_output", "Output", "DuTape", 0.0, 1.0, 0.667, false, false,
     false, nullptr, {}},
    {"col_dutape_machine", "Machine", "DuTape", 0.0, 5.0, 0.0, true, false,
     false, nullptr, labels(kDuTapeMachineLabels)},
    {"col_dutape_speed", "Speed", "DuTape", 0.0, 2.0, 0.0, true, false, false,
     nullptr, labels(kDuTapeSpeedLabels)},
    {"col_dutape_nr", "Noise Red.", "DuTape", 0.0, 3.0, 3.0, true, false, false,
     nullptr, labels(kDuTapeNrLabels)},
    {"col_dutape_dither", "Dither", "DuTape", 0.0, 1.0, 1.0, true, false, true,
     nullptr, {}},
    {"col_tapehead_trim", "Trim", "Tape Head", 0.0, 1.0, 0.86, false, false,
     false, nullptr, {}},
    {"col_tapehead_color", "Color", "Tape Head", 0.0, 2.0, 0.0, true, false,
     false, nullptr, labels(kTapeColorLabels)},
    {"col_tapehead_clip", "Clip", "Tape Head", 0.0, 1.0, 1.0, true, false, true,
     nullptr, {}},
    {"col_tubedriver_drive", "Drive", "Tube Driver", 0.0, 1.0, 0.2, false,
     false, false, nullptr, {}},
    {"col_tubedriver_bias", "Bias", "Tube Driver", 0.0, 1.0, 0.5, false, false,
     false, nullptr, {}},
    {"col_tubedriver_boost", "Boost", "Tube Driver", 0.0, 1.0, 0.0, true, false,
     true, nullptr, {}},
    {"col_tubedriver_output", "Output", "Tube Driver", 0.0, 1.0, 0.5, false,
     false, false, nullptr, {}},
    {"col_datube_balance", "Balance", "DaTube", 0.0, 1.0, 1.0, false, false,
     false, nullptr, {}},
    {"col_datube_output", "Output", "DaTube", 0.0, 1.0, 0.75, false, false,
     false, nullptr, {}},
    {"col_datube_bits", "Bit Reduction", "DaTube", 0.0, 1.0, 0.0, true, false,
     true, nullptr, {}},
    {"col_datube_fold", "Fold Back", "DaTube", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"col_fattener_color", "Color", "Fattener", 0.0, 1.0, 0.0, false, false,
     false, nullptr, {}},
    {"col_fattener_gain", "Gain", "Fattener", 0.0, 1.0, 0.5, false, false,
     false, nullptr, {}},
    {"col_ac1_output", "Output", "AC-1", 0.0, 1.0, 0.5, false, false, false,
     nullptr, {}},
    {"col_ac1_drive", "Drive", "AC-1", 0.0, 1.0, 0.5, false, false, false,
     nullptr, {}},
    {"col_ac1_comp", "Comp", "AC-1", 0.0, 1.0, 0.11, false, false, false, nullptr,
     {}},
    {"col_ac1_attack", "Attack", "AC-1", 0.0, 1.0, 0.04, false, false, false,
     nullptr, {}},
    {"col_ac1_release", "Release", "AC-1", 0.0, 1.0, 0.57, false, false, false,
     nullptr, {}},
    {"col_ac1_mode", "Mode", "AC-1", 0.0, 1.0, 0.0, true, false, false, nullptr,
     labels(kAC1ModeLabels)},
    {"col_bloom_effect", "Effect", "Bloom", 0.0, 1.0, 0.0, false, false, false,
     nullptr, {}},
    {"col_bloom_curve", "Curve", "Bloom", 0.0, 1.0, 0.5, false, false, false,
     nullptr, {}},
    {"col_bloom_output", "Output", "Bloom", 0.0, 1.0, 1.0, false, false, false,
     nullptr, {}},
    {"col_bloom_split", "Band Split", "Bloom", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"col_bloom_clip", "Clip", "Bloom", 0.0, 1.0, 1.0, true, false, true,
     nullptr, {}},
    {"col_density_effect", "Density", "Density", 0.0, 1.0, 0.5, false, false,
     false, nullptr, {}},
    {"col_density_output", "Output", "Density", 0.0, 1.0, 0.5, false, false,
     false, nullptr, {}},
    {"col_crush_rate", "Rate", "Crush", 0.0, 1.0, 1.0, false, false, false,
     nullptr, {}},
    {"col_crush_tone", "Tone", "Crush", 0.0, 1.0, 1.0, false, false, false,
     nullptr, {}},
    {"col_crush_mix", "Mix", "Crush", 0.0, 1.0, 1.0, false, false, false,
     nullptr, {}},
};

inline constexpr ParamSpec kFeqSpecs[kFocusEqCount] = {
    {"feq_type", "EQ Slope", "Channel EQ", 0.0, 1.0, 0.0, true, false, false,
     nullptr, labels(kFeqSlopeLabels)},
    {"feq_all", "All EQ", "Channel EQ", 0.0, 1.0, 1.0, true, false, true, nullptr,
     {}},
    {"feq_lf_gain", "LF", "Channel EQ", 0.0, 1.0, 0.5, false, false, false, "dB",
     {}},
    {"feq_lf_freq", "LF Freq", "Channel EQ", 0.0, 1.0, 0.70, false, false, false,
     "Hz", {}},
    {"feq_lf_bell", "LF Bell", "Channel EQ", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"feq_lf_in", "LF In", "Channel EQ", 0.0, 1.0, 1.0, true, false, true, nullptr,
     {}},
    {"feq_lm_gain", "LMF", "Channel EQ", 0.0, 1.0, 0.5, false, false, false, "dB",
     {}},
    {"feq_lm_freq", "LMF Freq", "Channel EQ", 0.0, 1.0, 0.5, false, false, false,
     "Hz", {}},
    {"feq_lm_q", "LMF Q", "Channel EQ", 0.0, 1.0, 0.4, false, false, false,
     nullptr, {}},
    {"feq_lm_in", "LMF In", "Channel EQ", 0.0, 1.0, 1.0, true, false, true,
     nullptr, {}},
    {"feq_lm_x3", "LMF x3", "Channel EQ", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"feq_hm_gain", "HMF", "Channel EQ", 0.0, 1.0, 0.5, false, false, false, "dB",
     {}},
    {"feq_hm_freq", "HMF Freq", "Channel EQ", 0.0, 1.0, 0.5, false, false, false,
     "Hz", {}},
    {"feq_hm_q", "HMF Q", "Channel EQ", 0.0, 1.0, 0.4, false, false, false,
     nullptr, {}},
    {"feq_hm_in", "HMF In", "Channel EQ", 0.0, 1.0, 1.0, true, false, true,
     nullptr, {}},
    {"feq_hm_x3", "HMF x3", "Channel EQ", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"feq_hf_gain", "HF", "Channel EQ", 0.0, 1.0, 0.5, false, false, false, "dB",
     {}},
    {"feq_hf_freq", "HF Freq", "Channel EQ", 0.0, 1.0, 0.707, false, false, false,
     "Hz", {}},
    {"feq_hf_bell", "HF Bell", "Channel EQ", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"feq_hf_in", "HF In", "Channel EQ", 0.0, 1.0, 1.0, true, false, true, nullptr,
     {}},
    {"feq_peak_gain", "Peak", "Channel EQ", 0.0, 1.0, 0.5, false, false, false,
     "dB", {}},
    {"feq_peak_freq", "Peak Freq", "Channel EQ", 0.0, 1.0, 0.3, false, false,
     false, "Hz", {}},
    {"feq_peak_in", "Peak In", "Channel EQ", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"feq_peak_x10", "Peak x10", "Channel EQ", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"feq_hpf", "HPF", "Channel EQ", 0.0, 1.0, 0.0, false, false, false, "Hz", {}},
    {"feq_lpf", "LPF", "Channel EQ", 0.0, 1.0, 0.0, false, false, false, "Hz", {}},
    {"feq_hpf_x3", "HPF x3", "Channel EQ", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"feq_lpf_div3", "LPF /3", "Channel EQ", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
};

inline constexpr ParamSpec k4kSpecs[kEq4kExtraCount] = {
    {"eq4k_hpf", "HPF", "Dusk 4kE", 0.0, 1.0, 0.0, false, false, false, "Hz", {}},
    {"eq4k_lpf", "LPF", "Dusk 4kE", 0.0, 1.0, 0.0, false, false, false, "Hz", {}},
    {"eq4k_type", "EQ Type", "Dusk 4kE", 0.0, 1.0, 0.0, true, false, false, nullptr,
     labels(k4kTypeLabels)},
};

inline constexpr ParamSpec kC4cSpecs[kChannel4CompCount] = {
    {"c4c_ratio", "Ratio", "Channel 4 Comp", 0.0, 1.0, 0.75, false, false,
     false, nullptr, {}},
    {"c4c_threshold", "Thresh", "Channel 4 Comp", 0.0, 1.0, 0.5, false, false,
     false, "dB", {}},
    {"c4c_release", "Release", "Channel 4 Comp", 0.0, 1.0, 0.5, false, false,
     false, "ms", {}},
    {"c4c_fast", "Fast Atk", "Channel 4 Comp", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
    {"c4c_rel", "REL", "Channel 4 Comp", 0.0, 1.0, 0.0, true, false, true,
     nullptr, {}},
};

inline constexpr const ParamSpec& spec(uint32_t id) noexcept {
  if (id < kFrontCount) {
    return kFrontSpecs[id];
  }
  if (id < kFrontCount + kEqParamCount) {
    return kEqSpecs[id - kEqParamBase];
  }
  if (id < kColourExtraBase + kColourExtraCount) {
    return kColourSpecs[id - kColourExtraBase];
  }
  if (id < static_cast<uint32_t>(P_4K_HPF)) {
    return kFeqSpecs[id - static_cast<uint32_t>(P_FEQ_BASE)];
  }
  if (id < static_cast<uint32_t>(P_C4C_BASE)) {
    return k4kSpecs[id - static_cast<uint32_t>(P_4K_HPF)];
  }
  return kC4cSpecs[id - static_cast<uint32_t>(P_C4C_BASE)];
}

// --- bay control tables ----------------------------------------------------
// A control as shown in a bay's swapped panel.  The order here is also the
// order of the editor rows and of the host's applicability check.
struct BayControl {
  uint32_t param;
  const char* label;
};

struct BayControls {
  const BayControl* items = nullptr;
  int count = 0;
};

template <size_t N>
constexpr BayControls bay(const BayControl (&arr)[N]) noexcept {
  return BayControls{arr, static_cast<int>(N)};
}

inline constexpr BayControl kCompCtl76[] = {
    {P_COMP_INPUT, "Input"},   {P_COMP_RATIO, "Ratio"},
    {P_COMP_ATTACK, "Attack"}, {P_COMP_RELEASE, "Release"},
    {P_COMP_MAKEUP, "Makeup"}, {P_COMP_OUTPUT, "Output"},
    {P_COMP_MIX, "Mix"},       {P_COMP_AUTO, "Auto"},
    {P_COMP_SC_SOURCE, "Sidechain"}};
inline constexpr BayControl kCompCtl2A[] = {
    {P_COMP_THRESHOLD, "Peak Red."}, {P_COMP_RATIO, "Limit / Comp"},
    {P_COMP_MAKEUP, "Gain"},         {P_COMP_OUTPUT, "Output"},
    {P_COMP_MIX, "Mix"},             {P_COMP_AUTO, "Auto"},
    {P_COMP_SC_SOURCE, "Sidechain"}};
inline constexpr BayControl kCompCtl3A[] = {
    {P_COMP_THRESHOLD, "Peak Red."}, {P_COMP_MAKEUP, "Gain"},
    {P_COMP_OUTPUT, "Output"},       {P_COMP_MIX, "Mix"},
    {P_COMP_AUTO, "Auto"},           {P_COMP_SC_SOURCE, "Sidechain"}};
inline constexpr BayControl kCompCtlXpress[] = {
    {P_COMP_INPUT, "Input"},   {P_COMP_RATIO, "Ratio"},
    {P_COMP_ATTACK, "Attack"}, {P_COMP_RELEASE, "Release"},
    {P_COMP_OUTPUT, "Output"}, {P_COMP_MIX, "Mix"},
    {P_COMP_SC_HPF, "SC HPF"}, {P_COMP_DISTORTION, "Distortion"},
    {P_COMP_AUTO, "Auto"},     {P_COMP_SC_SOURCE, "Sidechain"}};
inline constexpr BayControl kCompCtlVca[] = {
    {P_COMP_THRESHOLD, "Threshold"}, {P_COMP_RATIO, "Ratio"},
    {P_COMP_ATTACK, "Attack"},       {P_COMP_RELEASE, "Release"},
    {P_COMP_MAKEUP, "Makeup"},       {P_COMP_MIX, "Mix"},
    {P_COMP_SC_HPF, "SC HPF"},       {P_COMP_VCA_LINK, "Link"},
    {P_COMP_VCA_AUTO, "Auto Rel."},  {P_COMP_AUTO, "Auto Makeup"},
    {P_COMP_SC_SOURCE, "Sidechain"}};
inline constexpr BayControl kCompCtlClean[] = {
    {P_COMP_INPUT, "Input"},       {P_COMP_THRESHOLD, "Threshold"},
    {P_COMP_RATIO, "Ratio"},       {P_COMP_ATTACK, "Attack"},
    {P_COMP_RELEASE, "Release"},   {P_COMP_KNEE, "Knee"},
    {P_COMP_MAKEUP, "Makeup"},     {P_COMP_OUTPUT, "Output"},
    {P_COMP_MIX, "Mix"},           {P_COMP_SC_HPF, "SC HPF"},
    {P_COMP_DISTORTION, "Distortion"}, {P_COMP_AUTO, "Auto"},
    {P_COMP_SC_SOURCE, "Sidechain"}};
inline constexpr BayControl kCompCtlMolot[] = {
    {P_COMP_INPUT, "Input"},         {P_COMP_THRESHOLD, "Threshold"},
    {P_COMP_RATIO, "Ratio"},         {P_COMP_ATTACK, "Attack"},
    {P_COMP_RELEASE, "Release"},     {P_COMP_MAKEUP, "Makeup"},
    {P_COMP_MIX, "Mix"},             {P_COMP_DISTORTION, "Distortion"},
    {P_COMP_KNEE, "Knee"},           {P_COMP_SAT_DRIVE, "Sat Drive"},
    {P_COMP_ATTACK_MODE, "Attack Mode"}, {P_COMP_STEREO_MODE, "Stereo Mode"},
    {P_COMP_SC_HPF, "SC HPF"},       {P_COMP_AUTO, "Auto"},
    {P_COMP_SC_SOURCE, "Sidechain"}};
inline constexpr BayControl kCompCtlRed[] = {
    {P_COMP_INPUT, "Input"},       {P_COMP_THRESHOLD, "Threshold"},
    {P_COMP_RATIO, "Ratio"},       {P_COMP_ATTACK, "Attack"},
    {P_COMP_RELEASE, "Release"},   {P_COMP_KNEE, "Knee"},
    {P_COMP_MAKEUP, "Makeup"},     {P_COMP_OUTPUT, "Output"},
    {P_COMP_MIX, "Mix"},           {P_COMP_SC_HPF, "SC HPF"},
    {P_COMP_VCA_AUTO, "Auto Rel."}, {P_COMP_AUTO, "Auto Makeup"},
    {P_COMP_SC_SOURCE, "Sidechain"}};
inline constexpr BayControl kCompCtlEasy[] = {
    {P_COMP_INPUT, "Input"},         {P_COMP_THRESHOLD, "Threshold"},
    {P_COMP_OUTPUT, "Output"},       {P_COMP_MIX, "Mix"},
    {P_COMP_BEEF, "Beef"},           {P_COMP_AIR, "Air"},
    {P_COMP_DRUM_TYPE, "Drum Type"}, {P_COMP_EASY_MODE, "Character"},
    {P_COMP_EASY_CHAR, "Intensity"}, {P_COMP_SAT_TYPE, "Saturation"},
    {P_COMP_SAT_DRIVE, "Sat Drive"}, {P_COMP_SC_HPF, "SC HPF"},
    {P_COMP_VCA_LINK, "Link"},       {P_COMP_AUTO, "Auto"},
    {P_COMP_SC_SOURCE, "Sidechain"}};
inline constexpr BayControl kCompCtlFocus[] = {
    {P_COMP_THRESHOLD, "Threshold"}, {P_COMP_RATIO, "Ratio"},
    {P_COMP_ATTACK, "Attack"},       {P_COMP_RELEASE, "Release"},
    {P_COMP_MAKEUP, "Makeup"},       {P_COMP_FAST, "Fast"},
    {P_COMP_AUTO, "Auto"},           {P_COMP_TYPE, "Type"}};

inline constexpr BayControl kCompCtlChannel4[] = {
    {P_C4C_RATIO, "Ratio"},     {P_C4C_THRESHOLD, "Thresh"},
    {P_C4C_RELEASE, "Release"}, {P_C4C_FAST, "Fast Atk"},
    {P_C4C_REL, "REL"}};

inline constexpr BayControls kCompModelControlParams[12] = {
    bay(kCompCtl76),     bay(kCompCtl76),  bay(kCompCtl2A),
    bay(kCompCtl3A),     bay(kCompCtlXpress), bay(kCompCtlVca),
    bay(kCompCtlClean),  bay(kCompCtlMolot), bay(kCompCtlRed),
    bay(kCompCtlEasy),   bay(kCompCtlFocus), bay(kCompCtlChannel4)};

inline constexpr BayControl kColCtlPatina[] = {
    {P_COLOR_AMOUNT, "Drive"}, {P_COL_PAT_CHARACTER, "Character"},
    {P_COL_PAT_TONE, "Tone"},  {P_COL_PAT_MIX, "Mix"},
    {P_COL_PAT_AUTOGAIN, "Auto Gain"}};
inline constexpr BayControl kColCtlReel[] = {
    {P_COLOR_AMOUNT, "Type"}, {P_COL_REEL_DRIVE, "Drive"},
    {P_COL_REEL_WOW, "Wow"},  {P_COL_REEL_MIX, "Mix"}};
inline constexpr BayControl kColCtlEmber[] = {
    {P_COLOR_AMOUNT, "Amount"}, {P_COL_EMBER_TONE, "Tone"},
    {P_COL_EMBER_MIX, "Mix"}};
inline constexpr BayControl kColCtlDuTape[] = {
    {P_COLOR_AMOUNT, "Input"}, {P_COL_DUTAPE_OUTPUT, "Output"},
    {P_COL_DUTAPE_MACHINE, "Machine"}, {P_COL_DUTAPE_SPEED, "Speed"},
    {P_COL_DUTAPE_NR, "Noise Red."}, {P_COL_DUTAPE_DITHER, "Dither"}};
inline constexpr BayControl kColCtlTapeHead[] = {
    {P_COLOR_AMOUNT, "Drive"}, {P_COL_TAPEHEAD_TRIM, "Trim"},
    {P_COL_TAPEHEAD_COLOR, "Color"}, {P_COL_TAPEHEAD_CLIP, "Clip"}};
inline constexpr BayControl kColCtlTubeDriver[] = {
    {P_COLOR_AMOUNT, "Input"}, {P_COL_TUBEDRIVER_DRIVE, "Drive"},
    {P_COL_TUBEDRIVER_BIAS, "Bias"}, {P_COL_TUBEDRIVER_BOOST, "Boost"},
    {P_COL_TUBEDRIVER_OUTPUT, "Output"}};
inline constexpr BayControl kColCtlDaTube[] = {
    {P_COLOR_AMOUNT, "Drive"}, {P_COL_DATUBE_BALANCE, "Balance"},
    {P_COL_DATUBE_OUTPUT, "Output"}, {P_COL_DATUBE_BITS, "Bit Reduction"},
    {P_COL_DATUBE_FOLD, "Fold Back"}};
inline constexpr BayControl kColCtlFattener[] = {
    {P_COLOR_AMOUNT, "Fattness"}, {P_COL_FATTENER_COLOR, "Color"},
    {P_COL_FATTENER_GAIN, "Gain"}};
inline constexpr BayControl kColCtlAC1[] = {
    {P_COLOR_AMOUNT, "Input"}, {P_COL_AC1_OUTPUT, "Output"},
    {P_COL_AC1_DRIVE, "Drive"}, {P_COL_AC1_COMP, "Comp"},
    {P_COL_AC1_ATTACK, "Attack"}, {P_COL_AC1_RELEASE, "Release"},
    {P_COL_AC1_MODE, "Mode"}};
inline constexpr BayControl kColCtlBloom[] = {
    {P_COLOR_AMOUNT, "Input"}, {P_COL_BLOOM_EFFECT, "Effect"},
    {P_COL_BLOOM_CURVE, "Curve"}, {P_COL_BLOOM_OUTPUT, "Output"},
    {P_COL_BLOOM_SPLIT, "Band Split"}, {P_COL_BLOOM_CLIP, "Clip"}};
inline constexpr BayControl kColCtlDensity[] = {
    {P_COLOR_AMOUNT, "Input"}, {P_COL_DENSITY_EFFECT, "Density"},
    {P_COL_DENSITY_OUTPUT, "Output"}};
inline constexpr BayControl kColCtlCrush[] = {
    {P_COLOR_AMOUNT, "Bits"}, {P_COL_CRUSH_RATE, "Rate"},
    {P_COL_CRUSH_TONE, "Tone"}, {P_COL_CRUSH_MIX, "Mix"}};

inline constexpr BayControls kColourModelControlParams[16] = {
    bay(kColCtlPatina), bay(kColCtlPatina), bay(kColCtlPatina),
    bay(kColCtlPatina), bay(kColCtlPatina), bay(kColCtlReel),
    bay(kColCtlEmber),  bay(kColCtlDuTape), bay(kColCtlTapeHead),
    bay(kColCtlTubeDriver), bay(kColCtlDaTube), bay(kColCtlFattener),
    bay(kColCtlAC1),    bay(kColCtlBloom),  bay(kColCtlDensity),
    bay(kColCtlCrush)};

// First control index and count inside the 96-parameter EQ block.  The order
// matches eqs::Model and the parametric table in eq-suite/src/params.hpp.
inline constexpr int kEqModelFirst[8] = {0, 10, 18, 34, 42, 49, 65, 74};
inline constexpr int kEqModelControls[8] = {10, 8, 16, 8, 7, 16, 9, 22};

// Owner of each colour block parameter: -1 = Patina (models 0..4), otherwise
// the ColourModel index that owns the control.
inline constexpr int kColourParamOwner[kColourExtraCount] = {
    -1, -1, -1, -1,            // Patina extras
    5, 5, 5,                   // Reel
    6, 6,                      // Ember
    7, 7, 7, 7, 7,             // DuTape
    8, 8, 8,                   // Tape Head
    9, 9, 9, 9,                // Tube Driver
    10, 10, 10, 10,            // DaTube
    11, 11,                    // Fattener
    12, 12, 12, 12, 12, 12,    // AC-1
    13, 13, 13, 13, 13,        // Bloom
    14, 14,                    // Density
    15, 15, 15};               // Crush

// --- picker helpers --------------------------------------------------------
inline int clampEqModel(int m) noexcept {
  return m < 0 ? 0 : (m > 9 ? 9 : m);
}
inline int clampCompModel(int m) noexcept {
  return m < 0 ? 0 : (m > 11 ? 11 : m);
}
inline int clampColourModel(int m) noexcept {
  return m < 0 ? 0 : (m > 15 ? 15 : m);
}

inline double snapParamValue(uint32_t p, double v) noexcept {
  const ParamSpec& s = spec(p);
  if (!std::isfinite(v)) {
    return s.def;
  }
  v = std::min(std::max(v, s.min), s.max);
  if (s.stepped) {
    v = std::floor(v + 0.5);
  }
  return v;
}

class Shared {
public:
  Shared() noexcept {
    for (uint32_t p = 0; p < P_COUNT; ++p) {
      values_[p].store(spec(p).def, std::memory_order_relaxed);
      dirty_[p].store(false, std::memory_order_relaxed);
    }
  }

  double get(uint32_t p) const noexcept {
    return values_[p].load(std::memory_order_relaxed);
  }

  void set(uint32_t p, double v) noexcept {
    values_[p].store(snapParamValue(p, v), std::memory_order_relaxed);
    dirty_[p].store(true, std::memory_order_release);
  }

  void setFromHost(uint32_t p, double v) noexcept {
    values_[p].store(snapParamValue(p, v), std::memory_order_relaxed);
  }

  bool takeDirty(uint32_t p) noexcept {
    return dirty_[p].exchange(false, std::memory_order_acquire);
  }

  bool isDirty(uint32_t p) const noexcept {
    return dirty_[p].load(std::memory_order_acquire);
  }

  bool anyDirty() const noexcept {
    for (uint32_t p = 0; p < P_COUNT; ++p) {
      if (dirty_[p].load(std::memory_order_acquire)) {
        return true;
      }
    }
    return false;
  }

  int colourModel() const noexcept {
    return clampColourModel(
        static_cast<int>(get(P_COLOR_MODEL) + 0.5));
  }
  int compModel() const noexcept {
    return clampCompModel(static_cast<int>(get(P_COMP_MODEL) + 0.5));
  }
  int eqModel() const noexcept {
    return clampEqModel(static_cast<int>(get(P_EQ_TYPE) + 0.5));
  }

  std::atomic<float> inPeakLDb{-120.0f};
  std::atomic<float> inPeakRDb{-120.0f};
  std::atomic<float> outPeakLDb{-120.0f};
  std::atomic<float> outPeakRDb{-120.0f};
  std::atomic<float> outPeakDb{-120.0f};
  std::atomic<float> compGrDb{0.0f};
  std::atomic<float> gateGrDb{0.0f};
  std::atomic<float> deessGrDb{0.0f};
  std::atomic<int> eqResponseSeq{0};  // reserved for a future curve display

private:
  std::atomic<double> values_[P_COUNT];
  std::atomic<bool> dirty_[P_COUNT];
};

// --- per-pick parameter applicability -------------------------------------
// Mirrors (and extends) Comp Suite's paramAppliesToModel: parameters of an
// inactive model keep their index and value but are hidden in the host and
// editor.  The decision is derived from the same bay tables the editor uses.
inline bool compParamApplies(uint32_t p, int compModel) noexcept {
  if (p == P_COMP_MODEL || p == P_COMP_IN) {
    return true;
  }
  if (p == P_COMP_AUTO) {
    return compModel != 11;  // Channel 4 Comp has no auto make-up
  }
  if (compModel == 11) {
    return false;  // its own controls are handled by paramAppliesToPicks
  }
  if (p == P_COMP_TYPE || p == P_COMP_FAST) {
    return compModel == 10;
  }
  switch (p) {
    case P_COMP_THRESHOLD:
    case P_COMP_MAKEUP:
    case P_COMP_INPUT:
    case P_COMP_RATIO:
    case P_COMP_ATTACK:
    case P_COMP_RELEASE:
    case P_COMP_OUTPUT:
    case P_COMP_MIX:
    case P_COMP_SC_HPF:
    case P_COMP_SC_SOURCE:
    case P_COMP_DISTORTION:
    case P_COMP_VCA_LINK:
    case P_COMP_VCA_AUTO:
    case P_COMP_KNEE:
    case P_COMP_SAT_DRIVE:
    case P_COMP_ATTACK_MODE:
    case P_COMP_STEREO_MODE:
    case P_COMP_MS_MODE:
    case P_COMP_BEEF:
    case P_COMP_AIR:
    case P_COMP_DRUM_TYPE:
    case P_COMP_EASY_MODE:
    case P_COMP_EASY_CHAR:
    case P_COMP_SAT_TYPE:
      break;
    default:
      return true;
  }
  // Membership in the active model's bay control list.
  const auto& list = kCompModelControlParams[compModel < 0
                                                 ? 0
                                                 : (compModel > 11 ? 11
                                                                   : compModel)];
  for (int i = 0; i < list.count; ++i) {
    if (list.items[i].param == p) {
      return true;
    }
  }
  return false;
}

inline bool paramAppliesToPicks(uint32_t p, int eqModel, int compModel,
                                int colourModel) noexcept {
  const int eq = clampEqModel(eqModel);
  if (p >= P_RES_LF_GAIN && p <= P_RES_HF_BELL) {
    return eq == 9;  // 4K EQ band controls
  }
  if (p >= P_FEQ_BASE && p < static_cast<uint32_t>(P_4K_HPF)) {
    return eq == 8;  // Focus EQ controls
  }
  if (p >= static_cast<uint32_t>(P_4K_HPF) && p < static_cast<uint32_t>(P_C4C_BASE)) {
    return eq == 9;  // 4K EQ extra controls
  }
  if (p >= static_cast<uint32_t>(P_C4C_BASE) && p < P_COUNT) {
    return clampCompModel(compModel) == 11;  // Channel 4 Comp controls
  }
  if (p >= P_EQ_BASE && p <= P_EQ_LAST) {
    if (eq >= 8) return false;  // Focus / 4K use their own parameter blocks
    const uint32_t k = p - P_EQ_BASE;
    const int first = kEqModelFirst[eq];
    return k >= static_cast<uint32_t>(first) &&
           k < static_cast<uint32_t>(first + kEqModelControls[eq]) &&
           !kEqSpecs[k].hidden;
  }
  if (p >= P_COL_BASE && p < static_cast<uint32_t>(P_FEQ_BASE)) {
    const int owner = kColourParamOwner[p - P_COL_BASE];
    const int m = clampColourModel(colourModel);
    return owner < 0 ? m < 5 : owner == m;
  }
  if (p == P_COMP_TYPE || p == P_COMP_FAST) {
    return clampCompModel(compModel) == 10;
  }
  return compParamApplies(p, clampCompModel(compModel));
}

} // namespace ccs

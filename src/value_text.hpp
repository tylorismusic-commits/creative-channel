// Creative Channel Suite — value text and typed entry
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One formatter serves the host parameter list (CLAP textToValue /
// valueToText), the LV2 TTL generator, typed right-click entry and the
// editor readouts.  EQ block values reuse EQ Suite's own formatter so the
// readouts match EQ Suite exactly.
#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include <hdsp/hdsp.hpp>

#include "../third_party/suite-pool/eq/value_text.hpp"
#include "../third_party/suite-pool/focus/controls.hpp"
#include "../third_party/suite-pool/suite-channel/dsp/controls.hpp"
#include "params.hpp"
#include "dsp/pool.hpp"

namespace ccs {

inline std::string lowerText(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return s;
}

inline std::string trimText(const std::string& s) {
  const size_t a = s.find_first_not_of(" \t\r\n");
  if (a == std::string::npos) {
    return {};
  }
  const size_t b = s.find_last_not_of(" \t\r\n");
  return s.substr(a, b - a + 1);
}

inline std::string fmtHz(float hz) {
  char buf[32];
  if (hz >= 1000.0f) {
    std::snprintf(buf, sizeof(buf), "%.2g kHz", hz * 0.001f);
  } else {
    std::snprintf(buf, sizeof(buf), "%.0f Hz", hz);
  }
  return buf;
}

inline std::string fmtDbSigned(float db) {
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%+.1f dB", db);
  return buf;
}

inline std::string fmtPercent(double v) {
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%.0f%%", v * 100.0);
  return buf;
}

inline bool isEqParam(uint32_t id) noexcept {
  return id >= P_EQ_BASE && id <= P_EQ_LAST;
}

// Fills an eqs::Shared with this plugin's EQ block so EQ Suite's formatter
// and parser see the same cross-parameter values.
inline void fillEqShared(const Shared& s, eqs::Shared& es) {
  for (uint32_t k = 0; k < 96; ++k) {
    es.setFromHost(static_cast<uint32_t>(eqs::P_560_31) + k,
                   s.get(P_EQ_BASE + k));
  }
  es.setFromHost(eqs::P_MODEL, static_cast<double>(s.eqModel()));
  es.setFromHost(eqs::P_ENABLED, s.get(P_EQ_IN));
  es.setFromHost(eqs::P_OUTPUT, 0.5);
  es.setFromHost(eqs::P_MIX, s.get(P_EQ_MIX));
  es.setFromHost(eqs::P_OVERSAMPLE, 0.0);
}

// Name shown in flat host lists: "Neve 1073 Low Gain", "Reel Drive", ...
inline std::string paramDisplayName(uint32_t id) {
  const ParamSpec& sp = spec(id);
  if (isEqParam(id)) {
    const uint32_t k = id - P_EQ_BASE;
    return std::string(kEqSpecs[k].module) + " " + kEqSpecs[k].name;
  }
  return sp.name;
}

inline std::string paramGroup(uint32_t id) {
  const ParamSpec& sp = spec(id);
  if (id == P_COLOR_AMOUNT) {
    return std::string("Colour · ") +
           kColourLabels[clampColourModel(0)];
  }
  return sp.module;
}

inline std::string formatParamValue(const Shared& s, uint32_t id,
                                    double value) {
  if (isEqParam(id)) {
    eqs::Shared es;
    fillEqShared(s, es);
    return eqs::formatParamValue(
        es, static_cast<uint32_t>(eqs::P_560_31) + (id - P_EQ_BASE), value);
  }
  const ParamSpec& sp = spec(id);
  const int comp = s.compModel();
  const int colour = s.colourModel();
  char buf[64];

  if (sp.labels.count > 0) {
    const int i = std::clamp(
        static_cast<int>(std::lround(value - sp.min)), 0, sp.labels.count - 1);
    return sp.labels.names[i];
  }
  if (sp.toggled) {
    return value > 0.5 ? "On" : "Off";
  }
  if (sp.stepped && sp.labels.count == 0) {
    // Plain stepped controls without option names (ratios, gate hold, ...)
    // are formatted by the switch below; only an otherwise unknown one falls
    // back to On/Off at the end.
  }

  switch (id) {
    case P_COLOR_MODEL:
      return kColourModelNames[clampColourModel(
          static_cast<int>(std::lround(value)))];
    case P_EQ_TYPE:
      return kEqModelNames[clampEqModel(
          static_cast<int>(std::lround(value)))];
    case P_COMP_MODEL:
      return kCompModelNames[clampCompModel(
          static_cast<int>(std::lround(value)))];
    case P_BUS: {
      const int b = static_cast<int>(std::lround(value));
      if (b <= 0) return "Off";
      std::snprintf(buf, sizeof(buf), "%c", 'A' + std::min(b - 1, 7));
      return buf;
    }
    case P_COLOR_AMOUNT:
      switch (static_cast<ColourModel>(colour)) {
        case ColourModel::Reel:
          return value > 0.5 ? "Cassette" : "Reel";
        case ColourModel::Crush: {
          std::snprintf(buf, sizeof(buf), "%.1f bits",
                        1.0 + 15.0 * std::clamp(value, 0.0, 1.0));
          return buf;
        }
        case ColourModel::Ember:
        case ColourModel::Fattener: {
          std::snprintf(buf, sizeof(buf), "%.0f", value * 100.0);
          return buf;
        }
        default:
          return fmtPercent(value);
      }
    case P_HPF:
      return value <= 0.001 ? "Off"
                            : fmtHz(suite::hpfHz(static_cast<float>(value)));
    case P_LPF:
      return value <= 0.001 ? "Off"
                            : fmtHz(suite::lpfHz(static_cast<float>(value)));
    case P_INPUT:
      return fmtDbSigned(suite::inputGainDb(static_cast<float>(value)));
    case P_OUTPUT: {
      if (value <= 0.0) return "Off";
      return fmtDbSigned(suite::outputGainDb(static_cast<float>(value)));
    }
    case P_COMP_THRESHOLD:
      if (comp == 10) {
        return fmtDbSigned(suite::compThresholdDb(static_cast<float>(value)));
      }
      if (comp == 2 || comp == 3) {
        std::snprintf(buf, sizeof(buf), "%.0f", value * 100.0);
        return buf;
      }
      if (comp == 5) {
        std::snprintf(buf, sizeof(buf), "%.1f dB", -30.0 + 40.0 * value);
        return buf;
      }
      if (comp == 6 || comp == 7 || comp == 8) {
        std::snprintf(buf, sizeof(buf), "%.1f dB", -40.0 + 40.0 * value);
        return buf;
      }
      return fmtPercent(value);
    case P_COMP_MAKEUP:
      if (comp == 10) {
        return fmtDbSigned(suite::compMakeupDb(static_cast<float>(value)));
      }
      std::snprintf(buf, sizeof(buf), "%+.1f dB", 20.0 * (value - 0.5));
      return buf;
    case P_COMP_INPUT:
      if (comp <= 1 || comp == 4) {
        const double db =
            -80.0 + 103.0 * std::sqrt(std::clamp(value, 0.0, 1.0));
        if (db <= -79.0) return "Off";
        std::snprintf(buf, sizeof(buf), "%+.1f dB", db);
      } else if (comp == 6) {
        std::snprintf(buf, sizeof(buf), "%+.1f dB", -30.0 + 60.0 * value);
      } else if (comp == 7) {
        std::snprintf(buf, sizeof(buf), "%+.1f dB", -12.0 + 24.0 * value);
      } else if (comp == 8 || comp == 9) {
        std::snprintf(buf, sizeof(buf), "%+.1f dB", -18.0 + 36.0 * value);
      } else {
        std::snprintf(buf, sizeof(buf), "%.0f%%", value * 100.0);
      }
      return buf;
    case P_COMP_OUTPUT:
      if (comp == 2 || comp == 3) {
        return value > 0.5 ? "+6 dB" : "0 dB";
      }
      if (comp == 7) {
        return fmtPercent(value);
      }
      std::snprintf(buf, sizeof(buf), "%+.1f dB", -12.0 + 24.0 * value);
      return buf;
    case P_COMP_RATIO: {
      const int step = hdsp::ratioStepFrom(static_cast<float>(value));
      if (comp == 8) {
        static constexpr float kRed[6] = {1.5f, 2.0f, 3.0f, 5.0f, 7.0f, 10.0f};
        std::snprintf(buf, sizeof(buf), "%.1f:1",
                      kRed[std::min(std::max(step, 0), 5)]);
      } else if (comp == 7 && hdsp::ratioFromStep(step) > 10.9) {
        return "Limit";
      } else if (comp == 2 || comp == 3) {
        return step >= 4 ? "Limit" : "Compress";
      } else if (comp <= 1 && step >= 8) {
        return "ALL";
      } else {
        std::snprintf(buf, sizeof(buf), "%.1f:1", hdsp::ratioFromStep(step));
      }
      return buf;
    }
    case P_COMP_ATTACK: {
      if (comp == 10) {
        return std::to_string(static_cast<int>(
                   std::lround(suite::compAttackMs(static_cast<float>(value))))) +
               " ms";
      }
      double ms;
      if (comp <= 1) {
        return std::to_string(
            static_cast<int>(1 + std::lround(std::clamp(value, 0.0, 1.0) * 6.0)));
      } else if (comp == 4) {
        ms = 0.1 * std::pow(500.0, value);
      } else if (comp == 5) {
        ms = 0.1 * std::pow(300.0, value);
      } else if (comp == 6) {
        ms = 0.1 * std::pow(2000.0, value);
      } else if (comp == 7) {
        ms = 1.0 + 99.0 * value;
      } else if (comp == 8) {
        ms = 0.3 * std::pow(300.0, value);
      } else {
        return fmtPercent(value);
      }
      if (ms < 1.0) {
        std::snprintf(buf, sizeof(buf), "%.0f us", ms * 1000.0);
      } else {
        std::snprintf(buf, sizeof(buf), "%.1f ms", ms);
      }
      return buf;
    }
    case P_COMP_RELEASE: {
      if (comp == 10) {
        std::snprintf(buf, sizeof(buf), "%.0f ms",
                      suite::compReleaseMs(static_cast<float>(value)));
        return buf;
      }
      double ms;
      if (comp <= 1) {
        return std::to_string(
            static_cast<int>(1 + std::lround(std::clamp(value, 0.0, 1.0) * 6.0)));
      } else if (comp == 4) {
        ms = 50.0 * std::pow(60.0, value);
      } else if (comp == 5) {
        ms = 100.0 * std::pow(12.0, value);
      } else if (comp == 6) {
        ms = 5.0 * std::pow(1000.0, value);
      } else if (comp == 7) {
        ms = 50.0 + 950.0 * value;
      } else if (comp == 8) {
        ms = 100.0 * std::pow(40.0, value);
      } else {
        return fmtPercent(value);
      }
      std::snprintf(buf, sizeof(buf), "%.0f ms", ms);
      return buf;
    }
    case P_COMP_MIX:
    case P_EQ_MIX:
    case P_COMP_BEEF:
    case P_COMP_AIR:
    case P_COMP_KNEE:
    case P_COMP_SAT_DRIVE:
    case P_COMP_VCA_LINK:
      return fmtPercent(value);
    case P_COMP_SC_HPF:
      return value <= 0.001
                 ? "Off"
                 : fmtHz(20.0f * std::pow(500.0f / 20.0f,
                                          static_cast<float>(value)));
    case P_COMP_DISTORTION:
    case P_COMP_ATTACK_MODE:
    case P_COMP_STEREO_MODE:
    case P_COMP_MS_MODE:
    case P_COMP_DRUM_TYPE:
    case P_COMP_EASY_MODE:
    case P_COMP_EASY_CHAR:
    case P_COMP_SAT_TYPE:
    case P_COMP_TYPE:
    case P_GATE_MODE:
    case P_OVERSAMPLE:
      break;  // labels handled above
    case P_GATE_THRESHOLD:
      std::snprintf(buf, sizeof(buf), "%+.1f dB",
                    suite::gateThresholdDb(static_cast<float>(value)));
      return buf;
    case P_GATE_RANGE:
      std::snprintf(buf, sizeof(buf), "%.0f dB",
                    suite::gateRangeDb(static_cast<float>(value)));
      return buf;
    case P_GATE_RELEASE:
      std::snprintf(buf, sizeof(buf), "%.0f ms",
                    suite::gateReleaseMs(static_cast<float>(value)));
      return buf;
    case P_GATE_HOLD:
      std::snprintf(buf, sizeof(buf), "%.0f ms",
                    suite::gateHoldMs(static_cast<float>(value)));
      return buf;
    case P_DEESS_SENS:
      return fmtPercent(value);
    case P_DEESS_MIX:
      return fmtPercent(value);
    case P_DEESS_FREQ:
      return fmtHz(suite::deessFreqHz(static_cast<float>(value)));
    default:
      break;
  }

  // 4K EQ bands (reserved contract slots) and extra controls.
  switch (id) {
    case P_RES_LF_GAIN:
    case P_RES_LM_GAIN:
    case P_RES_HM_GAIN:
    case P_RES_HF_GAIN:
      return fmtDbSigned(sch::bandGainDb(static_cast<float>(value)));
    case P_RES_LF_FREQ:
      return fmtHz(sch::lfHz(static_cast<float>(value)));
    case P_RES_LM_FREQ:
      return fmtHz(sch::lmHz(static_cast<float>(value)));
    case P_RES_HM_FREQ:
      return fmtHz(sch::hmHz(static_cast<float>(value)));
    case P_RES_HF_FREQ:
      return fmtHz(sch::hfHz(static_cast<float>(value)));
    case P_RES_LM_Q:
    case P_RES_HM_Q:
      std::snprintf(buf, sizeof(buf), "%.2f",
                    sch::bandQ(static_cast<float>(value)));
      return buf;
    case P_4K_HPF:
      return value <= 0.001
                 ? "Off"
                 : fmtHz(sch::hpfHz(static_cast<float>(value)));
    case P_4K_LPF:
      return value <= 0.001
                 ? "Off"
                 : fmtHz(sch::lpfHz(static_cast<float>(value)));
    case P_FEQ_LF_GAIN:
    case P_FEQ_LM_GAIN:
    case P_FEQ_HM_GAIN:
    case P_FEQ_HF_GAIN:
    case P_FEQ_PEAK_GAIN:
      return fmtDbSigned(suite::bandGainDb(static_cast<float>(value)));
    case P_FEQ_LF_FREQ:
      return fmtHz(suite::lfHz(static_cast<float>(value)));
    case P_FEQ_LM_FREQ:
      return fmtHz(suite::focusLmHz(static_cast<float>(value),
                                    s.get(P_FEQ_LM_X3) > 0.5));
    case P_FEQ_HM_FREQ:
      return fmtHz(suite::focusHmHz(static_cast<float>(value),
                                    s.get(P_FEQ_HM_X3) > 0.5));
    case P_FEQ_HF_FREQ:
      return fmtHz(suite::hfHz(static_cast<float>(value)));
    case P_FEQ_LM_Q:
    case P_FEQ_HM_Q:
      std::snprintf(buf, sizeof(buf), "%.2f",
                    suite::bandQ(static_cast<float>(value)));
      return buf;
    case P_FEQ_PEAK_FREQ:
      return fmtHz(suite::focusPeakHz(static_cast<float>(value),
                                      s.get(P_FEQ_PEAK_X10) > 0.5));
    case P_FEQ_HPF:
      return value <= 0.001
                 ? "Off"
                 : fmtHz(suite::focusHpfHz(static_cast<float>(value),
                                           s.get(P_FEQ_HPF_X3) > 0.5));
    case P_FEQ_LPF:
      return value <= 0.001
                 ? "Off"
                 : fmtHz(suite::focusLpfHz(static_cast<float>(value),
                                           s.get(P_FEQ_LPF_DIV3) > 0.5));
    case P_C4C_RATIO: {
      const double sl = std::clamp(value, 0.0, 1.0);
      if (sl >= 0.985) return "\u221e:1";
      std::snprintf(buf, sizeof(buf), "%.1f:1", 1.0 / (1.0 - sl));
      return buf;
    }
    case P_C4C_THRESHOLD:
      std::snprintf(buf, sizeof(buf), "%+.1f dB", 4.0 - 30.0 * value);
      return buf;
    case P_C4C_RELEASE: {
      const double ms = 100.0 * std::pow(40.0, std::clamp(value, 0.0, 1.0));
      if (ms < 1000.0) {
        std::snprintf(buf, sizeof(buf), "%.0f ms", ms);
      } else {
        std::snprintf(buf, sizeof(buf), "%.2f s", ms / 1000.0);
      }
      return buf;
    }
    default:
      break;
  }

  // Colour block extras.
  if (id >= P_COL_BASE && id < static_cast<uint32_t>(P_FEQ_BASE)) {
    if (id == P_COL_TAPEHEAD_TRIM) {
      std::snprintf(buf, sizeof(buf), "%+.1f dB",
                    -21.0 + 21.0 * std::clamp(value, 0.0, 1.0));
      return buf;
    }
    if (id == P_COL_FATTENER_GAIN) {
      std::snprintf(buf, sizeof(buf), "%+.1f dB", -24.0 + 48.0 * value);
      return buf;
    }
    if (id == P_COL_DATUBE_OUTPUT) {
      std::snprintf(buf, sizeof(buf), "%.1f dB", -24.0 + 24.0 * value);
      return buf;
    }
    return fmtPercent(value);
  }

  // Remaining toggles and plain stepped values.
  if (sp.toggled || sp.stepped) {
    return value > 0.5 ? "On" : "Off";
  }
  std::snprintf(buf, sizeof(buf), "%.2f", value);
  return buf;
}

inline std::string formatEditValue(const Shared& s, uint32_t id,
                                   double value) {
  return formatParamValue(s, id, value);
}

inline bool parseNumber(const std::string& text, float* out) {
  const std::string t = trimText(text);
  if (t.empty()) return false;
  char* end = nullptr;
  const float v = std::strtof(t.c_str(), &end);
  if (end == t.c_str() || !std::isfinite(v)) return false;
  // Allow a trailing unit word, but no other trailing junk.
  const std::string rest = lowerText(trimText(std::string(end)));
  if (!rest.empty() && rest != "db" && rest != "hz" && rest != "khz" &&
      rest != "ms" && rest != "us" && rest != "%" && rest != "x" &&
      rest != "bits" && rest != ":1") {
    return false;
  }
  if (rest == "khz") {
    *out = v * 1000.0f;
  } else if (rest == "us") {
    *out = v * 0.001f;
  } else {
    *out = v;
  }
  return true;
}

inline bool parseParamValue(const Shared& s, uint32_t id,
                            const std::string& text, double* value) {
  const std::string low = lowerText(trimText(text));
  if (low.empty()) return false;
  if (isEqParam(id)) {
    eqs::Shared es;
    fillEqShared(s, es);
    double v = 0.0;
    const bool ok = eqs::parseParamValue(
        es, static_cast<uint32_t>(eqs::P_560_31) + (id - P_EQ_BASE),
        text.c_str(), &v);
    if (ok) {
      *value = snapParamValue(id, v);
    }
    return ok;
  }
  const ParamSpec& sp = spec(id);
  // Labels by name.
  if (sp.labels.count > 0) {
    for (int i = 0; i < sp.labels.count; ++i) {
      if (lowerText(sp.labels.names[i]) == low) {
        *value = sp.min + static_cast<double>(i);
        return true;
      }
    }
  }
  if (sp.toggled || (sp.stepped && sp.labels.count == 0)) {
    if (low == "on" || low == "true" || low == "1" || low == "yes") {
      *value = 1.0;
      return true;
    }
    if (low == "off" || low == "false" || low == "0" || low == "no") {
      *value = 0.0;
      return true;
    }
  }
  // Ratio like "4:1" or "8".
  if (id == P_COMP_RATIO) {
    float r = 0.0f;
    if (!parseNumber(low, &r)) return false;
    const std::string rlow = low;
    if (rlow.find(':') != std::string::npos) {
      // "4:1" is not a plain number; parse numerator.
      const size_t colon = rlow.find(':');
      r = std::strtof(rlow.substr(0, colon).c_str(), nullptr);
    }
    int best = 0;
    float bestDiff = 1e9f;
    for (int i = 0; i <= 8; ++i) {
      const float d = std::fabs(hdsp::ratioFromStep(i) - r);
      if (d < bestDiff) {
        bestDiff = d;
        best = i;
      }
    }
    *value = static_cast<double>(best);
    return true;
  }
  float num = 0.0f;
  if (!parseNumber(low, &num)) {
    // Bare numeric fallback (parseNumber rejects stray characters).
    char* end = nullptr;
    const float v = std::strtof(low.c_str(), &end);
    if (end == low.c_str()) return false;
    num = v;
  }
  const std::string unitWord = lowerText(trimText(low.substr(
      std::min(low.size(), std::strlen(std::to_string(num).c_str())))));
  (void)unitWord;

  // Frequency-like parameters: units are Hz/kHz and the host value is a
  // normalised log position.
  if (id == P_HPF || id == P_LPF || id == P_DEESS_FREQ) {
    float hz = num;
    if (low.find("khz") != std::string::npos ||
        low.find('k') != std::string::npos) {
      hz *= 1000.0f;
    }
    if (hz < 16.0f) hz = 16.0f;
    float v = 0.0f;
    if (id == P_HPF) {
      v = std::log(hz / 16.0f) / std::log(350.0f / 16.0f);
    } else if (id == P_LPF) {
      v = std::log(hz / 3000.0f) / std::log(15200.0f / 3000.0f);
    } else {
      v = std::log(std::max(hz, 2500.0f) / 2500.0f) /
          std::log(12000.0f / 2500.0f);
    }
    *value = snapParamValue(id, std::clamp(v, 0.0f, 1.0f));
    return true;
  }
  // Channel 4 Comp typed entry.
  if (id == P_C4C_RATIO) {
    if (low == "inf" || low == "infinity" || low == "\u221e" || low == "max") {
      *value = 1.0;
      return true;
    }
    std::string numPart = low;
    const size_t colon = numPart.find(':');
    if (colon != std::string::npos) numPart = numPart.substr(0, colon);
    float r = 0.0f;
    if (!parseNumber(numPart, &r) || r < 1.0f) return false;
    *value = snapParamValue(id, r >= 100.0f ? 1.0f : (1.0f - 1.0f / r));
    return true;
  }
  if (id == P_C4C_THRESHOLD) {
    char* end = nullptr;
    const float db = std::strtof(low.c_str(), &end);
    if (end == low.c_str()) return false;
    *value = snapParamValue(id, std::clamp((4.0f - db) / 30.0f, 0.0f, 1.0f));
    return true;
  }
  if (id == P_C4C_RELEASE) {
    char* end = nullptr;
    const float v = std::strtof(low.c_str(), &end);
    if (end == low.c_str()) return false;
    const bool seconds = low.find(" s") != std::string::npos ||
                         low.find("sec") != std::string::npos;
    const float ms = seconds ? v * 1000.0f : v;
    const float x = std::log(std::max(ms, 100.0f) / 100.0f) / std::log(40.0f);
    *value = snapParamValue(id, std::clamp(x, 0.0f, 1.0f));
    return true;
  }

  // dB-like normalised parameters.
  const bool hasDb = low.find("db") != std::string::npos;
  if (hasDb && (id == P_RES_LF_GAIN || id == P_RES_LM_GAIN ||
                id == P_RES_HM_GAIN || id == P_RES_HF_GAIN ||
                id == P_FEQ_LF_GAIN || id == P_FEQ_LM_GAIN ||
                id == P_FEQ_HM_GAIN || id == P_FEQ_HF_GAIN ||
                id == P_FEQ_PEAK_GAIN)) {
    *value = snapParamValue(id, std::clamp((num + 15.0f) / 30.0f, 0.0f, 1.0f));
    return true;
  }
  if (id == P_INPUT && hasDb) {
    *value = snapParamValue(id, (num + 18.0f) / 36.0f);
    return true;
  }
  if (id == P_OUTPUT && hasDb) {
    if (num <= -11.99f) {
      *value = 0.0;
    } else {
      *value = snapParamValue(id, 0.75f + num * 20.0f / 48.0f);
    }
    return true;
  }
  if ((id == P_COMP_MAKEUP || id == P_COMP_SC_HPF) && hasDb &&
      id == P_COMP_MAKEUP) {
    *value = snapParamValue(id, num / 20.0f + 0.5f);
    return true;
  }
  // Percentage entry for normalised 0..1 parameters.
  if (low.find('%') != std::string::npos && sp.max <= 1.0) {
    *value = snapParamValue(id, num / 100.0f);
    return true;
  }
  // Raw value when in range, else 0..1 normalised.
  double v = num;
  if (v < sp.min || v > sp.max) {
    if (v >= 0.0f && v <= 1.0f) {
      v = sp.min + v * (sp.max - sp.min);
    }
  }
  *value = snapParamValue(id, v);
  return true;
}

} // namespace ccs

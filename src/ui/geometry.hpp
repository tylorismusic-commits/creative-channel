// Creative Channel Suite — editor geometry and scaling
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cmath>

namespace ccs::ui {

inline constexpr double kBaseWidth = 1128.0;
inline constexpr double kBaseHeight = 760.0;
inline constexpr double kHeaderH = 60.0;
inline constexpr double kMinScale = 0.5;
inline constexpr double kMaxScale = 2.0;

struct UiSize {
  double width = 0.0;
  double height = 0.0;
};

inline double clampScale(double s) {
  if (!std::isfinite(s)) {
    return 1.0;
  }
  return std::max(kMinScale, std::min(kMaxScale, s));
}

inline UiSize sizeForScale(double scale) {
  const double s = clampScale(scale);
  return {kBaseWidth * s, kBaseHeight * s};
}

inline double fitScaleForScreen(int screenW, int screenH) {
  if (screenW <= 0 || screenH <= 0) {
    return 1.0;
  }
  const double sw = static_cast<double>(screenW) * 0.94 / kBaseWidth;
  const double sh = static_cast<double>(screenH) * 0.90 / kBaseHeight;
  return clampScale(std::min({1.0, sw, sh}));
}

} // namespace ccs::ui

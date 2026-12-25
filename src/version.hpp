// Creative Channel Suite — version.hpp
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace ccs {

// Keep these in step with `project(creative_channel VERSION ...)` in
// CMakeLists.txt.  The CLAP descriptor and the LV2 metadata both read them
// from here so the two formats cannot advertise different versions.
constexpr int kVersionMajor = 0;
constexpr int kVersionMinor = 1;
constexpr int kVersionMicro = 0;
constexpr const char* kVersion = "0.1.0";

} // namespace ccs

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A TrueForce status report read as Logitech's DLL reads it (TrueForce.hpp, TrueForceDevice): for the tests that
// check what a game would see of the wheel through the TrueForce interface.

#include "wheelbri/TrueForce.hpp"

#include <cmath>

namespace wheelbri {

// Counts a turn as Logitech's DLL works them out: p4 * p5, in float32 as it multiplies them.
[[nodiscard]] inline double countsPerTurn() {
    return static_cast<double>(TrueForceDevice::parameter(0x04) * TrueForceDevice::parameter(0x05));
}

// The angle as Logitech's DLL works it out of a status: -(position - range / 2) / (p4 * p5) turns; + = left.
[[nodiscard]] inline double angleDegrees(const TrueForceDevice::Report& r) {
    const auto position = static_cast<double>(r[6] | (r[7] << 8) | (r[8] << 16));
    const auto range = static_cast<double>(r[22] | (r[23] << 8) | (r[24] << 16));
    return -(position - std::floor(range / 2.0)) / countsPerTurn() * 360.0;
}

}  // namespace wheelbri

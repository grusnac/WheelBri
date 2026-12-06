// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The fuzz targets (FuzzTargets.cpp): one input, the first byte picking the target (kTargets of them).

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>

namespace wheelbri::fuzz {

// 20: a USBPcap capture (tools/g923-capture), when that tool is built (WHEELBRI_G923CAP; without it, nothing).
// 21: a Linux input device (evdev): its capabilities, then its events.
// 23: Thrustmaster's force reports (MakerFfb).
// 24: Thrustmaster's HID PID reports to the TMX's maker's identity, translated for HidPid (MakerPid).
inline constexpr std::uint8_t kTargets = 25;

// A promise broken by an input (a decoded packet that does not encode back, a force that is not a number).
struct Broken : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// Runs one input. Throws Broken when a promise does not hold; anything worse is a crash.
void runOne(std::span<const std::uint8_t> input);

}  // namespace wheelbri::fuzz

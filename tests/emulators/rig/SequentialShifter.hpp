// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Sequential shifter personas (docs/plans/emulators/13-rig-sequential-shifter.md): two buttons, "It is" Shift up and
// Shift down (kButtonNames). Never auto-mapped (AutoMap.hpp): the user maps them to the target's paddles, shifter +/-
// or gear buttons. Neither persona is a real device (the user has no sequential shifter). Plus helpers to tap each.

#include "emulators/PushEmulators.hpp"
#include "emulators/RigDevice.hpp"

#include <cstdint>

namespace wheelbri::emulators {

// Not a real device: a sequential shifter as its own USB device, Shift up on button 0, Shift down on 1.
[[nodiscard]] RigDeviceSpec sequentialOverUsb();
// Not a real device: a base with a sequential shifter plugged into it: Steering on axis 0, Shift up and Shift down on
// buttons 0 and 1.
[[nodiscard]] RigDeviceSpec sequentialThroughBase();

// How long up() and down() hold the button by default: a quick tap (a test's choice, not a measured one).
inline constexpr std::uint64_t kTapNs = 50 * kMs;

// Presses Shift up (down) at `atNs` and releases it `holdNs` later, each scheduled on `push` (in time order, as
// toPushDevice); the device's other controls stay as they are. Returns the release time. Throws std::invalid_argument
// on a device without it.
std::uint64_t up(EmulatedRigDevice& shifter, EmulatedPushDevice& push, std::uint64_t atNs,
                 std::uint64_t holdNs = kTapNs);
std::uint64_t down(EmulatedRigDevice& shifter, EmulatedPushDevice& push, std::uint64_t atNs,
                   std::uint64_t holdNs = kTapNs);

}  // namespace wheelbri::emulators

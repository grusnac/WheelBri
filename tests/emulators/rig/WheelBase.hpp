// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Wheel base personas (docs/plans/emulators/10-rig-wheel-base.md): the rig's wheel (Rig::wheel), the one device that
// plays force feedback, with what comes through it. The R3 ones are the user's own Rig file (the Rig tab's "My rig":
// a Moza R3 with its rim, the pedals, the HGP shifter and the handbrake plugged into the base), number for number.
// Plus helpers to turn the wheel by what the steering is.

#include "emulators/PushEmulators.hpp"
#include "emulators/RigDevice.hpp"

#include <cstdint>

namespace wheelbri::emulators {

// Every persona here is set to kDefaultRotationDeg; a test sets RigDeviceSpec::rotationDeg to what it needs (a
// target's 270 or 900), as the user sets it in the wheel's own software.
inline constexpr float kDefaultRotationDeg = 900.0F;

// The R3 with its rim only: Steering; A, B, X, Y; the D-pad as four buttons; the paddles; Menu; 13 plain buttons.
// As Windows reports the real one: 8 axes, 128 buttons, 1 hat; the D-pad comes as buttons 4-7 with the hat centred
// (WheelBri's telemetry of the user's R3, 2026-11-22: raw_buttons 10, 80, 30, 90 with raw_hat -1).
[[nodiscard]] RigDeviceSpec r3Alone();
// The same with what is plugged into the base: Throttle, Brake, Clutch, Handbrake axes; Gear 1-7 and Reverse.
[[nodiscard]] RigDeviceSpec r3ThroughBase();
// A rim whose D-pad is four buttons (D Up, D Right, D Down, D Left on 0-3) next to the Steering, nothing else.
[[nodiscard]] RigDeviceSpec dpadAsButtons();
// Steering only, no buttons (a rim with nothing on it).
[[nodiscard]] RigDeviceSpec bareBase();
// Not a real device: an Xbox-style rim reporting 128 buttons (MapperConfig::kMaxSourceButtons): Steering; A, B, X,
// Y; the paddles; Menu, View, RSB, LSB, Xbox (never auto-mapped); the D-pad as a hat; a plain Button on 127.
[[nodiscard]] RigDeviceSpec fullRim128();

// The steering at `fraction` of its travel: -1 full left, 0 centre, 1 full right (the raw axis, as the OS reports it).
void turn(EmulatedRigDevice& wheel, float fraction);
// The steering `degrees` from centre (negative: left), on the wheel's rotationDeg; throws past its lock or without one.
void turnDeg(EmulatedRigDevice& wheel, float degrees);
// The steering from `from` to `to` (as turn) over `overNs` from `atNs`: a state on `push` every `stepNs`, the last at
// atNs + overNs exactly on `to`. Leaves the wheel at `to`.
void sweep(EmulatedRigDevice& wheel, EmulatedPushDevice& push, float from, float to, std::uint64_t atNs,
           std::uint64_t overNs, std::uint64_t stepNs = 1 * kMs);

}  // namespace wheelbri::emulators

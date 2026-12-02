// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Handbrake personas (docs/plans/emulators/14-rig-handbrake.md): an axis "It is" Handbrake (kAxisNames), or a button
// "It is" Handbrake (kButtonNames), as its own USB device (DeviceKind::Handbrake). The handbrake through the base is
// the R3's (r3ThroughBase, WheelBase.hpp: axis 7). Only the TMX has a handbrake axis (its TSS, hasHandbrake): the
// axis auto-maps there and nowhere else; a button Handbrake never auto-maps (isAutoKind), on any target. Plus a
// helper to pull either.

#include "emulators/RigDevice.hpp"

namespace wheelbri::emulators {

// The user's Moza HBP over USB (346e:001f, "HBP Handbrake"): 4 axes, 128 buttons, no hat (the service log,
// 2026-12-01); Handbrake on axis 2 (the user's Rig file), raw -1 released, +1 fully pulled (the user's --print,
// 2026-12-01). No button: none changed through full pulls.
[[nodiscard]] RigDeviceSpec hbpOverUsb();
// Not a real device: a switch handbrake as its own USB device, one button "It is" Handbrake (button 0).
[[nodiscard]] RigDeviceSpec handbrakeButton();

// The Handbrake at `amount` of its travel: on an axis from where it rests (RigControlSpec::rest, as pedal() does), 0
// released, 1 fully pulled; on a button 0 releases it, 1 presses it. The device's other controls stay as they are.
// Throws std::invalid_argument for an amount outside 0..1, one between 0 and 1 on a button (a switch has no middle),
// or a device without a Handbrake.
void pull(EmulatedRigDevice& device, float amount);

}  // namespace wheelbri::emulators

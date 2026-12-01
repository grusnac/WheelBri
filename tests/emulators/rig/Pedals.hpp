// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Pedal personas (docs/plans/emulators/11-rig-pedals.md): the user's Moza pedals with the clutch add-on, which only
// plug into the R3 (their axes are the base's), and pedal sets that are their own USB device (DeviceKind::Pedals).
// Plus helpers to press a pedal by how far it is pressed, whichever end it rests at.

#include "emulators/RigDevice.hpp"

#include <string_view>

namespace wheelbri::emulators {

// The R3 (r3Alone) with the user's Moza pedals plugged into it: Throttle, Brake, Clutch on axes 2, 5, 6 (the user's
// Rig file, 2026-12-01), each released at -1 (the user's --print and telemetry, 2026-12-01: raw -1.000 released,
// +1.000 at full throttle). Moza pedals without load cells have no USB of their own.
[[nodiscard]] RigDeviceSpec mozaPedalsThroughBase();
// Not a real device: three pedals as their own USB device, Throttle, Brake, Clutch on axes 0-2, released at -1.
[[nodiscard]] RigDeviceSpec usbPedals();
// Not a real device: throttle and brake only (axes 0-1, released at -1): no clutch, so the target's stays at rest.
[[nodiscard]] RigDeviceSpec twoPedals();
// Not a real device: three pedals (axes 0-2) released at +1: they read as fully pressed until the Mapping tab's
// Invert is set (Invert is never taken from the Rig, AutoMap.hpp).
[[nodiscard]] RigDeviceSpec restHighPedals();

// The pedal that is `kind` (Throttle, Brake, Clutch) at `amount` of its travel: 0 released, 1 fully pressed, from the
// end its control rests at (its RigControlSpec::rest: -1 or +1). Throws std::invalid_argument for an amount outside
// 0..1 or a kind the device has not.
void pedal(EmulatedRigDevice& device, std::string_view kind, float amount);
// Throttle, brake and clutch at once (as pedal). A pedal the device has not must be 0 (twoPedals' clutch), else it
// throws.
void pressAll(EmulatedRigDevice& device, float throttle, float brake, float clutch);

}  // namespace wheelbri::emulators

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// H-pattern shifter personas (docs/plans/emulators/12-rig-h-shifter.md): one button per gear ("It is" Gear 1 .. Gear 7,
// Reverse: kGearKinds), neutral = no gear button. The HGP through the base is the R3's (r3ThroughBase, WheelBase.hpp);
// here the shifters that are their own USB device (DeviceKind::Shifter). Plus helpers to shift as a gate does.

#include "emulators/RigDevice.hpp"

#include <string_view>

namespace wheelbri::emulators {

// The user's Moza HGP over USB (346e:001e, "HGP Shifter"): Reverse on button 4, Gear 1 .. Gear 7 on 5 .. 11 (the
// user's Rig file, 2026-12-01). No axes in the Rig file; 12 buttons is the least that holds button 11, not a count
// Windows reported (not captured yet).
[[nodiscard]] RigDeviceSpec hgpOverUsb();
// Not a real device: a shifter without Gear 7, Gear 1 .. Gear 6 on buttons 0-5, Reverse on 6.
[[nodiscard]] RigDeviceSpec sixPlusReverse();

// Releases every gear the device has, then presses `gear` (a kGearKinds name): one gear at a time, as a real gate.
// Works on any device with gears (r3ThroughBase too); throws std::invalid_argument for a gear it has not.
void shiftTo(EmulatedRigDevice& shifter, std::string_view gear);
// Every gear the device has released (the other controls as they are).
void neutral(EmulatedRigDevice& shifter);

}  // namespace wheelbri::emulators

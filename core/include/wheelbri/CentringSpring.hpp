// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "wheelbri/Ffb.hpp"

namespace wheelbri {

// The centring spring of a target whose own Windows software had one (DeviceIdentity::centringSpring: the G25 and
// G27). Logitech Profiler and Logitech Gaming Software had "Enable Centering Spring in Force Feedback Games" with a
// "Centering Spring Strength" of 0 to 100% (its registry value 0 to 10000): a spring around the centre that the driver
// played in every force feedback game, on top of the game's own forces, whatever the game sent. Race Driver: GRID
// sends only a constant force and turns the wheel's own auto-centre off (DIPROP_AUTOCENTER 0), so without it the
// wheel stays wherever it was left at standstill and in the menus.
//
// WheelBri's: [ffb] centring_spring = 0 to 100 (percent; 0 = off, as the checkbox unticked) in the target's mapping.
// FfbController plays it in a slot of its own (IFfbSink::kCentringSpringSlot) through its own FfbSafetyLimiter while
// the game's force feedback is open, from Start to Stop.
//
// Played as a constant force WheelBri works out from the wheel's position, never as the wheel's own spring effect: a
// Moza R3 drops its rotation limit (Pit House's steering angle) while any spring effect plays on it, at any strength,
// so the wheel turned past its lock (2026-11-27, G25 and RGT, 30% and 100%); with constant forces the lock holds.
inline constexpr float kCentringSpringMaxPercent = 100.0F;

// The spring's force now: `percent` (clamped to 0..100; not a number: 0) / 100 times `steering` (the wheel's position,
// -1 left .. 1 right, WheelState::steering; clamped; not a number: 0), as a constant force. The same force a
// DirectInput spring of that coefficient gives (centred, no dead band, full saturation: 100% = the full force at the
// end of the travel); the limiter's cap and slew then hold it.
// Its sign is the position's: on the rig a constant force with the sign of the wheel's position pulls it back to the
// centre (MakerFfb.hpp: Thrustmaster's force, the other way pushed a Moza R3 away lock to lock; ClassicFfb.hpp: ACC's
// steering force the same, 2026-11-03).
[[nodiscard]] FfbEffect centringSpringForce(float percent, float steering);

}  // namespace wheelbri

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A target walked through the service's own loop (PushLoopRig) from the rig's personas, read back by the target probe
// at both levels (the TargetReport and the HID report the game reads through the target's descriptor), against the
// target's catalogue entry (targets/Targets.hpp). The checks are the same for every target (docs/plans/emulators/2x);
// each EXPECTs what it finds, so a test is one call.

#include "PushEmulators.hpp"
#include "RigDevice.hpp"
#include "RigSetup.hpp"
#include "TargetOptions.hpp"
#include "targets/Targets.hpp"

#include "wheelbri/MapperConfig.hpp"

#include <cstdint>
#include <functional>
#include <span>
#include <string_view>
#include <vector>

namespace wheelbri::emulators {

// The rig a walk runs on: the user's R3 with the pedals through the base, the HGP over USB, a button box (as the
// rig's devices 0, 1, 2).
[[nodiscard]] RigSetup walkRig();

// One step of a walk: what changes on the rig's devices (in setup order) before it.
using Step = std::function<void(std::vector<EmulatedRigDevice>&)>;

// Everything a walk recorded, in order: every state the game got, and every one the TrueForce interface got
// (PushLoopRig::trueForceStates: none unless TargetOptions::trueForce on a target that has it).
struct WalkRun {
    std::vector<PushLoopRig::Published> published;
    std::vector<PushLoopRig::Published> trueForce;
};

// Runs `setup` on `profile` with `mapper` and `options`: step i at (i + 1) * `stepNs`, the run ending a step after the
// last. Everything recorded.
[[nodiscard]] WalkRun walkAll(const RigSetup& setup, std::string_view profile, const MapperConfig& mapper,
                              const TargetOptions& options, const std::vector<Step>& steps,
                              std::uint64_t stepNs = 10 * kMs);
// The same, steps 10 ms apart: what the game had 5 ms after each.
[[nodiscard]] std::vector<PushLoopRig::Published> walk(const RigSetup& setup, std::string_view profile,
                                                       const MapperConfig& mapper, const TargetOptions& options,
                                                       const std::vector<Step>& steps);

// The buttons pressed in a HID report, by their usage (Button page, 1-based) in `fields`.
[[nodiscard]] std::vector<std::uint16_t> hidButtons(const std::vector<HidField>& fields,
                                                    std::span<const std::uint8_t> report);

// Every check runs the case's entry in the case's button order (TargetOptions::buttonOrder): the loop publishes the
// buttons in that order, and a button's number and HID usage are the order's (TargetButton::number, hidUsage). The
// HID report is the case's identity's (TargetOptions::makerIdentity): its button fields and axes (TargetCase). A
// button never reported (TargetButton::reported: the RGT's Force) is in the published state (the Live view draws it)
// and on no HID report, and the shim does not count it (reportedButtonCount). An accessory's buttons (the TMX's TH8A
// and TSS: their own devices) are walked, and its report read, only when the entry lists them; a gear on an accessory
// the entry leaves out (the TMX's TH8A) is checked in the published state and as absent from the wheel's report.

// The entry against the spec and the descriptor: the same named buttons in the same order, their game numbers, the
// rotation, the descriptor's buttons, axes (usage, range) and hat.
void checkEntryMatchesTarget(const TargetCase& c);
// Every named button from the box, one at a time: exactly that one on the probe, and on the HID report that carries it
// (an accessory's own, else the wheel's) exactly its usage. An unused number mapped from the box: never pressed.
void checkEveryButton(const TargetCase& c);
// Every gear of the HGP, auto-mapped, one at a time: the entry's target button alone on both levels, or nothing.
void checkGears(const TargetCase& c);
// Every core input of the R3's rim (A, B, X, Y, the paddles), auto-mapped, one at a time: the entry's target button
// alone on both levels (the G25's and G27's black diamond for A, B, X, Y).
void checkCoreButtons(const TargetCase& c);
// Steering full left, centre, full right, each pedal at 0, 0.5 and 1: the probe's axis and the entry's HID field, the
// steering's centre in the middle of its logical range; a combined pedals axis (the G25's and G27's Slider 0) always
// carries them, whether combined pedals are on or not.
void checkAxes(const TargetCase& c);
// The D-pad's 8 directions and centre: the report's hat and the HID hat (centre: outside its logical range, null).
void checkHat(const TargetCase& c);
// Combined pedals on (an entry that offers them): the throttle's field carries both, the brake's rests in the middle,
// the clutch its own.
void checkCombinedPedals(const TargetCase& c);
// The published rotation (StatePacket::rotationDeg) follows the mapping's, up to the target's most.
void checkRotation(const TargetCase& c);

}  // namespace wheelbri::emulators

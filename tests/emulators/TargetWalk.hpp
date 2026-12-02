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

// The entry against the spec and the descriptor: the same named buttons in the same order, their game numbers, the
// rotation, the descriptor's buttons, axes (usage, range) and hat.
void checkEntryMatchesTarget(const TargetEntry& entry);
// Every named button from the box, one at a time: exactly that one on the probe, and on the HID report that carries it
// (an accessory's own, else the wheel's) exactly its game number. An unused number mapped from the box: never pressed.
void checkEveryButton(const TargetEntry& entry);
// Every gear of the HGP, auto-mapped, one at a time: the entry's target button alone on both levels, or nothing.
void checkGears(const TargetEntry& entry);
// Steering full left, centre, full right, each pedal at 0, 0.5 and 1: the probe's axis and the entry's HID field, the
// steering's centre in the middle of its logical range.
void checkAxes(const TargetEntry& entry);
// The D-pad's 8 directions and centre: the report's hat and the HID hat (centre: outside its logical range, null).
void checkHat(const TargetEntry& entry);
// Combined pedals on (an entry that offers them): the throttle's field carries both, the brake's rests in the middle,
// the clutch its own.
void checkCombinedPedals(const TargetEntry& entry);
// The published rotation (StatePacket::rotationDeg) follows the mapping's, up to the target's most.
void checkRotation(const TargetEntry& entry);

}  // namespace wheelbri::emulators

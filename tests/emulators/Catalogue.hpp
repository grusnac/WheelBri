// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// What the emulators know: the targets, the personas (rig devices as data, RigDevice.hpp) and the rig setups. The rig
// plans (docs/plans/emulators/1x) add their personas and setups here.

#include "RigDevice.hpp"
#include "RigSetup.hpp"

#include "wheelbri/MapperConfig.hpp"

#include <array>
#include <string_view>
#include <vector>

namespace wheelbri::emulators {

// The six targets by profile name (makeProfile's).
inline constexpr std::array<std::string_view, 6> kTargets = {"g920", "g923", "g25", "g27", "tm_rgt", "tm_tmx"};

// A wheel with every core input to test the foundation: 8 axes, 32 buttons, a hat; Steering on axis 0 (centred at
// rest), Throttle, Brake, Clutch on axes 1-3 (released at -1); A, B, X, Y on buttons 0-3, L and R Paddle on 4-5.
[[nodiscard]] RigDeviceSpec genericWheel();

[[nodiscard]] std::vector<RigDeviceSpec> personas();
[[nodiscard]] std::vector<RigSetup> setups();

// The rigs the integration matrix runs every target on (docs/plans/emulators/40-integration.md), the devices in the
// order the TMX's auto-map gives them slots (pedals, the handbrake, then the gears), the rest after them.
// S1: every accessory its own USB device: the R3, pedals, the HBP handbrake, the HGP shifter.
[[nodiscard]] RigSetup separateUsb();
// S2: the user's rig: the R3 with the pedals, the HGP and the handbrake plugged into the base (one device).
[[nodiscard]] RigSetup throughTheBase();
// S3: the R3, pedals, a sequential shifter and a 128-button box, each its own USB device.
[[nodiscard]] RigSetup sequentialAndBox();
// S4: the generic wheel alone (every core input on one device).
[[nodiscard]] RigSetup minimal();
// S5: every rig persona at once: the R3, pedals, HBP, HGP, sequential shifter, a box, a box with a hat.
[[nodiscard]] RigSetup fullRig();
// The R3 and `count` numbered boxes (numberedBox 1..count), allowOverLimit set: past Rig::kMaxDevices on purpose.
[[nodiscard]] RigSetup r3AndBoxes(std::size_t count);
// S6: one device too many: the R3 and Rig::kMaxDevices boxes (the Rig file leaves the last out, the rest works).
[[nodiscard]] RigSetup tooMany();
// S1 .. S6, in that order.
[[nodiscard]] std::vector<RigSetup> matrixSetups();

// The mapping a session would run with for `setup` on that target: a mapping that follows the Rig ([emulator]
// from_rig, every input left to it), filled by applyRig (AutoMap.hpp) as the service does before Start.
[[nodiscard]] MapperConfig autoMapped(const RigSetup& setup, std::string_view profileName);

// The button `kind` ("It is") of the first device of `setup` that has one, mapped to the target button called
// `targetName`, as the Mapping tab writes it: an accessory's on its slot (the one with its id, else the first free;
// the loop reads accessories in the setup's order, so the slot must be its place). Throws std::invalid_argument when
// no device has `kind`, the target has no such button, or the slot is not the device's place.
void mapRigButton(MapperConfig& mapper, const RigSetup& setup, std::string_view kind, std::string_view profileName,
                  std::string_view targetName);

// The axis `kind` ("It is") of setup device `device`, as the Mapping tab maps it to a target axis nothing auto-maps
// (the RGT's levers: mapper.leftLever = mapRigAxis(...)); its accessory slot set as mapRigButton does, Invert off
// (never taken from the Rig). Throws std::invalid_argument for no such device or axis, or a slot not its place.
[[nodiscard]] PedalConfig mapRigAxis(MapperConfig& mapper, const RigSetup& setup, std::size_t device,
                                     std::string_view kind);

}  // namespace wheelbri::emulators

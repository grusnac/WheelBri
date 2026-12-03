// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Pokes every control of every device of a rig, one at a time, through the service's own loop (PushLoopRig), and
// checks the game gets exactly what the mapping says, and nothing else (docs/plans/emulators/40-integration.md).
//
// What the mapping says comes from the Mapping tab's own reading of it (usesOf, MappingEdit.hpp), not from the
// Mapper: a button or an axis pressing a button (a secondary) presses that target button, a button of the D-pad role
// gives that hat direction, the wheel's own hat gives its direction (only the wheel's: Mapper::mapHat), an axis role
// moves the report field its target axis lands in for the options (pokeRoute: the TMX's swap, combined pedals, the
// RGT's modes, as DeviceProfile.hpp documents them). Everything else must stay at rest.
//
// Each control is moved to its far end from rest (a pedal pressed fully, the steering full right, a button pressed, a
// hat up, right, down, left), then the rig rests again, which must give the rest state back.

#include "PushEmulators.hpp"
#include "RigSetup.hpp"
#include "TargetOptions.hpp"
#include "TargetProbe.hpp"

#include "wheelbri/MapperConfig.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace wheelbri::emulators {

// Every mismatch of one pokeAll run, not just the first.
struct PokeReport {
    std::string title;                     // "S2 through the base x g25 native"
    std::size_t poked = 0;                 // controls poked
    std::vector<std::string> mismatches;   // one line each: the device, the control, what was wanted, what came
    [[nodiscard]] bool ok() const { return mismatches.empty(); }
    // The title, the counts, then each mismatch on a line of its own.
    [[nodiscard]] std::string text() const;
};

// The report fields a target axis role (MappingModel::kSteering .. kRightLever) moves on `profile` with `options`;
// the first is the one it moves fully (the others, the G25's and G27's combined pedals, also move). Empty: the role
// reaches no field (the RGT's clutch in a levers mode, its levers with the clutch pedal set).
[[nodiscard]] std::vector<ProbeAxis> pokeRoute(std::size_t axisRole, std::string_view profile,
                                               const TargetOptions& options);

// Pokes every axis, button and hat of every device of `setup` (all its axes and buttons, named or not) on `profile`
// with `mapper` and `options`. `setup` may be past the rig's limit (a device the mapping has no slot for is not read:
// everything on it must reach nothing). `loopMapper`: what the loop runs with instead of `mapper` (null: `mapper`), so
// a test can show a loop that strays from the mapping is caught.
[[nodiscard]] PokeReport pokeAll(const RigSetup& setup, std::string_view profile, const TargetOptions& options,
                                 const MapperConfig& mapper, const MapperConfig* loopMapper = nullptr);

}  // namespace wheelbri::emulators

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "wheelbri/EmulatorConfig.hpp"
#include "wheelbri/MapperConfig.hpp"

#include <optional>
#include <string>
#include <vector>

// The Mapping tab's values while a session runs: the app saves the mapping as it changes, and the session reads the
// file again and uses what it can at once (service runLoop), as it does the Games tab's per-game values. A session
// started on WheelBri's default mapping follows the user's own file from the change that makes it (runLoop). What a
// running session can take, for every target:
//   the mapping (MapperConfig): steering axis, invert and rotation; the pedals' axes and invert; every target
//     button and its secondaries; the D-pad's buttons. Only while it reads the same accessories: the session opened
//     those at Start, so a mapping that reads another device waits, whole, for the next Start.
//   [pedals] combined (Pipeline::setCombinedPedals, unless the running game has its own).
//   [steering] anti_deadzone (Pipeline::setAntiDeadZone, unless the running game has its own).
//   [ffb] centring_spring, for a target whose own software had one (DeviceIdentity::centringSpring): handed to the
//     loop (LoopShared), which also gives it to the RGT's Force button.
//   [tm_rgt] axes and pedal_set, the RGT's (Pipeline::setRgtMode; its HID descriptor is the same for every mode). The
//     pedal set Levers with a lever not mapped is not used: the running mode stays, said as waiting (as Start's
//     leversProblem).
//   [tm_tmx] pedals, the TMX's (Pipeline::setPedalsSwapped).
//   [g25] shifter, the G25's (Pipeline::setSequential); its Mode switch's own save reads back as no change.
//   [tm_rgt] force, the RGT's Force button switched on or off (handed to the loop, LoopShared); its own save on a press
//     reads back as no change.
// Everything else waits for the next Start and is said once per change: the target, the wheel, the ports and state
// rate, TrueForce (another device), [buttons] order (the G25's and G27's: the game and Logitech's driver read the
// order once), and the rest of [ffb] (force feedback is set in the wheel's own app; those keys are read at Start).
// [logging], [telemetry] and [retention] are read at Start only and are not compared. The per-game sections
// ([game_tuning], [game_rotation]) have their own path (GameWatch::setValues) and are not compared here either.
// The rotation is still 1:1 (MapperConfig.hpp): a new one changes what the game is told (HID++ aperture, TrueForce,
// a game's own settings file at its next Save to file) and what the app asks the wheel's own software to be set to.
namespace wheelbri {

struct LiveMappingChange {
    std::optional<MapperConfig> mapper;           // the mapping to use from now on, when it changed and can be used
    std::optional<bool> combinedPedals;           // [pedals] combined from now on, when it changed
    std::optional<float> antiDeadZonePercent;     // [steering] anti_deadzone from now on, when it changed
    std::optional<float> centringSpringPercent;   // [ffb] centring_spring from now on (a target that has one)
    std::optional<RgtMode> rgtMode;               // [tm_rgt] from now on (the RGT), when it changed and can be used
    std::optional<bool> pedalsSwapped;            // [tm_tmx] pedals from now on (the TMX), when it changed
    std::optional<bool> sequential;               // [g25] shifter from now on (the G25), when it changed
    std::optional<bool> forceOn;                  // [tm_rgt] force from now on (the RGT), when it changed
    bool rotationChanged = false;                 // mapper's steering rotation differs from the running one
    std::vector<std::string> waiting;             // what changed but waits for the next Start, one line each

    [[nodiscard]] bool any() const {
        return mapper || combinedPedals || antiDeadZonePercent || centringSpringPercent || rgtMode || pedalsSwapped ||
               sequential || forceOn || !waiting.empty();
    }
};

// What of `next` (the file as read again, prepared as Start prepares it: the rig's inputs filled in, the wheel's
// labels applied) a session running with `running` uses now. Pure; `running` is what the session uses at the moment
// (Start's config with the earlier live changes in it).
[[nodiscard]] LiveMappingChange liveMappingChange(const EmulatorConfig& running, const EmulatorConfig& next);

// `running` with `change` taken in: what the session compares the next read with.
void applyLiveMappingChange(EmulatorConfig& running, const LiveMappingChange& change);

}  // namespace wheelbri

// SPDX-License-Identifier: GPL-3.0-or-later
#include "wheelbri/LiveMapping.hpp"

#include "wheelbri/StartNeeds.hpp"

#include <cmath>

namespace wheelbri {

LiveMappingChange liveMappingChange(const EmulatorConfig& running, const EmulatorConfig& next) {
    LiveMappingChange change;
    if (next.mapper != running.mapper) {
        if (next.mapper.accessories != running.mapper.accessories) {
            change.waiting.emplace_back("the accessories the mapping reads (the whole mapping)");
        } else {
            change.mapper = next.mapper;
            change.rotationChanged =
                std::fabs(next.mapper.steering.targetRotationDeg - running.mapper.steering.targetRotationDeg) >= 0.5F;
            // The accessories' own devices (the TMX's TH8A, TSS) are made at Start: the mapping is taken now, but an
            // accessory mapped or unmapped since appears or goes at the next Start.
            if (const auto profile = next.targetProfile == running.targetProfile ? makeProfile(running.targetProfile)
                                                                                  : nullptr) {
                const std::vector<Accessory> after = mappedAccessories(*profile, next.mapper);
                if (mappedAccessories(*profile, running.mapper) != after) {
                    std::string names;
                    for (const Accessory& a : after) names += (names.empty() ? "" : ", ") + std::string(a.name);
                    change.waiting.emplace_back("the accessories shown as devices of their own (now: " +
                                                (names.empty() ? std::string("none") : names) + ")");
                }
            }
        }
    }
    if (next.combinedPedals != running.combinedPedals) change.combinedPedals = next.combinedPedals;
    if (next.antiDeadZonePercent != running.antiDeadZonePercent) change.antiDeadZonePercent = next.antiDeadZonePercent;

    // The target's own switches: only for the target that runs (another target waits, below).
    if (next.targetProfile == running.targetProfile) {
        if (std::fabs(next.centringSpringPercent - running.centringSpringPercent) >= 0.5F) {
            const auto profile = makeProfile(running.targetProfile);
            if (profile != nullptr && profile->identity().centringSpring) {
                change.centringSpringPercent = next.centringSpringPercent;
            }
        }
        if (running.targetProfile == "tm_rgt" && next.rgt != running.rgt) {
            if (const std::string levers = leversProblem(next); levers.empty()) {
                change.rgtMode = next.rgt;
            } else {
                change.waiting.emplace_back("[tm_rgt] pedal set Levers (the running axes and pedal set stay): " +
                                            levers);
            }
        }
        if (running.targetProfile == "tm_tmx" && next.tmxPedalsSwapped != running.tmxPedalsSwapped) {
            change.pedalsSwapped = next.tmxPedalsSwapped;
        }
        if (running.targetProfile == "g25" && next.g25Sequential != running.g25Sequential) {
            change.sequential = next.g25Sequential;
        }
        if (running.targetProfile == "tm_rgt" && next.rgtForceOn != running.rgtForceOn) {
            change.forceOn = next.rgtForceOn;
        }
    }

    const auto waits = [&change](const bool differs, const char* what) {
        if (differs) change.waiting.emplace_back(what);
    };
    waits(next.targetProfile != running.targetProfile, "the target");
    waits(next.buttonOrder != running.buttonOrder, "[buttons] order");
    waits(next.sourceDeviceMatch != running.sourceDeviceMatch, "the wheel ([emulator] source_device)");
    waits(next.statePort != running.statePort || next.ffbPort != running.ffbPort, "the ports");
    waits(next.stateRateHz != running.stateRateHz, "[emulator] state_rate_hz");
    waits(next.trueForce != running.trueForce, "[emulator] trueforce");
    waits(next.gameFfb != running.gameFfb || next.ffbInvert != running.ffbInvert || next.ffb != running.ffb, "[ffb]");
    return change;
}

void applyLiveMappingChange(EmulatorConfig& running, const LiveMappingChange& change) {
    if (change.mapper) running.mapper = *change.mapper;
    if (change.combinedPedals) running.combinedPedals = *change.combinedPedals;
    if (change.antiDeadZonePercent) running.antiDeadZonePercent = *change.antiDeadZonePercent;
    if (change.centringSpringPercent) running.centringSpringPercent = *change.centringSpringPercent;
    if (change.rgtMode) running.rgt = *change.rgtMode;
    if (change.pedalsSwapped) running.tmxPedalsSwapped = *change.pedalsSwapped;
    if (change.sequential) running.g25Sequential = *change.sequential;
    if (change.forceOn) running.rgtForceOn = *change.forceOn;
}

}  // namespace wheelbri

// SPDX-License-Identifier: GPL-3.0-or-later
#include "Poke.hpp"

#include "TargetWalk.hpp"
#include "targets/Targets.hpp"

#include "wheelbri/DeviceLabels.hpp"
#include "wheelbri/DeviceProfile.hpp"
#include "wheelbri/EmulatorConfig.hpp"
#include "wheelbri/MappingEdit.hpp"
#include "wheelbri/WheelState.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <utility>

namespace wheelbri::emulators {
namespace {

constexpr float kMoved = 0.4F;    // a routed field moves at least this much of its range (combined pedals: a half)
constexpr float kStill = 0.02F;   // every other field moves less than this

constexpr std::array<std::string_view, 8> kHatNames = {"Up",   "Up-Right",  "Right", "Down-Right",
                                                       "Down", "Down-Left", "Left",  "Up-Left"};
constexpr std::array<std::int8_t, 4> kHatPokes = {0, 2, 4, 6};   // up, right, down, left (MappingModel::hat's order)

std::string_view probeAxisName(const ProbeAxis axis) {
    switch (axis) {
        case ProbeAxis::Steering: return "Steering";
        case ProbeAxis::Throttle: return "Throttle";
        case ProbeAxis::Brake: return "Brake";
        case ProbeAxis::Clutch: return "Clutch";
        case ProbeAxis::Handbrake: return "Handbrake";
        case ProbeAxis::LeftLever: return "LeftLever";
        case ProbeAxis::RightLever: return "RightLever";
        case ProbeAxis::Combined: return "Combined";
    }
    return "?";
}

std::string hatText(const std::int8_t hat) {
    return hat == kHatCentered || hat < 0 || hat > 7 ? std::string("centred")
                                                     : "hat " + std::string(kHatNames[static_cast<std::size_t>(hat)]);
}

// What the game sees of the target, as far as a poke can change it.
struct Snapshot {
    std::vector<bool> pressed;   // by the target's named buttons (Names below)
    std::vector<float> axes;     // by the observed axes
    std::int8_t hat = kHatCentered;
};

// The fields a poke is checked on: every named target button (an accessory's too), and the axes on the target's
// report (its catalogue entry), the TSS's handbrake lever where the target has one.
struct Watched {
    std::vector<std::string_view> names;
    std::vector<std::size_t> targetIndex;   // the target button of each name
    std::vector<ProbeAxis> axes;
};

Watched watched(const TargetProbe& probe, const std::string_view profile) {
    Watched w;
    const IDeviceProfile& target = probe.profile();
    for (std::size_t t = 0; t < target.buttonCount(); ++t) {
        if (const std::string_view name = target.buttonName(t); !name.empty()) {
            w.names.push_back(name);
            w.targetIndex.push_back(t);
        }
    }
    for (const TargetEntry* entry : targetEntries()) {
        if (entry->profile != profile) continue;
        for (const TargetAxis& axis : entry->axes) w.axes.push_back(axis.axis);
    }
    if (hasHandbrake(target) &&
        std::find(w.axes.begin(), w.axes.end(), ProbeAxis::Handbrake) == w.axes.end()) {
        w.axes.push_back(ProbeAxis::Handbrake);
    }
    return w;
}

Snapshot snapshot(TargetProbe& probe, const Watched& w, const TargetReport& report) {
    probe.take(report);
    Snapshot s;
    for (const std::string_view name : w.names) s.pressed.push_back(probe.pressed(name));
    for (const ProbeAxis axis : w.axes) s.axes.push_back(probe.axis(axis));
    s.hat = probe.hat();
    return s;
}

// One control moved, and what the mapping says it does.
struct Poke {
    std::size_t device = 0;
    ControlType type = ControlType::Button;
    int index = 0;
    float raw = 0.0F;                    // an axis: where it is moved to
    std::int8_t hat = kHatCentered;      // a hat: the direction
    std::string text;                    // `R3 (346e:0005) button 114 "Gear 3"`
    std::vector<std::size_t> buttons;    // target buttons it must press
    std::int8_t wantHat = kHatCentered;  // the hat it must give
    std::vector<ProbeAxis> moves;        // fields it must move fully (each role's first field)
    std::vector<ProbeAxis> mayMove;      // fields it may move too (a role's other fields)
};

std::string kindOf(const RigDeviceSpec& spec, const ControlType type, const int index) {
    for (const RigControlSpec& c : spec.controls) {
        if (c.type == type && c.index == index) return c.kind;
    }
    return {};
}

float restOf(const RigDeviceSpec& spec, const int axis) {
    for (const RigControlSpec& c : spec.controls) {
        if (c.type == ControlType::Axis && c.index == axis) return c.rest;
    }
    return 0.0F;
}

std::string deviceText(const RigDeviceSpec& spec) {
    return spec.name + " (" + deviceId(spec.vendorId, spec.productId) + ")";
}

// The wanted outcome of `poke` in words.
std::string wantText(const Poke& poke, const IDeviceProfile& target) {
    std::string text;
    const auto add = [&text](const std::string& part) { text += (text.empty() ? "" : ", ") + part; };
    for (const std::size_t t : poke.buttons) add(std::string(target.buttonName(t)));
    if (poke.wantHat != kHatCentered) add(hatText(poke.wantHat));
    for (const ProbeAxis axis : poke.moves) add(std::string(probeAxisName(axis)) + " moved");
    return text.empty() ? "nothing" : text + " alone";
}

// What `now` differs in from `rest`, in words ("" when nothing).
std::string changes(const Snapshot& now, const Snapshot& rest, const Watched& w) {
    std::string text;
    const auto add = [&text](const std::string& part) { text += (text.empty() ? "" : ", ") + part; };
    for (std::size_t i = 0; i < w.names.size(); ++i) {
        if (now.pressed[i] != rest.pressed[i]) add(std::string(w.names[i]) + (now.pressed[i] ? "" : " released"));
    }
    if (now.hat != rest.hat) add(hatText(now.hat));
    for (std::size_t i = 0; i < w.axes.size(); ++i) {
        if (std::fabs(now.axes[i] - rest.axes[i]) >= kStill) {
            char value[32];
            std::snprintf(value, sizeof value, " %.2f", static_cast<double>(now.axes[i]));
            add(std::string(probeAxisName(w.axes[i])) + value);
        }
    }
    return text;
}

// Whether `now` is what `poke` wants on top of `rest`.
bool matches(const Poke& poke, const Snapshot& now, const Snapshot& rest, const Watched& w) {
    for (std::size_t i = 0; i < w.names.size(); ++i) {
        const bool wanted =
            std::find(poke.buttons.begin(), poke.buttons.end(), w.targetIndex[i]) != poke.buttons.end();
        if (now.pressed[i] != (wanted || rest.pressed[i])) return false;
    }
    if (now.hat != (poke.wantHat != kHatCentered ? poke.wantHat : rest.hat)) return false;
    for (std::size_t i = 0; i < w.axes.size(); ++i) {
        const float delta = std::fabs(now.axes[i] - rest.axes[i]);
        const ProbeAxis axis = w.axes[i];
        if (std::find(poke.moves.begin(), poke.moves.end(), axis) != poke.moves.end()) {
            if (delta < kMoved) return false;
        } else if (std::find(poke.mayMove.begin(), poke.mayMove.end(), axis) == poke.mayMove.end()) {
            if (delta >= kStill) return false;
        }
    }
    return true;
}

// The pokes of `setup`, each with what `model` says it does on `target`.
std::vector<Poke> pokesOf(const RigSetup& setup, const MappingModel& model, const IDeviceProfile& target,
                          const std::string_view profile, const TargetOptions& options) {
    std::vector<Poke> pokes;
    const auto want = [&](Poke& poke, const ControlRef& control) {
        for (const ControlUse& use : usesOf(model, target, control)) {
            switch (use.kind) {
                case ControlUse::Kind::Button:
                case ControlUse::Kind::Secondary:
                    // Only named buttons reach a game (usesOf counts only those).
                    poke.buttons.push_back(use.index);
                    break;
                case ControlUse::Kind::Hat: poke.wantHat = kHatPokes.at(use.index); break;
                case ControlUse::Kind::Axis: {
                    const std::vector<ProbeAxis> route = pokeRoute(use.index, profile, options);
                    if (!route.empty()) poke.moves.push_back(route.front());
                    for (std::size_t r = 1; r < route.size(); ++r) poke.mayMove.push_back(route[r]);
                    break;
                }
            }
        }
    };
    for (std::size_t d = 0; d < setup.devices.size(); ++d) {
        const RigDeviceSpec& spec = setup.devices[d];
        const DeviceId id = d == 0 ? DeviceId{} : spec.id();   // the wheel's controls are the mapping's device 0
        for (int a = 0; a < spec.axes; ++a) {
            Poke poke;
            poke.device = d;
            poke.type = ControlType::Axis;
            poke.index = a;
            const float rest = restOf(spec, a);
            poke.raw = rest >= 0.5F ? -1.0F : 1.0F;   // its far end: a pedal fully pressed, the steering full right
            const std::string kind = kindOf(spec, ControlType::Axis, a);
            poke.text = deviceText(spec) + " axis " + std::to_string(a) + (kind.empty() ? "" : " \"" + kind + "\"") +
                        (poke.raw > 0 ? " to +1" : " to -1");
            want(poke, ControlRef{SourceRef{id, a}, /*axis=*/true});
            pokes.push_back(std::move(poke));
        }
        for (int b = 0; b < spec.buttons; ++b) {
            Poke poke;
            poke.device = d;
            poke.type = ControlType::Button;
            poke.index = b;
            const std::string kind = kindOf(spec, ControlType::Button, b);
            poke.text = deviceText(spec) + " button " + std::to_string(b) + (kind.empty() ? "" : " \"" + kind + "\"");
            want(poke, ControlRef{SourceRef{id, b}, /*axis=*/false});
            pokes.push_back(std::move(poke));
        }
        if (spec.hat) {
            for (const std::int8_t direction : kHatPokes) {
                Poke poke;
                poke.device = d;
                poke.type = ControlType::Hat;
                poke.hat = direction;
                poke.text = deviceText(spec) + " " + hatText(direction);
                // A real hat goes to the target's as it is, but only the wheel's (Mapper::mapHat).
                if (d == 0) poke.wantHat = direction;
                pokes.push_back(std::move(poke));
            }
        }
    }
    return pokes;
}

}  // namespace

std::string PokeReport::text() const {
    std::string out = title + ": " + std::to_string(poked) + " controls poked, " + std::to_string(mismatches.size()) +
                      " mismatch" + (mismatches.size() == 1 ? "" : "es");
    for (const std::string& line : mismatches) out += "\n  " + line;
    return out;
}

std::vector<ProbeAxis> pokeRoute(const std::size_t axisRole, const std::string_view profile,
                                 const TargetOptions& options) {
    using A = ProbeAxis;
    if (axisRole == MappingModel::kSteering) return {A::Steering};
    if (axisRole == MappingModel::kHandbrake) return {A::Handbrake};
    if (profile == "tm_rgt") {
        // DeviceProfile.hpp, withRgtMode: Y the brake field, Rz the throttle's, Slider 0 the clutch's, Slider 1 the
        // right lever's.
        const RgtAxes axes = options.rgt.effectiveAxes();
        const bool clutchSet = options.rgt.pedalSet == RgtPedalSet::Clutch;
        switch (axisRole) {
            case MappingModel::kThrottle: return {axes == RgtAxes::Two ? A::Brake : A::Throttle};
            case MappingModel::kBrake: return {A::Brake};
            case MappingModel::kClutch: return clutchSet ? std::vector<A>{A::Clutch} : std::vector<A>{};
            case MappingModel::kLeftLever:
                if (clutchSet) return {};
                return {axes == RgtAxes::Five ? A::Clutch : A::Brake};
            case MappingModel::kRightLever:
                if (clutchSet) return {};
                return {axes == RgtAxes::Five ? A::RightLever : axes == RgtAxes::Three ? A::Throttle : A::Brake};
            default: return {};
        }
    }
    // The G25's and G27's Slider 0 carries the combined pedals always (TargetReport::combined).
    const bool ownCombined = profile == "g25" || profile == "g27";
    const bool swapped = profile == "tm_tmx" && options.tmxPedalsSwapped;
    std::vector<A> route;
    switch (axisRole) {
        case MappingModel::kThrottle:
            // Combined pedals: the throttle's field carries both (withCombinedPedals); the TMX's MODE swap: the
            // throttle on the clutch's field.
            route = {options.combinedPedals ? A::Throttle : swapped ? A::Clutch : A::Throttle};
            break;
        case MappingModel::kBrake: route = {options.combinedPedals ? A::Throttle : A::Brake}; break;
        case MappingModel::kClutch: route = {swapped ? A::Throttle : A::Clutch}; break;
        default: return {};   // the levers: the RGT's only
    }
    if (ownCombined && axisRole != MappingModel::kClutch) route.push_back(A::Combined);
    return route;
}

PokeReport pokeAll(const RigSetup& setup, const std::string_view profile, const TargetOptions& options,
                   const MapperConfig& mapper, const MapperConfig* const loopMapper) {
    PokeReport report;
    report.title = setup.name + " x " + std::string(profile) +
                   (options.buttonOrder == ButtonOrder::Native ? " native" : "") +
                   (options.combinedPedals ? " combined" : "") + (options.tmxPedalsSwapped ? " swapped" : "");
    if (profile == "tm_rgt") {
        report.title += " " + std::to_string(static_cast<int>(options.rgt.axes)) +
                        (options.rgt.pedalSet == RgtPedalSet::Clutch ? "P" : "L");
    }
    EmulatorConfig config;
    config.targetProfile = std::string(profile);
    config.mapper = mapper;
    config.buttonOrder = options.buttonOrder;
    config.combinedPedals = options.combinedPedals;
    config.rgt = options.rgt;
    config.tmxPedalsSwapped = options.tmxPedalsSwapped;
    const MappingModel model = mappingModel(config);
    const auto target = makeProfile(profile);
    if (target == nullptr) throw std::invalid_argument("no target " + std::string(profile));
    const std::vector<Poke> pokes = pokesOf(setup, model, *target, profile, options);

    // Step 0: the rig at rest; then each poke and the rig at rest again after it.
    std::vector<Step> steps;
    steps.push_back([](std::vector<EmulatedRigDevice>& devices) {
        for (EmulatedRigDevice& device : devices) device.rest();
    });
    for (const Poke& poke : pokes) {
        steps.push_back([&poke](std::vector<EmulatedRigDevice>& devices) {
            EmulatedRigDevice& device = devices[poke.device];
            switch (poke.type) {
                case ControlType::Axis: device.moveIndex(poke.index, poke.raw); break;
                case ControlType::Button: device.pressIndex(poke.index); break;
                case ControlType::Hat: device.hat(poke.hat); break;
            }
        });
        steps.push_back([](std::vector<EmulatedRigDevice>& devices) {
            for (EmulatedRigDevice& device : devices) device.rest();
        });
    }
    const std::vector<PushLoopRig::Published> got =
        walk(setup, profile, loopMapper != nullptr ? *loopMapper : mapper, options, steps);

    TargetProbe probe(profile, options);
    const Watched w = watched(probe, profile);
    const Snapshot rest = snapshot(probe, w, got.front().report);
    const Poke none;
    for (std::size_t p = 0; p < pokes.size(); ++p) {
        const Poke& poke = pokes[p];
        const Snapshot now = snapshot(probe, w, got[1 + 2 * p].report);
        if (!matches(poke, now, rest, w)) {
            const std::string came = changes(now, rest, w);
            report.mismatches.push_back(poke.text + ": want " + wantText(poke, *target) + "; got " +
                                        (came.empty() ? "nothing" : came));
        }
        const Snapshot after = snapshot(probe, w, got[2 + 2 * p].report);
        if (!matches(none, after, rest, w)) {
            report.mismatches.push_back(poke.text + ", released: want the rest state; got " + changes(after, rest, w));
        }
        ++report.poked;
    }
    return report;
}

}  // namespace wheelbri::emulators

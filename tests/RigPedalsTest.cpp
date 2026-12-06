// SPDX-License-Identifier: GPL-3.0-or-later
// The pedal personas (tests/emulators/rig/Pedals.hpp), auto-mapped from their Rig, through the service's own loop
// (PushLoopRig) on every target, read back by the target probe: each pedal's travel, combined pedals where a target
// offers them, Invert staying the Mapping tab's (never the Rig's), a pedal set without a clutch.
#include "emulators/Catalogue.hpp"
#include "emulators/PushEmulators.hpp"
#include "emulators/RigDevice.hpp"
#include "emulators/RigSetup.hpp"
#include "emulators/TargetProbe.hpp"
#include "emulators/rig/Pedals.hpp"
#include "emulators/rig/WheelBase.hpp"

#include "wheelbri/DeviceProfile.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <deque>
#include <stdexcept>
#include <string>
#include <vector>

namespace wheelbri::emulators {
namespace {

// A pedal axis is 16 bits on every target: well within this of where it should be.
constexpr float kTol = 0.002F;

// The targets whose Mapping tab offers [pedals] combined: all but the RGT, whose pedals follow its own modes
// (MappingEditView: drawCombinedPedals unless the RGT; runLoop: the RGT's mode, "combined pedals do not apply").
constexpr std::array<std::string_view, 5> kCombinedTargets = {"g920", "g923", "g25", "g27", "tm_tmx"};

struct Press {
    float throttle = 0.0F;
    float brake = 0.0F;
    float clutch = 0.0F;
};

// Runs `setup` (its first device the wheel, the others accessories in order) on `target` with `mapper` and `options`;
// the last device has the pedals and gets each press at (i + 1) * 10 ms. The report the game had 5 ms after each.
std::vector<TargetReport> runPresses(const RigSetup& setup, const std::string_view target, const MapperConfig& mapper,
                                     const TargetOptions& options, const std::vector<Press>& presses) {
    VirtualClock clock;
    std::deque<EmulatedPushDevice> push;
    for (const RigDeviceSpec& spec : setup.devices) push.emplace_back(spec.name, clock);
    EmulatedRigDevice pedals(setup.devices.back());
    for (std::size_t i = 0; i < presses.size(); ++i) {
        pressAll(pedals, presses[i].throttle, presses[i].brake, presses[i].clutch);
        pedals.toPushDevice(push.back(), (i + 1) * 10 * kMs);
    }
    PushLoopRig::Options loop;
    loop.targetProfile = std::string(target);
    loop.mapper = mapper;
    loop.target = options;
    PushLoopRig rig(clock, push.front(), loop);
    for (std::size_t d = 1; d < push.size(); ++d) rig.addAccessory(push[d]);
    rig.run((presses.size() + 1) * 10 * kMs);
    std::vector<TargetReport> reports;
    for (std::size_t i = 0; i < presses.size(); ++i) {
        const PushLoopRig::Published* const published = rig.publishedAt((i + 1) * 10 * kMs + 5 * kMs);
        EXPECT_NE(published, nullptr) << "press " << i;
        reports.push_back(published != nullptr ? published->report : neutralReport());
    }
    return reports;
}

std::vector<TargetReport> runPresses(const RigSetup& setup, const std::string_view target,
                                     const std::vector<Press>& presses, const TargetOptions& options = {}) {
    return runPresses(setup, target, autoMapped(setup, target), options, presses);
}

// The pedal sets with three pedals beyond the user's through the R3 (that one is TargetTest's walk rig: checkAxes,
// checkCombinedPedals): a USB pedal set next to the R3.
std::vector<RigSetup> threePedalSetups() {
    return {RigSetup{"R3 + USB pedals", {r3Alone(), usbPedals()}}};
}

TEST(RigPedals, PersonasInTheCatalogue) {
    std::vector<std::string> names;
    for (const RigDeviceSpec& spec : personas()) names.push_back(spec.name);
    for (const RigDeviceSpec& spec : {mozaPedalsThroughBase(), usbPedals(), twoPedals(), restHighPedals()}) {
        EXPECT_NE(std::find(names.begin(), names.end(), spec.name), names.end()) << spec.name;
        EXPECT_NO_THROW(EmulatedRigDevice{spec}) << spec.name;
    }
    for (const RigDeviceSpec& spec : {usbPedals(), twoPedals(), restHighPedals()}) {
        EXPECT_EQ(spec.kind, DeviceKind::Pedals) << spec.name;
    }
    EXPECT_EQ(twoPedals().control(ControlType::Axis, "Clutch"), nullptr);
    // The user's pedals are the R3's axes (its Rig file), released at -1 (its --print and telemetry).
    const RigDeviceSpec moza = mozaPedalsThroughBase();
    EXPECT_EQ(moza.id(), r3Alone().id());
    EXPECT_EQ(moza.kind, DeviceKind::Wheel);
    const std::array<std::pair<const char*, int>, 3> axes = {{{"Throttle", 2}, {"Brake", 5}, {"Clutch", 6}}};
    for (const auto& [kind, index] : axes) {
        const RigControlSpec* const control = moza.control(ControlType::Axis, kind);
        ASSERT_NE(control, nullptr) << kind;
        EXPECT_EQ(control->index, index) << kind;
        EXPECT_EQ(control->rest, -1.0F) << kind;
    }
    std::vector<std::string> setupNames;
    for (const RigSetup& setup : setups()) setupNames.push_back(setup.name);
    for (const char* const name : {"R3 + USB pedals", "R3 + two pedals", "R3 + rest high pedals"}) {
        EXPECT_NE(std::find(setupNames.begin(), setupNames.end(), name), setupNames.end()) << name;
    }
}

TEST(RigPedals, PedalPressesFromWhereItRests) {
    EmulatedRigDevice low(usbPedals());
    pedal(low, "Throttle", 0.25F);
    EXPECT_FLOAT_EQ(low.state().axes[0], -0.5F);
    EmulatedRigDevice high(restHighPedals());
    EXPECT_FLOAT_EQ(high.state().axes[1], 1.0F);
    pedal(high, "Brake", 1.0F);
    EXPECT_FLOAT_EQ(high.state().axes[1], -1.0F);
    pressAll(high, 0.0F, 0.0F, 0.5F);
    EXPECT_FLOAT_EQ(high.state().axes[1], 1.0F);
    EXPECT_FLOAT_EQ(high.state().axes[2], 0.0F);

    EmulatedRigDevice two(twoPedals());
    EXPECT_NO_THROW(pressAll(two, 1.0F, 1.0F, 0.0F));
    EXPECT_THROW(pressAll(two, 0.0F, 0.0F, 0.5F), std::invalid_argument);
    EXPECT_THROW(pedal(two, "Throttle", 1.5F), std::invalid_argument);
    EXPECT_THROW(pedal(two, "Throttle", -0.1F), std::invalid_argument);
}

// Each pedal alone at 0, half and full reaches its own axis, the others staying at rest.
TEST(RigPedals, EachPedalReachesTheTarget) {
    const std::vector<Press> presses = {{0, 0, 0},    {0.5F, 0, 0}, {1, 0, 0}, {0, 0.5F, 0},
                                        {0, 1, 0},    {0, 0, 0.5F}, {0, 0, 1}};
    for (const RigSetup& setup : threePedalSetups()) {
        for (const std::string_view target : kTargets) {
            const std::vector<TargetReport> reports = runPresses(setup, target, presses);
            TargetProbe probe(target);
            for (std::size_t i = 0; i < presses.size(); ++i) {
                probe.take(reports[i]);
                const std::string where = setup.name + " on " + std::string(target) + ", press " + std::to_string(i);
                EXPECT_NEAR(probe.axis(ProbeAxis::Throttle), presses[i].throttle, kTol) << where;
                EXPECT_NEAR(probe.axis(ProbeAxis::Brake), presses[i].brake, kTol) << where;
                EXPECT_NEAR(probe.axis(ProbeAxis::Clutch), presses[i].clutch, kTol) << where;
            }
        }
    }
}

// Combined pedals on: the throttle's axis carries both (the middle at rest, the throttle pulls it down, the brake
// pushes it up, both pressed cancel), the brake's rests in the middle, the clutch stays on its own.
TEST(RigPedals, CombinedPedalsOnEveryTargetThatOffersThem) {
    const std::vector<Press> presses = {{0, 0, 0}, {0.5F, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}, {0, 0, 1}};
    const std::array<float, 6> combined = {0.5F, 0.25F, 0.0F, 1.0F, 0.5F, 0.5F};
    TargetOptions options;
    options.combinedPedals = true;
    for (const RigSetup& setup : threePedalSetups()) {
        for (const std::string_view target : kCombinedTargets) {
            const std::vector<TargetReport> reports = runPresses(setup, target, presses, options);
            TargetProbe probe(target, options);
            for (std::size_t i = 0; i < presses.size(); ++i) {
                probe.take(reports[i]);
                const std::string where = setup.name + " on " + std::string(target) + ", press " + std::to_string(i);
                EXPECT_NEAR(probe.axis(ProbeAxis::Combined), combined[i], kTol) << where;
                EXPECT_EQ(reports[i].throttle, reports[i].combined) << where;
                EXPECT_EQ(reports[i].brake, kPedalMiddle) << where;
                EXPECT_NEAR(probe.axis(ProbeAxis::Clutch), presses[i].clutch, kTol) << where;
            }
        }
    }
}

// Pedals released at +1: auto-mapped (no Invert from the Rig) the game sees them fully pressed at rest; with Invert
// set on the Mapping tab, at rest, and full when pressed.
TEST(RigPedals, RestHighNeedsInvertFromTheMappingTab) {
    const RigSetup setup{"R3 + rest high pedals", {r3Alone(), restHighPedals()}};
    const std::vector<Press> presses = {{0, 0, 0}, {1, 1, 1}};
    for (const std::string_view target : kTargets) {
        TargetProbe probe(target);
        const MapperConfig fromRig = autoMapped(setup, target);
        EXPECT_FALSE(fromRig.throttle.invert || fromRig.brake.invert || fromRig.clutch.invert) << target;
        probe.take(runPresses(setup, target, fromRig, {}, presses)[0]);
        for (const ProbeAxis axis : {ProbeAxis::Throttle, ProbeAxis::Brake, ProbeAxis::Clutch}) {
            EXPECT_NEAR(probe.axis(axis), 1.0F, kTol) << target << " without Invert, at rest";
        }

        MapperConfig inverted = fromRig;
        inverted.throttle.invert = inverted.brake.invert = inverted.clutch.invert = true;
        const std::vector<TargetReport> reports = runPresses(setup, target, inverted, {}, presses);
        for (std::size_t i = 0; i < presses.size(); ++i) {
            probe.take(reports[i]);
            for (const ProbeAxis axis : {ProbeAxis::Throttle, ProbeAxis::Brake, ProbeAxis::Clutch}) {
                EXPECT_NEAR(probe.axis(axis), i == 0 ? 0.0F : 1.0F, kTol) << target << " with Invert, press " << i;
            }
        }
    }
}

// Throttle and brake only: both reach the target, its clutch stays at rest whatever is pressed.
TEST(RigPedals, TwoPedalsLeaveTheClutchAtRest) {
    const RigSetup setup{"R3 + two pedals", {r3Alone(), twoPedals()}};
    const std::vector<Press> presses = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}};
    for (const std::string_view target : kTargets) {
        const MapperConfig mapper = autoMapped(setup, target);
        EXPECT_LT(mapper.clutch.sourceAxis, 0) << target;
        const std::vector<TargetReport> reports = runPresses(setup, target, mapper, {}, presses);
        TargetProbe probe(target);
        for (std::size_t i = 0; i < presses.size(); ++i) {
            probe.take(reports[i]);
            EXPECT_NEAR(probe.axis(ProbeAxis::Throttle), presses[i].throttle, kTol) << target << ", press " << i;
            EXPECT_NEAR(probe.axis(ProbeAxis::Brake), presses[i].brake, kTol) << target << ", press " << i;
            EXPECT_NEAR(probe.axis(ProbeAxis::Clutch), 0.0F, kTol) << target << ", press " << i;
        }
    }
}

}  // namespace
}  // namespace wheelbri::emulators

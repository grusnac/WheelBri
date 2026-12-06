// SPDX-License-Identifier: GPL-3.0-or-later
// The RGT's extras beyond the shared target checks (TargetTest.cpp walks its entry, emulators/targets/Rgt.cpp, as
// both identities, in its default mode: 5 axes, pedal set Clutch): every mode (AXES x PEDAL SET, rgtModes()) through
// the HID report of each identity, with the levers mapped by hand; the levers Start needs. Covered elsewhere, not
// repeated here (PushLoopTest): the Force button switching the centring spring
// (PushLoop.TheRgtsForceButtonSwitchesTheCentringSpringOffAndOn; a new strength while it is off:
// PushLoop.ACentringSpringChangedWhileRunningReachesTheWheelAndTheForceButtonKeepsIt); a mode switched mid-session in
// the next report (PushLoop.TheRgtsModeSwitchedMidSessionIsInTheNextPublishedReport). Start refused in the app with a
// lever not mapped: AppRun.RgtLeversNotMapped (tests/ui/AppTest.cpp).
#include "emulators/Catalogue.hpp"
#include "emulators/TargetProbe.hpp"
#include "emulators/TargetWalk.hpp"
#include "emulators/rig/Handbrake.hpp"
#include "emulators/rig/Pedals.hpp"
#include "emulators/rig/WheelBase.hpp"

#include "wheelbri/EmulatorConfig.hpp"
#include "wheelbri/StartNeeds.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <ostream>
#include <string>
#include <tuple>
#include <vector>

namespace wheelbri::emulators {
namespace {

// The user's R3 with its pedals and handbrake through the base. The levers are mapped by hand, as the Mapping tab
// does (the Rig never maps them): the left lever on the clutch pedal, the right lever on the handbrake. With the pedal
// set Clutch they stay mapped, and the game must not get them.
RigSetup leverRig() { return {"R3 with pedals and handbrake", {r3ThroughBase()}}; }

MapperConfig leversMapped(const RigSetup& rig) {
    MapperConfig mapper = autoMapped(rig, "tm_rgt");
    mapper.leftLever = mapRigAxis(mapper, rig, 0, "Clutch");
    mapper.rightLever = mapRigAxis(mapper, rig, 0, "Handbrake");
    return mapper;
}

// How far each control is pressed (0 released .. 1 fully); the left lever follows the clutch, the right the handbrake.
struct Pose {
    float throttle = 0;
    float brake = 0;
    float clutch = 0;
    float handbrake = 0;
};

const std::vector<Pose> kPoses = {
    {},                                     // all released
    {.throttle = 0.5F},  {.throttle = 1},   // each alone, half and full
    {.brake = 0.5F},     {.brake = 1},
    {.clutch = 0.5F},    {.clutch = 1},
    {.handbrake = 0.5F}, {.handbrake = 1},
    {.throttle = 0.3F, .handbrake = 0.8F},  // a pedal and its lever: the one pressed further
    {.throttle = 0.8F, .handbrake = 0.3F},
    {.brake = 0.8F, .clutch = 0.3F},
    {.brake = 0.3F, .clutch = 0.8F},
    {.throttle = 1, .brake = 1},            // gas and brake together (2 axes: they cancel)
};

// The field's value as 0..1 of its logical range, as the HID report carries it: a pedal or lever rests at the top
// (pressed fully: 0); BothOnY in the middle at rest, down with gas, up with the brake (combinedPedals).
double expectedField(const RgtCarries carries, const Pose& p) {
    const double gas = std::max(p.throttle, p.handbrake);
    const double brake = std::max(p.brake, p.clutch);
    switch (carries) {
        case RgtCarries::Brake: return 1.0 - p.brake;
        case RgtCarries::Throttle: return 1.0 - p.throttle;
        case RgtCarries::Clutch: return 1.0 - p.clutch;
        case RgtCarries::LeftLever: return 1.0 - p.clutch;
        case RgtCarries::RightLever: return 1.0 - p.handbrake;
        case RgtCarries::BrakeOrLeft: return 1.0 - brake;
        case RgtCarries::GasOrRight: return 1.0 - gas;
        case RgtCarries::BothOnY: return (1.0 - gas + brake) / 2.0;
        case RgtCarries::Rest: return 1.0;
    }
    return -1.0;
}

std::string modeName(const RgtMode mode) {
    return "axes" + std::to_string(static_cast<int>(mode.axes)) +
           (mode.pedalSet == RgtPedalSet::Levers ? "_levers" : "_clutch");
}

using ModeCase = std::tuple<std::size_t, Identity>;   // a row of rgtModes(), an identity

std::string caseName(const ModeCase& c) {
    return modeName(rgtModes()[std::get<0>(c)].mode) + (std::get<1>(c) == Identity::Maker ? "_maker" : "");
}

class TargetRgtModes : public ::testing::TestWithParam<ModeCase> {};

// Each mode as the identity's HID report carries it, the levers mapped (on the clutch pedal and the handbrake): its
// four pedal axes (Y, Rz, Slider 0, and Slider 1 or the maker's Dial) carry what docs/target-rgt.md's table says, for
// every pose; the steering stays centred. With the pedal set Clutch, 2 and 3 axes are 5 axes, and the levers reach
// nothing even though mapped. Not measured on a real RGT: which way 2 axes moves Y (the G25's combined pedals' way),
// and that 3 axes gives the one pressed further (docs/target-rgt.md).
TEST_P(TargetRgtModes, EachPedalAxisCarriesWhatTheModeSays) {
    const RgtModeRow& row = rgtModes()[std::get<0>(GetParam())];
    const TargetCase c{&rgtEntry(), ButtonOrder::Driver, std::get<1>(GetParam())};
    TargetOptions options;
    options.rgt = row.mode;
    options.makerIdentity = c.maker();
    const RigSetup rig = leverRig();
    std::vector<Step> steps;
    for (const Pose& p : kPoses) {
        steps.push_back([p](std::vector<EmulatedRigDevice>& d) {
            turn(d[0], 0.0F);
            pressAll(d[0], p.throttle, p.brake, p.clutch);
            pull(d[0], p.handbrake);
        });
    }
    const std::vector<PushLoopRig::Published> got = walk(rig, "tm_rgt", leversMapped(rig), options, steps);
    TargetProbe probe("tm_rgt", options);
    // The identity's four pedal fields, named by what they carry in the default mode (the entry's axes).
    std::array<const TargetAxis*, 4> fields{};
    const TargetAxis* steering = nullptr;
    for (const TargetAxis& a : c.axes()) {
        if (a.axis == ProbeAxis::Brake) fields[0] = &a;
        if (a.axis == ProbeAxis::Throttle) fields[1] = &a;
        if (a.axis == ProbeAxis::Clutch) fields[2] = &a;
        if (a.axis == ProbeAxis::RightLever) fields[3] = &a;
        if (a.axis == ProbeAxis::Steering) steering = &a;
    }
    ASSERT_NE(steering, nullptr);
    const std::array<const char*, 4> names = {"Y", "Rz", "Slider 0", c.maker() ? "Dial" : "Slider 1"};
    for (std::size_t i = 0; i < kPoses.size(); ++i) {
        SCOPED_TRACE("pose " + std::to_string(i));
        probe.take(got[i].report);
        for (std::size_t f = 0; f < fields.size(); ++f) {
            ASSERT_NE(fields[f], nullptr) << names[f];
            const HidField* const field =
                findField(probe.hidFields(), kPageGenericDesktop, fields[f]->usage, fields[f]->nth);
            ASSERT_NE(field, nullptr) << names[f];
            const std::optional<std::int64_t> value = readField(*field, probe.hid().view());
            ASSERT_TRUE(value.has_value()) << names[f];
            // Within the walk's tolerance, or one step of a coarser field (the maker's 8 bits).
            const double tol = std::max(0.002, 1.0 / (static_cast<double>(field->logicalMax) - field->logicalMin));
            EXPECT_NEAR(fractionOf(*field, *value), expectedField(row.axes[f], kPoses[i]), tol) << names[f];
        }
        const std::optional<std::int64_t> x = probe.hidValue(kPageGenericDesktop, kUsageX);
        ASSERT_TRUE(x.has_value());
        EXPECT_EQ(*x, steering->logicalMin + (std::int64_t{steering->logicalMax} - steering->logicalMin + 1) / 2);
    }
}

std::vector<ModeCase> modeCases() {
    std::vector<ModeCase> cases;
    for (std::size_t r = 0; r < rgtModes().size(); ++r) {
        cases.emplace_back(r, Identity::WheelBri);
        cases.emplace_back(r, Identity::Maker);
    }
    return cases;
}

INSTANTIATE_TEST_SUITE_P(Modes, TargetRgtModes, ::testing::ValuesIn(modeCases()),
                         [](const ::testing::TestParamInfo<ModeCase>& info) { return caseName(info.param); });

// The six rows are AXES x PEDAL SET, each once, and the clutch's are 5 axes (RgtMode::effectiveAxes).
TEST(TargetRgt, TheModeTableHasEveryModeOnce) {
    std::vector<std::string> seen;
    for (const RgtModeRow& row : rgtModes()) {
        seen.push_back(modeName(row.mode));
        if (row.mode.pedalSet == RgtPedalSet::Clutch) {
            EXPECT_EQ(row.mode.effectiveAxes(), RgtAxes::Five);
        }
    }
    std::sort(seen.begin(), seen.end());
    EXPECT_EQ(seen, (std::vector<std::string>{"axes2_clutch", "axes2_levers", "axes3_clutch", "axes3_levers",
                                              "axes5_clutch", "axes5_levers"}));
}

// What Start needs from the levers (leversProblem, which the app's Start and the command line check): the Rig never
// maps them, even with a clutch pedal and a handbrake on it; with the pedal set Levers Start is refused until both are
// mapped, saying which is missing; with Clutch they are not needed.
TEST(TargetRgt, StartNeedsBothLeversWithThePedalSetLevers) {
    const RigSetup rig = leverRig();
    EmulatorConfig config;
    config.targetProfile = "tm_rgt";
    config.mapper = autoMapped(rig, "tm_rgt");
    EXPECT_EQ(config.mapper.leftLever.sourceAxis, kUnmapped);
    EXPECT_EQ(config.mapper.rightLever.sourceAxis, kUnmapped);
    for (const RgtAxes axes : {RgtAxes::Two, RgtAxes::Three, RgtAxes::Five}) {
        SCOPED_TRACE(static_cast<int>(axes));
        config.rgt = {axes, RgtPedalSet::Clutch};
        EXPECT_EQ(leversProblem(config), "");
        config.rgt = {axes, RgtPedalSet::Levers};
        EXPECT_EQ(leversProblem(config).rfind("LEFT AND RIGHT LEVER NOT MAPPED", 0), 0U) << leversProblem(config);
    }
    config.mapper.leftLever = mapRigAxis(config.mapper, rig, 0, "Clutch");
    EXPECT_EQ(leversProblem(config).rfind("RIGHT LEVER NOT MAPPED", 0), 0U) << leversProblem(config);
    config.mapper.rightLever = mapRigAxis(config.mapper, rig, 0, "Handbrake");
    EXPECT_EQ(leversProblem(config), "");
    config.mapper.leftLever = {};
    EXPECT_EQ(leversProblem(config).rfind("LEFT LEVER NOT MAPPED", 0), 0U) << leversProblem(config);
}

}  // namespace
}  // namespace wheelbri::emulators

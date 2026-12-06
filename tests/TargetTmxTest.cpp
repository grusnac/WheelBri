// SPDX-License-Identifier: GPL-3.0-or-later
// The TMX's extras beyond the shared target checks (TargetTest.cpp walks its entry, emulators/targets/Tmx.cpp: the 13
// wheel buttons, A/B/X/Y and the paddles, the axes with the brake on Y, the hat, combined pedals, the rotation):
// target buttons 13-24 (its TH8A's and TSS's, devices of their own) never on the wheel's report; the MODE button's
// pedal swap ([tm_tmx] pedals) on both levels, and before combined pedals; which accessories a mapping presents
// (mappedAccessories), from the Rig's personas as a session auto-maps them. The TH8A's and TSS's own reports: plans
// 26 and 27. mappedAccessories on a hand-made mapping: DeviceProfile.MappedAccessoriesAreThoseWithASource.
#include "emulators/Catalogue.hpp"
#include "emulators/TargetProbe.hpp"
#include "emulators/TargetWalk.hpp"
#include "emulators/rig/ButtonBox.hpp"
#include "emulators/rig/Handbrake.hpp"
#include "emulators/rig/HShifter.hpp"
#include "emulators/rig/Pedals.hpp"
#include "emulators/rig/SequentialShifter.hpp"
#include "emulators/rig/WheelBase.hpp"

#include "wheelbri/DeviceProfile.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace wheelbri::emulators {
namespace {

constexpr std::string_view kTmx = "tm_tmx";
constexpr double kTol = 0.002;
constexpr std::size_t kBox = 2;   // walkRig's button box

// A HID axis field of the probe's report as 0..1 of its logical range (a pedal at rest: 1).
double field(const TargetProbe& probe, const std::uint16_t usage) {
    const HidField* const f = findField(probe.hidFields(), kPageGenericDesktop, usage);
    const std::optional<std::int64_t> v = probe.hidValue(kPageGenericDesktop, usage);
    return f != nullptr && v ? fractionOf(*f, *v) : -1.0;
}

// The pedals through the R3's base (walkRig's device 0): throttle, brake, clutch, 0..1 each.
Step pedals(const float throttle, const float brake, const float clutch) {
    return [=](std::vector<EmulatedRigDevice>& d) { pressAll(d[0], throttle, brake, clutch); };
}

// Every target button mapped from the box, the accessories' too; pressed one at a time from 13 on: in the published
// state, never on the wheel's report, which has 13 buttons.
TEST(TargetTmx, AccessoryButtonsNeverOnTheWheelsReport) {
    const RigSetup rig = walkRig();
    MapperConfig mapper = autoMapped(rig, kTmx);
    TargetProbe probe(kTmx);
    const std::vector<BoxButton> mapped = mapEveryTargetButton(mapper, probe.profile(), rig.devices[kBox]);
    ASSERT_EQ(mapped.size(), kTmxAllButtons);
    EXPECT_EQ(probe.profile().reportedButtonCount(), kTmxButtons);
    std::vector<Step> steps;
    for (std::size_t t = kTmxButtons; t < kTmxAllButtons; ++t) {
        steps.push_back([b = mapped[t].boxButton](std::vector<EmulatedRigDevice>& d) {
            d[kBox].rest();
            d[kBox].pressIndex(b);
        });
    }
    const std::vector<PushLoopRig::Published> got = walk(rig, kTmx, mapper, {}, steps);
    for (std::size_t i = 0; i < got.size(); ++i) {
        const std::size_t t = kTmxButtons + i;
        SCOPED_TRACE(mapped[t].name);
        probe.take(got[i].report);
        EXPECT_EQ(got[i].report.buttons, 1U << t);
        EXPECT_TRUE(probe.pressed(mapped[t].name));
        EXPECT_TRUE(hidButtons(probe.hidFields(), probe.hid().view()).empty());
    }
}

// PEDAL MODE: normal, the throttle on Rz and the clutch on Slider 0; swapped, each on the other's. The brake stays.
TEST(TargetTmx, SwappedPedalsTradeThrottleAndClutch) {
    const RigSetup rig = walkRig();
    for (const bool swapped : {false, true}) {
        SCOPED_TRACE(swapped ? "swapped" : "normal");
        TargetOptions options;
        options.tmxPedalsSwapped = swapped;
        const std::vector<PushLoopRig::Published> got = walk(
            rig, kTmx, autoMapped(rig, kTmx), options, {pedals(1, 0, 0), pedals(0, 0, 1), pedals(0, 0.5F, 0)});
        TargetProbe probe(kTmx, options);

        probe.take(got[0].report);   // the throttle pedal
        EXPECT_NEAR(probe.axis(ProbeAxis::Throttle), swapped ? 0.0 : 1.0, kTol);
        EXPECT_NEAR(probe.axis(ProbeAxis::Clutch), swapped ? 1.0 : 0.0, kTol);
        EXPECT_NEAR(field(probe, kUsageRz), swapped ? 1.0 : 0.0, kTol) << "Rz";
        EXPECT_NEAR(field(probe, kUsageSlider), swapped ? 0.0 : 1.0, kTol) << "Slider 0";

        probe.take(got[1].report);   // the clutch pedal
        EXPECT_NEAR(probe.axis(ProbeAxis::Throttle), swapped ? 1.0 : 0.0, kTol);
        EXPECT_NEAR(probe.axis(ProbeAxis::Clutch), swapped ? 0.0 : 1.0, kTol);
        EXPECT_NEAR(field(probe, kUsageRz), swapped ? 0.0 : 1.0, kTol) << "Rz";
        EXPECT_NEAR(field(probe, kUsageSlider), swapped ? 1.0 : 0.0, kTol) << "Slider 0";

        probe.take(got[2].report);   // the brake, half
        EXPECT_NEAR(probe.axis(ProbeAxis::Brake), 0.5, kTol);
        EXPECT_NEAR(field(probe, kUsageY), 0.5, kTol) << "Y";
    }
}

// The swap comes before anything else: with combined pedals, the clutch pedal (swapped onto the throttle) moves the
// combined axis on Rz, and the throttle pedal shows on Slider 0.
TEST(TargetTmx, TheSwapComesBeforeCombinedPedals) {
    const RigSetup rig = walkRig();
    TargetOptions options;
    options.tmxPedalsSwapped = true;
    options.combinedPedals = true;
    const std::vector<PushLoopRig::Published> got =
        walk(rig, kTmx, autoMapped(rig, kTmx), options, {pedals(0, 0, 1), pedals(1, 0, 0), pedals(0, 1, 0)});
    TargetProbe probe(kTmx, options);
    const std::array<double, 3> combined = {0.0, 0.5, 1.0};   // down with the (swapped) throttle, up with the brake
    const std::array<double, 3> slider = {1.0, 0.0, 1.0};     // the throttle pedal, at rest at the top
    for (std::size_t i = 0; i < got.size(); ++i) {
        SCOPED_TRACE("step " + std::to_string(i));
        probe.take(got[i].report);
        EXPECT_NEAR(probe.axis(ProbeAxis::Combined), combined[i], kTol);
        EXPECT_NEAR(field(probe, kUsageRz), combined[i], kTol) << "Rz";
        EXPECT_NEAR(field(probe, kUsageY), 0.5, kTol) << "Y: the brake's field in the middle";
        EXPECT_NEAR(field(probe, kUsageSlider), slider[i], kTol) << "Slider 0";
    }
}

// Which of the TMX's accessories a session presents (mappedAccessories), the mapping auto-made from the Rig, or with a
// button mapped by hand as the Mapping tab does.
struct PresenceCase {
    std::string name;
    RigSetup rig;
    std::function<void(MapperConfig&, const RigSetup&)> byHand;
    std::vector<std::string_view> present;
};

std::vector<PresenceCase> presenceCases() {
    const auto none = [](MapperConfig&, const RigSetup&) {};
    return {
        {"no gears, shifter or handbrake", {"R3 + button box", {r3Alone(), buttonBox()}}, none, {}},
        {"a sequential shifter, not auto-mapped", {"R3 + sequential", {r3Alone(), sequentialOverUsb()}}, none, {}},
        {"gears", {"R3 + HGP", {r3Alone(), hgpOverUsb()}}, none, {"TH8A"}},
        {"a handbrake", {"R3 + HBP", {r3Alone(), hbpOverUsb()}}, none, {"TSS"}},
        {"gears and a handbrake", {"R3 + HGP + HBP", {r3Alone(), hgpOverUsb(), hbpOverUsb()}}, none, {"TH8A", "TSS"}},
        {"Shifter + by hand",
         {"R3 + sequential", {r3Alone(), sequentialOverUsb()}},
         [](MapperConfig& m, const RigSetup& r) { mapRigButton(m, r, "Shift up", kTmx, "Shifter +"); },
         {"TH8A"}},
        {"TSS + by hand",
         {"R3 + handbrake button", {r3Alone(), handbrakeButton()}},
         [](MapperConfig& m, const RigSetup& r) { mapRigButton(m, r, "Handbrake", kTmx, "TSS +"); },
         {"TSS"}},
    };
}

TEST(TargetTmx, TheAccessoriesPresentedAreThoseTheMappingGives) {
    const auto tmx = makeProfile(kTmx);
    ASSERT_NE(tmx, nullptr);
    for (const PresenceCase& c : presenceCases()) {
        SCOPED_TRACE(c.name);
        MapperConfig mapper = autoMapped(c.rig, kTmx);
        c.byHand(mapper, c.rig);
        std::vector<std::string_view> got;
        for (const Accessory& a : mappedAccessories(*tmx, mapper)) got.push_back(a.name);
        EXPECT_EQ(got, c.present);
    }
}

}  // namespace
}  // namespace wheelbri::emulators

// SPDX-License-Identifier: GPL-3.0-or-later
// The H-pattern shifter personas (tests/emulators/rig/HShifter.hpp) as their own USB device next to the R3, auto-mapped
// from their Rig, through the service's own loop (PushLoopRig) on every target, read back by the target probe: each
// gear lights exactly its target button, Gear 7 only where the target has one, neutral none, a target without gears
// (the RGT) nothing, and a fast shift never shows two gears at once. The HGP through the base: RigWheelBaseTest.
#include "emulators/Catalogue.hpp"
#include "emulators/PushEmulators.hpp"
#include "emulators/RigDevice.hpp"
#include "emulators/RigSetup.hpp"
#include "emulators/TargetProbe.hpp"
#include "emulators/rig/HShifter.hpp"
#include "emulators/rig/WheelBase.hpp"

#include "wheelbri/AutoMap.hpp"
#include "wheelbri/DeviceProfile.hpp"
#include "wheelbri/EmulatorConfig.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <deque>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace wheelbri::emulators {
namespace {

using Shift = std::function<void(EmulatedRigDevice&)>;

struct TimedShift {
    std::uint64_t atNs = 0;
    Shift shift;
};

// Runs `setup` (its first device the wheel, the others accessories in order) on `target`, auto-mapped; the last device
// has the gears and gets each shift at its time. Every report the loop published.
std::vector<PushLoopRig::Published> runTimed(const RigSetup& setup, const std::string_view target,
                                             const std::vector<TimedShift>& shifts, const std::uint64_t endNs) {
    VirtualClock clock;
    std::deque<EmulatedPushDevice> push;
    for (const RigDeviceSpec& spec : setup.devices) push.emplace_back(spec.name, clock);
    EmulatedRigDevice shifter(setup.devices.back());
    for (const TimedShift& s : shifts) {
        s.shift(shifter);
        shifter.toPushDevice(push.back(), s.atNs);
    }
    PushLoopRig::Options loop;
    loop.targetProfile = std::string(target);
    loop.mapper = autoMapped(setup, target);
    PushLoopRig rig(clock, push.front(), loop);
    for (std::size_t d = 1; d < push.size(); ++d) rig.addAccessory(push[d]);
    rig.run(endNs);
    return rig.published();
}

// Each shift at (i + 1) * 10 ms; the report the game had 5 ms after each.
std::vector<TargetReport> runShifts(const RigSetup& setup, const std::string_view target,
                                    const std::vector<Shift>& shifts) {
    std::vector<TimedShift> timed;
    for (std::size_t i = 0; i < shifts.size(); ++i) timed.push_back({(i + 1) * 10 * kMs, shifts[i]});
    const std::uint64_t endNs = (shifts.size() + 1) * 10 * kMs;
    const std::vector<PushLoopRig::Published> published = runTimed(setup, target, timed, endNs);
    std::vector<TargetReport> reports;
    for (std::size_t i = 0; i < shifts.size(); ++i) {
        const std::uint64_t at = (i + 1) * 10 * kMs + 5 * kMs;
        const PushLoopRig::Published* last = nullptr;
        for (const PushLoopRig::Published& p : published) {
            if (p.atNs <= at) last = &p;
        }
        EXPECT_NE(last, nullptr) << "shift " << i;
        reports.push_back(last != nullptr ? last->report : neutralReport());
    }
    return reports;
}

Shift to(const std::string_view gear) {
    return [gear](EmulatedRigDevice& s) { shiftTo(s, gear); };
}
Shift toNeutral() {
    return [](EmulatedRigDevice& s) { neutral(s); };
}

[[nodiscard]] bool hasGears(const IDeviceProfile& profile) { return profile.gearButton(0) >= 0; }

// The names of the target's gear buttons pressed in the probe's report.
std::vector<std::string> gearsPressed(const TargetProbe& probe) {
    std::vector<std::string> names;
    for (std::size_t g = 0; g < kGearCount; ++g) {
        const int button = probe.profile().gearButton(g);
        if (button < 0) continue;
        const std::string_view name = probe.profile().buttonName(static_cast<std::size_t>(button));
        if (probe.pressed(name)) names.emplace_back(name);
    }
    return names;
}

// The Mapping tab's notices for `setup` on `target` (applyRig's, as autoMapped runs it).
std::vector<std::string> notices(const RigSetup& setup, const std::string_view target) {
    EmulatorConfig config;
    config.targetProfile = std::string(target);
    config.fromRig = true;
    config.autoInputs.axes.fill(true);
    config.autoInputs.hat.fill(true);
    config.autoInputs.buttons.fill(true);
    return applyRig(config, setup.rig());
}

const RigSetup kHgpSetup{"R3 + HGP over USB", {r3Alone(), hgpOverUsb()}};
const RigSetup kSixSetup{"R3 + 6 + R", {r3Alone(), sixPlusReverse()}};

TEST(RigHShifter, PersonasAndSetupsInTheCatalogue) {
    std::vector<std::string> names;
    for (const RigDeviceSpec& spec : personas()) names.push_back(spec.name);
    for (const RigDeviceSpec& spec : {hgpOverUsb(), sixPlusReverse()}) {
        EXPECT_NE(std::find(names.begin(), names.end(), spec.name), names.end()) << spec.name;
        EXPECT_EQ(spec.kind, DeviceKind::Shifter) << spec.name;
        EXPECT_NO_THROW(EmulatedRigDevice{spec}) << spec.name;
    }
    std::vector<std::string> setupNames;
    for (const RigSetup& setup : setups()) setupNames.push_back(setup.name);
    for (const RigSetup& setup : {kHgpSetup, kSixSetup}) {
        EXPECT_NE(std::find(setupNames.begin(), setupNames.end(), setup.name), setupNames.end()) << setup.name;
    }
    // The user's Rig file's numbers (2026-12-01).
    const RigDeviceSpec hgp = hgpOverUsb();
    EXPECT_EQ(hgp.id(), (DeviceId{0x346e, 0x001e}));
    EXPECT_EQ(hgp.control(ControlType::Button, "Reverse")->index, 4);
    for (std::size_t g = 0; g < kReverseGear; ++g) {
        EXPECT_EQ(hgp.control(ControlType::Button, kGearKinds[g])->index, 5 + static_cast<int>(g)) << kGearKinds[g];
    }
    EXPECT_EQ(sixPlusReverse().control(ControlType::Button, "Gear 7"), nullptr);
}

TEST(RigHShifter, ShiftToIsOneGearAtATime) {
    for (const RigDeviceSpec& spec : {hgpOverUsb(), r3ThroughBase()}) {
        SCOPED_TRACE(spec.name);
        EmulatedRigDevice shifter(spec);
        shiftTo(shifter, "Gear 1");
        shiftTo(shifter, "Gear 2");
        EXPECT_EQ(shifter.state().buttons.count(), 1);
        EXPECT_TRUE(shifter.state().buttons.test(spec.control(ControlType::Button, "Gear 2")->index));
        neutral(shifter);
        EXPECT_EQ(shifter.state().buttons.count(), 0);
    }
    EmulatedRigDevice six(sixPlusReverse());
    EXPECT_THROW(shiftTo(six, "Gear 7"), std::invalid_argument);
    // Neutral leaves the other controls as they are.
    EmulatedRigDevice base(r3ThroughBase());
    base.press("A");
    shiftTo(base, "Gear 3");
    neutral(base);
    EXPECT_EQ(base.state().buttons.count(), 1);
}

// Each gear lights exactly that gear on the target (by the target's names: "Gear R" on the Logitech ones, the TH8A's
// on the TMX); Gear 7 only on the TMX (logitechGears has none); neutral lights none.
TEST(RigHShifter, EachGearLightsOnlyThatGear) {
    for (const RigSetup& setup : {kSixSetup}) {   // the HGP over USB: TargetTest.EveryGearOnBothLevels
        for (const std::string_view target : kTargets) {
            SCOPED_TRACE(setup.name + " on " + std::string(target));
            TargetProbe probe(target);
            if (!hasGears(probe.profile())) continue;   // the RGT: NoGearsOnTheRgt
            std::vector<Shift> shifts;
            std::vector<std::size_t> gears;
            for (std::size_t g = 0; g < kGearCount; ++g) {
                if (setup.devices.back().control(ControlType::Button, kGearKinds[g]) == nullptr) continue;
                shifts.push_back(to(kGearKinds[g]));
                gears.push_back(g);
            }
            shifts.push_back(toNeutral());
            const std::vector<TargetReport> reports = runShifts(setup, target, shifts);
            for (std::size_t i = 0; i < gears.size(); ++i) {
                SCOPED_TRACE(std::string(kGearKinds[gears[i]]));
                probe.take(reports[i]);
                const int button = probe.profile().gearButton(gears[i]);
                if (button < 0) {
                    EXPECT_TRUE(gearsPressed(probe).empty());
                    EXPECT_NE(target, "tm_tmx");
                    continue;
                }
                const std::string name(probe.profile().buttonName(static_cast<std::size_t>(button)));
                EXPECT_EQ(gearsPressed(probe), std::vector<std::string>{name});
            }
            probe.take(reports.back());
            EXPECT_TRUE(gearsPressed(probe).empty()) << "neutral";
        }
    }
}

// The RGT has no H-pattern gears: shifting presses nothing, and the Mapping tab's notices are those of the base alone.
TEST(RigHShifter, NoGearsOnTheRgt) {
    const std::vector<std::string> baseOnly = notices(RigSetup{"R3", {r3Alone()}}, "tm_rgt");
    EXPECT_EQ(notices(kHgpSetup, "tm_rgt"), baseOnly);
    std::vector<Shift> shifts;
    for (const std::string_view gear : kGearKinds) shifts.push_back(to(gear));
    shifts.push_back(toNeutral());
    for (const TargetReport& report : runShifts(kHgpSetup, "tm_rgt", shifts)) EXPECT_EQ(report.buttons, 0U);
}

// A fast shift: Gear 1 to Gear 2 within one pass (shorter than passWorkNs), as one state and as the gate's release
// and press 1 us apart. No published report ever has two gears; the game ends on Gear 2.
TEST(RigHShifter, FastShiftNeverShowsTwoGears) {
    const std::vector<std::vector<TimedShift>> cases = {
        {{10 * kMs, to("Gear 1")}, {10 * kMs + 20 * kUs, to("Gear 2")}},
        {{10 * kMs, to("Gear 1")}, {20 * kMs, toNeutral()}, {20 * kMs + 1 * kUs, to("Gear 2")}},
    };
    for (const std::string_view target : kTargets) {
        TargetProbe probe(target);
        if (!hasGears(probe.profile())) continue;
        for (std::size_t c = 0; c < cases.size(); ++c) {
            SCOPED_TRACE(std::string(target) + ", case " + std::to_string(c));
            const std::vector<PushLoopRig::Published> published = runTimed(kHgpSetup, target, cases[c], 40 * kMs);
            ASSERT_FALSE(published.empty());
            for (const PushLoopRig::Published& p : published) {
                probe.take(p.report);
                EXPECT_LE(gearsPressed(probe).size(), 1U) << "at " << p.atNs;
            }
            probe.take(published.back().report);
            const std::string second(
                probe.profile().buttonName(static_cast<std::size_t>(probe.profile().gearButton(1))));
            EXPECT_EQ(gearsPressed(probe), std::vector<std::string>{second});
        }
    }
}

}  // namespace
}  // namespace wheelbri::emulators

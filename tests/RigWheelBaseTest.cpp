// SPDX-License-Identifier: GPL-3.0-or-later
// The wheel base personas (tests/emulators/rig/WheelBase.hpp), auto-mapped from their Rig, through the service's own
// loop (PushLoopRig) on every target, read back by the target probe: the steering 1:1 at the target's rotation, the
// core buttons, the D-pad (as buttons or a hat on the rig: always a hat to the game), the buttons that never map
// themselves, the gears and handbrake through the base, the game's force feedback on the wheel.
#include "emulators/Catalogue.hpp"
#include "emulators/PushEmulators.hpp"
#include "emulators/RigDevice.hpp"
#include "emulators/RigSetup.hpp"
#include "emulators/TargetProbe.hpp"
#include "emulators/rig/WheelBase.hpp"

#include "wheelbri/AutoMap.hpp"
#include "wheelbri/DeviceProfile.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace wheelbri::emulators {
namespace {

using Step = std::function<void(EmulatedRigDevice&)>;

// Runs `wheel` on `target` with `mapper`: each step changes the wheel at (i + 1) * 10 ms; the report the game had
// 5 ms after each step.
std::vector<TargetReport> runSteps(const RigDeviceSpec& spec, const std::string_view target,
                                   const MapperConfig& mapper, const std::vector<Step>& steps) {
    VirtualClock clock;
    EmulatedPushDevice push(spec.name, clock);
    EmulatedRigDevice wheel(spec);
    for (std::size_t i = 0; i < steps.size(); ++i) {
        steps[i](wheel);
        wheel.toPushDevice(push, (i + 1) * 10 * kMs);
    }
    PushLoopRig::Options options;
    options.targetProfile = std::string(target);
    options.mapper = mapper;
    PushLoopRig rig(clock, push, options);
    rig.run((steps.size() + 1) * 10 * kMs);
    std::vector<TargetReport> reports;
    for (std::size_t i = 0; i < steps.size(); ++i) {
        const PushLoopRig::Published* const published = rig.publishedAt((i + 1) * 10 * kMs + 5 * kMs);
        EXPECT_NE(published, nullptr) << "step " << i;
        reports.push_back(published != nullptr ? published->report : neutralReport());
    }
    return reports;
}

std::vector<TargetReport> runSteps(const RigDeviceSpec& spec, const std::string_view target,
                                   const std::vector<Step>& steps) {
    return runSteps(spec, target, autoMapped(RigSetup{spec.name, {spec}}, target), steps);
}

Step press(const std::string_view kind) {
    return [kind](EmulatedRigDevice& w) {
        w.rest();
        w.press(kind);
    };
}
Step rest() {
    return [](EmulatedRigDevice& w) { w.rest(); };
}

TEST(RigWheelBase, PersonasInTheCatalogue) {
    std::vector<std::string> names;
    for (const RigDeviceSpec& spec : personas()) names.push_back(spec.name);
    for (const RigDeviceSpec& spec : {r3Alone(), dpadAsButtons(), bareBase(), fullRim128()}) {
        EXPECT_NE(std::find(names.begin(), names.end(), spec.name), names.end()) << spec.name;
        EXPECT_EQ(spec.kind, DeviceKind::Wheel) << spec.name;
        EXPECT_NO_THROW(EmulatedRigDevice{spec}) << spec.name;
    }
    EXPECT_NO_THROW(EmulatedRigDevice{r3ThroughBase()});
    // The R3 as Windows reports it, with the user's Rig file's numbers.
    const RigDeviceSpec r3 = r3ThroughBase();
    EXPECT_EQ(r3.axes, 8);
    EXPECT_EQ(r3.buttons, 128);
    EXPECT_TRUE(r3.hat);
    EXPECT_EQ(r3.control(ControlType::Button, "D Up")->index, 4);
    EXPECT_EQ(r3.control(ControlType::Button, "Menu")->index, 37);
    EXPECT_EQ(r3.control(ControlType::Button, "Gear 7")->index, 119);
    EXPECT_EQ(r3.control(ControlType::Axis, "Handbrake")->index, 7);
}

// The steering goes through 1:1: with the base set to the target's rotation (DeviceIdentity::rotationDeg: 270 for
// the RGT, 900 for the others) and the mapping at it, full lock is the game's full lock and 90 degrees is 90 degrees.
TEST(RigWheelBase, SteeringAtTheTargetsRotation) {
    for (const std::string_view target : kTargets) {
        SCOPED_TRACE(std::string(target));
        const float rotation = targetSpec(target).identity.rotationDeg;
        for (RigDeviceSpec spec : {r3Alone(), dpadAsButtons(), bareBase(), fullRim128()}) {
            SCOPED_TRACE(spec.name);
            spec.rotationDeg = rotation;
            MapperConfig mapper = autoMapped(RigSetup{spec.name, {spec}}, target);
            mapper.steering.targetRotationDeg = rotation;
            const float half = rotation / 2.0F;
            const std::vector<TargetReport> reports = runSteps(
                spec, target, mapper,
                {[&](EmulatedRigDevice& w) { turnDeg(w, -half); }, [](EmulatedRigDevice& w) { turnDeg(w, 0.0F); },
                 [](EmulatedRigDevice& w) { turnDeg(w, 90.0F); }, [](EmulatedRigDevice& w) { turnDeg(w, -90.0F); },
                 [&](EmulatedRigDevice& w) { turnDeg(w, half); }});
            TargetProbe probe(target);
            const float expected[] = {0.0F, 0.5F, 0.5F + 45.0F / half, 0.5F - 45.0F / half, 1.0F};
            for (std::size_t i = 0; i < reports.size(); ++i) {
                probe.take(reports[i]);
                EXPECT_NEAR(probe.axis(ProbeAxis::Steering), expected[i], 0.001F) << "step " << i;
            }
        }
    }
}

// A sweep from full left to full right: what the game gets only moves right, and is halfway at half the time.
TEST(RigWheelBase, SweepReachesTheGameInOrder) {
    const RigDeviceSpec spec = r3Alone();
    VirtualClock clock;
    EmulatedPushDevice push(spec.name, clock);
    EmulatedRigDevice wheel(spec);
    sweep(wheel, push, -1.0F, 1.0F, 10 * kMs, 100 * kMs);
    PushLoopRig::Options options;
    options.mapper = autoMapped(RigSetup{spec.name, {spec}}, "g920");
    PushLoopRig rig(clock, push, options);
    rig.run(130 * kMs);
    TargetProbe probe("g920");
    float last = -1.0F;
    for (const PushLoopRig::Published& p : rig.published()) {
        if (p.atNs < 10 * kMs) continue;   // before the sweep: the wheel at rest, centred
        probe.take(p.report);
        EXPECT_GE(probe.axis(ProbeAxis::Steering), last - 0.0001F) << "at " << p.atNs;
        last = probe.axis(ProbeAxis::Steering);
    }
    probe.take(rig.publishedAt(60 * kMs + 500 * kUs)->report);
    EXPECT_NEAR(probe.axis(ProbeAxis::Steering), 0.5F, 0.02F);
    probe.take(rig.publishedAt(125 * kMs)->report);
    EXPECT_NEAR(probe.axis(ProbeAxis::Steering), 1.0F, 0.001F);
}

// Each core button (A, B, X, Y, the paddles) alone is the target's button by that name and nothing else; a target
// without one (coreName empty) gets nothing.
TEST(RigWheelBase, CoreButtonsOnEveryTarget) {
    for (const std::string_view target : kTargets) {
        SCOPED_TRACE(std::string(target));
        for (const RigDeviceSpec& spec : {fullRim128()}) {   // the R3: TargetTest.EveryCoreButtonOnBothLevels
            SCOPED_TRACE(spec.name);
            std::vector<Step> steps;
            for (const std::string_view kind : kCoreButtonKinds) steps.push_back(press(kind));
            const std::vector<TargetReport> reports = runSteps(spec, target, steps);
            TargetProbe probe(target);
            for (std::size_t i = 0; i < kCoreButtonCount; ++i) {
                SCOPED_TRACE(std::string(kCoreButtonKinds[i]));
                probe.take(reports[i]);
                const std::string_view name = probe.coreName(static_cast<CoreButton>(i));
                if (name.empty()) {
                    EXPECT_EQ(reports[i].buttons, 0U);
                    continue;
                }
                EXPECT_TRUE(probe.pressed(name));
                EXPECT_EQ(reports[i].buttons, 1U << *probe.buttonIndex(name)) << "only " << name;
                EXPECT_EQ(probe.hat(), kHatCentered);
            }
        }
    }
}

// The D-pad is a hat to the game on every target, whether the rig has it as four buttons (the R3, the D-pad rim) or
// as a hat (the full rim); two at once are the diagonal. No target button goes with it.
TEST(RigWheelBase, DpadIsAHatOnEveryTarget) {
    const auto both = [](const std::string_view a, const std::string_view b) {
        return [a, b](EmulatedRigDevice& w) {
            w.rest();
            w.press(a);
            w.press(b);
        };
    };
    for (const std::string_view target : kTargets) {
        SCOPED_TRACE(std::string(target));
        for (const RigDeviceSpec& spec : {dpadAsButtons()}) {   // the R3: TargetTest.HatOnBothLevels
            SCOPED_TRACE(spec.name);
            const std::vector<TargetReport> reports =
                runSteps(spec, target,
                         {press("D Up"), press("D Right"), press("D Down"), press("D Left"), both("D Up", "D Right"),
                          rest()});
            const std::int8_t expected[] = {0, 2, 4, 6, 1, kHatCentered};
            for (std::size_t i = 0; i < reports.size(); ++i) {
                EXPECT_EQ(reports[i].hat, expected[i]) << "step " << i;
                EXPECT_EQ(reports[i].buttons, 0U) << "step " << i;
            }
        }
        const std::vector<TargetReport> reports = runSteps(
            fullRim128(), target,
            {[](EmulatedRigDevice& w) { w.hat(0); }, [](EmulatedRigDevice& w) { w.hat(3); },
             [](EmulatedRigDevice& w) { w.hat(6); }, rest()});
        const std::int8_t expected[] = {0, 3, 6, kHatCentered};
        for (std::size_t i = 0; i < reports.size(); ++i) {
            EXPECT_EQ(reports[i].hat, expected[i]) << "full rim, step " << i;
            EXPECT_EQ(reports[i].buttons, 0U) << "full rim, step " << i;
        }
    }
}

// Menu, View, RSB, LSB, Xbox and plain buttons never map themselves (AutoMap.hpp): pressed, the game gets nothing.
// Mapped by the test to the target's button of that name (where it has one), they reach it; button 127 too.
TEST(RigWheelBase, OtherButtonsOnlyWhenMapped) {
    constexpr std::string_view kKinds[] = {"Menu", "View", "RSB", "LSB", "Xbox"};
    const RigDeviceSpec rim = fullRim128();
    const int last = static_cast<int>(MapperConfig::kMaxSourceButtons) - 1;
    for (const std::string_view target : kTargets) {
        SCOPED_TRACE(std::string(target));
        std::vector<Step> steps;
        for (const std::string_view kind : kKinds) steps.push_back(press(kind));
        steps.push_back([last](EmulatedRigDevice& w) {
            w.rest();
            w.pressIndex(last);
        });
        for (const TargetReport& report : runSteps(rim, target, steps)) {
            EXPECT_EQ(report.buttons, 0U);
            EXPECT_EQ(report.hat, kHatCentered);
        }
        // The R3's Menu and its plain buttons the same.
        const RigDeviceSpec r3 = r3Alone();
        std::vector<Step> r3Steps;
        for (const RigControlSpec& c : r3.controls) {
            if (c.type == ControlType::Button && (c.kind == "Menu" || c.kind == kButtonMark)) {
                const int index = c.index;
                r3Steps.push_back([index](EmulatedRigDevice& w) {
                    w.rest();
                    w.pressIndex(index);
                });
            }
        }
        EXPECT_EQ(r3Steps.size(), 14U);
        for (const TargetReport& report : runSteps(r3, target, r3Steps)) EXPECT_EQ(report.buttons, 0U);

        // Mapped: each kind to the target's button of the same name; button 127 to the first of them.
        TargetProbe probe(target);
        MapperConfig mapper = autoMapped(RigSetup{rim.name, {rim}}, target);
        std::vector<std::string_view> mapped;
        for (const std::string_view kind : kKinds) {
            const std::optional<std::size_t> to = probe.buttonIndex(kind);
            if (!to) continue;
            mapper.buttonMap[*to] = rim.control(ControlType::Button, kind)->index;
            mapped.push_back(kind);
        }
        if (mapped.empty()) continue;   // the G25, G27, RGT name none of them
        std::vector<Step> mappedSteps;
        for (const std::string_view kind : mapped) mappedSteps.push_back(press(kind));
        const std::vector<TargetReport> reports = runSteps(rim, target, mapper, mappedSteps);
        for (std::size_t i = 0; i < mapped.size(); ++i) {
            probe.take(reports[i]);
            EXPECT_TRUE(probe.pressed(mapped[i])) << mapped[i];
            EXPECT_EQ(reports[i].buttons, 1U << *probe.buttonIndex(mapped[i])) << "only " << mapped[i];
        }
        mapper.buttonMap[*probe.buttonIndex(mapped[0])] = last;
        const std::vector<TargetReport> lastReport = runSteps(rim, target, mapper, {[last](EmulatedRigDevice& w) {
                                                                  w.rest();
                                                                  w.pressIndex(last);
                                                              }});
        probe.take(lastReport[0]);
        EXPECT_TRUE(probe.pressed(mapped[0])) << "button 127";
    }
}

// The HGP's gears through the base reach the target's gear buttons (gearButton): Gear 7 only where the target has
// one; a target without that gear, or without a shifter (the RGT), gets nothing.
TEST(RigWheelBase, GearsThroughTheBase) {
    for (const std::string_view target : kTargets) {
        SCOPED_TRACE(std::string(target));
        std::vector<Step> steps;
        for (const std::string_view kind : kGearKinds) steps.push_back(press(kind));
        const std::vector<TargetReport> reports = runSteps(r3ThroughBase(), target, steps);
        TargetProbe probe(target);
        for (std::size_t i = 0; i < kGearCount; ++i) {
            SCOPED_TRACE(std::string(kGearKinds[i]));
            probe.take(reports[i]);
            const int button = probe.profile().gearButton(i);
            if (button < 0) {
                EXPECT_EQ(reports[i].buttons, 0U);
                continue;
            }
            const std::string_view name = probe.profile().buttonName(static_cast<std::size_t>(button));
            EXPECT_TRUE(probe.pressed(name)) << name;
        }
    }
}

// The handbrake through the base reaches the game only on a target with one (the TMX's TSS, hasHandbrake); on the
// others the game's report does not change.
TEST(RigWheelBase, HandbrakeThroughTheBaseOnlyOnTheTmx) {
    for (const std::string_view target : kTargets) {
        SCOPED_TRACE(std::string(target));
        const std::vector<TargetReport> reports =
            runSteps(r3ThroughBase(), target, {rest(), [](EmulatedRigDevice& w) { w.move("Handbrake", 1.0F); }});
        TargetProbe probe(target);
        if (!hasHandbrake(probe.profile())) {
            EXPECT_EQ(target == "tm_tmx", false);
            EXPECT_EQ(reports[0], reports[1]);
            continue;
        }
        EXPECT_EQ(target, "tm_tmx");
        probe.take(reports[0]);
        EXPECT_NEAR(probe.axis(ProbeAxis::Handbrake), 0.0F, 0.001F);
        probe.take(reports[1]);
        EXPECT_NEAR(probe.axis(ProbeAxis::Handbrake), 1.0F, 0.001F);
    }
}

// The game's constant force reaches the base's force feedback (target-agnostic: one target), within the safety
// limiter's slew (50/s: 0.5 in 10 ms), and stops when the game stops it.
TEST(RigWheelBase, GameForceReachesTheWheel) {
    const RigDeviceSpec spec = r3Alone();
    VirtualClock clock;
    EmulatedPushDevice push(spec.name, clock);
    EmulatedSocket socket;
    // The game sends its slot's state every 10 ms (in time order): playing 0.5 from 10 ms, stopped from 200 ms.
    socket.arrive(0);
    for (std::uint64_t t = 10 * kMs; t < 300 * kMs; t += 10 * kMs) {
        if (t < 200 * kMs) socket.constantForce(t, 0.5F);
        else socket.constantForce(t, 0.0F, false);
    }
    PushLoopRig::Options options;
    options.mapper = autoMapped(RigSetup{spec.name, {spec}}, "g920");
    PushLoopRig rig(clock, push, options);
    rig.addGameFfb(socket);
    rig.run(300 * kMs);
    EXPECT_NEAR(rig.ffbSink().levelAt(150 * kMs), 0.5F, 0.001F);
    EXPECT_TRUE(rig.ffbSink().stoppedAfter(200 * kMs).has_value());
    EXPECT_EQ(rig.ffbSink().levelAt(300 * kMs), 0.0F);
}

}  // namespace
}  // namespace wheelbri::emulators

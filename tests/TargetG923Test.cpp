// SPDX-License-Identifier: GPL-3.0-or-later
// The G923's extras beyond the shared target checks (TargetTest.cpp walks its entry, emulators/targets/G923.cpp: every
// button with Plus, Minus and the dial as HID buttons 20-24, axes, hat, gears, combined pedals, rotation): its dial
// turned quickly, and the state the service sends its TrueForce interface (kTrueForceStatePort, TrueForce.hpp). That
// is sent from inside the service's loop (runLoop adds it to TeePublisher's others; Pipeline::tick publishes), so
// PushLoopRig records it as runLoop would send it.
#include "emulators/Catalogue.hpp"
#include "emulators/TargetWalk.hpp"
#include "emulators/rig/ButtonBox.hpp"
#include "emulators/rig/WheelBase.hpp"

#include "TrueForceStatus.hpp"

#include "wheelbri/StatePacket.hpp"
#include "wheelbri/TrueForce.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace wheelbri::emulators {
namespace {

constexpr std::size_t kBase = 0;   // walkRig's devices
constexpr std::size_t kBox = 2;

int boxButtonFor(const std::vector<BoxButton>& mapped, const std::string_view name) {
    for (const BoxButton& b : mapped) {
        if (b.name == name) return b.boxButton;
    }
    ADD_FAILURE() << name << " not mapped";
    return 0;
}

// How often `name` went from released to pressed across `states`, on the probe and on the wheel's HID report (by its
// game number).
struct Edges {
    int report = 0;
    int hid = 0;
};
Edges risingEdges(const std::vector<PushLoopRig::Published>& states, TargetProbe& probe, const std::string_view name) {
    Edges edges;
    bool wasReport = false;
    bool wasHid = false;
    const auto usage = static_cast<std::uint16_t>(probe.gameNumber(name));
    for (const PushLoopRig::Published& p : states) {
        probe.take(p.report);
        const bool isReport = probe.pressed(name);
        const std::vector<std::uint16_t> held = hidButtons(probe.hidFields(), probe.hid().view());
        const bool isHid = std::find(held.begin(), held.end(), usage) != held.end();
        edges.report += isReport && !wasReport ? 1 : 0;
        edges.hid += isHid && !wasHid ? 1 : 0;
        wasReport = isReport;
        wasHid = isHid;
    }
    return edges;
}

// The rig's wheel turned through these, one step each (raw, -1..1).
std::vector<Step> turns(const std::vector<float>& fractions) {
    std::vector<Step> steps;
    for (const float f : fractions) {
        steps.push_back([f](std::vector<EmulatedRigDevice>& d) { turn(d[kBase], f); });
    }
    return steps;
}

// Dial Right clicked five times quickly (4 ms down, 4 ms up, as a fast spin of the dial): each click shows once, on the
// report and on HID button 22; Dial Left never. The order of 20-24 is unverified on a real G923
// (docs/target-g923.md): this checks WheelBri's spec.
TEST(TargetG923, DialTurnedEachClickShowsOnce) {
    const RigSetup rig = walkRig();
    MapperConfig mapper = autoMapped(rig, "g923");
    TargetProbe probe("g923");
    const std::vector<BoxButton> mapped = mapEveryTargetButton(mapper, probe.profile(), rig.devices[kBox]);
    const int dial = boxButtonFor(mapped, "Dial Right");
    std::vector<Step> steps;
    for (int i = 0; i < 5; ++i) {
        steps.push_back([dial](std::vector<EmulatedRigDevice>& d) { d[kBox].pressIndex(dial); });
        steps.push_back([](std::vector<EmulatedRigDevice>& d) { d[kBox].rest(); });
    }
    const WalkRun run = walkAll(rig, "g923", mapper, {}, steps, 4 * kMs);
    const Edges right = risingEdges(run.published, probe, "Dial Right");
    EXPECT_EQ(right.report, 5);
    EXPECT_EQ(right.hid, 5);
    const Edges left = risingEdges(run.published, probe, "Dial Left");
    EXPECT_EQ(left.report, 0);
    EXPECT_EQ(left.hid, 0);
}

// TrueForce on: every state the game gets goes to the TrueForce interface too, at the same time, with the steering as
// the wheel moves and the mapping's rotation (the driver's TrueForceDevice::steering reads those two).
TEST(TargetG923, TrueForceStateFollowsTheSteering) {
    const RigSetup rig = walkRig();
    MapperConfig mapper = autoMapped(rig, "g923");
    mapper.steering.targetRotationDeg = 540.0F;
    TargetOptions options;
    options.trueForce = true;
    const WalkRun run = walkAll(rig, "g923", mapper, options, turns({-1.0F, -0.5F, 0.0F, 0.5F, 1.0F}));
    ASSERT_FALSE(run.published.empty());
    ASSERT_EQ(run.trueForce.size(), run.published.size());
    for (std::size_t i = 0; i < run.published.size(); ++i) {
        SCOPED_TRACE("state " + std::to_string(i));
        EXPECT_EQ(run.trueForce[i].atNs, run.published[i].atNs);
        EXPECT_EQ(run.trueForce[i].report.steering, run.published[i].report.steering);
        EXPECT_EQ(run.trueForce[i].rotationDeg, 540);
    }
    // The wheel turned left to right (steps 10 ms apart): what the interface had 5 ms after each went up with it.
    std::vector<std::int32_t> atSteps;
    for (std::size_t step = 0; step < 5; ++step) {
        const std::uint64_t at = (step + 1) * 10 * kMs + 5 * kMs;
        const PushLoopRig::Published* last = nullptr;
        for (const PushLoopRig::Published& p : run.trueForce) {
            if (p.atNs <= at) last = &p;
        }
        ASSERT_NE(last, nullptr) << "step " << step;
        atSteps.push_back(last->report.steering);
    }
    for (std::size_t i = 1; i < atSteps.size(); ++i) EXPECT_GT(atSteps[i], atSteps[i - 1]) << "step " << i;
}

// TrueForce on, rotation 540: the rig's wheel turned to known angles, each state the interface got read as the
// driver reads it (decodeStatePacket, then TrueForceDevice::steering in a session), and its status as Logitech's DLL
// reads it: the same angle (+ = left).
TEST(TargetG923, TrueForceStatusShowsTheWheelsAngle) {
    // The R3's own software set to the same rotation, as the app tells the user: the axis goes through 1:1, end stop
    // to full lock (MapperConfig::targetRotationDeg).
    RigSetup rig = walkRig();
    rig.devices[kBase].rotationDeg = 540.0F;
    MapperConfig mapper = autoMapped(rig, "g923");
    mapper.steering.targetRotationDeg = 540.0F;
    TargetOptions options;
    options.trueForce = true;
    const std::vector<float> degrees = {-270.0F, -90.0F, 0.0F, 90.0F, 270.0F};
    std::vector<Step> steps;
    for (const float deg : degrees) {
        steps.push_back([deg](std::vector<EmulatedRigDevice>& d) { turnDeg(d[kBase], deg); });
    }
    const WalkRun run = walkAll(rig, "g923", mapper, options, steps);
    TrueForceDevice device([](LogLevel, const std::string&) {});
    std::vector<std::uint8_t> start{kTrueForceReportId, 0, 0, 0, 0x03, 0x01};   // the SDK starts a session
    start.resize(kTrueForceReportSize, 0);
    (void)device.output(start, 0);
    ASSERT_TRUE(device.running());
    for (std::size_t step = 0; step < degrees.size(); ++step) {
        SCOPED_TRACE("at " + std::to_string(degrees[step]) + " degrees");
        const std::uint64_t at = (step + 1) * 10 * kMs + 5 * kMs;
        const PushLoopRig::Published* last = nullptr;
        for (const PushLoopRig::Published& p : run.trueForce) {
            if (p.atNs <= at) last = &p;
        }
        ASSERT_NE(last, nullptr);
        const auto wire = encode(StatePacket{0, last->rotationDeg, last->report});
        const std::optional<StatePacket> packet = decodeStatePacket(wire);
        ASSERT_TRUE(packet.has_value());
        const std::optional<TrueForceDevice::Report> status =
            device.steering(packet->report.steering, packet->rotationDeg, static_cast<std::int64_t>(at / kUs));
        ASSERT_TRUE(status.has_value());
        EXPECT_NEAR(angleDegrees(*status), -degrees[step], 0.1);
    }
}

// TrueForce off on the G923, or on for a target without the interface (the G920): nothing goes there.
TEST(TargetG923, NoTrueForceStateWhenOffOrNotAG923) {
    const RigSetup rig = walkRig();
    const WalkRun off = walkAll(rig, "g923", autoMapped(rig, "g923"), {}, turns({-1.0F, 1.0F}));
    EXPECT_FALSE(off.published.empty());
    EXPECT_TRUE(off.trueForce.empty());
    TargetOptions on;
    on.trueForce = true;
    const WalkRun g920 = walkAll(rig, "g920", autoMapped(rig, "g920"), on, turns({-1.0F, 1.0F}));
    EXPECT_FALSE(g920.published.empty());
    EXPECT_TRUE(g920.trueForce.empty());
}

}  // namespace
}  // namespace wheelbri::emulators

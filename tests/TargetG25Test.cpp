// SPDX-License-Identifier: GPL-3.0-or-later
// The G25's extras beyond the shared target checks (TargetTest.cpp walks its entry, emulators/targets/G25.cpp, in both
// button orders). Covered elsewhere, not repeated here: each order's own mapping file (ConfigPickerNames.ButtonOrders,
// ConfigPickerFiles.EachButtonOrderHasItsOwnMapping, TheFirstNativeCopiesTheDriverMapping); the centring spring
// (CentringSpringTest; through the loop, PushLoopTest's spring scenarios); a sequential shifter on Gear 1 / Gear 2 at
// the report (RigSequentialShifterTest).
#include "emulators/Catalogue.hpp"
#include "emulators/TargetProbe.hpp"
#include "emulators/TargetWalk.hpp"
#include "emulators/rig/Pedals.hpp"
#include "emulators/rig/SequentialShifter.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace wheelbri::emulators {
namespace {

constexpr std::size_t kShifter = 1;   // the setup's sequential shifter

Step press(const std::string_view kind) {
    return [kind](std::vector<EmulatedRigDevice>& d) {
        d[kShifter].rest();
        d[kShifter].press(kind);
    };
}

Step release() {
    return [](std::vector<EmulatedRigDevice>& d) { d[kShifter].rest(); };
}

// What a game reads from a G25 whose shifter is in sequential mode: up presses joy.cpl's 9 (Gear 1), down its 10
// (Gear 2), as a G25 owner reports (docs/plans/g25-sequential-mode.md). The rig's sequential shifter mapped so by hand
// gives the same on the wheel's HID report.
TEST(TargetG25, ASequentialShifterOnGear1AndGear2IsJoyCpl9And10) {
    const RigSetup rig{"R3 + pedals, sequential over USB", {mozaPedalsThroughBase(), sequentialOverUsb()}};
    MapperConfig mapper = autoMapped(rig, "g25");
    mapRigButton(mapper, rig, "Shift up", "g25", "Gear 1");
    mapRigButton(mapper, rig, "Shift down", "g25", "Gear 2");
    const WalkRun run =
        walkAll(rig, "g25", mapper, {}, {press("Shift up"), release(), press("Shift down"), release()}, 50 * kMs);
    TargetProbe probe("g25");
    const std::vector<std::vector<std::uint16_t>> want = {{9}, {}, {10}, {}};
    for (std::size_t i = 0; i < want.size(); ++i) {
        SCOPED_TRACE("step " + std::to_string(i));
        const std::uint64_t at = (i + 1) * 50 * kMs + 25 * kMs;
        const PushLoopRig::Published* got = nullptr;   // the last state at or before `at`
        for (const PushLoopRig::Published& p : run.published) {
            if (p.atNs <= at) got = &p;
        }
        ASSERT_NE(got, nullptr);
        probe.take(got->report);
        EXPECT_EQ(hidButtons(probe.hidFields(), probe.hid().view()), want[i]);
    }
}

// The last state the game had at or before `at`, on the wheel's HID report.
std::vector<std::uint16_t> hidAt(const WalkRun& run, TargetProbe& probe, const std::uint64_t at) {
    const PushLoopRig::Published* got = nullptr;
    for (const PushLoopRig::Published& p : run.published) {
        if (p.atNs <= at) got = &p;
    }
    if (got == nullptr) return {99};   // nothing published: never what a test wants
    probe.take(got->report);
    return hidButtons(probe.hidFields(), probe.hid().view());
}

// The sequential mode (docs/plans/g25-sequential-mode.md), as the user sets it up: the rig's Shift up and Shift down
// take the G25's own Shift up and Shift down from the Rig (auto-mapped), the mode set to Sequential. Up gives the
// game Gear 1 and down Gear 2: 9 and 10 with Logitech's order, HID usages 13 and 14 (Native 12, 13) with Native; over
// USB and through the base. Nothing else reaches the game, Shift up and Shift down themselves never.
TEST(TargetG25, SequentialModeGivesGear1AndGear2FromShiftUpAndDown) {
    const RigSetup usb{"R3 + pedals, sequential over USB", {mozaPedalsThroughBase(), sequentialOverUsb()}};
    const RigSetup base{"sequential through the base", {sequentialThroughBase()}};
    for (const RigSetup* rig : {&usb, &base}) {
        for (const ButtonOrder order : {ButtonOrder::Driver, ButtonOrder::Native}) {
            SCOPED_TRACE(rig->name + (order == ButtonOrder::Native ? " native" : " logitech"));
            TargetOptions options;
            options.buttonOrder = order;
            options.g25Sequential = true;
            const std::size_t shifter = rig == &usb ? kShifter : 0;
            const auto pressOn = [shifter](const std::string_view kind) -> Step {
                return [shifter, kind](std::vector<EmulatedRigDevice>& d) {
                    d[shifter].rest();
                    d[shifter].press(kind);
                };
            };
            const Step rest = [shifter](std::vector<EmulatedRigDevice>& d) { d[shifter].rest(); };
            const WalkRun run = walkAll(*rig, "g25", autoMapped(*rig, "g25"), options,
                                        {pressOn("Shift up"), rest, pressOn("Shift down"), rest}, 50 * kMs);
            TargetProbe probe("g25", options);
            const std::uint16_t up = order == ButtonOrder::Native ? 13 : 9;
            const std::uint16_t down = order == ButtonOrder::Native ? 14 : 10;
            const std::vector<std::vector<std::uint16_t>> want = {{up}, {}, {down}, {}};
            for (std::size_t i = 0; i < want.size(); ++i) {
                SCOPED_TRACE("step " + std::to_string(i));
                EXPECT_EQ(hidAt(run, probe, (i + 1) * 50 * kMs + 25 * kMs), want[i]);
            }
        }
    }
}

// H-pattern (the default): the same presses give the game nothing.
TEST(TargetG25, HPatternModeIgnoresShiftUpAndDown) {
    const RigSetup rig{"R3 + pedals, sequential over USB", {mozaPedalsThroughBase(), sequentialOverUsb()}};
    const WalkRun run = walkAll(rig, "g25", autoMapped(rig, "g25"), {}, {press("Shift up"), press("Shift down")},
                                50 * kMs);
    TargetProbe probe("g25");
    EXPECT_EQ(hidAt(run, probe, 75 * kMs), std::vector<std::uint16_t>{});
    EXPECT_EQ(hidAt(run, probe, 125 * kMs), std::vector<std::uint16_t>{});
}

}  // namespace
}  // namespace wheelbri::emulators

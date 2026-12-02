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

}  // namespace
}  // namespace wheelbri::emulators

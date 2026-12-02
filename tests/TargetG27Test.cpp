// SPDX-License-Identifier: GPL-3.0-or-later
// The G27's extras beyond the shared target checks (TargetTest.cpp walks its entry, emulators/targets/G27.cpp, in both
// button orders, one button at a time). The real G27 has no sequential mode, so nothing like TargetG25's 9 / 10.
// Neither order is checked on a real G27 (docs/target-g27.md): these check WheelBri's spec.
#include "emulators/Catalogue.hpp"
#include "emulators/TargetProbe.hpp"
#include "emulators/TargetWalk.hpp"
#include "emulators/rig/ButtonBox.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace wheelbri::emulators {
namespace {

constexpr std::size_t kBox = 2;   // walkRig's button box

// The six wheel buttons pressed together: six bits on the wheel's HID report, none lost or merged. Logitech order:
// joy.cpl 7, 8 (top), 20, 21 (middle), 22, 23 (bottom), right before left, as Logitech's Profiler lays out the G27.
// Native: the wheel's own places 6, 7, 18, 20, 19, 21, so usages (joy.cpl) one more.
TEST(TargetG27, TheSixWheelButtonsTogetherAreSixBits) {
    const std::vector<std::string_view> wheel = {"R Wheel 1", "L Wheel 1", "R Wheel 2",
                                                 "L Wheel 2", "R Wheel 3", "L Wheel 3"};
    const struct {
        ButtonOrder order;
        std::vector<std::uint16_t> usages;
    } cases[] = {{ButtonOrder::Driver, {7, 8, 20, 21, 22, 23}}, {ButtonOrder::Native, {7, 8, 19, 20, 21, 22}}};
    for (const auto& c : cases) {
        SCOPED_TRACE(c.order == ButtonOrder::Native ? "native" : "driver");
        const RigSetup rig = walkRig();
        MapperConfig mapper = autoMapped(rig, "g27");
        TargetOptions options;
        options.buttonOrder = c.order;
        TargetProbe probe("g27", options);
        std::vector<int> box;
        for (const BoxButton& b : mapEveryTargetButton(mapper, probe.profile(), rig.devices[kBox])) {
            if (std::find(wheel.begin(), wheel.end(), b.name) != wheel.end()) box.push_back(b.boxButton);
        }
        ASSERT_EQ(box.size(), wheel.size());
        const std::vector<Step> steps = {
            [box](std::vector<EmulatedRigDevice>& d) {
                d[kBox].rest();
                for (const int b : box) d[kBox].pressIndex(b);
            },
            [](std::vector<EmulatedRigDevice>& d) { d[kBox].rest(); },
        };
        const std::vector<PushLoopRig::Published> got = walk(rig, "g27", mapper, options, steps);
        probe.take(got[0].report);
        for (const std::string_view name : wheel) EXPECT_TRUE(probe.pressed(name)) << name;
        std::vector<std::uint16_t> pressed = hidButtons(probe.hidFields(), probe.hid().view());
        std::sort(pressed.begin(), pressed.end());
        EXPECT_EQ(pressed, c.usages);
        probe.take(got[1].report);
        EXPECT_TRUE(hidButtons(probe.hidFields(), probe.hid().view()).empty());
    }
}

}  // namespace
}  // namespace wheelbri::emulators

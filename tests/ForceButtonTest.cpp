// SPDX-License-Identifier: GPL-3.0-or-later
#include "wheelbri/ForceButton.hpp"

#include <gtest/gtest.h>

namespace wheelbri {
namespace {

constexpr std::uint32_t kForce = 1U << 12;

TEST(ForceButton, EachPressSwitchesTheSpringOffThenOn) {
    ForceButton force(12, 40.0F);
    EXPECT_TRUE(force.on());   // on at Start
    EXPECT_FALSE(force.update(0).has_value());
    EXPECT_EQ(force.update(kForce), 0.0F);
    EXPECT_FALSE(force.on());
    EXPECT_FALSE(force.update(kForce).has_value());   // held: one press
    EXPECT_FALSE(force.update(1U).has_value());       // another button
    EXPECT_EQ(force.update(kForce | 1U), 40.0F);
    EXPECT_TRUE(force.on());
}

TEST(ForceButton, NothingToSwitchWithoutAStrength) {
    ForceButton force(12, 0.0F);
    EXPECT_FALSE(force.on());
    EXPECT_FALSE(force.update(kForce).has_value());
    EXPECT_FALSE(force.update(0).has_value());
    EXPECT_FALSE(force.update(kForce).has_value());
}

// Switched off by the last session ([tm_rgt] force = off): off from the start, the first press on again; switched from
// the file while running: the spring's strength now. switchedOn is the button's, whatever the strength.
TEST(ForceButton, StartsAsTheLastSessionLeftIt) {
    ForceButton force(12, 40.0F, false);
    EXPECT_FALSE(force.on());
    EXPECT_FALSE(force.switchedOn());
    EXPECT_EQ(force.update(kForce), 40.0F);
    EXPECT_TRUE(force.switchedOn());
    EXPECT_EQ(force.setSwitchedOn(false), 0.0F);
    EXPECT_EQ(force.setSwitchedOn(true), 40.0F);
    ForceButton none(12, 0.0F, false);
    EXPECT_FALSE(none.switchedOn());   // kept as it was, nothing to switch
    EXPECT_FALSE(none.update(0).has_value());
    EXPECT_FALSE(none.update(kForce).has_value());
    EXPECT_FALSE(none.switchedOn());
}

TEST(ForceButton, AButtonPastTheMaskNeverPresses) {
    ForceButton force(40, 50.0F);
    EXPECT_FALSE(force.update(0xFFFFFFFFU).has_value());
}

}  // namespace
}  // namespace wheelbri

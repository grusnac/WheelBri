// SPDX-License-Identifier: GPL-3.0-or-later
#include "wheelbri/DeviceProfile.hpp"

#include <gtest/gtest.h>

#include <string_view>

#include <algorithm>
#include <limits>
#include <vector>

namespace wheelbri {
namespace {

TEST(DeviceProfile, SteeringSpansTheFullRange) {
    const DeviceProfile profile(g920Spec());
    WheelState state;
    state.steering = -1.0F;
    EXPECT_EQ(profile.encode(state).steering, 0);
    state.steering = 1.0F;
    EXPECT_EQ(profile.encode(state).steering, 65535);
    state.steering = 0.0F;
    EXPECT_EQ(profile.encode(state).steering, 32768);
}

TEST(DeviceProfile, PedalsReleasedAtMaxAreInverted) {
    const DeviceProfile profile(g920Spec());
    WheelState state;
    state.throttle = 0.0F;
    state.brake = 1.0F;
    const TargetReport report = profile.encode(state);
    EXPECT_EQ(report.throttle, 65535);
    EXPECT_EQ(report.brake, 0);
}

TEST(DeviceProfile, OutOfRangeValuesAreClamped) {
    DeviceProfileSpec spec = g920Spec();
    spec.pedalsReleasedAtMax = false;
    const DeviceProfile profile(spec);
    WheelState state;
    state.steering = 3.0F;
    state.clutch = -2.0F;
    const TargetReport report = profile.encode(state);
    EXPECT_EQ(report.steering, 65535);
    EXPECT_EQ(report.clutch, 0);
}

TEST(DeviceProfile, ButtonsAndHatPassThrough) {
    const DeviceProfile profile(g920Spec());
    WheelState state;
    state.buttons = 0xA5;
    state.hat = 6;
    const TargetReport report = profile.encode(state);
    EXPECT_EQ(report.buttons, 0xA5U);
    EXPECT_EQ(report.hat, 6);
}

TEST(DeviceIdentity, DirectInputProductGuidForG920) {
    const DeviceProfile profile(g920Spec());
    EXPECT_EQ(toString(profile.identity().directInputProductGuid()), "{C262046D-0000-0000-0000-504944564944}");
    EXPECT_EQ(profile.identity().shortName, "G920");
}

TEST(DeviceProfile, G920ButtonNames) {
    const DeviceProfile profile(g920Spec());
    EXPECT_EQ(profile.buttonName(0), "A");
    EXPECT_EQ(profile.buttonName(10), "Xbox");         // joy.cpl 11
    EXPECT_EQ(profile.buttonName(11), "Gear R");       // joy.cpl 12, as DiRT Rally 2.0's G920 preset reads it
    EXPECT_EQ(profile.gearButton(kReverseGear), 11);
    EXPECT_EQ(profile.buttonName(12), "Gear 1");       // joy.cpl 13
    EXPECT_EQ(profile.buttonName(17), "Gear 6");
    EXPECT_TRUE(profile.buttonName(18).empty());       // joy.cpl 19: there, but nothing presses it
    EXPECT_TRUE(profile.buttonName(19).empty());
    EXPECT_EQ(profile.buttonCount(), kG920Buttons);
    EXPECT_EQ(kG920Buttons, 19U);
}

TEST(DeviceProfile, OnlyTheG920sOwnButtonsReachTheGame) {
    const DeviceProfile profile(g920Spec());
    WheelState state;
    state.buttons = 0xFFFFFFFFU;
    const std::uint32_t buttons = profile.encode(state).buttons;
    EXPECT_EQ(buttons, 0x3FFFFU);            // 0-10 (10: Xbox), Gear R 11 and Gear 1-6 12-17
    EXPECT_EQ(buttons >> 18, 0U);            // not the unused 19th, nothing above it
}

TEST(DeviceProfile, ValuesThatAreNotNumbersReadAsNeutral) {
    const DeviceProfile profile(g920Spec());
    WheelState state;
    state.steering = std::numeric_limits<float>::quiet_NaN();
    state.throttle = std::numeric_limits<float>::infinity();
    state.brake = std::numeric_limits<float>::quiet_NaN();
    state.clutch = std::numeric_limits<float>::quiet_NaN();
    const TargetReport report = profile.encode(state);
    EXPECT_EQ(report.steering, 32768);   // centred, not full left lock
    EXPECT_EQ(report.throttle, 65535);   // released (the G920 reports released at the top)
    EXPECT_EQ(report.brake, 65535);
    EXPECT_EQ(report.clutch, 65535);
}

TEST(DeviceProfile, FactoryKnowsBuiltInProfiles) {
    const auto g920 = makeProfile("g920");
    ASSERT_NE(g920, nullptr);
    EXPECT_EQ(g920->identity().productId, 0xC262);
    const auto g25 = makeProfile("g25");
    ASSERT_NE(g25, nullptr);
    EXPECT_EQ(g25->identity().productId, 0xC299);
    EXPECT_EQ(makeProfile("g29"), nullptr);   // the G920 and the G25 are the targets
    EXPECT_EQ(makeProfile("t300"), nullptr);
}

// decode is encode's inverse on every target (to one unit of its range), whichever end its pedals rest at.
TEST(DeviceProfile, DecodeReadsBackWhatEncodeWrote) {
    for (const char* name : {"g920", "g923", "g25", "g27", "tm_rgt", "tm_tmx"}) {
        SCOPED_TRACE(name);
        const auto profile = makeProfile(name);
        ASSERT_NE(profile, nullptr);
        for (const float v : {0.0F, 0.2F, 0.5F, 0.73F, 1.0F}) {
            WheelState state;
            state.steering = v * 2.0F - 1.0F;
            state.throttle = v;
            state.brake = 1.0F - v;
            state.clutch = v;
            state.leftLever = v;
            state.rightLever = 1.0F - v;
            state.handbrake = v;
            state.buttons = 0x5U;
            state.hat = 2;
            const TargetReport report = profile->encode(state);
            const WheelState back = profile->decode(report);
            constexpr float kUnit = 1.0F / 1000.0F;   // every range here has well over 1000 units
            EXPECT_NEAR(back.steering, state.steering, kUnit);
            EXPECT_NEAR(back.throttle, state.throttle, kUnit);
            EXPECT_NEAR(back.brake, state.brake, kUnit);
            EXPECT_NEAR(back.clutch, state.clutch, kUnit);
            EXPECT_NEAR(back.leftLever, state.leftLever, kUnit);
            EXPECT_NEAR(back.rightLever, state.rightLever, kUnit);
            EXPECT_NEAR(back.handbrake, state.handbrake, kUnit);
            EXPECT_EQ(back.buttons, report.buttons);
            EXPECT_EQ(back.hat, report.hat);
        }
        // Combined pedals at rest: the throttle's axis in the middle reads as half pressed, as the game sees it.
        const WheelState combined = profile->decode(withCombinedPedals(profile->encode(WheelState{})));
        EXPECT_NEAR(combined.throttle, 0.5F, 0.001F);
        EXPECT_NEAR(combined.brake, 0.5F, 0.001F);
    }
}

TEST(DeviceProfile, G25IsTheNativeModeWheel) {
    const DeviceProfile profile(g25Spec());
    EXPECT_EQ(profile.identity().shortName, "G25");
    EXPECT_EQ(profile.identity().vendorId, 0x046D);
    EXPECT_EQ(profile.identity().productId, 0xC299);   // native mode, never the Driving Force mode's C294
    EXPECT_EQ(profile.identity().productName, "Logitech G25 Racing Wheel USB");
    EXPECT_FLOAT_EQ(profile.identity().rotationDeg, 900.0F);
    EXPECT_EQ(toString(profile.identity().directInputProductGuid()), "{C299046D-0000-0000-0000-504944564944}");
}

TEST(DeviceProfile, G25ButtonsHaveTheGearsAtLogitechsNumbers) {
    const DeviceProfile profile(g25Spec());
    // 19 reported, then the sequential mode's three (WheelBri's own, never reported).
    EXPECT_EQ(profile.buttonCount(), kG25Buttons + 3);
    EXPECT_EQ(profile.reportedButtonCount(), kG25Buttons);
    EXPECT_EQ(kG25Buttons, 19U);
    EXPECT_EQ(profile.buttonName(kG25FirstGear), "Gear 1");      // joy.cpl 9
    EXPECT_EQ(profile.buttonName(kG25FirstGear + 5), "Gear 6");
    EXPECT_EQ(profile.buttonName(kG25FirstGear + 6), "Gear R");  // joy.cpl 15
    for (std::size_t i = 0; i < kG25Buttons + 3; ++i) EXPECT_FALSE(profile.buttonName(i).empty()) << i;
    EXPECT_TRUE(profile.buttonName(kG25Buttons + 3).empty());
    EXPECT_EQ(profile.sequentialButtons(), (SequentialButtons{kG25Buttons, kG25Buttons + 1, kG25Buttons + 2}));
    EXPECT_EQ(profile.buttonName(kG25Buttons), "Shifter +");
    EXPECT_EQ(profile.buttonName(kG25Buttons + 1), "Shifter -");
    EXPECT_EQ(profile.buttonName(kG25Buttons + 2), "Mode switch");
    EXPECT_FALSE(DeviceProfile(g27Spec()).sequentialButtons().has_value());   // the G27 has no sequential mode
}

// The real G25's order as games of its time saw it on Windows (docs/target-g25.md): red 0-3, paddles 4 right / 5
// left, wheel buttons 6 right / 7 left, gears 8-14, the black diamond 15-18 (top, left, bottom, right).
TEST(DeviceProfile, G25ButtonsAreTheRealOnes) {
    const DeviceProfile profile(g25Spec());
    const char* const expected[] = {"Red 1",  "Red 2",  "Red 3",  "Red 4",  "R Paddle", "L Paddle", "R Wheel",
                                    "L Wheel", "Gear 1", "Gear 2", "Gear 3", "Gear 4",   "Gear 5",   "Gear 6",
                                    "Gear R", "Blk top", "Blk left", "Blk bottom", "Blk right"};
    for (std::size_t i = 0; i < kG25Buttons; ++i) EXPECT_EQ(profile.buttonName(i), expected[i]) << i;
}

TEST(DeviceProfile, G25EncodesLikeTheG920) {
    const DeviceProfile g25(g25Spec());
    const DeviceProfile g920(g920Spec());
    WheelState state;
    state.steering = -0.25F;
    state.throttle = 0.5F;
    state.brake = 1.0F;
    state.clutch = 0.0F;
    state.hat = 3;
    state.buttons = 0xFFFFFFFFU;
    const TargetReport report = g25.encode(state);
    EXPECT_EQ(report.steering, g920.encode(state).steering);
    EXPECT_EQ(report.throttle, g920.encode(state).throttle);
    EXPECT_EQ(report.brake, 0);          // fully pressed: the bottom of the range
    EXPECT_EQ(report.clutch, 65535);     // released: the top
    EXPECT_EQ(report.hat, 3);
    // All 19 and the sequential mode's three, nothing above: those three stay for the Live tab, as the RGT's Force
    // (the wheel reports reportedButtonCount(), 19).
    EXPECT_EQ(report.buttons, (1U << (kG25Buttons + 3)) - 1U);
}

// The G923 for Xbox and PC: the G920 (same axes, same first 19 buttons) with 5 more, its PC-mode ids.
TEST(DeviceProfile, G923IsTheG920WithFiveMoreButtons) {
    const auto profile = makeProfile("g923");
    ASSERT_NE(profile, nullptr);
    EXPECT_EQ(profile->identity().shortName, "G923");
    EXPECT_EQ(profile->identity().vendorId, 0x046D);
    EXPECT_EQ(profile->identity().productId, 0xC26E);
    EXPECT_EQ(profile->identity().productName, "Logitech G923 Racing Wheel for Xbox One and PC");
    ASSERT_EQ(profile->buttonCount(), kG923Buttons);
    const DeviceProfile g920(g920Spec());
    for (std::size_t b = 0; b < kG920Buttons; ++b) EXPECT_EQ(profile->buttonName(b), g920.buttonName(b)) << b;
    EXPECT_EQ(profile->buttonName(kG923FirstGear), "Gear 1");
    EXPECT_EQ(profile->buttonName(19), "Plus");
    EXPECT_EQ(profile->buttonName(20), "Minus");
    EXPECT_EQ(profile->buttonName(21), "Dial Right");
    EXPECT_EQ(profile->buttonName(22), "Dial Left");
    EXPECT_EQ(profile->buttonName(23), "Dial Enter");
    WheelState state;
    state.steering = 0.5F;
    state.throttle = 0.25F;
    state.buttons = 0xFFFFFFFFU;
    const TargetReport g923Report = profile->encode(state);
    const TargetReport wheelReport = g920.encode(state);
    EXPECT_EQ(g923Report.steering, wheelReport.steering);
    EXPECT_EQ(g923Report.throttle, wheelReport.throttle);
    EXPECT_EQ(g923Report.buttons, ((1U << kG923Buttons) - 1U) & ~(1U << 18));   // all 24 but the unused 19th
}

// The Mapping tab's button groups: every named button once, related ones together.
TEST(ButtonLayout, EveryNamedButtonOnceInGroups) {
    for (const DeviceProfileSpec& spec : {g920Spec(), g25Spec(), g27Spec(), g923Spec()}) {
        const DeviceProfile profile(spec);
        const ButtonLayout layout = layoutButtons(profile);
        std::vector<int> seen(profile.buttonCount(), 0);
        for (const ButtonCell& cell : layout.cells) {
            if (cell.heading) {
                EXPECT_NE(cell.text, "OTHER") << spec.identity.shortName;   // the groups name them all
                continue;
            }
            ASSERT_LT(cell.button, seen.size());
            ++seen[cell.button];
        }
        for (std::size_t b = 0; b < seen.size(); ++b) {
            EXPECT_EQ(seen[b], profile.buttonName(b).empty() ? 0 : 1) << spec.identity.shortName << " " << b;
        }
    }
}

// The cell of target button `b` in `layout`, or column -1.
static ButtonCell cellOf(const ButtonLayout& layout, const std::size_t b) {
    for (const ButtonCell& cell : layout.cells) {
        if (!cell.heading && cell.button == b) return cell;
    }
    return ButtonCell{-1, 0.0F, false, {}, 0};
}

// G25: PADDLES and WHEEL side by side on top, RED under PADDLES, BLACK under WHEEL; the columns as tall.
TEST(ButtonLayout, G25WheelGroupsSideBySideShifterButtonsUnder) {
    const DeviceProfile profile(g25Spec());
    const ButtonLayout layout = layoutButtons(profile);
    EXPECT_EQ(cellOf(layout, 5).column, 0);   // L Paddle
    EXPECT_EQ(cellOf(layout, 7).column, 1);   // L Wheel, on the same row
    EXPECT_FLOAT_EQ(cellOf(layout, 5).y, cellOf(layout, 7).y);
    EXPECT_EQ(cellOf(layout, 0).column, 0);    // Red 1 under the paddles
    EXPECT_EQ(cellOf(layout, 15).column, 1);   // Blk top under the wheel's buttons, on Red 1's row
    EXPECT_FLOAT_EQ(cellOf(layout, 0).y, cellOf(layout, 15).y);
    EXPECT_FLOAT_EQ(cellOf(layout, 3).y, cellOf(layout, 18).y);   // Red 4 and Blk right: the columns' last
    EXPECT_FLOAT_EQ(cellOf(layout, 8).y, cellOf(layout, 3).y + kButtonRowH + kButtonHeadingH);   // Gear 1 next
}

// TMX: XBOX under PADDLES (left), DIAMOND right, WHEEL below right after the taller one.
TEST(ButtonLayout, TmxXboxUnderThePaddles) {
    const DeviceProfile profile(tmxSpec());
    const ButtonLayout layout = layoutButtons(profile);
    EXPECT_EQ(cellOf(layout, 12).column, 0);   // Xbox
    EXPECT_GT(cellOf(layout, 12).y, cellOf(layout, 1).y);   // under R Paddle
    EXPECT_EQ(cellOf(layout, 4).column, 1);    // A, DIAMOND's last
    EXPECT_FLOAT_EQ(cellOf(layout, 3).y, cellOf(layout, 4).y + kButtonRowH + kButtonHeadingH);   // LB next
}

TEST(ButtonLayout, G920DiamondOnTheRightAndTheShifterBelow) {
    const DeviceProfile profile(g920Spec());
    const ButtonLayout layout = layoutButtons(profile);
    const auto find = [&](const std::size_t b) {
        for (const ButtonCell& cell : layout.cells) {
            if (!cell.heading && cell.button == b) return cell;
        }
        return ButtonCell{-1, 0.0F, false, {}, 0};
    };
    // Y, X, B, A (3, 2, 1, 0): the right column, one under the other, under DIAMOND.
    ASSERT_EQ(layout.cells.front(), (ButtonCell{0, 0.0F, true, "PADDLES", 0}));
    for (std::size_t row = 0; row < 4; ++row) {
        const std::size_t b = 3 - row;
        EXPECT_EQ(find(b).column, 1);
        EXPECT_FLOAT_EQ(find(b).y, kButtonHeadingH + static_cast<float>(row) * kButtonRowH);
    }
    for (const std::size_t b : {7, 6, 9, 8}) {   // View, Menu, LSB, RSB: WHEEL, the left column
        EXPECT_EQ(find(b).column, 0) << b;
    }
    EXPECT_EQ(find(10).column, 1);   // Xbox: XBOX, the right column, under DIAMOND
    EXPECT_GT(find(10).y, find(0).y);
    // The gears below both columns, two a row: Gear 1 left, Gear 2 right on one row.
    const ButtonCell gear1 = find(kG920FirstGear);
    const ButtonCell gear2 = find(kG920FirstGear + 1);
    EXPECT_EQ(gear1.column, 0);
    EXPECT_EQ(gear2.column, 1);
    EXPECT_FLOAT_EQ(gear1.y, gear2.y);
    EXPECT_GT(gear1.y, find(8).y);    // below RSB, the left column's last
    EXPECT_GT(gear1.y, find(10).y);   // and Xbox, the right column's
    EXPECT_FLOAT_EQ(layout.height, find(kG920ReverseButton).y + kButtonRowH);
}

// A profile without groups: its named buttons in number order, two a row, no heading.
TEST(ButtonLayout, NoGroupsIsNumberOrder) {
    DeviceProfileSpec spec = g920Spec();
    spec.buttonGroups.clear();
    const DeviceProfile profile(spec);
    const ButtonLayout layout = layoutButtons(profile);
    ASSERT_FALSE(layout.cells.empty());
    EXPECT_FALSE(layout.cells.front().heading);
    EXPECT_EQ(layout.cells[0].button, 0U);
    EXPECT_EQ(layout.cells[1].button, 1U);
    EXPECT_EQ(layout.cells[1].column, 1);
}


// A made-up target with more than 32 named buttons (a button box profile): only the first 32 can reach the game
// (TargetReport carries 32), and building its mask does not shift past 32 bits.
TEST(DeviceProfile, NamesPast32ButtonsAreIgnoredInTheMask) {
    DeviceProfileSpec spec = g920Spec();
    spec.buttonNames.assign(40, "B");
    spec.buttonGroups.clear();
    const DeviceProfile profile(spec);
    EXPECT_EQ(profile.buttonCount(), 40U);
    WheelState state;
    state.buttons = 0xFFFFFFFFU;
    EXPECT_EQ(profile.encode(state).buttons, 0xFFFFFFFFU);
    EXPECT_EQ(profile.buttonName(39), "B");
    EXPECT_EQ(profile.buttonName(40), "");
}

// Groups written by hand with mistakes: a button the target does not have, one listed twice, an unnamed one, a group
// left empty by that, a group without a name, and a named button no group lists (it goes under OTHER).
// The G25's and G27's native button order (ButtonOrder::Native): each named button to its place in the wheel's own HID
// order, every place once; the G920 and G923 have none and keep their buttons.
TEST(DeviceProfile, G25AndG27HaveANativeButtonOrder) {
    for (const char* name : {"g920", "g923"}) {
        const auto profile = makeProfile(name);
        EXPECT_FALSE(profile->hasNativeButtonOrder()) << name;
        EXPECT_EQ(profile->nativeButtons(0x5A5A5U), 0x5A5A5U) << name;
    }
    for (const char* name : {"g25", "g27"}) {
        SCOPED_TRACE(name);
        const auto profile = makeProfile(name);
        ASSERT_TRUE(profile->hasNativeButtonOrder());
        const std::size_t count = profile->buttonCount();
        const std::uint32_t all = (1U << count) - 1U;
        EXPECT_EQ(profile->nativeButtons(all), all);   // a permutation: every button somewhere, none twice
        const auto native = [&profile](const std::size_t named) {
            const std::uint32_t bits = profile->nativeButtons(1U << named);
            EXPECT_EQ(bits & (bits - 1U), 0U) << named;   // one button each
            for (std::size_t i = 0; i < 32; ++i) {
                if (bits == (1U << i)) return i;
            }
            return std::size_t{99};
        };
        // The black diamond first: bottom, left, right, top (ACC's preset: A, X, B, Y as on its G920 preset).
        if (std::string_view(name) == "g25") {
            EXPECT_EQ(profile->buttonName(17), "Blk bottom");
        }
        EXPECT_EQ(native(17), 0U);
        EXPECT_EQ(native(16), 1U);
        EXPECT_EQ(native(18), 2U);
        EXPECT_EQ(native(15), 3U);
        EXPECT_EQ(native(4), 4U);    // R Paddle
        EXPECT_EQ(native(5), 5U);    // L Paddle
        EXPECT_EQ(native(6), 6U);    // R Wheel
        EXPECT_EQ(native(7), 7U);    // L Wheel
        EXPECT_EQ(native(1), 8U);    // Red 2, 3, 4, 1
        EXPECT_EQ(native(2), 9U);
        EXPECT_EQ(native(3), 10U);
        EXPECT_EQ(native(0), 11U);
        for (std::size_t gear = 0; gear < 6; ++gear) EXPECT_EQ(native(kG25FirstGear + gear), 12U + gear);
        EXPECT_EQ(native(kG25FirstGear + 6), std::string_view(name) == "g25" ? 18U : 22U);   // reverse
    }
    const auto g27 = makeProfile("g27");
    EXPECT_EQ(g27->nativeButtons(1U << 19), 1U << 18);   // R Wheel 2
    EXPECT_EQ(g27->nativeButtons(1U << 21), 1U << 19);   // R Wheel 3
    EXPECT_EQ(g27->nativeButtons(1U << 20), 1U << 20);   // L Wheel 2
    EXPECT_EQ(g27->nativeButtons(1U << 22), 1U << 21);   // L Wheel 3
}

// The number a game shows: Logitech's driver counts from 1 (DiRT Rally 2.0's "Button 7" is the G25's R Wheel, 6 as
// named); the native order counts from 0, the wheel's own HID order.
TEST(DeviceProfile, GameButtonNumbers) {
    const auto g25 = makeProfile("g25");
    EXPECT_EQ(gameButtonNumber(*g25, ButtonOrder::Driver, 6), 7);    // R Wheel: DiRT Rally 2.0's handbrake
    EXPECT_EQ(gameButtonNumber(*g25, ButtonOrder::Driver, 0), 1);    // Red 1
    EXPECT_EQ(gameButtonNumber(*g25, ButtonOrder::Driver, 18), 19);  // Blk right
    EXPECT_EQ(gameButtonNumber(*g25, ButtonOrder::Native, 6), 6);    // R Wheel: the same place, from 0
    EXPECT_EQ(gameButtonNumber(*g25, ButtonOrder::Native, 17), 0);   // Blk bottom comes first natively
    EXPECT_EQ(gameButtonNumber(*g25, ButtonOrder::Native, 0), 11);   // Red 1
    EXPECT_EQ(gameButtonNumber(*g25, ButtonOrder::Native, 14), 18);  // Gear R
    const auto g27 = makeProfile("g27");
    EXPECT_EQ(gameButtonNumber(*g27, ButtonOrder::Native, 22), 21);  // L Wheel 3
    EXPECT_EQ(gameButtonNumber(*g27, ButtonOrder::Driver, 22), 23);
    // No native order of its own: always Logitech's numbers, whatever the setting says.
    const auto g920 = makeProfile("g920");
    EXPECT_EQ(gameButtonNumber(*g920, ButtonOrder::Driver, 0), 1);   // A
    EXPECT_EQ(gameButtonNumber(*g920, ButtonOrder::Native, 0), 1);
    EXPECT_EQ(gameButtonNumber(*g920, ButtonOrder::Driver, 11), 12); // Gear R
    EXPECT_EQ(gameButtonNumber(*g25, ButtonOrder::Driver, 32), -1);
    EXPECT_EQ(gameButtonNumber(*g25, ButtonOrder::Native, 32), -1);
}

TEST(DeviceProfile, ButtonOrderNames) {
    EXPECT_EQ(toString(ButtonOrder::Driver), "driver");
    EXPECT_EQ(toString(ButtonOrder::Native), "native");
    EXPECT_EQ(parseButtonOrder("driver"), ButtonOrder::Driver);
    EXPECT_EQ(parseButtonOrder("native"), ButtonOrder::Native);
    EXPECT_EQ(parseButtonOrder("Native"), std::nullopt);
    EXPECT_EQ(parseButtonOrder(""), std::nullopt);
}

TEST(ButtonLayout, BadGroupEntriesAreDroppedAndTheRestGoUnderOther) {
    DeviceProfileSpec spec;
    spec.buttonNames = {"A", "B", "", "D", "E"};
    using Place = ButtonGroup::Place;
    spec.buttonGroups = {
        {"ONE", {0, 9, 0, 2}, Place::Left},   // 9: no such button; 0 twice; 2: unnamed
        {"GONE", {9, 2}, Place::Right},       // nothing left: no heading
        {"", {1}, Place::Right},              // no name: no heading
        {"LOW", {}, Place::Below},            // empty from the start
    };
    const DeviceProfile profile(spec);
    const ButtonLayout layout = layoutButtons(profile);
    const std::vector<ButtonCell> expected = {
        {0, 0.0F, true, "ONE", 0},
        {0, kButtonHeadingH, false, {}, 0},
        {1, 0.0F, false, {}, 1},
        {0, kButtonHeadingH + kButtonRowH, true, "OTHER", 0},
        {0, 2.0F * kButtonHeadingH + kButtonRowH, false, {}, 3},
        {1, 2.0F * kButtonHeadingH + kButtonRowH, false, {}, 4},
    };
    EXPECT_EQ(layout.cells, expected);
    EXPECT_FLOAT_EQ(layout.height, 2.0F * kButtonHeadingH + 2.0F * kButtonRowH);
}

// A hidden group has no cells and the groups after it move up; its name is in `hidden`; a group without a name never
// hides.
TEST(ButtonLayout, AHiddenGroupIsLeftOut) {
    DeviceProfileSpec spec;
    spec.buttonNames = {"A", "B", "C", "D", "E", "F"};
    using Place = ButtonGroup::Place;
    spec.buttonGroups = {
        {"ONE", {0, 1}, Place::Left},
        {"TWO", {2}, Place::Left},
        {"", {3}, Place::Right},
        {"LOW", {4, 5}, Place::Below},
    };
    const DeviceProfile profile(spec);
    const ButtonLayout layout = layoutButtons(profile, [](const ButtonGroup& group) { return group.name != "TWO"; });
    const std::vector<ButtonCell> expected = {
        {0, 0.0F, true, "TWO", 0},
        {0, kButtonHeadingH, false, {}, 2},
        {1, 0.0F, false, {}, 3},
    };
    EXPECT_EQ(layout.cells, expected);
    EXPECT_FLOAT_EQ(layout.height, kButtonRowH + kButtonHeadingH);
    EXPECT_EQ(layout.hidden, (std::vector<std::string>{"ONE", "LOW"}));
    EXPECT_EQ(layoutButtons(profile, {}).cells, layoutButtons(profile).cells);   // null: nothing hides
    EXPECT_TRUE(layoutButtons(profile).hidden.empty());
}

// A target without any named button (a bare profile): nothing to lay out.
TEST(ButtonLayout, NoNamedButtonsIsEmpty) {
    DeviceProfileSpec spec;
    spec.buttonNames = {"", ""};
    const DeviceProfile profile(spec);
    const ButtonLayout layout = layoutButtons(profile);
    EXPECT_TRUE(layout.cells.empty());
    EXPECT_FLOAT_EQ(layout.height, 0.0F);
}

// The comparisons the tests and the window's change detection rely on: every field counts.
TEST(DeviceProfile, ReportsAndCellsCompareEveryField) {
    const TargetReport base{1, 2, 3, 4, 5U, 6};
    EXPECT_EQ(base, (TargetReport{1, 2, 3, 4, 5U, 6}));
    EXPECT_FALSE(base == (TargetReport{0, 2, 3, 4, 5U, 6}));
    EXPECT_FALSE(base == (TargetReport{1, 0, 3, 4, 5U, 6}));
    EXPECT_FALSE(base == (TargetReport{1, 2, 0, 4, 5U, 6}));
    EXPECT_FALSE(base == (TargetReport{1, 2, 3, 0, 5U, 6}));
    EXPECT_FALSE(base == (TargetReport{1, 2, 3, 4, 0U, 6}));
    EXPECT_FALSE(base == (TargetReport{1, 2, 3, 4, 5U, 0}));

    const ButtonCell cell{1, 2.0F, false, "x", 3};
    EXPECT_FALSE(cell == (ButtonCell{0, 2.0F, false, "x", 3}));
    EXPECT_FALSE(cell == (ButtonCell{1, 1.0F, false, "x", 3}));
    EXPECT_FALSE(cell == (ButtonCell{1, 2.0F, true, "x", 3}));
    EXPECT_FALSE(cell == (ButtonCell{1, 2.0F, false, "y", 3}));
    EXPECT_FALSE(cell == (ButtonCell{1, 2.0F, false, "x", 4}));

    const Guid a = DeviceIdentity{"G920", 0x046D, 0xC262, "", 900.0F}.directInputProductGuid();
    EXPECT_EQ(toString(a), "{C262046D-0000-0000-0000-504944564944}");
    Guid b = a;
    EXPECT_EQ(a, b);
    b.data1 = 0;
    EXPECT_FALSE(a == b);
    b = a;
    b.data2 = 1;
    EXPECT_FALSE(a == b);
    b = a;
    b.data3 = 1;
    EXPECT_FALSE(a == b);
    b = a;
    b.data4[7] = 0;
    EXPECT_FALSE(a == b);
    EXPECT_EQ(toString(b), "{C262046D-0000-0000-0000-504944564900}");
}

// The RGT: Thrustmaster's DirectInput name and ids, 270 degrees, 12 buttons reported and the Force button after them
// (never reported), one order; core buttons where Race Driver: GRID's RGT preset has Select, Back, Boost, Look back
// and the paddles.
TEST(DeviceProfile, RgtIsThrustmastersName) {
    const auto rgt = makeProfile("tm_rgt");
    ASSERT_NE(rgt, nullptr);
    EXPECT_EQ(rgt->identity().vendorId, 0x044F);
    EXPECT_EQ(rgt->identity().productId, 0xB653);
    EXPECT_EQ(rgt->identity().productName, "RGT Force Feedback Pro");
    EXPECT_FLOAT_EQ(rgt->identity().rotationDeg, 270.0F);
    EXPECT_EQ(rgt->buttonCount(), kRgtButtons + 1);
    EXPECT_EQ(rgt->reportedButtonCount(), kRgtButtons);
    EXPECT_EQ(rgt->forceButton(), kRgtForceButton);
    EXPECT_EQ(rgt->buttonName(10), "Button 11");
    EXPECT_EQ(rgt->buttonName(11), "Button 12");
    EXPECT_EQ(rgt->buttonName(kRgtForceButton), "Force");
    EXPECT_EQ(makeProfile("g25")->forceButton(), std::nullopt);
    EXPECT_EQ(makeProfile("g27")->reportedButtonCount(), makeProfile("g27")->buttonCount());
    EXPECT_FALSE(rgt->hasNativeButtonOrder());
    EXPECT_EQ(rgt->coreButton(CoreButton::A), 5);
    EXPECT_EQ(rgt->coreButton(CoreButton::B), 4);
    EXPECT_EQ(rgt->coreButton(CoreButton::LPaddle), 0);
    EXPECT_EQ(rgt->coreButton(CoreButton::RPaddle), 1);
}

// The TH8A (044F:B660): its own device, its buttons the TMX's last ten, numbered from 1 on it as DiRT Rally 2.0's and
// GRID (2019)'s tm_shifter presets read them (captures/tmx): gears 1-7, reverse, - and +.
TEST(DeviceProfile, TmxTh8aIsAnAccessory) {
    const auto tmx = makeProfile("tm_tmx");
    ASSERT_NE(tmx, nullptr);
    const std::vector<Accessory> accessories = tmx->accessories();
    ASSERT_EQ(accessories.size(), 2U);   // the TH8A, the TSS Handbrake
    const Accessory& th8a = accessories[0];
    EXPECT_FALSE(th8a.handbrake);
    EXPECT_EQ(th8a.name, "TH8A");
    EXPECT_EQ(th8a.vendorId, 0x044F);
    EXPECT_EQ(th8a.productId, 0xB660);
    EXPECT_EQ(th8a.productName, "T500 RS Gear Shift");
    EXPECT_EQ(th8a.firstButton, kTmxButtons);
    EXPECT_EQ(th8a.buttonCount, kTh8aButtons);
    for (std::size_t g = 0; g < kGearCount; ++g) {
        EXPECT_EQ(tmx->gearButton(g), static_cast<int>(kTmxTh8aFirst + g)) << kGearKinds[g];
        EXPECT_EQ(tmx->buttonName(kTmxTh8aFirst + g), kGearKinds[g]);
        EXPECT_EQ(gameButtonNumber(*tmx, ButtonOrder::Driver, kTmxTh8aFirst + g), static_cast<int>(g) + 1);
    }
    EXPECT_EQ(tmx->buttonName(kTmxTh8aFirst + 8), "Shifter -");
    EXPECT_EQ(tmx->buttonName(kTmxTh8aFirst + 9), "Shifter +");
    EXPECT_EQ(gameButtonNumber(*tmx, ButtonOrder::Driver, kTmxTh8aFirst + 9), 10);
    EXPECT_EQ(gameButtonNumber(*tmx, ButtonOrder::Driver, 12), 13);   // the wheel's own: as before
    EXPECT_FALSE(accessoryOf(*tmx, 12).has_value());
    ASSERT_TRUE(accessoryOf(*tmx, kTmxTh8aFirst).has_value());
    EXPECT_EQ(accessoryOf(*tmx, kTmxTh8aFirst)->name, "TH8A");
    // The Mapping tab's SHIFTER group: two a row as on the gate, then - and +.
    const auto groups = tmx->buttonGroups();
    const auto shifter =
        std::find_if(groups.begin(), groups.end(), [](const ButtonGroup& g) { return g.name == "SHIFTER"; });
    ASSERT_NE(shifter, groups.end());
    EXPECT_EQ(shifter->place, ButtonGroup::Place::Below);
    EXPECT_EQ(shifter->buttons.size(), kTh8aButtons);
}

// The TSS Handbrake (044F:B695, "TSS Handbrake"): its own device, its lever the handbrake axis, its two buttons the
// TMX's last, numbered 1 and 2 on it as the games' tm_tss_hb presets read them (captures/tmx).
TEST(DeviceProfile, TmxTssIsAnAccessory) {
    const auto tmx = makeProfile("tm_tmx");
    ASSERT_NE(tmx, nullptr);
    EXPECT_TRUE(hasHandbrake(*tmx));
    EXPECT_FALSE(hasHandbrake(*makeProfile("g920")));
    const Accessory tss = tmx->accessories().at(1);
    EXPECT_EQ(tss.name, "TSS");
    EXPECT_EQ(tss.vendorId, 0x044F);
    EXPECT_EQ(tss.productId, 0xB695);
    EXPECT_EQ(tss.productName, "TSS Handbrake");
    EXPECT_TRUE(tss.handbrake);
    EXPECT_EQ(tss.firstButton, kTmxTssFirst);
    EXPECT_EQ(tss.buttonCount, kTssButtons);
    EXPECT_EQ(tmx->buttonName(kTmxTssFirst), "TSS -");
    EXPECT_EQ(tmx->buttonName(kTmxTssFirst + 1), "TSS +");
    EXPECT_EQ(gameButtonNumber(*tmx, ButtonOrder::Driver, kTmxTssFirst), 1);
    EXPECT_EQ(gameButtonNumber(*tmx, ButtonOrder::Driver, kTmxTssFirst + 1), 2);
    EXPECT_EQ(tmx->reportedButtonCount(), kTmxButtons);
    const auto groups = tmx->buttonGroups();
    const auto handbrake =
        std::find_if(groups.begin(), groups.end(), [](const ButtonGroup& g) { return g.name == "HANDBRAKE"; });
    ASSERT_NE(handbrake, groups.end());
    EXPECT_EQ(handbrake->buttons, (std::vector<std::size_t>{kTmxTssFirst, kTmxTssFirst + 1}));
    // The lever encoded as the TMX's pedals: released at the top.
    EXPECT_EQ(tmx->encode(WheelState{}).handbrake, 65535);
    WheelState pulled;
    pulled.handbrake = 1.0F;
    EXPECT_EQ(tmx->encode(pulled).handbrake, 0);
}

// Only the accessories the mapping gives something to become devices: a button (main source or secondary), or the
// TSS's lever alone. Nothing mapped, or a target without accessories: none.
TEST(DeviceProfile, MappedAccessoriesAreThoseWithASource) {
    const auto tmx = makeProfile("tm_tmx");
    ASSERT_NE(tmx, nullptr);
    MapperConfig mapper;
    mapper.buttonMap.fill(kUnmapped);
    EXPECT_TRUE(mappedAccessories(*tmx, mapper).empty());
    mapper.buttonMap[12] = 3;   // the wheel's own last button: no accessory
    EXPECT_TRUE(mappedAccessories(*tmx, mapper).empty());

    mapper.buttonMap[kTmxTh8aFirst + 7] = 20;   // Reverse
    std::vector<Accessory> mapped = mappedAccessories(*tmx, mapper);
    ASSERT_EQ(mapped.size(), 1U);
    EXPECT_EQ(mapped[0].name, "TH8A");

    mapper.handbrake.sourceAxis = 2;   // the lever alone is enough for the TSS
    mapped = mappedAccessories(*tmx, mapper);
    ASSERT_EQ(mapped.size(), 2U);
    EXPECT_EQ(mapped[1].name, "TSS");

    mapper.buttonMap[kTmxTh8aFirst + 7] = kUnmapped;
    mapper.handbrake.sourceAxis = kUnmapped;
    mapper.buttonSecondary[kTmxTssFirst + 1][0].index = 4;   // TSS + from a secondary source only
    mapped = mappedAccessories(*tmx, mapper);
    ASSERT_EQ(mapped.size(), 1U);
    EXPECT_EQ(mapped[0].name, "TSS");

    EXPECT_TRUE(mappedAccessories(*makeProfile("g920"), MapperConfig{}).empty());
}

// What each device reports: the wheel its 13 (the TH8A's bits stay in TargetReport::buttons for the TH8A), the TH8A
// its ten from bit 0.
TEST(DeviceProfile, TmxTh8aButtonsGoToTheTh8a) {
    const auto tmx = makeProfile("tm_tmx");
    ASSERT_NE(tmx, nullptr);
    WheelState state;
    state.buttons = (1U << 4) | (1U << kTmxTh8aFirst) | (1U << (kTmxTh8aFirst + 7)) | (1U << (kTmxTh8aFirst + 9));
    const TargetReport report = tmx->encode(state);
    EXPECT_EQ(report.buttons, state.buttons);   // all named: none dropped
    const Accessory th8a = tmx->accessories().at(0);
    EXPECT_EQ(accessoryButtons(th8a, report.buttons), (1U << 0) | (1U << 7) | (1U << 9));   // gear 1, R, +
    EXPECT_EQ(accessoryButtons(th8a, 1U << 12), 0U);
    // A bit past the target's buttons never reaches it.
    state.buttons = 1U << kTmxAllButtons;
    EXPECT_EQ(tmx->encode(state).buttons, 0U);
}

TEST(DeviceProfile, TmxIsThrustmastersName) {
    const auto tmx = makeProfile("tm_tmx");
    ASSERT_NE(tmx, nullptr);
    EXPECT_EQ(tmx->identity().vendorId, 0x044F);
    EXPECT_EQ(tmx->identity().productId, 0xB67F);
    EXPECT_EQ(tmx->identity().productName, "Thrustmaster TMX Racing Wheel");
    EXPECT_FLOAT_EQ(tmx->identity().rotationDeg, 900.0F);
    EXPECT_EQ(tmx->buttonCount(), kTmxAllButtons);      // the TH8A's included
    EXPECT_EQ(tmx->reportedButtonCount(), kTmxButtons);  // the wheel reports its own 13 only
    EXPECT_FALSE(tmx->hasNativeButtonOrder());
    EXPECT_EQ(tmx->coreButton(CoreButton::A), 4);   // the games' presets: UI_OK, menu select
    EXPECT_EQ(tmx->coreButton(CoreButton::B), 8);
    EXPECT_EQ(tmx->coreButton(CoreButton::X), 2);
    EXPECT_EQ(tmx->coreButton(CoreButton::Y), 9);
    EXPECT_EQ(tmx->buttonName(3), "LB");
    EXPECT_EQ(tmx->buttonName(11), "RB");
    // WHEEL two a row in the wheel's order: LB LSB (the left pod), RSB RB (the right pod), View Menu.
    const auto groups = tmx->buttonGroups();
    const auto wheel =
        std::find_if(groups.begin(), groups.end(), [](const ButtonGroup& g) { return g.name == "WHEEL"; });
    ASSERT_NE(wheel, groups.end());
    EXPECT_EQ(wheel->place, ButtonGroup::Place::Below);
    EXPECT_EQ(wheel->buttons, (std::vector<std::size_t>{3, 5, 10, 11, 6, 7}));
    // The Xbox button (on the base): its own group, never auto-mapped.
    EXPECT_EQ(tmx->buttonName(12), "Xbox");
    const auto xbox =
        std::find_if(groups.begin(), groups.end(), [](const ButtonGroup& g) { return g.name == "XBOX"; });
    ASSERT_NE(xbox, groups.end());
    EXPECT_EQ(xbox->buttons, (std::vector<std::size_t>{12}));
    EXPECT_EQ(tmx->coreButton(CoreButton::LPaddle), 0);
    EXPECT_EQ(tmx->coreButton(CoreButton::RPaddle), 1);
    // Pedals released at the top, as a real TMX's (1023 of 0..1023 at rest).
    const TargetReport released = tmx->encode(WheelState{});
    EXPECT_EQ(released.throttle, 65535);
    EXPECT_EQ(released.brake, 65535);
    EXPECT_EQ(released.clutch, 65535);
}

// The RGT's encode carries the levers as the pedals: released at the top, fully pressed at the bottom.
TEST(DeviceProfile, RgtEncodeCarriesTheLevers) {
    const auto rgt = makeProfile("tm_rgt");
    ASSERT_NE(rgt, nullptr);
    WheelState state;
    state.leftLever = 1.0F;
    const TargetReport report = rgt->encode(state);
    EXPECT_EQ(report.leftLever, 0);
    EXPECT_EQ(report.rightLever, 65535);
}

// The RGT's axis modes (withRgtMode), as Thrustmaster's manual's table: brake Y, throttle Rz, clutch Slider 0,
// rightLever Slider 1; 65535 released, 0 fully pressed; an axis the mode does not use at rest.
TEST(DeviceProfile, RgtModesPutThePedalsAndLeversWhereTheManualSays) {
    TargetReport in;
    in.throttle = 0;          // gas fully pressed
    in.brake = 65535;         // released
    in.clutch = 40000;
    in.leftLever = 20000;
    in.rightLever = 65535;

    const TargetReport fiveClutch = withRgtMode(in, {RgtAxes::Five, RgtPedalSet::Clutch});
    EXPECT_EQ(fiveClutch.brake, 65535);
    EXPECT_EQ(fiveClutch.throttle, 0);
    EXPECT_EQ(fiveClutch.clutch, 40000);
    EXPECT_EQ(fiveClutch.rightLever, 65535);   // Slider 1: off with the clutch
    EXPECT_EQ(fiveClutch.leftLever, 65535);

    in.rightLever = 30000;
    const TargetReport fiveLevers = withRgtMode(in, {RgtAxes::Five, RgtPedalSet::Levers});
    EXPECT_EQ(fiveLevers.brake, 65535);
    EXPECT_EQ(fiveLevers.throttle, 0);
    EXPECT_EQ(fiveLevers.clutch, 20000);       // Slider 0: the left lever
    EXPECT_EQ(fiveLevers.rightLever, 30000);   // Slider 1: the right lever

    const TargetReport threeLevers = withRgtMode(in, {RgtAxes::Three, RgtPedalSet::Levers});
    EXPECT_EQ(threeLevers.brake, 20000);       // the brake with the left lever: the one pressed further
    EXPECT_EQ(threeLevers.throttle, 0);        // the gas with the right lever
    EXPECT_EQ(threeLevers.clutch, 65535);
    EXPECT_EQ(threeLevers.rightLever, 65535);

    const TargetReport twoLevers = withRgtMode(in, {RgtAxes::Two, RgtPedalSet::Levers});
    TargetReport pair;
    pair.throttle = 0;
    pair.brake = 20000;
    EXPECT_EQ(twoLevers.brake, combinedPedals(pair));   // Y: gas one way, brake the other
    EXPECT_EQ(twoLevers.throttle, 65535);
    EXPECT_EQ(twoLevers.clutch, 65535);
    EXPECT_EQ(twoLevers.rightLever, 65535);

    // The clutch always means 5 axes, as the real wheel in 3 P.
    EXPECT_EQ((RgtMode{RgtAxes::Two, RgtPedalSet::Clutch}.effectiveAxes()), RgtAxes::Five);
    in.rightLever = 65535;
    EXPECT_EQ(withRgtMode(in, {RgtAxes::Two, RgtPedalSet::Clutch}), fiveClutch);
}

}  // namespace
}  // namespace wheelbri

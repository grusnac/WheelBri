// SPDX-License-Identifier: GPL-3.0-or-later
// The RGT Force Feedback Pro (Clutch Edition) as docs/target-rgt.md describes it: 044F:B653, 270 degrees; Down, Up
// (the paddles), Button 3-8, Shifter +, Shifter -, Button 11, Button 12 as 1-12, one order; the Force button after
// them, WheelBri's own, never on the game's report (it switches the centring spring; the Live view shows it); the
// D-pad as a hat; no shifter gears; an Xbox-style rim's A, B, X, Y on Button 6, 5, 4, 3 (Race Driver: GRID's Select,
// Back, Boost, Look back). Its axes in the default mode (5 axes, pedal set Clutch, RgtMode): wheel X, brake Y,
// throttle Rz, clutch Slider 0, the right lever Slider 1, the pedals and levers released at the top; no combined
// pedals (AXES decides what is combined). Every mode: TargetRgtTest.cpp, by rgtModes().
// Two identities: WheelBri's (12 buttons, 16-bit axes, signed as the G920's) and the maker's (makerVirtualWheel, when
// Thrustmaster's driver is installed): the real wheel's captured descriptor, 10 buttons (Button 11 and 12 not on it),
// X 10 bits (-512..511), Y, Rz, Slider and Dial 8 bits (0..255), its right lever on Dial.
#include "Targets.hpp"

namespace wheelbri::emulators {

namespace {

constexpr bool kNeverReported = false;

}  // namespace

const TargetEntry& rgtEntry() {
    static const TargetEntry entry{
        .profile = "tm_rgt",
        .maxRotationDeg = 270.0F,
        .buttons = {{"Down", 1},       {"Up", 2},         {"Button 3", 3},   {"Button 4", 4},
                    {"Button 5", 5},   {"Button 6", 6},   {"Button 7", 7},   {"Button 8", 8},
                    {"Shifter +", 9},  {"Shifter -", 10}, {"Button 11", 11}, {"Button 12", 12},
                    // After Button 12 (gameButtonNumber's 13): no field on either identity, no Mapping tab number.
                    {"Force", 13, -1, kNeverReported}},
        .unused = {},
        .hidButtons = 12,
        .axes = {{ProbeAxis::Steering, kUsageX, -32768, 32767, false},
                 {ProbeAxis::Brake, kUsageY, -32768, 32767, true},
                 {ProbeAxis::Throttle, kUsageRz, -32768, 32767, true},
                 {ProbeAxis::Clutch, kUsageSlider, -32768, 32767, true, 0},
                 {ProbeAxis::RightLever, kUsageSlider, -32768, 32767, true, 1}},
        .hat = true,
        .gears = {{"Gear 1", ""}, {"Gear 2", ""}, {"Gear 3", ""}, {"Gear 4", ""},
                  {"Gear 5", ""}, {"Gear 6", ""}, {"Gear 7", ""}, {"Reverse", ""}},
        .combinedPedals = false,
        .core = {{"A", "Button 6"},
                 {"B", "Button 5"},
                 {"X", "Button 4"},
                 {"Y", "Button 3"},
                 {"L Paddle", "Down"},
                 {"R Paddle", "Up"}},
        .maker = MakerIdentity{
            .hidButtons = 10,
            .notOnHid = {11, 12},
            .axes = {{ProbeAxis::Steering, kUsageX, -512, 511, false},
                     {ProbeAxis::Brake, kUsageY, 0, 255, true},
                     {ProbeAxis::Throttle, kUsageRz, 0, 255, true},
                     {ProbeAxis::Clutch, kUsageSlider, 0, 255, true},
                     {ProbeAxis::RightLever, kUsageDial, 0, 255, true}},
        },
    };
    return entry;
}

const std::vector<RgtModeRow>& rgtModes() {
    using enum RgtCarries;
    static const std::vector<RgtModeRow> modes = {
        {{RgtAxes::Two, RgtPedalSet::Levers}, {BothOnY, Rest, Rest, Rest}},
        {{RgtAxes::Three, RgtPedalSet::Levers}, {BrakeOrLeft, GasOrRight, Rest, Rest}},
        {{RgtAxes::Five, RgtPedalSet::Levers}, {Brake, Throttle, LeftLever, RightLever}},
        // The clutch always means 5 axes, whatever AXES says.
        {{RgtAxes::Two, RgtPedalSet::Clutch}, {Brake, Throttle, Clutch, Rest}},
        {{RgtAxes::Three, RgtPedalSet::Clutch}, {Brake, Throttle, Clutch, Rest}},
        {{RgtAxes::Five, RgtPedalSet::Clutch}, {Brake, Throttle, Clutch, Rest}},
    };
    return modes;
}

}  // namespace wheelbri::emulators

// SPDX-License-Identifier: GPL-3.0-or-later
// The TMX PRO (the TMX with the T3PA pedals) as docs/target-tmx.md describes it: 044F:B67F, 900 degrees; its 13 wheel
// buttons L Paddle, R Paddle, X, LB, A, LSB, View, Menu, B, Y, RSB, RB, Xbox as 1-13, one order; the D-pad as a hat;
// wheel X, brake Y, throttle Rz, clutch Slider 0 (VirtualWheel::brakeOnY), signed as the G920's, the pedals released
// at the top; combined pedals optional (on Rz, the throttle's field); an Xbox-style rim's A, B, X, Y and paddles on
// their namesakes. The TH8A (plan 26, a device of its own): its 10 buttons Gear 1-7, Reverse, Shifter -, Shifter +
// as its 1-10 (the DR2 and GRID tm_shifter.xml presets, captures/tmx), on its own report, never on the wheel's. The
// TSS (plan 27, a device of its own): TSS - and TSS + as its 1 and 2 (the tm_tss_hb.xml presets), the same way.
// The pedal swap and which accessories a mapping presents: TargetTmxTest.cpp; the TH8A's extras: TargetTh8aTest.cpp;
// the TSS's lever and extras: TargetTssTest.cpp.
#include "Targets.hpp"

namespace wheelbri::emulators {

const TargetEntry& tmxEntry() {
    static const TargetEntry entry{
        .profile = "tm_tmx",
        .maxRotationDeg = 900.0F,
        .buttons = {{"L Paddle", 1}, {"R Paddle", 2}, {"X", 3},     {"LB", 4},   {"A", 5},
                    {"LSB", 6},      {"View", 7},     {"Menu", 8},  {"B", 9},    {"Y", 10},
                    {"RSB", 11},     {"RB", 12},      {"Xbox", 13},
                    // the TH8A's, from its own 1
                    {"Gear 1", 1},   {"Gear 2", 2},   {"Gear 3", 3},  {"Gear 4", 4}, {"Gear 5", 5},
                    {"Gear 6", 6},   {"Gear 7", 7},   {"Reverse", 8}, {"Shifter -", 9}, {"Shifter +", 10},
                    // the TSS's, from its own 1
                    {"TSS -", 1},    {"TSS +", 2}},
        .unused = {},
        .hidButtons = 13,
        .axes = {{ProbeAxis::Steering, kUsageX, -32768, 32767, false},
                 {ProbeAxis::Brake, kUsageY, -32768, 32767, true},
                 {ProbeAxis::Throttle, kUsageRz, -32768, 32767, true},
                 {ProbeAxis::Clutch, kUsageSlider, -32768, 32767, true}},
        .hat = true,
        // The TH8A's buttons: on its own report, never on the wheel's.
        .gears = {{"Gear 1", "Gear 1"}, {"Gear 2", "Gear 2"}, {"Gear 3", "Gear 3"}, {"Gear 4", "Gear 4"},
                  {"Gear 5", "Gear 5"}, {"Gear 6", "Gear 6"}, {"Gear 7", "Gear 7"}, {"Reverse", "Reverse"}},
        .combinedPedals = true,
        .core = {{"A", "A"},
                 {"B", "B"},
                 {"X", "X"},
                 {"Y", "Y"},
                 {"L Paddle", "L Paddle"},
                 {"R Paddle", "R Paddle"}},
    };
    return entry;
}

}  // namespace wheelbri::emulators

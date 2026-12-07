// SPDX-License-Identifier: GPL-3.0-or-later
// The G25 (shifter unit included) as docs/target-g25.md describes it: 046D:C299, 900 degrees; 19 buttons in two
// orders, Logitech's driver's (joy.cpl 1-19: Red 1-4, the paddles, the wheel's two buttons, Gear 1-6, Gear R, the
// black diamond top, left, bottom, right) and Native (from 0: the diamond bottom, left, right, top 0-3, the paddles and
// wheel buttons 4-7, Red 2, 3, 4, 1 at 8-11, the gears 12-18); the D-pad as a hat; wheel X, throttle Y, brake Rz, the
// combined pedals on Slider 0 (always) and the clutch on Slider 1, signed as the G920's (no unsignedAxes), the pedals
// released at the top; combined pedals optional; an Xbox-style rim's A, B, X, Y on the black diamond. Neither order is
// checked on a real G25 (docs/target-g25.md): this checks WheelBri's spec against the docs.
#include "Targets.hpp"

namespace wheelbri::emulators {

const TargetEntry& g25Entry() {
    static const TargetEntry entry{
        .profile = "g25",
        .maxRotationDeg = 900.0F,
        .buttons = {{"Red 1", 1, 11},      {"Red 2", 2, 8},      {"Red 3", 3, 9},       {"Red 4", 4, 10},
                    {"R Paddle", 5, 4},    {"L Paddle", 6, 5},   {"R Wheel", 7, 6},     {"L Wheel", 8, 7},
                    {"Gear 1", 9, 12},     {"Gear 2", 10, 13},   {"Gear 3", 11, 14},    {"Gear 4", 12, 15},
                    {"Gear 5", 13, 16},    {"Gear 6", 14, 17},   {"Gear R", 15, 18},    {"Blk top", 16, 3},
                    {"Blk left", 17, 1},   {"Blk bottom", 18, 0}, {"Blk right", 19, 2},
                    // The sequential mode's (docs/plans/g25-sequential-mode.md): WheelBri's own, never reported.
                    {"Shifter +", 20, 19, false}, {"Shifter -", 21, 20, false}, {"Mode switch", 22, 21, false}},
        .unused = {},
        .hidButtons = 19,
        .axes = {{ProbeAxis::Steering, kUsageX, -32768, 32767, false},
                 {ProbeAxis::Throttle, kUsageY, -32768, 32767, true},
                 {ProbeAxis::Brake, kUsageRz, -32768, 32767, true},
                 {ProbeAxis::Combined, kUsageSlider, -32768, 32767, false, 0},
                 {ProbeAxis::Clutch, kUsageSlider, -32768, 32767, true, 1}},
        .hat = true,
        .gears = {{"Gear 1", "Gear 1"}, {"Gear 2", "Gear 2"}, {"Gear 3", "Gear 3"}, {"Gear 4", "Gear 4"},
                  {"Gear 5", "Gear 5"}, {"Gear 6", "Gear 6"}, {"Gear 7", ""},       {"Reverse", "Gear R"}},
        .combinedPedals = true,
        .core = {{"A", "Blk bottom"},
                 {"B", "Blk right"},
                 {"X", "Blk left"},
                 {"Y", "Blk top"},
                 {"L Paddle", "L Paddle"},
                 {"R Paddle", "R Paddle"}},
        .orders = {ButtonOrder::Driver, ButtonOrder::Native},
    };
    return entry;
}

}  // namespace wheelbri::emulators

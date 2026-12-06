// SPDX-License-Identifier: GPL-3.0-or-later
// The G27 (shifter unit included) as docs/target-g27.md describes it: 046D:C29B, 900 degrees; 23 buttons in two
// orders, Logitech's driver's (joy.cpl 1-23: the G25's 1-19, with the wheel's top buttons R Wheel 1 7, L Wheel 1 8 and
// Black 1-4 the black diamond's top, left, bottom, right 16-19; then the wheel's lower buttons R Wheel 2 20, L Wheel 2
// 21, R Wheel 3 22, L Wheel 3 23) and Native (from 0: the diamond bottom, left, right, top 0-3, the paddles and top
// wheel buttons 4-7, Red 2, 3, 4, 1 at 8-11, Gear 1-6 12-17, the right lower buttons 18, 19, the left 20, 21, reverse
// 22); the D-pad as a hat; the axes and pedals as the G25's; combined pedals optional; an Xbox-style rim's A, B, X, Y on
// the black diamond. Neither order is checked on a real G27 (docs/target-g27.md): this checks WheelBri's spec against
// the docs. Reverse at Native 22 is the least sure: the real G27's native report carries reverse outside its button
// bytes.
#include "Targets.hpp"

namespace wheelbri::emulators {

const TargetEntry& g27Entry() {
    static const TargetEntry entry{
        .profile = "g27",
        .maxRotationDeg = 900.0F,
        .buttons = {{"Red 1", 1, 11},       {"Red 2", 2, 8},       {"Red 3", 3, 9},       {"Red 4", 4, 10},
                    {"R Paddle", 5, 4},     {"L Paddle", 6, 5},    {"R Wheel 1", 7, 6},   {"L Wheel 1", 8, 7},
                    {"Gear 1", 9, 12},      {"Gear 2", 10, 13},    {"Gear 3", 11, 14},    {"Gear 4", 12, 15},
                    {"Gear 5", 13, 16},     {"Gear 6", 14, 17},    {"Gear R", 15, 22},    {"Black 1", 16, 3},
                    {"Black 2", 17, 1},     {"Black 3", 18, 0},    {"Black 4", 19, 2},    {"R Wheel 2", 20, 18},
                    {"L Wheel 2", 21, 20},  {"R Wheel 3", 22, 19}, {"L Wheel 3", 23, 21}},
        .unused = {},
        .hidButtons = 23,
        .axes = {{ProbeAxis::Steering, kUsageX, -32768, 32767, false},
                 {ProbeAxis::Throttle, kUsageY, -32768, 32767, true},
                 {ProbeAxis::Brake, kUsageRz, -32768, 32767, true},
                 {ProbeAxis::Combined, kUsageSlider, -32768, 32767, false, 0},
                 {ProbeAxis::Clutch, kUsageSlider, -32768, 32767, true, 1}},
        .hat = true,
        .gears = {{"Gear 1", "Gear 1"}, {"Gear 2", "Gear 2"}, {"Gear 3", "Gear 3"}, {"Gear 4", "Gear 4"},
                  {"Gear 5", "Gear 5"}, {"Gear 6", "Gear 6"}, {"Gear 7", ""},       {"Reverse", "Gear R"}},
        .combinedPedals = true,
        .core = {{"A", "Black 3"},
                 {"B", "Black 4"},
                 {"X", "Black 2"},
                 {"Y", "Black 1"},
                 {"L Paddle", "L Paddle"},
                 {"R Paddle", "R Paddle"}},
        .orders = {ButtonOrder::Driver, ButtonOrder::Native},
    };
    return entry;
}

}  // namespace wheelbri::emulators

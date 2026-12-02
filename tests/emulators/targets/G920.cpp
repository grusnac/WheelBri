// SPDX-License-Identifier: GPL-3.0-or-later
// The G920 (+ the Driving Force Shifter) as docs/target-g920.md describes it: 046D:C262, 900 degrees; 19 buttons, the
// G920's in PC mode (joy.cpl 1-11), an unused 12th, then the shifter's gears 1-6 (13-18) and reverse (19), part of the
// wheel's own report; the D-pad as a hat; wheel X, throttle Y, brake Rz, clutch Slider, 16 bits each, signed
// (-32768..32767: the virtual G920 keeps HIDMaestro's signed axes, VirtualWheel::unsignedAxes), the pedals released at
// the top; combined pedals optional.
#include "Targets.hpp"

namespace wheelbri::emulators {

const TargetEntry& g920Entry() {
    static const TargetEntry entry{
        .profile = "g920",
        .maxRotationDeg = 900.0F,
        .buttons = {{"A", 1},       {"B", 2},       {"X", 3},       {"Y", 4},       {"R Paddle", 5},
                    {"L Paddle", 6}, {"Menu", 7},   {"View", 8},    {"RSB", 9},     {"LSB", 10},
                    {"Xbox", 11},   {"Gear 1", 13}, {"Gear 2", 14}, {"Gear 3", 15}, {"Gear 4", 16},
                    {"Gear 5", 17}, {"Gear 6", 18}, {"Gear R", 19}},
        .unused = {12},
        .hidButtons = 19,
        .axes = {{ProbeAxis::Steering, kUsageX, -32768, 32767, false},
                 {ProbeAxis::Throttle, kUsageY, -32768, 32767, true},
                 {ProbeAxis::Brake, kUsageRz, -32768, 32767, true},
                 {ProbeAxis::Clutch, kUsageSlider, -32768, 32767, true}},
        .hat = true,
        .gears = {{"Gear 1", "Gear 1"}, {"Gear 2", "Gear 2"}, {"Gear 3", "Gear 3"}, {"Gear 4", "Gear 4"},
                  {"Gear 5", "Gear 5"}, {"Gear 6", "Gear 6"}, {"Gear 7", ""},       {"Reverse", "Gear R"}},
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

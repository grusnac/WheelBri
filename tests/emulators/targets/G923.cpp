// SPDX-License-Identifier: GPL-3.0-or-later
// The G923 for Xbox One and PC as docs/target-g923.md describes it: the G920 (targets/G920.cpp: buttons 1-19, the
// Driving Force Shifter's gears, the hat, combined pedals, 900 degrees) with 046D:C26E's own extras: Plus, Minus, Dial
// Right, Dial Left, Dial Enter as 20-24 (24 buttons, no padding), and its axes unsigned (0..65535, centred at 32768),
// as a real Logitech wheel's (VirtualWheel::unsignedAxes). The order of 20-24 is unverified on a real G923
// (docs/target-g923.md): this checks WheelBri's spec.
#include "Targets.hpp"

namespace wheelbri::emulators {

const TargetEntry& g923Entry() {
    static const TargetEntry entry = [] {
        TargetEntry e = g920Entry();
        e.profile = "g923";
        e.buttons.insert(e.buttons.end(), {{"Plus", 20},
                                           {"Minus", 21},
                                           {"Dial Right", 22},
                                           {"Dial Left", 23},
                                           {"Dial Enter", 24}});
        e.hidButtons = 24;
        for (TargetAxis& a : e.axes) {
            a.logicalMin = 0;
            a.logicalMax = 65535;
        }
        return e;
    }();
    return entry;
}

}  // namespace wheelbri::emulators

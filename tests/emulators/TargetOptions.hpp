// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A target's options from the mapping, as runLoop sets them on the pipeline at Start (main.cpp): what PushLoopRig
// runs with and what TargetProbe reads the published report by.

#include "wheelbri/DeviceProfile.hpp"

namespace wheelbri::emulators {

struct TargetOptions {
    ButtonOrder buttonOrder = ButtonOrder::Driver;   // [buttons] order (the G25's and G27's native order)
    bool combinedPedals = false;                     // [pedals] combined (not on the RGT)
    RgtMode rgt;                                     // [tm_rgt] axes, pedal_set (the RGT only)
    bool tmxPedalsSwapped = false;                   // [tm_tmx] pedals (the TMX only)
};

}  // namespace wheelbri::emulators

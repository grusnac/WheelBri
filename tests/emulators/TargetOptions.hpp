// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A target's options from the mapping, as runLoop sets them on the pipeline at Start (Session.cpp): what PushLoopRig
// runs with and what TargetProbe reads the published report by.

#include "wheelbri/DeviceProfile.hpp"

namespace wheelbri::emulators {

struct TargetOptions {
    ButtonOrder buttonOrder = ButtonOrder::Driver;   // [buttons] order (the G25's and G27's native order)
    bool combinedPedals = false;                     // [pedals] combined (not on the RGT)
    RgtMode rgt;                                     // [tm_rgt] axes, pedal_set (the RGT only)
    bool tmxPedalsSwapped = false;                   // [tm_tmx] pedals (the TMX only)
    bool g25Sequential = false;                      // [g25] shifter = sequential (the G25 only)
    // [emulator] trueforce (the app's TrueForce switch): the state goes to the TrueForce interface too, on a target
    // that has one (VirtualWheel::trueForce: the G923).
    bool trueForce = false;
    // Start found the maker's own force feedback driver installed (makerFfbDriverInstalled): the target is presented
    // as its maker's identity (makerVirtualWheel: the RGT's real descriptor), the same report through it.
    bool makerIdentity = false;
};

}  // namespace wheelbri::emulators

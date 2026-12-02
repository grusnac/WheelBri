// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The catalogue's targets as a full test walks them (docs/plans/emulators/2x): what each Target presents to a game,
// written from its docs (docs/target-<target>.md), not from its spec, so the tests check WheelBri's spec against the
// docs. Only what the generic probe (TargetProbe) cannot derive from the spec is here. One file per target
// (targets/G920.cpp ...), listed in targetEntries().

#include "emulators/HidFields.hpp"
#include "emulators/TargetProbe.hpp"

#include <cstdint>
#include <string_view>
#include <vector>

namespace wheelbri::emulators {

// A named button and the number a game shows for it (joy.cpl: from 1, the Driver order; an accessory's from its own 1).
struct TargetButton {
    std::string_view name;
    int gameNumber = 0;
};

// An axis the game reads: its HID usage (Generic Desktop) and logical range on the wheel's report.
struct TargetAxis {
    ProbeAxis axis = ProbeAxis::Steering;
    std::uint16_t usage = 0;
    std::int32_t logicalMin = 0;
    std::int32_t logicalMax = 0;
    bool restsAtMax = false;   // a pedal released at the logical maximum, pressed down to the minimum
};

// A gear of the rig's H-pattern shifter (its "It is": kGearKinds) and the target button it presses; empty: none.
struct TargetGear {
    std::string_view rigKind;
    std::string_view targetName;
};

struct TargetEntry {
    std::string_view profile;               // makeProfile's name
    float maxRotationDeg = 0.0F;            // full lock to full lock
    std::vector<TargetButton> buttons;      // every named button, in target order
    std::vector<int> unused;                // game numbers on the wheel's report that nothing ever presses
    std::size_t hidButtons = 0;             // button fields on the wheel's report
    std::vector<TargetAxis> axes;           // on the wheel's report
    bool hat = false;                       // the D-pad as a hat
    std::vector<TargetGear> gears;          // every gear of the rig's shifter (kGearKinds), in order
    bool combinedPedals = false;            // [pedals] combined offered
};

[[nodiscard]] const TargetEntry& g920Entry();
[[nodiscard]] const TargetEntry& g923Entry();   // the G920's, with its own extras

// Every target with an entry; plans 22-25 add theirs.
[[nodiscard]] std::vector<const TargetEntry*> targetEntries();

}  // namespace wheelbri::emulators

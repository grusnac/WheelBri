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

// A named button and the number a game shows for it in each button order (gameButtonNumber).
struct TargetButton {
    std::string_view name;
    int gameNumber = 0;      // the Driver order: joy.cpl's, from 1 (an accessory's from its own 1)
    int nativeNumber = -1;   // the Native order: the app's, from 0 (joy.cpl shows it + 1); -1: no native order

    [[nodiscard]] int number(const ButtonOrder order) const {
        return order == ButtonOrder::Native ? nativeNumber : gameNumber;
    }
    // Its usage on the Button page of the HID report that carries it.
    [[nodiscard]] std::uint16_t hidUsage(const ButtonOrder order) const {
        return static_cast<std::uint16_t>(order == ButtonOrder::Native ? nativeNumber + 1 : gameNumber);
    }
};

// An axis the game reads: its HID usage (Generic Desktop) and logical range on the wheel's report.
struct TargetAxis {
    ProbeAxis axis = ProbeAxis::Steering;
    std::uint16_t usage = 0;
    std::int32_t logicalMin = 0;
    std::int32_t logicalMax = 0;
    bool restsAtMax = false;   // a pedal released at the logical maximum, pressed down to the minimum
    std::size_t nth = 0;       // which field of that usage (the G25's Slider 0 combined pedals, Slider 1 clutch)
};

// A gear of the rig's H-pattern shifter (its "It is": kGearKinds) and the target button it presses; empty: none.
struct TargetGear {
    std::string_view rigKind;
    std::string_view targetName;
};

// A core input of the rig's rim (kCoreButtonKinds: A, B, X, Y, the paddles) and the target button it auto-maps to.
struct TargetCore {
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
    std::vector<TargetCore> core;           // every core input (kCoreButtonKinds), in that order
    std::vector<ButtonOrder> orders = {ButtonOrder::Driver};   // the [buttons] orders it offers
};

// One walk of the shared checks: an entry in one of its orders.
struct TargetCase {
    const TargetEntry* entry = nullptr;
    ButtonOrder order = ButtonOrder::Driver;
};

[[nodiscard]] const TargetEntry& g920Entry();
[[nodiscard]] const TargetEntry& g923Entry();   // the G920's, with its own extras
[[nodiscard]] const TargetEntry& g25Entry();    // both button orders
[[nodiscard]] const TargetEntry& g27Entry();    // both button orders, the G25's with four more wheel buttons

// Every target with an entry; plans 22-25 add theirs.
[[nodiscard]] std::vector<const TargetEntry*> targetEntries();
// Every entry in each of its orders.
[[nodiscard]] std::vector<TargetCase> targetCases();

}  // namespace wheelbri::emulators

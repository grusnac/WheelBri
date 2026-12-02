// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The catalogue's targets as a full test walks them (docs/plans/emulators/2x): what each Target presents to a game,
// written from its docs (docs/target-<target>.md), not from its spec, so the tests check WheelBri's spec against the
// docs. Only what the generic probe (TargetProbe) cannot derive from the spec is here. One file per target
// (targets/G920.cpp ...), listed in targetEntries().

#include "emulators/HidFields.hpp"
#include "emulators/TargetProbe.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace wheelbri::emulators {

// A named button and the number a game shows for it in each button order (gameButtonNumber).
struct TargetButton {
    std::string_view name;
    int gameNumber = 0;      // the Driver order: joy.cpl's, from 1 (an accessory's from its own 1)
    int nativeNumber = -1;   // the Native order: the app's, from 0 (joy.cpl shows it + 1); -1: no native order
    // false: WheelBri's own, never on the game's report (HID, or the shim's reportedButtonCount), only in the published
    // state, which the Live view draws (the RGT's Force: IDeviceProfile::forceButton).
    bool reported = true;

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

// The maker's identity of a target (makerVirtualWheel: the RGT when Thrustmaster's driver is installed): the same
// pipeline and named buttons, read through its own descriptor (reportDescriptorFor).
struct MakerIdentity {
    std::size_t hidButtons = 0;      // button fields on its report
    std::vector<int> notOnHid;       // game numbers pressed in the report that it has no field for (the RGT's 11, 12)
    std::vector<TargetAxis> axes;    // on its report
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
    std::optional<MakerIdentity> maker = std::nullopt;   // its maker's identity, when it has one
};

// Which of a target's identities a game sees: WheelBri's own, or the maker's (TargetEntry::maker).
enum class Identity : std::uint8_t { WheelBri, Maker };

// One walk of the shared checks: an entry in one of its orders, as one of its identities.
struct TargetCase {
    const TargetEntry* entry = nullptr;
    ButtonOrder order = ButtonOrder::Driver;
    Identity identity = Identity::WheelBri;

    [[nodiscard]] bool maker() const { return identity == Identity::Maker; }
    // The identity's report: its button fields and axes.
    [[nodiscard]] std::size_t hidButtons() const { return maker() ? entry->maker->hidButtons : entry->hidButtons; }
    [[nodiscard]] const std::vector<TargetAxis>& axes() const { return maker() ? entry->maker->axes : entry->axes; }
    // Whether the identity's report has a field for that button (reported, and not one the maker's lacks).
    [[nodiscard]] bool onHid(const TargetButton& button) const;
};

[[nodiscard]] const TargetEntry& g920Entry();
[[nodiscard]] const TargetEntry& g923Entry();   // the G920's, with its own extras
[[nodiscard]] const TargetEntry& g25Entry();    // both button orders
[[nodiscard]] const TargetEntry& g27Entry();    // both button orders, the G25's with four more wheel buttons
[[nodiscard]] const TargetEntry& rgtEntry();    // the Force button, both identities (WheelBri's, the maker's)
[[nodiscard]] const TargetEntry& tmxEntry();    // the wheel's 13 buttons; the TH8A's and TSS's are their own devices

// What one of the RGT's four pedal axes carries in a mode: a pedal or lever alone; a pedal and its lever, the one
// pressed further; gas (with the right lever) and brake (with the left lever) on one axis, as combinedPedals (the
// middle at rest, gas down, brake up); or nothing (at rest, the top).
enum class RgtCarries : std::uint8_t { Brake, Throttle, Clutch, LeftLever, RightLever, BrakeOrLeft, GasOrRight, BothOnY,
                                       Rest };
// One of the RGT's modes, AXES x PEDAL SET (RgtMode), and what its pedal axes carry: Y, Rz, Slider 0, Slider 1 (the
// maker's identity's Dial), as docs/target-rgt.md "Axes" (Thrustmaster's manual) has them.
struct RgtModeRow {
    RgtMode mode;
    std::array<RgtCarries, 4> axes;
};
// All six: 2, 3, 5 axes with the levers (2 L), and with the clutch (3 P), which is always 5 axes.
[[nodiscard]] const std::vector<RgtModeRow>& rgtModes();

// Every target with an entry.
[[nodiscard]] std::vector<const TargetEntry*> targetEntries();
// Every entry in each of its orders, as each of its identities.
[[nodiscard]] std::vector<TargetCase> targetCases();

}  // namespace wheelbri::emulators

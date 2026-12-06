// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Button box personas (docs/plans/emulators/15-rig-button-box.md): plain buttons as their own USB device
// (DeviceKind::ButtonBox), nothing on them that auto-maps (no isAutoKind), so every target button they press is one the
// user maps on the Mapping tab. The user has no button box: these are not real devices. Their size is DirectInput 8's
// joystick state (DIJOYSTATE2: 128 buttons, MapperConfig::kMaxSourceButtons), so a box reaches every target button of
// every target. Plus a helper that maps the box onto every named button of a target, so a test can walk them all.

#include "emulators/RigDevice.hpp"

#include "wheelbri/DeviceProfile.hpp"
#include "wheelbri/MapperConfig.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace wheelbri::emulators {

// Not a real device: 128 buttons with nothing set in the Rig (no "It is", no name), no axes, no hat (1234:0050).
[[nodiscard]] RigDeviceSpec buttonBox();
// Not a real device: 128 buttons, each "It is" Button (kButtonMark), and a hat (1234:0051).
[[nodiscard]] RigDeviceSpec buttonBoxWithHat();
// Not a real device: buttonBox() as box `n` of many (1234:0100 + n, "Box n"), to fill a rig up to and past its limit.
[[nodiscard]] RigDeviceSpec numberedBox(std::uint16_t n);

// Which source of a target button the box becomes: the main one (MapperConfig::buttonMap / buttonDevice, the Mapping
// tab's role assignment) or the first secondary ([buttons] target_N_or: buttonSecondary[N][0]).
enum class BoxSource : std::uint8_t { Main, Secondary };

struct BoxButton {
    std::string name;     // the target's (IDeviceProfile::buttonName)
    std::size_t target;   // its target button, 0-based
    int boxButton;        // the box's button that presses it
};

// Box button n presses target button n, for every target button with a name (a gap "" is left as it is); the other
// source of each (the main one when the box is the secondary, the secondaries when it is the main one) is unmapped,
// so only the box presses it. The box gets a device number as the Mapping tab gives it (deviceNumber: the next free
// accessory slot, or its own if already there). Returns the buttons in target order. Throws std::invalid_argument
// when every accessory slot holds another device or the box has fewer buttons than the target.
std::vector<BoxButton> mapEveryTargetButton(MapperConfig& mapper, const IDeviceProfile& profile,
                                            const RigDeviceSpec& box, BoxSource source = BoxSource::Main);

}  // namespace wheelbri::emulators

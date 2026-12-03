// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A rig as a test sets it up: up to Rig::kMaxDevices devices (the wheel and its accessories, kMaxInputDevices). A
// shifter or handbrake through the base (its controls on the wheel's device) and one as its own USB device are both
// setups.

#include "RigDevice.hpp"

#include "wheelbri/Rig.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace wheelbri::emulators {

struct RigSetup {
    std::string name;
    std::vector<RigDeviceSpec> devices;
    bool allowOverLimit = false;   // one past the limit on purpose (the app must refuse it); else rig() fails the test

    // The Rig the Rig tab would have saved for it.
    [[nodiscard]] Rig rig() const;
    // Saves it as <folder>/<name>.ini (saveRig); false if it cannot be written.
    bool writeRigFile(const std::filesystem::path& folder) const;
    // The first device of that kind; null: none.
    [[nodiscard]] const RigDeviceSpec* device(DeviceKind kind) const;
};

}  // namespace wheelbri::emulators

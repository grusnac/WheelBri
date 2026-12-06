// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A rig device emulator (tests/emulators/RigDevice.hpp) plugged into the fake system the app lists (FakeDevices), so
// the real app sees it and every change made by kind ("press A") reaches it. UI side only: FakeDevices lives in
// UiFakes.cpp, which only wheelbri_ui_tests links.

#include "UiFakes.hpp"

#include "emulators/RigDevice.hpp"

#include <memory>

namespace wheelbri::service::uitest {

// Adds the device as its spec says (name, vid:pid, axes, buttons) with its state now; the app hears of it.
inline std::shared_ptr<FakeDevice> plugInto(FakeDevices& devices, const emulators::EmulatedRigDevice& device) {
    const emulators::RigDeviceSpec& spec = device.spec();
    std::shared_ptr<FakeDevice> fake = devices.add(spec.name, spec.vendorId, spec.productId, spec.axes, spec.buttons);
    devices.change(fake, [&device](FakeDevice& d) { d.raw = device.state(); });
    FakeDevices::announce();
    return fake;
}

// The device's state now, to its fake (after each set of changes).
inline void pushState(FakeDevices& devices, const std::shared_ptr<FakeDevice>& fake,
                      const emulators::EmulatedRigDevice& device) {
    devices.change(fake, [&device](FakeDevice& d) { d.raw = device.state(); });
}

}  // namespace wheelbri::service::uitest

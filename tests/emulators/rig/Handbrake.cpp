// SPDX-License-Identifier: GPL-3.0-or-later
#include "Handbrake.hpp"

#include "Pedals.hpp"

#include <stdexcept>
#include <string>

namespace wheelbri::emulators {

namespace {

constexpr std::uint16_t kMozaVendor = 0x346e;
constexpr std::uint16_t kHbpProduct = 0x001f;
constexpr std::string_view kHandbrake = "Handbrake";

}  // namespace

RigDeviceSpec hbpOverUsb() {
    RigDeviceSpec spec;
    spec.name = "HBP Handbrake";
    spec.vendorId = kMozaVendor;
    spec.productId = kHbpProduct;
    spec.kind = DeviceKind::Handbrake;
    spec.axes = 4;
    spec.buttons = 128;
    spec.controls.push_back({ControlType::Axis, 2, std::string(kHandbrake), std::string(kHandbrake), -1.0F});
    return spec;
}

RigDeviceSpec handbrakeButton() {
    RigDeviceSpec spec;
    spec.name = "Handbrake button";
    spec.vendorId = 0x1234;
    spec.productId = 0x0040;
    spec.kind = DeviceKind::Handbrake;
    spec.buttons = 1;
    spec.controls.push_back({ControlType::Button, 0, std::string(kHandbrake), std::string(kHandbrake), 0.0F});
    return spec;
}

void pull(EmulatedRigDevice& device, const float amount) {
    if (!(amount >= 0.0F && amount <= 1.0F)) {
        throw std::invalid_argument("pull amount outside 0..1: " + std::to_string(amount));
    }
    if (device.spec().control(ControlType::Axis, kHandbrake) != nullptr) {
        pedal(device, kHandbrake, amount);
        return;
    }
    if (device.spec().control(ControlType::Button, kHandbrake) == nullptr) {
        throw std::invalid_argument(device.spec().name + " has no Handbrake");
    }
    if (amount == 0.0F) {
        device.release(kHandbrake);
    } else if (amount == 1.0F) {
        device.press(kHandbrake);
    } else {
        throw std::invalid_argument("a button Handbrake is pulled 0 or 1, not " + std::to_string(amount));
    }
}

}  // namespace wheelbri::emulators

// SPDX-License-Identifier: GPL-3.0-or-later
#include "HShifter.hpp"

#include "wheelbri/DeviceProfile.hpp"

#include <stdexcept>
#include <string>

namespace wheelbri::emulators {

namespace {

constexpr std::uint16_t kMozaVendor = 0x346e;
constexpr std::uint16_t kHgpProduct = 0x001e;

RigControlSpec button(const int index, const std::string_view kind) {
    return {ControlType::Button, index, std::string(kind), std::string(kind), 0.0F};
}

}  // namespace

RigDeviceSpec hgpOverUsb() {
    RigDeviceSpec spec;
    spec.name = "HGP Shifter";
    spec.vendorId = kMozaVendor;
    spec.productId = kHgpProduct;
    spec.kind = DeviceKind::Shifter;
    spec.buttons = 12;
    spec.controls.push_back(button(4, "Reverse"));
    for (std::size_t g = 0; g < kReverseGear; ++g) {
        spec.controls.push_back(button(5 + static_cast<int>(g), kGearKinds[g]));
    }
    return spec;
}

RigDeviceSpec sixPlusReverse() {
    RigDeviceSpec spec;
    spec.name = "6 + R shifter";
    spec.vendorId = 0x1234;
    spec.productId = 0x0030;
    spec.kind = DeviceKind::Shifter;
    spec.buttons = 7;
    for (std::size_t g = 0; g < 6; ++g) spec.controls.push_back(button(static_cast<int>(g), kGearKinds[g]));
    spec.controls.push_back(button(6, "Reverse"));
    return spec;
}

void neutral(EmulatedRigDevice& shifter) {
    for (const std::string_view kind : kGearKinds) {
        if (shifter.spec().control(ControlType::Button, kind) != nullptr) shifter.release(kind);
    }
}

void shiftTo(EmulatedRigDevice& shifter, const std::string_view gear) {
    if (shifter.spec().control(ControlType::Button, gear) == nullptr) {
        throw std::invalid_argument(shifter.spec().name + " has no " + std::string(gear));
    }
    neutral(shifter);
    shifter.press(gear);
}

}  // namespace wheelbri::emulators

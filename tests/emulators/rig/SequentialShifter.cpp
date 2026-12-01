// SPDX-License-Identifier: GPL-3.0-or-later
#include "SequentialShifter.hpp"

#include "WheelBase.hpp"

#include <stdexcept>
#include <string>
#include <string_view>

namespace wheelbri::emulators {

namespace {

constexpr std::uint16_t kTestVendor = 0x1234;

RigControlSpec button(const int index, const std::string_view kind) {
    return {ControlType::Button, index, std::string(kind), std::string(kind), 0.0F};
}

std::uint64_t tap(EmulatedRigDevice& shifter, EmulatedPushDevice& push, const std::string_view kind,
                  const std::uint64_t atNs, const std::uint64_t holdNs) {
    if (shifter.spec().control(ControlType::Button, kind) == nullptr) {
        throw std::invalid_argument(shifter.spec().name + " has no " + std::string(kind));
    }
    shifter.press(kind);
    shifter.toPushDevice(push, atNs);
    shifter.release(kind);
    shifter.toPushDevice(push, atNs + holdNs);
    return atNs + holdNs;
}

}  // namespace

RigDeviceSpec sequentialOverUsb() {
    RigDeviceSpec spec;
    spec.name = "Sequential shifter";
    spec.vendorId = kTestVendor;
    spec.productId = 0x0031;
    spec.kind = DeviceKind::Shifter;
    spec.buttons = 2;
    spec.controls = {button(0, "Shift up"), button(1, "Shift down")};
    return spec;
}

RigDeviceSpec sequentialThroughBase() {
    RigDeviceSpec spec;
    spec.name = "Sequential base";
    spec.vendorId = kTestVendor;
    spec.productId = 0x0013;
    spec.kind = DeviceKind::Wheel;
    spec.rotationDeg = kDefaultRotationDeg;
    spec.axes = 1;
    spec.buttons = 2;
    spec.controls = {{ControlType::Axis, 0, "Steering", "Wheel", 0.0F}, button(0, "Shift up"),
                     button(1, "Shift down")};
    return spec;
}

std::uint64_t up(EmulatedRigDevice& shifter, EmulatedPushDevice& push, const std::uint64_t atNs,
                 const std::uint64_t holdNs) {
    return tap(shifter, push, "Shift up", atNs, holdNs);
}

std::uint64_t down(EmulatedRigDevice& shifter, EmulatedPushDevice& push, const std::uint64_t atNs,
                   const std::uint64_t holdNs) {
    return tap(shifter, push, "Shift down", atNs, holdNs);
}

}  // namespace wheelbri::emulators

// SPDX-License-Identifier: GPL-3.0-or-later
#include "WheelBase.hpp"

#include "wheelbri/MapperConfig.hpp"

#include <stdexcept>

namespace wheelbri::emulators {

namespace {

// The R3's id and counts as Windows reports them (the shim's GetCapabilities, 2026-11-01: axes=8 buttons=128 povs=1).
constexpr std::uint16_t kMozaVendor = 0x346e;
constexpr std::uint16_t kR3Product = 0x0005;
constexpr int kR3Axes = 8;
constexpr int kR3Buttons = 128;

RigControlSpec axis(const int index, const char* const kind, const char* const label, const float rest) {
    return {ControlType::Axis, index, kind, label, rest};
}
RigControlSpec button(const int index, const char* const kind, const char* const label) {
    return {ControlType::Button, index, kind, label, 0.0F};
}

}  // namespace

RigDeviceSpec r3Alone() {
    RigDeviceSpec spec;
    spec.name = "Moza R3";
    spec.vendorId = kMozaVendor;
    spec.productId = kR3Product;
    spec.kind = DeviceKind::Wheel;
    spec.axes = kR3Axes;
    spec.buttons = kR3Buttons;
    spec.hat = true;
    spec.rotationDeg = kDefaultRotationDeg;
    spec.controls = {
        axis(0, "Steering", "Steering", 0.0F),
        button(0, "A", "A"),
        button(1, "B", "B"),
        button(2, "X", "X"),
        button(3, "Y", "Y"),
        button(4, "D Up", "D UP"),
        button(5, "D Right", "D RIGHT"),
        button(6, "D Down", "D DOWN"),
        button(7, "D Left", "D LEFT"),
        button(12, "L Paddle", "L PADDLE"),
        button(13, "R Paddle", "R PADDLE"),
        button(18, "Button", "N"),
        button(19, "Button", "WIP"),
        button(20, "Button", "FL"),
        button(21, "Button", "CAM"),
        button(22, "Button", "RADIO"),
        button(23, "Button", "S1"),
        button(24, "Button", "HOME"),
        button(31, "Button", "P"),
        button(32, "Button", "BOX"),
        button(33, "Button", "PL"),
        button(34, "Button", "R"),
        button(35, "Button", "START"),
        button(36, "Button", "S2"),
        button(37, "Menu", "MENU"),
    };
    return spec;
}

RigDeviceSpec r3ThroughBase() {
    RigDeviceSpec spec = r3Alone();
    // Where a pedal or the handbrake rests is the emulator's choice (the Rig file does not say): at -1, as the generic
    // wheel's; which way it reads is the Mapping tab's Invert, never the Rig's.
    spec.controls.insert(spec.controls.end(), {
        axis(2, "Throttle", "Throttle", -1.0F),
        axis(5, "Brake", "Brake", -1.0F),
        axis(6, "Clutch", "Clutch", -1.0F),
        axis(7, "Handbrake", "Handbrake", -1.0F),
        button(112, "Reverse", "Reverse"),
        button(113, "Gear 1", "Gear 1"),
        button(114, "Gear 2", "Gear 2"),
        button(115, "Gear 3", "Gear 3"),
        button(116, "Gear 4", "Gear 4"),
        button(117, "Gear 5", "Gear 5"),
        button(118, "Gear 6", "Gear 6"),
        button(119, "Gear 7", "Gear 7"),
    });
    return spec;
}

RigDeviceSpec dpadAsButtons() {
    RigDeviceSpec spec;
    spec.name = "D-pad buttons rim";
    spec.vendorId = 0x1234;
    spec.productId = 0x0010;
    spec.kind = DeviceKind::Wheel;
    spec.rotationDeg = kDefaultRotationDeg;
    spec.axes = 1;
    spec.buttons = 4;
    spec.controls = {
        axis(0, "Steering", "Wheel", 0.0F),
        button(0, "D Up", ""),
        button(1, "D Right", ""),
        button(2, "D Down", ""),
        button(3, "D Left", ""),
    };
    return spec;
}

RigDeviceSpec bareBase() {
    RigDeviceSpec spec;
    spec.name = "Bare base";
    spec.vendorId = 0x1234;
    spec.productId = 0x0011;
    spec.kind = DeviceKind::Wheel;
    spec.rotationDeg = kDefaultRotationDeg;
    spec.axes = 1;
    spec.controls = {axis(0, "Steering", "Wheel", 0.0F)};
    return spec;
}

RigDeviceSpec fullRim128() {
    RigDeviceSpec spec;
    spec.name = "Full rim";
    spec.vendorId = 0x1234;
    spec.productId = 0x0012;
    spec.kind = DeviceKind::Wheel;
    spec.rotationDeg = kDefaultRotationDeg;
    spec.axes = 1;
    spec.buttons = static_cast<int>(MapperConfig::kMaxSourceButtons);
    spec.hat = true;
    spec.controls = {
        axis(0, "Steering", "Wheel", 0.0F),
        button(0, "A", ""),
        button(1, "B", ""),
        button(2, "X", ""),
        button(3, "Y", ""),
        button(4, "L Paddle", ""),
        button(5, "R Paddle", ""),
        button(6, "Menu", ""),
        button(7, "View", ""),
        button(8, "RSB", ""),
        button(9, "LSB", ""),
        button(10, "Xbox", ""),
        button(static_cast<int>(MapperConfig::kMaxSourceButtons) - 1, "Button", "Last"),
        {ControlType::Hat, 0, "", "D-pad", 0.0F},
    };
    return spec;
}

void turn(EmulatedRigDevice& wheel, const float fraction) { wheel.move("Steering", fraction); }

void turnDeg(EmulatedRigDevice& wheel, const float degrees) {
    const float rotation = wheel.spec().rotationDeg;
    if (rotation <= 0.0F) throw std::invalid_argument(wheel.spec().name + ": no rotation set");
    const float half = rotation / 2.0F;
    if (degrees < -half || degrees > half) throw std::invalid_argument(wheel.spec().name + ": past its lock");
    turn(wheel, degrees / half);
}

void sweep(EmulatedRigDevice& wheel, EmulatedPushDevice& push, const float from, const float to,
           const std::uint64_t atNs, const std::uint64_t overNs, const std::uint64_t stepNs) {
    if (stepNs == 0) throw std::invalid_argument("sweep: a step of 0");
    for (std::uint64_t t = 0; t < overNs; t += stepNs) {
        const float done = static_cast<float>(static_cast<double>(t) / static_cast<double>(overNs));
        turn(wheel, from + (to - from) * done);
        wheel.toPushDevice(push, atNs + t);
    }
    turn(wheel, to);
    wheel.toPushDevice(push, atNs + overNs);
}

}  // namespace wheelbri::emulators

// SPDX-License-Identifier: GPL-3.0-or-later
#include "Pedals.hpp"

#include "WheelBase.hpp"

#include <stdexcept>
#include <string>

namespace wheelbri::emulators {

namespace {

RigControlSpec axis(const int index, const char* const kind, const char* const label, const float rest) {
    return {ControlType::Axis, index, kind, label, rest};
}

RigDeviceSpec usbPedalSet(const char* const name, const std::uint16_t productId, const float rest, const bool clutch) {
    RigDeviceSpec spec;
    spec.name = name;
    spec.vendorId = 0x1234;
    spec.productId = productId;
    spec.kind = DeviceKind::Pedals;
    spec.axes = clutch ? 3 : 2;
    spec.controls = {axis(0, "Throttle", "Throttle", rest), axis(1, "Brake", "Brake", rest)};
    if (clutch) spec.controls.push_back(axis(2, "Clutch", "Clutch", rest));
    return spec;
}

}  // namespace

RigDeviceSpec mozaPedalsThroughBase() {
    RigDeviceSpec spec = r3Alone();
    spec.name = "Moza R3 + pedals";
    spec.controls.insert(spec.controls.end(), {
        axis(2, "Throttle", "Throttle", -1.0F),
        axis(5, "Brake", "Brake", -1.0F),
        axis(6, "Clutch", "Clutch", -1.0F),
    });
    return spec;
}

RigDeviceSpec usbPedals() { return usbPedalSet("USB pedals", 0x0020, -1.0F, true); }
RigDeviceSpec twoPedals() { return usbPedalSet("Two pedals", 0x0021, -1.0F, false); }
RigDeviceSpec restHighPedals() { return usbPedalSet("Rest high pedals", 0x0022, 1.0F, true); }

void pedal(EmulatedRigDevice& device, const std::string_view kind, const float amount) {
    if (!(amount >= 0.0F && amount <= 1.0F)) {
        throw std::invalid_argument("pedal amount outside 0..1: " + std::to_string(amount));
    }
    const RigControlSpec* const control = device.spec().control(ControlType::Axis, kind);
    if (control == nullptr) throw std::invalid_argument(device.spec().name + " has no " + std::string(kind));
    const float travel = 2.0F * amount;
    device.move(kind, control->rest > 0.0F ? control->rest - travel : control->rest + travel);
}

void pressAll(EmulatedRigDevice& device, const float throttle, const float brake, const float clutch) {
    const auto one = [&](const std::string_view kind, const float amount) {
        if (amount == 0.0F && device.spec().control(ControlType::Axis, kind) == nullptr) return;
        pedal(device, kind, amount);
    };
    one("Throttle", throttle);
    one("Brake", brake);
    one("Clutch", clutch);
}

}  // namespace wheelbri::emulators

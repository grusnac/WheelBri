// SPDX-License-Identifier: GPL-3.0-or-later
#include "Catalogue.hpp"

#include "rig/ButtonBox.hpp"
#include "rig/HShifter.hpp"
#include "rig/Handbrake.hpp"
#include "rig/Pedals.hpp"
#include "rig/SequentialShifter.hpp"
#include "rig/WheelBase.hpp"

#include "wheelbri/AutoMap.hpp"
#include "wheelbri/DeviceProfile.hpp"
#include "wheelbri/EmulatorConfig.hpp"

#include <memory>
#include <stdexcept>
#include <string>

namespace wheelbri::emulators {

RigDeviceSpec genericWheel() {
    RigDeviceSpec spec;
    spec.name = "Generic wheel";
    spec.vendorId = 0x1234;
    spec.productId = 0x0001;
    spec.kind = DeviceKind::Wheel;
    spec.axes = 8;
    spec.buttons = 32;
    spec.hat = true;
    spec.controls = {
        {ControlType::Axis, 0, "Steering", "Wheel", 0.0F},
        {ControlType::Axis, 1, "Throttle", "Gas", -1.0F},
        {ControlType::Axis, 2, "Brake", "Brake", -1.0F},
        {ControlType::Axis, 3, "Clutch", "Clutch", -1.0F},
        {ControlType::Button, 0, "A", "", 0.0F},
        {ControlType::Button, 1, "B", "", 0.0F},
        {ControlType::Button, 2, "X", "", 0.0F},
        {ControlType::Button, 3, "Y", "", 0.0F},
        {ControlType::Button, 4, "L Paddle", "", 0.0F},
        {ControlType::Button, 5, "R Paddle", "", 0.0F},
        {ControlType::Hat, 0, "", "D-pad", 0.0F},
    };
    return spec;
}

std::vector<RigDeviceSpec> personas() {
    return {genericWheel(), r3Alone(),   r3ThroughBase(), dpadAsButtons(),  bareBase(),
            fullRim128(),   usbPedals(), twoPedals(),     restHighPedals(), mozaPedalsThroughBase(),
            hgpOverUsb(),   sixPlusReverse(), sequentialOverUsb(), sequentialThroughBase(), hbpOverUsb(),
            handbrakeButton(), buttonBox(), buttonBoxWithHat()};
}

std::vector<RigSetup> setups() {
    return {
        {"R3 + USB pedals", {r3Alone(), usbPedals()}},
        {"R3 + two pedals", {r3Alone(), twoPedals()}},
        {"R3 + rest high pedals", {r3Alone(), restHighPedals()}},
        {"R3 + HGP over USB", {r3Alone(), hgpOverUsb()}},
        {"R3 + 6 + R", {r3Alone(), sixPlusReverse()}},
        {"R3 + sequential over USB", {r3Alone(), sequentialOverUsb()}},
        {"R3 + HBP over USB", {r3Alone(), hbpOverUsb()}},
        {"R3 + handbrake button", {r3Alone(), handbrakeButton()}},
        {"R3 + button box", {r3Alone(), buttonBox()}},
        {"R3 + button box with hat", {r3Alone(), buttonBoxWithHat()}},
    };
}

MapperConfig autoMapped(const RigSetup& setup, const std::string_view profileName) {
    EmulatorConfig config;
    config.targetProfile = std::string(profileName);
    config.fromRig = true;
    config.autoInputs.axes.fill(true);
    config.autoInputs.hat.fill(true);
    config.autoInputs.buttons.fill(true);
    (void)applyRig(config, setup.rig());
    return config.mapper;
}

void mapRigButton(MapperConfig& mapper, const RigSetup& setup, const std::string_view kind,
                  const std::string_view profileName, const std::string_view targetName) {
    std::size_t d = 0;
    while (d < setup.devices.size() && setup.devices[d].control(ControlType::Button, kind) == nullptr) ++d;
    if (d == setup.devices.size()) throw std::invalid_argument(setup.name + " has no " + std::string(kind));
    const RigDeviceSpec& spec = setup.devices[d];
    const std::unique_ptr<IDeviceProfile> profile = makeProfile(profileName);
    std::size_t to = 0;
    while (to < profile->buttonCount() && profile->buttonName(to) != targetName) ++to;
    if (targetName.empty() || to == profile->buttonCount()) {
        throw std::invalid_argument(std::string(profileName) + " has no button " + std::string(targetName));
    }
    int device = 0;
    if (d > 0) {
        std::size_t slot = 0;
        while (slot < mapper.accessories.size() && !mapper.accessories[slot].empty() &&
               !(mapper.accessories[slot] == spec.id())) {
            ++slot;
        }
        if (slot != d - 1) throw std::invalid_argument(spec.name + ": its slot is not its place in " + setup.name);
        mapper.accessories[slot] = spec.id();
        device = static_cast<int>(slot) + 1;
    }
    mapper.buttonMap[to] = spec.control(ControlType::Button, kind)->index;
    mapper.buttonDevice[to] = device;
}

}  // namespace wheelbri::emulators

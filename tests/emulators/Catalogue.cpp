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

RigSetup separateUsb() { return {"S1 separate USB", {r3Alone(), usbPedals(), hbpOverUsb(), hgpOverUsb()}}; }

RigSetup throughTheBase() { return {"S2 through the base", {r3ThroughBase()}}; }

RigSetup sequentialAndBox() {
    return {"S3 sequential and box", {r3Alone(), usbPedals(), sequentialOverUsb(), buttonBox()}};
}

RigSetup minimal() { return {"S4 minimal", {genericWheel()}}; }

RigSetup fullRig() {
    return {"S5 full rig",
            {r3Alone(), usbPedals(), hbpOverUsb(), hgpOverUsb(), sequentialOverUsb(), buttonBox(), buttonBoxWithHat()}};
}

RigSetup r3AndBoxes(const std::size_t count) {
    RigSetup setup{"R3 + " + std::to_string(count) + " boxes", {r3Alone()}, true};
    for (std::size_t n = 1; n <= count; ++n) setup.devices.push_back(numberedBox(static_cast<std::uint16_t>(n)));
    return setup;
}

RigSetup tooMany() {
    RigSetup setup = r3AndBoxes(Rig::kMaxDevices);
    setup.name = "S6 too many";
    return setup;
}

std::vector<RigSetup> matrixSetups() {
    return {separateUsb(), throughTheBase(), sequentialAndBox(), minimal(), fullRig(), tooMany()};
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

namespace {

// The mapping's device number for setup device `d` (0: the wheel), its accessory slot set as the Mapping tab writes it:
// the one with its id, else the first free; the loop reads accessories in the setup's order, so the slot must be its
// place. Throws std::invalid_argument when it is not.
int deviceSlot(MapperConfig& mapper, const RigSetup& setup, const std::size_t d) {
    if (d == 0) return 0;
    const RigDeviceSpec& spec = setup.devices[d];
    std::size_t slot = 0;
    while (slot < mapper.accessories.size() && !mapper.accessories[slot].empty() &&
           !(mapper.accessories[slot] == spec.id())) {
        ++slot;
    }
    if (slot != d - 1) throw std::invalid_argument(spec.name + ": its slot is not its place in " + setup.name);
    mapper.accessories[slot] = spec.id();
    return static_cast<int>(slot) + 1;
}

}  // namespace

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
    const int device = deviceSlot(mapper, setup, d);
    mapper.buttonMap[to] = spec.control(ControlType::Button, kind)->index;
    mapper.buttonDevice[to] = device;
}

PedalConfig mapRigAxis(MapperConfig& mapper, const RigSetup& setup, const std::size_t device,
                       const std::string_view kind) {
    if (device >= setup.devices.size()) {
        throw std::invalid_argument(setup.name + " has no device " + std::to_string(device));
    }
    const RigControlSpec* const axis = setup.devices[device].control(ControlType::Axis, kind);
    if (axis == nullptr) {
        throw std::invalid_argument(setup.devices[device].name + " has no axis " + std::string(kind));
    }
    PedalConfig pedal;
    pedal.sourceDevice = deviceSlot(mapper, setup, device);
    pedal.sourceAxis = axis->index;
    return pedal;
}

}  // namespace wheelbri::emulators

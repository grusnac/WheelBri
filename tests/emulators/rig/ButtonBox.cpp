// SPDX-License-Identifier: GPL-3.0-or-later
#include "ButtonBox.hpp"

#include "wheelbri/MappingEdit.hpp"

#include <optional>
#include <stdexcept>
#include <string_view>

namespace wheelbri::emulators {

namespace {

constexpr int kDirectInputButtons = 128;   // DIJOYSTATE2::rgbButtons
static_assert(kDirectInputButtons == static_cast<int>(MapperConfig::kMaxSourceButtons));

RigDeviceSpec box(const char* const name, const std::uint16_t productId) {
    RigDeviceSpec spec;
    spec.name = name;
    spec.vendorId = 0x1234;
    spec.productId = productId;
    spec.kind = DeviceKind::ButtonBox;
    spec.buttons = kDirectInputButtons;
    return spec;
}

}  // namespace

RigDeviceSpec buttonBox() { return box("Button box", 0x0050); }

RigDeviceSpec numberedBox(const std::uint16_t n) {
    RigDeviceSpec spec = box("", static_cast<std::uint16_t>(0x0100 + n));
    spec.name = "Box " + std::to_string(n);
    return spec;
}

RigDeviceSpec buttonBoxWithHat() {
    RigDeviceSpec spec = box("Button box with hat", 0x0051);
    spec.hat = true;
    for (int b = 0; b < spec.buttons; ++b) {
        spec.controls.push_back({ControlType::Button, b, std::string(kButtonMark), "", 0.0F});
    }
    spec.controls.push_back({ControlType::Hat, 0, "", "Hat", 0.0F});
    return spec;
}

std::vector<BoxButton> mapEveryTargetButton(MapperConfig& mapper, const IDeviceProfile& profile,
                                            const RigDeviceSpec& box, const BoxSource source) {
    const std::size_t count = profile.buttonCount();
    if (static_cast<int>(count) > box.buttons) {
        throw std::invalid_argument(box.name + " has " + std::to_string(box.buttons) + " buttons, the target " +
                                    std::to_string(count));
    }
    const std::optional<int> device = deviceNumber(mapper, box.id());
    if (!device) throw std::invalid_argument(box.name + ": every accessory slot holds another device");
    std::vector<BoxButton> mapped;
    for (std::size_t t = 0; t < count && t < MapperConfig::kMaxTargetButtons; ++t) {
        const std::string_view name = profile.buttonName(t);
        if (name.empty()) continue;
        const int b = static_cast<int>(t);
        mapper.buttonSecondary[t] = {};
        if (source == BoxSource::Main) {
            mapper.buttonMap[t] = b;
            mapper.buttonDevice[t] = *device;
        } else {
            mapper.buttonMap[t] = kUnmapped;
            mapper.buttonDevice[t] = 0;
            ButtonSource& secondary = mapper.buttonSecondary[t][0];
            secondary.device = *device;
            secondary.index = b;
        }
        mapped.push_back({std::string(name), t, b});
    }
    return mapped;
}

}  // namespace wheelbri::emulators

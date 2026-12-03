// SPDX-License-Identifier: GPL-3.0-or-later
#include "TargetProbe.hpp"

#include <stdexcept>

namespace wheelbri::emulators {

DeviceProfileSpec targetSpec(const std::string_view profileName) {
    if (profileName == "g920") return g920Spec();
    if (profileName == "g923") return g923Spec();
    if (profileName == "g25") return g25Spec();
    if (profileName == "g27") return g27Spec();
    if (profileName == "tm_rgt") return rgtSpec();
    if (profileName == "tm_tmx") return tmxSpec();
    throw std::invalid_argument("unknown target profile: " + std::string(profileName));
}

TargetProbe::TargetProbe(const std::string_view profileName, const TargetOptions options)
    : name_(profileName), options_(options), spec_(targetSpec(profileName)), profile_(spec_),
      wheel_(options.makerIdentity ? makerVirtualWheel(profileName) : virtualWheel(profileName)) {
    if (wheel_ == nullptr) {
        const std::string what = options.makerIdentity ? "no maker's identity for " : "no virtual wheel for ";
        throw std::invalid_argument(what + name_);
    }
    fields_ = inputFields(reportDescriptorFor(*wheel_));
}

std::optional<std::size_t> TargetProbe::buttonIndex(const std::string_view name) const {
    if (name.empty()) return std::nullopt;
    for (std::size_t i = 0; i < profile_.buttonCount(); ++i) {
        if (profile_.buttonName(i) == name) return i;
    }
    return std::nullopt;
}

std::size_t TargetProbe::indexOf(const std::string_view name) const {
    if (const std::optional<std::size_t> index = buttonIndex(name)) return *index;
    throw std::invalid_argument(name_ + " has no button " + std::string(name));
}

bool TargetProbe::pressed(const std::string_view name) const {
    const std::size_t index = indexOf(name);
    if (const std::optional<Accessory> accessory = accessoryOf(profile_, index)) {
        return ((accessoryButtons(*accessory, report_.buttons) >> (index - accessory->firstButton)) & 1U) != 0;
    }
    const std::uint32_t bit = 1U << index;
    const bool native = options_.buttonOrder == ButtonOrder::Native && profile_.hasNativeButtonOrder();
    return (report_.buttons & (native ? profile_.nativeButtons(bit) : bit)) != 0;
}

std::string_view TargetProbe::coreName(const CoreButton button) const {
    const int index = profile_.coreButton(button);
    return index < 0 ? std::string_view() : profile_.buttonName(static_cast<std::size_t>(index));
}

int TargetProbe::gameNumber(const std::string_view name) const {
    return gameButtonNumber(profile_, options_.buttonOrder, indexOf(name));
}

float TargetProbe::axis(const ProbeAxis axis) const {
    const auto fraction = [](const AxisRange& range, const std::int32_t value) {
        const double span = static_cast<double>(range.max) - static_cast<double>(range.min);
        return span > 0 ? static_cast<float>((static_cast<double>(value) - range.min) / span) : 0.0F;
    };
    const auto pedal = [&](const std::int32_t value) {
        const float f = fraction(spec_.pedalRange, value);
        return spec_.pedalsReleasedAtMax ? 1.0F - f : f;
    };
    switch (axis) {
        case ProbeAxis::Steering: return fraction(spec_.steeringRange, report_.steering);
        case ProbeAxis::Throttle: return pedal(report_.throttle);
        case ProbeAxis::Brake: return pedal(report_.brake);
        case ProbeAxis::Clutch: return pedal(report_.clutch);
        case ProbeAxis::Handbrake: return pedal(report_.handbrake);
        case ProbeAxis::LeftLever: return pedal(report_.leftLever);
        case ProbeAxis::RightLever: return pedal(report_.rightLever);
        case ProbeAxis::Combined: return fraction(spec_.pedalRange, report_.combined);
    }
    return 0.0F;
}

InputReport TargetProbe::hid() const { return packInputFor(*wheel_, report_); }

std::optional<std::int64_t> TargetProbe::hidValue(const std::uint16_t usagePage, const std::uint16_t usage,
                                                  const std::size_t nth) const {
    const HidField* const field = findField(fields_, usagePage, usage, nth);
    if (field == nullptr) return std::nullopt;
    const InputReport report = hid();
    return readField(*field, report.view());
}

const VirtualAccessory& TargetProbe::accessory(const std::string_view name) const {
    for (const VirtualAccessory* const a : virtualAccessoriesOf(name_)) {
        if (a->name == name) return *a;
    }
    throw std::invalid_argument(name_ + " has no accessory " + std::string(name));
}

std::array<std::uint8_t, kAccessoryInputReportSize> TargetProbe::accessoryHid(const std::string_view name) const {
    return packAccessoryInput(accessory(name), report_);
}

std::vector<HidField> TargetProbe::accessoryFields(const std::string_view name) const {
    return inputFields(accessoryReportDescriptor(accessory(name)));
}

float TargetProbe::accessoryLever(const std::string_view name) const {
    if (!accessory(name).handbrake) throw std::invalid_argument(std::string(name) + " has no lever");
    const std::vector<HidField> fields = accessoryFields(name);
    const HidField* const y = findField(fields, kPageGenericDesktop, kUsageY);
    if (y == nullptr) throw std::invalid_argument(std::string(name) + " has no Y");
    const auto report = accessoryHid(name);
    const std::optional<std::int64_t> value = readField(*y, report);
    if (!value) throw std::invalid_argument(std::string(name) + "'s report has no Y");
    return static_cast<float>(1.0 - fractionOf(*y, *value));
}

}  // namespace wheelbri::emulators

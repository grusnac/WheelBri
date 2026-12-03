// SPDX-License-Identifier: GPL-3.0-or-later
#include "RigDevice.hpp"

#include "RigSetup.hpp"

#include "wheelbri/MapperConfig.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <stdexcept>

namespace wheelbri::emulators {

namespace {

template <std::size_t N>
bool listed(const std::array<std::string_view, N>& names, const std::string_view kind) {
    return std::find(names.begin(), names.end(), kind) != names.end();
}

std::string where(const RigDeviceSpec& spec, const RigControlSpec& control) {
    const char* const type = control.type == ControlType::Axis ? "axis" : control.type == ControlType::Button ? "button"
                                                                                                             : "hat";
    return spec.name + ": " + type + " " + std::to_string(control.index) + " (" + control.kind + ")";
}

void check(const RigDeviceSpec& spec) {
    if (spec.axes < 0 || spec.axes > static_cast<int>(RawInputState::kMaxAxes)) {
        throw std::invalid_argument(spec.name + ": at most 8 axes");
    }
    if (spec.buttons < 0 || spec.buttons > static_cast<int>(MapperConfig::kMaxSourceButtons)) {
        throw std::invalid_argument(spec.name + ": at most 128 buttons");
    }
    for (std::size_t i = 0; i < spec.controls.size(); ++i) {
        const RigControlSpec& c = spec.controls[i];
        switch (c.type) {
            case ControlType::Axis:
                if (c.index < 0 || c.index >= spec.axes) throw std::invalid_argument(where(spec, c) + ": no such axis");
                if (!c.kind.empty() && !listed(kAxisNames, c.kind)) {
                    throw std::invalid_argument(where(spec, c) + ": not an axis kind (kAxisNames)");
                }
                if (c.rest < -1.0F || c.rest > 1.0F) throw std::invalid_argument(where(spec, c) + ": rest past -1..1");
                break;
            case ControlType::Button:
                if (c.index < 0 || c.index >= spec.buttons) {
                    throw std::invalid_argument(where(spec, c) + ": no such button");
                }
                if (!c.kind.empty() && !listed(kButtonNames, c.kind)) {
                    throw std::invalid_argument(where(spec, c) + ": not a button kind (kButtonNames)");
                }
                break;
            case ControlType::Hat:
                if (!spec.hat || !c.kind.empty()) throw std::invalid_argument(where(spec, c) + ": a hat has no kind");
                break;
        }
        for (std::size_t j = 0; j < i; ++j) {
            const RigControlSpec& o = spec.controls[j];
            if (o.type == c.type && o.index == c.index) throw std::invalid_argument(where(spec, c) + ": twice");
            if (o.type == c.type && !c.kind.empty() && o.kind == c.kind && c.kind != kButtonMark &&
                c.kind != "Axis") {
                throw std::invalid_argument(where(spec, c) + ": its kind is on another control too");
            }
        }
    }
}

}  // namespace

const RigControlSpec* RigDeviceSpec::control(const ControlType type, const std::string_view kind) const {
    for (const RigControlSpec& c : controls) {
        if (c.type == type && c.kind == kind) return &c;
    }
    return nullptr;
}

RigDevice toRigDevice(const RigDeviceSpec& spec) {
    RigDevice device;
    device.name = spec.name;
    device.id = spec.id();
    device.kind = spec.kind;
    for (const RigControlSpec& c : spec.controls) {
        const auto at = static_cast<std::size_t>(c.index);
        if (c.type == ControlType::Axis) device.axes[at] = RigControl{c.label, c.kind};
        if (c.type == ControlType::Button) device.buttons[at] = RigControl{c.label, c.kind};
    }
    return device;
}

EmulatedRigDevice::EmulatedRigDevice(RigDeviceSpec spec) : spec_(std::move(spec)) {
    check(spec_);
    rest();
}

const RigControlSpec& EmulatedRigDevice::find(const ControlType type, const std::string_view kind) const {
    if (const RigControlSpec* const c = spec_.control(type, kind)) return *c;
    throw std::invalid_argument(spec_.name + ": no " + (type == ControlType::Axis ? "axis" : "button") + " is " +
                                std::string(kind));
}

void EmulatedRigDevice::press(const std::string_view kind) { pressIndex(find(ControlType::Button, kind).index); }
void EmulatedRigDevice::release(const std::string_view kind) { releaseIndex(find(ControlType::Button, kind).index); }
void EmulatedRigDevice::move(const std::string_view kind, const float raw) {
    moveIndex(find(ControlType::Axis, kind).index, raw);
}

void EmulatedRigDevice::hat(const std::int8_t direction) {
    if (!spec_.hat) throw std::invalid_argument(spec_.name + ": no hat");
    if (direction != kHatCentered && (direction < 0 || direction > 7)) throw std::invalid_argument("hat: -1 or 0..7");
    state_.hat = direction;
}

void EmulatedRigDevice::pressIndex(const int button) {
    if (button < 0 || button >= spec_.buttons) throw std::invalid_argument(spec_.name + ": no such button");
    state_.buttons.set(button, true);
}

void EmulatedRigDevice::releaseIndex(const int button) {
    if (button < 0 || button >= spec_.buttons) throw std::invalid_argument(spec_.name + ": no such button");
    state_.buttons.set(button, false);
}

void EmulatedRigDevice::moveIndex(const int axis, const float raw) {
    if (axis < 0 || axis >= spec_.axes) throw std::invalid_argument(spec_.name + ": no such axis");
    if (raw < -1.0F || raw > 1.0F) throw std::invalid_argument(spec_.name + ": an axis is -1..1");
    state_.axes[static_cast<std::size_t>(axis)] = raw;
}

void EmulatedRigDevice::rest() {
    state_ = RawInputState{};
    for (const RigControlSpec& c : spec_.controls) {
        if (c.type == ControlType::Axis) state_.axes[static_cast<std::size_t>(c.index)] = c.rest;
    }
}

void EmulatedRigDevice::toPushDevice(EmulatedPushDevice& device, const std::uint64_t atNs) const {
    device.setState(atNs, state_);
}

// --- RigSetup ---

Rig RigSetup::rig() const {
    if (devices.size() > Rig::kMaxDevices && !allowOverLimit) {
        ADD_FAILURE() << "rig setup '" << name << "' has " << devices.size() << " devices: at most "
                      << Rig::kMaxDevices << " (set allowOverLimit to test one more)";
    }
    Rig rig;
    for (const RigDeviceSpec& spec : devices) rig.devices.push_back(toRigDevice(spec));
    return rig;
}

bool RigSetup::writeRigFile(const std::filesystem::path& folder) const { return saveRig(folder, name, rig()); }

const RigDeviceSpec* RigSetup::device(const DeviceKind kind) const {
    for (const RigDeviceSpec& spec : devices) {
        if (spec.kind == kind) return &spec;
    }
    return nullptr;
}

}  // namespace wheelbri::emulators

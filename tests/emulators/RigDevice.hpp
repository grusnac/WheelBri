// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A device WheelBri reads (the rig's wheel base or an accessory), described as data, and an emulator of it that a test
// drives by what each control is (the Rig tab's "It is": press("Gear 3"), move("Throttle", 1)), not by numbers.
// The same state feeds PushLoopRig (an EmulatedPushDevice: the real loop on a virtual clock) and, on the UI side,
// FakeDevices (tests/ui/RigFakes.hpp: the real app). A Persona is one such spec (Catalogue.hpp): a fixture, not a
// product WheelBri knows; WheelBri only sees axes, buttons and what each "is".

#include "PushEmulators.hpp"

#include "wheelbri/DeviceLabels.hpp"
#include "wheelbri/Rig.hpp"
#include "wheelbri/WheelState.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace wheelbri::emulators {

enum class ControlType : std::uint8_t { Axis, Button, Hat };

struct RigControlSpec {
    ControlType type = ControlType::Button;
    int index = 0;        // the axis or button number as the OS reports it (0-based); 0 for the hat
    std::string kind;     // "It is": one of kAxisNames (an axis) or kButtonNames (a button); empty for the hat
    std::string label;    // what it says on the device; empty: the app shows its kind
    float rest = 0.0F;    // an axis' raw value at rest (-1..1, as RawInputState): -1 for a pedal released at one end
};

struct RigDeviceSpec {
    std::string name;
    std::uint16_t vendorId = 0;
    std::uint16_t productId = 0;
    DeviceKind kind = DeviceKind::Other;
    int axes = 0;      // at most RawInputState::kMaxAxes
    int buttons = 0;   // at most MapperConfig::kMaxSourceButtons
    bool hat = false;
    // A wheel's steering rotation, full lock to full lock in degrees, as set in its own software (which WheelBri never
    // sets): what turnDeg (rig/WheelBase.hpp) turns by. 0: not set (a device that is not a wheel).
    float rotationDeg = 0.0F;
    std::vector<RigControlSpec> controls;

    // The control of that type that is `kind`; null: none.
    [[nodiscard]] const RigControlSpec* control(ControlType type, std::string_view kind) const;
    [[nodiscard]] DeviceId id() const { return DeviceId{vendorId, productId}; }
};

// The RigDevice of Rig.hpp (what the Rig tab saves) for `spec`: its name, id, kind, and each axis' and button's name
// and "It is". A hat has no "It is": a real hat on the wheel goes to the target's hat as it is (Mapper::mapHat).
[[nodiscard]] RigDevice toRigDevice(const RigDeviceSpec& spec);

// The device's raw state, changed by what each control is. Throws std::invalid_argument on a spec that does not hold
// together (a control past the counts, a kind that is not "It is" for its type, a kind on two controls of one type)
// and on a kind or number the device does not have.
class EmulatedRigDevice {
public:
    explicit EmulatedRigDevice(RigDeviceSpec spec);   // at rest

    void press(std::string_view kind);
    void release(std::string_view kind);
    void move(std::string_view kind, float raw);       // raw -1..1, as the OS reports it
    void hat(std::int8_t direction);                   // kHatCentered or 0..7 (0 up, clockwise)
    void pressIndex(int button);
    void releaseIndex(int button);
    void moveIndex(int axis, float raw);
    // Every axis at its control's rest (0 without one), no button, the hat centred.
    void rest();

    [[nodiscard]] const RawInputState& state() const { return state_; }
    [[nodiscard]] const RigDeviceSpec& spec() const { return spec_; }

    // Schedules the state as it is now on `device` at `atNs` (in time order): call after each set of changes.
    void toPushDevice(EmulatedPushDevice& device, std::uint64_t atNs) const;

private:
    [[nodiscard]] const RigControlSpec& find(ControlType type, std::string_view kind) const;

    RigDeviceSpec spec_;
    RawInputState state_;
};

}  // namespace wheelbri::emulators

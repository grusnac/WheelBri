// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <cstdint>

#include "wheelbri/SourceButtons.hpp"

namespace wheelbri {

// Hat position in 45-degree steps, clockwise from "up"; kHatCentered when released.
inline constexpr std::int8_t kHatCentered = -1;

// Snapshot of the physical wheel as reported by the input source.
// Axes are normalised to [-1, 1] exactly as the OS reports them, before any mapping.
struct RawInputState {
    static constexpr std::size_t kMaxAxes = 8;

    std::array<float, kMaxAxes> axes{};
    SourceButtons buttons;              // bit n = source button n pressed (0..127)
    std::int8_t hat = kHatCentered;

    friend bool operator==(const RawInputState&, const RawInputState&) = default;
};

// Devices one session reads: the wheel (0, which also plays force feedback) and accessories (1 on: pedals, a shifter,
// a button box) that the mapping takes inputs from. The rig's size: Rig::kMaxDevices and MapperConfig::kMaxAccessories
// follow it, and every message that says the limit takes it from them. A fixed size: the loop never allocates.
inline constexpr std::size_t kMaxInputDevices = 16;

// Every device's snapshot, indexed by device number (0 = the wheel). Devices the mapping does not use stay at rest.
struct RawInputs {
    std::array<RawInputState, kMaxInputDevices> devices{};

    friend bool operator==(const RawInputs&, const RawInputs&) = default;
};

// Target-agnostic wheel state after mapping.
struct WheelState {
    float steering = 0.0F;              // -1 (full left) .. 1 (full right) over the TARGET rotation
    float throttle = 0.0F;              // 0 (released) .. 1 (fully pressed)
    float brake = 0.0F;
    float clutch = 0.0F;
    float leftLever = 0.0F;             // the RGT's progressive levers behind the rim, as the pedals (0 .. 1)
    float rightLever = 0.0F;
    float handbrake = 0.0F;             // the TMX's TSS Handbrake lever, as the pedals (0 released .. 1 pulled)
    std::uint32_t buttons = 0;          // bit n = target button n pressed
    std::int8_t hat = kHatCentered;
};

}  // namespace wheelbri

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Reads what a Target presents, by the names its spec gives (DeviceProfile.cpp: buttonNames, accessories), at two
// levels: the TargetReport the loop publishes (PushLoopRig::published), and the HID input report the game reads
// (packInputFor, packAccessoryInput) through the target's own report descriptor (HidFields.hpp).

#include "HidFields.hpp"
#include "TargetOptions.hpp"

#include "wheelbri/DeviceProfile.hpp"
#include "wheelbri/HidWheelDevice.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace wheelbri::emulators {

// The spec of a target by its profile name (makeProfile's: "g920" .. "tm_tmx"); throws std::invalid_argument for
// another. IDeviceProfile does not give the ranges, so the probe works from the spec.
[[nodiscard]] DeviceProfileSpec targetSpec(std::string_view profileName);

enum class ProbeAxis : std::uint8_t { Steering, Throttle, Brake, Clutch, Handbrake, LeftLever, RightLever, Combined };

class TargetProbe {
public:
    explicit TargetProbe(std::string_view profileName, TargetOptions options = {});

    void take(const TargetReport& report) { report_ = report; }
    [[nodiscard]] const TargetReport& report() const { return report_; }
    [[nodiscard]] const IDeviceProfile& profile() const { return profile_; }

    // The target button (0-based, as named) called `name`; nullopt: none.
    [[nodiscard]] std::optional<std::size_t> buttonIndex(std::string_view name) const;
    // Whether the button called `name` is pressed in the report: its bit in the native order when the options say so
    // (the pipeline publishes it so), an accessory's from that accessory's buttons. Throws for a name it has not.
    [[nodiscard]] bool pressed(std::string_view name) const;
    // The name of a core button's target button; empty: the target has none.
    [[nodiscard]] std::string_view coreName(CoreButton button) const;
    // The number a game shows for it (gameButtonNumber).
    [[nodiscard]] int gameNumber(std::string_view name) const;
    // The report's field for that axis as 0..1 of its range, a released pedal at 0 (pedalsReleasedAtMax undone);
    // Combined as it is (0.5 at rest). The field as published: where the pipeline put each pedal for the options (the
    // TMX's swap, combined pedals, the RGT's mode: TargetReport's field comments) is what a game gets there.
    [[nodiscard]] float axis(ProbeAxis axis) const;
    [[nodiscard]] std::int8_t hat() const { return report_.hat; }

    // The HID input report the virtual wheel sends for the report, and its descriptor's input fields: WheelBri's
    // identity's, or the maker's (TargetOptions::makerIdentity).
    [[nodiscard]] InputReport hid() const;
    [[nodiscard]] const std::vector<HidField>& hidFields() const { return fields_; }
    // A field of hid() by usage (`nth` of that usage); nullopt: no such field.
    [[nodiscard]] std::optional<std::int64_t> hidValue(std::uint16_t usagePage, std::uint16_t usage,
                                                       std::size_t nth = 0) const;
    // An accessory's (VirtualAccessory: the TMX's TH8A, TSS) input report and its descriptor's fields, by name.
    [[nodiscard]] std::array<std::uint8_t, kAccessoryInputReportSize> accessoryHid(std::string_view name) const;
    [[nodiscard]] std::vector<HidField> accessoryFields(std::string_view name) const;
    // A handbrake accessory's (the TSS) lever as 0..1 pulled, read from Y through its descriptor (released at the
    // top undone). Throws for an accessory that is not a handbrake.
    [[nodiscard]] float accessoryLever(std::string_view name) const;

private:
    [[nodiscard]] std::size_t indexOf(std::string_view name) const;
    [[nodiscard]] const VirtualAccessory& accessory(std::string_view name) const;

    std::string name_;
    TargetOptions options_;
    DeviceProfileSpec spec_;
    DeviceProfile profile_;
    const VirtualWheel* wheel_ = nullptr;
    std::vector<HidField> fields_;
    TargetReport report_ = neutralReport();
};

}  // namespace wheelbri::emulators

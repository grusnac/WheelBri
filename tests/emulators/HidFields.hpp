// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A test-only reader of a HID report descriptor's input fields, so a test checks what a game's HID parser would see
// in an input report (usage, place, size, logical range), not WheelBri's own packing. It reads WheelBri's own
// descriptors only (reportDescriptorFor, accessoryReportDescriptor): it is not shipped and reads nothing from
// outside, so it is no fuzz target (tests/fuzz). Short items only; long items are skipped.

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace wheelbri::emulators {

struct HidField {
    std::uint16_t usagePage = 0;
    std::uint16_t usage = 0;
    std::uint8_t reportId = 0;       // 0: the descriptor has no report IDs
    std::uint32_t bitOffset = 0;     // from the report's first byte, its report ID byte included
    std::uint32_t bitSize = 0;
    std::int32_t logicalMin = 0;
    std::int32_t logicalMax = 0;
};

// Every input field that carries data (constant ones are padding), in descriptor order; a Usage Minimum..Maximum is
// one field per usage.
[[nodiscard]] std::vector<HidField> inputFields(std::span<const std::uint8_t> descriptor);
// The field's value in `report` (sign-extended when its logical minimum is negative); nullopt when the report is
// too short or another report ID's.
[[nodiscard]] std::optional<std::int64_t> readField(const HidField& field, std::span<const std::uint8_t> report);
// The `nth` (0-based) input field with that usage; null: none.
[[nodiscard]] const HidField* findField(const std::vector<HidField>& fields, std::uint16_t usagePage,
                                        std::uint16_t usage, std::size_t nth = 0);
// Deleted: the returned pointer would dangle once the temporary vector is gone.
const HidField* findField(std::vector<HidField>&&, std::uint16_t, std::uint16_t, std::size_t = 0) = delete;
// The value as a fraction of its logical range (0 at the minimum, 1 at the maximum).
[[nodiscard]] double fractionOf(const HidField& field, std::int64_t value);

inline constexpr std::uint16_t kPageGenericDesktop = 0x01;
inline constexpr std::uint16_t kPageButton = 0x09;
inline constexpr std::uint16_t kUsageX = 0x30;
inline constexpr std::uint16_t kUsageY = 0x31;
inline constexpr std::uint16_t kUsageZ = 0x32;
inline constexpr std::uint16_t kUsageRz = 0x35;
inline constexpr std::uint16_t kUsageSlider = 0x36;
inline constexpr std::uint16_t kUsageDial = 0x37;
inline constexpr std::uint16_t kUsageHat = 0x39;

}  // namespace wheelbri::emulators

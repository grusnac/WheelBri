// SPDX-License-Identifier: GPL-3.0-or-later
#include "wheelbri/HidWheelDevice.hpp"

#include "wheelbri/HidPp.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <iterator>
#include <string>
#include <vector>

namespace wheelbri {

namespace {

// Generated from HIDMaestro's HidDescriptorBuilder (MIT, https://github.com/hifihedgehog/HIDMaestro) with
// Joystick().AddAxis(X, 16, -32768, 32767).AddAxis(Y, ...).AddAxis(Rz, ...).AddAxis(Slider, ...)
// .AddButtons(11).AddHat().AddPidFfbBlock(), as the old HIDMaestro bridge built it; since then the button block has 19
// buttons (Usage 1..19, then 5 constant padding bits) instead of 16, for the Driving Force Shifter (kG920Buttons).
constexpr std::uint8_t kDescriptor[] = {
    0x05, 0x01, 0x09, 0x04, 0xA1, 0x01, 0x85, 0x01, 0x05, 0x01, 0x09, 0x30, 0x16, 0x00, 0x80, 0x26,
    0xFF, 0x7F, 0x95, 0x01, 0x75, 0x10, 0x81, 0x02, 0x05, 0x01, 0x09, 0x31, 0x16, 0x00, 0x80, 0x26,
    0xFF, 0x7F, 0x95, 0x01, 0x75, 0x10, 0x81, 0x02, 0x05, 0x01, 0x09, 0x35, 0x16, 0x00, 0x80, 0x26,
    0xFF, 0x7F, 0x95, 0x01, 0x75, 0x10, 0x81, 0x02, 0x05, 0x01, 0x09, 0x36, 0x16, 0x00, 0x80, 0x26,
    0xFF, 0x7F, 0x95, 0x01, 0x75, 0x10, 0x81, 0x02, 0x05, 0x09, 0x19, 0x01, 0x29, 0x13, 0x15, 0x00,
    0x25, 0x01, 0x95, 0x13, 0x75, 0x01, 0x81, 0x02, 0x95, 0x05, 0x75, 0x01, 0x81, 0x03, 0x05, 0x01, 0x09, 0x39, 0x15, 0x00, 0x25, 0x07,
    0x35, 0x00, 0x46, 0x3B, 0x01, 0x66, 0x14, 0x00, 0x75, 0x08, 0x95, 0x01, 0x81, 0x42, 0x45, 0x00,
    0x65, 0x00, 0x05, 0x0F, 0x09, 0x21, 0xA1, 0x02, 0x85, 0x11, 0x09, 0x22, 0x15, 0x01, 0x25, 0x28,
    0x35, 0x01, 0x45, 0x28, 0x75, 0x08, 0x95, 0x01, 0x91, 0x02, 0x09, 0x25, 0xA1, 0x02, 0x09, 0x26,
    0x09, 0x27, 0x09, 0x30, 0x09, 0x31, 0x09, 0x32, 0x09, 0x33, 0x09, 0x34, 0x09, 0x40, 0x09, 0x41,
    0x09, 0x42, 0x09, 0x43, 0x09, 0x29, 0x25, 0x0C, 0x15, 0x01, 0x35, 0x01, 0x45, 0x0C, 0x75, 0x08,
    0x95, 0x01, 0x91, 0x00, 0xC0, 0x09, 0x50, 0x09, 0x54, 0x09, 0x51, 0x09, 0xA7, 0x15, 0x00, 0x26,
    0xFF, 0x7F, 0x35, 0x00, 0x46, 0xFF, 0x7F, 0x66, 0x03, 0x10, 0x55, 0xFD, 0x75, 0x10, 0x95, 0x04,
    0x91, 0x02, 0x55, 0x00, 0x66, 0x00, 0x00, 0x09, 0x52, 0x15, 0x00, 0x26, 0xFF, 0x00, 0x35, 0x00,
    0x46, 0x10, 0x27, 0x75, 0x08, 0x95, 0x01, 0x91, 0x02, 0x09, 0x53, 0x15, 0x01, 0x25, 0x08, 0x35,
    0x01, 0x45, 0x08, 0x75, 0x08, 0x95, 0x01, 0x91, 0x02, 0x09, 0x55, 0xA1, 0x02, 0x05, 0x01, 0x09,
    0x30, 0x09, 0x31, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x02, 0x91, 0x02, 0xC0, 0x05, 0x0F,
    0x09, 0x56, 0x95, 0x01, 0x91, 0x02, 0x95, 0x05, 0x91, 0x03, 0x09, 0x57, 0xA1, 0x02, 0x0B, 0x01,
    0x00, 0x0A, 0x00, 0x0B, 0x02, 0x00, 0x0A, 0x00, 0x66, 0x14, 0x00, 0x55, 0xFE, 0x15, 0x00, 0x27,
    0xFF, 0x7F, 0x00, 0x00, 0x35, 0x00, 0x47, 0xA0, 0x8C, 0x00, 0x00, 0x66, 0x00, 0x00, 0x75, 0x10,
    0x95, 0x02, 0x91, 0x02, 0x55, 0x00, 0x66, 0x00, 0x00, 0xC0, 0x05, 0x0F, 0x09, 0x58, 0xA1, 0x02,
    0x0B, 0x01, 0x00, 0x0A, 0x00, 0x0B, 0x02, 0x00, 0x0A, 0x00, 0x26, 0xFD, 0x7F, 0x75, 0x10, 0x95,
    0x02, 0x91, 0x02, 0xC0, 0xC0, 0x09, 0x5A, 0xA1, 0x02, 0x85, 0x12, 0x09, 0x22, 0x15, 0x01, 0x25,
    0x28, 0x35, 0x01, 0x45, 0x28, 0x75, 0x08, 0x95, 0x01, 0x91, 0x02, 0x09, 0x5B, 0x09, 0x5D, 0x16,
    0x00, 0x00, 0x26, 0x10, 0x27, 0x36, 0x00, 0x00, 0x46, 0x10, 0x27, 0x75, 0x10, 0x95, 0x02, 0x91,
    0x02, 0x09, 0x5C, 0x09, 0x5E, 0x66, 0x03, 0x10, 0x55, 0xFD, 0x27, 0xFF, 0x7F, 0x00, 0x00, 0x47,
    0xFF, 0x7F, 0x00, 0x00, 0x75, 0x20, 0x91, 0x02, 0x45, 0x00, 0x66, 0x00, 0x00, 0x55, 0x00, 0xC0,
    0x09, 0x5F, 0xA1, 0x02, 0x85, 0x13, 0x09, 0x22, 0x15, 0x01, 0x25, 0x28, 0x35, 0x01, 0x45, 0x28,
    0x75, 0x08, 0x95, 0x01, 0x91, 0x02, 0x09, 0x23, 0x15, 0x00, 0x25, 0x03, 0x35, 0x00, 0x45, 0x03,
    0x75, 0x04, 0x95, 0x01, 0x91, 0x02, 0x09, 0x58, 0xA1, 0x02, 0x0B, 0x01, 0x00, 0x0A, 0x00, 0x0B,
    0x02, 0x00, 0x0A, 0x00, 0x75, 0x02, 0x95, 0x02, 0x91, 0x02, 0xC0, 0x16, 0xF0, 0xD8, 0x26, 0x10,
    0x27, 0x36, 0xF0, 0xD8, 0x46, 0x10, 0x27, 0x09, 0x60, 0x75, 0x10, 0x95, 0x01, 0x91, 0x02, 0x36,
    0xF0, 0xD8, 0x46, 0x10, 0x27, 0x09, 0x61, 0x09, 0x62, 0x95, 0x02, 0x91, 0x02, 0x16, 0x00, 0x00,
    0x26, 0x10, 0x27, 0x36, 0x00, 0x00, 0x46, 0x10, 0x27, 0x09, 0x63, 0x09, 0x64, 0x75, 0x10, 0x95,
    0x02, 0x91, 0x02, 0x09, 0x65, 0x16, 0x00, 0x00, 0x26, 0x10, 0x27, 0x36, 0x00, 0x00, 0x46, 0x10,
    0x27, 0x95, 0x01, 0x91, 0x02, 0xC0, 0x09, 0x6E, 0xA1, 0x02, 0x85, 0x14, 0x09, 0x22, 0x15, 0x01,
    0x25, 0x28, 0x35, 0x01, 0x45, 0x28, 0x75, 0x08, 0x95, 0x01, 0x91, 0x02, 0x09, 0x70, 0x16, 0x00,
    0x00, 0x26, 0x10, 0x27, 0x36, 0x00, 0x00, 0x46, 0x10, 0x27, 0x75, 0x10, 0x95, 0x01, 0x91, 0x02,
    0x09, 0x6F, 0x16, 0xF0, 0xD8, 0x26, 0x10, 0x27, 0x36, 0xF0, 0xD8, 0x46, 0x10, 0x27, 0x95, 0x01,
    0x75, 0x10, 0x91, 0x02, 0x09, 0x71, 0x66, 0x14, 0x00, 0x55, 0xFE, 0x15, 0x00, 0x27, 0x9F, 0x8C,
    0x00, 0x00, 0x35, 0x00, 0x47, 0x9F, 0x8C, 0x00, 0x00, 0x75, 0x10, 0x95, 0x01, 0x91, 0x02, 0x09,
    0x72, 0x15, 0x00, 0x27, 0xFF, 0x7F, 0x00, 0x00, 0x35, 0x00, 0x47, 0xFF, 0x7F, 0x00, 0x00, 0x66,
    0x03, 0x10, 0x55, 0xFD, 0x75, 0x20, 0x95, 0x01, 0x91, 0x02, 0x66, 0x00, 0x00, 0x55, 0x00, 0xC0,
    0x09, 0x73, 0xA1, 0x02, 0x85, 0x15, 0x09, 0x22, 0x15, 0x01, 0x25, 0x28, 0x35, 0x01, 0x45, 0x28,
    0x75, 0x08, 0x95, 0x01, 0x91, 0x02, 0x09, 0x70, 0x16, 0xF0, 0xD8, 0x26, 0x10, 0x27, 0x36, 0xF0,
    0xD8, 0x46, 0x10, 0x27, 0x75, 0x10, 0x95, 0x01, 0x91, 0x02, 0xC0, 0x09, 0x74, 0xA1, 0x02, 0x85,
    0x16, 0x09, 0x22, 0x15, 0x01, 0x25, 0x28, 0x35, 0x01, 0x45, 0x28, 0x75, 0x08, 0x95, 0x01, 0x91,
    0x02, 0x09, 0x75, 0x09, 0x76, 0x16, 0xF0, 0xD8, 0x26, 0x10, 0x27, 0x36, 0xF0, 0xD8, 0x46, 0x10,
    0x27, 0x75, 0x10, 0x95, 0x02, 0x91, 0x02, 0xC0, 0x09, 0x68, 0xA1, 0x02, 0x85, 0x17, 0x09, 0x22,
    0x15, 0x01, 0x25, 0x28, 0x35, 0x01, 0x45, 0x28, 0x75, 0x08, 0x95, 0x01, 0x91, 0x02, 0x09, 0x6C,
    0x15, 0x00, 0x26, 0x10, 0x27, 0x35, 0x00, 0x46, 0x10, 0x27, 0x75, 0x10, 0x95, 0x01, 0x91, 0x02,
    0x09, 0x69, 0x15, 0x81, 0x25, 0x7F, 0x35, 0x00, 0x46, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x0C, 0x92,
    0x02, 0x01, 0xC0, 0x09, 0x66, 0xA1, 0x02, 0x85, 0x18, 0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x15,
    0x81, 0x25, 0x7F, 0x35, 0x00, 0x46, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x02, 0x91, 0x02, 0xC0, 0x05,
    0x0F, 0x09, 0x77, 0xA1, 0x02, 0x85, 0x1A, 0x09, 0x22, 0x15, 0x01, 0x25, 0x28, 0x35, 0x01, 0x45,
    0x28, 0x75, 0x08, 0x95, 0x01, 0x91, 0x02, 0x09, 0x78, 0xA1, 0x02, 0x09, 0x79, 0x09, 0x7A, 0x09,
    0x7B, 0x15, 0x01, 0x25, 0x03, 0x75, 0x08, 0x95, 0x01, 0x91, 0x00, 0xC0, 0x09, 0x7C, 0x15, 0x00,
    0x26, 0xFF, 0x00, 0x35, 0x00, 0x46, 0xFF, 0x00, 0x91, 0x02, 0xC0, 0x09, 0x90, 0xA1, 0x02, 0x85,
    0x1B, 0x09, 0x22, 0x25, 0x28, 0x15, 0x01, 0x35, 0x01, 0x45, 0x28, 0x75, 0x08, 0x95, 0x01, 0x91,
    0x02, 0xC0, 0x09, 0x96, 0xA1, 0x02, 0x85, 0x1C, 0x09, 0x97, 0x09, 0x98, 0x09, 0x99, 0x09, 0x9A,
    0x09, 0x9B, 0x09, 0x9C, 0x15, 0x01, 0x25, 0x06, 0x75, 0x08, 0x95, 0x01, 0x91, 0x00, 0xC0, 0x09,
    0x7D, 0xA1, 0x02, 0x85, 0x1D, 0x09, 0x7E, 0x15, 0x00, 0x26, 0xFF, 0x00, 0x35, 0x00, 0x46, 0x10,
    0x27, 0x75, 0x08, 0x95, 0x01, 0x91, 0x02, 0xC0, 0x09, 0x6B, 0xA1, 0x02, 0x85, 0x1E, 0x09, 0x22,
    0x15, 0x01, 0x25, 0x28, 0x35, 0x01, 0x45, 0x28, 0x75, 0x08, 0x95, 0x01, 0x91, 0x02, 0x09, 0x6D,
    0x15, 0x00, 0x26, 0xFF, 0x00, 0x35, 0x00, 0x46, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x01, 0x91, 0x02,
    0x09, 0x51, 0x66, 0x03, 0x10, 0x55, 0xFD, 0x15, 0x00, 0x26, 0xFF, 0x7F, 0x35, 0x00, 0x46, 0xFF,
    0x7F, 0x75, 0x10, 0x95, 0x01, 0x91, 0x02, 0x55, 0x00, 0x66, 0x00, 0x00, 0xC0, 0x09, 0xAB, 0xA1,
    0x02, 0x85, 0x11, 0x09, 0x25, 0xA1, 0x02, 0x09, 0x26, 0x09, 0x27, 0x09, 0x30, 0x09, 0x31, 0x09,
    0x32, 0x09, 0x33, 0x09, 0x34, 0x09, 0x40, 0x09, 0x41, 0x09, 0x42, 0x09, 0x43, 0x09, 0x29, 0x25,
    0x0C, 0x15, 0x01, 0x35, 0x01, 0x45, 0x0C, 0x75, 0x08, 0x95, 0x01, 0xB1, 0x00, 0xC0, 0x05, 0x01,
    0x09, 0x3B, 0x15, 0x00, 0x26, 0xFF, 0x01, 0x35, 0x00, 0x46, 0xFF, 0x01, 0x75, 0x0A, 0x95, 0x01,
    0xB1, 0x02, 0x75, 0x06, 0xB1, 0x01, 0xC0, 0xC0,
};

// Where the third and fourth axes' Usage values sit in kDescriptor (each axis: Usage Page, Usage, ...): the brake's
// (Rz) and the clutch's (Slider).
constexpr std::size_t kBrakeUsageAt = 43;
constexpr std::size_t kClutchUsageAt = 59;
static_assert(kDescriptor[kBrakeUsageAt - 1] == 0x09 && kDescriptor[kBrakeUsageAt] == 0x35, "brake is Usage Rz");
static_assert(kDescriptor[kClutchUsageAt - 1] == 0x09 && kDescriptor[kClutchUsageAt] == 0x36,
              "clutch is Usage Slider");

constexpr auto kDescriptorArray = [] {
    std::array<std::uint8_t, sizeof(kDescriptor)> d{};
    for (std::size_t i = 0; i < d.size(); ++i) d[i] = kDescriptor[i];
    return d;
}();

// Where the button block starts: Usage Page Button, Usage Minimum 1, Usage Maximum 19, ..., Report Count 19, Report
// Size 1, Input, then Report Count 5 (the padding bits); the descriptor's size when it is not there.
constexpr std::size_t buttonBlockAt(const std::array<std::uint8_t, sizeof(kDescriptor)>& d) {
    for (std::size_t i = 0; i + 21 < d.size(); ++i) {
        if (d[i] == 0x05 && d[i + 1] == 0x09 && d[i + 2] == 0x19 && d[i + 3] == 0x01 && d[i + 4] == 0x29 &&
            d[i + 5] == kG920Buttons && d[i + 10] == 0x95 && d[i + 11] == kG920Buttons && d[i + 16] == 0x95 &&
            d[i + 17] == 24 - kG920Buttons) {
            return i;
        }
    }
    return d.size();
}
constexpr std::size_t kButtonBlockAt = buttonBlockAt(kDescriptorArray);
static_assert(kButtonBlockAt < sizeof(kDescriptor), "the button block is where descriptorWith patches it");

// The descriptor with `buttons` buttons (19..24) and 24 - buttons padding bits, so the input report keeps its 3 button
// bytes. With 24 there is no padding: its Input item (6 bytes: Report Count, Report Size, Input) becomes three global
// items that change nothing (Report Size 1, Logical Minimum 0, Logical Maximum 1, as the buttons already set them), so
// the descriptor keeps its size and no Input item has a Report Count of 0.
constexpr std::array<std::uint8_t, sizeof(kDescriptor)> descriptorWith(const std::size_t buttons) {
    auto d = kDescriptorArray;
    d[kButtonBlockAt + 5] = static_cast<std::uint8_t>(buttons);    // Usage Maximum
    d[kButtonBlockAt + 11] = static_cast<std::uint8_t>(buttons);   // Report Count
    if (buttons < 24) {
        d[kButtonBlockAt + 17] = static_cast<std::uint8_t>(24 - buttons);
    } else {
        constexpr std::uint8_t kNoPadding[] = {0x75, 0x01, 0x15, 0x00, 0x25, 0x01};
        for (std::size_t i = 0; i < sizeof(kNoPadding); ++i) d[kButtonBlockAt + 16 + i] = kNoPadding[i];
    }
    return d;
}
static_assert(kDescriptorArray[kButtonBlockAt + 18] == 0x75 && kDescriptorArray[kButtonBlockAt + 19] == 0x01 &&
                  kDescriptorArray[kButtonBlockAt + 20] == 0x81 && kDescriptorArray[kButtonBlockAt + 21] == 0x03,
              "the padding is Report Count, Report Size 1, Input Constant");

constexpr auto kG27Descriptor = descriptorWith(kG27Buttons);     // 23 buttons, 1 padding bit
constexpr auto kG923Descriptor = descriptorWith(kG923Buttons);   // 24 buttons, no padding
static_assert(kG923Buttons == 24 && kG27Buttons < 24, "the virtual wheels' button counts fit 3 bytes");

// The HID++ collections (VirtualWheel::hidpp), after the joystick's: usage page 0xFF43, each a report of bytes both
// ways. Physical range reset first (the PID block leaves one set).
constexpr std::uint8_t kHidPpCollections[] = {
    0x35, 0x00, 0x45, 0x00,                          // Physical Minimum 0, Maximum 0 (= the logical range)
    0x06, 0x43, 0xFF, 0x0A, 0x02, 0x06, 0xA1, 0x01,  // Usage Page 0xFF43, Usage 0x0602, Collection (Application)
    0x85, 0x11, 0x75, 0x08, 0x95, 0x13,              //   Report ID 0x11, 19 bytes
    0x15, 0x00, 0x26, 0xFF, 0x00,                    //   0..255
    0x0A, 0x02, 0x06, 0x81, 0x00,                    //   Input (Data, Array)
    0x0A, 0x02, 0x06, 0x91, 0x00, 0xC0,              //   Output (Data, Array), End Collection
    0x06, 0x43, 0xFF, 0x0A, 0x04, 0x06, 0xA1, 0x01,  // Usage Page 0xFF43, Usage 0x0604, Collection (Application)
    0x85, 0x12, 0x75, 0x08, 0x95, 0x3F,              //   Report ID 0x12, 63 bytes
    0x15, 0x00, 0x26, 0xFF, 0x00,
    0x0A, 0x04, 0x06, 0x81, 0x00,
    0x0A, 0x04, 0x06, 0x91, 0x00, 0xC0,
};

// `base` with its four axes unsigned: each "Logical Minimum -32768, Logical Maximum 32767" (16 00 80 26 FF 7F) becomes
// "Logical Minimum 0, Logical Maximum 65535" (15 00 27 FF FF 00 00, the maximum in 4 bytes: in 2 it would read -1).
constexpr std::uint8_t kSignedAxis[] = {0x16, 0x00, 0x80, 0x26, 0xFF, 0x7F};
constexpr std::uint8_t kUnsignedAxis[] = {0x15, 0x00, 0x27, 0xFF, 0xFF, 0x00, 0x00};
constexpr std::size_t kAxes = 4;

template <std::size_t N>
constexpr std::array<std::uint8_t, N + kAxes> withUnsignedAxes(const std::array<std::uint8_t, N>& base) {
    std::array<std::uint8_t, N + kAxes> d{};
    std::size_t out = 0;
    std::size_t replaced = 0;
    for (std::size_t i = 0; i < N;) {
        bool match = replaced < kAxes && i + sizeof(kSignedAxis) <= N;
        for (std::size_t k = 0; match && k < sizeof(kSignedAxis); ++k) match = base[i + k] == kSignedAxis[k];
        if (match) {
            for (const std::uint8_t b : kUnsignedAxis) d[out++] = b;
            i += sizeof(kSignedAxis);
            ++replaced;
        } else {
            d[out++] = base[i++];
        }
    }
    return d;
}

// `base` with its HID PID report IDs (everything after the input report's 0x01) kHidPpPidShift higher, then the HID++
// collections. Walks the descriptor's items so only Report ID items change.
template <std::size_t N>
constexpr std::array<std::uint8_t, N + sizeof(kHidPpCollections)> withHidPp(const std::array<std::uint8_t, N>& base) {
    std::array<std::uint8_t, N + sizeof(kHidPpCollections)> d{};
    for (std::size_t i = 0; i < N; ++i) d[i] = base[i];
    for (std::size_t i = 0; i < N;) {
        const std::uint8_t prefix = d[i];
        if (prefix == 0xFE) {   // a long item: its size is the next byte
            i += 3 + std::size_t{d[i + 1]};
            continue;
        }
        const std::size_t size = (prefix & 3U) == 3U ? std::size_t{4} : std::size_t{prefix & 3U};
        if (prefix == 0x85 && d[i + 1] != kWheelInputReportId) {
            d[i + 1] = static_cast<std::uint8_t>(d[i + 1] + kHidPpPidShift);
        }
        i += 1 + size;
    }
    for (std::size_t i = 0; i < sizeof(kHidPpCollections); ++i) d[N + i] = kHidPpCollections[i];
    return d;
}

constexpr auto kProtonDescriptor = [] {
    std::array<std::uint8_t, sizeof(kDescriptor)> d{};
    for (std::size_t i = 0; i < d.size(); ++i) {
        d[i] = kDescriptor[i];
    }
    d[kBrakeUsageAt] = 0x32;    // Z: Proton reports it as Rz "Brake"
    d[kClutchUsageAt] = 0x35;   // Rz: Proton reports it as Slider 0 "Clutch"
    return d;
}();

void putAxis(std::array<std::uint8_t, kWheelInputReportSize>& out, std::size_t at, std::int32_t value) {
    // In 64 bits: value - 32768 overflows for values near INT32_MIN.
    const auto v = static_cast<std::int16_t>(
        std::clamp<std::int64_t>(static_cast<std::int64_t>(value) - 32768, -32768, 32767));
    out[at] = static_cast<std::uint8_t>(static_cast<std::uint16_t>(v) & 0xFFU);
    out[at + 1] = static_cast<std::uint8_t>(static_cast<std::uint16_t>(v) >> 8U);
}

// In the order the app's Target arrows show them (ConfigPicker::Target).
constexpr VirtualWheel kVirtualWheels[] = {
    {"g25", "wheelbri\\G25", "G25", kG25VendorId, kG25ProductId, "G25 Racing Wheel", "Logitech G25 Racing Wheel USB",
     kG25Buttons, false, 0, false, true},
    {"g27", "wheelbri\\G27", "G27", kG27VendorId, kG27ProductId, "G27 Racing Wheel", "Logitech G27 Racing Wheel USB",
     kG27Buttons, false, 0, false, true},
    {"g920", "wheelbri\\G920", "G920", kG920VendorId, kG920ProductId, "G920 Driving Force Racing Wheel USB",
     "Logitech G920 Driving Force Racing Wheel USB", kG920Buttons, true, 0x0A},
    {"g923", "wheelbri\\G923", "G923", kG923VendorId, kG923ProductId, "G923 Racing Wheel for Xbox One and PC",
     "Logitech G923 Racing Wheel for Xbox One and PC", kG923Buttons, true, 0x0A, true, false, true},
    {"tm_rgt", "wheelbri\\TM_RGT", "RGT", kRgtVendorId, kRgtProductId, "Thrustmaster force feedback wheel",
     "RGT Force Feedback Pro", kRgtButtons, false, 0, false, false, false, false, true, false, false, true},
    {"tm_tmx", "wheelbri\\TM_TMX", "TMX", kTmxVendorId, kTmxProductId, "Thrustmaster TMX Racing Wheel",
     "Thrustmaster TMX Racing Wheel", kTmxButtons, false, 0, false, false, false, false, false, true, true},
};

// The G25's and G27's classic identities (VirtualWheel::classic): the same but for the hardware id. Their instances are
// the plain wheel's (G25_0...): one device to Windows and to DirectInput, which keeps a game's bindings by the device's
// path (2026-11-03: as G25L_0 ACC saw a new wheel with empty bindings).
constexpr VirtualWheel classicOf(VirtualWheel wheel, const std::string_view hardwareId,
                                 const std::string_view instancePrefix) {
    wheel.hardwareId = hardwareId;
    wheel.instancePrefix = instancePrefix;
    wheel.classic = true;
    return wheel;
}
constexpr VirtualWheel kClassicWheels[] = {
    classicOf(kVirtualWheels[0], "wheelbri\\G25_LOGI", "G25"),
    classicOf(kVirtualWheels[1], "wheelbri\\G27_LOGI", "G27"),
};
static_assert(kVirtualWheels[0].profile == "g25" && kVirtualWheels[1].profile == "g27", "the table's order");

// The maker's identity (VirtualWheel::makerIdentity): the same wheel to games, its own hardware id.
// The maker's identity of a wheel: its real descriptor, so its real button count (the RGT's 10, not WheelBri's 12).
constexpr VirtualWheel makerOf(VirtualWheel wheel, const std::string_view hardwareId, const std::size_t buttons) {
    wheel.hardwareId = hardwareId;
    wheel.makerIdentity = true;
    wheel.buttons = buttons;
    return wheel;
}
constexpr VirtualWheel kMakerWheels[] = {
    makerOf(kVirtualWheels[4], "wheelbri\\TM_RGT_TM", kRgtRealButtons),
};
static_assert(kVirtualWheels[4].profile == "tm_rgt", "the table's order");
constexpr std::string_view kMakerSuffix = "-tm";

// The real RGT's report descriptor, as captured (tests/data/rgt/b653-report-descriptor.hex, 455 bytes): input report
// 0x01 (10 buttons, a 4-bit hat, X 10 bits -512..511, Y, Rz, Slider, Dial 8 bits 0..255), Thrustmaster's vendor
// output 0x40, its HID PID subset (outputs 0x41-0x4B, features 0x85-0x88), vendor features 0x81 and 0x82.
constexpr std::array<std::uint8_t, 455> kRgtRealDescriptor = {
    0x05, 0x01, 0x09, 0x04, 0xA1, 0x01, 0x09, 0x01, 0xA1, 0x00, 0x85, 0x81, 0x06, 0x00, 0xFF, 0x15,
    0x00, 0x27, 0xFF, 0xFF, 0x00, 0x00, 0x09, 0x01, 0x09, 0x02, 0x75, 0x10, 0x95, 0x02, 0xB1, 0xA2,
    0x09, 0x03, 0x09, 0x04, 0x85, 0x82, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x02, 0xB1, 0x02, 0x85, 0x01,
    0x05, 0x09, 0x19, 0x01, 0x29, 0x0A, 0x25, 0x01, 0x75, 0x01, 0x95, 0x0A, 0x81, 0x02, 0x05, 0x01,
    0x09, 0x39, 0x25, 0x07, 0x35, 0x00, 0x46, 0x3B, 0x01, 0x65, 0x14, 0x95, 0x01, 0x75, 0x04, 0x81,
    0x42, 0x09, 0x30, 0x46, 0xFF, 0x03, 0x16, 0x00, 0xFE, 0x26, 0xFF, 0x01, 0x65, 0x00, 0x75, 0x0A,
    0x95, 0x01, 0x81, 0x02, 0x09, 0x31, 0x46, 0xFF, 0x00, 0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08,
    0x81, 0x02, 0x09, 0x35, 0x81, 0x02, 0x09, 0x36, 0x81, 0x02, 0x09, 0x37, 0x81, 0x02, 0xC0, 0x85,
    0x40, 0x09, 0xBB, 0x15, 0x00, 0x26, 0xFF, 0x00, 0x35, 0x00, 0x46, 0xFF, 0x00, 0x75, 0x08, 0x95,
    0x04, 0x91, 0x02, 0x05, 0x0F, 0x09, 0x21, 0xA1, 0x02, 0x85, 0x41, 0x09, 0x22, 0x15, 0x01, 0x25,
    0x04, 0x75, 0x08, 0x95, 0x01, 0x91, 0x02, 0x09, 0x50, 0x15, 0x00, 0x25, 0x7F, 0x35, 0x00, 0x46,
    0xC0, 0x1F, 0x75, 0x08, 0x66, 0x03, 0x10, 0x55, 0x0D, 0x95, 0x01, 0x91, 0x02, 0xC0, 0x09, 0x5F,
    0xA1, 0x02, 0x85, 0x43, 0x09, 0x22, 0x15, 0x01, 0x25, 0x04, 0x75, 0x08, 0x95, 0x01, 0x91, 0x02,
    0x09, 0x60, 0x09, 0x61, 0x09, 0x62, 0x15, 0x80, 0x25, 0x7F, 0x95, 0x03, 0x91, 0x02, 0x09, 0x63,
    0x09, 0x64, 0x09, 0x65, 0x15, 0x00, 0x91, 0x02, 0xC0, 0x09, 0x73, 0xA1, 0x02, 0x85, 0x45, 0x09,
    0x22, 0x15, 0x01, 0x25, 0x04, 0x75, 0x08, 0x95, 0x01, 0x91, 0x02, 0x09, 0x70, 0x15, 0x80, 0x25,
    0x7F, 0x75, 0x08, 0x91, 0x02, 0xC0, 0x09, 0x77, 0xA1, 0x02, 0x85, 0x4A, 0x09, 0x22, 0x15, 0x01,
    0x25, 0x04, 0x75, 0x08, 0x95, 0x01, 0x91, 0x02, 0x09, 0x78, 0xA1, 0x02, 0x09, 0x79, 0x09, 0x7A,
    0x09, 0x7B, 0x25, 0x03, 0x75, 0x08, 0x91, 0x00, 0xC0, 0xC0, 0x09, 0x92, 0xA1, 0x02, 0x85, 0x88,
    0x09, 0x22, 0x15, 0x01, 0x25, 0x04, 0x75, 0x08, 0xB1, 0x02, 0x09, 0x94, 0x09, 0xA0, 0x09, 0x9F,
    0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x03, 0xB1, 0x02, 0x95, 0x05, 0xB1, 0x03, 0xC0, 0x09,
    0x95, 0xA1, 0x02, 0x85, 0x4B, 0x09, 0x96, 0xA1, 0x02, 0x09, 0x97, 0x09, 0x98, 0x09, 0x99, 0x09,
    0x9A, 0x09, 0x9B, 0x09, 0x9C, 0x15, 0x01, 0x25, 0x06, 0x75, 0x08, 0x95, 0x01, 0x91, 0x00, 0xC0,
    0xC0, 0x09, 0xAB, 0xA1, 0x02, 0x85, 0x85, 0x09, 0x25, 0xA1, 0x02, 0x09, 0x26, 0x09, 0x40, 0x15,
    0x01, 0x25, 0x02, 0x75, 0x08, 0x95, 0x01, 0xB1, 0x00, 0xC0, 0xC0, 0x09, 0x89, 0xA1, 0x02, 0x85,
    0x86, 0x09, 0x22, 0x15, 0x01, 0x25, 0x04, 0x75, 0x08, 0x95, 0x01, 0xB1, 0x02, 0x09, 0x8B, 0xA1,
    0x02, 0x09, 0x8C, 0x09, 0x8D, 0x09, 0x8E, 0x15, 0x01, 0x25, 0x03, 0x75, 0x08, 0x95, 0x01, 0xB1,
    0x00, 0xC0, 0xC0, 0x09, 0x90, 0xA1, 0x02, 0x85, 0x87, 0x09, 0x22, 0x15, 0x01, 0x25, 0x04, 0x75,
    0x08, 0x95, 0x01, 0xB1, 0x02, 0xC0, 0xC0,
};
static_assert(kRgtRealDescriptor[0] == 0x05 && kRgtRealDescriptor[kRgtRealDescriptor.size() - 1] == 0xC0,
              "the captured descriptor, whole");

bool sameIgnoringCase(const std::string_view a, const std::string_view b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const char x, const char y) {
               return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
           });
}

}  // namespace

std::span<const VirtualWheel> virtualWheels() { return kVirtualWheels; }

const VirtualWheel* virtualWheel(const std::string_view profile) {
    for (const VirtualWheel& wheel : kVirtualWheels) {
        if (wheel.profile == profile) return &wheel;
    }
    return nullptr;
}

const VirtualWheel* virtualWheelForHardwareId(const std::string_view hardwareId) {
    for (const VirtualWheel& wheel : kVirtualWheels) {
        if (sameIgnoringCase(wheel.hardwareId, hardwareId)) return &wheel;
    }
    for (const VirtualWheel& wheel : kClassicWheels) {
        if (sameIgnoringCase(wheel.hardwareId, hardwareId)) return &wheel;
    }
    for (const VirtualWheel& wheel : kMakerWheels) {
        if (sameIgnoringCase(wheel.hardwareId, hardwareId)) return &wheel;
    }
    return nullptr;
}

const VirtualWheel* classicVirtualWheel(const std::string_view profile) {
    for (const VirtualWheel& wheel : kClassicWheels) {
        if (wheel.profile == profile) return &wheel;
    }
    return nullptr;
}

const VirtualWheel* makerVirtualWheel(const std::string_view profile) {
    for (const VirtualWheel& wheel : kMakerWheels) {
        if (wheel.profile == profile) return &wheel;
    }
    return nullptr;
}

std::size_t makerFeature(const VirtualWheel& wheel, const std::uint8_t reportId, const std::span<std::uint8_t> out) {
    if (!wheel.makerIdentity) return 0;
    struct Answer {
        std::uint8_t id;
        std::array<std::uint8_t, 4> data;
        std::size_t size;
    };
    static constexpr Answer kAnswers[] = {
        {0x81, {0x01, 0x21, 0xFF, 0xFF}, 4},
        {0x82, {0x50, 0x5A, 0, 0}, 2},
        {0x86, {0x00, 0x01, 0, 0}, 2},
        {0x88, {0x00, 0x02, 0, 0}, 2},
    };
    for (const Answer& answer : kAnswers) {
        if (answer.id != reportId) continue;
        if (out.size() < answer.size + 1) return 0;
        out[0] = answer.id;
        std::copy_n(answer.data.begin(), answer.size, out.begin() + 1);
        return answer.size + 1;
    }
    return 0;
}

void MakerFeatures::written(const std::uint8_t reportId, const std::span<const std::uint8_t> data) {
    const std::lock_guard guard(lock_);
    Kept& kept = kept_[reportId];
    kept.size = std::min(data.size(), kMaxBytes);
    std::copy_n(data.begin(), kept.size, kept.data.begin());
    kept.written = true;
}

std::size_t MakerFeatures::read(const VirtualWheel& wheel, const std::uint8_t reportId,
                                const std::span<std::uint8_t> out) const {
    if (!wheel.makerIdentity) return 0;
    {
        const std::lock_guard guard(lock_);
        const Kept& kept = kept_[reportId];
        if (kept.written) {
            if (out.size() < kept.size + 1) return 0;
            out[0] = reportId;
            std::copy_n(kept.data.begin(), kept.size, out.begin() + 1);
            return kept.size + 1;
        }
    }
    return makerFeature(wheel, reportId, out);
}

std::string requestNameOf(const VirtualWheel& wheel) {
    const std::string_view suffix = wheel.classic ? std::string_view("-logi")
                                    : wheel.makerIdentity ? kMakerSuffix
                                                          : std::string_view();
    return std::string(wheel.profile) + std::string(suffix);
}

const VirtualWheel* virtualWheelForRequestName(const std::string_view name) {
    constexpr std::string_view kSuffix = "-logi";
    if (name.size() > kSuffix.size() && name.substr(name.size() - kSuffix.size()) == kSuffix) {
        return classicVirtualWheel(name.substr(0, name.size() - kSuffix.size()));
    }
    if (name.size() > kMakerSuffix.size() && name.substr(name.size() - kMakerSuffix.size()) == kMakerSuffix) {
        return makerVirtualWheel(name.substr(0, name.size() - kMakerSuffix.size()));
    }
    return virtualWheel(name);
}

bool isVirtualWheelId(const std::uint16_t vendorId, const std::uint16_t productId) {
    for (const VirtualWheel& wheel : kVirtualWheels) {
        if (wheel.vendorId == vendorId && wheel.productId == productId) return true;
    }
    for (const VirtualAccessory& accessory : virtualAccessories()) {
        if (accessory.vendorId == vendorId && accessory.productId == productId) return true;
    }
    return false;
}

std::span<const std::uint8_t> wheelReportDescriptor(const std::size_t buttons) {
    if (buttons >= kG923Buttons) return kG923Descriptor;
    if (buttons > kG920Buttons) return kG27Descriptor;
    return kDescriptor;
}

std::span<const std::uint8_t> g920ProtonReportDescriptor() { return kProtonDescriptor; }

namespace {
// The G923's: the games' axes (throttle Y, brake Rz, clutch Slider, as the G920's), unsigned, with HID++.
constexpr auto kG923HidPpDescriptor = withHidPp(withUnsignedAxes(kG923Descriptor));
// The G920's on Windows: its axes as before (signed, as tested in games), with HID++ for G HUB's force feedback
// driver, which drives a G920 only over HID++ 0x8123 (2026-11-03: with its entry and no HID++, ACC's effects were
// accepted and went nowhere).
constexpr auto kG920HidPpDescriptor = withHidPp(kDescriptorArray);
// Every axis rewritten: the last byte before the HID++ collections is the joystick's End Collection either way.
static_assert(withUnsignedAxes(kG923Descriptor)[kG923Descriptor.size() + kAxes - 1] == 0xC0,
              "all four axes became unsigned");
}  // namespace

namespace {
// Each axis is 16 bytes (Usage Page, Usage, Logical Minimum, Logical Maximum, Report Count, Report Size, Input); the
// fourth starts 3 bytes before its Usage value and ends where the buttons start.
constexpr std::size_t kAxisItemBytes = 16;
constexpr std::size_t kFourthAxisAt = kClutchUsageAt - 3;
static_assert(kDescriptor[kFourthAxisAt] == 0x05 && kDescriptor[kFourthAxisAt + kAxisItemBytes - 2] == 0x81,
              "the fourth axis is one 16-byte block, its Input item last");
// `base` with a fifth axis, a copy of the fourth (Slider), right after it (VirtualWheel::combinedPedals): two Sliders,
// Slider 0 the combined pedals and Slider 1 the clutch (DirectInput numbers Sliders in the descriptor's order).
template <std::size_t N>
constexpr std::array<std::uint8_t, N + kAxisItemBytes> withCombinedPedals(const std::array<std::uint8_t, N>& base) {
    std::array<std::uint8_t, N + kAxisItemBytes> d{};
    const std::size_t after = kFourthAxisAt + kAxisItemBytes;
    for (std::size_t i = 0; i < after; ++i) d[i] = base[i];
    for (std::size_t i = 0; i < kAxisItemBytes; ++i) d[after + i] = base[kFourthAxisAt + i];
    for (std::size_t i = after; i < N; ++i) d[i + kAxisItemBytes] = base[i];
    return d;
}
constexpr auto kG25CombinedDescriptor = withCombinedPedals(kDescriptorArray);
constexpr auto kG27CombinedDescriptor = withCombinedPedals(kG27Descriptor);
// The RGT's (VirtualWheel::rgtAxes): the same five axes, 12 buttons (a real one has 10: kRgtRealButtons) and 12
// padding bits.
constexpr auto kRgtDescriptor = withCombinedPedals(descriptorWith(kRgtButtons));
// The TMX's (VirtualWheel::brakeOnY): the four axes, 13 buttons and 11 padding bits.
constexpr auto kTmxDescriptor = descriptorWith(kTmxButtons);
static_assert(kG25CombinedDescriptor[kClutchUsageAt] == 0x36 &&
                  kG25CombinedDescriptor[kClutchUsageAt + kAxisItemBytes] == 0x36,
              "the combined pedals Slider 0, the clutch Slider 1");

// For Proton: `combined` with the clutch's Usage Dial instead of Slider (protonReportDescriptor).
template <std::size_t N>
constexpr std::array<std::uint8_t, N> withDialClutch(const std::array<std::uint8_t, N>& combined) {
    std::array<std::uint8_t, N> d = combined;
    d[kClutchUsageAt + kAxisItemBytes] = 0x37;   // Usage Dial
    return d;
}
constexpr auto kG25ProtonDescriptor = withDialClutch(kG25CombinedDescriptor);
constexpr auto kG27ProtonDescriptor = withDialClutch(kG27CombinedDescriptor);
// The RGT's for Proton: Slider 0 and Dial (Slider 1) as the real RGT's own descriptor has them (Slider, Dial).
constexpr auto kRgtProtonDescriptor = withDialClutch(kRgtDescriptor);
static_assert(kRgtProtonDescriptor[kClutchUsageAt - 1] == 0x09 && kRgtProtonDescriptor[kClutchUsageAt] == 0x36 &&
                  kRgtProtonDescriptor[kClutchUsageAt + kAxisItemBytes - 1] == 0x09 &&
                  kRgtProtonDescriptor[kClutchUsageAt + kAxisItemBytes] == 0x37,
              "the RGT's Slider 0 stays Slider, its Slider 1 is Dial");
static_assert(kG27CombinedDescriptor[kClutchUsageAt - 1] == 0x09 &&
                  kG27CombinedDescriptor[kClutchUsageAt + kAxisItemBytes - 1] == 0x09 &&
                  kG27CombinedDescriptor[kClutchUsageAt + kAxisItemBytes] == 0x36,
              "the G27's fifth axis sits where the G25's does");

// A classic wheel's descriptor (VirtualWheel::classic): `base`'s joystick items up to its HID PID block, without
// its Report ID item, then the 7-byte vendor output report and the joystick's End Collection. Walks the items.
std::vector<std::uint8_t> classicDescriptor(const std::span<const std::uint8_t> base) {
    std::vector<std::uint8_t> d;
    for (std::size_t i = 0; i < base.size();) {
        const std::uint8_t prefix = base[i];
        if (prefix == 0xFE) {   // a long item: none in these descriptors, kept as it is
            const std::size_t size = 3 + std::size_t{base[i + 1]};
            d.insert(d.end(), base.begin() + static_cast<std::ptrdiff_t>(i),
                     base.begin() + static_cast<std::ptrdiff_t>(i + size));
            i += size;
            continue;
        }
        const std::size_t size = (prefix & 3U) == 3U ? std::size_t{4} : std::size_t{prefix & 3U};
        if (prefix == 0x05 && size == 1 && base[i + 1] == 0x0F) break;   // Usage Page (PID): the force feedback block
        if (prefix != 0x85) {                                            // every item but Report ID
            d.insert(d.end(), base.begin() + static_cast<std::ptrdiff_t>(i),
                     base.begin() + static_cast<std::ptrdiff_t>(i + 1 + size));
        }
        i += 1 + size;
    }
    const std::uint8_t output[] = {
        0x35, 0x00, 0x45, 0x00,        // Physical Minimum 0, Maximum 0 (= the logical range)
        0x06, 0x00, 0xFF, 0x09, 0x01,  // Usage Page 0xFF00 (vendor), Usage 0x01
        0x15, 0x00, 0x26, 0xFF, 0x00,  // 0..255
        0x75, 0x08, 0x95, 0x07,        // 7 bytes
        0x91, 0x02,                    // Output (Data, Variable, Absolute)
        0xC0,                          // End Collection (the joystick's)
    };
    d.insert(d.end(), std::begin(output), std::end(output));
    return d;
}

}  // namespace

std::span<const std::uint8_t> reportDescriptorFor(const VirtualWheel& wheel) {
    if (wheel.classic) {
        static const std::vector<std::uint8_t> kG25Classic = classicDescriptor(kG25CombinedDescriptor);
        static const std::vector<std::uint8_t> kG27Classic = classicDescriptor(kG27CombinedDescriptor);
        return wheel.buttons == kG27Buttons ? std::span<const std::uint8_t>(kG27Classic)
                                            : std::span<const std::uint8_t>(kG25Classic);
    }
    if (wheel.makerIdentity) return kRgtRealDescriptor;
    if (wheel.rgtAxes) return kRgtDescriptor;
    if (wheel.brakeOnY) return kTmxDescriptor;
    if (wheel.combinedPedals) {
        if (wheel.buttons == kG920Buttons) return kG25CombinedDescriptor;
        if (wheel.buttons == kG27Buttons) return kG27CombinedDescriptor;
    }
    if (wheel.hidpp && wheel.buttons >= kG923Buttons) return kG923HidPpDescriptor;
    if (wheel.hidpp && !wheel.unsignedAxes && wheel.buttons == kG920Buttons) return kG920HidPpDescriptor;
    return wheelReportDescriptor(wheel.buttons);
}

std::span<const std::uint8_t> protonReportDescriptor(const VirtualWheel& wheel) {
    if (wheel.profile == "g920") return kProtonDescriptor;
    if (wheel.rgtAxes) return kRgtProtonDescriptor;
    if (wheel.combinedPedals && !wheel.classic) {
        if (wheel.buttons == kG920Buttons) return kG25ProtonDescriptor;
        if (wheel.buttons == kG27Buttons) return kG27ProtonDescriptor;
    }
    return reportDescriptorFor(wheel);
}

ReportRoute routeReport(const VirtualWheel& wheel, const std::uint8_t reportId) {
    if (wheel.classic) return {ReportRoute::To::Classic, reportId};
    if (wheel.makerIdentity) return {ReportRoute::To::Maker, reportId};
    if (!wheel.hidpp) return {ReportRoute::To::Pid, reportId};
    if (HidPp::isHidPpReport(reportId)) return {ReportRoute::To::HidPp, reportId};
    if (reportId >= kHidPpPidShift + HidPp::kLongId) {   // 0x21..: HID PID's 0x11..
        return {ReportRoute::To::Pid, static_cast<std::uint8_t>(reportId - kHidPpPidShift)};
    }
    return {};
}

std::uint8_t wirePidId(const VirtualWheel& wheel, const std::uint8_t pidId) {
    return wheel.hidpp ? static_cast<std::uint8_t>(pidId + kHidPpPidShift) : pidId;
}

std::array<std::uint8_t, kWheelInputReportSize> packWheelInput(const TargetReport& report,
                                                                const std::size_t buttonCount) {
    std::array<std::uint8_t, kWheelInputReportSize> out{};
    out[0] = kWheelInputReportId;
    putAxis(out, 1, report.steering);
    putAxis(out, 3, report.throttle);   // Y
    putAxis(out, 5, report.brake);      // Rz
    putAxis(out, 7, report.clutch);     // Slider
    // The descriptor's buttons only (19, the shifter's included; the G27's 23, the G923's 24): the rest are padding.
    const std::size_t count = buttonCount >= kG923Buttons ? kG923Buttons
                              : buttonCount > kG920Buttons ? kG27Buttons
                                                           : kG920Buttons;
    const std::uint32_t buttons = report.buttons & ((1U << count) - 1U);
    out[9] = static_cast<std::uint8_t>(buttons & 0xFFU);
    out[10] = static_cast<std::uint8_t>((buttons >> 8U) & 0xFFU);
    out[11] = static_cast<std::uint8_t>((buttons >> 16U) & 0xFFU);
    out[12] = report.hat >= 0 && report.hat <= 7 ? static_cast<std::uint8_t>(report.hat) : 8;   // 8 = centred
    return out;
}

std::array<std::uint8_t, 8> directInputOemData(const VirtualWheel& wheel) {
    // A wheel with five axes (the G25, G27, RGT) has no JOY_HWS_ISCARCTRL: each axis keeps its own.
    const bool fiveAxes = wheel.combinedPedals || wheel.rgtAxes;
    const std::uint8_t flags = fiveAxes ? kJoyHwsHasPov : kJoyHwsHasPov | kJoyHwsIsCarCtrl;
    return {flags, 0, 0, 0, static_cast<std::uint8_t>(wheel.buttons), 0, 0, 0};
}

namespace {

// A classic wheel's descriptor has no report IDs (classicDescriptor): its report is the same without the first byte.
InputReport withoutIdIfClassic(const VirtualWheel& wheel, InputReport report) {
    if (!wheel.classic || report.size == 0) return report;
    std::copy(report.bytes.begin() + 1, report.bytes.begin() + static_cast<std::ptrdiff_t>(report.size),
              report.bytes.begin());
    --report.size;
    report.bytes[report.size] = 0;
    return report;
}

}  // namespace

InputReport packInputFor(const VirtualWheel& wheel, const TargetReport& report) {
    if (wheel.makerIdentity) {
        // The real RGT's report 0x01, bit by bit from the least significant: buttons 0-9, hat 10-13 (0..7 clockwise
        // from up; 15, out of its range, when released), X 14-23 (-512..511), then Y, Rz, Slider, Dial a byte each:
        // brake, throttle, clutch (or left lever), right lever, as withRgtMode put them (0..255, released at 255).
        const auto byteOf = [](const std::int32_t value) {
            return static_cast<std::uint64_t>(std::clamp<std::int32_t>(value, 0, 65535) >> 8);
        };
        const std::int32_t x = (std::clamp<std::int32_t>(report.steering, 0, 65535) >> 6) - 512;   // -512..511
        std::uint64_t bits = report.buttons & ((1U << kRgtRealButtons) - 1U);   // Buttons 11, 12: not on a real one
        bits |= static_cast<std::uint64_t>(report.hat >= 0 && report.hat < 8 ? report.hat : 15) << 10;
        bits |= (static_cast<std::uint64_t>(x) & 0x3FFU) << 14;
        bits |= byteOf(report.brake) << 24;
        bits |= byteOf(report.throttle) << 32;
        bits |= byteOf(report.clutch) << 40;
        bits |= byteOf(report.rightLever) << 48;
        InputReport out;
        out.bytes[0] = 0x01;
        for (std::size_t i = 0; i < 7; ++i) out.bytes[1 + i] = static_cast<std::uint8_t>(bits >> (8 * i));
        out.size = 8;
        return out;
    }
    if (wheel.rgtAxes) {
        // Report ID, wheel X, brake Y, throttle Rz, clutch Slider 0, rightLever Slider 1 (the axes withRgtMode put
        // there for its mode), then the buttons and the hat.
        TargetReport swapped = report;
        swapped.throttle = report.brake;
        swapped.brake = report.throttle;
        const auto packed = packWheelInput(swapped, wheel.buttons);
        InputReport out;
        std::copy(packed.begin(), packed.begin() + 9, out.bytes.begin());   // ID, X, Y, Rz, Slider 0
        std::array<std::uint8_t, kWheelInputReportSize> lever{};
        putAxis(lever, 1, report.rightLever);
        out.bytes[9] = lever[1];
        out.bytes[10] = lever[2];
        std::copy(packed.begin() + 9, packed.end(), out.bytes.begin() + 11);
        out.size = kMaxInputReportSize;
        return out;
    }
    TargetReport axes = report;
    if (wheel.brakeOnY) {   // brake Y, throttle Rz
        axes.throttle = report.brake;
        axes.brake = report.throttle;
    }
    auto packed = packWheelInput(axes, wheel.buttons);
    if (wheel.unsignedAxes) {
        // packWheelInput wrote value - 32768 as a signed 16-bit number: its bits are the value's with the top one
        // flipped, so flipping it back gives the unsigned value (both clamped to 0..65535 alike).
        for (const std::size_t at : {std::size_t{2}, std::size_t{4}, std::size_t{6}, std::size_t{8}}) {
            packed[at] ^= 0x80U;
        }
    }
    InputReport out;
    // The combined pedals sit in the descriptor that has them only (reportDescriptorFor: the G25 and G27).
    const bool combined = wheel.combinedPedals && (wheel.buttons == kG920Buttons || wheel.buttons == kG27Buttons);
    if (!combined) {
        std::copy(packed.begin(), packed.end(), out.bytes.begin());
        out.size = packed.size();
        return withoutIdIfClassic(wheel, out);
    }
    // Report ID and three axes (7 bytes), the combined pedals (Slider 0), the clutch (Slider 1), then the buttons and
    // the hat. Axes are signed here (no wheel with combined pedals has unsignedAxes).
    std::copy(packed.begin(), packed.begin() + 7, out.bytes.begin());
    std::array<std::uint8_t, kWheelInputReportSize> combined4{};
    putAxis(combined4, 1, report.combined);
    out.bytes[7] = combined4[1];
    out.bytes[8] = combined4[2];
    out.bytes[9] = packed[7];    // the clutch, where packWheelInput put it
    out.bytes[10] = packed[8];
    std::copy(packed.begin() + 9, packed.end(), out.bytes.begin() + 11);
    out.size = kMaxInputReportSize;
    return withoutIdIfClassic(wheel, out);
}

namespace {

constexpr VirtualAccessory kVirtualAccessories[] = {
    {"tm_tmx", "TH8A", "wheelbri\\TM_TH8A", "TH8A", kTh8aVendorId, kTh8aProductId, "T500 RS Gear Shift",
     kTh8aStatePort, kTmxTh8aFirst, kTh8aButtons, false},
    {"tm_tmx", "TSS", "wheelbri\\TM_TSS", "TSS", kTssVendorId, kTssProductId, "TSS Handbrake", kTssStatePort,
     kTmxTssFirst, kTssButtons, true},
};

// The TH8A's: a joystick, report 1 with its 10 buttons, 6 padding bits, X and Y 0..255.
constexpr std::uint8_t kTh8aDescriptor[] = {
    0x05, 0x01,         // Usage Page (Generic Desktop)
    0x09, 0x04,         // Usage (Joystick)
    0xA1, 0x01,         // Collection (Application)
    0x85, kAccessoryInputReportId,
    0x05, 0x09,         //   Usage Page (Button)
    0x19, 0x01,         //   Usage Minimum (1)
    0x29, 0x0A,         //   Usage Maximum (10)
    0x15, 0x00,         //   Logical Minimum (0)
    0x25, 0x01,         //   Logical Maximum (1)
    0x75, 0x01,         //   Report Size (1)
    0x95, 0x0A,         //   Report Count (10)
    0x81, 0x02,         //   Input (Data, Var, Abs)
    0x75, 0x06,         //   Report Size (6)
    0x95, 0x01,         //   Report Count (1)
    0x81, 0x03,         //   Input (Const): padding
    0x05, 0x01,         //   Usage Page (Generic Desktop)
    0x09, 0x30,         //   Usage (X)
    0x09, 0x31,         //   Usage (Y)
    0x15, 0x00,         //   Logical Minimum (0)
    0x26, 0xFF, 0x00,   //   Logical Maximum (255)
    0x75, 0x08,         //   Report Size (8)
    0x95, 0x02,         //   Report Count (2)
    0x81, 0x02,         //   Input (Data, Var, Abs)
    0xC0,               // End Collection
};
static_assert(kTh8aButtons == 10, "kTh8aDescriptor declares 10 buttons");

// The TSS Handbrake's: the same with 3 buttons (as a real one's: its firmware's descriptor, captures/tmx), 13 padding
// bits. Games use buttons 1 and 2 (kTssButtons) and Y.
constexpr std::uint8_t kTssDescriptor[] = {
    0x05, 0x01,         // Usage Page (Generic Desktop)
    0x09, 0x04,         // Usage (Joystick)
    0xA1, 0x01,         // Collection (Application)
    0x85, kAccessoryInputReportId,
    0x05, 0x09,         //   Usage Page (Button)
    0x19, 0x01,         //   Usage Minimum (1)
    0x29, 0x03,         //   Usage Maximum (3)
    0x15, 0x00,         //   Logical Minimum (0)
    0x25, 0x01,         //   Logical Maximum (1)
    0x75, 0x01,         //   Report Size (1)
    0x95, 0x03,         //   Report Count (3)
    0x81, 0x02,         //   Input (Data, Var, Abs)
    0x75, 0x0D,         //   Report Size (13)
    0x95, 0x01,         //   Report Count (1)
    0x81, 0x03,         //   Input (Const): padding
    0x05, 0x01,         //   Usage Page (Generic Desktop)
    0x09, 0x30,         //   Usage (X)
    0x09, 0x31,         //   Usage (Y)
    0x15, 0x00,         //   Logical Minimum (0)
    0x26, 0xFF, 0x00,   //   Logical Maximum (255)
    0x75, 0x08,         //   Report Size (8)
    0x95, 0x02,         //   Report Count (2)
    0x81, 0x02,         //   Input (Data, Var, Abs)
    0xC0,               // End Collection
};
static_assert(kTssButtons <= 3, "kTssDescriptor declares 3 buttons");

}  // namespace

std::span<const VirtualAccessory> virtualAccessories() { return kVirtualAccessories; }

std::vector<const VirtualAccessory*> virtualAccessoriesOf(const std::string_view profile) {
    std::vector<const VirtualAccessory*> found;
    for (const VirtualAccessory& accessory : kVirtualAccessories) {
        if (accessory.profile == profile) found.push_back(&accessory);
    }
    return found;
}

const VirtualAccessory* virtualAccessoryForHardwareId(const std::string_view hardwareId) {
    for (const VirtualAccessory& accessory : kVirtualAccessories) {
        if (sameIgnoringCase(accessory.hardwareId, hardwareId)) return &accessory;
    }
    return nullptr;
}

std::span<const std::uint8_t> accessoryReportDescriptor(const VirtualAccessory& accessory) {
    if (accessory.handbrake) return kTssDescriptor;
    return kTh8aDescriptor;
}

std::array<std::uint8_t, kAccessoryInputReportSize> packAccessoryInput(const VirtualAccessory& accessory,
                                                                       const TargetReport& report) {
    const Accessory as{accessory.name,        accessory.vendorId, accessory.productId, accessory.product,
                       accessory.firstButton, accessory.buttons,  accessory.handbrake};
    const std::uint32_t buttons = accessoryButtons(as, report.buttons);   // at most 16 (the report's two bytes)
    constexpr std::uint8_t kCentre = 0x80;
    const std::uint8_t y =
        accessory.handbrake ? static_cast<std::uint8_t>(std::clamp<std::int32_t>(report.handbrake, 0, 65535) >> 8)
                            : kCentre;
    return {kAccessoryInputReportId, static_cast<std::uint8_t>(buttons & 0xFFU),
            static_cast<std::uint8_t>((buttons >> 8U) & 0xFFU), kCentre, y};
}

TargetReport neutralReport() {
    TargetReport r;
    r.steering = 32768;
    r.throttle = 65535;
    r.brake = 65535;
    r.clutch = 65535;
    r.handbrake = 65535;   // encoded as the pedals: released (the TSS's lever at the top), not pulled
    r.buttons = 0;
    r.hat = kHatCentered;
    r.combined = combinedPedals(r);
    return r;
}

}  // namespace wheelbri

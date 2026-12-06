// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "wheelbri/HidPid.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace wheelbri {

// A maker's own HID PID layout translated to WheelBri's, for HidPid (VirtualWheel::makerPid: the TMX's "tmx-tm"
// identity, with the HID PID block Thrustmaster's tmhidusb.sys shows Windows, captures/tmx/README.md). Thrustmaster's
// tmpid.dll crashed DiRT Rally 2.0 with WheelBri's own layout (2026-12-06) and plays standard HID PID effects with this
// one: each report becomes the same report in WheelBri's layout, so HidPid does the rest as for Windows' driver (its
// blocks, slots, timing, quiet-game rules). Thrustmaster's reports, report ID removed; "/n" = a field n bits wide:
//
//   0x0B Set Effect   block, type 1..8, trigger/5 dir-enable/1 X/1 Y/1, duration ms/16 (FFFF none), direction
//                     0..255 = 0..360 degrees, repeat/16, offsets 2x16, start delay ms/16       -> 0x11
//   0x0C Set Envelope block/16, attack ms/16, attack level 0..127, fade ms/16, fade level 0..127  -> 0x12
//   0x0D Set Constant block/16, magnitude -127..127                                                 -> 0x15
//   0x0E Set Periodic block/16, magnitude 0..127, offset -127..127, phase 0..255, period ms/16      -> 0x14
//   0x0F Set Condition block, axis (0 X, 1 Y), +coef, -coef -100..100, centre -500..500/16,
//                     dead band 0..1000/16, +sat, -sat 0..100                                       -> 0x13
//   0x51 Effect Operation block, op 1 stop / 2 start / 3 start solo, loops                          -> 0x1A
//   0x52 Device Control 1 reset, 2 stop all, 3 enable, 4 disable, 5 pause, 6 continue               -> 0x1C
//   0x43 Device Gain 0..128                                                                         -> 0x1D
//   feature 0x15 Create New Effect [type]  -> HidPid's Create New Effect (0x11), WheelBri's type for it
//   feature 0x16 Block Load (read)          -> HidPid's (0x12) as [0x16, status, block]
//   feature 0x0B PID Pool (read)            -> [0x0B, pool size 15 bits LE | device managed, max simultaneous]
//   feature 0x50 Block Free [block]         -> HidPid's Block Free (output 0x1B)
//
// Thrustmaster's own reports (vendor 0x40 the rotation range, 0x42, 0x58, 0x59, 0x5F, 0x81, features 0xEF and 0xF0)
// and anything else go nowhere: the driver logs them. Thread-safe as HidPid is (it keeps no state of its own).
class MakerPid {
public:
    static constexpr std::uint8_t kSetEffect = 0x0B, kSetEnvelope = 0x0C, kSetConstant = 0x0D, kSetPeriodic = 0x0E,
                                  kSetCondition = 0x0F, kEffectOperation = 0x51, kDeviceControl = 0x52,
                                  kDeviceGain = 0x43;
    static constexpr std::uint8_t kPool = 0x0B, kCreateNewEffect = 0x15, kBlockLoad = 0x16, kBlockFree = 0x50;
    static constexpr std::uint16_t kPoolSize = 0x7FFF;   // the most the field holds
    // Its Create New Effect's types: constant, square, triangle, sine, saw up, saw down, spring, damper.
    static constexpr std::uint8_t kEffectTypes = 8;

    explicit MakerPid(HidPid& pid) : pid_(pid) {}

    // Output report written by the host (report ID removed).
    void output(std::uint8_t reportId, std::span<const std::uint8_t> data, std::int64_t nowMs);
    // Feature report written by the host (report ID removed).
    void setFeature(std::uint8_t reportId, std::span<const std::uint8_t> data, std::int64_t nowMs);
    // Feature report read by the host: fills `out` (report ID at [0]); the size written, 0 = not answered.
    [[nodiscard]] std::size_t getFeature(std::uint8_t reportId, std::span<std::uint8_t> out) const;

    // WheelBri's effect type (HidPid's order, 1..12) for Thrustmaster's (1..8); 0 for none.
    [[nodiscard]] static std::uint8_t wheelbriType(std::uint8_t makerType);

private:
    HidPid& pid_;
};

}  // namespace wheelbri

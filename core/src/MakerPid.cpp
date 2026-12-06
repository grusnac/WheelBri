// SPDX-License-Identifier: GPL-3.0-or-later
#include "wheelbri/MakerPid.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace wheelbri {

namespace {

std::uint16_t le16(const std::span<const std::uint8_t> d, const std::size_t at) {
    return static_cast<std::uint16_t>(d[at] | (d[at + 1] << 8));
}

std::int8_t s8(const std::uint8_t byte) { return static_cast<std::int8_t>(byte); }

// `value` of `range` (its logical maximum) on WheelBri's 0..10000 scale, rounded and kept in -10000..10000.
std::int32_t scaled(const double value, const double range) {
    return std::clamp(static_cast<std::int32_t>(std::lround(value * 10000.0 / range)), -10000, 10000);
}

template <std::size_t N>
void put16(std::array<std::uint8_t, N>& out, const std::size_t at, const std::int32_t value) {
    const auto v = static_cast<std::uint16_t>(value);
    out[at] = static_cast<std::uint8_t>(v & 0xFFU);
    out[at + 1] = static_cast<std::uint8_t>(v >> 8U);
}

template <std::size_t N>
void put32(std::array<std::uint8_t, N>& out, const std::size_t at, const std::uint32_t value) {
    for (std::size_t i = 0; i < 4; ++i) out[at + i] = static_cast<std::uint8_t>(value >> (8 * i));
}

// A 16-bit block number as HidPid's 8-bit one; 0 when out of its range (0 means "no block yet" to HidPid: never sent).
std::uint8_t block8(const std::uint16_t block) { return block <= 0xFF ? static_cast<std::uint8_t>(block) : 0; }

}  // namespace

std::uint8_t MakerPid::wheelbriType(const std::uint8_t makerType) {
    // Thrustmaster's order (constant, square, triangle, sine, saw up, saw down, spring, damper) in HidPid's
    // (constant, ramp, square, sine, triangle, saw up, saw down, spring, damper, inertia, friction, custom).
    constexpr std::array<std::uint8_t, kEffectTypes> kTypes = {1, 3, 5, 4, 6, 7, 8, 9};
    return makerType >= 1 && makerType <= kEffectTypes ? kTypes[makerType - 1] : 0;
}

void MakerPid::output(const std::uint8_t reportId, const std::span<const std::uint8_t> d, const std::int64_t nowMs) {
    switch (reportId) {
        case kSetEffect: {
            if (d.size() < 14 || d[0] == 0) return;
            const std::uint8_t type = wheelbriType(d[1]);
            if (type == 0) return;
            std::array<std::uint8_t, 21> out{};
            out[0] = d[0];
            out[1] = type;
            put16(out, 2, le16(d, 3));    // duration ms, FFFF none
            put16(out, 4, le16(d, 6));    // trigger repeat
            put16(out, 8, le16(d, 12));   // start delay ms
            out[10] = 0xFF;               // gain: Thrustmaster's Set Effect has none
            out[11] = 0xFF;               // no trigger button
            const std::uint8_t flags = d[2];   // trigger 0-4, direction enable 5, X 6, Y 7
            out[12] = static_cast<std::uint8_t>(((flags >> 6) & 1U) | (((flags >> 7) & 1U) << 1) |
                                                (((flags >> 5) & 1U) << 2));
            put16(out, 13, static_cast<std::int32_t>(std::lround(d[5] * 32767.0 / 255.0)));   // 0..360 degrees
            pid_.output(HidPid::kSetEffect, out, nowMs);
            break;
        }
        case kSetEnvelope: {
            if (d.size() < 8) return;
            const std::uint8_t block = block8(le16(d, 0));
            if (block == 0) return;
            std::array<std::uint8_t, 13> out{};
            out[0] = block;
            put16(out, 1, scaled(d[4], 127.0));   // attack level
            put16(out, 3, scaled(d[7], 127.0));   // fade level
            put32(out, 5, le16(d, 2));            // attack ms
            put32(out, 9, le16(d, 5));            // fade ms
            pid_.output(HidPid::kSetEnvelope, out, nowMs);
            break;
        }
        case kSetConstant: {
            if (d.size() < 3) return;
            const std::uint8_t block = block8(le16(d, 0));
            if (block == 0) return;
            std::array<std::uint8_t, 3> out{};
            out[0] = block;
            put16(out, 1, scaled(s8(d[2]), 127.0));
            pid_.output(HidPid::kSetConstant, out, nowMs);
            break;
        }
        case kSetPeriodic: {
            if (d.size() < 7) return;
            const std::uint8_t block = block8(le16(d, 0));
            if (block == 0) return;
            std::array<std::uint8_t, 11> out{};
            out[0] = block;
            put16(out, 1, scaled(d[2], 127.0));                                        // magnitude
            put16(out, 3, scaled(s8(d[3]), 127.0));                                    // offset
            put16(out, 5, static_cast<std::int32_t>(std::lround(d[4] * 36000.0 / 255.0)));   // phase, 1/100 degree
            put32(out, 7, le16(d, 5));                                                 // period ms
            pid_.output(HidPid::kSetPeriodic, out, nowMs);
            break;
        }
        case kSetCondition: {
            if (d.size() < 10 || d[0] == 0) return;
            std::array<std::uint8_t, 14> out{};
            out[0] = d[0];
            out[1] = d[1];                                                       // 0 X, 1 Y
            put16(out, 2, scaled(static_cast<std::int16_t>(le16(d, 4)), 500.0));   // centre
            put16(out, 4, scaled(s8(d[2]), 100.0));                              // +coefficient
            put16(out, 6, scaled(s8(d[3]), 100.0));                              // -coefficient
            put16(out, 8, std::max(0, scaled(d[8], 100.0)));                     // +saturation
            put16(out, 10, std::max(0, scaled(d[9], 100.0)));                    // -saturation
            put16(out, 12, std::max(0, scaled(le16(d, 6), 1000.0)));             // dead band
            pid_.output(HidPid::kSetCondition, out, nowMs);
            break;
        }
        case kEffectOperation: {
            if (d.size() < 3 || d[0] == 0) return;
            constexpr std::array<std::uint8_t, 4> kOps = {0, 3, 1, 2};   // stop, start, start solo as HidPid's
            if (d[1] < 1 || d[1] > 3) return;
            const std::array<std::uint8_t, 3> out = {d[0], kOps[d[1]], d[2]};
            pid_.output(HidPid::kEffectOperation, out, nowMs);
            break;
        }
        case kDeviceControl: {
            if (d.empty() || d[0] < 1 || d[0] > 6) return;
            // reset, stop all, enable, disable, pause, continue as HidPid's (enable 1, disable 2, stop all 3,
            // reset 4, pause 5, continue 6)
            constexpr std::array<std::uint8_t, 7> kCommands = {0, 4, 3, 1, 2, 5, 6};
            const std::array<std::uint8_t, 1> out = {kCommands[d[0]]};
            pid_.output(HidPid::kDeviceControl, out, nowMs);
            break;
        }
        case kDeviceGain: {
            if (d.empty()) return;
            const std::array<std::uint8_t, 1> out = {
                static_cast<std::uint8_t>(std::min(255L, std::lround(std::min<int>(d[0], 128) * 255.0 / 128.0)))};
            pid_.output(HidPid::kDeviceGain, out, nowMs);
            break;
        }
        default: break;
    }
}

void MakerPid::setFeature(const std::uint8_t reportId, const std::span<const std::uint8_t> d,
                          const std::int64_t nowMs) {
    if (reportId == kCreateNewEffect) {
        const std::array<std::uint8_t, 1> type = {wheelbriType(d.empty() ? 0 : d[0])};
        pid_.setFeature(HidPid::kCreateNewEffect, type, nowMs);
    } else if (reportId == kBlockFree && !d.empty() && d[0] != 0) {
        const std::array<std::uint8_t, 1> block = {d[0]};
        pid_.output(HidPid::kBlockFree, block, nowMs);
    }
}

std::size_t MakerPid::getFeature(const std::uint8_t reportId, const std::span<std::uint8_t> out) const {
    if (reportId == kBlockLoad) {
        if (out.size() < 3) return 0;
        std::array<std::uint8_t, 8> load{};   // HidPid's: [0x12, block, status, pool free LE16]
        if (pid_.getFeature(HidPid::kBlockLoad, load) < 3) return 0;
        out[0] = kBlockLoad;
        out[1] = load[2];
        out[2] = load[1];
        return 3;
    }
    if (reportId == kPool) {
        if (out.size() < 4) return 0;
        constexpr std::uint16_t kDeviceManaged = 0x8000;
        constexpr std::uint16_t pool = kPoolSize | kDeviceManaged;
        out[0] = kPool;
        out[1] = static_cast<std::uint8_t>(pool & 0xFFU);
        out[2] = static_cast<std::uint8_t>(pool >> 8U);
        out[3] = static_cast<std::uint8_t>(HidPid::kMaxSlots);
        return 4;
    }
    return 0;
}

}  // namespace wheelbri

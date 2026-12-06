// SPDX-License-Identifier: GPL-3.0-or-later
// Thrustmaster's HID PID reports to the TMX's maker's identity (MakerPid.hpp: tmhidusb.sys's block 1) translated to
// WheelBri's own for HidPid. The sequences are what Thrustmaster's tmpid.dll sent in DiRT Rally 2.0
// (wheelbri-driver-2026-12-06-04.log, report ID first).

#include "wheelbri/HidPid.hpp"
#include "wheelbri/MakerPid.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

using namespace wheelbri;

namespace {

std::vector<std::uint8_t> hex(const std::string& text) {
    std::vector<std::uint8_t> bytes;
    for (std::size_t i = 0; i + 1 < text.size(); i += 3) {
        bytes.push_back(static_cast<std::uint8_t>(std::stoul(text.substr(i, 2), nullptr, 16)));
    }
    return bytes;
}

struct Rig {
    std::vector<FfbPacket> packets;
    HidPid pid{[this](const FfbPacket& p) { packets.push_back(p); }, [](LogLevel, const std::string&) {}};
    MakerPid maker{pid};

    // A logged report "0d 01 00 06": its ID, then its data, as the driver hands it over.
    void out(const std::string& report, const std::int64_t nowMs) {
        const std::vector<std::uint8_t> bytes = hex(report);
        maker.output(bytes[0], std::span(bytes).subspan(1), nowMs);
    }
    void feature(const std::string& report, const std::int64_t nowMs) {
        const std::vector<std::uint8_t> bytes = hex(report);
        maker.setFeature(bytes[0], std::span(bytes).subspan(1), nowMs);
    }
    [[nodiscard]] std::array<std::uint8_t, 8> read(const std::uint8_t id, std::size_t* size = nullptr) const {
        std::array<std::uint8_t, 8> answer{};
        const std::size_t n = maker.getFeature(id, answer);
        if (size != nullptr) *size = n;
        return answer;
    }
    [[nodiscard]] const FfbPacket* lastPlaying(const FfbEffectType type) const {
        for (auto it = packets.rbegin(); it != packets.rend(); ++it) {
            if (it->kind == FfbPacket::Kind::SlotState && it->effect.type == type) return it->playing ? &*it : nullptr;
        }
        return nullptr;
    }
    // Its setup as tmpid.dll did it: blocks 1 constant, 2 spring, 3 and 4 dampers, each Created, Block Loaded and Set.
    void setUp() {
        for (const auto& [type, block] : {std::pair{"01", 1}, std::pair{"07", 2}, std::pair{"08", 3},
                                          std::pair{"08", 4}}) {
            feature(std::string("15 ") + type, 0);
            const auto load = read(MakerPid::kBlockLoad);
            EXPECT_EQ(load[1], 1) << type;       // ok
            EXPECT_EQ(load[2], block) << type;   // the next block
            out("0b 0" + std::to_string(block) + " " + type + " 40 ff ff 00 00 00 ff ff ff ff 00 00", 0);
        }
    }
};

}  // namespace

// Thrustmaster's types (constant, square, triangle, sine, saw up, saw down, spring, damper) as HidPid's.
TEST(MakerPid, ItsEffectTypesAreHidPidsTypes) {
    EXPECT_EQ(MakerPid::wheelbriType(1), 1);   // constant
    EXPECT_EQ(MakerPid::wheelbriType(2), 3);   // square
    EXPECT_EQ(MakerPid::wheelbriType(3), 5);   // triangle
    EXPECT_EQ(MakerPid::wheelbriType(4), 4);   // sine
    EXPECT_EQ(MakerPid::wheelbriType(5), 6);   // saw up
    EXPECT_EQ(MakerPid::wheelbriType(6), 7);   // saw down
    EXPECT_EQ(MakerPid::wheelbriType(7), 8);   // spring
    EXPECT_EQ(MakerPid::wheelbriType(8), 9);   // damper
    EXPECT_EQ(MakerPid::wheelbriType(0), 0);
    EXPECT_EQ(MakerPid::wheelbriType(9), 0);
}

// The steering force: Set Constant on block 1 (-127..127) started with op 2 plays as a constant of m / 127.
TEST(MakerPid, TheConstantForcePlaysAsTmpidSendsIt) {
    Rig r;
    r.setUp();
    r.out("0c 01 00 00 00 0c 00 00 0c", 0);   // its envelope: no attack or fade time
    r.out("0d 01 00 06", 10);
    r.out("51 01 02 01", 10);                 // start block 1
    const FfbPacket* p = r.lastPlaying(FfbEffectType::Constant);
    ASSERT_NE(p, nullptr);
    EXPECT_NEAR(p->effect.constantLevel, 6.0F / 127.0F, 1e-3F);
    EXPECT_NEAR(p->effect.gain, 1.0F, 1e-3F);   // Thrustmaster's Set Effect has no gain: full

    r.out("0d 01 00 cc", 20);                 // -52, as in a corner
    p = r.lastPlaying(FfbEffectType::Constant);
    ASSERT_NE(p, nullptr);
    EXPECT_NEAR(p->effect.constantLevel, -52.0F / 127.0F, 1e-3F);

    r.out("51 01 01 01", 30);                 // op 1: stop
    EXPECT_EQ(r.lastPlaying(FfbEffectType::Constant), nullptr);
}

// The damper on block 4: axis 0 (X), +/-25 of 100, full saturation, no dead band, as HidPid's 0.25 and 1.
TEST(MakerPid, TheDamperPlaysWithItsCoefficients) {
    Rig r;
    r.setUp();
    r.out("0f 04 00 19 19 00 00 00 00 64 64", 0);
    r.out("51 04 02 01", 0);
    const FfbPacket* p = r.lastPlaying(FfbEffectType::Damper);
    ASSERT_NE(p, nullptr);
    EXPECT_NEAR(p->effect.condition.positiveCoefficient, 0.25F, 1e-3F);
    EXPECT_NEAR(p->effect.condition.negativeCoefficient, 0.25F, 1e-3F);
    EXPECT_NEAR(p->effect.condition.positiveSaturation, 1.0F, 1e-3F);
    EXPECT_NEAR(p->effect.condition.deadband, 0.0F, 1e-3F);
}

// A periodic effect: magnitude 0..127, offset -127..127, phase 0..255, period ms, as HidPid's.
TEST(MakerPid, APeriodicEffectKeepsItsMagnitudeAndPeriod) {
    Rig r;
    r.feature("15 04", 0);   // sine
    r.out("0b 01 04 40 ff ff 00 00 00 ff ff ff ff 00 00", 0);
    r.out("0e 01 00 7f 00 00 64 00", 0);   // full magnitude, 100 ms
    r.out("51 01 02 01", 0);
    const FfbPacket* p = r.lastPlaying(FfbEffectType::Sine);
    ASSERT_NE(p, nullptr);
    EXPECT_NEAR(p->effect.periodic.magnitude, 1.0F, 1e-3F);
    EXPECT_NEAR(p->effect.periodic.periodMs, 100.0F, 1e-3F);
}

// Block Free gives the block back to HidPid: the next Create New Effect gets it again.
TEST(MakerPid, BlockFreeGivesTheBlockBack) {
    Rig r;
    r.setUp();
    r.feature("50 01", 0);
    r.feature("15 01", 0);
    EXPECT_EQ(r.read(MakerPid::kBlockLoad)[2], 1);
}

// Thrustmaster's own reports (its range, its 64-byte poll) and reports for no block play nothing.
TEST(MakerPid, ItsOwnReportsAndBlockZeroPlayNothing) {
    Rig r;
    r.out("40 11 55 d5", 0);
    r.out("59 00 00 00 00 00 f3 2f 91 01", 0);
    r.out("0d 00 00 7f", 0);
    r.out("0d 00 01 7f", 0);   // block 256: past HidPid's range
    r.out("51 00 02 01", 0);
    r.out("51 01 07 01", 0);   // no such operation
    EXPECT_TRUE(r.packets.empty());
}

// PID Pool: [0x0B, pool size 15 bits LE | "device managed" in the top bit, HidPid's blocks]; nothing else answered.
TEST(MakerPid, PoolAndNothingElseIsAnswered) {
    const Rig r;
    std::size_t n = 0;
    const auto pool = r.read(MakerPid::kPool, &n);
    EXPECT_EQ(n, 4U);
    EXPECT_EQ(pool[1] | ((pool[2] & 0x7F) << 8), MakerPid::kPoolSize);
    EXPECT_EQ(pool[2] & 0x80, 0x80);
    EXPECT_EQ(pool[3], HidPid::kMaxSlots);
    for (const std::uint8_t id : {std::uint8_t{0x15}, std::uint8_t{0x50}, std::uint8_t{0xEF}, std::uint8_t{0xF0}}) {
        (void)r.read(id, &n);
        EXPECT_EQ(n, 0U) << int(id);
    }
    std::array<std::uint8_t, 2> small{};
    EXPECT_EQ(r.maker.getFeature(MakerPid::kBlockLoad, small), 0U);
    std::array<std::uint8_t, 3> three{};
    EXPECT_EQ(r.maker.getFeature(MakerPid::kPool, three), 0U);
}

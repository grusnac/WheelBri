// SPDX-License-Identifier: GPL-3.0-or-later
// The target's centring spring (CentringSpring.hpp): only the G25 and G27 have one (Logitech's software did), [ffb]
// centring_spring = 0..100 in their mapping, and FfbController plays it in a slot of its own whatever the game does.

#include "wheelbri/CentringSpring.hpp"
#include "wheelbri/DeviceProfile.hpp"
#include "wheelbri/EmulatorConfig.hpp"
#include "wheelbri/FfbController.hpp"
#include "wheelbri/IniDocument.hpp"
#include "wheelbri/MappingEdit.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

using namespace wheelbri;

namespace {

constexpr std::uint64_t kMs = 1'000'000;

class RecordingSink final : public IFfbSink {
public:
    bool play(const std::size_t slot, const FfbEffect& effect) override {
        plays.push_back({slot, effect});
        return accept;
    }
    void stop(const std::size_t slot) override { stops.push_back(slot); }
    void stopAll() override { ++stopAlls; }

    struct Play {
        std::size_t slot;
        FfbEffect effect;
    };
    [[nodiscard]] std::size_t springPlays() const {
        std::size_t n = 0;
        for (const Play& p : plays) n += p.slot == IFfbSink::kCentringSpringSlot ? 1 : 0;
        return n;
    }
    std::vector<Play> plays;
    std::vector<std::size_t> stops;
    int stopAlls = 0;
    bool accept = true;
};

FfbSafetyConfig limits(const float cap = 1.0F) {
    FfbSafetyConfig config;
    config.masterGain = 1.0F;
    config.maxMagnitude = cap;
    return config;
}

FfbPacket packet(const FfbPacket::Kind kind, const std::uint8_t slot = 0, const bool playing = false) {
    FfbPacket p;
    p.kind = kind;
    p.slot = slot;
    p.playing = playing;
    return p;
}

EmulatorConfigResult load(const std::string& text) { return loadEmulatorConfig(IniDocument::parse(text).document); }

}  // namespace

// A force from the wheel's position, never the wheel's own spring effect (a Moza R3 drops its rotation limit while one
// plays): percent / 100 times the curve at the position (kCentringSpringCurve), with the position's sign; 0..100
// percent, NaN is none.
TEST(CentringSpring, TheForceFollowsThePositionWithItsSign) {
    const FfbEffect e = centringSpringForce(25.0F, 0.8F);
    EXPECT_EQ(e.type, FfbEffectType::Constant);
    EXPECT_NEAR(e.constantLevel, 0.25F * 0.956925F, 1e-5F);
    EXPECT_NEAR(centringSpringForce(25.0F, -0.8F).constantLevel, -0.25F * 0.956925F, 1e-5F);
    EXPECT_FLOAT_EQ(centringSpringForce(25.0F, 0.0F).constantLevel, 0.0F);
    EXPECT_NEAR(centringSpringForce(150.0F, 1.0F).constantLevel, 1.0F, 1e-6F);
    EXPECT_NEAR(centringSpringForce(100.0F, 3.0F).constantLevel, 1.0F, 1e-6F);   // past the end: full, no more
    EXPECT_FLOAT_EQ(centringSpringForce(-5.0F, 1.0F).constantLevel, 0.0F);
    constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
    EXPECT_FLOAT_EQ(centringSpringForce(kNaN, 1.0F).constantLevel, 0.0F);
    EXPECT_FLOAT_EQ(centringSpringForce(50.0F, kNaN).constantLevel, 0.0F);
}

// The curve the user drew: most of the strength soon after the centre, all of it at the lock; never above it.
TEST(CentringSpring, MostOfTheForceSoonAfterTheCentre) {
    const auto at = [](const float x) { return centringSpringForce(100.0F, x).constantLevel; };
    EXPECT_NEAR(at(0.2F), 0.474829F, 1e-5F);   // 90 degrees on a 900 wheel: a plain line gave 0.2
    EXPECT_NEAR(at(0.4F), 0.735420F, 1e-5F);
    EXPECT_NEAR(at(0.6F), 0.878436F, 1e-5F);
    EXPECT_NEAR(at(0.8F), 0.956925F, 1e-5F);
    float before = 0.0F;
    for (int i = 1; i <= 100; ++i) {   // rises all the way, never past the strength
        const float now = at(static_cast<float>(i) / 100.0F);
        EXPECT_GT(now, before) << i;
        EXPECT_LE(now, 1.0F + 1e-6F) << i;
        before = now;
    }
    EXPECT_NEAR(centringSpringForce(50.0F, 0.4F).constantLevel, 0.5F * 0.735420F, 1e-5F);   // the strength scales it
}

// Only the targets whose own software had one: the G25 and G27, not the G920 or G923.
TEST(CentringSpring, OnlyTheG25AndG27HaveOne) {
    for (const char* name : {"g25", "g27"}) {
        const auto profile = makeProfile(name);
        ASSERT_NE(profile, nullptr) << name;
        EXPECT_TRUE(profile->identity().centringSpring) << name;
    }
    for (const char* name : {"g920", "g923"}) {
        const auto profile = makeProfile(name);
        ASSERT_NE(profile, nullptr) << name;
        EXPECT_FALSE(profile->identity().centringSpring) << name;
    }
}

// [ffb] centring_spring: 0..100, off when left out; out of range or not a number is an error and stays off.
TEST(CentringSpring, TheConfigReadsZeroToAHundred) {
    EXPECT_FLOAT_EQ(load("").config.centringSpringPercent, 0.0F);
    const auto set = load("[ffb]\ncentring_spring = 25\n");
    EXPECT_TRUE(set.errors.empty());
    EXPECT_FLOAT_EQ(set.config.centringSpringPercent, 25.0F);
    for (const char* bad : {"101", "-1", "nan", "strong"}) {
        const auto result = load(std::string("[ffb]\ncentring_spring = ") + bad + "\n");
        EXPECT_FALSE(result.errors.empty()) << bad;
        EXPECT_FLOAT_EQ(result.config.centringSpringPercent, 0.0F) << bad;
    }
}

// The Mapping tab writes it to [ffb] and reads it back; a file that never had it gains no line while it is off.
TEST(CentringSpring, TheMappingWritesAndReadsIt) {
    const std::string base = "[emulator]\ntarget_profile = g25\n[ffb]\nmaster_gain = 1.0\n";
    MappingModel model = mappingModel(load(base).config);
    EXPECT_FLOAT_EQ(model.centringSpringPercent, 0.0F);
    const MappingWriteResult same = writeMapping(base, model);
    ASSERT_TRUE(same.error.empty()) << same.error;
    EXPECT_EQ(same.text.find("centring_spring"), std::string::npos);

    model.centringSpringPercent = 40.0F;
    const MappingWriteResult written = writeMapping(base, model);
    ASSERT_TRUE(written.error.empty()) << written.error;
    const auto again = load(written.text);
    EXPECT_TRUE(again.errors.empty());
    EXPECT_FLOAT_EQ(again.config.centringSpringPercent, 40.0F);

    model.centringSpringPercent = 120.0F;
    EXPECT_FALSE(writeMapping(base, model).error.empty());
}

// Played in its own slot as a constant force, through the limiter (its cap and slew), re-sent as the wheel moves at
// most every minUpdateNs; nothing changed, nothing re-sent.
TEST(CentringSpring, PlaysInItsOwnSlotThroughTheLimiter) {
    RecordingSink sink;
    FfbController controller(sink, limits(0.6F));
    controller.update(0);
    EXPECT_TRUE(sink.plays.empty());   // off until set
    controller.setCentringSpring(100.0F);
    controller.setSteering(0.9F);
    controller.update(1 * kMs);
    ASSERT_EQ(sink.plays.size(), 1U);
    EXPECT_EQ(sink.plays[0].slot, IFfbSink::kCentringSpringSlot);
    EXPECT_EQ(sink.plays[0].effect.type, FfbEffectType::Constant);
    EXPECT_FLOAT_EQ(sink.plays[0].effect.constantLevel, 0.0F);   // starts from none: the slew
    EXPECT_TRUE(controller.centringSpringPlaying());
    controller.update(2 * kMs);   // within minUpdateNs: held back
    EXPECT_EQ(sink.plays.size(), 1U);
    for (std::uint64_t t = 5; t <= 100; t += 4) controller.update(t * kMs);
    EXPECT_FLOAT_EQ(sink.plays.back().effect.constantLevel, 0.6F);   // more asked (0.9 turned), the cap
    const std::size_t settled = sink.springPlays();
    controller.update(200 * kMs);
    EXPECT_EQ(sink.springPlays(), settled);   // nothing changed

    controller.setSteering(-0.2F);   // turned left: the force follows, towards the centre
    for (std::uint64_t t = 204; t <= 300; t += 4) controller.update(t * kMs);
    EXPECT_NEAR(sink.plays.back().effect.constantLevel, -0.474829F, 1e-4F);   // the curve at 0.2

    controller.setCentringSpring(0.0F);    // off: stopped
    controller.update(400 * kMs);
    ASSERT_EQ(sink.stops.size(), 1U);
    EXPECT_EQ(sink.stops[0], IFfbSink::kCentringSpringSlot);
    EXPECT_FALSE(controller.centringSpringPlaying());
}

// The game cannot take it away: its "stop all" and its silence (the watchdog) leave the spring playing.
TEST(CentringSpring, TheGameCannotStopIt) {
    RecordingSink sink;
    FfbController controller(sink, limits());
    controller.setCentringSpring(25.0F);
    controller.onPacket(packet(FfbPacket::Kind::StopAll), 0);
    controller.update(0);
    ASSERT_EQ(sink.springPlays(), 1U);
    controller.update(2000 * kMs);   // long past the watchdog
    EXPECT_TRUE(controller.watchdogTripped());
    EXPECT_TRUE(sink.stops.empty());
    EXPECT_TRUE(controller.centringSpringPlaying());
}

// WheelBri stopping everything (the loop ended, the wheel came back) stops it too; the next update plays it again.
TEST(CentringSpring, StopAllStopsItAndTheNextUpdatePlaysItAgain) {
    RecordingSink sink;
    FfbController controller(sink, limits());
    controller.setCentringSpring(25.0F);
    controller.update(0);
    controller.stopAll();
    EXPECT_EQ(sink.stopAlls, 1);
    EXPECT_FALSE(controller.centringSpringPlaying());
    controller.update(10 * kMs);
    EXPECT_EQ(sink.springPlays(), 2U);
}

// A wheel that refuses it is not asked every tick; setting it again (the next Start) tries again.
TEST(CentringSpring, ARefusedSpringIsNotRetriedEveryTick) {
    RecordingSink sink;
    sink.accept = false;
    FfbController controller(sink, limits());
    controller.setCentringSpring(25.0F);
    controller.update(0);
    controller.update(10 * kMs);
    controller.update(20 * kMs);
    EXPECT_EQ(sink.springPlays(), 1U);
    EXPECT_FALSE(controller.centringSpringPlaying());
    sink.accept = true;
    controller.setCentringSpring(25.0F);
    controller.update(30 * kMs);
    EXPECT_EQ(sink.springPlays(), 2U);
    EXPECT_TRUE(controller.centringSpringPlaying());
}

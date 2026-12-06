// SPDX-License-Identifier: GPL-3.0-or-later
// The wheel plays each effect for its lease only (ffbLeaseFor) and FfbController renews what plays, so a WheelBri that
// is killed or crashes leaves no force on the wheel: a Moza R3 held the last constant force until it was switched off
// (2026-12-05, TMX test plan S4) while effects were made with no end.

#include "wheelbri/Devices.hpp"
#include "wheelbri/Ffb.hpp"
#include "wheelbri/FfbController.hpp"
#include "wheelbri/FfbPacket.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

using namespace wheelbri;

namespace {

constexpr std::uint64_t kMs = 1'000'000;

FfbEffect ofType(const FfbEffectType type, const float periodMs = 0.0F) {
    FfbEffect effect;
    effect.type = type;
    effect.constantLevel = 0.3F;
    effect.periodic.magnitude = 0.3F;
    effect.periodic.periodMs = periodMs;
    effect.condition.positiveCoefficient = 0.3F;
    effect.condition.negativeCoefficient = 0.3F;
    return effect;
}

class RenewSink final : public IFfbSink {
public:
    bool play(const std::size_t slot, const FfbEffect& /*effect*/) override {
        calls.push_back({Kind::Play, slot, nowNs});
        return true;
    }
    void stop(const std::size_t slot) override { calls.push_back({Kind::Stop, slot, nowNs}); }
    void stopAll() override { calls.push_back({Kind::StopAll, 0, nowNs}); }
    void renew(const std::size_t slot) override { calls.push_back({Kind::Renew, slot, nowNs}); }

    enum class Kind { Play, Stop, StopAll, Renew };
    struct Call {
        Kind kind;
        std::size_t slot;
        std::uint64_t atNs;
    };
    [[nodiscard]] std::vector<std::uint64_t> renewals(const std::size_t slot) const {
        std::vector<std::uint64_t> at;
        for (const Call& c : calls) {
            if (c.kind == Kind::Renew && c.slot == slot) at.push_back(c.atNs);
        }
        return at;
    }
    std::vector<Call> calls;
    std::uint64_t nowNs = 0;
};

FfbPacket slotState(const std::uint8_t slot, const FfbEffect& effect, const bool playing = true) {
    FfbPacket p;
    p.kind = FfbPacket::Kind::SlotState;
    p.slot = slot;
    p.playing = playing;
    p.effect = effect;
    return p;
}

FfbPacket keepAlive() {
    FfbPacket p;
    p.kind = FfbPacket::Kind::KeepAlive;
    return p;
}

// The controller driven as the loop does while forces play: an update every 4 ms, a keep-alive every 100 ms.
void drive(FfbController& controller, RenewSink& sink, const std::uint64_t fromNs, const std::uint64_t toNs) {
    for (std::uint64_t t = fromNs; t < toNs; t += 4 * kMs) {
        sink.nowNs = t;
        if (t % (100 * kMs) == 0) controller.onPacket(keepAlive(), t);
        controller.update(t);
    }
}

}  // namespace

// Constant forces and conditions: renewed after 200 ms, played for 400 ms (200 ms to spare for a slow wheel driver).
TEST(FfbLease, ConstantAndConditionsRenewAfter200msAndLast400ms) {
    for (const FfbEffectType type : {FfbEffectType::Constant, FfbEffectType::Spring, FfbEffectType::Damper,
                                     FfbEffectType::Friction, FfbEffectType::Inertia}) {
        SCOPED_TRACE(ffbTypeName(type));
        const FfbLease lease = ffbLeaseFor(ofType(type, 30.0F));   // a period means nothing to them
        EXPECT_EQ(lease.renewAfterNs, 200 * kMs);
        EXPECT_EQ(lease.durationMs, 400U);
    }
}

// A renewal starts an effect again from its phase: a periodic one is renewed on a whole number of its periods.
TEST(FfbLease, PeriodicEffectsAreRenewedOnWholePeriods) {
    struct Case {
        float periodMs;
        std::uint64_t renewMs;
    };
    for (const Case c : {Case{30.0F, 210}, Case{50.0F, 200}, Case{100.0F, 200}, Case{250.0F, 250},
                         Case{600.0F, 600}, Case{1000.0F, 1000}}) {
        SCOPED_TRACE(c.periodMs);
        const FfbLease lease = ffbLeaseFor(ofType(FfbEffectType::Sine, c.periodMs));
        EXPECT_EQ(lease.renewAfterNs, c.renewMs * kMs);
        EXPECT_EQ(lease.durationMs, c.renewMs + kFfbLeaseMarginMs);
    }
    EXPECT_EQ(ffbLeaseFor(ofType(FfbEffectType::SawtoothDown, 40.0F)).renewAfterNs, 200 * kMs);
}

// A period too long to fit (over 1 s), none, or a broken one: renewed after 200 ms as the others, its phase restarting.
TEST(FfbLease, LongNoneOrBrokenPeriodsAreRenewedAfter200ms) {
    for (const float periodMs : {1'001.0F, 60'000.0F, 0.0F, -5.0F, std::numeric_limits<float>::quiet_NaN(),
                                 std::numeric_limits<float>::infinity(), std::numeric_limits<float>::max()}) {
        SCOPED_TRACE(periodMs);
        const FfbLease lease = ffbLeaseFor(ofType(FfbEffectType::Square, periodMs));
        EXPECT_EQ(lease.renewAfterNs, 200 * kMs);
        EXPECT_EQ(lease.durationMs, 400U);
    }
}

// A playing force is renewed every 200 ms (to the 4 ms the loop wakes at), never later.
TEST(FfbLease, APlayingForceIsRenewedEvery200ms) {
    RenewSink sink;
    FfbController controller(sink, FfbSafetyConfig{});
    controller.onPacket(slotState(0, ofType(FfbEffectType::Constant)), 0);
    drive(controller, sink, 0, 1'000 * kMs);

    const std::vector<std::uint64_t> at = sink.renewals(0);
    ASSERT_GE(at.size(), 4U);
    std::uint64_t last = 0;   // started at 0
    for (const std::uint64_t t : at) {
        EXPECT_GE(t - last, kFfbRenewAfterNs);
        EXPECT_LE(t - last, kFfbRenewAfterNs + 4 * kMs);
        last = t;
    }
    EXPECT_EQ(controller.stats().renewals, at.size());
}

// An update of a playing force does not start it again, so it does not put the renewal off; another kind of effect
// in the slot starts afresh, and so does its lease.
TEST(FfbLease, UpdatesDoNotPutTheRenewalOffButANewKindStartsItsLease) {
    RenewSink sink;
    FfbController controller(sink, FfbSafetyConfig{});
    controller.onPacket(slotState(0, ofType(FfbEffectType::Constant)), 0);
    for (std::uint64_t t = 0; t < 300 * kMs; t += 4 * kMs) {
        sink.nowNs = t;
        FfbEffect e = ofType(FfbEffectType::Constant);
        e.constantLevel = 0.2F + static_cast<float>(t / kMs % 40) / 400.0F;   // a new level every pass
        controller.onPacket(slotState(0, e), t);
        controller.update(t);
    }
    ASSERT_FALSE(sink.renewals(0).empty());
    EXPECT_LE(sink.renewals(0).front(), kFfbRenewAfterNs + 4 * kMs);

    sink.calls.clear();
    sink.nowNs = 300 * kMs;
    controller.onPacket(slotState(0, ofType(FfbEffectType::Friction)), 300 * kMs);
    drive(controller, sink, 300 * kMs, 600 * kMs);
    const std::vector<std::uint64_t> at = sink.renewals(0);
    ASSERT_FALSE(at.empty());
    EXPECT_GE(at.front(), 300 * kMs + kFfbRenewAfterNs);
}

// Nothing playing, nothing renewed: a stopped force, and after a stop of everything.
TEST(FfbLease, WhatDoesNotPlayIsNotRenewed) {
    RenewSink sink;
    FfbController controller(sink, FfbSafetyConfig{});
    controller.onPacket(slotState(0, ofType(FfbEffectType::Constant)), 0);
    controller.onPacket(slotState(1, ofType(FfbEffectType::Damper)), 0);
    drive(controller, sink, 0, 200 * kMs);
    controller.onPacket(slotState(0, ofType(FfbEffectType::Constant), false), 200 * kMs);
    drive(controller, sink, 200 * kMs, 600 * kMs);
    for (const std::uint64_t t : sink.renewals(0)) EXPECT_LT(t, 200 * kMs);
    EXPECT_GE(sink.renewals(1).size(), 2U);   // the damper plays on (200, 400 ms)

    sink.calls.clear();
    controller.stopAll();
    drive(controller, sink, 600 * kMs, 1'000 * kMs);
    EXPECT_TRUE(sink.renewals(0).empty());
    EXPECT_TRUE(sink.renewals(1).empty());
}

// The centring spring (WheelBri's own, no game stops it) is renewed as the game's forces are.
TEST(FfbLease, TheCentringSpringIsRenewedToo) {
    RenewSink sink;
    FfbController controller(sink, FfbSafetyConfig{});
    controller.setCentringSpring(40.0F);
    controller.setSteering(0.5F);
    drive(controller, sink, 0, 1'000 * kMs);
    const std::vector<std::uint64_t> at = sink.renewals(IFfbSink::kCentringSpringSlot);
    ASSERT_GE(at.size(), 4U);
    for (std::size_t i = 1; i < at.size(); ++i) EXPECT_LE(at[i] - at[i - 1], kFfbRenewAfterNs + 4 * kMs);
}

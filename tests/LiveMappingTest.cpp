// SPDX-License-Identifier: GPL-3.0-or-later
#include "wheelbri/LiveMapping.hpp"

#include <gtest/gtest.h>

namespace wheelbri {
namespace {

EmulatorConfig running() {
    EmulatorConfig config;
    config.mapper.throttle.sourceAxis = 1;
    config.mapper.accessories[0] = DeviceId{0x346E, 0x1000};
    return config;
}

TEST(LiveMapping, NothingChangedIsNothing) {
    const LiveMappingChange change = liveMappingChange(running(), running());
    EXPECT_FALSE(change.any());
    EXPECT_FALSE(change.rotationChanged);
}

TEST(LiveMapping, TheMappingIsUsedAtOnce) {
    EmulatorConfig next = running();
    next.mapper.throttle.invert = true;
    next.mapper.buttonMap[3] = 12;
    const LiveMappingChange change = liveMappingChange(running(), next);
    ASSERT_TRUE(change.mapper.has_value());
    EXPECT_EQ(*change.mapper, next.mapper);
    EXPECT_FALSE(change.rotationChanged);
    EXPECT_TRUE(change.waiting.empty());
}

TEST(LiveMapping, TheRotationIsUsedAtOnceAndSaid) {
    EmulatorConfig next = running();
    next.mapper.steering.targetRotationDeg = 540.0F;
    const LiveMappingChange change = liveMappingChange(running(), next);
    ASSERT_TRUE(change.mapper.has_value());
    EXPECT_FLOAT_EQ(change.mapper->steering.targetRotationDeg, 540.0F);
    EXPECT_TRUE(change.rotationChanged);
}

// The session opened the accessories at Start: a mapping that reads another one waits, whole.
TEST(LiveMapping, OtherAccessoriesWaitForTheNextStart) {
    EmulatorConfig next = running();
    next.mapper.accessories[1] = DeviceId{0x044F, 0xB696};
    next.mapper.throttle.invert = true;
    const LiveMappingChange change = liveMappingChange(running(), next);
    EXPECT_FALSE(change.mapper.has_value());
    ASSERT_EQ(change.waiting.size(), 1U);
    EXPECT_NE(change.waiting[0].find("accessories"), std::string::npos);
}

// The G25's and G27's order: the game and Logitech's driver read it once, so it waits.
TEST(LiveMapping, ButtonOrderWaitsForTheNextStart) {
    EmulatorConfig next = running();
    next.buttonOrder = ButtonOrder::Native;
    const LiveMappingChange change = liveMappingChange(running(), next);
    EXPECT_FALSE(change.mapper.has_value());
    ASSERT_EQ(change.waiting.size(), 1U);
    EXPECT_EQ(change.waiting[0], "[buttons] order");
}

TEST(LiveMapping, StartOnlyValuesWaitAndAreNamed) {
    EmulatorConfig next = running();
    next.targetProfile = "g25";
    next.statePort = 41331;
    next.ffbInvert = true;
    next.centringSpringPercent = 40.0F;
    const LiveMappingChange change = liveMappingChange(running(), next);
    EXPECT_FALSE(change.mapper.has_value());
    ASSERT_EQ(change.waiting.size(), 3U);
    EXPECT_EQ(change.waiting[0], "the target");
    EXPECT_EQ(change.waiting[1], "the ports");
    EXPECT_EQ(change.waiting[2], "[ffb]");
}

// Logging, telemetry, retention and the per-game sections are not this path's.
TEST(LiveMapping, OtherSectionsAreNotCompared) {
    EmulatorConfig next = running();
    next.telemetry.enabled = !next.telemetry.enabled;
    next.gameRotations["nfspayback"] = GameRotationOverride{};
    EXPECT_FALSE(liveMappingChange(running(), next).any());
}

TEST(LiveMapping, AppliedChangeIsTheNewBaseline) {
    EmulatorConfig now = running();
    EmulatorConfig next = running();
    next.mapper.steering.targetRotationDeg = 270.0F;
    applyLiveMappingChange(now, liveMappingChange(now, next));
    EXPECT_EQ(now.mapper, next.mapper);
    EXPECT_FALSE(liveMappingChange(now, next).any());
}


TEST(LiveMapping, CombinedPedalsAreUsedAtOnce) {
    EmulatorConfig now = running();
    EmulatorConfig next = running();
    next.combinedPedals = true;
    const LiveMappingChange change = liveMappingChange(now, next);
    EXPECT_EQ(change.combinedPedals, true);
    EXPECT_TRUE(change.waiting.empty());
    applyLiveMappingChange(now, change);
    EXPECT_TRUE(now.combinedPedals);
    EXPECT_FALSE(liveMappingChange(now, next).any());
}

TEST(LiveMapping, TheAntiDeadZoneIsUsedAtOnce) {
    EmulatorConfig now = running();
    EmulatorConfig next = running();
    next.antiDeadZonePercent = 10.0F;
    const LiveMappingChange change = liveMappingChange(now, next);
    EXPECT_EQ(change.antiDeadZonePercent, 10.0F);
    EXPECT_TRUE(change.waiting.empty());
    EXPECT_FALSE(change.mapper.has_value());
    applyLiveMappingChange(now, change);
    EXPECT_EQ(now.antiDeadZonePercent, 10.0F);
    EXPECT_FALSE(liveMappingChange(now, next).any());
}

EmulatorConfig runningRgt() {
    EmulatorConfig config = running();
    config.targetProfile = "tm_rgt";
    config.rgt = RgtMode{RgtAxes::Five, RgtPedalSet::Clutch};
    return config;
}

TEST(LiveMapping, TheRgtsAxesAndPedalSetAreUsedAtOnce) {
    EmulatorConfig now = runningRgt();
    EmulatorConfig next = runningRgt();
    next.rgt = RgtMode{RgtAxes::Two, RgtPedalSet::Levers};
    next.mapper.leftLever.sourceAxis = 4;
    next.mapper.rightLever.sourceAxis = 5;
    const LiveMappingChange change = liveMappingChange(now, next);
    ASSERT_TRUE(change.rgtMode.has_value());
    EXPECT_EQ(*change.rgtMode, next.rgt);
    EXPECT_TRUE(change.mapper.has_value());   // the levers' mapping with it
    EXPECT_TRUE(change.waiting.empty());
    applyLiveMappingChange(now, change);
    EXPECT_EQ(now.rgt, next.rgt);
    EXPECT_FALSE(liveMappingChange(now, next).any());
}

// As Start's leversProblem: Levers with a lever not mapped is not used; the running mode stays and it is said as
// waiting (until both are mapped or Clutch is picked again).
TEST(LiveMapping, TheRgtsLeversWithoutBothLeversMappedWaitAndTheRunningModeStays) {
    EmulatorConfig now = runningRgt();
    EmulatorConfig next = runningRgt();
    next.rgt = RgtMode{RgtAxes::Five, RgtPedalSet::Levers};
    next.mapper.leftLever.sourceAxis = 4;   // the right lever not mapped
    const LiveMappingChange change = liveMappingChange(now, next);
    EXPECT_FALSE(change.rgtMode.has_value());
    ASSERT_EQ(change.waiting.size(), 1U);
    EXPECT_NE(change.waiting[0].find("[tm_rgt] pedal set Levers"), std::string::npos);
    EXPECT_NE(change.waiting[0].find("RIGHT LEVER NOT MAPPED"), std::string::npos);
    EXPECT_TRUE(change.mapper.has_value());   // the rest of the mapping is still used
    applyLiveMappingChange(now, change);
    EXPECT_EQ(now.rgt, runningRgt().rgt);
    // Said again only as the same line (the session says a repeated list once).
    EXPECT_EQ(liveMappingChange(now, next).waiting, change.waiting);
    // Both mapped now: used.
    next.mapper.rightLever.sourceAxis = 5;
    const LiveMappingChange mapped = liveMappingChange(now, next);
    ASSERT_TRUE(mapped.rgtMode.has_value());
    EXPECT_TRUE(mapped.waiting.empty());
}

// Another target's switches mean nothing to the running one: neither used nor said.
TEST(LiveMapping, TheRgtModeIsOnlyTheRgts) {
    EmulatorConfig next = running();
    next.rgt = RgtMode{RgtAxes::Three, RgtPedalSet::Levers};
    next.tmxPedalsSwapped = true;
    EXPECT_FALSE(liveMappingChange(running(), next).any());
}

TEST(LiveMapping, TheTmxsPedalModeIsUsedAtOnce) {
    EmulatorConfig now = running();
    now.targetProfile = "tm_tmx";
    EmulatorConfig next = now;
    next.tmxPedalsSwapped = true;
    const LiveMappingChange change = liveMappingChange(now, next);
    EXPECT_EQ(change.pedalsSwapped, true);
    EXPECT_TRUE(change.waiting.empty());
    applyLiveMappingChange(now, change);
    EXPECT_TRUE(now.tmxPedalsSwapped);
    EXPECT_FALSE(liveMappingChange(now, next).any());
}

// [tm_rgt] force: used at once on the RGT; another target's means nothing to it.
TEST(LiveMapping, TheRgtsForceSwitchIsUsedAtOnce) {
    EmulatorConfig now = running();
    now.targetProfile = "tm_rgt";
    EmulatorConfig next = now;
    next.rgtForceOn = false;
    const LiveMappingChange change = liveMappingChange(now, next);
    EXPECT_EQ(change.forceOn, false);
    EXPECT_TRUE(change.waiting.empty());
    applyLiveMappingChange(now, change);
    EXPECT_FALSE(now.rgtForceOn);
    EXPECT_FALSE(liveMappingChange(now, next).any());

    EmulatorConfig other = running();
    EmulatorConfig otherNext = other;
    otherNext.rgtForceOn = false;
    EXPECT_FALSE(liveMappingChange(other, otherNext).any());
}

// [g25] shifter: used at once on the G25; another target's means nothing to it.
TEST(LiveMapping, TheG25ShifterModeIsUsedAtOnce) {
    EmulatorConfig now = running();
    now.targetProfile = "g25";
    EmulatorConfig next = now;
    next.g25Sequential = true;
    const LiveMappingChange change = liveMappingChange(now, next);
    EXPECT_EQ(change.sequential, true);
    EXPECT_TRUE(change.waiting.empty());
    applyLiveMappingChange(now, change);
    EXPECT_TRUE(now.g25Sequential);
    EXPECT_FALSE(liveMappingChange(now, next).any());

    EmulatorConfig other = running();
    other.targetProfile = "g920";
    EmulatorConfig otherNext = other;
    otherNext.g25Sequential = true;
    EXPECT_FALSE(liveMappingChange(other, otherNext).any());
}

// The TMX's accessories are devices made at Start: mapping one now is taken (its buttons), and said as waiting for
// its device; once taken it is not said again.
TEST(LiveMapping, AnAccessoryMappedWhileRunningGetsItsDeviceAtTheNextStart) {
    EmulatorConfig now = running();
    now.targetProfile = "tm_tmx";
    now.mapper.buttonMap.fill(kUnmapped);
    EmulatorConfig next = now;
    next.mapper.handbrake.sourceAxis = 2;   // the TSS's lever
    LiveMappingChange change = liveMappingChange(now, next);
    ASSERT_TRUE(change.mapper.has_value());
    ASSERT_EQ(change.waiting.size(), 1U);
    EXPECT_NE(change.waiting[0].find("(now: TSS)"), std::string::npos) << change.waiting[0];
    applyLiveMappingChange(now, change);
    EXPECT_FALSE(liveMappingChange(now, next).any());

    EmulatorConfig other = now;   // a button of the wheel's own: no accessory changes, nothing waits
    other.mapper.buttonMap[2] = 5;
    EXPECT_TRUE(liveMappingChange(now, other).waiting.empty());
}

TEST(LiveMapping, TheCentringSpringIsUsedAtOnceForATargetThatHasOne) {
    EmulatorConfig now = running();
    now.targetProfile = "g25";
    EmulatorConfig next = now;
    next.centringSpringPercent = 40.0F;
    const LiveMappingChange change = liveMappingChange(now, next);
    EXPECT_EQ(change.centringSpringPercent, 40.0F);
    EXPECT_TRUE(change.waiting.empty());
    applyLiveMappingChange(now, change);
    EXPECT_EQ(now.centringSpringPercent, 40.0F);
    EXPECT_FALSE(liveMappingChange(now, next).any());
}

// The G920's software had none: nothing to use (and nothing waits).
TEST(LiveMapping, NoCentringSpringForATargetWithoutOne) {
    EmulatorConfig next = running();
    next.centringSpringPercent = 40.0F;
    EXPECT_FALSE(liveMappingChange(running(), next).any());
}

}  // namespace
}  // namespace wheelbri

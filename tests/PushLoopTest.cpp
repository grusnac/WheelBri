// SPDX-License-Identifier: GPL-3.0-or-later
// The service's own loop (ServiceLoop, what runLoop runs) end to end on emulated devices (tests/emulators): its
// decisions (core EventLoopControl), the real Pipeline and the real FfbController, on a virtual clock, against devices
// that push their input the way DirectInput and evdev do, against devices that do it badly, and against games.

#include "emulators/PushEmulators.hpp"
#include "emulators/TargetProbe.hpp"

#include "wheelbri/AntiDeadZone.hpp"
#include "wheelbri/CentringSpring.hpp"
#include "wheelbri/GameUseWatch.hpp"
#include "wheelbri/LogLevelPacket.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <deque>
#include <string>
#include <vector>

namespace wheelbri::emulators {
namespace {

constexpr std::uint64_t kS = 1'000'000'000;
const WakeSettings kWake;

using Behaviour = EmulatedPushDevice::Behaviour;
using service::kWheelLost;

// --- a healthy device ---

TEST(PushLoop, WhileDrivingEveryChangeIsReadWhenItIsAnnounced) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    wheel.sweep(0, 2 * kS, 1 * kMs);   // a wheel reporting 1000 times a second
    PushLoopRig rig(clock, wheel);
    rig.run(2 * kS);

    EXPECT_FALSE(rig.control().polling());
    EXPECT_EQ(rig.maxLatency(wheel), 0U);
    EXPECT_EQ(rig.control().missedNotifications(), 0U);
    EXPECT_EQ(rig.control().lateNotifications(), 0U);
    EXPECT_GE(rig.wokenBy(WakeReason::Wheel), 1999U);
}

TEST(PushLoop, AtRestOnlyTheIdleTimerWakesIt) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    PushLoopRig rig(clock, wheel);
    rig.run(2 * kS);

    EXPECT_FALSE(rig.control().polling());
    EXPECT_EQ(rig.passes(), 2 * kS / kWake.idleNs);   // 0, 100, ..., 1900 ms
    EXPECT_EQ(rig.wokenBy(WakeReason::Wheel), 0U);
}

TEST(PushLoop, NotificationsWithoutAChangeCostPassesButNeverAFallback) {
    VirtualClock clock;
    Behaviour r3AtRest;
    r3AtRest.spuriousEveryNs = 2'200 * kUs;   // the R3 at rest: ~450 a second
    EmulatedPushDevice wheel("R3", clock, r3AtRest);
    PushLoopRig rig(clock, wheel);
    rig.run(1 * kS);

    EXPECT_FALSE(rig.control().polling());
    EXPECT_NEAR(static_cast<double>(rig.passes()), 455.0, 5.0);
    EXPECT_EQ(rig.control().missedNotifications(), 0U);
}

TEST(PushLoop, ADeviceThatSignalsWithoutPauseIsHeldToTheMinimumGap) {
    VirtualClock clock;
    Behaviour flood;
    flood.spuriousEveryNs = 10 * kUs;
    EmulatedPushDevice wheel("R3", clock, flood);
    PushLoopRig rig(clock, wheel);
    rig.run(1 * kS);

    EXPECT_GE(rig.minPassGap(), kWake.minGapNs);
    EXPECT_LE(rig.passes(), kS / kWake.minGapNs + 1);
    EXPECT_FALSE(rig.control().polling());
}

TEST(PushLoop, AnAccessoryWakesTheLoopToo) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    EmulatedPushDevice pedals("pedals", clock);
    for (std::uint64_t t = 10 * kMs; t < 1 * kS; t += 37 * kMs) pedals.moveAxis(t, 1, static_cast<float>(t % 7) / 7.0F);
    PushLoopRig rig(clock, wheel);
    rig.addAccessory(pedals);
    rig.run(1 * kS);

    EXPECT_FALSE(rig.control().polling());
    EXPECT_EQ(rig.maxLatency(pedals), 0U);
    EXPECT_EQ(rig.wokenBy(WakeReason::Wheel), pedals.changeTimes().size());
}

// The largest rig (Rig::kMaxDevices: the wheel and MapperConfig::kMaxAccessories accessories), each accessory
// pressing its button 0 on a beat of its own: every press wakes the loop and is read in that pass, and each reaches
// the game as the mapping says (accessory n's button 0 -> the target's n-th named button), the last slot's too.
TEST(PushLoop, TheLargestRigWakesTheLoopFromEveryAccessory) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    PushLoopRig::Options options;
    TargetProbe probe(options.targetProfile);
    std::vector<std::string> names;
    for (std::size_t t = 0; t < probe.profile().buttonCount() && names.size() < MapperConfig::kMaxAccessories; ++t) {
        const std::string_view name = probe.profile().buttonName(t);
        if (name.empty()) continue;
        const std::size_t slot = names.size();
        options.mapper.accessories[slot] = {0x1234, static_cast<std::uint16_t>(0x0100 + slot)};
        options.mapper.buttonMap[t] = 0;
        options.mapper.buttonDevice[t] = static_cast<int>(slot + 1);
        names.emplace_back(name);
    }
    ASSERT_EQ(names.size(), MapperConfig::kMaxAccessories) << "the target has too few named buttons";
    std::deque<EmulatedPushDevice> accessories;
    for (std::size_t a = 0; a < names.size(); ++a) {
        accessories.emplace_back("accessory " + std::to_string(a + 1), clock);
        accessories.back().setButton((10 + 7 * a) * kMs, 0, true);
    }
    PushLoopRig rig(clock, wheel, options);
    for (EmulatedPushDevice& accessory : accessories) rig.addAccessory(accessory);
    const std::uint64_t end = (20 + 7 * names.size()) * kMs;
    rig.run(end);

    EXPECT_FALSE(rig.control().polling());
    std::size_t changes = 0;
    for (const EmulatedPushDevice& accessory : accessories) {
        EXPECT_EQ(rig.maxLatency(accessory), 0U) << accessory.name();
        changes += accessory.changeTimes().size();
    }
    EXPECT_EQ(changes, names.size());
    EXPECT_EQ(rig.wokenBy(WakeReason::Wheel), changes);
    const PushLoopRig::Published* const last = rig.publishedAt(end);
    ASSERT_NE(last, nullptr);
    probe.take(last->report);
    for (const std::string& name : names) EXPECT_TRUE(probe.pressed(name)) << name;
}

TEST(PushLoop, GameForceFeedbackWakesTheLoop) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    EmulatedSocket ffb;
    ffb.arriveEvery(5 * kMs, 1 * kS, 28 * kMs);   // NFS: ~35 changes a second
    PushLoopRig rig(clock, wheel);
    rig.addGameFfb(ffb);
    rig.run(1 * kS);

    ASSERT_EQ(ffb.latencies().size(), 36U);
    for (const std::uint64_t latency : ffb.latencies()) EXPECT_EQ(latency, 0U);
    EXPECT_EQ(rig.wokenBy(WakeReason::GameFfb), 36U);
}

TEST(PushLoop, AFloodOnTheForceFeedbackPortIsHeldToTheGapAndTheGameStillGetsThrough) {
    // Any local program can send to 127.0.0.1:41330. A datagram every 10 us wakes the loop at most every 0.5 ms
    // (2000 passes a second, twice what polling every millisecond costs); the game's own packets are still read
    // within that gap, and the wheel's input too.
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    wheel.sweep(0, 1 * kS, 3 * kMs);
    EmulatedSocket ffb;
    ffb.arriveEvery(0, 1 * kS, 10 * kUs);
    PushLoopRig rig(clock, wheel);
    rig.addGameFfb(ffb);
    rig.run(1 * kS);

    EXPECT_FALSE(rig.control().polling());
    EXPECT_GE(rig.minPassGap(), kWake.minGapNs);
    EXPECT_LE(rig.passes(), kS / kWake.minGapNs + 1);
    for (const std::uint64_t latency : ffb.latencies()) EXPECT_LE(latency, kWake.minGapNs + 50 * kUs);
    EXPECT_LE(rig.maxLatency(wheel), kWake.minGapNs + 50 * kUs);
}

TEST(PushLoop, WhatMustRunOnTimeSetsTheTimer) {
    {
        VirtualClock clock;
        EmulatedPushDevice wheel("R3", clock);
        EmulatedSocket game;
        game.constantForce(0, 0.3F);   // a force plays: every 4 ms
        game.arriveEvery(100 * kMs, 1 * kS, 100 * kMs);   // the shim's keep-alives
        PushLoopRig rig(clock, wheel);
        rig.addGameFfb(game);
        rig.run(1 * kS);
        EXPECT_EQ(rig.passes(), 250U);
    }
    {
        VirtualClock clock;
        EmulatedPushDevice wheel("R3", clock);
        PushLoopRig::Options options;
        options.windowOpen = true;   // 60 a second
        PushLoopRig rig(clock, wheel, options);
        rig.run(1 * kS);
        EXPECT_EQ(rig.passes(), 61U);
    }
}

TEST(PushLoop, AfterNewInputTheTimerWakesEvery4msForAWhile) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    wheel.moveAxis(500 * kMs, 0, 0.5F);
    PushLoopRig rig(clock, wheel);
    rig.run(1 * kS);

    // 100 ms of 4 ms wake-ups after the change, then the idle timer again.
    EXPECT_EQ(rig.passesBetween(500 * kMs, 600 * kMs), 25U);   // the change's own pass and 24 by the timer
    EXPECT_LE(rig.passesBetween(600 * kMs, 1 * kS), 5U);
}

// --- a device whose notifications go wrong ---

TEST(PushLoop, ANotificationLostNowAndThenWhileTurningCostsAt4msMost) {
    VirtualClock clock;
    Behaviour lossy;
    lossy.dropEvery = 10;   // one change in ten announces nothing
    EmulatedPushDevice wheel("R3", clock, lossy);
    wheel.sweep(0, 3 * kS, 21 * kMs);   // turned slowly
    PushLoopRig rig(clock, wheel);
    rig.run(3 * kS);

    EXPECT_FALSE(rig.control().polling());   // 14 lost in 3 s: below 20 in 10 s
    EXPECT_EQ(rig.control().missedNotifications(), wheel.droppedNotifications());
    EXPECT_LE(rig.maxLatency(wheel), kWake.recentInputEveryNs);
    EXPECT_GT(rig.maxLatency(wheel), 0U);
}

TEST(PushLoop, LosingOneInTenForLongStartsPolling) {
    VirtualClock clock;
    Behaviour lossy;
    lossy.dropEvery = 10;
    EmulatedPushDevice wheel("R3", clock, lossy);
    wheel.sweep(0, 10 * kS, 21 * kMs);
    PushLoopRig rig(clock, wheel);
    rig.run(10 * kS);

    EXPECT_EQ(rig.control().pollReason(), PollReason::MissedNotifications);
    ASSERT_TRUE(rig.pollingFromNs().has_value());
    EXPECT_NEAR(static_cast<double>(*rig.pollingFromNs()) / kS, 4.2, 0.1);   // the 20th lost one
    EXPECT_LE(rig.maxLatency(wheel, *rig.pollingFromNs()), 1 * kMs);   // then every millisecond
}

TEST(PushLoop, NotificationsThatStopWhileDrivingStartPollingWithin100ms) {
    VirtualClock clock;
    Behaviour stops;
    stops.stopNotifyingAtNs = 1 * kS;
    EmulatedPushDevice wheel("R3", clock, stops);
    wheel.sweep(0, 2 * kS, 1 * kMs);
    PushLoopRig rig(clock, wheel);
    rig.run(2 * kS);

    EXPECT_EQ(rig.control().pollReason(), PollReason::MissedNotifications);
    ASSERT_TRUE(rig.pollingFromNs().has_value());
    EXPECT_GT(*rig.pollingFromNs(), 1 * kS);
    EXPECT_LT(*rig.pollingFromNs(), 1 * kS + 100 * kMs);
    EXPECT_LE(rig.maxLatency(wheel), kWake.recentInputEveryNs);   // even before it polls
    EXPECT_LE(rig.maxLatency(wheel, *rig.pollingFromNs()), 1 * kMs);
}

TEST(PushLoop, LateNotificationsAreNotTakenForLostOnes) {
    VirtualClock clock;
    Behaviour late;
    late.notifyDelayNs = 500 * kUs;   // the event comes half a millisecond after the state
    EmulatedPushDevice wheel("R3", clock, late);
    wheel.sweep(0, 3 * kS, 4'300 * kUs);   // so the 4 ms timer often reads a change before its notification
    PushLoopRig rig(clock, wheel);
    rig.run(3 * kS);

    EXPECT_FALSE(rig.control().polling());
    EXPECT_EQ(rig.control().missedNotifications(), 0U);
    EXPECT_GT(rig.control().lateNotifications(), 0U);
    EXPECT_LE(rig.maxLatency(wheel), late.notifyDelayNs);
}

TEST(PushLoop, ALostNotificationAtRestWaitsForTheIdleTimer) {
    // The limit of the events mode, measured: a single change that announces nothing while nothing else happens is
    // read by the next idle wake-up, up to idleNs later. The game reads it a little late; nothing is lost.
    VirtualClock clock;
    Behaviour lost;
    lost.dropEvery = 1;
    EmulatedPushDevice wheel("R3", clock, lost);
    wheel.setButton(1'050 * kMs, 3, true);
    PushLoopRig rig(clock, wheel);
    rig.run(2 * kS);

    EXPECT_EQ(rig.maxLatency(wheel), 50 * kMs);   // the 1100 ms wake-up
    EXPECT_LE(rig.maxLatency(wheel), kWake.idleNs);
    EXPECT_EQ(rig.control().missedNotifications(), 1U);
    EXPECT_FALSE(rig.control().polling());
}

// --- what cannot be waited for ---

TEST(PushLoop, AWheelDirectInputOnlyPollsIsPolledEveryMillisecond) {
    VirtualClock clock;
    Behaviour polled;
    polled.notifies = false;
    EmulatedPushDevice wheel("polled wheel", clock, polled);
    wheel.sweep(0, 1 * kS, 3 * kMs);
    PushLoopRig rig(clock, wheel);
    rig.run(1 * kS);

    EXPECT_EQ(rig.control().pollReason(), PollReason::NoNotification);
    EXPECT_EQ(rig.passes(), 1000U);
    EXPECT_LE(rig.maxLatency(wheel), 1 * kMs);
}

TEST(PushLoop, APolledAccessoryIsPolledAndTheWheelStillWakesTheLoop) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    wheel.sweep(0, 1 * kS, 3'300 * kUs);   // never on the millisecond: only its notification reads it at once
    Behaviour polled;
    polled.notifies = false;
    EmulatedPushDevice pedals("polled pedals", clock, polled);
    pedals.moveAxis(300 * kMs, 1, 0.7F);
    PushLoopRig rig(clock, wheel);
    rig.addAccessory(pedals);
    rig.run(1 * kS);

    EXPECT_EQ(rig.control().pollReason(), PollReason::NoNotification);
    EXPECT_LE(rig.maxLatency(pedals), 1 * kMs);
    EXPECT_LE(rig.maxLatency(wheel, 0, 990 * kMs), kWake.minGapNs);   // by its own notification, not the 1 ms poll
    EXPECT_GT(rig.wokenBy(WakeReason::Wheel), 0U);
}

TEST(PushLoop, ASocketTheWaitCannotTakeIsReadEveryMillisecond) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    wheel.sweep(0, 1 * kS, 3'300 * kUs);
    EmulatedSocket ffb(false);
    ffb.arriveEvery(0, 1 * kS, 28 * kMs);
    PushLoopRig rig(clock, wheel);
    rig.addGameFfb(ffb);
    rig.run(1 * kS);

    EXPECT_EQ(rig.control().pollReason(), PollReason::SocketNotWaitable);
    for (const std::uint64_t latency : ffb.latencies()) EXPECT_LE(latency, 1 * kMs);
    EXPECT_LE(rig.maxLatency(wheel, 0, 990 * kMs), kWake.minGapNs);   // the wheel still wakes it
}

TEST(PushLoop, AWaitThatFailsMidSessionPollsAtOnceAndStopsWaiting) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    wheel.sweep(0, 1 * kS, 7 * kMs);
    PushLoopRig rig(clock, wheel);
    rig.waitSet().failFrom(400 * kMs);
    rig.run(1 * kS);

    EXPECT_EQ(rig.control().pollReason(), PollReason::WaitFailed);
    ASSERT_TRUE(rig.pollingFromNs().has_value());
    EXPECT_GE(*rig.pollingFromNs(), 400 * kMs);
    EXPECT_LT(*rig.pollingFromNs(), 401 * kMs);
    EXPECT_EQ(rig.passesBetween(500 * kMs, 1 * kS), 500U);   // every millisecond from then on
    EXPECT_LE(rig.maxLatency(wheel), 1 * kMs);
    EXPECT_FALSE(rig.control().canWait());
    const std::uint64_t waits = rig.waitSet().waits();
    EXPECT_LE(waits, 200U);   // the waits before 400 ms and the one that failed: none after it
}

// --- a device that goes away ---

TEST(PushLoop, AnUnpluggedWheelThatSignalsIsFoundAtOnce) {
    VirtualClock clock;
    Behaviour unplugged;
    unplugged.disconnectAtNs = 1'234 * kMs;
    EmulatedPushDevice wheel("R3", clock, unplugged);
    PushLoopRig rig(clock, wheel);
    EXPECT_EQ(rig.run(2 * kS), kWheelLost);   // runSession then waits for it to come back

    ASSERT_TRUE(rig.lostAtNs().has_value());
    EXPECT_EQ(*rig.lostAtNs(), 1'234 * kMs);
}

TEST(PushLoop, AnUnpluggedWheelThatSaysNothingIsFoundByTheIdleTimer) {
    VirtualClock clock;
    Behaviour unplugged;
    unplugged.disconnectAtNs = 1'234 * kMs;
    unplugged.signalsDisconnect = false;
    EmulatedPushDevice wheel("R3", clock, unplugged);
    PushLoopRig rig(clock, wheel);
    rig.run(2 * kS);

    ASSERT_TRUE(rig.lostAtNs().has_value());
    EXPECT_EQ(*rig.lostAtNs(), 1'300 * kMs);
}

// An accessory that goes away ends the loop as the wheel does (runSession waits for the whole rig to come back).
TEST(PushLoop, AnUnpluggedAccessoryEndsTheLoopToo) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    wheel.sweep(0, 2 * kS, 5 * kMs);
    Behaviour unplugged;
    unplugged.disconnectAtNs = 700 * kMs;
    EmulatedPushDevice pedals("pedals", clock, unplugged);
    PushLoopRig rig(clock, wheel);
    rig.addAccessory(pedals);

    EXPECT_EQ(rig.run(2 * kS), kWheelLost);
    ASSERT_TRUE(rig.lostAtNs().has_value());
    EXPECT_EQ(*rig.lostAtNs(), 700 * kMs);
}

// --- how the loop ends ---

TEST(PushLoop, AStopEndsTheLoopAfterItsPassWithResult0) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    PushLoopRig rig(clock, wheel);
    EXPECT_EQ(rig.run(1 * kS), 0);
    EXPECT_EQ(rig.endedAtNs(), 1 * kS);
}

// The window side ends the loop (the window closed, or it failed) whenever it likes; the loop sees it when it next
// wakes: at rest within the idle timer, never later.
TEST(PushLoop, ClosingTheWindowEndsTheLoopWithinItsIdleWake) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    PushLoopRig::Options options;
    options.windowOpen = true;
    options.closeWindowAtNs = 1'205 * kMs;
    PushLoopRig rig(clock, wheel, options);

    EXPECT_EQ(rig.run(5 * kS), 0);
    EXPECT_GE(rig.endedAtNs(), options.closeWindowAtNs);
    EXPECT_LE(rig.endedAtNs(), options.closeWindowAtNs + kWake.windowNs);   // the window's own 60 a second
    EXPECT_EQ(rig.passesBetween(options.closeWindowAtNs + 1, 5 * kS), 0U);
}

// --- the window's copy ---

TEST(PushLoop, TheWindowGetsTheLatestInputAtItsFrameRate) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    wheel.moveAxis(400 * kMs, 0, 0.5F);
    wheel.setButton(450 * kMs, 2, true);
    PushLoopRig::Options options;
    options.windowOpen = true;
    PushLoopRig rig(clock, wheel, options);
    rig.run(1 * kS);

    ASSERT_TRUE(rig.frame().ready);
    EXPECT_FLOAT_EQ(rig.frame().raw.axes[0], 0.5F);
    EXPECT_EQ(rig.frame().raw.buttons, SourceButtons::fromBits(std::uint64_t{1} << 2));
    EXPECT_FALSE(rig.frame().ffb.has_value());   // no game force feedback in this session
}

// The Live tab draws what the game reads: an anti-dead zone set while running shows in the window's copy.
TEST(PushLoop, TheWindowShowsWhatTheGameReads) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    wheel.moveAxis(100 * kMs, 0, 0.04F);   // just off centre
    PushLoopRig::Options options;
    options.windowOpen = true;
    options.liveChanges.push_back({500 * kMs, [](Pipeline& pipeline, service::LoopShared&) {
                                       pipeline.setAntiDeadZone(20.0F);
                                   }});
    PushLoopRig rig(clock, wheel, options);
    rig.run(1 * kS);

    ASSERT_TRUE(rig.frame().ready);
    EXPECT_NEAR(rig.frame().state.steering, withAntiDeadZone(0.04F, 20.0F), 0.001F);
    EXPECT_GT(rig.frame().state.steering, 0.2F);
    EXPECT_EQ(rig.frame().report.steering, rig.published().back().report.steering);
}

TEST(PushLoop, WithoutAWindowNoCopyIsMade) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    wheel.sweep(0, 1 * kS, 2 * kMs);
    PushLoopRig rig(clock, wheel);
    rig.run(1 * kS);
    EXPECT_FALSE(rig.frame().ready);
}

// --- the game's force feedback through the loop (the real FfbController) ---

TEST(PushLoop, TheGamesForceReachesTheWheelInThePassItArrives) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    EmulatedSocket game;
    game.constantForce(300 * kMs, 0.2F);
    game.arriveEvery(400 * kMs, 1 * kS, 100 * kMs);
    PushLoopRig rig(clock, wheel);
    rig.addGameFfb(game);
    rig.run(1 * kS);

    ASSERT_FALSE(rig.ffbSink().calls().empty());
    EXPECT_EQ(rig.ffbSink().calls().front().atNs, 300 * kMs);   // woken by the packet, not the idle timer
    // The slew limit (50 full-scale a second) takes 0.2 in 4 ms steps: there within a few of them.
    EXPECT_NEAR(rig.ffbSink().levelAt(340 * kMs), 0.2F, 1e-4F);
}

// The game crashes or pauses with a force on (no packets, not even keep-alives): the watchdog takes it off on
// time, because a playing force keeps the loop waking every 4 ms. On a direct-drive wheel this is the guard that
// matters.
TEST(PushLoop, AGameThatGoesQuietHasItsForceTakenOffByTheWatchdog) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    EmulatedSocket game;
    game.constantForce(100 * kMs, 0.4F);
    game.arriveEvery(200 * kMs, 600 * kMs, 100 * kMs);   // keep-alives until 500 ms, then nothing
    PushLoopRig rig(clock, wheel);
    rig.addGameFfb(game);
    rig.run(3 * kS);

    const FfbController::Timing timing;
    const std::uint64_t lastPacket = 500 * kMs;
    const auto stopped = rig.ffbSink().stoppedAfter(lastPacket);
    ASSERT_TRUE(stopped.has_value());
    EXPECT_GE(*stopped, lastPacket + timing.watchdogNs);
    EXPECT_LE(*stopped, lastPacket + timing.watchdogNs + kWake.ffbNs);
    EXPECT_FLOAT_EQ(rig.ffbSink().levelAt(3 * kS), 0.0F);
    EXPECT_GT(rig.ffbSink().levelAt(lastPacket + timing.watchdogNs - 10 * kMs), 0.0F);   // not before
}

// A game that keeps sending keep-alives keeps its force (the watchdog is for silence, not for a steady force).
TEST(PushLoop, KeepAlivesKeepTheForceOn) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    EmulatedSocket game;
    game.constantForce(0, 0.3F);
    game.arriveEvery(100 * kMs, 1'500 * kMs, 100 * kMs);
    PushLoopRig rig(clock, wheel);
    rig.addGameFfb(game);
    rig.run(1'500 * kMs);

    EXPECT_EQ(rig.control().pollReason(), PollReason::None);
    EXPECT_EQ(rig.ffbSink().stoppedAfter(50 * kMs), std::nullopt);
    EXPECT_GT(rig.ffbSink().levelAt(1'400 * kMs), 0.0F);
}

// The wheel plays each effect for its lease only (ffbLeaseFor), and the loop renews what plays well before the lease
// runs out: a steady force never lapses while WheelBri runs.
TEST(PushLoop, APlayingForceIsRenewedWellWithinItsLease) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    EmulatedSocket game;
    game.constantForce(0, 0.3F);
    game.arriveEvery(100 * kMs, 3 * kS, 100 * kMs);
    PushLoopRig rig(clock, wheel);
    rig.addGameFfb(game);
    rig.run(3 * kS);

    const RecordingFfbSink::Lease lease = rig.ffbSink().lease();
    ASSERT_GT(lease.shortestDurationMs, 0U);
    EXPECT_LE(lease.longestNs, kFfbRenewAfterNs + kWake.ffbNs);
    // Room left for a slow wheel driver (AsyncFfbSink: up to 27 ms a call, several slots queued).
    EXPECT_LE(lease.longestNs + 150 * kMs, std::uint64_t{lease.shortestDurationMs} * kMs);
}

// WheelBri killed or crashed with a force on: nothing stops it (no Stop, no watchdog; the loop just ends, as here).
// The wheel ends it by itself within one lease of the loop's last pass, not when it is switched off (a Moza R3 held
// the last constant force until then, 2026-12-05, when effects had no end).
TEST(PushLoop, AKilledWheelBriLeavesTheForceOnForOneLeaseAtMost) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    EmulatedSocket game;
    game.constantForce(0, 0.4F);
    game.arriveEvery(100 * kMs, 2 * kS, 100 * kMs);
    PushLoopRig rig(clock, wheel);
    rig.addGameFfb(game);
    rig.run(2 * kS);

    const RecordingFfbSink::Lease lease = rig.ffbSink().lease();
    ASSERT_TRUE(lease.endsAtNs.has_value());   // still playing when the loop ended: nothing stopped it
    EXPECT_GT(*lease.endsAtNs, 2 * kS);
    EXPECT_LE(*lease.endsAtNs, 2 * kS + std::uint64_t{lease.shortestDurationMs} * kMs);
}

// The centring spring, WheelBri's own force that no game stops, is renewed as the game's are.
TEST(PushLoop, TheCentringSpringIsRenewedToo) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    EmulatedSocket game;   // force feedback, but the game sends nothing
    PushLoopRig::Options options;
    options.targetProfile = "tm_rgt";
    options.centringSpringPercent = 40.0F;
    PushLoopRig rig(clock, wheel, options);
    rig.addGameFfb(game);
    rig.run(2 * kS);

    const RecordingFfbSink::Lease lease = rig.ffbSink().lease(IFfbSink::kCentringSpringSlot);
    ASSERT_GT(lease.shortestDurationMs, 0U);
    EXPECT_LE(lease.longestNs, kFfbRenewAfterNs + kWake.ffbNs);
    ASSERT_TRUE(lease.endsAtNs.has_value());
    EXPECT_LE(*lease.endsAtNs, 2 * kS + std::uint64_t{lease.shortestDurationMs} * kMs);
}

// The force stops: the loop goes back to waking only for news (no 4 ms timer once nothing plays).
TEST(PushLoop, OnceTheForceStopsTheLoopRestsAgain) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    EmulatedSocket game;
    game.constantForce(0, 0.3F);
    game.constantForce(500 * kMs, 0.0F, false);
    PushLoopRig rig(clock, wheel);
    rig.addGameFfb(game);
    rig.run(2 * kS);

    EXPECT_GE(rig.passesBetween(0, 500 * kMs), 120U);   // every 4 ms while it played
    EXPECT_LE(rig.passesBetween(1 * kS, 2 * kS), 10U);  // the idle timer after
}

// --- what the loop tells others ---

// The app's log level goes to the state's reader at once and again every LogLevelPacket::kRepeatMs (a game started
// later), even with the wheel at rest: the idle timer is enough for it.
TEST(PushLoop, TheLogLevelIsRepeatedEvenAtRest) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    PushLoopRig rig(clock, wheel);
    rig.run(10 * kS);

    const auto& times = rig.logLevelTimes();
    ASSERT_GE(times.size(), 4U);
    EXPECT_EQ(times.front(), 0U);
    for (std::size_t i = 1; i < times.size(); ++i) {
        EXPECT_GE(times[i] - times[i - 1], LogLevelPacket::kRepeatMs * kMs);
        EXPECT_LE(times[i] - times[i - 1], LogLevelPacket::kRepeatMs * kMs + kWake.idleNs);
    }
}

// Pedals pressed for GameUseWatch::kPedalMs while the game never sends force feedback: the window says the game
// drives from another controller; its first packet clears that.
TEST(PushLoop, AGameThatNeverPlaysForceFeedbackIsSaidToIgnoreTheWheel) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    wheel.moveAxis(1 * kS, 1, 1.0F);   // the throttle held down
    EmulatedSocket game;               // the game's socket, but it sends nothing
    const std::uint64_t warnAt = 1 * kS + GameUseWatch::kPedalMs * kMs;
    game.arrive(warnAt + 2 * kS);      // then its first packet
    PushLoopRig::Options options;
    options.windowOpen = true;
    options.mapper.throttle.sourceAxis = 1;
    {
        PushLoopRig rig(clock, wheel, options);
        rig.addGameFfb(game);
        rig.run(warnAt + 1 * kS);
        EXPECT_TRUE(rig.frame().gameIgnoresWheel);
    }
    VirtualClock clock2;
    EmulatedPushDevice wheel2("R3", clock2);
    wheel2.moveAxis(1 * kS, 1, 1.0F);
    EmulatedSocket game2;
    game2.arrive(warnAt + 2 * kS);
    PushLoopRig rig(clock2, wheel2, options);
    rig.addGameFfb(game2);
    rig.run(warnAt + 3 * kS);
    EXPECT_FALSE(rig.frame().gameIgnoresWheel);
}

TEST(PushLoop, TheRgtsForceButtonSwitchesTheCentringSpringOffAndOn) {
    // The RGT's Force button (target button 12; the default mapping takes the wheel's button 12): its first press
    // stops the centring spring, the next plays it again; the spring is on from Start.
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    wheel.setButton(300 * kMs, 12, true);
    wheel.setButton(350 * kMs, 12, false);
    wheel.setButton(600 * kMs, 12, true);
    wheel.setButton(650 * kMs, 12, false);
    EmulatedSocket game;   // force feedback, but the game sends nothing
    PushLoopRig::Options options;
    options.targetProfile = "tm_rgt";
    options.centringSpringPercent = 40.0F;
    PushLoopRig rig(clock, wheel, options);
    rig.addGameFfb(game);
    rig.run(1 * kS);

    constexpr std::size_t kSpring = IFfbSink::kCentringSpringSlot;
    using Kind = RecordingFfbSink::Call::Kind;
    const auto calls = [&](const Kind kind, const std::uint64_t from, const std::uint64_t to) {
        int n = 0;
        for (const auto& c : rig.ffbSink().calls()) {
            n += c.kind == kind && c.slot == kSpring && c.atNs >= from && c.atNs < to ? 1 : 0;
        }
        return n;
    };
    EXPECT_GE(calls(Kind::Play, 0, 300 * kMs), 1);
    EXPECT_EQ(calls(Kind::Stop, 0, 300 * kMs), 0);
    EXPECT_EQ(calls(Kind::Stop, 300 * kMs, 310 * kMs), 1);
    EXPECT_EQ(calls(Kind::Play, 300 * kMs, 600 * kMs), 0);
    EXPECT_GE(calls(Kind::Play, 600 * kMs, 610 * kMs), 1);
    EXPECT_EQ(calls(Kind::Stop, 600 * kMs, 1 * kS), 0);
    EXPECT_TRUE(rig.shared().forceOn.load());
    EXPECT_EQ(rig.shared().forcePresses.load(), 2U);   // for the window side to save each one
}

TEST(PushLoop, TheRgtsForceButtonStartsAsTheLastSessionLeftIt) {
    // [tm_rgt] force = off: no centring spring from Start at 40%; the first press plays it and says so for saving
    // (LoopShared::forceOn, forcePresses); then [tm_rgt] force = off from the file (LoopShared::forceAsked) stops it.
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    wheel.setButton(300 * kMs, 12, true);
    wheel.setButton(350 * kMs, 12, false);
    EmulatedSocket game;   // the playing spring keeps the loop passing: the file's change is taken at once
    PushLoopRig::Options options;
    options.targetProfile = "tm_rgt";
    options.centringSpringPercent = 40.0F;
    options.forceOn = false;
    options.liveChanges.push_back({600 * kMs, [](Pipeline& /*pipeline*/, service::LoopShared& shared) {
                                       shared.forceAsked.store(0);
                                   }});
    PushLoopRig rig(clock, wheel, options);
    rig.addGameFfb(game);
    rig.run(1 * kS);

    constexpr std::size_t kSpring = IFfbSink::kCentringSpringSlot;
    using Kind = RecordingFfbSink::Call::Kind;
    const auto calls = [&](const Kind kind, const std::uint64_t from, const std::uint64_t to) {
        int n = 0;
        for (const auto& c : rig.ffbSink().calls()) {
            n += c.kind == kind && c.slot == kSpring && c.atNs >= from && c.atNs < to ? 1 : 0;
        }
        return n;
    };
    EXPECT_EQ(calls(Kind::Play, 0, 300 * kMs), 0);
    EXPECT_GE(calls(Kind::Play, 300 * kMs, 310 * kMs), 1);
    EXPECT_EQ(calls(Kind::Stop, 600 * kMs, 610 * kMs), 1);
    EXPECT_EQ(calls(Kind::Play, 610 * kMs, 1 * kS), 0);
    EXPECT_FALSE(rig.shared().forceOn.load());
    EXPECT_EQ(rig.shared().forcePresses.load(), 1U);   // the file's change is no press: nothing to save again
}

// --- live changes from the window side (LiveMapping.hpp: the Mapping tab while running) ---

// The RGT's AXES and PEDAL SET switched while driving: the loop's next pass publishes the new mode, with no new device
// and nothing else to do (Pipeline::setRgtMode; the HID descriptor is the same for every mode).
TEST(PushLoop, TheRgtsModeSwitchedMidSessionIsInTheNextPublishedReport) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    wheel.sweep(0, 1 * kS, 1 * kMs);
    PushLoopRig::Options options;
    options.targetProfile = "tm_rgt";   // Start: 5 axes with the clutch
    constexpr std::uint64_t kSwitchNs = 500 * kMs;
    options.liveChanges.push_back({kSwitchNs, [](Pipeline& pipeline, service::LoopShared& /*shared*/) {
                                       pipeline.setRgtMode(RgtMode{RgtAxes::Two, RgtPedalSet::Levers});
                                   }});
    PushLoopRig rig(clock, wheel, options);
    rig.run(1 * kS);

    const auto* const before = rig.publishedAt(kSwitchNs - 1);
    ASSERT_NE(before, nullptr);
    const TargetReport five = before->report;
    const PushLoopRig::Published* after = nullptr;
    for (const auto& p : rig.published()) {
        if (p.atNs >= kSwitchNs) {
            after = &p;
            break;
        }
    }
    ASSERT_NE(after, nullptr);
    EXPECT_LE(after->atNs - kSwitchNs, 2 * kMs);   // the next pass, not the next Start
    // 2 axes: gas and brake on Y as one axis, Rz at rest (the pedals did not move).
    TargetReport pair;
    pair.throttle = five.throttle;
    pair.brake = five.brake;
    EXPECT_EQ(after->report.brake, combinedPedals(pair));
    EXPECT_EQ(after->report.throttle, 65535);
    EXPECT_NE(after->report.brake, five.brake);
    EXPECT_EQ(rig.publishedAt(1 * kS)->report.brake, combinedPedals(pair));   // and it stays
}

// The rotation the virtual wheel reports (StatePacket::rotationDeg; ACC divides its steering by it): the mapping's at
// Start, then a running game's own and back (WindowSide::followRotation: TeePublisher::setRotation), each from the
// next published state on.
TEST(PushLoop, ThePublishedRotationFollowsTheMappingThenTheRunningGame) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    wheel.sweep(0, 1 * kS, 1 * kMs);
    PushLoopRig::Options options;
    options.mapper.steering.targetRotationDeg = 540.0F;
    options.rotationChanges.push_back({400 * kMs, 180.0F});   // a game with its own rotation starts (NFS Payback)
    options.rotationChanges.push_back({700 * kMs, 540.0F});   // it ends
    PushLoopRig rig(clock, wheel, options);
    rig.run(1 * kS);

    ASSERT_FALSE(rig.published().empty());
    const auto rotationsBetween = [&](const std::uint64_t from, const std::uint64_t to) {
        std::vector<std::uint16_t> seen;
        for (const auto& p : rig.published()) {
            if (p.atNs >= from && p.atNs < to && (seen.empty() || seen.back() != p.rotationDeg)) {
                seen.push_back(p.rotationDeg);
            }
        }
        return seen;
    };
    EXPECT_EQ(rotationsBetween(0, 400 * kMs), std::vector<std::uint16_t>{540});
    EXPECT_EQ(rotationsBetween(400 * kMs, 700 * kMs), std::vector<std::uint16_t>{180});
    EXPECT_EQ(rotationsBetween(700 * kMs, 1 * kS), std::vector<std::uint16_t>{540});
}

// The centring spring's strength changed while running: the loop takes it at its next pass. With the RGT's Force
// button switched off it stays off, and the next press plays the new strength.
TEST(PushLoop, ACentringSpringChangedWhileRunningReachesTheWheelAndTheForceButtonKeepsIt) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    // Driving all along (a pass every millisecond, so each live change is taken at once), the Force button pressed in
    // between; the device takes its changes in time order.
    wheel.sweep(0, 500 * kMs, 1 * kMs);
    wheel.setButton(500 * kMs, 12, true);   // the Force button: off
    wheel.sweep(501 * kMs, 550 * kMs, 1 * kMs);
    wheel.setButton(550 * kMs, 12, false);
    wheel.sweep(551 * kMs, 800 * kMs, 1 * kMs);
    wheel.setButton(800 * kMs, 12, true);   // on again
    wheel.sweep(801 * kMs, 850 * kMs, 1 * kMs);
    wheel.setButton(850 * kMs, 12, false);
    wheel.sweep(851 * kMs, 1 * kS, 1 * kMs);
    EmulatedSocket game;   // force feedback, but the game sends nothing
    PushLoopRig::Options options;
    options.targetProfile = "tm_rgt";
    options.centringSpringPercent = 0.0F;   // off at Start
    const auto ask = [](const float percent) {
        return [percent](Pipeline& /*pipeline*/, service::LoopShared& shared) {
            shared.centringSpringAsked.store(percent);
        };
    };
    options.liveChanges.push_back({300 * kMs, ask(40.0F)});
    options.liveChanges.push_back({700 * kMs, ask(60.0F)});
    PushLoopRig rig(clock, wheel, options);
    rig.addGameFfb(game);
    rig.run(1 * kS);

    constexpr std::size_t kSpring = IFfbSink::kCentringSpringSlot;
    using Kind = RecordingFfbSink::Call::Kind;
    const auto calls = [&](const Kind kind, const std::uint64_t from, const std::uint64_t to) {
        int n = 0;
        for (const auto& c : rig.ffbSink().calls()) {
            n += c.kind == kind && c.slot == kSpring && c.atNs >= from && c.atNs < to ? 1 : 0;
        }
        return n;
    };
    EXPECT_EQ(calls(Kind::Play, 0, 300 * kMs), 0);
    EXPECT_GE(calls(Kind::Play, 300 * kMs, 305 * kMs), 1);
    EXPECT_EQ(calls(Kind::Stop, 500 * kMs, 510 * kMs), 1);
    EXPECT_EQ(calls(Kind::Play, 510 * kMs, 800 * kMs), 0);   // 60% asked at 700 ms: still off
    EXPECT_GE(calls(Kind::Play, 800 * kMs, 810 * kMs), 1);
    // Played at the new strength (as the limiter lets it through).
    const RecordingFfbSink::Call* last = nullptr;
    for (const auto& c : rig.ffbSink().calls()) {
        if (c.kind == Kind::Play && c.slot == kSpring) last = &c;
    }
    ASSERT_NE(last, nullptr);
    EXPECT_EQ(last->effect.type, FfbEffectType::Constant);   // a force from the position, never a spring effect
    EXPECT_LE(std::abs(last->effect.constantLevel), 60.0F / kCentringSpringMaxPercent + 1e-3F);
}

// The centring spring follows the wheel: held right it pulls left with the position's sign, and the loop keeps waking
// while it plays, so the force reaches its level through the slew with no input coming in; turned left, it follows.
TEST(PushLoop, TheCentringSpringFollowsTheWheelWithNoInputComing) {
    VirtualClock clock;
    EmulatedPushDevice wheel("R3", clock);
    wheel.moveAxis(100 * kMs, 0, 0.5F);
    wheel.moveAxis(500 * kMs, 0, -0.5F);
    EmulatedSocket game;   // force feedback, but the game sends nothing
    PushLoopRig::Options options;
    options.targetProfile = "tm_rgt";
    options.centringSpringPercent = 50.0F;
    PushLoopRig rig(clock, wheel, options);
    rig.addGameFfb(game);
    rig.run(1 * kS);

    using Kind = RecordingFfbSink::Call::Kind;
    const auto lastBefore = [&](const std::uint64_t to) {
        const RecordingFfbSink::Call* last = nullptr;
        for (const auto& c : rig.ffbSink().calls()) {
            if (c.kind == Kind::Play && c.slot == IFfbSink::kCentringSpringSlot && c.atNs < to) last = &c;
        }
        return last;
    };
    const auto* const right = lastBefore(500 * kMs);
    ASSERT_NE(right, nullptr);
    EXPECT_EQ(right->effect.type, FfbEffectType::Constant);
    EXPECT_NEAR(right->effect.constantLevel, 0.25F, 1e-3F);
    const auto* const left = lastBefore(1 * kS);
    ASSERT_NE(left, nullptr);
    EXPECT_NEAR(left->effect.constantLevel, -0.25F, 1e-3F);
}

}  // namespace
}  // namespace wheelbri::emulators

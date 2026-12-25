// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "wheelbri/DeviceProfile.hpp"
#include "wheelbri/Devices.hpp"
#include "wheelbri/Mapper.hpp"
#include "wheelbri/Pacing.hpp"
#include "wheelbri/GameProfiles.hpp"
#include "wheelbri/UdpLoopback.hpp"

#include <array>
#include <atomic>
#include <optional>

namespace wheelbri {

// One tick of the input path: physical wheel -> mapping -> emulated device encoding -> shim.
class Pipeline {
public:
    Pipeline(IInputSource& source, const Mapper& mapper, const IDeviceProfile& profile, IStatePublisher& publisher);

    // The accessories the mapping reads (device 1, 2, ...; null = not used), polled after the wheel every tick.
    void setAccessories(const std::array<IInputSource*, MapperConfig::kMaxAccessories>& accessories) {
        accessories_ = accessories;
    }

    // From now on the state is published only when it changed, at most once every `minIntervalNs`, and after
    // StateSendGate::kKeepAliveNs without a change (StateSendGate); tick() then needs the time. Without it every tick
    // publishes (the tests).
    void limitSending(const std::uint64_t minIntervalNs) { gate_.emplace(minIntervalNs); }

    // Which pedal each published pedal field carries: a game profile's (GameProfiles.hpp, routePedals) while that game
    // runs with the virtual wheel, else straight through. Safe from another thread; the next tick uses it.
    // lastReport() stays as mapped (the user's pedals).
    void setPedalRoute(const PedalRoute route) {
        const std::uint32_t packed = static_cast<std::uint32_t>(route.from[0]) |
                                     (static_cast<std::uint32_t>(route.from[1]) << 8U) |
                                     (static_cast<std::uint32_t>(route.from[2]) << 16U);
        pedalRoute_.store(packed, std::memory_order_relaxed);
    }
    [[nodiscard]] PedalRoute pedalRoute() const {
        const std::uint32_t packed = pedalRoute_.load(std::memory_order_relaxed);
        return PedalRoute{{static_cast<std::uint8_t>(packed & 0xFFU), static_cast<std::uint8_t>((packed >> 8U) & 0xFFU),
                           static_cast<std::uint8_t>((packed >> 16U) & 0xFFU)}};
    }
    // Logitech's "Report Combined Pedals" ([pedals] combined, or the running game's: GameTuning.hpp): the published
    // throttle carries the combined pedals and the brake rests in the middle (withCombinedPedals), before the pedal
    // route. lastReport() stays as mapped. Safe from another thread; the next tick uses it.
    void setCombinedPedals(const bool on) { combinedPedals_.store(on, std::memory_order_relaxed); }
    [[nodiscard]] bool combinedPedals() const { return combinedPedals_.load(std::memory_order_relaxed); }
    // The RGT's axis mode and pedal set ([tm_rgt]; withRgtMode), for an RGT target only; nullopt for every other. With a
    // mode the published pedals are the mode's and the combined pedals and the pedal route do not apply. lastReport()
    // stays as mapped. Safe from another thread; the next tick uses it.
    void setRgtMode(const std::optional<RgtMode> mode) {
        rgtMode_.store(mode ? static_cast<std::uint8_t>(static_cast<unsigned>(mode->axes) |
                                                        (mode->pedalSet == RgtPedalSet::Clutch ? 0x10U : 0U))
                            : std::uint8_t{0},
                       std::memory_order_relaxed);
    }
    [[nodiscard]] std::optional<RgtMode> rgtMode() const {
        const std::uint8_t packed = rgtMode_.load(std::memory_order_relaxed);
        if (packed == 0) return std::nullopt;
        return RgtMode{static_cast<RgtAxes>(packed & 0x0FU),
                       (packed & 0x10U) != 0 ? RgtPedalSet::Clutch : RgtPedalSet::Levers};
    }
    // The TMX's throttle and clutch swapped ([tm_tmx] pedals, its MODE button): they swap places in the mapped state
    // before it is encoded, as the real wheel swaps them before anything reads them. lastState() and lastReport() stay
    // as mapped. Safe from another thread; the next tick uses it.
    void setPedalsSwapped(const bool on) { pedalsSwapped_.store(on, std::memory_order_relaxed); }
    [[nodiscard]] bool pedalsSwapped() const { return pedalsSwapped_.load(std::memory_order_relaxed); }
    // The shifter's mode on a target with a sequential mode ([g25] shifter, SequentialButtons; other targets ignore
    // it): in Sequential, Shifter + presses Gear 1 and Shifter - Gear 2, and the other gears are released; in
    // H-pattern the gears are as mapped. A press of Mode switch flips it (and bumps shifterFlips, for the loop to save
    // it); on that tick every gear is released. Applied to the mapped state, so lastState() and lastReport() show what
    // the game gets. Safe from another thread; the next tick uses it.
    void setSequential(const bool on) { sequential_.store(on, std::memory_order_relaxed); }
    [[nodiscard]] bool sequential() const { return sequential_.load(std::memory_order_relaxed); }
    // How many times Mode switch flipped the mode since the pipeline was made. Safe from another thread.
    [[nodiscard]] std::uint32_t shifterFlips() const { return shifterFlips_.load(std::memory_order_relaxed); }
    // The anti-dead zone in percent ([steering] anti_deadzone, or the running game's: AntiDeadZone.hpp), 0 = off:
    // applied to the published steering only; lastState() and lastReport() stay as mapped. Safe from another thread;
    // the next tick uses it.
    void setAntiDeadZone(const float percent) { antiDeadZone_.store(percent, std::memory_order_relaxed); }
    [[nodiscard]] float antiDeadZone() const { return antiDeadZone_.load(std::memory_order_relaxed); }
    // The target's profile (as given to the constructor).
    [[nodiscard]] const IDeviceProfile& profile() const { return profile_; }


    // The order the target's buttons reach the game in ([buttons] order, ButtonOrder): Native publishes them through
    // IDeviceProfile::nativeButtons. lastReport() keeps them as named (what the window and telemetry show). Safe from
    // another thread; the next tick uses it.
    void setButtonOrder(const ButtonOrder order) {
        nativeButtons_.store(order == ButtonOrder::Native && profile_.hasNativeButtonOrder(),
                             std::memory_order_relaxed);
    }
    [[nodiscard]] bool nativeButtons() const { return nativeButtons_.load(std::memory_order_relaxed); }
    // The mapping when no game with its own values runs: the constructor's until a new one is set (the Mapping tab's
    // values changed while the session runs, LiveMapping.hpp). Safe from another thread; the next tick uses it. The
    // mapper must stay alive until the pipeline no longer ticks (the service keeps every one it made for the
    // session). Never null.
    void setMapper(const Mapper& mapper) { mapper_.store(&mapper, std::memory_order_release); }
    [[nodiscard]] const Mapper& mapper() const { return *mapper_.load(std::memory_order_acquire); }
    // The mapping while a game with its own values runs (GameTuning.hpp, tunedMapper): used instead of the one given
    // to the constructor until set back to null. Safe from another thread; the next tick uses it. The mapper must stay
    // alive until the pipeline no longer ticks (the service keeps every one it made for the whole session).
    void setGameMapper(const Mapper* mapper) { gameMapper_.store(mapper, std::memory_order_release); }
    [[nodiscard]] const Mapper* gameMapper() const { return gameMapper_.load(std::memory_order_acquire); }

    // Returns false once the wheel or an accessory is gone (lostDevice() says which). `nowNs`: monotonic time, for
    // limitSending.
    bool tick(std::uint64_t nowNs = 0);

    [[nodiscard]] const RawInputState& lastRaw() const { return inputs_.devices[0]; }   // the wheel's
    [[nodiscard]] const RawInputs& lastInputs() const { return inputs_; }
    // Whether the last tick read anything different from the tick before (any device, any axis, button or hat).
    [[nodiscard]] bool inputChanged() const { return inputChanged_; }
    // The device that stopped delivering (0 = the wheel), after tick() returned false.
    [[nodiscard]] int lostDevice() const { return lostDevice_; }
    [[nodiscard]] const WheelState& lastState() const { return state_; }
    // The mapped target report, before the anti-dead zone, combined pedals, the RGT's mode, the TMX's swap and the
    // game's pedal layout (telemetry's steer..hat).
    [[nodiscard]] const TargetReport& lastReport() const { return report_; }
    // What the last tick published: lastReport() with the anti-dead zone, combined pedals, the game's pedal route and
    // the button order applied (what the game reads; telemetry's out_*).
    [[nodiscard]] const TargetReport& lastPublished() const { return packet_.report; }
    // What the game reads, for the Live tab: lastPublished()'s axes, with the buttons as named (lastReport()'s: the
    // picture lights each by its name, in either button order). Off the hot path (the window's copy).
    [[nodiscard]] TargetReport publishedReport() const {
        TargetReport shown = packet_.report;
        shown.buttons = report_.buttons;
        return shown;
    }
    // publishedReport() back in WheelState units (IDeviceProfile::decode): the steering and pedals as the game reads
    // them; buttons and hat as mapped.
    [[nodiscard]] WheelState publishedState() const {
        WheelState shown = profile_.decode(packet_.report);
        shown.buttons = state_.buttons;
        shown.hat = state_.hat;
        return shown;
    }
    [[nodiscard]] std::uint32_t sequence() const { return packet_.sequence; }   // packets published
    [[nodiscard]] const StateSendGate* sendGate() const { return gate_ ? &*gate_ : nullptr; }
    [[nodiscard]] std::uint64_t publishFailures() const { return publishFailures_; }

private:
    IInputSource& source_;
    std::atomic<const Mapper*> mapper_;
    const IDeviceProfile& profile_;
    IStatePublisher& publisher_;

    std::array<IInputSource*, MapperConfig::kMaxAccessories> accessories_{};
    RawInputs inputs_;
    int lostDevice_ = -1;
    bool inputChanged_ = false;
    WheelState state_;
    TargetReport report_;
    StatePacket packet_;
    std::atomic<const Mapper*> gameMapper_{nullptr};
    std::atomic<bool> nativeButtons_{false};
    std::atomic<bool> combinedPedals_{false};
    std::atomic<bool> pedalsSwapped_{false};
    // The sequential mode (setSequential): the target's buttons as bits, all 0 for a target without one.
    struct ShifterBits {
        std::uint32_t gears = 0;   // every gear, reverse included
        std::uint32_t gear1 = 0;
        std::uint32_t gear2 = 0;
        std::uint32_t shiftUp = 0;
        std::uint32_t shiftDown = 0;
        std::uint32_t modeSwitch = 0;
    };
    [[nodiscard]] static ShifterBits shifterBits(const IDeviceProfile& profile);
    void applyShifterMode();
    ShifterBits shifter_;
    bool modeSwitchDown_ = false;
    std::atomic<bool> sequential_{false};
    std::atomic<std::uint32_t> shifterFlips_{0};
    std::atomic<std::uint8_t> rgtMode_{0};   // 0: not the RGT; else its axes | 0x10 for the clutch
    std::atomic<float> antiDeadZone_{0.0F};
    std::atomic<std::uint32_t> pedalRoute_{0x00020100U};   // PedalRoute packed: straight through
    std::uint64_t publishFailures_ = 0;
    std::optional<StateSendGate> gate_;
};

}  // namespace wheelbri

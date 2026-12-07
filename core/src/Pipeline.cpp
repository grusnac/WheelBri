// SPDX-License-Identifier: GPL-3.0-or-later
#include "wheelbri/Pipeline.hpp"

#include "wheelbri/AntiDeadZone.hpp"
#include "wheelbri/Logging.hpp"

#include <utility>

namespace wheelbri {

namespace {

const logging::Logger& log() {
    static const logging::Logger logger = logging::get("core.pipeline");
    return logger;
}

}  // namespace

Pipeline::Pipeline(IInputSource& source, const Mapper& mapper, const IDeviceProfile& profile,
                   IStatePublisher& publisher)
    : source_(source), mapper_(&mapper), profile_(profile), publisher_(publisher), shifter_(shifterBits(profile)) {
    WE_LOG_INFO(log(), "pipeline: '{}' -> '{}' ({:04x}:{:04x})", source_.name(), profile_.identity().productName,
                profile_.identity().vendorId, profile_.identity().productId);
}

Pipeline::ShifterBits Pipeline::shifterBits(const IDeviceProfile& profile) {
    ShifterBits bits;
    const std::optional<SequentialButtons> seq = profile.sequentialButtons();
    const int gear1 = profile.gearButton(0);
    const int gear2 = profile.gearButton(1);
    if (!seq || gear1 < 0 || gear1 >= 32 || gear2 < 0 || gear2 >= 32 || seq->modeSwitch >= 32 || seq->shiftUp >= 32 ||
        seq->shiftDown >= 32) {
        return bits;
    }
    for (std::size_t g = 0; g < kGearCount; ++g) {
        const int button = profile.gearButton(g);
        if (button >= 0 && button < 32) bits.gears |= 1U << static_cast<unsigned>(button);
    }
    bits.gear1 = 1U << static_cast<unsigned>(gear1);
    bits.gear2 = 1U << static_cast<unsigned>(gear2);
    bits.shiftUp = 1U << seq->shiftUp;
    bits.shiftDown = 1U << seq->shiftDown;
    bits.modeSwitch = 1U << seq->modeSwitch;
    return bits;
}

void Pipeline::applyShifterMode() {
    const std::uint32_t mapped = state_.buttons;
    const bool down = (mapped & shifter_.modeSwitch) != 0;
    const bool pressed = down && !modeSwitchDown_;
    modeSwitchDown_ = down;
    if (pressed) {
        const bool now = !sequential();
        sequential_.store(now, std::memory_order_relaxed);
        shifterFlips_.fetch_add(1, std::memory_order_relaxed);
        WE_LOG_INFO(log(), "shifter: Mode switch pressed, {} now", now ? "sequential" : "H-pattern");
        state_.buttons &= ~shifter_.gears;   // no gear held across the switch
        return;
    }
    if (!sequential()) return;
    std::uint32_t buttons = mapped & ~shifter_.gears;
    if ((mapped & shifter_.shiftUp) != 0) buttons |= shifter_.gear1;
    if ((mapped & shifter_.shiftDown) != 0) buttons |= shifter_.gear2;
    state_.buttons = buttons;
}

bool Pipeline::tick(const std::uint64_t nowNs) {
    const RawInputs previous = inputs_;   // a copy on the stack, no allocation
    inputChanged_ = false;                // until every device has been read
    if (!source_.poll(inputs_.devices[0])) {
        WE_LOG_WARN(log(), "pipeline: input source '{}' stopped delivering after {} ticks", source_.name(),
                    packet_.sequence);
        lostDevice_ = 0;
        return false;
    }
    for (std::size_t i = 0; i < accessories_.size(); ++i) {
        if (accessories_[i] != nullptr && !accessories_[i]->poll(inputs_.devices[i + 1])) {
            WE_LOG_WARN(log(), "pipeline: accessory '{}' stopped delivering after {} ticks", accessories_[i]->name(),
                        packet_.sequence);
            lostDevice_ = static_cast<int>(i + 1);
            return false;
        }
    }
    inputChanged_ = !(inputs_ == previous);
    const Mapper* const game = gameMapper();
    state_ = (game != nullptr ? *game : *mapper_.load(std::memory_order_acquire)).map(inputs_);
    if (shifter_.modeSwitch != 0) applyShifterMode();
    report_ = profile_.encode(state_);
    TargetReport published = report_;
    const float antiDeadZonePercent = antiDeadZone();
    const bool swapped = pedalsSwapped();
    if (antiDeadZonePercent > 0.0F || swapped) {
        WheelState shown = state_;
        if (antiDeadZonePercent > 0.0F) shown.steering = withAntiDeadZone(state_.steering, antiDeadZonePercent);
        if (swapped) std::swap(shown.throttle, shown.clutch);
        published = profile_.encode(shown);
    }
    if (const std::optional<RgtMode> rgt = rgtMode()) {
        packet_.report = withRgtMode(published, *rgt);
    } else {
        packet_.report = applyPedalRoute(combinedPedals() ? withCombinedPedals(published) : published, pedalRoute());
    }
    if (nativeButtons()) packet_.report.buttons = profile_.nativeButtons(packet_.report.buttons);
    if (!gate_ || gate_->shouldSend(packet_.report, nowNs)) {
        ++packet_.sequence;
        if (!publisher_.publish(packet_)) {
            ++publishFailures_;
        }
    }

    static logging::CallSampler sampler(5, 5000);
    if (const std::uint64_t call = sampler.next(); call != 0) {
        WE_LOG_TRACE(log(),
                     "tick #{}: raw[{:+.3f} {:+.3f} {:+.3f} {:+.3f}] btn={:016x}{:016x} hat={} -> steer={:+.4f} thr={:.3f} "
                     "brk={:.3f} clt={:.3f} btn={:08x} -> target steer={} thr={} brk={} clt={} (publish failures {})",
                     call, lastRaw().axes[0], lastRaw().axes[1], lastRaw().axes[2], lastRaw().axes[3], lastRaw().buttons.words[1], lastRaw().buttons.words[0],
                     lastRaw().hat,
                     state_.steering, state_.throttle, state_.brake, state_.clutch, state_.buttons,
                     report_.steering, report_.throttle, report_.brake, report_.clutch,
                     publishFailures_);
    }
    return true;
}

}  // namespace wheelbri

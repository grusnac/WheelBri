// SPDX-License-Identifier: GPL-3.0-or-later
#include "PushEmulators.hpp"

#include "wheelbri/DeviceProfile.hpp"
#include "wheelbri/FfbController.hpp"
#include "wheelbri/HidWheelDevice.hpp"
#include "wheelbri/Mapper.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

namespace wheelbri::emulators {

// --- EmulatedPushDevice ---

void EmulatedPushDevice::setState(const std::uint64_t atNs, const RawInputState& state) {
    if (!times_.empty() && atNs < times_.back()) throw std::invalid_argument("changes must be scheduled in time order");
    times_.push_back(atNs);
    states_.push_back(state);
}

void EmulatedPushDevice::moveAxis(const std::uint64_t atNs, const int axis, const float value) {
    if (!times_.empty() && atNs < times_.back()) throw std::invalid_argument("changes must be scheduled in time order");
    RawInputState next = states_.empty() ? RawInputState{} : states_.back();
    next.axes[static_cast<std::size_t>(axis)] = value;
    times_.push_back(atNs);
    states_.push_back(next);
}

void EmulatedPushDevice::setButton(const std::uint64_t atNs, const int button, const bool pressed) {
    if (!times_.empty() && atNs < times_.back()) throw std::invalid_argument("changes must be scheduled in time order");
    RawInputState next = states_.empty() ? RawInputState{} : states_.back();
    next.buttons.set(button, pressed);
    times_.push_back(atNs);
    states_.push_back(next);
}

void EmulatedPushDevice::sweep(const std::uint64_t fromNs, const std::uint64_t toNs, const std::uint64_t everyNs,
                               const int axis) {
    int step = 0;
    for (std::uint64_t t = fromNs; t < toNs; t += everyNs, ++step) {
        // -1 .. 1 and back in 200 steps; every step a different value from the one before.
        const int phase = step % 400;
        const float value = static_cast<float>(phase < 200 ? phase : 400 - phase) / 100.0F - 1.0F;
        moveAxis(t, axis, value);
    }
}

bool EmulatedPushDevice::poll(RawInputState& state) {
    const std::uint64_t now = clock_.now();
    if (now >= behaviour_.disconnectAtNs) return false;
    const auto after = std::upper_bound(times_.begin(), times_.end(), now);
    state = after == times_.begin() ? RawInputState{} : states_[static_cast<std::size_t>(after - times_.begin()) - 1];
    return true;
}

bool EmulatedPushDevice::notified(const std::size_t change) const {
    if (!behaviour_.notifies || times_[change] >= behaviour_.stopNotifyingAtNs) return false;
    return behaviour_.dropEvery == 0 || (change + 1) % behaviour_.dropEvery != 0;
}

std::uint32_t EmulatedPushDevice::droppedNotifications() const {
    std::uint32_t dropped = 0;
    for (std::size_t i = 0; i < times_.size(); ++i) dropped += notified(i) ? 0U : 1U;
    return dropped;
}

std::uint64_t EmulatedPushDevice::nextSignalNs() const {
    if (!behaviour_.notifies) return kNever;
    std::uint64_t next = kNever;
    // The first change whose notification is due at or after pendingFromNs_.
    const std::uint64_t from = pendingFromNs_ > behaviour_.notifyDelayNs ? pendingFromNs_ - behaviour_.notifyDelayNs : 0;
    for (auto it = std::lower_bound(times_.begin(), times_.end(), from); it != times_.end(); ++it) {
        if (*it >= behaviour_.stopNotifyingAtNs) break;
        if (notified(static_cast<std::size_t>(it - times_.begin()))) {
            next = *it + behaviour_.notifyDelayNs;
            break;
        }
    }
    if (behaviour_.spuriousEveryNs > 0 && pendingFromNs_ < behaviour_.stopNotifyingAtNs) {
        const std::uint64_t every = behaviour_.spuriousEveryNs;
        const std::uint64_t k = std::max<std::uint64_t>(1, (pendingFromNs_ + every - 1) / every);
        if (k * every < behaviour_.stopNotifyingAtNs) next = std::min(next, k * every);
    }
    if (behaviour_.signalsDisconnect && behaviour_.disconnectAtNs != kNever &&
        behaviour_.disconnectAtNs >= pendingFromNs_) {
        next = std::min(next, behaviour_.disconnectAtNs);
    }
    return next;
}

// --- EmulatedSocket ---

void EmulatedSocket::arrive(const std::uint64_t atNs, const FfbPacket& packet) {
    if (!arrivals_.empty() && atNs < arrivals_.back().atNs) {
        throw std::invalid_argument("datagrams must be scheduled in time order");
    }
    Arrival arrival{atNs, packet};
    arrival.packet.sequence = ++sequence_;
    arrivals_.push_back(arrival);
}

void EmulatedSocket::arriveEvery(const std::uint64_t fromNs, const std::uint64_t toNs, const std::uint64_t everyNs) {
    for (std::uint64_t t = fromNs; t < toNs; t += everyNs) arrive(t);
}

void EmulatedSocket::constantForce(const std::uint64_t atNs, const float level, const bool playing,
                                   const std::uint8_t slot) {
    FfbPacket packet;
    packet.kind = FfbPacket::Kind::SlotState;
    packet.slot = slot;
    packet.playing = playing;
    packet.effect.type = FfbEffectType::Constant;
    packet.effect.constantLevel = level;
    arrive(atNs, packet);
}

std::vector<FfbPacket> EmulatedSocket::readAll(const std::uint64_t nowNs) {
    std::vector<FfbPacket> read;
    while (next_ < arrivals_.size() && arrivals_[next_].atNs <= nowNs) {
        latencies_.push_back(nowNs - arrivals_[next_].atNs);
        read.push_back(arrivals_[next_].packet);
        ++next_;
    }
    return read;
}

// --- RecordingFfbSink ---

bool RecordingFfbSink::play(const std::size_t slot, const FfbEffect& effect) {
    calls_.push_back({Call::Kind::Play, clock_.now(), slot, effect});
    return true;
}

void RecordingFfbSink::stop(const std::size_t slot) { calls_.push_back({Call::Kind::Stop, clock_.now(), slot, {}}); }

void RecordingFfbSink::stopAll() { calls_.push_back({Call::Kind::StopAll, clock_.now(), 0, {}}); }

void RecordingFfbSink::renew(const std::size_t slot) { calls_.push_back({Call::Kind::Renew, clock_.now(), slot, {}}); }

RecordingFfbSink::Lease RecordingFfbSink::lease(const std::size_t slot) const {
    Lease out;
    bool running = false;
    FfbEffectType type = FfbEffectType::Constant;
    std::uint64_t sinceNs = 0;   // its start or last renewal
    std::uint32_t durationMs = 0;
    const auto playedUntil = [&](const std::uint64_t atNs) { out.longestNs = std::max(out.longestNs, atNs - sinceNs); };
    for (const Call& call : calls_) {
        const bool mine = call.slot == slot;
        if (call.kind == Call::Kind::StopAll || (call.kind == Call::Kind::Stop && mine)) {
            if (running) playedUntil(call.atNs);
            running = false;
        } else if (call.kind == Call::Kind::Play && mine) {
            // As DinputFfbSink: started when it was not playing or is of another kind; an update leaves it running.
            if (!running || call.effect.type != type) {
                if (running) playedUntil(call.atNs);
                running = true;
                sinceNs = call.atNs;
                type = call.effect.type;
            }
            durationMs = ffbLeaseFor(call.effect).durationMs;
            out.shortestDurationMs =
                out.shortestDurationMs == 0 ? durationMs : std::min(out.shortestDurationMs, durationMs);
        } else if (call.kind == Call::Kind::Renew && mine && running) {
            playedUntil(call.atNs);
            sinceNs = call.atNs;
        }
    }
    if (running) out.endsAtNs = sinceNs + std::uint64_t{durationMs} * 1'000'000;
    return out;
}

float RecordingFfbSink::levelAt(const std::uint64_t atNs, const std::size_t slot) const {
    float level = 0.0F;
    for (const Call& call : calls_) {
        if (call.atNs > atNs) break;
        if (call.kind == Call::Kind::StopAll || (call.kind == Call::Kind::Stop && call.slot == slot)) level = 0.0F;
        if (call.kind == Call::Kind::Play && call.slot == slot) level = call.effect.constantLevel * call.effect.gain;
    }
    return level;
}

std::optional<std::uint64_t> RecordingFfbSink::stoppedAfter(const std::uint64_t fromNs, const std::size_t slot) const {
    std::optional<std::uint64_t> stopped;
    for (const Call& call : calls_) {
        if (call.atNs < fromNs) continue;
        const bool none = call.kind == Call::Kind::StopAll || (call.kind == Call::Kind::Stop && call.slot == slot) ||
                          (call.kind == Call::Kind::Play && call.slot == slot && call.effect.constantLevel == 0.0F);
        if (none && !stopped) stopped = call.atNs;
        if (!none && call.slot == slot && call.kind == Call::Kind::Play) stopped.reset();
    }
    return stopped;
}

// --- EmulatedWaitSet ---

int EmulatedWaitSet::addDevice(EmulatedPushDevice& device) {
    if (!device.notifies()) return -1;
    sources_.push_back({&device, nullptr});
    return static_cast<int>(sources_.size()) - 1;
}

int EmulatedWaitSet::addSocket(EmulatedSocket& socket) {
    if (!socket.waitable()) return -1;
    sources_.push_back({nullptr, &socket});
    return static_cast<int>(sources_.size()) - 1;
}

int EmulatedWaitSet::waitUntil(const std::uint64_t deadlineNs) {
    ++waits_;
    const std::uint64_t now = clock_.now();
    if (now >= failFromNs_) return kWaitFailed;
    std::uint64_t first = kNever;
    for (const Source& source : sources_) {
        const std::uint64_t ready = source.device != nullptr ? source.device->nextSignalNs()
                                                             : source.socket->nextArrivalNs();
        first = std::min(first, std::max(ready, now));
    }
    if (failFromNs_ <= std::min(first, deadlineNs)) {
        clock_.advanceTo(failFromNs_);
        return kWaitFailed;
    }
    if (first == kNever || first > deadlineNs) {
        clock_.advanceTo(deadlineNs);
        return kWaitTimedOut;
    }
    clock_.advanceTo(first);
    for (std::size_t i = 0; i < sources_.size(); ++i) {
        const Source& source = sources_[i];
        const std::uint64_t ready = source.device != nullptr ? source.device->nextSignalNs()
                                                             : source.socket->nextArrivalNs();
        if (ready <= first) {
            if (source.device != nullptr) source.device->takeSignal(clock_.now());
            return static_cast<int>(i);
        }
    }
    return kWaitTimedOut;   // not reached
}

// --- PushLoopRig ---

class PushLoopRig::CountingPublisher final : public IStatePublisher {
public:
    explicit CountingPublisher(PushLoopRig& rig) : rig_(rig) {}
    bool publish(const StatePacket& packet) override {
        ++published;
        rig_.published_.push_back({rig_.clock_.now(), packet.report, packet.rotationDeg});
        return true;
    }
    std::uint64_t published = 0;

private:
    PushLoopRig& rig_;
};

// A state the loop sent to one of TeePublisher's others (runLoop: the TrueForce interface's port), recorded.
class PushLoopRig::RecordingPublisher final : public IStatePublisher {
public:
    RecordingPublisher(VirtualClock& clock, std::vector<Published>& into) : clock_(clock), into_(into) {}
    bool publish(const StatePacket& packet) override {
        into_.push_back({clock_.now(), packet.report, packet.rotationDeg});
        return true;
    }

private:
    VirtualClock& clock_;
    std::vector<Published>& into_;
};

// What the loop asks of the system, on the virtual clock: EmulatedWaitSet for the wait, each pass costing
// passWorkNs (charged before the wait or sleep that follows it), the end of the run as a stop, and the window side
// closing at closeWindowAtNs.
class PushLoopRig::System final : public service::LoopSystem {
public:
    System(PushLoopRig& rig, const std::uint64_t endNs) : rig_(rig), endNs_(endNs) {}

    std::uint64_t nowNs() override { return rig_.clock_.now(); }
    int waitUntil(const std::uint64_t deadlineNs) override {
        chargeWork();
        const int ready = rig_.waitSet_.waitUntil(std::min(deadlineNs, endNs_));
        closeWindowIfDue();
        return ready;
    }
    void sleepNs(const std::uint64_t ns) override {
        const std::uint64_t until = rig_.clock_.now() + ns;
        chargeWork();
        rig_.clock_.advanceTo(std::min(until, endNs_));
        closeWindowIfDue();
    }
    [[nodiscard]] bool stopRequested() const override { return rig_.clock_.now() >= endNs_; }
    void publishLogLevel(LogLevel /*level*/) override { rig_.logLevelTimes_.push_back(rig_.clock_.now()); }
    void passDone(const std::uint64_t startNs, const WakeReason wokeBy) override {
        rig_.passTimes_.push_back(startNs);
        ++rig_.wokenBy_[static_cast<std::size_t>(wokeBy)];
        workDue_ = true;
    }

private:
    void chargeWork() {
        if (!workDue_) return;
        workDue_ = false;
        rig_.clock_.advanceBy(rig_.options_.passWorkNs);
    }
    // The window's own thread would set it whenever the window closed; the loop sees it after its wait. Its live
    // changes likewise: made while the loop waits (never waking it), seen at its next pass.
    void closeWindowIfDue() {
        if (rig_.clock_.now() >= rig_.options_.closeWindowAtNs) rig_.shared_.stop = true;
        auto& changes = rig_.options_.liveChanges;
        while (rig_.liveChangesDone_ < changes.size() && changes[rig_.liveChangesDone_].atNs <= rig_.clock_.now()) {
            changes[rig_.liveChangesDone_++].apply(*rig_.pipeline_, rig_.shared_);
        }
        auto& rotations = rig_.options_.rotationChanges;
        while (rig_.rotationChangesDone_ < rotations.size() &&
               rotations[rig_.rotationChangesDone_].atNs <= rig_.clock_.now()) {
            (void)rig_.tee_->setRotation(rotations[rig_.rotationChangesDone_++].rotationDeg);
        }
    }

    PushLoopRig& rig_;
    std::uint64_t endNs_;
    bool workDue_ = false;
};

// The game's force feedback as runLoop's GameFfb plays it: the socket's packets into the real FfbController, which
// drives the recording sink (limits, slew, watchdog).
class PushLoopRig::GameFfb final : public service::LoopFfb {
public:
    GameFfb(EmulatedSocket& socket, IFfbSink& sink) : socket_(socket), controller_(sink, FfbSafetyConfig{}) {}
    void pump(const std::uint64_t nowNs) override {
        for (const FfbPacket& packet : socket_.readAll(nowNs)) controller_.onPacket(packet, nowNs);
        controller_.update(nowNs);
    }
    [[nodiscard]] const FfbController& controller() const override { return controller_; }
    void setCentringSpring(const float percent) override { controller_.setCentringSpring(percent); }
    void setSteering(const float position) override { controller_.setSteering(position); }

private:
    EmulatedSocket& socket_;
    FfbController controller_;
};

PushLoopRig::PushLoopRig(VirtualClock& clock, EmulatedPushDevice& wheel, const Options& options)
    : clock_(clock), wheel_(wheel), options_(options), waitSet_(clock), sink_(clock) {}

PushLoopRig::~PushLoopRig() = default;

void PushLoopRig::addAccessory(EmulatedPushDevice& accessory) {
    if (accessoryCount_ >= accessories_.size()) {
        throw std::invalid_argument("at most " + std::to_string(accessories_.size()) + " accessories");
    }
    accessories_[accessoryCount_++] = &accessory;
}

void PushLoopRig::addGameFfb(EmulatedSocket& socket) {
    if (socket_ != nullptr) throw std::invalid_argument("one game socket per rig");
    socket_ = &socket;
}

int PushLoopRig::run(const std::uint64_t endNs) {
    if (loop_ != nullptr) throw std::logic_error("run() once per rig");
    const Mapper mapper(options_.mapper);
    const std::unique_ptr<IDeviceProfile> target = makeProfile(options_.targetProfile);
    if (target == nullptr) throw std::invalid_argument("unknown target profile: " + options_.targetProfile);
    const IDeviceProfile& profile = *target;
    const std::string shortName = profile.identity().shortName;
    const bool spring = profile.identity().centringSpring;
    CountingPublisher publisher(*this);
    // As runLoop: with trueforce on, on a target that has the interface, the state goes there too.
    RecordingPublisher trueForceState(clock_, trueForceStates_);
    std::vector<IStatePublisher*> others;
    if (const VirtualWheel* wheel = virtualWheel(options_.targetProfile);
        options_.target.trueForce && wheel != nullptr && wheel->trueForce) {
        others.push_back(&trueForceState);
    }
    service::TeePublisher tee(publisher, std::move(others), options_.mapper.steering.targetRotationDeg);
    tee_ = &tee;
    Pipeline pipeline(wheel_, mapper, profile, tee);
    pipeline.setAccessories(accessories_);
    // As runLoop at Start: the button order, combined pedals, the RGT's mode, the TMX's pedals, the G25's shifter.
    pipeline.setButtonOrder(options_.target.buttonOrder);
    pipeline.setCombinedPedals(options_.target.combinedPedals);
    if (shortName == "RGT") pipeline.setRgtMode(options_.target.rgt);
    if (shortName == "TMX") pipeline.setPedalsSwapped(options_.target.tmxPedalsSwapped);
    if (profile.sequentialButtons()) pipeline.setSequential(options_.target.g25Sequential);
    pipeline_ = &pipeline;
    System system(*this, endNs);
    std::unique_ptr<GameFfb> ffb = socket_ != nullptr ? std::make_unique<GameFfb>(*socket_, sink_) : nullptr;
    // As runLoop: with the RGT's Force button switched off ([tm_rgt] force = off) no spring at Start.
    const bool switchedOff = profile.forceButton().has_value() && !options_.forceOn;
    if (ffb != nullptr && spring) ffb->setCentringSpring(switchedOff ? 0.0F : options_.centringSpringPercent);
    std::vector<std::string> names;
    for (std::size_t i = 0; i < accessoryCount_; ++i) names.push_back(accessories_[i]->name());
    loop_ = std::make_unique<service::ServiceLoop>(service::ServiceLoop::Parts{
        .pipeline = pipeline,
        .system = system,
        .shared = shared_,
        .targetName = shortName,
        .accessoryNames = names,
        .ffb = ffb.get(),
        .forceButton = profile.forceButton(),
        .centringSpringPercent = spring ? options_.centringSpringPercent : 0.0F,
        .forceOn = options_.forceOn,
        .telemetry = nullptr,
        .print = false,
        .window = options_.windowOpen,
        .settings = options_.settings});
    // As runLoop: the wheel, the accessories, then the game's socket, each in the wait if it can be.
    loop_->addDevice(waitSet_.addDevice(wheel_) >= 0, wheel_.name());
    for (std::size_t i = 0; i < accessoryCount_; ++i) {
        auto& accessory = *static_cast<EmulatedPushDevice*>(accessories_[i]);
        loop_->addDevice(waitSet_.addDevice(accessory) >= 0, accessory.name());
    }
    if (socket_ != nullptr) loop_->addGameFfbSocket(waitSet_.addSocket(*socket_) >= 0);

    result_ = loop_->run();
    pipeline_ = nullptr;
    tee_ = nullptr;
    endedAtNs_ = clock_.now();
    if (result_ == service::kWheelLost) lostAtNs_ = endedAtNs_;
    return result_;
}

const PushLoopRig::Published* PushLoopRig::publishedAt(const std::uint64_t atNs) const {
    const Published* found = nullptr;
    for (const Published& p : published_) {
        if (p.atNs > atNs) break;
        found = &p;
    }
    return found;
}

const EventLoopControl& PushLoopRig::control() const {
    if (loop_ == nullptr) throw std::logic_error("control() after run()");
    return loop_->control();
}

std::optional<std::uint64_t> PushLoopRig::pollingFromNs() const {
    return loop_ != nullptr ? loop_->pollingSinceNs() : std::nullopt;
}

std::uint64_t PushLoopRig::passesBetween(const std::uint64_t fromNs, const std::uint64_t toNs) const {
    const auto first = std::lower_bound(passTimes_.begin(), passTimes_.end(), fromNs);
    const auto last = std::lower_bound(passTimes_.begin(), passTimes_.end(), toNs);
    return static_cast<std::uint64_t>(last - first);
}

std::vector<std::uint64_t> PushLoopRig::latencies(const EmulatedPushDevice& device, const std::uint64_t untilNs) const {
    std::vector<std::uint64_t> result;
    for (const std::uint64_t change : device.changeTimes()) {
        if (change >= untilNs) break;
        const auto pass = std::lower_bound(passTimes_.begin(), passTimes_.end(), change);
        result.push_back(pass == passTimes_.end() ? kNever : *pass - change);
    }
    return result;
}

std::uint64_t PushLoopRig::maxLatency(const EmulatedPushDevice& device, const std::uint64_t fromNs,
                                      const std::uint64_t untilNs) const {
    std::uint64_t worst = 0;
    for (const std::uint64_t change : device.changeTimes()) {
        if (change < fromNs) continue;
        if (change >= untilNs) break;
        const auto pass = std::lower_bound(passTimes_.begin(), passTimes_.end(), change);
        worst = std::max(worst, pass == passTimes_.end() ? kNever : *pass - change);
    }
    return worst;
}

std::uint64_t PushLoopRig::minPassGap() const {
    std::uint64_t gap = kNever;
    for (std::size_t i = 1; i < passTimes_.size(); ++i) gap = std::min(gap, passTimes_[i] - passTimes_[i - 1]);
    return gap;
}

}  // namespace wheelbri::emulators

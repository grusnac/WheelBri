// SPDX-License-Identifier: GPL-3.0-or-later
#include "SessionFakes.hpp"

#include <algorithm>
#include <utility>

namespace wheelbri::service::uitest {

// What the session publishes on a fixed port, kept by the stand-in.
class RecordingSessionSystem::Publisher final : public IStatePublisher {
public:
    Publisher(RecordingSessionSystem& owner, const std::uint16_t port) : owner_(owner), port_(port) {}
    bool publish(const StatePacket& packet) override {
        const std::lock_guard lock(owner_.mutex_);
        owner_.published_[port_].push_back(packet);
        return true;
    }

private:
    RecordingSessionSystem& owner_;
    std::uint16_t port_;
};

RecordingSessionSystem::RecordingSessionSystem(std::string instance) : instance_(std::move(instance)) {}

std::vector<std::string> RecordingSessionSystem::calls() const {
    const std::lock_guard lock(mutex_);
    return calls_;
}

bool RecordingSessionSystem::asked(const std::string& call) const {
    const std::lock_guard lock(mutex_);
    return std::find(calls_.begin(), calls_.end(), call) != calls_.end();
}

std::vector<StatePacket> RecordingSessionSystem::publishedOn(const std::uint16_t port) const {
    const std::lock_guard lock(mutex_);
    const auto found = published_.find(port);
    return found == published_.end() ? std::vector<StatePacket>{} : found->second;
}

void RecordingSessionSystem::record(std::string call) const {
    const std::lock_guard lock(mutex_);
    calls_.push_back(std::move(call));
}

std::unique_ptr<PrivilegedSteps> RecordingSessionSystem::openSteps(PrivilegedSteps::Problem& problem,
                                                                   std::string& message) {
    record("openSteps");
    problem = PrivilegedSteps::Problem::NoHelper;
    message = "the test's stand-in has no helper";
    return nullptr;
}

std::vector<HideFilter::Check> RecordingSessionSystem::checkHide(const std::vector<HideFilter::Target>& targets,
                                                                 const bool /*quiet*/) {
    record("checkHide");
    std::vector<HideFilter::Check> checks;
    for (const HideFilter::Target& target : targets) {
        HideFilter::Check check;
        check.target = target;
        check.state = HideFilter::State::NotConnected;   // as off Windows: no filter on any device
        checks.push_back(std::move(check));
    }
    return checks;
}

void RecordingSessionSystem::clearStaleHide() { record("clearStaleHide"); }

bool RecordingSessionSystem::classicFfbDriverInstalled(const VirtualWheel& /*wheel*/) {
    record("classicFfbDriverInstalled");
    return false;
}

bool RecordingSessionSystem::makerFfbDriverInstalled(const VirtualWheel& /*wheel*/) {
    record("makerFfbDriverInstalled");
    return false;
}

std::string RecordingSessionSystem::trueForceSdkPath() {
    record("trueForceSdkPath");
    return {};
}

std::unique_ptr<IStatePublisher> RecordingSessionSystem::fixedPortPublisher(const std::uint16_t port) {
    record("fixedPortPublisher " + std::to_string(port));
    return std::make_unique<Publisher>(*this, port);
}

SenderVerdict RecordingSessionSystem::ffbSender(const std::uint16_t /*port*/) { return SenderVerdict::Accept; }

std::string RecordingSessionSystem::instanceName() const {
    record("instanceName");
    return instance_;
}

}  // namespace wheelbri::service::uitest

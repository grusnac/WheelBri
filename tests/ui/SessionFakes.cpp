// SPDX-License-Identifier: GPL-3.0-or-later
#include "SessionFakes.hpp"

#include <algorithm>
#include <cstdio>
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

// The helper's steps, each "done" at once and recorded.
class RecordingSessionSystem::Steps final : public PrivilegedSteps {
public:
    explicit Steps(RecordingSessionSystem& owner) : owner_(owner) {}
    [[nodiscard]] const char* how() const override { return "the test's stand-in"; }
    bool installWheelDriver(const Cancelled& /*cancelled*/, std::string& /*message*/) override {
        owner_.record("steps.installWheelDriver");
        return true;
    }
    privileged::HideSetup putHideFilter(const std::vector<std::string>& /*install*/,
                                        const std::vector<std::string>& /*interfaces*/, const Cancelled& /*cancelled*/,
                                        std::string& /*message*/) override {
        owner_.record("steps.putHideFilter");
        return privileged::HideSetup::Running;
    }
    privileged::HideSetup takeHideFilterOff(const std::vector<std::string>& /*interfaces*/,
                                            const Cancelled& /*cancelled*/, std::string& /*message*/) override {
        owner_.record("steps.takeHideFilterOff");
        return privileged::HideSetup::Running;
    }
    bool createVirtualWheel(const VirtualWheel& wheel, const bool /*trueForceProbe*/,
                            const std::vector<std::string>& accessories, const Cancelled& /*cancelled*/,
                            std::string& instanceId, std::string& /*error*/) override {
        std::string call = "steps.createVirtualWheel " + std::string(wheel.instancePrefix);
        for (const std::string& accessory : accessories) call += " +" + accessory;
        owner_.record(std::move(call));
        instanceId = "TEST\\" + std::string(wheel.instancePrefix);
        return true;
    }
    void removeVirtualWheel() override { owner_.record("steps.removeVirtualWheel"); }
    bool hideRig(std::string& /*message*/) override {
        owner_.record("steps.hideRig");
        return true;
    }
    void showRig() override { owner_.record("steps.showRig"); }
    void shareLogFolder() override { owner_.record("steps.shareLogFolder"); }
    void setDriverLogLevel(const LogLevel /*level*/) override { owner_.record("steps.setDriverLogLevel"); }

private:
    RecordingSessionSystem& owner_;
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
    if (helper) return std::make_unique<Steps>(*this);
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
        check.state = hideState;
        if (hideState != HideFilter::State::NotConnected) {
            // One game-controller interface per device, named as Windows names them.
            char id[64];
            std::snprintf(id, sizeof id, "HID\\VID_%04X&PID_%04X\\TEST", target.id.vendorId, target.id.productId);
            check.interfaces.emplace_back(id);
        }
        checks.push_back(std::move(check));
    }
    return checks;
}

void RecordingSessionSystem::clearStaleHide() { record("clearStaleHide"); }

bool RecordingSessionSystem::classicFfbDriverInstalled(const VirtualWheel& /*wheel*/) {
    record("classicFfbDriverInstalled");
    return false;
}

maker_ffb_driver::State RecordingSessionSystem::makerFfbDriverState(const VirtualWheel& /*wheel*/) {
    record("makerFfbDriverState");
    return makerFfbDriver;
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

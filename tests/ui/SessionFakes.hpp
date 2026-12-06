// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// A computer for the real session (Session.cpp, SessionSystem.hpp) that touches nothing of the PC: the hide filter
// is on no device, there is no helper, the makers' drivers are not installed, the fixed driver ports are recorders,
// every force feedback sender is let through, and the one-session lock has a name of the test's own. It records what
// the session asked, in order (thread safe: the session runs on the app's session thread).

#include "SessionSystem.hpp"

#include "wheelbri/StatePacket.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace wheelbri::service::uitest {

class RecordingSessionSystem final : public SessionSystem {
public:
    // `instance`: the lock's name, so a test never meets a running WheelBri or another test (ctest -j).
    explicit RecordingSessionSystem(std::string instance);

    // Before Start. `helper`: openSteps gives steps that each say "done" (the virtual wheel made, the rig hidden),
    // else none (no helper). `hideState`: where the hide filter stands on every connected device of the rig (Ready:
    // in every stack; NotInstalled: not yet, the first Start puts it on); NotConnected: as off Windows.
    bool helper = false;
    HideFilter::State hideState = HideFilter::State::NotConnected;
    // What makerFfbDriverState answers: the maker's driver for the virtual wheel none, installed, or registered with
    // nothing behind it.
    maker_ffb_driver::State makerFfbDriver = maker_ffb_driver::State::None;

    // What the session asked, in order: "openSteps", "checkHide", "clearStaleHide", "classicFfbDriverInstalled",
    // "makerFfbDriverState", "trueForceSdkPath", "fixedPortPublisher <port>", "instanceName", and each step of
    // the steps openSteps gave: "steps.shareLogFolder", "steps.setDriverLogLevel", "steps.installWheelDriver",
    // "steps.putHideFilter", "steps.takeHideFilterOff", "steps.createVirtualWheel <instance prefix>[ +<accessory>]",
    // "steps.removeVirtualWheel", "steps.hideRig", "steps.showRig" (ffbSender is not recorded: it is asked per new
    // sender).
    [[nodiscard]] std::vector<std::string> calls() const;
    [[nodiscard]] bool asked(const std::string& call) const;
    // Every state published on a fixed port (the TrueForce interface, an accessory), in order.
    [[nodiscard]] std::vector<StatePacket> publishedOn(std::uint16_t port) const;

    std::unique_ptr<PrivilegedSteps> openSteps(PrivilegedSteps::Problem& problem, std::string& message) override;
    std::vector<HideFilter::Check> checkHide(const std::vector<HideFilter::Target>& targets, bool quiet) override;
    void clearStaleHide() override;
    bool classicFfbDriverInstalled(const VirtualWheel& wheel) override;
    maker_ffb_driver::State makerFfbDriverState(const VirtualWheel& wheel) override;
    std::string trueForceSdkPath() override;
    std::unique_ptr<IStatePublisher> fixedPortPublisher(std::uint16_t port) override;
    SenderVerdict ffbSender(std::uint16_t port) override;
    [[nodiscard]] std::string instanceName() const override;

private:
    class Publisher;
    class Steps;

    void record(std::string call) const;

    std::string instance_;
    mutable std::mutex mutex_;
    mutable std::vector<std::string> calls_;
    std::map<std::uint16_t, std::vector<StatePacket>> published_;
};

}  // namespace wheelbri::service::uitest

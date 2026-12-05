// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// What a session (Session.cpp) asks of the computer besides the rig (startWheelBackend) and its own state and force
// feedback sockets (the config's state_port and ffb_port): the Administrator steps, the hide filter's state, the makers'
// drivers, the fixed ports the drivers read, who may send force feedback, the one-session lock. The real one does it;
// the UI tests' stand-in records it, so the real session runs in a test without touching the PC (emulator plan 40).

#include "HideFilter.hpp"
#include "PrivilegedSteps.hpp"

#include "wheelbri/HidWheelDevice.hpp"
#include "wheelbri/MakerFfbDriver.hpp"
#include "wheelbri/SenderGate.hpp"
#include "wheelbri/UdpLoopback.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace wheelbri::service {

class SessionSystem {
public:
    virtual ~SessionSystem() = default;

    // PrivilegedSteps::open: the virtual wheel and hiding the rig (Mode Virtual; Mode Shim to take a leftover hide
    // filter off). Null with `problem` and `message` set when neither Administrator nor the helper is there.
    [[nodiscard]] virtual std::unique_ptr<PrivilegedSteps> openSteps(PrivilegedSteps::Problem& problem,
                                                                     std::string& message) = 0;
    // HideFilter::check.
    [[nodiscard]] virtual std::vector<HideFilter::Check> checkHide(const std::vector<HideFilter::Target>& targets,
                                                                   bool quiet) = 0;
    // HideFilter::clearStale (only called when elevated).
    virtual void clearStaleHide() = 0;
    // VirtualWheelDevice.hpp's: which force feedback driver Windows has for the target's virtual wheel.
    [[nodiscard]] virtual bool classicFfbDriverInstalled(const VirtualWheel& wheel) = 0;
    [[nodiscard]] virtual maker_ffb_driver::State makerFfbDriverState(const VirtualWheel& wheel) = 0;
    [[nodiscard]] virtual std::string trueForceSdkPath() = 0;
    // The state to a port the drivers read at a fixed number (the TrueForce interface, kTrueForceStatePort; each of a
    // target's accessories, VirtualAccessory::statePort). Null: cannot publish there.
    [[nodiscard]] virtual std::unique_ptr<IStatePublisher> fixedPortPublisher(std::uint16_t port) = 0;
    // Who sends the game's force feedback from `port` (SenderGate's lookup).
    [[nodiscard]] virtual SenderVerdict ffbSender(std::uint16_t port) = 0;
    // The name of the lock that keeps one session at a time on this computer (platform::SingleInstance).
    [[nodiscard]] virtual std::string instanceName() const = 0;
};

// The computer itself: each call is the one the session made before this seam.
[[nodiscard]] SessionSystem& realSessionSystem();

}  // namespace wheelbri::service

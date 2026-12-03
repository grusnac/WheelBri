// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The state to its reader and, with [emulator] trueforce on, to the virtual G923's TrueForce interface too
// (TrueForce.hpp), with the wheel's rotation: the interface reports the wheel's angle over it, and the driver's HID++
// reports it as the wheel's rotation (ACC divides its steering by that).
// The rotation follows the session's (setRotation): the mapping's, or a running game's own, changed live too.
// runLoop (Session.cpp) publishes through it; PushLoopRig (tests/emulators) too, so tests see the rotation games get.

#include "wheelbri/StatePacket.hpp"
#include "wheelbri/UdpLoopback.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace wheelbri::service {

class TeePublisher final : public IStatePublisher {
public:
    // `others`: where the same packet goes too (the G923's TrueForce interface, the TMX's accessories' devices); their
    // failures do not count. Fixed at the start, so publishing never allocates.
    TeePublisher(IStatePublisher& first, std::vector<IStatePublisher*> others, const float rotationDeg)
        : first_(first), others_(std::move(others)), rotationDeg_(toWire(rotationDeg)) {}
    bool publish(const StatePacket& packet) override {
        StatePacket withRotation = packet;
        withRotation.rotationDeg = rotationDeg_.load(std::memory_order_relaxed);
        for (IStatePublisher* other : others_) (void)other->publish(withRotation);
        return first_.publish(withRotation);
    }
    // From the window's thread; the next packet carries it. Whether it changed.
    bool setRotation(const float rotationDeg) {
        return rotationDeg_.exchange(toWire(rotationDeg), std::memory_order_relaxed) != toWire(rotationDeg);
    }

private:
    static std::uint16_t toWire(const float rotationDeg) {
        return static_cast<std::uint16_t>(std::clamp(std::lround(rotationDeg), 0L, 65535L));
    }

    IStatePublisher& first_;
    std::vector<IStatePublisher*> others_;
    std::atomic<std::uint16_t> rotationDeg_;
};

}  // namespace wheelbri::service

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "wheelbri/HidWheelDevice.hpp"
#include "wheelbri/LogLevel.hpp"

#include <linux/uhid.h>

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace wheelbri::uhid {

// A target's accessory (VirtualAccessory: the TMX's TH8A shifter, its TSS Handbrake) as a uhid device of its own next
// to the virtual wheel, as on a real PC: its ids, product name and descriptor (accessoryReportDescriptor, the same as
// on Windows). It reports what the wheel's StatePacket says of it (packAccessoryInput); wheelbri-uhid feeds it the
// wheel's own packets, so it needs no port of its own here. No output or feature reports: a request for one is
// answered with an error. On the virtual bus, as the TMX: no kernel driver for Thrustmaster's USB ids looks at it,
// hid-generic takes it.
//
// No file descriptors here (as UhidWheel): `write` sends one uhid_event to the kernel.
class UhidAccessory {
public:
    using Write = std::function<bool(const uhid_event&)>;
    using Log = std::function<void(LogLevel, const std::string&)>;

    // `accessory`: static (virtualAccessories()), so it outlives this.
    UhidAccessory(Write write, Log log, const VirtualAccessory& accessory);

    [[nodiscard]] const VirtualAccessory& accessory() const { return accessory_; }
    // "TH8A", "TSS": for the log.
    [[nodiscard]] std::string label() const { return std::string(accessory_.name); }

    // UHID_CREATE2 and the neutral report. False if the kernel refused it.
    bool create();
    void destroy();
    // Its input report for `report`, written when it changed. Whether it was written.
    bool submit(const TargetReport& report);
    // One event read from its /dev/uhid.
    void handle(const uhid_event& event);

    [[nodiscard]] int openCount() const { return openCount_; }

private:
    Write write_;
    Log log_;
    const VirtualAccessory& accessory_;
    int openCount_ = 0;
    bool haveLast_ = false;
    bool unsupportedLogged_ = false;
    std::array<std::uint8_t, kAccessoryInputReportSize> last_{};
};

}  // namespace wheelbri::uhid

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// wheelbri-uhid's decisions besides the uhid protocol (UhidWheel), without file descriptors or clocks so
// UhidLoopTest covers them: the command line, and what goes to the virtual wheel when (InputFeed).

#include "UhidWheel.hpp"

#include "wheelbri/DeviceProfile.hpp"
#include "wheelbri/StatePacket.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace wheelbri::uhid {

struct Options {
    std::uint16_t statePort = 41329;
    std::uint16_t ffbPort = 41330;
    std::string stopFile;
    std::string device = "/dev/uhid";
    int parentPid = 0;   // --parent: stop once this process is no longer our parent (0: never)
    std::string target = "g920";   // --target: which wheel (VirtualWheel: g25, g27, g920, g923, tm_rgt, tm_tmx)
    // --accessories TH8A,TSS: the target's accessories (VirtualAccessory) to present next to it, each a uhid device of
    // its own fed from the wheel's state; their names as virtualAccessoriesOf gives them. Empty: none.
    std::vector<std::string> accessories;
};

struct ParsedOptions {
    std::optional<Options> options;   // nullopt: do not start (help asked for, or `error`)
    std::string error;                // empty with --help
};

// The arguments after the program's name. A port is 1..65535 in digits only (atoi took "abc" as port 0), the two
// ports differ (the device would hear its own force feedback), every option has its value, --target is a wheel
// WheelBri emulates, --accessories names only accessories of that target (any case, each once).
[[nodiscard]] ParsedOptions parseOptions(const std::vector<std::string>& args);

inline constexpr const char* kUsage =
    "usage: wheelbri-uhid [--state-port 41329] [--ffb-port 41330] [--stop-file PATH] [--device /dev/uhid]\n"
    "                     [--parent PID] [--target g25|g27|g920|g923|tm_rgt|tm_tmx] [--accessories TH8A,TSS]\n"
    "  A virtual Logitech G25, G27, G920, G923 or Thrustmaster RGT, TMX (uhid) fed by wheelbri-service; stops on\n"
    "  Ctrl+C, SIGTERM, when --stop-file appears or when process PID (--parent, the app that started it) is gone.\n"
    "  Proton games: PROTON_ENABLE_HIDRAW=0x046D/0xC262 (G920), 0x046D/0xC299 (G25), 0x046D/0xC29B (G27) or\n"
    "  0x046D/0xC26E (G923), 0x044F/0xB653 (RGT) or 0x044F/0xB67F (TMX) in the launch options.\n"
    "  --accessories: the TMX's TH8A shifter (0x044F/0xB660) and TSS Handbrake (0x044F/0xB695) next to it, fed\n"
    "  from the wheel's state; add their ids to PROTON_ENABLE_HIDRAW too.";

// The wheel's state into the device: each new state (sent when it changed, or as a keep-alive), an input report at
// least every kKeepAliveMs, and after kStaleMs without a state the centred wheel and released pedals until states
// come again (the shim's rule).
class InputFeed {
public:
    static constexpr std::int64_t kStaleMs = 1500;
    static constexpr std::int64_t kKeepAliveMs = 100;

    enum class Change { None, Receiving, Stale };

    explicit InputFeed(std::int64_t nowMs) : lastState_(nowMs - kStaleMs) {}

    // One pass of the loop: `packet` is the newest state read since the last pass, if any. Says when states start
    // coming and when they stopped (for the log).
    Change update(const std::optional<StatePacket>& packet, std::int64_t nowMs, UhidWheel& device);

    // Milliseconds until update() has something to send without a new state (keep-alive, going neutral); >= 0.
    [[nodiscard]] std::int64_t msUntilDue(std::int64_t nowMs) const;

    [[nodiscard]] bool receiving() const { return receiving_; }
    [[nodiscard]] const TargetReport& current() const { return current_; }

private:
    bool receiving_ = false;
    bool neutralSent_ = true;   // create() sends the neutral report
    std::int64_t lastState_;
    std::int64_t lastInput_ = 0;
    TargetReport current_ = neutralReport();
};

}  // namespace wheelbri::uhid

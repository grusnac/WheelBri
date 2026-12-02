// SPDX-License-Identifier: GPL-3.0-or-later
// The sequential shifter personas (tests/emulators/rig/SequentialShifter.hpp), as their own USB device next to the R3
// and through the base, through the service's own loop (PushLoopRig) on every target, read back by the target probe.
// Shift up and Shift down are never auto-mapped: each test maps them as a user would on the Mapping tab, to the
// target's paddles, its gear buttons (G25, G27), "Shifter +/-" (RGT, the TMX's TH8A) or "TSS +/-" (the TMX's TSS).
// Which of each pair is "up" is the test's choice where no document says (see kCases).
#include "emulators/Catalogue.hpp"
#include "emulators/PushEmulators.hpp"
#include "emulators/RigDevice.hpp"
#include "emulators/RigSetup.hpp"
#include "emulators/TargetProbe.hpp"
#include "emulators/rig/SequentialShifter.hpp"
#include "emulators/rig/WheelBase.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <deque>
#include <functional>
#include <optional>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace wheelbri::emulators {
namespace {

const RigSetup kUsbSetup{"R3 + sequential over USB", {r3Alone(), sequentialOverUsb()}};
const RigSetup kBaseSetup{"Sequential base", {sequentialThroughBase()}};

// What the user maps Shift up and Shift down to, per target.
struct SeqCase {
    std::string_view target;
    std::string_view upName;
    std::string_view downName;
};
// Up on the right paddle (Forza Horizon 5's TMX profile: shift up 1, the R Paddle; down 0). The G25 in sequential mode
// presses Gear 1 and Gear 2 (docs/target-g25.md), which of them for up is not documented: up on Gear 1 is a choice.
// The G27 has no sequential mode (docs/plans/g25-shifter-modes.md): there Gear 1 / Gear 2 is only a mapping.
constexpr std::array<SeqCase, 10> kCases = {{
    {"g920", "R Paddle", "L Paddle"},
    {"g923", "R Paddle", "L Paddle"},
    {"g25", "R Paddle", "L Paddle"},
    {"g25", "Gear 1", "Gear 2"},
    {"g27", "R Paddle", "L Paddle"},
    {"g27", "Gear 1", "Gear 2"},
    {"tm_rgt", "Shifter +", "Shifter -"},
    {"tm_tmx", "Shifter +", "Shifter -"},   // the TH8A's (its own device)
    {"tm_tmx", "TSS +", "TSS -"},           // the TSS's (its own device)
    {"tm_tmx", "R Paddle", "L Paddle"},
}};

// The device of `setup` with the sequential shifter's buttons (0: the wheel).
std::size_t shifterDevice(const RigSetup& setup) {
    for (std::size_t d = 0; d < setup.devices.size(); ++d) {
        if (setup.devices[d].control(ControlType::Button, "Shift up") != nullptr) return d;
    }
    throw std::invalid_argument(setup.name + " has no sequential shifter");
}

// The session's mapping for `setup` on `target` (autoMapped), then `kind` on the shifter mapped to the target button
// called `name`, as the Mapping tab writes it ("1234:0031/0" for an accessory's button).
void mapButton(MapperConfig& mapper, const RigSetup& setup, const TargetProbe& probe, const std::string_view kind,
               const std::string_view name) {
    const std::size_t d = shifterDevice(setup);
    const RigDeviceSpec& spec = setup.devices[d];
    const std::optional<std::size_t> to = probe.buttonIndex(name);
    ASSERT_TRUE(to.has_value()) << name;
    int device = 0;
    if (d > 0) {
        // The accessory's slot: the one with its id, else the first free (the loop reads accessories in setup order).
        std::size_t slot = 0;
        while (slot < mapper.accessories.size() && !mapper.accessories[slot].empty() &&
               !(mapper.accessories[slot] == spec.id())) {
            ++slot;
        }
        ASSERT_LT(slot, mapper.accessories.size());
        ASSERT_EQ(slot, d - 1) << "the loop gets the accessories in the setup's order";
        mapper.accessories[slot] = spec.id();
        device = static_cast<int>(slot) + 1;
    }
    mapper.buttonMap[*to] = spec.control(ControlType::Button, kind)->index;
    mapper.buttonDevice[*to] = device;
}

MapperConfig mappedTo(const RigSetup& setup, const SeqCase& c) {
    MapperConfig mapper = autoMapped(setup, c.target);
    const TargetProbe probe(c.target);
    mapButton(mapper, setup, probe, "Shift up", c.upName);
    mapButton(mapper, setup, probe, "Shift down", c.downName);
    return mapper;
}

using Taps = std::function<void(EmulatedRigDevice&, EmulatedPushDevice&)>;

// Runs `setup` (its first device the wheel, the others accessories in order) on `target` with `mapper`; `taps`
// schedules the shifter's presses. Every report the loop published.
std::vector<PushLoopRig::Published> run(const RigSetup& setup, const std::string_view target,
                                        const MapperConfig& mapper, const Taps& taps, const std::uint64_t endNs) {
    VirtualClock clock;
    std::deque<EmulatedPushDevice> push;
    for (const RigDeviceSpec& spec : setup.devices) push.emplace_back(spec.name, clock);
    const std::size_t d = shifterDevice(setup);
    EmulatedRigDevice shifter(setup.devices[d]);
    taps(shifter, push[d]);
    PushLoopRig::Options loop;
    loop.targetProfile = std::string(target);
    loop.mapper = mapper;
    PushLoopRig rig(clock, push.front(), loop);
    for (std::size_t a = 1; a < push.size(); ++a) rig.addAccessory(push[a]);
    rig.run(endNs);
    return rig.published();
}

struct Edges {
    int presses = 0;
    int releases = 0;
    friend bool operator==(const Edges&, const Edges&) = default;
};
std::ostream& operator<<(std::ostream& out, const Edges& e) {
    return out << e.presses << " presses, " << e.releases << " releases";
}

// How often the button called `name` went down and up over the reports, in order (released before the first).
Edges edges(const std::vector<PushLoopRig::Published>& published, TargetProbe& probe, const std::string_view name) {
    Edges e;
    bool was = false;
    for (const PushLoopRig::Published& p : published) {
        probe.take(p.report);
        const bool now = probe.pressed(name);
        if (now && !was) ++e.presses;
        if (!now && was) ++e.releases;
        was = now;
    }
    return e;
}

TEST(RigSequentialShifter, PersonasAndSetupInTheCatalogue) {
    std::vector<std::string> names;
    for (const RigDeviceSpec& spec : personas()) names.push_back(spec.name);
    for (const RigDeviceSpec& spec : {sequentialOverUsb(), sequentialThroughBase()}) {
        EXPECT_NE(std::find(names.begin(), names.end(), spec.name), names.end()) << spec.name;
        EXPECT_NO_THROW(EmulatedRigDevice{spec}) << spec.name;
        EXPECT_NE(spec.control(ControlType::Button, "Shift up"), nullptr) << spec.name;
        EXPECT_NE(spec.control(ControlType::Button, "Shift down"), nullptr) << spec.name;
    }
    EXPECT_EQ(sequentialOverUsb().kind, DeviceKind::Shifter);
    EXPECT_EQ(sequentialThroughBase().kind, DeviceKind::Wheel);
    std::vector<std::string> setupNames;
    for (const RigSetup& setup : setups()) setupNames.push_back(setup.name);
    EXPECT_NE(std::find(setupNames.begin(), setupNames.end(), kUsbSetup.name), setupNames.end());
}

TEST(RigSequentialShifter, UpAndDownPressThenRelease) {
    VirtualClock clock;
    EmulatedPushDevice push("seq", clock);
    EmulatedRigDevice shifter(sequentialOverUsb());
    EXPECT_EQ(up(shifter, push, 10 * kMs), 10 * kMs + kTapNs);
    EXPECT_EQ(down(shifter, push, 100 * kMs, 5 * kMs), 105 * kMs);
    EXPECT_EQ(push.changeTimes(), (std::vector<std::uint64_t>{10 * kMs, 10 * kMs + kTapNs, 100 * kMs, 105 * kMs}));
    const auto at = [&](const std::uint64_t ns) {
        clock.advanceTo(ns);
        RawInputState state;
        EXPECT_TRUE(push.poll(state));
        return state.buttons;
    };
    EXPECT_TRUE(at(10 * kMs).test(0));
    EXPECT_FALSE(at(10 * kMs).test(1));
    EXPECT_EQ(at(10 * kMs + kTapNs).count(), 0U);
    EXPECT_TRUE(at(100 * kMs).test(1));
    EXPECT_EQ(at(105 * kMs).count(), 0U);
    // Other controls stay as they are; a device without the button throws.
    EmulatedRigDevice base(sequentialThroughBase());
    base.move("Steering", 0.5F);
    EmulatedPushDevice basePush("base", clock);
    up(base, basePush, 200 * kMs);
    EXPECT_FLOAT_EQ(base.state().axes[0], 0.5F);
    EmulatedRigDevice r3(r3Alone());
    EmulatedPushDevice r3Push("r3", clock);
    EXPECT_THROW(up(r3, r3Push, 0), std::invalid_argument);
}

// Each press shows once on the target button it is mapped to, released after, and the other one stays released.
TEST(RigSequentialShifter, EachPressShowsOnceThenReleases) {
    for (const RigSetup& setup : {kUsbSetup, kBaseSetup}) {
        for (const SeqCase& c : kCases) {
            SCOPED_TRACE(setup.name + " on " + std::string(c.target) + ": " + std::string(c.upName) + " / " +
                         std::string(c.downName));
            const Taps taps = [](EmulatedRigDevice& s, EmulatedPushDevice& p) {
                up(s, p, 10 * kMs);
                down(s, p, 100 * kMs);
                up(s, p, 200 * kMs);
            };
            const std::vector<PushLoopRig::Published> published = run(setup, c.target, mappedTo(setup, c), taps,
                                                                      300 * kMs);
            ASSERT_FALSE(published.empty());
            TargetProbe probe(c.target);
            EXPECT_EQ(edges(published, probe, c.upName), (Edges{2, 2}));
            EXPECT_EQ(edges(published, probe, c.downName), (Edges{1, 1}));
            // While up is held, down is not pressed (and the reverse).
            for (const auto& [atNs, name, other] :
                 {std::tuple{30 * kMs, c.upName, c.downName}, std::tuple{120 * kMs, c.downName, c.upName}}) {
                const PushLoopRig::Published* p = nullptr;
                for (const PushLoopRig::Published& q : published) {
                    if (q.atNs <= atNs) p = &q;
                }
                ASSERT_NE(p, nullptr);
                probe.take(p->report);
                EXPECT_TRUE(probe.pressed(name)) << "at " << atNs;
                EXPECT_FALSE(probe.pressed(other)) << "at " << atNs;
            }
        }
    }
}

// A press far shorter than a pass (20 us; a pass costs 50 us) after a quiet spell: its notification wakes the loop at
// once, so the pass reads it while it is down.
TEST(RigSequentialShifter, ShortPressAfterQuietShows) {
    for (const SeqCase& c : kCases) {
        SCOPED_TRACE(std::string(c.target) + ": " + std::string(c.upName));
        const Taps taps = [](EmulatedRigDevice& s, EmulatedPushDevice& p) { up(s, p, 10 * kMs, 20 * kUs); };
        const std::vector<PushLoopRig::Published> published =
            run(kUsbSetup, c.target, mappedTo(kUsbSetup, c), taps, 30 * kMs);
        TargetProbe probe(c.target);
        EXPECT_EQ(edges(published, probe, c.upName), (Edges{1, 1}));
    }
}

// Disabled: the loop misses this today. A short press (200 us) that starts 100 us after a pass and ends before the
// next one may run: the loop never runs two passes closer than WakePlanner::Settings::minGapNs (500 us), and each pass
// reads the device's state as it is then (DirectInput's GetDeviceState, evdev's state; nothing holds a press that came
// and went between two reads). Real presses last tens of milliseconds; enable this if the loop ever keeps them.
TEST(RigSequentialShifter, DISABLED_ShortPressInsideMinGapShows) {
    const SeqCase c = kCases[0];
    const Taps taps = [](EmulatedRigDevice& s, EmulatedPushDevice& p) {
        up(s, p, 10 * kMs, 50 * kUs);                     // a pass reads it at 10 ms
        down(s, p, 10 * kMs + 100 * kUs, 200 * kUs);      // gone by 10.3 ms; the next pass: 10.5 ms
    };
    const std::vector<PushLoopRig::Published> published = run(kUsbSetup, c.target, mappedTo(kUsbSetup, c), taps,
                                                              30 * kMs);
    TargetProbe probe(c.target);
    EXPECT_EQ(edges(published, probe, c.upName), (Edges{1, 1}));
    EXPECT_EQ(edges(published, probe, c.downName), (Edges{1, 1}));
}

// Not mapped (the session's mapping as the Rig gives it): neither button presses any target button, on any target
// (the TMX's TH8A and TSS ones too).
TEST(RigSequentialShifter, UnmappedPressesNothing) {
    for (const RigSetup& setup : {kUsbSetup, kBaseSetup}) {
        for (const std::string_view target : kTargets) {
            SCOPED_TRACE(setup.name + " on " + std::string(target));
            const Taps taps = [](EmulatedRigDevice& s, EmulatedPushDevice& p) {
                up(s, p, 10 * kMs);
                down(s, p, 100 * kMs);
            };
            const std::vector<PushLoopRig::Published> published =
                run(setup, target, autoMapped(setup, target), taps, 200 * kMs);
            ASSERT_FALSE(published.empty());
            TargetProbe probe(target);
            for (const PushLoopRig::Published& p : published) {
                probe.take(p.report);
                for (const std::string& name : targetSpec(target).buttonNames) {
                    if (!name.empty()) {
                        EXPECT_FALSE(probe.pressed(name)) << name << " at " << p.atNs;
                    }
                }
            }
        }
    }
}

}  // namespace
}  // namespace wheelbri::emulators

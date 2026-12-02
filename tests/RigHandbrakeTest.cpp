// SPDX-License-Identifier: GPL-3.0-or-later
// The handbrake personas (tests/emulators/rig/Handbrake.hpp) and the handbrake through the base (r3ThroughBase), through
// the service's own loop (PushLoopRig) on every target, read back by the target probe. Only the TMX has a handbrake
// axis (its TSS, hasHandbrake): the Rig's Handbrake axis auto-maps there, reaches TargetReport::handbrake and the
// TSS's own report, and the TSS is presented only while mapped (mappedAccessories). On the other targets it maps
// only where the user puts it (a target button's secondary source, ButtonSource::axis). A button Handbrake never
// auto-maps (not an isAutoKind), the TMX included; mapped to a target button it shows as that button. The TSS's
// sequential mode buttons: plan 27.
#include "emulators/Catalogue.hpp"
#include "emulators/PushEmulators.hpp"
#include "emulators/RigDevice.hpp"
#include "emulators/RigSetup.hpp"
#include "emulators/TargetProbe.hpp"
#include "emulators/rig/Handbrake.hpp"
#include "emulators/rig/WheelBase.hpp"

#include "wheelbri/AutoMap.hpp"
#include "wheelbri/DeviceProfile.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <deque>
#include <stdexcept>
#include <string>
#include <vector>

namespace wheelbri::emulators {
namespace {

const RigSetup kHbpSetup{"R3 + HBP over USB", {r3Alone(), hbpOverUsb()}};
const RigSetup kBaseSetup{"R3 through the base", {r3ThroughBase()}};
const RigSetup kButtonSetup{"R3 + handbrake button", {r3Alone(), handbrakeButton()}};
const RigSetup kNoHandbrake{"R3", {r3Alone()}};

// The device of `setup` with the Handbrake (an axis or a button; 0: the wheel).
std::size_t handbrakeDevice(const RigSetup& setup) {
    for (std::size_t d = 0; d < setup.devices.size(); ++d) {
        const RigDeviceSpec& spec = setup.devices[d];
        if (spec.control(ControlType::Axis, "Handbrake") != nullptr ||
            spec.control(ControlType::Button, "Handbrake") != nullptr) {
            return d;
        }
    }
    throw std::invalid_argument(setup.name + " has no handbrake");
}

// Runs `setup` (its first device the wheel, the others accessories in order) on `target` with `mapper`; the handbrake
// is pulled to each amount at (i + 1) * 10 ms. The report the game had 5 ms after each pull.
std::vector<TargetReport> runPulls(const RigSetup& setup, const std::string_view target, const MapperConfig& mapper,
                                   const std::vector<float>& amounts) {
    VirtualClock clock;
    std::deque<EmulatedPushDevice> push;
    for (const RigDeviceSpec& spec : setup.devices) push.emplace_back(spec.name, clock);
    const std::size_t d = handbrakeDevice(setup);
    EmulatedRigDevice handbrake(setup.devices[d]);
    for (std::size_t i = 0; i < amounts.size(); ++i) {
        pull(handbrake, amounts[i]);
        handbrake.toPushDevice(push[d], (i + 1) * 10 * kMs);
    }
    PushLoopRig::Options loop;
    loop.targetProfile = std::string(target);
    loop.mapper = mapper;
    PushLoopRig rig(clock, push.front(), loop);
    for (std::size_t a = 1; a < push.size(); ++a) rig.addAccessory(push[a]);
    rig.run((amounts.size() + 1) * 10 * kMs);
    std::vector<TargetReport> reports;
    for (std::size_t i = 0; i < amounts.size(); ++i) {
        const std::uint64_t at = (i + 1) * 10 * kMs + 5 * kMs;
        const PushLoopRig::Published* last = nullptr;
        for (const PushLoopRig::Published& p : rig.published()) {
            if (p.atNs <= at) last = &p;
        }
        EXPECT_NE(last, nullptr) << "pull " << i;
        reports.push_back(last != nullptr ? last->report : neutralReport());
    }
    return reports;
}

// The device number the mapping reads the handbrake's device as (0: the wheel), giving an accessory its slot as the
// Mapping tab does (the loop gets the accessories in the setup's order).
int deviceOf(MapperConfig& mapper, const RigSetup& setup) {
    const std::size_t d = handbrakeDevice(setup);
    if (d == 0) return 0;
    const DeviceId id = setup.devices[d].id();
    std::size_t slot = 0;
    while (slot < mapper.accessories.size() && !mapper.accessories[slot].empty() && !(mapper.accessories[slot] == id)) {
        ++slot;
    }
    EXPECT_EQ(slot, d - 1) << "the loop gets the accessories in the setup's order";
    mapper.accessories[slot] = id;
    return static_cast<int>(slot) + 1;
}

// The handbrake axis as the first secondary source of the target button called `name` (the Mapping tab's "or" on a
// target without a handbrake axis): pressed from half its travel.
void mapAxisAsButton(MapperConfig& mapper, const RigSetup& setup, const TargetProbe& probe,
                     const std::string_view name) {
    const std::optional<std::size_t> to = probe.buttonIndex(name);
    ASSERT_TRUE(to.has_value()) << name;
    const RigControlSpec* const axis = setup.devices[handbrakeDevice(setup)].control(ControlType::Axis, "Handbrake");
    ASSERT_NE(axis, nullptr);
    ButtonSource& source = mapper.buttonSecondary[*to][0];
    source.device = deviceOf(mapper, setup);
    source.index = axis->index;
    source.axis = true;
    source.invert = axis->rest > 0.0F;
}

// The button Handbrake as the main source of the target button called `name`.
void mapButton(MapperConfig& mapper, const RigSetup& setup, const TargetProbe& probe, const std::string_view name) {
    const std::optional<std::size_t> to = probe.buttonIndex(name);
    ASSERT_TRUE(to.has_value()) << name;
    const RigControlSpec* const button =
        setup.devices[handbrakeDevice(setup)].control(ControlType::Button, "Handbrake");
    ASSERT_NE(button, nullptr);
    mapper.buttonMap[*to] = button->index;
    mapper.buttonDevice[*to] = deviceOf(mapper, setup);
}

[[nodiscard]] bool hasTss(const TargetProbe& probe, const MapperConfig& mapper) {
    const std::vector<Accessory> mapped = mappedAccessories(probe.profile(), mapper);
    return std::any_of(mapped.begin(), mapped.end(), [](const Accessory& a) { return a.handbrake; });
}

constexpr std::size_t kTssY = 4;   // packAccessoryInput: report ID, two button bytes, X, Y

TEST(RigHandbrake, PersonasAndSetupsInTheCatalogue) {
    std::vector<std::string> names;
    for (const RigDeviceSpec& spec : personas()) names.push_back(spec.name);
    for (const RigDeviceSpec& spec : {hbpOverUsb(), handbrakeButton()}) {
        EXPECT_NE(std::find(names.begin(), names.end(), spec.name), names.end()) << spec.name;
        EXPECT_EQ(spec.kind, DeviceKind::Handbrake) << spec.name;
        EXPECT_NO_THROW(EmulatedRigDevice{spec}) << spec.name;
    }
    std::vector<std::string> setupNames;
    for (const RigSetup& setup : setups()) setupNames.push_back(setup.name);
    for (const RigSetup& setup : {kHbpSetup, kButtonSetup}) {
        EXPECT_NE(std::find(setupNames.begin(), setupNames.end(), setup.name), setupNames.end()) << setup.name;
    }
    // The user's HBP (the service log and --print, 2026-12-01).
    const RigDeviceSpec hbp = hbpOverUsb();
    EXPECT_EQ(hbp.id(), (DeviceId{0x346e, 0x001f}));
    EXPECT_EQ(hbp.axes, 4);
    EXPECT_EQ(hbp.buttons, 128);
    EXPECT_FALSE(hbp.hat);
    EXPECT_EQ(hbp.control(ControlType::Axis, "Handbrake")->index, 2);
    EXPECT_EQ(hbp.control(ControlType::Axis, "Handbrake")->rest, -1.0F);
    EXPECT_EQ(hbp.control(ControlType::Button, "Handbrake"), nullptr);
    // Through the base: the R3's axis 7 (plan 10).
    EXPECT_EQ(r3ThroughBase().control(ControlType::Axis, "Handbrake")->index, 7);
}

TEST(RigHandbrake, PullFromWhereItRests) {
    EmulatedRigDevice hbp(hbpOverUsb());
    pull(hbp, 0.0F);
    EXPECT_FLOAT_EQ(hbp.state().axes[2], -1.0F);
    pull(hbp, 0.5F);
    EXPECT_FLOAT_EQ(hbp.state().axes[2], 0.0F);
    pull(hbp, 1.0F);
    EXPECT_FLOAT_EQ(hbp.state().axes[2], 1.0F);
    EXPECT_THROW(pull(hbp, 1.5F), std::invalid_argument);
    EXPECT_THROW(pull(hbp, -0.1F), std::invalid_argument);

    EmulatedRigDevice button(handbrakeButton());
    pull(button, 1.0F);
    EXPECT_TRUE(button.state().buttons.test(0));
    pull(button, 0.0F);
    EXPECT_FALSE(button.state().buttons.test(0));
    EXPECT_THROW(pull(button, 0.5F), std::invalid_argument);

    // The base's other controls stay as they are.
    EmulatedRigDevice base(r3ThroughBase());
    base.press("A");
    pull(base, 1.0F);
    EXPECT_EQ(base.state().buttons.count(), 1);
    EmulatedRigDevice none(r3Alone());
    EXPECT_THROW(pull(none, 1.0F), std::invalid_argument);
}

// The TMX: the Handbrake axis auto-maps (over USB and through the base), and 0 / 0.5 / 1 of its travel reaches
// TargetReport::handbrake and the TSS's Y (255 released, at the top: packAccessoryInput).
TEST(RigHandbrake, TmxPullReachesTheTss) {
    for (const RigSetup& setup : {kHbpSetup, kBaseSetup}) {
        SCOPED_TRACE(setup.name);
        const MapperConfig mapper = autoMapped(setup, "tm_tmx");
        const std::size_t d = handbrakeDevice(setup);
        EXPECT_EQ(mapper.handbrake.sourceAxis, setup.devices[d].control(ControlType::Axis, "Handbrake")->index);
        EXPECT_EQ(mapper.handbrake.sourceDevice, static_cast<int>(d));
        TargetProbe probe("tm_tmx");
        EXPECT_TRUE(hasTss(probe, mapper));
        const std::vector<float> amounts = {0.0F, 0.5F, 1.0F, 0.0F};
        const std::vector<TargetReport> reports = runPulls(setup, "tm_tmx", mapper, amounts);
        const int expectedY[] = {255, 127, 0, 255};
        for (std::size_t i = 0; i < amounts.size(); ++i) {
            SCOPED_TRACE(amounts[i]);
            probe.take(reports[i]);
            EXPECT_NEAR(probe.axis(ProbeAxis::Handbrake), amounts[i], 0.01F);
            EXPECT_NEAR(probe.accessoryHid("TSS")[kTssY], expectedY[i], 1);
        }
    }
}

// The TSS is presented only while something is mapped to it: not for a rig without a handbrake, not when the
// handbrake axis is unmapped, not for a button Handbrake.
TEST(RigHandbrake, TssOnlyWhenMapped) {
    const TargetProbe probe("tm_tmx");
    EXPECT_FALSE(hasTss(probe, autoMapped(kNoHandbrake, "tm_tmx")));
    EXPECT_FALSE(hasTss(probe, autoMapped(kButtonSetup, "tm_tmx")));
    MapperConfig unmapped = autoMapped(kHbpSetup, "tm_tmx");
    ASSERT_TRUE(hasTss(probe, unmapped));
    unmapped.handbrake.sourceAxis = kUnmapped;
    EXPECT_FALSE(hasTss(probe, unmapped));
}

// G920, G923, G25, G27, RGT: no handbrake axis, so nothing maps itself and pulling changes nothing the game gets; mapped
// by the test to a target button (a secondary source from half the travel), it shows as that button.
TEST(RigHandbrake, OtherTargetsOnlyWhereMapped) {
    for (const RigSetup& setup : {kHbpSetup, kBaseSetup}) {
        for (const std::string_view target : kTargets) {
            if (target == "tm_tmx") continue;
            SCOPED_TRACE(setup.name + " on " + std::string(target));
            TargetProbe probe(target);
            EXPECT_FALSE(hasHandbrake(probe.profile()));
            MapperConfig mapper = autoMapped(setup, target);
            EXPECT_LT(mapper.handbrake.sourceAxis, 0);
            const std::vector<TargetReport> before = runPulls(setup, target, mapper, {0.0F, 1.0F});
            EXPECT_EQ(before[0].buttons, before[1].buttons);
            EXPECT_EQ(before[0].handbrake, before[1].handbrake);

            const std::string name(probe.coreName(CoreButton::X));
            ASSERT_FALSE(name.empty());
            mapAxisAsButton(mapper, setup, probe, name);
            const std::vector<float> amounts = {0.0F, 0.4F, 0.6F, 1.0F, 0.0F};
            const bool expected[] = {false, false, true, true, false};
            const std::vector<TargetReport> reports = runPulls(setup, target, mapper, amounts);
            for (std::size_t i = 0; i < amounts.size(); ++i) {
                probe.take(reports[i]);
                EXPECT_EQ(probe.pressed(name), expected[i]) << name << " at " << amounts[i];
            }
        }
    }
}

// A button Handbrake: never auto-mapped on any target (the mapping is the R3's alone); mapped to a target button it
// shows as that button. On the TMX it is not the TSS's lever (an axis only): the handbrake axis stays released.
TEST(RigHandbrake, ButtonShowsAsTheMappedButton) {
    for (const std::string_view target : kTargets) {
        SCOPED_TRACE(std::string(target));
        MapperConfig mapper = autoMapped(kButtonSetup, target);
        EXPECT_EQ(mapper, autoMapped(kNoHandbrake, target));
        TargetProbe probe(target);
        const std::string name(probe.coreName(CoreButton::X));
        ASSERT_FALSE(name.empty());
        mapButton(mapper, kButtonSetup, probe, name);
        const std::vector<TargetReport> reports = runPulls(kButtonSetup, target, mapper, {0.0F, 1.0F, 0.0F});
        const bool expected[] = {false, true, false};
        for (std::size_t i = 0; i < reports.size(); ++i) {
            probe.take(reports[i]);
            EXPECT_EQ(probe.pressed(name), expected[i]) << name << " pull " << i;
            EXPECT_EQ(probe.axis(ProbeAxis::Handbrake), 0.0F);
        }
    }
}

}  // namespace
}  // namespace wheelbri::emulators

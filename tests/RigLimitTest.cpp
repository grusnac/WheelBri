// SPDX-License-Identifier: GPL-3.0-or-later
// The rig's size (Rig::kMaxDevices: the wheel and MapperConfig::kMaxAccessories accessories, kMaxInputDevices). Every
// rig persona at once reaches the target through the service's own loop (PushLoopRig); one device past the limit is
// refused where it would come in: the Rig file, a mapping (the Mapping tab's device numbers, the box helper), a
// config line. The Rig tab's refusal: WheelSetupViewTest (RigIsFull); the loop with the largest rig: PushLoopTest.
// Two devices with the same vid:pid are not part of this: a rig holds each id once (RigTest).
#include "emulators/Catalogue.hpp"
#include "emulators/PushEmulators.hpp"
#include "emulators/RigSetup.hpp"
#include "emulators/TargetProbe.hpp"
#include "emulators/rig/ButtonBox.hpp"
#include "emulators/rig/HShifter.hpp"
#include "emulators/rig/Handbrake.hpp"
#include "emulators/rig/Pedals.hpp"
#include "emulators/rig/SequentialShifter.hpp"
#include "emulators/rig/WheelBase.hpp"

#include "wheelbri/EmulatorConfig.hpp"
#include "wheelbri/IniDocument.hpp"
#include "wheelbri/MappingEdit.hpp"
#include "wheelbri/Rig.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace wheelbri::emulators {
namespace {

class TempFolder {
public:
    TempFolder()
        : path_(std::filesystem::temp_directory_path() /
                ("wheelbri-riglimit-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))) {
        std::filesystem::create_directories(path_);
    }
    ~TempFolder() {
        std::error_code ignored;
        std::filesystem::remove_all(path_, ignored);
    }
    TempFolder(const TempFolder&) = delete;
    TempFolder& operator=(const TempFolder&) = delete;
    [[nodiscard]] const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
};

// The R3 and `count` numbered boxes.
RigSetup r3AndBoxes(const std::size_t count) {
    RigSetup setup{"R3 + " + std::to_string(count) + " boxes", {r3Alone()}, true};
    for (std::size_t n = 1; n <= count; ++n) setup.devices.push_back(numberedBox(static_cast<std::uint16_t>(n)));
    return setup;
}

// --- every rig persona at once ---
// In the order the TMX's auto-map gives them slots (pedals, the handbrake, then the gears), so mapRigButton finds
// each device in its place; the boxes and the sequential shifter after them.
const RigSetup kEveryPersona{"Every persona",
                             {r3Alone(), usbPedals(), hbpOverUsb(), hgpOverUsb(), sequentialOverUsb(), buttonBox(),
                              buttonBoxWithHat()}};

TEST(RigLimit, EveryPersonaAtOnceReachesTheTarget) {
    ASSERT_LE(kEveryPersona.devices.size(), Rig::kMaxDevices);
    MapperConfig mapper = autoMapped(kEveryPersona, "tm_tmx");
    mapRigButton(mapper, kEveryPersona, "Shift up", "tm_tmx", "R Paddle");
    TargetProbe probe("tm_tmx");
    // The boxes, mapped by hand as the Mapping tab does, on buttons nothing auto-maps: the box presses Menu, the box
    // with a hat View (each takes the next slot, its place in the setup).
    constexpr std::size_t kMenu = 7;
    constexpr std::size_t kView = 6;
    ASSERT_EQ(probe.profile().buttonName(kMenu), "Menu");
    ASSERT_EQ(probe.profile().buttonName(kView), "View");
    const std::optional<int> box = deviceNumber(mapper, buttonBox().id());
    const std::optional<int> hatBox = deviceNumber(mapper, buttonBoxWithHat().id());
    ASSERT_TRUE(box.has_value() && hatBox.has_value());
    mapper.buttonMap[kMenu] = 9;
    mapper.buttonDevice[kMenu] = *box;
    mapper.buttonMap[kView] = 3;
    mapper.buttonDevice[kView] = *hatBox;
    for (std::size_t d = 1; d < kEveryPersona.devices.size(); ++d) {
        ASSERT_EQ(mapper.accessories[d - 1], kEveryPersona.devices[d].id()) << kEveryPersona.devices[d].name;
    }

    VirtualClock clock;
    std::deque<EmulatedPushDevice> push;
    for (const RigDeviceSpec& spec : kEveryPersona.devices) push.emplace_back(spec.name, clock);
    std::deque<EmulatedRigDevice> devices;
    for (const RigDeviceSpec& spec : kEveryPersona.devices) devices.emplace_back(spec);
    turn(devices[0], 0.5F);
    pedal(devices[1], "Throttle", 1.0F);
    pull(devices[2], 1.0F);
    shiftTo(devices[3], "Gear 3");
    devices[4].press("Shift up");
    devices[5].pressIndex(9);
    devices[6].pressIndex(3);
    for (std::size_t d = 0; d < devices.size(); ++d) devices[d].toPushDevice(push[d], 10 * kMs);
    PushLoopRig::Options loop;
    loop.targetProfile = "tm_tmx";
    loop.mapper = mapper;
    PushLoopRig rig(clock, push.front(), loop);
    for (std::size_t d = 1; d < push.size(); ++d) rig.addAccessory(push[d]);
    rig.run(20 * kMs);
    const PushLoopRig::Published* const p = rig.publishedAt(15 * kMs);
    ASSERT_NE(p, nullptr);
    probe.take(p->report);
    EXPECT_GT(probe.axis(ProbeAxis::Steering), 0.1F);
    EXPECT_NEAR(probe.axis(ProbeAxis::Throttle), 1.0F, 0.01F);
    EXPECT_NEAR(probe.axis(ProbeAxis::Handbrake), 1.0F, 0.01F);
    EXPECT_TRUE(probe.pressed("Gear 3"));
    EXPECT_TRUE(probe.pressed("R Paddle"));
    EXPECT_TRUE(probe.pressed("Menu"));
    EXPECT_TRUE(probe.pressed("View"));
}

// --- one past the limit ---

TEST(RigLimit, OnePastTheLimitIsLeftOutOfTheRigFile) {
    const RigSetup tooMany = r3AndBoxes(Rig::kMaxDevices);   // the R3 and kMaxDevices boxes: one too many
    const TempFolder folder;
    ASSERT_TRUE(tooMany.writeRigFile(folder.path()));
    std::vector<std::string> errors;
    const std::optional<Rig> rig = readRig(folder.path(), tooMany.name, errors);
    ASSERT_TRUE(rig.has_value());
    ASSERT_EQ(rig->devices.size(), Rig::kMaxDevices);
    for (std::size_t d = 0; d < Rig::kMaxDevices; ++d) EXPECT_EQ(rig->devices[d].id, tooMany.devices[d].id());
    EXPECT_EQ(rig->find(tooMany.devices.back().id()), nullptr);
    EXPECT_EQ(errors, std::vector<std::string>{"[device_" + std::to_string(Rig::kMaxDevices + 1) + "]: at most " +
                                               std::to_string(Rig::kMaxDevices) + " devices in a rig: left out"});
}

TEST(RigLimit, OnePastTheLimitGetsNoPlaceInTheMapping) {
    MapperConfig mapper;
    for (std::uint16_t n = 1; n <= MapperConfig::kMaxAccessories; ++n) {
        EXPECT_EQ(deviceNumber(mapper, numberedBox(n).id()), static_cast<int>(n));
    }
    const RigDeviceSpec oneMore = numberedBox(static_cast<std::uint16_t>(MapperConfig::kMaxAccessories + 1));
    EXPECT_EQ(deviceNumber(mapper, oneMore.id()), std::nullopt);
    TargetProbe probe("g920");
    EXPECT_THROW((void)mapEveryTargetButton(mapper, probe.profile(), oneMore), std::invalid_argument);

    // A config naming one more: that line is refused, the others are read.
    std::string text = "[buttons]\n";
    for (std::uint16_t n = 1; n <= MapperConfig::kMaxAccessories + 1; ++n) {
        char line[48];
        std::snprintf(line, sizeof(line), "target_%u = 1234:%04x/0\n", static_cast<unsigned>(n - 1),
                      static_cast<unsigned>(numberedBox(n).productId));
        text += line;
    }
    const EmulatorConfigResult loaded = loadEmulatorConfig(IniDocument::parse(text).document);
    ASSERT_EQ(loaded.errors.size(), 1U);
    EXPECT_NE(loaded.errors[0].find("at most " + std::to_string(MapperConfig::kMaxAccessories) +
                                    " accessories besides the wheel can be read at once"),
              std::string::npos)
        << loaded.errors[0];
    EXPECT_EQ(loaded.config.mapper.accessoryCount(), MapperConfig::kMaxAccessories);
    for (const DeviceId& id : loaded.config.mapper.accessories) EXPECT_FALSE(id == oneMore.id());
}

// The loop reads every device of a full rig: each box's button 0 reaches the target as mapped (box n -> the target's
// n-th named button), the last slot's too.
TEST(RigLimit, AFullRigReachesTheTargetFromEveryDevice) {
    const RigSetup full = r3AndBoxes(MapperConfig::kMaxAccessories);
    ASSERT_EQ(full.devices.size(), Rig::kMaxDevices);
    TargetProbe probe("g920");
    MapperConfig mapper = autoMapped(full, "g920");
    std::vector<std::string> names;
    for (std::size_t t = 0; t < probe.profile().buttonCount() && names.size() < MapperConfig::kMaxAccessories; ++t) {
        const std::string_view name = probe.profile().buttonName(t);
        if (name.empty()) continue;
        const std::optional<int> slot = deviceNumber(mapper, full.devices[names.size() + 1].id());
        ASSERT_EQ(slot, static_cast<int>(names.size() + 1));
        mapper.buttonMap[t] = 0;
        mapper.buttonDevice[t] = *slot;
        names.emplace_back(name);
    }
    ASSERT_EQ(names.size(), MapperConfig::kMaxAccessories);

    VirtualClock clock;
    std::deque<EmulatedPushDevice> push;
    for (const RigDeviceSpec& spec : full.devices) push.emplace_back(spec.name, clock);
    for (std::size_t d = 1; d < full.devices.size(); ++d) {
        EmulatedRigDevice box(full.devices[d]);
        box.pressIndex(0);
        box.toPushDevice(push[d], (10 + d) * kMs);
    }
    PushLoopRig::Options loop;
    loop.mapper = mapper;
    PushLoopRig rig(clock, push.front(), loop);
    for (std::size_t d = 1; d < push.size(); ++d) rig.addAccessory(push[d]);
    EXPECT_THROW(rig.addAccessory(push.front()), std::invalid_argument);   // no slot past the last
    const std::uint64_t end = (20 + full.devices.size()) * kMs;
    rig.run(end);
    const PushLoopRig::Published* const p = rig.publishedAt(end);
    ASSERT_NE(p, nullptr);
    probe.take(p->report);
    for (const std::string& name : names) EXPECT_TRUE(probe.pressed(name)) << name;
}

}  // namespace
}  // namespace wheelbri::emulators

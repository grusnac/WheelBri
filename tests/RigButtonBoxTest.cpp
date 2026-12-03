// SPDX-License-Identifier: GPL-3.0-or-later
// The button box personas (tests/emulators/rig/ButtonBox.hpp) through the service's own loop (PushLoopRig) on every
// target, read back by the target probe at both levels (the TargetReport and the HID report the game reads). A box has
// nothing that auto-maps: every target button it presses is mapped by the user, as its main source or a secondary one
// ([buttons] target_N_or). An accessory's button (the TMX's TH8A, TSS) shows on that accessory's own report, not the
// wheel's. The RGT's Force button stays in the TargetReport (the Live tab shows it) but never reaches the game: the
// RGT's HID report has 12 buttons. That it switches the centring spring is PushLoopTest's
// (TheRgtsForceButtonSwitchesTheCentringSpringOffAndOn): not repeated here. The box as a fourth accessory (the rig's
// fifth device) is taken in (docs/plans/emulators/41-rig-device-limit.md); one past the limit: RigLimitTest.
#include "emulators/Catalogue.hpp"
#include "emulators/HidFields.hpp"
#include "emulators/PushEmulators.hpp"
#include "emulators/RigDevice.hpp"
#include "emulators/RigSetup.hpp"
#include "emulators/TargetProbe.hpp"
#include "emulators/rig/ButtonBox.hpp"
#include "emulators/rig/HShifter.hpp"
#include "emulators/rig/Handbrake.hpp"
#include "emulators/rig/Pedals.hpp"
#include "emulators/rig/WheelBase.hpp"

#include "wheelbri/AutoMap.hpp"
#include "wheelbri/DeviceProfile.hpp"
#include "wheelbri/EmulatorConfig.hpp"
#include "wheelbri/IniDocument.hpp"
#include "wheelbri/MappingEdit.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <bit>
#include <chrono>
#include <deque>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace wheelbri::emulators {
namespace {

const RigSetup kBoxSetup{"R3 + button box", {r3Alone(), buttonBox()}};

// Runs `setup` (the wheel first, the box its first accessory) on `target` with `mapper`; box button `presses[i]` is
// pressed at (i + 1) * 10 ms and released 6 ms later. The report the game had 5 ms into each press.
std::vector<TargetReport> runPresses(const RigSetup& setup, const std::string_view target, const MapperConfig& mapper,
                                     const std::vector<int>& presses) {
    VirtualClock clock;
    std::deque<EmulatedPushDevice> push;
    for (const RigDeviceSpec& spec : setup.devices) push.emplace_back(spec.name, clock);
    EmulatedRigDevice box(setup.devices[1]);
    for (std::size_t i = 0; i < presses.size(); ++i) {
        const std::uint64_t at = (i + 1) * 10 * kMs;
        box.pressIndex(presses[i]);
        box.toPushDevice(push[1], at);
        box.releaseIndex(presses[i]);
        box.toPushDevice(push[1], at + 6 * kMs);
    }
    PushLoopRig::Options loop;
    loop.targetProfile = std::string(target);
    loop.mapper = mapper;
    PushLoopRig rig(clock, push.front(), loop);
    for (std::size_t a = 1; a < push.size(); ++a) rig.addAccessory(push[a]);
    rig.run((presses.size() + 1) * 10 * kMs);
    std::vector<TargetReport> reports;
    for (std::size_t i = 0; i < presses.size(); ++i) {
        const PushLoopRig::Published* const p = rig.publishedAt((i + 1) * 10 * kMs + 5 * kMs);
        EXPECT_NE(p, nullptr) << "press " << i;
        reports.push_back(p != nullptr ? p->report : neutralReport());
    }
    return reports;
}

// The buttons pressed in a HID report, by their usage (Button page, 1-based) in `fields`.
std::vector<std::uint16_t> hidButtons(const std::vector<HidField>& fields, const std::span<const std::uint8_t> report) {
    std::vector<std::uint16_t> pressed;
    for (const HidField& f : fields) {
        if (f.usagePage == kPageButton && readField(f, report).value_or(0) != 0) pressed.push_back(f.usage);
    }
    return pressed;
}

std::vector<int> boxButtons(const std::vector<BoxButton>& buttons) {
    std::vector<int> out;
    for (const BoxButton& b : buttons) out.push_back(b.boxButton);
    return out;
}

TEST(RigButtonBox, PersonasAndSetupsInTheCatalogue) {
    std::vector<std::string> names;
    for (const RigDeviceSpec& spec : personas()) names.push_back(spec.name);
    for (const RigDeviceSpec& spec : {buttonBox(), buttonBoxWithHat()}) {
        SCOPED_TRACE(spec.name);
        EXPECT_NE(std::find(names.begin(), names.end(), spec.name), names.end());
        EXPECT_EQ(spec.kind, DeviceKind::ButtonBox);
        EXPECT_EQ(spec.buttons, 128);   // DirectInput 8's DIJOYSTATE2
        EXPECT_EQ(spec.axes, 0);
        EXPECT_NO_THROW(EmulatedRigDevice{spec});
        for (const RigControlSpec& c : spec.controls) EXPECT_FALSE(isAutoKind(c.kind)) << c.index;
    }
    EXPECT_FALSE(buttonBox().hat);
    EXPECT_TRUE(buttonBoxWithHat().hat);
    std::vector<std::string> setupNames;
    for (const RigSetup& setup : setups()) setupNames.push_back(setup.name);
    EXPECT_NE(std::find(setupNames.begin(), setupNames.end(), kBoxSetup.name), setupNames.end());
}

// Nothing on a box maps by itself: with the box in the rig the auto-mapped mapping is the R3's alone, on every target.
TEST(RigButtonBox, NothingAutoMapsFromTheBox) {
    const RigSetup r3{"R3", {r3Alone()}};
    for (const std::string_view target : kTargets) {
        SCOPED_TRACE(target);
        for (const RigSetup& setup : {kBoxSetup, RigSetup{"R3 + box with hat", {r3Alone(), buttonBoxWithHat()}}}) {
            const MapperConfig mapper = autoMapped(setup, target);
            EXPECT_EQ(mapper, autoMapped(r3, target)) << setup.name;
            EXPECT_EQ(mapper.accessoryCount(), 0U) << setup.name;
        }
    }
}

// Every named button of every target, mapped from the box (as the main source, then as the only secondary) and pressed
// one at a time: exactly that button on the probe, by name; at HID level exactly that one on the report that carries
// it (an accessory's own, the wheel's otherwise), nothing on the other; the RGT's Force button on none.
TEST(RigButtonBox, EveryTargetButtonFromTheBox) {
    for (const std::string_view target : kTargets) {
        for (const BoxSource source : {BoxSource::Main, BoxSource::Secondary}) {
            SCOPED_TRACE(std::string(target) + (source == BoxSource::Main ? " main" : " secondary"));
            MapperConfig mapper = autoMapped(kBoxSetup, target);
            TargetProbe probe(target);
            const std::vector<BoxButton> buttons = mapEveryTargetButton(mapper, probe.profile(), buttonBox(), source);
            ASSERT_FALSE(buttons.empty());
            EXPECT_EQ(mapper.accessories[0], buttonBox().id());   // the box: device 1, the loop's first accessory
            const std::vector<Accessory> accessories = probe.profile().accessories();
            const std::vector<TargetReport> reports = runPresses(kBoxSetup, target, mapper, boxButtons(buttons));
            for (std::size_t i = 0; i < buttons.size(); ++i) {
                const BoxButton& pressed = buttons[i];
                SCOPED_TRACE(pressed.name);
                probe.take(reports[i]);
                for (const BoxButton& b : buttons) EXPECT_EQ(probe.pressed(b.name), b.name == pressed.name) << b.name;

                const std::vector<std::uint16_t> wheel = hidButtons(probe.hidFields(), probe.hid().view());
                const std::optional<Accessory> on = accessoryOf(probe.profile(), pressed.target);
                const bool force = probe.profile().forceButton() == pressed.target;
                if (force || on) {
                    EXPECT_TRUE(wheel.empty()) << "the wheel's report";
                } else {
                    EXPECT_EQ(wheel, std::vector<std::uint16_t>{static_cast<std::uint16_t>(pressed.target + 1)});
                }
                for (const Accessory& a : accessories) {
                    const auto report = probe.accessoryHid(a.name);
                    const std::vector<std::uint16_t> got = hidButtons(probe.accessoryFields(a.name), report);
                    if (on && on->name == a.name) {
                        EXPECT_EQ(got, std::vector<std::uint16_t>{
                                           static_cast<std::uint16_t>(pressed.target - a.firstButton + 1)})
                            << a.name;
                    } else {
                        EXPECT_TRUE(got.empty()) << a.name;
                    }
                }
            }
        }
    }
}

// The RGT's HID report has its 12 buttons and no field for the Force button (target button 12).
TEST(RigButtonBox, TheRgtsForceButtonHasNoPlaceInItsHidReport) {
    TargetProbe probe("tm_rgt");
    ASSERT_EQ(probe.profile().forceButton(), kRgtForceButton);
    std::size_t buttons = 0;
    for (const HidField& f : probe.hidFields()) buttons += f.usagePage == kPageButton ? 1 : 0;
    EXPECT_EQ(buttons, kRgtButtons);
    EXPECT_EQ(findField(probe.hidFields(), kPageButton, static_cast<std::uint16_t>(kRgtForceButton + 1)), nullptr);
}

// DirectInput's last button (127) as a secondary source of each target's A: it presses it.
TEST(RigButtonBox, TheBoxsLastButtonAsASecondary) {
    for (const std::string_view target : kTargets) {
        SCOPED_TRACE(target);
        MapperConfig mapper = autoMapped(kBoxSetup, target);
        TargetProbe probe(target);
        const std::string_view a = probe.coreName(CoreButton::A);
        const std::optional<std::size_t> to = probe.buttonIndex(a);
        ASSERT_TRUE(to.has_value());
        ButtonSource& source = mapper.buttonSecondary[*to][0];
        source.device = *deviceNumber(mapper, buttonBox().id());
        source.index = 127;
        const std::vector<TargetReport> reports = runPresses(kBoxSetup, target, mapper, {127});
        probe.take(reports[0]);
        EXPECT_TRUE(probe.pressed(a));
        EXPECT_EQ(std::popcount(reports[0].buttons), 1);
    }
}

// What the helper sets is what the Mapping tab's lines say ([buttons] target_N = vid:pid/N, target_N_or =
// vid:pid/N, as the user's own configs write an accessory's source): the same mapping read from the config.
TEST(RigButtonBox, TheHelpersMappingIsTheConfigsMapping) {
    for (const std::string_view target : kTargets) {
        for (const BoxSource source : {BoxSource::Main, BoxSource::Secondary}) {
            SCOPED_TRACE(std::string(target) + (source == BoxSource::Main ? " main" : " secondary"));
            TargetProbe probe(target);
            MapperConfig helper;
            const std::vector<BoxButton> buttons = mapEveryTargetButton(helper, probe.profile(), buttonBox(), source);
            std::string text = "[emulator]\ntarget_profile = " + std::string(target) + "\n[buttons]\n";
            for (const BoxButton& b : buttons) {
                const std::string n = std::to_string(b.target);
                const std::string box = "1234:0050/" + std::to_string(b.boxButton);
                text += source == BoxSource::Main ? "target_" + n + " = " + box + "\n"
                                                  : "target_" + n + " = -1\ntarget_" + n + "_or = " + box + "\n";
            }
            const auto parsed = IniDocument::parse(text);
            const EmulatorConfigResult loaded = loadEmulatorConfig(parsed.document);
            EXPECT_TRUE(loaded.errors.empty()) << loaded.errors.front();
            const MapperConfig& config = loaded.config.mapper;
            EXPECT_EQ(config.accessories, helper.accessories);
            for (const BoxButton& b : buttons) {
                EXPECT_EQ(config.buttonMap[b.target], helper.buttonMap[b.target]) << b.name;
                EXPECT_EQ(config.buttonDevice[b.target], helper.buttonDevice[b.target]) << b.name;
                EXPECT_EQ(config.buttonSecondary[b.target], helper.buttonSecondary[b.target]) << b.name;
            }
        }
    }
}

// --- the box as a fourth accessory (the rig's fifth device) ---
// A rig is the wheel and up to MapperConfig::kMaxAccessories accessories (Rig::kMaxDevices, kMaxInputDevices). A
// fifth device is well inside that: the Rig file keeps it, a mapping gives it a device number (the helper's and a
// config line's), and all five work at once. One past the limit is refused: RigLimitTest.

const RigSetup kFiveDevices{
    "R3 + pedals + HGP + HBP + box", {r3Alone(), usbPedals(), hgpOverUsb(), hbpOverUsb(), buttonBox()}};

class TempFolder {
public:
    TempFolder()
        : path_(std::filesystem::temp_directory_path() /
                ("wheelbri-buttonbox-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))) {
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

TEST(RigButtonBox, AFourthAccessoryIsInTheRigFile) {
    const TempFolder folder;
    ASSERT_TRUE(kFiveDevices.writeRigFile(folder.path()));
    std::vector<std::string> errors;
    const std::optional<Rig> rig = readRig(folder.path(), kFiveDevices.name, errors);
    ASSERT_TRUE(rig.has_value());
    EXPECT_TRUE(errors.empty()) << errors.front();
    ASSERT_EQ(rig->devices.size(), kFiveDevices.devices.size());
    for (std::size_t d = 0; d < rig->devices.size(); ++d) EXPECT_EQ(rig->devices[d].id, kFiveDevices.devices[d].id());
    EXPECT_NE(rig->find(buttonBox().id()), nullptr);
}

// The TMX: the pedals, the HGP's gears and the HBP's handbrake map by themselves (three accessory slots); the box gets
// the fourth, from the helper and from a config line.
TEST(RigButtonBox, AFourthAccessoryGetsAPlaceInTheMapping) {
    EmulatorConfig config;
    config.targetProfile = "tm_tmx";
    config.fromRig = true;
    config.autoInputs.axes.fill(true);
    config.autoInputs.hat.fill(true);
    config.autoInputs.buttons.fill(true);
    EXPECT_TRUE(applyRig(config, kFiveDevices.rig()).empty());
    MapperConfig mapper = config.mapper;
    ASSERT_EQ(mapper.accessoryCount(), 3U);
    TargetProbe probe("tm_tmx");
    EXPECT_FALSE(mapEveryTargetButton(mapper, probe.profile(), buttonBox(), BoxSource::Secondary).empty());
    EXPECT_EQ(mapper.accessoryCount(), 4U);
    EXPECT_EQ(mapper.accessories[3], buttonBox().id());

    const auto parsed = IniDocument::parse(
        "[emulator]\ntarget_profile = tm_tmx\n"
        "[throttle]\naxis = 1234:0020/0\n"
        "[handbrake]\naxis = 346e:001f/2\n"
        "[buttons]\ntarget_13 = 346e:001e/5\ntarget_24 = 1234:0050/0\n");   // read in target order: the box last
    const EmulatorConfigResult loaded = loadEmulatorConfig(parsed.document);
    EXPECT_TRUE(loaded.errors.empty()) << loaded.errors.front();
    EXPECT_EQ(loaded.config.mapper.accessoryCount(), 4U);
    EXPECT_EQ(loaded.config.mapper.buttonDevice[24], 4);   // the box: the fourth accessory
    EXPECT_EQ(loaded.config.mapper.buttonMap[24], 0);
}

// All five devices the loop reads work at once on the TMX: throttle, a gear, the handbrake and a box button (Menu,
// mapped by hand as the Mapping tab does: the box gets the fourth slot).
TEST(RigButtonBox, WithAFourthAccessoryEveryDeviceWorks) {
    MapperConfig mapper = autoMapped(kFiveDevices, "tm_tmx");
    TargetProbe probe("tm_tmx");
    constexpr std::size_t kMenu = 7;   // the TMX's Menu: never auto-mapped
    ASSERT_EQ(probe.profile().buttonName(kMenu), "Menu");
    constexpr int kBoxButton = 9;
    const std::optional<int> slot = deviceNumber(mapper, buttonBox().id());
    ASSERT_EQ(slot, 4);
    mapper.buttonMap[kMenu] = kBoxButton;
    mapper.buttonDevice[kMenu] = *slot;
    VirtualClock clock;
    std::deque<EmulatedPushDevice> push;
    for (const RigDeviceSpec& spec : kFiveDevices.devices) push.emplace_back(spec.name, clock);
    EmulatedRigDevice pedals(usbPedals());
    EmulatedRigDevice hgp(hgpOverUsb());
    EmulatedRigDevice hbp(hbpOverUsb());
    EmulatedRigDevice box(buttonBox());
    pedal(pedals, "Throttle", 1.0F);
    shiftTo(hgp, "Gear 3");
    pull(hbp, 1.0F);
    box.pressIndex(kBoxButton);
    pedals.toPushDevice(push[1], 10 * kMs);
    hgp.toPushDevice(push[2], 10 * kMs);
    hbp.toPushDevice(push[3], 10 * kMs);
    box.toPushDevice(push[4], 10 * kMs);
    PushLoopRig::Options loop;
    loop.targetProfile = "tm_tmx";
    loop.mapper = mapper;
    PushLoopRig rig(clock, push.front(), loop);
    // The loop reads the accessories in the mapping's slot order (Session.cpp opens accessories[0..]).
    for (const DeviceId& id : mapper.accessories) {
        for (std::size_t d = 1; d < kFiveDevices.devices.size(); ++d) {
            if (kFiveDevices.devices[d].id() == id) rig.addAccessory(push[d]);
        }
    }
    rig.run(20 * kMs);
    const PushLoopRig::Published* const p = rig.publishedAt(15 * kMs);
    ASSERT_NE(p, nullptr);
    probe.take(p->report);
    EXPECT_NEAR(probe.axis(ProbeAxis::Throttle), 1.0F, 0.01F);
    EXPECT_TRUE(probe.pressed("Gear 3"));
    EXPECT_NEAR(probe.axis(ProbeAxis::Handbrake), 1.0F, 0.01F);
    EXPECT_TRUE(probe.pressed("Menu"));
}

TEST(RigButtonBox, TheHelperRefusesWhatItCannotMap) {
    TargetProbe probe("tm_tmx");
    RigDeviceSpec small = buttonBox();
    small.buttons = 16;
    MapperConfig mapper;
    EXPECT_THROW((void)mapEveryTargetButton(mapper, probe.profile(), small), std::invalid_argument);
    MapperConfig full;
    for (std::size_t i = 0; i < full.accessories.size(); ++i) {
        full.accessories[i] = DeviceId{1, static_cast<std::uint16_t>(i + 1)};   // every slot another device's
    }
    EXPECT_THROW((void)mapEveryTargetButton(full, probe.profile(), buttonBox()), std::invalid_argument);
}

}  // namespace
}  // namespace wheelbri::emulators

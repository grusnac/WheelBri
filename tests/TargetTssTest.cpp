// SPDX-License-Identifier: GPL-3.0-or-later
// The TMX's TSS Handbrake, its own device (VirtualAccessory "TSS"), beyond the shared target checks (TargetTest.cpp
// walks the TMX's entry, emulators/targets/Tmx.cpp, which lists TSS - and TSS +: each from the box on the TSS's report,
// as its 1 and 2, nothing on the wheel's): the lever read through the TSS's descriptor as 0..1, over USB and through the
// base; - and + from a sequential shifter; the report as its descriptor lays it out. Also covered elsewhere: the lever
// in TargetReport::handbrake and the TSS presented only while mapped (RigHandbrakeTest.cpp,
// TargetTmx.TheAccessoriesPresentedAreThoseTheMappingGives), its descriptor bytes and packing (VirtualWheelTest.cpp).
// A real TSS gives the lever or - / + by its mode selector (its manual); WheelBri reports both at once.
#include "emulators/Catalogue.hpp"
#include "emulators/TargetProbe.hpp"
#include "emulators/TargetWalk.hpp"
#include "emulators/rig/Handbrake.hpp"
#include "emulators/rig/SequentialShifter.hpp"
#include "emulators/rig/WheelBase.hpp"

#include "wheelbri/DeviceProfile.hpp"
#include "wheelbri/HidWheelDevice.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace wheelbri::emulators {
namespace {

constexpr std::string_view kTmx = "tm_tmx";
constexpr std::string_view kTss = "TSS";
constexpr std::string_view kTh8a = "TH8A";
constexpr float kOneStep = 1.0F / 255;   // the lever is 8 bits

struct HandbrakeRig {
    RigSetup setup;
    std::size_t device;   // the one with the Handbrake axis
};

std::vector<HandbrakeRig> handbrakeRigs() {
    return {{{"R3 + HBP over USB", {r3Alone(), hbpOverUsb()}}, 1}, {{"R3 through the base", {r3ThroughBase()}}, 0}};
}

std::vector<std::uint16_t> tssButtons(const TargetProbe& probe) {
    return hidButtons(probe.accessoryFields(kTss), probe.accessoryHid(kTss));
}

std::vector<std::uint16_t> th8aButtons(const TargetProbe& probe) {
    return hidButtons(probe.accessoryFields(kTh8a), probe.accessoryHid(kTh8a));
}

std::vector<std::uint16_t> wheelButtons(const TargetProbe& probe) {
    return hidButtons(probe.hidFields(), probe.hid().view());
}

std::optional<std::int64_t> tssAxis(const TargetProbe& probe, const std::uint16_t usage) {
    const std::vector<HidField> fields = probe.accessoryFields(kTss);
    const HidField* const f = findField(fields, kPageGenericDesktop, usage);
    if (f == nullptr) return std::nullopt;
    return readField(*f, probe.accessoryHid(kTss));
}

Step lever(const std::size_t device, const float amount) {
    return [=](std::vector<EmulatedRigDevice>& d) { pull(d[device], amount); };
}

// The Handbrake axis auto-mapped, pulled 0 / 0.5 / 1 / 0: the TSS's Y read through its descriptor gives the same
// 0..1 as TargetReport::handbrake (255 released, 0 fully pulled); X centred; no button on the TSS, the TH8A or the
// wheel.
TEST(TargetTss, LeverThroughItsDescriptor) {
    for (const HandbrakeRig& rig : handbrakeRigs()) {
        SCOPED_TRACE(rig.setup.name);
        const std::vector<float> amounts = {0.0F, 0.5F, 1.0F, 0.0F};
        std::vector<Step> steps;
        for (const float a : amounts) steps.push_back(lever(rig.device, a));
        const auto got = walk(rig.setup, kTmx, autoMapped(rig.setup, kTmx), {}, steps);
        TargetProbe probe(kTmx);
        const std::int64_t expectedY[] = {255, 127, 0, 255};
        for (std::size_t i = 0; i < amounts.size(); ++i) {
            SCOPED_TRACE(amounts[i]);
            probe.take(got[i].report);
            EXPECT_NEAR(probe.accessoryLever(kTss), amounts[i], 1.5F * kOneStep);
            EXPECT_NEAR(probe.accessoryLever(kTss), probe.axis(ProbeAxis::Handbrake), kOneStep);
            const std::optional<std::int64_t> y = tssAxis(probe, kUsageY);
            ASSERT_TRUE(y.has_value());
            EXPECT_NEAR(static_cast<double>(*y), static_cast<double>(expectedY[i]), 1.0);
            EXPECT_EQ(tssAxis(probe, kUsageX), 0x80);
            EXPECT_TRUE(tssButtons(probe).empty());
            EXPECT_TRUE(th8aButtons(probe).empty());
            EXPECT_TRUE(wheelButtons(probe).empty());
        }
    }
}

// A sequential shifter's - and +, mapped by hand as the Mapping tab does (none is auto-mapped): the TSS's buttons 1
// and 2, both at once together; its third button never; nothing on the TH8A or the wheel. The lever stays released.
TEST(TargetTss, MinusPlusFromASequentialShifter) {
    const RigSetup rig{"R3 + HBP + sequential", {r3Alone(), hbpOverUsb(), sequentialOverUsb()}};
    MapperConfig mapper = autoMapped(rig, kTmx);
    mapRigButton(mapper, rig, "Shift down", kTmx, "TSS -");
    mapRigButton(mapper, rig, "Shift up", kTmx, "TSS +");
    constexpr std::size_t kSequential = 2;
    const auto press = [](const std::vector<std::string_view> kinds) -> Step {
        return [=](std::vector<EmulatedRigDevice>& d) {
            d[kSequential].rest();
            for (const std::string_view k : kinds) d[kSequential].press(k);
        };
    };
    const auto got = walk(rig, kTmx, mapper, {}, {press({"Shift down"}), press({"Shift up"}),
                                                  press({"Shift down", "Shift up"})});
    const std::vector<std::vector<std::uint16_t>> expected = {{1}, {2}, {1, 2}};
    TargetProbe probe(kTmx);
    EXPECT_EQ(probe.gameNumber("TSS -"), 1);
    EXPECT_EQ(probe.gameNumber("TSS +"), 2);
    for (std::size_t i = 0; i < got.size(); ++i) {
        SCOPED_TRACE("step " + std::to_string(i));
        probe.take(got[i].report);
        EXPECT_EQ(tssButtons(probe), expected[i]);
        EXPECT_TRUE(th8aButtons(probe).empty());
        EXPECT_TRUE(wheelButtons(probe).empty());
        EXPECT_EQ(probe.accessoryLever(kTss), 0.0F);
    }
}

// The report as its descriptor lays it out: report ID 1 first, 3 buttons (as a real one's: captures/tmx), X and Y
// 0..255, every field inside kAccessoryInputReportSize bytes, all in report 1.
TEST(TargetTss, TheReportMatchesItsDescriptor) {
    const TargetProbe probe(kTmx);
    const std::vector<HidField> fields = probe.accessoryFields(kTss);
    std::vector<std::uint16_t> buttons;
    for (const HidField& f : fields) {
        EXPECT_EQ(f.reportId, kAccessoryInputReportId) << "usage " << f.usage;
        EXPECT_LE(f.bitOffset + f.bitSize, kAccessoryInputReportSize * 8) << "usage " << f.usage;
        if (f.usagePage == kPageButton) buttons.push_back(f.usage);
    }
    EXPECT_EQ(buttons, (std::vector<std::uint16_t>{1, 2, 3}));
    for (const std::uint16_t usage : {kUsageX, kUsageY}) {
        const HidField* const f = findField(fields, kPageGenericDesktop, usage);
        ASSERT_NE(f, nullptr) << "usage " << usage;
        EXPECT_EQ(f->logicalMin, 0) << "usage " << usage;
        EXPECT_EQ(f->logicalMax, 255) << "usage " << usage;
    }
    const auto report = probe.accessoryHid(kTss);
    EXPECT_EQ(report.size(), kAccessoryInputReportSize);
    EXPECT_EQ(report[0], kAccessoryInputReportId);
    EXPECT_EQ(probe.accessoryLever(kTss), 0.0F);   // neutral: released
}

// Only a handbrake accessory has a lever.
TEST(TargetTss, OnlyAHandbrakeHasALever) {
    const TargetProbe probe(kTmx);
    EXPECT_THROW((void)probe.accessoryLever(kTh8a), std::invalid_argument);
}

}  // namespace
}  // namespace wheelbri::emulators

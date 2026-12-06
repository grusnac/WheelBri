// SPDX-License-Identifier: GPL-3.0-or-later
// The TMX's TH8A shifter, its own device (VirtualAccessory "TH8A"), beyond the shared target checks (TargetTest.cpp
// walks the TMX's entry, emulators/targets/Tmx.cpp, which lists the TH8A's 10 buttons: each from the box and each gear
// from the HGP on the TH8A's report, from its own 1, nothing on the wheel's): Shifter - and + from a sequential
// shifter, a gear and + together, the stick always centred, the report as its descriptor lays it out. Whether a mapping
// presents it (mappedAccessories): TargetTmx.TheAccessoriesPresentedAreThoseTheMappingGives.
#include "emulators/Catalogue.hpp"
#include "emulators/TargetProbe.hpp"
#include "emulators/TargetWalk.hpp"
#include "emulators/rig/HShifter.hpp"
#include "emulators/rig/SequentialShifter.hpp"
#include "emulators/rig/WheelBase.hpp"

#include "wheelbri/DeviceProfile.hpp"
#include "wheelbri/HidWheelDevice.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace wheelbri::emulators {
namespace {

constexpr std::string_view kTmx = "tm_tmx";
constexpr std::string_view kTh8a = "TH8A";
constexpr std::size_t kHgp = 1;   // shifterRig's devices
constexpr std::size_t kSequential = 2;

// The R3, the HGP (its gears auto-map to the TH8A's) and a sequential shifter, its + and - mapped by hand as the
// Mapping tab does (a sequential shifter is not auto-mapped).
RigSetup shifterRig() { return {"R3 + HGP + sequential", {r3Alone(), hgpOverUsb(), sequentialOverUsb()}}; }

MapperConfig shifterMapping(const RigSetup& rig) {
    MapperConfig mapper = autoMapped(rig, kTmx);
    mapRigButton(mapper, rig, "Shift up", kTmx, "Shifter +");
    mapRigButton(mapper, rig, "Shift down", kTmx, "Shifter -");
    return mapper;
}

std::vector<std::uint16_t> th8aButtons(const TargetProbe& probe) {
    return hidButtons(probe.accessoryFields(kTh8a), probe.accessoryHid(kTh8a));
}

std::vector<std::uint16_t> wheelButtons(const TargetProbe& probe) {
    return hidButtons(probe.hidFields(), probe.hid().view());
}

// A HID axis of the TH8A's report, raw.
std::optional<std::int64_t> th8aAxis(const TargetProbe& probe, const std::uint16_t usage) {
    const std::vector<HidField> fields = probe.accessoryFields(kTh8a);
    const HidField* const f = findField(fields, kPageGenericDesktop, usage);
    if (f == nullptr) return std::nullopt;
    return readField(*f, probe.accessoryHid(kTh8a));
}

Step only(const std::size_t device, const std::string_view kind) {
    return [=](std::vector<EmulatedRigDevice>& d) {
        for (EmulatedRigDevice& each : d) each.rest();
        d[device].press(kind);
    };
}

// The HGP in `gear` (shiftTo), everything else at rest.
Step gear(const std::string_view name) {
    return [=](std::vector<EmulatedRigDevice>& d) {
        for (EmulatedRigDevice& each : d) each.rest();
        shiftTo(d[kHgp], name);
    };
}

// The sequential shifter's - and +: the TH8A's buttons 9 and 10, nothing on the wheel's report.
TEST(TargetTh8a, ShifterMinusPlusFromASequentialShifter) {
    const RigSetup rig = shifterRig();
    const auto got =
        walk(rig, kTmx, shifterMapping(rig), {}, {only(kSequential, "Shift down"), only(kSequential, "Shift up")});
    TargetProbe probe(kTmx);
    probe.take(got[0].report);
    EXPECT_TRUE(probe.pressed("Shifter -"));
    EXPECT_EQ(probe.gameNumber("Shifter -"), 9);
    EXPECT_EQ(th8aButtons(probe), (std::vector<std::uint16_t>{9}));
    EXPECT_TRUE(wheelButtons(probe).empty());
    probe.take(got[1].report);
    EXPECT_TRUE(probe.pressed("Shifter +"));
    EXPECT_EQ(probe.gameNumber("Shifter +"), 10);
    EXPECT_EQ(th8aButtons(probe), (std::vector<std::uint16_t>{10}));
    EXPECT_TRUE(wheelButtons(probe).empty());
}

// A gear and + at once: both on the TH8A's report (the real one gives gears and +/- together), nothing on the
// wheel's.
TEST(TargetTh8a, AGearAndPlusTogether) {
    const RigSetup rig = shifterRig();
    const auto got = walk(rig, kTmx, shifterMapping(rig), {}, {[](std::vector<EmulatedRigDevice>& d) {
                              shiftTo(d[kHgp], "Gear 3");
                              d[kSequential].press("Shift up");
                          }});
    TargetProbe probe(kTmx);
    probe.take(got[0].report);
    EXPECT_EQ(th8aButtons(probe), (std::vector<std::uint16_t>{3, 10}));
    EXPECT_TRUE(wheelButtons(probe).empty());
}

// X and Y stay centred (0x80 of 0..255) at rest, in a gear, in reverse and with + held: the TH8A's stick is not read.
TEST(TargetTh8a, TheStickIsAlwaysCentred) {
    const RigSetup rig = shifterRig();
    const auto got = walk(rig, kTmx, shifterMapping(rig), {},
                          {[](std::vector<EmulatedRigDevice>& d) { neutral(d[kHgp]); },
                           gear("Gear 1"), gear("Reverse"), only(kSequential, "Shift up")});
    TargetProbe probe(kTmx);
    for (std::size_t i = 0; i < got.size(); ++i) {
        SCOPED_TRACE("step " + std::to_string(i));
        probe.take(got[i].report);
        EXPECT_EQ(th8aAxis(probe, kUsageX), 0x80);
        EXPECT_EQ(th8aAxis(probe, kUsageY), 0x80);
    }
}

// The report as its descriptor lays it out: report ID 1 first, buttons 1-10, X and Y 0..255, every field inside
// kAccessoryInputReportSize bytes, all of them in report 1.
TEST(TargetTh8a, TheReportMatchesItsDescriptor) {
    const TargetProbe probe(kTmx);
    const std::vector<HidField> fields = probe.accessoryFields(kTh8a);
    std::vector<std::uint16_t> buttons;
    for (const HidField& f : fields) {
        EXPECT_EQ(f.reportId, kAccessoryInputReportId) << "usage " << f.usage;
        EXPECT_LE(f.bitOffset + f.bitSize, kAccessoryInputReportSize * 8) << "usage " << f.usage;
        if (f.usagePage == kPageButton) buttons.push_back(f.usage);
    }
    EXPECT_EQ(buttons, (std::vector<std::uint16_t>{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}));
    EXPECT_EQ(buttons.size(), kTh8aButtons);
    for (const std::uint16_t usage : {kUsageX, kUsageY}) {
        const HidField* const f = findField(fields, kPageGenericDesktop, usage);
        ASSERT_NE(f, nullptr) << "usage " << usage;
        EXPECT_EQ(f->logicalMin, 0) << "usage " << usage;
        EXPECT_EQ(f->logicalMax, 255) << "usage " << usage;
    }
    const auto report = probe.accessoryHid(kTh8a);
    EXPECT_EQ(report.size(), kAccessoryInputReportSize);
    EXPECT_EQ(report[0], kAccessoryInputReportId);
}

}  // namespace
}  // namespace wheelbri::emulators

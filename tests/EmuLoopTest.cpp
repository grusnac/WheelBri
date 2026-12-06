// SPDX-License-Identifier: GPL-3.0-or-later
// The integration matrix, loop level (docs/plans/emulators/40-integration.md, step 6): every rig setup (S1 .. S6) on
// every target in every option it offers, every control poked alone through the service's own loop (pokeAll), on a
// virtual clock. The mapping as a user would have it: auto-mapped from the Rig, every target button on a button box
// where the setup has one (as its main source on S3 and S6, as a secondary on S5), the RGT's left lever on the HBP
// where the setup has one. The app level (real time, the window): EmuAppTest.

#include "emulators/Catalogue.hpp"
#include "emulators/Poke.hpp"
#include "emulators/rig/ButtonBox.hpp"

#include "wheelbri/DeviceProfile.hpp"

#include <gtest/gtest.h>

#include <ostream>
#include <string>
#include <vector>

namespace wheelbri::emulators {
namespace {

// A target and its options: every one a mapping can choose.
struct Variant {
    std::string profile;
    TargetOptions options;
};

std::vector<Variant> variants() {
    std::vector<Variant> all;
    for (const std::string_view target : kTargets) {
        const std::string profile(target);
        if (profile == "tm_rgt") {
            // The axis mode and the pedal set (the clutch always means 5 axes: 2P and 3P run as 5P).
            for (const RgtAxes axes : {RgtAxes::Two, RgtAxes::Three, RgtAxes::Five}) {
                for (const RgtPedalSet set : {RgtPedalSet::Levers, RgtPedalSet::Clutch}) {
                    TargetOptions options;
                    options.rgt.axes = axes;
                    options.rgt.pedalSet = set;
                    all.push_back({profile, options});
                }
            }
            continue;
        }
        all.push_back({profile, {}});
        TargetOptions combined;
        combined.combinedPedals = true;
        all.push_back({profile, combined});
        if (profile == "g25" || profile == "g27") {
            TargetOptions native;
            native.buttonOrder = ButtonOrder::Native;
            all.push_back({profile, native});
        }
        if (profile == "tm_tmx") {
            TargetOptions swapped;
            swapped.tmxPedalsSwapped = true;
            all.push_back({profile, swapped});
        }
    }
    return all;
}

struct Case {
    RigSetup setup;
    Variant variant;
};

std::string caseName(const Case& c) {
    const TargetOptions& o = c.variant.options;
    std::string name = c.setup.name.substr(0, c.setup.name.find(' ')) + "_" + c.variant.profile;
    if (c.variant.profile == "tm_rgt") {
        const bool clutch = o.rgt.pedalSet == RgtPedalSet::Clutch;
        name += "_" + std::to_string(static_cast<int>(o.rgt.axes)) + (clutch ? "P" : "L");
    }
    if (o.buttonOrder == ButtonOrder::Native) name += "_native";
    if (o.combinedPedals) name += "_combined";
    if (o.tmxPedalsSwapped) name += "_swapped";
    return name;
}

std::vector<Case> cases() {
    std::vector<Case> all;
    for (const RigSetup& setup : matrixSetups()) {
        for (const Variant& variant : variants()) all.push_back({setup, variant});
    }
    return all;
}

// The mapping a user would run `c` with (the file's header says which).
MapperConfig mappingFor(const Case& c) {
    const std::string& profile = c.variant.profile;
    MapperConfig mapper = autoMapped(c.setup, profile);
    // The lever first: it takes the HBP's own slot (mapRigAxis), the box the next free one after it.
    if (profile == "tm_rgt") {
        for (std::size_t d = 1; d < c.setup.devices.size(); ++d) {
            if (c.setup.devices[d].control(ControlType::Axis, "Handbrake") != nullptr) {
                mapper.leftLever = mapRigAxis(mapper, c.setup, d, "Handbrake");
                break;
            }
        }
    }
    const auto target = makeProfile(profile);
    if (const RigDeviceSpec* const box = c.setup.device(DeviceKind::ButtonBox)) {
        const bool secondary = c.setup.name == fullRig().name;
        (void)mapEveryTargetButton(mapper, *target, *box, secondary ? BoxSource::Secondary : BoxSource::Main);
    }
    return mapper;
}

// gtest prints the parameter by its name, not its bytes.
void PrintTo(const Case& c, std::ostream* const out) { *out << caseName(c); }

class EmuLoop : public ::testing::TestWithParam<Case> {};

TEST_P(EmuLoop, EveryControlReachesWhatTheMappingSays) {
    const Case& c = GetParam();
    const PokeReport report = pokeAll(c.setup, c.variant.profile, c.variant.options, mappingFor(c));
    EXPECT_TRUE(report.ok()) << report.text();
    EXPECT_GT(report.poked, 0U);
}

INSTANTIATE_TEST_SUITE_P(Matrix, EmuLoop, ::testing::ValuesIn(cases()),
                         [](const ::testing::TestParamInfo<Case>& info) { return caseName(info.param); });

}  // namespace
}  // namespace wheelbri::emulators

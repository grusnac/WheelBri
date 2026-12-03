// SPDX-License-Identifier: GPL-3.0-or-later
// pokeAll (emulators/Poke.hpp) itself: every control of the user's rig reaches exactly what the mapping says on every
// target, and a loop that strays from the mapping is caught, every mismatch at once. The full matrix: EmuLoopTest.

#include "emulators/Catalogue.hpp"
#include "emulators/Poke.hpp"
#include "emulators/TargetProbe.hpp"

#include <gtest/gtest.h>

#include <string>
#include <utility>

namespace wheelbri::emulators {
namespace {

TEST(EmuPoke, TheUsersRigOnEveryTarget) {
    const RigSetup setup = throughTheBase();
    for (const std::string_view target : kTargets) {
        const PokeReport report = pokeAll(setup, target, {}, autoMapped(setup, target));
        EXPECT_TRUE(report.ok()) << report.text();
        // The R3 with the base's accessories: 8 axes, 128 buttons, a hat (4 directions).
        EXPECT_EQ(report.poked, 8U + 128U + 4U) << report.title;
    }
}

// The loop runs with A and B swapped while the mapping says otherwise: both pokes are reported, each with what was
// wanted and what came, in one report.
TEST(EmuPoke, AStrayLoopIsCaughtEveryMismatchAtOnce) {
    const RigSetup setup = throughTheBase();
    const MapperConfig mapper = autoMapped(setup, "g920");
    const TargetProbe probe("g920");
    const std::size_t a = *probe.buttonIndex(probe.coreName(CoreButton::A));
    const std::size_t b = *probe.buttonIndex(probe.coreName(CoreButton::B));
    MapperConfig stray = mapper;
    std::swap(stray.buttonMap[a], stray.buttonMap[b]);
    const PokeReport report = pokeAll(setup, "g920", {}, mapper, &stray);
    ASSERT_EQ(report.mismatches.size(), 2U) << report.text();
    EXPECT_NE(report.mismatches[0].find("\"A\": want A alone; got B"), std::string::npos) << report.text();
    EXPECT_NE(report.mismatches[1].find("\"B\": want B alone; got A"), std::string::npos) << report.text();
    EXPECT_NE(report.text().find("S2 through the base x g920: 140 controls poked, 2 mismatches"), std::string::npos)
        << report.text();
}

}  // namespace
}  // namespace wheelbri::emulators

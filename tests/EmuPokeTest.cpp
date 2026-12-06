// SPDX-License-Identifier: GPL-3.0-or-later
// pokeAll (emulators/Poke.hpp) itself: a loop that strays from the mapping is caught, every mismatch at once. The
// user's rig on every target is the matrix's S2 (EmuLoopTest).

#include "emulators/Catalogue.hpp"
#include "emulators/Poke.hpp"
#include "emulators/TargetProbe.hpp"

#include <gtest/gtest.h>

#include <string>
#include <utility>

namespace wheelbri::emulators {
namespace {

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

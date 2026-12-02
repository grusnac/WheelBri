// SPDX-License-Identifier: GPL-3.0-or-later
// Every target with a catalogue entry (emulators/targets/Targets.hpp), walked through the service's own loop from the
// rig's personas (emulators/TargetWalk.hpp) and read back at both levels: the TargetReport and the HID report the game
// reads through the target's descriptor. The same tests for every target (docs/plans/emulators/2x); a target's own
// extras go in a Target<Name>Test.cpp of its own.
#include "emulators/TargetWalk.hpp"
#include "emulators/targets/Targets.hpp"

#include <gtest/gtest.h>

#include <ostream>
#include <string>

namespace wheelbri::emulators {

// The case's name: the profile, "_native" after it in the Native order (g25, g25_native), "_maker" as its maker's
// identity (tm_rgt_maker).
std::string caseName(const TargetCase& c) {
    return std::string(c.entry->profile) + (c.order == ButtonOrder::Native ? "_native" : "") +
           (c.maker() ? "_maker" : "");
}

// gtest prints the parameter by its name, not its bytes.
void PrintTo(const TargetCase& c, std::ostream* const out) { *out << caseName(c); }

namespace {

class TargetTest : public ::testing::TestWithParam<TargetCase> {};

// The entry is the target's docs: the spec's named buttons, game numbers, rotation and the descriptor's fields match it.
TEST_P(TargetTest, TheEntryMatchesTheTarget) { checkEntryMatchesTarget(GetParam()); }
TEST_P(TargetTest, EveryNamedButtonOnBothLevels) { checkEveryButton(GetParam()); }
TEST_P(TargetTest, EveryGearOnBothLevels) { checkGears(GetParam()); }
TEST_P(TargetTest, EveryCoreButtonOnBothLevels) { checkCoreButtons(GetParam()); }
TEST_P(TargetTest, AxesOnBothLevels) { checkAxes(GetParam()); }
TEST_P(TargetTest, HatOnBothLevels) { checkHat(GetParam()); }
TEST_P(TargetTest, CombinedPedalsOnBothLevels) { checkCombinedPedals(GetParam()); }
TEST_P(TargetTest, ThePublishedRotationFollowsTheMapping) { checkRotation(GetParam()); }

INSTANTIATE_TEST_SUITE_P(Targets, TargetTest, ::testing::ValuesIn(targetCases()),
                         [](const ::testing::TestParamInfo<TargetCase>& info) { return caseName(info.param); });

}  // namespace
}  // namespace wheelbri::emulators

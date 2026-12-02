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

// gtest prints the parameter by its profile name, not its address.
void PrintTo(const TargetEntry* const entry, std::ostream* const out) { *out << entry->profile; }

namespace {

class TargetTest : public ::testing::TestWithParam<const TargetEntry*> {};

// The entry is the target's docs: the spec's named buttons, game numbers, rotation and the descriptor's fields match it.
TEST_P(TargetTest, TheEntryMatchesTheTarget) { checkEntryMatchesTarget(*GetParam()); }
TEST_P(TargetTest, EveryNamedButtonOnBothLevels) { checkEveryButton(*GetParam()); }
TEST_P(TargetTest, EveryGearOnBothLevels) { checkGears(*GetParam()); }
TEST_P(TargetTest, AxesOnBothLevels) { checkAxes(*GetParam()); }
TEST_P(TargetTest, HatOnBothLevels) { checkHat(*GetParam()); }
TEST_P(TargetTest, CombinedPedalsOnBothLevels) { checkCombinedPedals(*GetParam()); }
TEST_P(TargetTest, ThePublishedRotationFollowsTheMapping) { checkRotation(*GetParam()); }

INSTANTIATE_TEST_SUITE_P(Targets, TargetTest, ::testing::ValuesIn(targetEntries()),
                         [](const ::testing::TestParamInfo<const TargetEntry*>& info) {
                             return std::string(info.param->profile);
                         });

}  // namespace
}  // namespace wheelbri::emulators

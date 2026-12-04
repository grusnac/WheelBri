// SPDX-License-Identifier: GPL-3.0-or-later
// Every docs screenshot scene (tests/shots/Scenes.cpp) on the scripted window, no pixels: the scene reaches its shot
// and the app ends cleanly, so a scene the app no longer matches fails here, not when the shots are taken.

#include "shots/ShotHarness.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <ostream>
#include <string>

namespace wheelbri::service::shots {

void PrintTo(const Scene& scene, std::ostream* const out) { *out << scene.name; }

namespace {

class ShotScenes : public ShotHarness, public ::testing::WithParamInterface<Scene> {};

TEST_P(ShotScenes, ReachesItsShot) {
    if (GetParam().name.rfind("live-", 0) == 0 && GetParam().name.find("side-by-side") != std::string::npos) {
        window_.setSize(1920, 748);   // the canvas a two-page design gets (the fake window does not fit it itself)
    }
    GetParam().build(*this);
    EXPECT_EQ(run(), 0);
    EXPECT_NE(std::find(shots.begin(), shots.end(), GetParam().name), shots.end()) << "no shot " << GetParam().name;
}

std::string sceneName(const ::testing::TestParamInfo<Scene>& info) {
    std::string name = info.param.name;
    std::replace(name.begin(), name.end(), '-', '_');
    return name;
}

INSTANTIATE_TEST_SUITE_P(Docs, ShotScenes, ::testing::ValuesIn(scenes()), sceneName);

}  // namespace
}  // namespace wheelbri::service::shots

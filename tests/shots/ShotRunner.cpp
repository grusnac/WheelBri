// SPDX-License-Identifier: GPL-3.0-or-later
// wheelbri_doc_shots: every docs screenshot scene (Scenes.cpp) on a real Win32 window, each shot written as
// <folder>/<name>.png. The folder: WHEELBRI_SHOTS_OUT (scripts/make/shots.sh sets it), else "shots" here.
// One scene: --gtest_filter=Docs/ShotRun.Take/<name with _ for ->. Not in ctest.

#include "ShotHarness.hpp"
#include "ShotWindow.hpp"

#include "MappingView.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

namespace wheelbri::service::shots {

void PrintTo(const Scene& scene, std::ostream* const out) { *out << scene.name; }

namespace {

std::filesystem::path outFolder() {
    const char* const set = std::getenv("WHEELBRI_SHOTS_OUT");
    return set != nullptr && *set != '\0' ? std::filesystem::path(set) : std::filesystem::path("shots");
}

class ShotRun : public ShotHarness, public ::testing::WithParamInterface<Scene> {
protected:
    void SetUp() override {
        ShotHarness::SetUp();
        if (HasFatalFailure()) return;
        std::filesystem::create_directories(outFolder());
        // The app's window: a TeeWindow around the real one, scripted by window_.
        uitest::WindowFactory::shared().make = [this]() -> std::unique_ptr<ui::UiWindow> {
            std::string error;
            auto real = ui::openRealWindow("WheelBri", MappingView::kWidth, MappingView::kHeight,
                                           static_cast<int>(static_cast<float>(MappingView::kWidth) * 1.3F),
                                           static_cast<int>(static_cast<float>(MappingView::kHeight) * 1.3F), error);
            if (real == nullptr) {
                ADD_FAILURE() << "no window: " << error;
                return nullptr;
            }
            auto tee = std::make_unique<TeeWindow>(window_, std::move(real));
            tee_ = tee.get();
            return tee;
        };
        layoutHook = [this](const bool maximised) {
            if (tee_ != nullptr) tee_->layout(maximised ? Layout::Maximised : Layout::Single);
        };
        shotHook = [this](const std::string& name) {
            if (tee_ == nullptr) return;
            const auto png = outFolder() / (name + ".png");
            tee_->captureNext(png, [png](const std::string& error) {
                EXPECT_TRUE(error.empty()) << png.string() << ": " << error;
            });
        };
    }
    void TearDown() override {
        tee_ = nullptr;
        ShotHarness::TearDown();
    }

    TeeWindow* tee_ = nullptr;   // owned by the app while it runs
};

TEST_P(ShotRun, Take) {
    const auto png = outFolder() / (GetParam().name + ".png");
    std::filesystem::remove(png);
    GetParam().build(*this);
    EXPECT_EQ(run(), 0);
    EXPECT_TRUE(std::filesystem::exists(png)) << png.string();
}

std::string sceneName(const ::testing::TestParamInfo<Scene>& info) {
    std::string name = info.param.name;
    std::replace(name.begin(), name.end(), '-', '_');
    return name;
}

INSTANTIATE_TEST_SUITE_P(Docs, ShotRun, ::testing::ValuesIn(scenes()), sceneName);

}  // namespace
}  // namespace wheelbri::service::shots

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The docs' screenshot scenes (Scenes.cpp) run on the real app with the real session on emulated rigs (EmuApp), in
// two programs: wheelbri_ui_tests, on its ScriptedWindow only (a scene that breaks fails in CI), and
// wheelbri_doc_shots, on a real Win32 window whose pixels go to PNGs (ShotRunner.cpp). The scene's script is the same;
// what layout() and shot() do is the program's (hooks below). docs/plans/emulators/30-screenshots.md.

#include "ui/EmuHarness.hpp"
#include "ui/RigFakes.hpp"

#include <functional>
#include <string>
#include <vector>

namespace wheelbri::service::shots {

class ShotHarness : public EmuApp {
public:
    // What scenes use of the app harness.
    using AppHarness::check;
    using AppHarness::clickWhenShown;
    using AppHarness::listGame;
    using AppHarness::once;
    using AppHarness::press;
    using AppHarness::pumps;
    using AppHarness::then;
    using AppHarness::waitFor;
    using EmuApp::onDevice;
    using EmuApp::useRig;
    using EmuApp::waitForState;

    // The real window maximised (side by side) or the app's own size, from the next pump.
    void maximised(const bool on) {
        once([this, on](ScriptedWindow&) {
            if (layoutHook) layoutHook(on);
            return uitest::nothing();
        });
    }
    // The frame after this step is the image `name` (docs/images/<name>.png); a few frames follow so it is taken
    // before the scene goes on.
    void shot(const std::string& name) {
        pumps(3);
        once([this, name](ScriptedWindow&) {
            shots.push_back(name);
            if (shotHook) shotHook(name);
            return uitest::nothing();
        });
        pumps(3);
    }
    void start() {
        waitFor("Ready", false);
        once([this](ScriptedWindow&) { return clickStart(); });
        waitFor("Running ", true, 1000);
    }

    // Clicks at (dx, dy) from the top-left of the text `text` (part of a text when `part`), once it is shown.
    void clickAt(const std::string& text, const bool part = false, const float dx = 4, const float dy = 4) {
        waitFor(text, part);
        once([text, part, dx, dy](ScriptedWindow& w) {
            const auto* at = w.find(text, part);
            return at != nullptr ? uitest::click(at->x + dx, at->y + dy) : uitest::nothing();
        });
    }
    // Mode Virtual's Start allowed: the stand-in's helper there and the hide filter ready, as on a set-up PC.
    void virtualReady() {
        system_->helper = true;
        system_->hideState = HideFilter::State::Ready;
    }
    EmulatedRigDevice& device(const std::size_t d) { return devices_[d]; }
    AppSettings& settings() { return settings_; }
    [[nodiscard]] const std::filesystem::path& root() const { return root_; }

    std::function<void(bool maximised)> layoutHook;
    std::function<void(const std::string& name)> shotHook;
    std::vector<std::string> shots;   // taken, in order
};

// One image: `build` scripts the app up to its shot(name) (more shots are fine, each its own image).
struct Scene {
    std::string name;
    std::function<void(ShotHarness&)> build;
};
[[nodiscard]] std::vector<Scene> scenes();

}  // namespace wheelbri::service::shots

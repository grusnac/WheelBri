// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The real app (runApp) on a scripted window with the user's folders in a test folder: the built-in configs, WheelBri's
// shim, the settings runApp takes, and the script helpers. The session it runs is the test's: AppRun (AppTest.cpp)
// sets a fake one, EmuApp (EmuAppTest.cpp) the real one on emulated rigs.

#include "UiFakes.hpp"

#include "App.hpp"
#include "ConfigPicker.hpp"
#include "ServiceLogging.hpp"

#include "wheelbri/DeviceLabels.hpp"
#include "wheelbri/Rig.hpp"
#include "wheelbri/ShimGames.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <string>

namespace wheelbri::service {

inline ui::WindowInput clickText(uitest::ScriptedWindow& window, const std::string& text, const bool part = false) {
    const auto at = window.clickOn(text, part);
    if (!at) return {};
    return uitest::click(at->x, at->y);
}

class AppHarness : public ::testing::Test {
protected:
    using FakeDevices = uitest::FakeDevices;
    using FakeDevice = uitest::FakeDevice;
    using ScriptedWindow = uitest::ScriptedWindow;
    using UserFolders = uitest::UserFolders;

    void SetUp() override {
        // A parametrized test's name holds a "/": not in a folder's or a lock's name.
        std::string name = ::testing::UnitTest::GetInstance()->current_test_info()->name();
        std::replace(name.begin(), name.end(), '/', '_');
        folders_ = std::make_unique<UserFolders>("app-" + name);
        root_ = folders_->root();
        FakeDevices::shared().clear();
        // The configs that come with the program.
        std::filesystem::create_directories(root_ / "builtin");
        for (const char* file : {"g25.ini", "g27.ini", "g920.ini", "g923.ini", "wheelbri-shim.ini"}) {
            std::filesystem::copy_file(std::filesystem::path(WHEELBRI_CONFIG_DIR) / file, root_ / "builtin" / file);
        }
        // WheelBri's shim, 64- and 32-bit.
        std::filesystem::create_directories(root_ / "shim" / "x86");
        std::ofstream(root_ / "shim" / kShimDll, std::ios::binary) << "our 64-bit shim";
        std::ofstream(root_ / "shim" / "x86" / kShimDll, std::ios::binary) << "our 32-bit shim";

        settings_.builtInConfigFolder = root_ / "builtin";
        settings_.userConfigFolder = userConfigFolder();
        settings_.stateFile = appStateFile();
        settings_.logFolder = root_ / "state" / "wheelbri";   // logsFolder(), XDG_STATE_HOME/wheelbri
        settings_.devicesFolder = deviceLabelsFolder();
        settings_.shimDlls = ShimSources{root_ / "shim" / kShimDll, root_ / "shim" / "x86" / kShimDll};
        settings_.shimSettings = root_ / "builtin" / kShimSettings;
        std::filesystem::create_directories(settings_.logFolder);

        window_.closeAtEnd = true;
        uitest::WindowFactory::shared().make = uitest::proxyOf(window_);
    }
    void TearDown() override {
        uitest::WindowFactory::shared().make = nullptr;
        FakeDevices::shared().clear();
        folders_.reset();
    }

    // A rig with the wheel (346e:0005), and the app set to `way` (shim / virtual) for the G920.
    void setUpRig(const std::string& way = "shim") {
        Rig rig;
        RigDevice wheel;
        wheel.name = "Moza R3";
        wheel.id = {0x346e, 0x0005};
        wheel.kind = DeviceKind::Wheel;
        wheel.axes[0].label = "Wheel";
        wheel.buttons[0].label = "A";
        rig.devices.push_back(wheel);
        ASSERT_TRUE(saveRig(rigsFolder(), "My rig", rig));
        std::filesystem::create_directories(settings_.stateFile.parent_path());
        std::ofstream(settings_.stateFile) << "[app]\nrig = My rig\nway = " << way << "\ntarget = g920\n";
    }
    // A game folder (with its .exe) listed for the shim.
    std::filesystem::path listGame(const std::string& name = "Need for Speed") {
        const auto folder = root_ / "games" / name;
        std::filesystem::create_directories(folder);
        std::ofstream(folder / "NFS16.exe", std::ios::binary) << "MZ";
        ShimGameList list = readShimGames(shimGamesFile());
        addShimGame(list, folder);
        list.selected = folder;
        EXPECT_TRUE(writeShimGames(shimGamesFile(), list));
        return folder;
    }
    std::shared_ptr<FakeDevice> plugWheel() { return FakeDevices::shared().add("Moza R3", 0x346e, 0x0005, 8, 32); }

    // Script helpers.
    void then(const std::string& what, std::function<bool(ScriptedWindow&)> until,
              std::function<ui::WindowInput(ScriptedWindow&)> input = nullptr, const int maxPumps = 400) {
        window_.script.push_back({std::move(until), std::move(input), maxPumps, what});
    }
    void once(std::function<ui::WindowInput(ScriptedWindow&)> input) {
        window_.script.push_back({nullptr, std::move(input), 1, "once"});
    }
    void waitFor(const std::string& text, const bool part = true, const int maxPumps = 400) {
        then("wait for " + text, [text, part](ScriptedWindow& w) { return w.has(text, part); }, nullptr, maxPumps);
    }
    void clickWhenShown(const std::string& text, const bool part = false) {
        waitFor(text, part);
        once([text, part](ScriptedWindow& w) { return clickText(w, text, part); });
    }
    void press(const std::string& keys) {
        once([keys](ScriptedWindow&) { return uitest::keys(keys); });
    }
    void pumps(const int count) {
        for (int i = 0; i < count; ++i) once([](ScriptedWindow&) { return uitest::nothing(); });
    }
    void check(std::function<void(ScriptedWindow&)> check) {
        once([check = std::move(check)](ScriptedWindow& w) {
            check(w);
            return uitest::nothing();
        });
    }
    int run() {
        const int result = runApp(settings_);
        EXPECT_FALSE(window_.timedOut) << "timed out at: " << window_.timedOutAt << "\n" << window_.dump();
        return result;
    }
    // Start and Stop are one button at the bar's right end: Start while stopped, Stop while a session runs.
    [[nodiscard]] float startX() const { return window_.width() - 4 - 68; }
    [[nodiscard]] float barY() const { return window_.height() - 28 + 4 + 8; }
    ui::WindowInput clickStart() const { return uitest::click(startX() + 10, barY()); }
    ui::WindowInput clickStop() const { return uitest::click(startX() + 10, barY()); }

    std::unique_ptr<UserFolders> folders_;
    std::filesystem::path root_;
    AppSettings settings_;
    ScriptedWindow window_;
};

}  // namespace wheelbri::service

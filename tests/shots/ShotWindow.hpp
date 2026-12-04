// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The docs' screenshot runner's window (wheelbri_doc_shots, Windows only): the app draws into a real Win32 window
// (UiWindowWin32.cpp, its openWindow renamed openRealWindow in RealWindow.cpp, so UiFakes.cpp's stand-in still opens
// this one) and into the test's ScriptedWindow, which answers pump() from the scene's script and keeps the texts the
// script clicks on. The real window's own input (the mouse over it, keys) is dropped: only the script drives the app.

#include "UiWindow.hpp"
#include "ui/UiFakes.hpp"

#include <filesystem>
#include <functional>
#include <memory>
#include <string>

namespace wheelbri::service::ui {

// UiWindowWin32.cpp's openWindow, renamed for this program (tests/CMakeLists.txt).
[[nodiscard]] std::unique_ptr<UiWindow> openRealWindow(const std::string& title, int logicalWidth, int logicalHeight,
                                                       int windowWidth, int windowHeight, std::string& error);

}  // namespace wheelbri::service::ui

namespace wheelbri::service::shots {

// How the real window is sized for a shot.
enum class Layout {
    Single,      // the app's own window at 100 % display scale: the design x 1.3 (App.cpp kWindowWidth), any scale
    Maximised,   // maximised on its screen (side by side)
};

class TeeWindow final : public ui::UiWindow {
public:
    TeeWindow(uitest::ScriptedWindow& script, std::unique_ptr<ui::UiWindow> real);

    // Sizes the real window (from the next pump()).
    void layout(Layout layout);
    // Writes the next frame shown to `png` (after its present()); `done` gets "" or what failed.
    void captureNext(std::filesystem::path png, std::function<void(const std::string&)> done);

    ui::WindowInput pump() override;
    [[nodiscard]] bool visible() const override { return real_->visible(); }
    void begin(ui::Colour background) override;
    void fill(float x, float y, float w, float h, ui::Colour colour) override;
    void outline(float x, float y, float w, float h, ui::Colour colour) override;
    void text(float x, float y, std::string_view value, ui::Colour colour) override;
    void heading(float x, float y, std::string_view value, ui::Colour colour) override;
    void present() override;
    [[nodiscard]] float pixelSize() const override { return real_->pixelSize(); }
    bool openFolder(const std::filesystem::path& folder, std::string& error) override {
        return script_.openFolder(folder, error);
    }
    bool pickFolder(const std::string& title, std::filesystem::path& folder, std::string& error) override {
        return script_.pickFolder(title, folder, error);
    }
    bool notify(const std::string& title, const std::string& text) override { return script_.notify(title, text); }
    [[nodiscard]] std::string describe() const override { return real_->describe(); }

private:
    void sync();   // the canvas, the origin and the pages of the design: the real window's, the script's the same

    uitest::ScriptedWindow& script_;
    std::unique_ptr<ui::UiWindow> real_;
    void* hwnd_ = nullptr;   // the real window's HWND (found by its class in this process)
    bool resize_ = false;
    Layout layout_ = Layout::Single;
    std::filesystem::path capturePng_;
    std::function<void(const std::string&)> captureDone_;
};

}  // namespace wheelbri::service::shots

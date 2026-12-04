// SPDX-License-Identifier: GPL-3.0-or-later
#include "ShotWindow.hpp"

#include "MappingView.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cmath>
#include <utility>

namespace wheelbri::service::shots {

namespace {

// The app's own window at 100 % display scale (App.cpp: kWindowWidth, kWindowHeight).
constexpr int kClientWidth = static_cast<int>(static_cast<float>(MappingView::kWidth) * 1.3F);
constexpr int kClientHeight = static_cast<int>(static_cast<float>(MappingView::kHeight) * 1.3F);

struct Search {
    DWORD process;
    HWND found;
};

// This process's window of class wheelbri-ui (not a WheelBri running on this PC: its title is the same).
HWND findOwnWindow() {
    Search search{GetCurrentProcessId(), nullptr};
    EnumWindows(
        [](HWND hwnd, LPARAM data) -> BOOL {
            auto* s = reinterpret_cast<Search*>(data);
            DWORD process = 0;
            GetWindowThreadProcessId(hwnd, &process);
            wchar_t name[32] = {};
            GetClassNameW(hwnd, name, 32);
            if (process == s->process && lstrcmpW(name, L"wheelbri-ui") == 0) {
                s->found = hwnd;
                return FALSE;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&search));
    return search.found;
}

}  // namespace

TeeWindow::TeeWindow(uitest::ScriptedWindow& script, std::unique_ptr<ui::UiWindow> real)
    : script_(script), real_(std::move(real)) {
    hwnd_ = findOwnWindow();
    resize_ = true;
    sync();
}

void TeeWindow::layout(const Layout layout) {
    layout_ = layout;
    resize_ = true;
}

void TeeWindow::captureNext(std::filesystem::path png, std::function<void(const std::string&)> done) {
    capturePng_ = std::move(png);
    captureDone_ = std::move(done);
}

ui::WindowInput TeeWindow::pump() {
    auto* const hwnd = static_cast<HWND>(hwnd_);
    if (resize_ && hwnd != nullptr) {
        resize_ = false;
        if (layout_ == Layout::Maximised) {
            ShowWindow(hwnd, SW_MAXIMIZE);
        } else {
            ShowWindow(hwnd, SW_RESTORE);
            RECT outer{0, 0, kClientWidth, kClientHeight};
            const auto style = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_STYLE));
            const auto exStyle = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_EXSTYLE));
            AdjustWindowRectEx(&outer, style, FALSE, exStyle);
            SetWindowPos(hwnd, nullptr, 0, 0, outer.right - outer.left, outer.bottom - outer.top,
                         SWP_NOZORDER | SWP_NOMOVE | SWP_NOACTIVATE);
        }
    }
    real_->setDesignColumns(designColumns());
    (void)real_->pump();   // the window's messages; its own input is not the script's
    sync();
    return script_.pump();
}

void TeeWindow::sync() {
    canvasWidth_ = real_->width();
    canvasHeight_ = real_->height();
    script_.setSize(canvasWidth_, canvasHeight_);
    script_.setDesignColumns(designColumns());
}

void TeeWindow::begin(const ui::Colour background) {
    real_->setDesignColumns(designColumns());
    real_->begin(background);
    sync();
    script_.setOrigin(originX_, originY_);
    script_.begin(background);
}

void TeeWindow::fill(const float x, const float y, const float w, const float h, const ui::Colour colour) {
    real_->setOrigin(originX_, originY_);
    script_.setOrigin(originX_, originY_);
    real_->fill(x, y, w, h, colour);
    script_.fill(x, y, w, h, colour);
}

void TeeWindow::outline(const float x, const float y, const float w, const float h, const ui::Colour colour) {
    real_->setOrigin(originX_, originY_);
    script_.setOrigin(originX_, originY_);
    real_->outline(x, y, w, h, colour);
    script_.outline(x, y, w, h, colour);
}

void TeeWindow::text(const float x, const float y, const std::string_view value, const ui::Colour colour) {
    real_->setOrigin(originX_, originY_);
    script_.setOrigin(originX_, originY_);
    real_->text(x, y, value, colour);
    script_.text(x, y, value, colour);
}

void TeeWindow::heading(const float x, const float y, const std::string_view value, const ui::Colour colour) {
    real_->setOrigin(originX_, originY_);
    script_.setOrigin(originX_, originY_);
    real_->heading(x, y, value, colour);
    script_.heading(x, y, value, colour);
}

void TeeWindow::present() {
    real_->present();
    script_.present();
    if (!captureDone_) return;
    std::string error;
    if (!real_->capture(capturePng_, error) && error.empty()) error = "capture failed";
    auto done = std::move(captureDone_);
    captureDone_ = nullptr;
    done(error);
}

}  // namespace wheelbri::service::shots

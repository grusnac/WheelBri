// SPDX-License-Identifier: GPL-3.0-or-later
// The app's Win32 window as it is, its openWindow named openRealWindow (ShotWindow.hpp), so this program links it next
// to UiFakes.cpp's ui::openWindow, which hands the app the screenshot runner's TeeWindow around it.
#define openWindow openRealWindow
#include "UiWindowWin32.cpp"

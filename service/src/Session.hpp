// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// One session of wheelbri-service: the rig read, mapped and published to the game (shim, virtual wheel), the game's
// force feedback played, until Stop. The app (wheelbri.exe) and the command line service (wheelbri-service.exe) run
// it; main.cpp only parses the command line and starts the one or the other.

#include "App.hpp"
#include "AppCommandLine.hpp"
#include "SessionUi.hpp"

#include "wheelbri/EmulatorConfig.hpp"
#include "wheelbri/ShimGames.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace wheelbri::service {

class SessionSystem;

// The command line's options (parseOptions, main.cpp); the app sets its own for each Start (appSession).
struct SessionOptions {
    std::string configPath;
    // The app, started on WheelBri's default mapping: the user's own mapping file for the target, which the Mapping
    // tab makes at the first change; the session follows it from then on (runLoop). Empty otherwise.
    std::string followPath;
    // The app's Start: its Order and TrueForce choices win over the file, at Start and when the session reads it again.
    bool appStart = false;
    bool list = false;
    bool mappedAccessories = false;             // --mapped-accessories: print them and exit (wheelbri.sh)
    bool print = false;
    bool ui = false;
    bool ffbTest = false;
    std::string oldFiles;                       // --old-files: overrides [retention] old_files
    std::string logLevel;                       // --log-level: overrides [logging] level (wheelbri.sh)
    std::string stopFile;                       // --stop-file: stop when this file appears
    bool virtualDevice = false;                   // --virtual-wheel: our own driver's G920 (driver/)
    bool uhid = false;                          // Linux --virtual-wheel: wheelbri-uhid's G920 (tools/uhid)
    bool virtualWheelOutside = false;           // --virtual-wheel-outside: wheelbri.sh runs wheelbri-uhid itself
    bool hide = true;                           // --no-hide: leave the real wheel visible to games
    bool unhide = false;                        // --unhide: make the real wheel visible again and exit
    bool prepareHide = false;                   // --prepare-hide: put the hide filter on the saved rig's devices, exit
    bool app = false;                           // --app: the window with Start / Stop (always in wheelbri.exe)
    bool noVirtualDevice = false;                 // --no-virtual-wheel: the app without its virtual wheel
    bool checkOptions = false;                  // --check-options: check the Target's options and exit
    bool targetDefaults = false;                // --target-defaults: the ones left out are defaults, not the config's
    std::optional<AppLaunch> launch;            // wheelbri-service's Target options, over the config each time it is read
    bool telemetryTab = false;                  // --telemetry-tab: show the Telemetry tab (hidden otherwise)
    bool ffbTab = false;                        // --ffb-tab: show the Force feedback tab (hidden otherwise)
    // What the session asks of the computer (SessionSystem.hpp); null: the computer itself (realSessionSystem). The UI
    // tests set a stand-in; it must outlive the session.
    SessionSystem* system = nullptr;
};

struct LoadedConfig {
    EmulatorConfig config;
    std::vector<std::string> problems;
    bool fileMissing = false;
    std::string text;                           // the file as read, copied into telemetry headers
    std::vector<std::string> warnings;          // settings ignored on purpose (logged once logging is up)
    std::vector<std::string> notes;             // what the rig changed (its dead zones), logged at info
};

// The config at options.configPath with the active Rig applied, as a session runs it. Runs before logging is up:
// problems and warnings are collected, not logged.
[[nodiscard]] LoadedConfig loadForRun(const SessionOptions& options);
// The folder of the log file the config names (the default log file's when it names none).
[[nodiscard]] std::filesystem::path logFolderOf(const EmulatorConfig& config);
// WheelBri's own dinput8.dll, 64-bit and 32-bit, next to the program or in the build tree; each empty when not built.
[[nodiscard]] ShimSources shimDllPaths();

// Runs one session until it is asked to stop (blocking); returns its exit code. `host`: the window, or null.
int runSession(const SessionOptions& options, const LoadedConfig& loaded, bool logFileOk, UiHost* host);
// The app's Start (AppSettings::runSession): `base` with the Mapping tab's config, Mode, Order and TrueForce; every
// Start after the first in log files of its own.
[[nodiscard]] decltype(AppSettings::runSession) appSession(SessionOptions base, bool logFileOk);

// Stop pressed, Ctrl+C, a signal or the stop file: the running session (or its waits) ends cleanly.
void requestStop();
// Clears that request before the next Start.
void clearStop();
// A session is between its start and the end of its clean-up.
[[nodiscard]] bool sessionActive();

}  // namespace wheelbri::service

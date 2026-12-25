// SPDX-License-Identifier: GPL-3.0-or-later
// wheelbri-service: reads the physical wheel, maps it and publishes the emulated wheel's state
// to the in-game shim over UDP loopback, plays the game's force feedback on the wheel, and records
// telemetry of both directions for later tuning.

#include "App.hpp"
#include "AppCommandLine.hpp"
#include "AppLogLevel.hpp"
#include "ConfigPicker.hpp"
#include "HelperProbe.hpp"
#include "MappingView.hpp"
#include "Platform.hpp"
#include "Privileged.hpp"
#include "ServiceLogging.hpp"
#include "Session.hpp"
#include "SessionUi.hpp"
#include "VirtualWheelDevice.hpp"

#include "wheelbri/ConfigLibrary.hpp"
#include "wheelbri/DeviceProfile.hpp"
#include "wheelbri/HidWheelDevice.hpp"
#include "wheelbri/StartNeeds.hpp"
#include "wheelbri/Logging.hpp"
#include "wheelbri/Retention.hpp"

#include <cstdio>
#include <exception>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

using wheelbri::logging::Logger;
namespace platform = wheelbri::service::platform;

using Options = wheelbri::service::SessionOptions;
using wheelbri::service::LoadedConfig;
using wheelbri::service::loadForRun;
using wheelbri::service::logFolderOf;
using wheelbri::service::runSession;
using wheelbri::service::shimDllPaths;

const Logger& log() {
    static const Logger logger = wheelbri::logging::get("service");
    return logger;
}

void printUsage() {
    std::puts(
        "usage: wheelbri-service [--config FILE] [--list] [--mapped-accessories] [--print] [--ui] [--ffb-test]\n"
        "                        [--old-files ACTION] [--log-level LEVEL]\n"
        "                        [--stop-file FILE] [--virtual-wheel [--no-hide]] [--virtual-wheel-outside]\n"
        "                        [--unhide] [--prepare-hide]\n"
        "                        [--app [--no-virtual-wheel]] [--telemetry-tab] [--ffb-tab]\n"
        "  --config FILE  INI configuration (see config/g920.ini)\n"
        "  --list         list joysticks and exit\n"
        "  --mapped-accessories\n"
        "                 print the target's accessories the mapping uses (\"TH8A,TSS\"; empty: none) and exit\n"
        "  --print        show live raw and mapped values\n"
        "  --ui           open a window showing how every axis and button maps to the emulated wheel\n"
        "  --ffb-test     play a short, gentle force feedback sequence on the wheel and exit\n"
        "  --stop-file FILE  stop cleanly when FILE appears (it is deleted then; also at start)\n"
        "  --virtual-wheel while running, a virtual wheel for every game (the config's target_profile: G25,\n"
        "                 G27, G920 or G923) through wheelbri's own driver\n"
        "                 (driver\\install-driver.ps1 once; Administrator; not with the shim);\n"
        "                 the real wheel is hidden from games meanwhile by wheelbri's own filter\n"
        "                 (driver\\hide\\install-hide.ps1 once), unless --no-hide.\n"
        "                 Linux: starts wheelbri-uhid (install-udev-rules.sh once); the game's launch\n"
        "                 options hide the rig (scripts/linux/wheelbri.sh)\n"
        "  --virtual-wheel-outside\n"
        "                 another program runs the virtual wheel (wheelbri.sh starts wheelbri-uhid itself): the\n"
        "                 pedals go out as for --virtual-wheel (game profiles applied), nothing started or hidden\n"
        "  --unhide       after a crash: make the real wheel visible to games again and exit\n"
        "  --prepare-hide put the hide filter on the saved rig's devices and exit (the installer; Administrator)\n"
        "  --app --target TARGET --mode virtual|shim\n"
        "                 a window with Start / Stop instead of running at once (what wheelbri does);\n"
        "                 its other options: wheelbri --help\n"
        "  --config FILE --target TARGET --mode virtual|shim [the app's other options]\n"
        "                 the Target's settings for this run, over FILE's (wheelbri.sh)\n"
        "  --target-defaults  with --target: the settings left out are the defaults, not FILE's\n"
        "  --check-options  only say whether those options can be used, and exit (0: yes, 2: no)\n"
        "  --telemetry-tab, --ffb-tab\n"
        "                 show the window's Telemetry / Force feedback tab (hidden without these)\n"
        "  --old-files delete|archive|keep\n"
        "                 logs and telemetry older than [retention] older_than_days (2): delete them (default),\n"
        "                 compress them (7-Zip, xz, zstd, zip or gzip, the best one found) or keep them\n"
        "  --log-level trace|debug|info|warn|error|critical|off\n"
        "                 instead of the config's [logging] level; the config file is not changed\n"
        "logging: [logging] section of the config; per component with SPDLOG_LEVEL, e.g.\n"
        "  SPDLOG_LEVEL=\"info,core.pipeline=trace,service.ffb=debug\"");
}

// `appBuild`: the app, whose problems go where its user sees them (a message box on Windows).
bool parseOptions(const int argc, char** argv, const bool appBuild, Options& options,
                  wheelbri::service::AppLaunchArgs& launch) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (wheelbri::service::takeLaunchOption(argc, argv, i, launch)) continue;
        if (arg == "--check-options") {
            options.checkOptions = true;
        } else if (arg == "--target-defaults") {
            options.targetDefaults = true;
        } else if (arg == "--config" && i + 1 < argc) {
            options.configPath = argv[++i];
        } else if (arg == "--list") {
            options.list = true;
        } else if (arg == "--mapped-accessories") {
            options.mappedAccessories = true;
        } else if (arg == "--print") {
            options.print = true;
        } else if (arg == "--ui") {
            options.ui = true;
        } else if (arg == "--ffb-test") {
            options.ffbTest = true;
        } else if (arg == "--virtual-wheel" || arg == "--virtual-g920") {   // --virtual-g920: its old name
#ifdef _WIN32
            options.virtualDevice = true;
#else
            options.uhid = true;   // Linux: wheelbri-uhid, started and stopped with the session
#endif
        } else if (arg == "--app") {
            options.app = true;
        } else if (arg == "--virtual-wheel-outside") {
            options.virtualWheelOutside = true;
        } else if (arg == "--no-virtual-wheel" || arg == "--no-virtual-g920") {
            options.noVirtualDevice = true;
        } else if (arg == "--telemetry-tab") {
            options.telemetryTab = true;
        } else if (arg == "--ffb-tab") {
            options.ffbTab = true;
        } else if (arg == "--no-hide") {
            options.hide = false;
        } else if (arg == "--unhide") {
            options.unhide = true;
        } else if (arg == "--prepare-hide") {
            options.prepareHide = true;
        } else if (arg == "--stop-file" && i + 1 < argc) {
            options.stopFile = argv[++i];
        } else if (arg == "--old-files" && i + 1 < argc) {
            options.oldFiles = argv[++i];
            if (!wheelbri::parseOldFilesAction(options.oldFiles)) {
                std::fprintf(stderr, "--old-files %s: expected delete, archive or keep\n", options.oldFiles.c_str());
                return false;
            }
        } else if (arg == "--log-level" && i + 1 < argc) {
            options.logLevel = argv[++i];
            if (!wheelbri::logging::isValidLevel(options.logLevel)) {
                std::fprintf(stderr, "--log-level %s: expected trace, debug, info, warn, error, critical or off\n",
                             options.logLevel.c_str());
                return false;
            }
        } else {
            if (appBuild) {
                const bool help = arg == "--help" || arg == "-h";
                wheelbri::service::reportStartupProblem(
                    (help ? std::string() : "unknown option " + arg + ".\n\n") + wheelbri::service::appUsage(), true);
            } else {
                printUsage();
            }
            return false;
        }
    }
    return true;
}

// Logging (once per process), the timer resolution and the start-up banner. Returns whether the log file opened.
bool startProcess(const Options& options, wheelbri::logging::LogConfig logConfig, const bool console) {
    logConfig.console = logConfig.console && console;
    const bool logFileOk = wheelbri::logging::init(logConfig, wheelbri::service::defaultLogFile());
    platform::init();
    wheelbri::service::logStartupBanner(options.configPath);
    return logFileOk;
}

// --mapped-accessories: the target's accessories the config's mapping uses (with its Rig, as Start reads it), one
// line "TH8A,TSS" (empty for none) on stdout for wheelbri.sh, which starts wheelbri-uhid with them. 1: the config
// cannot be used.
int printMappedAccessories(const LoadedConfig& loaded) {
    if (!loaded.problems.empty()) {
        for (const std::string& problem : loaded.problems) std::fprintf(stderr, "config: %s\n", problem.c_str());
        return 1;
    }
    std::string names;
    if (const auto target = wheelbri::makeProfile(loaded.config.targetProfile)) {
        for (const wheelbri::Accessory& accessory : wheelbri::mappedAccessories(*target, loaded.config.mapper)) {
            names += (names.empty() ? "" : ",") + std::string(accessory.name);
        }
    }
    std::puts(names.c_str());
    return 0;
}

// Why the Target's options cannot be laid over the config, or empty. Problems of the config itself are the session's to
// say.
std::string launchProblem(const Options& options, const LoadedConfig& loaded) {
    if (!options.launch) return {};
    if (options.configPath.empty()) return "--target needs --config FILE, a mapping for it.";
    if (loaded.fileMissing || !loaded.problems.empty()) return {};
    // Over another Target's mapping they would mean something else.
    const std::string target = wheelbri::service::ConfigPicker::profileName(options.launch->target);
    if (loaded.config.targetProfile != target) {
        return "--target " + target + ": " + options.configPath + " is a mapping for " + loaded.config.targetProfile +
               ".";
    }
    // --rgt-pedals levers-N with a lever not mapped.
    return options.launch->settings.rgt ? wheelbri::leversProblem(loaded.config) : std::string();
}

// The command line service: one session, with the --ui window when asked for.
int run(const Options& options) {
    const LoadedConfig loaded = loadForRun(options);
    if (const std::string problem = launchProblem(options, loaded); !problem.empty()) {
        wheelbri::service::reportStartupProblem(problem, false);
        return 2;
    }
    if (options.checkOptions) return 0;
    if (options.mappedAccessories) return printMappedAccessories(loaded);
    const bool logFileOk = startProcess(options, loaded.config.logging, true);
    wheelbri::service::shareLogFolder(logFolderOf(loaded.config));
    std::unique_ptr<wheelbri::service::UiHost> window;
    if (options.ui) {
        window = wheelbri::service::makeSessionWindow(options.configPath);
    }
    return runSession(options, loaded, logFileOk, window.get());
}

// The config used when none is given: config/g920.ini (the target's default mapping) next to the program, or one or two
// folders up (build/service/ in the source tree), or under the current folder.
std::string defaultConfigPath() {
    const std::filesystem::path exe = platform::executablePath();
    std::vector<std::filesystem::path> bases;
    if (!exe.empty()) {
        bases = {exe.parent_path(), exe.parent_path().parent_path(), exe.parent_path().parent_path().parent_path()};
    }
    bases.push_back(std::filesystem::current_path());
    for (const auto& base : bases) {
        const std::filesystem::path candidate = base / "config" / "g920.ini";
        std::error_code ec;
        if (std::filesystem::is_regular_file(candidate, ec)) {
            return candidate.lexically_normal().string();
        }
    }
    return {};
}

// The app: Start / Stop instead of a command line. Each Start reads the config again, so edits apply.
int runAppMode(Options options, const std::optional<wheelbri::service::AppLaunch>& launch,
               const bool consoleLogging) {
    // --config wins; then the config picked in the app last time, if it is still there; then the default.
    std::string pickedGone;
    if (options.configPath.empty()) {
        const std::string picked = wheelbri::readConfigSelection(wheelbri::service::appStateFile());
        std::error_code ec;
        if (!picked.empty() && std::filesystem::is_regular_file(picked, ec)) {
            options.configPath = picked;
        } else {
            pickedGone = picked;
            options.configPath = defaultConfigPath();
        }
    }
#ifdef _WIN32
    options.virtualDevice = !options.noVirtualDevice;
#else
    options.uhid = !options.noVirtualDevice;
#endif
    options.print = false;
    const LoadedConfig loaded = loadForRun(options);
    const bool logFileOk = startProcess(options, loaded.config.logging, consoleLogging);
    wheelbri::service::shareLogFolder(logFolderOf(loaded.config));
    // The Logs tab's Level button, remembered (warn the first time): this process now; the shim, the driver and
    // wheelbri-uhid from the session's packets; the helper from its Hellos; the drivers' registry value at each Start
    // and, while a session runs, at once.
    wheelbri::service::AppLogLevel::shared().start(wheelbri::service::appStateFile());
    wheelbri::service::AppLogLevel::shared().addListener([](const wheelbri::LogLevel level) {
        const bool running = wheelbri::service::sessionActive();
        wheelbri::service::HelperProbe::shared().levelChanged(level, running);
        if (running && platform::isElevated()) {
            std::string message;
            if (!wheelbri::service::privileged::writeLogLevel(level, message)) {
                WE_LOG_WARN(log(), "logs: the drivers keep their log level until the next Start: {}", message);
            }
        }
    });

    if (!pickedGone.empty()) {
        WE_LOG_WARN(log(), "the config picked last time is gone ({}): using {}", pickedGone,
                    options.configPath.empty() ? std::string("the built-in defaults") : options.configPath);
    }

    wheelbri::service::AppSettings settings;
    settings.launch = launch;
    if (const std::string builtIn = defaultConfigPath(); !builtIn.empty()) {
        settings.builtInConfigFolder = std::filesystem::path(builtIn).parent_path();
    }
    settings.userConfigFolder = wheelbri::service::userConfigFolder();
    settings.stateFile = wheelbri::service::appStateFile();
    settings.logFolder = logFolderOf(loaded.config);
    settings.devicesFolder = wheelbri::service::deviceLabelsFolder();
    settings.shimDlls = shimDllPaths();
    if (!settings.builtInConfigFolder.empty()) settings.shimSettings = settings.builtInConfigFolder / "wheelbri-shim.ini";
    settings.runSession = wheelbri::service::appSession(options, logFileOk);
    settings.trueForceSdk = [] { return wheelbri::service::trueForceSdkPath(); };
    settings.makerFfbDriver = [](const std::string_view profile) {
        // The G25 and G27: G HUB's older-wheel driver (it drives their classic identity, in the Logitech order).
        if (const wheelbri::VirtualWheel* const classic = wheelbri::classicVirtualWheel(profile)) {
            return wheelbri::service::classicFfbDriverInstalled(*classic);
        }
        const wheelbri::VirtualWheel* const wheel = wheelbri::virtualWheel(profile);
        return wheel != nullptr && wheelbri::service::makerFfbDriverInstalled(*wheel);
    };
    settings.requestStop = [] { wheelbri::service::requestStop(); };
    settings.clearStop = [] { wheelbri::service::clearStop(); };
    return wheelbri::service::runApp(settings);
}

}  // namespace

int main(int argc, char** argv) {
#ifdef WHEELBRI_APP
    constexpr bool kAppBuild = true;   // wheelbri.exe: a window program, no console
#else
    constexpr bool kAppBuild = false;
#endif
    int exitCode = 1;
    try {
        // As Administrator it must not write through a link the user's programs put in its folders (a standard user
        // can only reach what they could reach anyway).
        if (const std::string problem = platform::isElevated() ? wheelbri::service::userFoldersProblem() : std::string();
            !problem.empty()) {
            wheelbri::service::reportStartupProblem(problem, kAppBuild);
            return 1;
        }
        Options options;
        wheelbri::service::AppLaunchArgs launchArgs;
        if (!parseOptions(argc, argv, kAppBuild, options, launchArgs)) {
            return 2;
        }
        const bool app = kAppBuild || options.app;
        // --app is only ever typed; the app itself may also be opened with a click.
        const bool needsTarget = options.checkOptions || options.app || (kAppBuild && platform::startedFromTerminal());
#ifdef _WIN32
        constexpr bool kWindows = true;
#else
        constexpr bool kWindows = false;
#endif
        const wheelbri::service::AppLaunchResult launch = wheelbri::service::parseAppLaunch(
            launchArgs, needsTarget,
            {wheelbri::service::ConfigPicker::virtualDeviceSupported(platform::windowsBuild()), kWindows,
             !wheelbri::service::trueForceSdkPath().empty()},
            app || options.targetDefaults ? wheelbri::service::LeftOut::Default : wheelbri::service::LeftOut::Keep);
        if (!launch.error.empty()) {
            // --check-options: one line, for wheelbri.sh to show.
            wheelbri::service::reportStartupProblem(
                launch.error + (options.checkOptions ? "" : "\n\n" + wheelbri::service::appUsage()), kAppBuild);
            return 2;
        }
        if (!app) options.launch = launch.launch;   // the app's go through its window (AppSettings::launch)
        wheelbri::service::MappingView::setOptionalTabs(options.telemetryTab, options.ffbTab);
        exitCode = app ? runAppMode(options, launch.launch, !kAppBuild) : run(options);
    } catch (const std::exception& e) {
        WE_LOG_CRITICAL(log(), "unhandled exception: {}", e.what());
        if (kAppBuild) wheelbri::service::reportStartupProblem(std::string("stopped by an error: ") + e.what(), true);
    } catch (...) {
        WE_LOG_CRITICAL(log(), "unhandled non-standard exception");
    }
    WE_LOG_INFO(log(), "exit code {}", exitCode);
    // Before the log and the other statics go: a Hello to the helper still running would use them.
    wheelbri::service::HelperProbe::stopShared();
    wheelbri::logging::shutdown();
    return exitCode;
}

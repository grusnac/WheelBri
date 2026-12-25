// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ConfigPicker.hpp"

#include "wheelbri/DeviceProfile.hpp"
#include "wheelbri/EmulatorConfig.hpp"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace wheelbri::service {

// The Target's options on the command line: the app's (wheelbri), and wheelbri-service's for wheelbri.sh. An option
// one Target alone has carries its name (--g25-..., --g923-..., --rgt-..., --tmx-...). Gears, the handbrake and the
// Xbox button have none: they are mapped in the app.
struct LaunchOption {
    enum class Value { None, Optional, Required };
    std::string_view name;
    Value value = Value::Required;
    std::string_view values;    // as the usage shows them ("normal|swapped"); empty: takes none
    std::string_view fallback;  // Optional: what it is without a value; empty: the most the Target's wheel turns
    std::string_view about;
    std::vector<ConfigPicker::Target> targets;   // which have it
};
[[nodiscard]] std::span<const LaunchOption> launchOptions();

// The options as typed: name and value (nullopt: none given), in their order.
struct AppLaunchArgs {
    std::vector<std::pair<std::string, std::optional<std::string>>> given;
    [[nodiscard]] bool any() const { return !given.empty(); }
};
// Takes argv[i] (and its value: `i` moves past it) when it is one of launchOptions(); false when it is not.
[[nodiscard]] bool takeLaunchOption(int argc, const char* const* argv, int& i, AppLaunchArgs& args);

// The settings of a Target that live in its mapping file; nullopt: not the Target's, or as the mapping has it.
struct TargetSettings {
    std::optional<float> steeringRotationDeg;
    std::optional<bool> combinedPedals;
    std::optional<float> centringSpringPercent;
    std::optional<bool> g25Sequential;
    std::optional<bool> tmxPedalsSwapped;
    std::optional<RgtMode> rgt;
};

// What to start with. The app chooses it as its buttons would (kept in app.ini and the mapping as theirs);
// wheelbri-service lays it over its config for that run only (applyLaunch).
struct AppLaunch {
    ConfigPicker::Target target = ConfigPicker::Target::G920;
    ConfigPicker::Way way = ConfigPicker::Way::VirtualDevice;
    std::optional<ButtonOrder> order;   // nullopt: a Target with one order, or as last picked
    bool trueForce = false;             // on only when asked for: left out is off
    TargetSettings settings;
};

// What this PC can do.
struct AppLaunchPc {
    bool virtualAvailable = true;     // ConfigPicker::virtualDeviceSupported
    bool windows = true;              // TrueForce: Windows only
    bool trueForceInstalled = false;  // Logitech's TrueForce SDK
};

struct AppLaunchResult {
    std::optional<AppLaunch> launch;   // nullopt without an error: opened with a click, as last picked
    std::string error;                 // why it does not start, one line for the user
};

// From a command prompt (`commandLine`) the Target and the Mode are always said: a saved pick is never used silently.
// Opened with a click (a shortcut, Explorer) there is nowhere to say them, so none is needed; any option needs both.
// An option left out: with LeftOut::Default its default (the most the wheel turns, separate pedals, no centring spring,
// Logitech's order, H-pattern, clutch, normal), so a command line always means the same, whatever was saved; with
// LeftOut::Keep it stays as the mapping has it.
enum class LeftOut { Default, Keep };
[[nodiscard]] AppLaunchResult parseAppLaunch(const AppLaunchArgs& args, bool commandLine, const AppLaunchPc& pc,
                                             LeftOut leftOut = LeftOut::Default);

// The launch's Target settings and button order over `config`.
void applyLaunch(const AppLaunch& launch, EmulatorConfig& config);

// The app's options, one per line.
[[nodiscard]] std::string appUsage();

}  // namespace wheelbri::service

// SPDX-License-Identifier: GPL-3.0-or-later
#include "AppCommandLine.hpp"

#include "wheelbri/AxisTuning.hpp"
#include "wheelbri/CentringSpring.hpp"
#include "wheelbri/GameRotation.hpp"

#include <algorithm>
#include <cmath>

namespace wheelbri::service {

namespace {

using Target = ConfigPicker::Target;
using Way = ConfigPicker::Way;
using Value = LaunchOption::Value;

constexpr std::string_view kTarget = "--target";
constexpr std::string_view kMode = "--mode";
constexpr std::string_view kRotation = "--steering-rotation";
constexpr std::string_view kOrder = "--button-order";
constexpr std::string_view kCombined = "--combined-pedals";
constexpr std::string_view kSpring = "--centring-spring";
constexpr std::string_view kShifter = "--g25-shifter-mode";
constexpr std::string_view kTrueForce = "--g923-trueforce";
constexpr std::string_view kRgtPedals = "--rgt-pedals";
constexpr std::string_view kTmxPedals = "--tmx-pedals";

const LaunchOption* find(const std::string_view name) {
    const auto options = launchOptions();
    const auto it = std::find_if(options.begin(), options.end(), [&](const auto& o) { return o.name == name; });
    return it != options.end() ? &*it : nullptr;
}

// "the G923", "the G25 and G27", "the G25, G27, RGT and TMX".
std::string namesOf(const std::vector<Target>& targets) {
    std::string names = "the ";
    for (std::size_t i = 0; i < targets.size(); ++i) {
        if (i > 0) names += i + 1 == targets.size() ? " and " : ", ";
        names += ConfigPicker::targetName(targets[i]);
    }
    return names;
}

std::string expected(const std::string_view option, const std::string& value, const std::string& values) {
    return std::string(option) + " " + value + ": expected " + values + ".";
}

// "a|b|c" as "a, b or c".
std::string inWords(const std::string_view values) {
    std::string text(values);
    const std::size_t last = text.rfind('|');
    if (last != std::string::npos) text.replace(last, 1, " or ");
    for (std::size_t at = text.find('|'); at != std::string::npos; at = text.find('|')) text.replace(at, 1, ", ");
    return text;
}

class Reader {
public:
    Reader(const AppLaunchArgs& args, const AppLaunchPc& pc) : args_(args), pc_(pc) {}

    // The first problem, or empty; fills `launch`.
    std::string read(AppLaunch& launch) const {
        if (std::string problem = readTargetAndMode(launch); !problem.empty()) return problem;
        for (const auto& [name, value] : args_.given) {
            if (std::string problem = readOption(name, value, launch); !problem.empty()) return problem;
        }
        return {};
    }

    // The Target's options not given: their defaults, those of an option typed without a value but for the ones that
    // switch something on (the centring spring, combined pedals, TrueForce): off.
    void fillLeftOut(AppLaunch& launch) const {
        for (const LaunchOption& option : launchOptions()) {
            const bool has = std::find(option.targets.begin(), option.targets.end(), launch.target) !=
                             option.targets.end();
            if (!has || given(option.name) != nullptr) continue;
            if (option.name == kSpring) {
                launch.settings.centringSpringPercent = 0.0F;
            } else if (option.name == kCombined) {
                launch.settings.combinedPedals = false;
            } else if (option.name != kTarget && option.name != kMode && option.name != kTrueForce) {
                static_cast<void>(readOption(std::string(option.name), std::nullopt, launch));   // a default fits
            }
        }
    }

private:
    [[nodiscard]] const std::optional<std::string>* given(const std::string_view name) const {
        for (const auto& [option, value] : args_.given) {
            if (option == name) return &value;
        }
        return nullptr;
    }

    std::string readTargetAndMode(AppLaunch& launch) const {
        for (std::size_t i = 0; i < args_.given.size(); ++i) {
            for (std::size_t j = 0; j < i; ++j) {
                if (args_.given[i].first == args_.given[j].first) return args_.given[i].first + " is given twice.";
            }
        }
        const auto* const target = given(kTarget);
        const auto* const mode = given(kMode);
        if (target == nullptr && mode == nullptr) {
            return "Say which wheel and mode to start with: --target and --mode are missing.";
        }
        if (target == nullptr) return "Say which wheel to start with: --target is missing.";
        if (mode == nullptr) return "Say which mode to start with: --mode is missing.";
        for (const auto& [name, value] : args_.given) {
            const LaunchOption* const option = find(name);
            if (option == nullptr) return "unknown option " + name + ".";
            if (option->value == Value::Required && !value) {
                return name + " needs a value: " + inWords(option->values) + ".";
            }
            if (option->value == Value::None && value) return name + " takes no value (given: " + *value + ").";
        }
        const auto parsedTarget = ConfigPicker::parseTarget(**target);
        if (!parsedTarget) return expected(kTarget, **target, inWords(find(kTarget)->values));
        launch.target = *parsedTarget;
        const std::string modeName = mode->value_or(std::string(find(kMode)->fallback));
        const auto way = ConfigPicker::parseWay(modeName);
        if (!way) return expected(kMode, modeName, inWords(find(kMode)->values));
        launch.way = *way;
        if (launch.way == Way::VirtualDevice && !pc_.virtualAvailable) {
            return "--mode virtual needs " + ConfigPicker::windowsName(ConfigPicker::kVirtualDeviceMinBuild) +
                   ": use --mode shim on this PC.";
        }
        return {};
    }

    std::string readOption(const std::string& name, const std::optional<std::string>& typed, AppLaunch& launch) const {
        const LaunchOption& option = *find(name);
        if (std::find(option.targets.begin(), option.targets.end(), launch.target) == option.targets.end()) {
            return name + " is only supported by " + namesOf(option.targets) + ", not the " +
                   ConfigPicker::targetName(launch.target) + ".";
        }
        TargetSettings& settings = launch.settings;
        const float most = maxRotationDeg(ConfigPicker::profileName(launch.target));
        const std::string value =
            typed ? *typed : name == kRotation ? tuning::formatNumber(most) : std::string(option.fallback);
        const std::string wrong = expected(name, value, inWords(option.values));
        if (name == kRotation) {
            const std::optional<float> degrees = tuning::parseNumber(value);
            if (!degrees || !tuning::rotationProblem(*degrees, most).empty()) {
                return expected(name, value,
                                tuning::formatNumber(tuning::kMinRotationDeg) + " to " + tuning::formatNumber(most) +
                                    " degrees for the " + ConfigPicker::targetName(launch.target));
            }
            settings.steeringRotationDeg = *degrees;
        } else if (name == kOrder) {
            if (value != "logitech" && value != "native") return wrong;
            launch.order = value == "native" ? ButtonOrder::Native : ButtonOrder::Driver;
        } else if (name == kCombined) {
            settings.combinedPedals = true;
        } else if (name == kSpring) {
            const std::optional<float> percent = tuning::parseNumber(value);
            if (!percent || !(*percent >= 0.0F && *percent <= kCentringSpringMaxPercent)) {
                return expected(name, value, "0 to 100 percent");
            }
            settings.centringSpringPercent = std::round(*percent);   // whole percent, as the slider
        } else if (name == kShifter) {
            const bool sequential = value == "sequential" || value == "s";
            if (!sequential && value != "h-pattern" && value != "h") {
                return expected(name, value, "sequential (or s) or h-pattern (or h)");
            }
            settings.g25Sequential = sequential;
        } else if (name == kTrueForce) {
            if (!pc_.windows) return name + " works on Windows only.";
            if (launch.way != Way::VirtualDevice) return name + " needs --mode virtual.";
            if (!pc_.trueForceInstalled) {
                return name + " needs Logitech G HUB, which brings Logitech's TrueForce files: install it first.";
            }
            launch.trueForce = true;
        } else if (name == kRgtPedals) {
            if (value == "clutch") {
                settings.rgt = RgtMode{RgtAxes::Five, RgtPedalSet::Clutch};
            } else if (value == "levers-5") {
                settings.rgt = RgtMode{RgtAxes::Five, RgtPedalSet::Levers};
            } else if (value == "levers-3") {
                settings.rgt = RgtMode{RgtAxes::Three, RgtPedalSet::Levers};
            } else if (value == "levers-2") {
                settings.rgt = RgtMode{RgtAxes::Two, RgtPedalSet::Levers};
            } else {
                return wrong;
            }
        } else if (name == kTmxPedals) {
            if (value != "normal" && value != "swapped") return wrong;
            settings.tmxPedalsSwapped = value == "swapped";
        }
        return {};
    }

    const AppLaunchArgs& args_;
    const AppLaunchPc& pc_;
};

}  // namespace

std::span<const LaunchOption> launchOptions() {
    static const std::vector<Target> all{Target::G25, Target::G27, Target::G920,
                                         Target::G923, Target::RGT, Target::TMX};
    static const std::vector<LaunchOption> options{
        {kTarget, Value::Required, "g25|g27|g920|g923|tm_rgt|tm_tmx", "", "the wheel games see (required)", all},
        {kMode, Value::Optional, "virtual|shim", "virtual", "how games see it (required)", all},
        {kRotation, Value::Optional, "DEGREES", "", "90 to 900; the RGT 90 to 270", all},
        {kCombined, Value::None, "", "", "throttle and brake on one axis",
         {Target::G25, Target::G27, Target::G920, Target::G923, Target::TMX}},
        {kSpring, Value::Optional, "0-100", "100", "its strength in percent",
         {Target::G25, Target::G27, Target::RGT, Target::TMX}},
        // Logitech's needs none of Logitech's files: without G HUB Windows' driver plays the force feedback.
        {kOrder, Value::Optional, "logitech|native", "logitech", "the order games see the buttons in",
         {Target::G25, Target::G27}},
        {kShifter, Value::Optional, "h-pattern|sequential", "h-pattern", "or h, s", {Target::G25}},
        {kTrueForce, Value::None, "", "", "TrueForce on; left out: off (Windows, --mode virtual, G HUB)",
         {Target::G923}},
        {kRgtPedals, Value::Optional, "clutch|levers-5|levers-3|levers-2", "clutch",
         "the clutch pedal, or the two levers on 5, 3 or 2 axes", {Target::RGT}},
        {kTmxPedals, Value::Optional, "normal|swapped", "normal", "swapped: throttle and clutch trade places",
         {Target::TMX}},
    };
    return options;
}

bool takeLaunchOption(const int argc, const char* const* const argv, int& i, AppLaunchArgs& args) {
    const std::string name = argv[i];
    if (find(name) == nullptr) return false;
    std::optional<std::string> value;
    // Also for one that takes none: "--combined-pedals off" is refused as that, not as an unknown option "off".
    if (i + 1 < argc && std::string_view(argv[i + 1]).substr(0, 2) != "--") value = argv[++i];
    args.given.emplace_back(name, std::move(value));
    return true;
}

AppLaunchResult parseAppLaunch(const AppLaunchArgs& args, const bool commandLine, const AppLaunchPc& pc,
                               const LeftOut leftOut) {
    AppLaunchResult result;
    if (!commandLine && !args.any()) return result;
    AppLaunch launch;
    const Reader reader(args, pc);
    result.error = reader.read(launch);
    if (!result.error.empty()) return result;
    if (leftOut == LeftOut::Default) reader.fillLeftOut(launch);
    result.launch = launch;
    return result;
}

void applyLaunch(const AppLaunch& launch, EmulatorConfig& config) {
    const TargetSettings& s = launch.settings;
    if (launch.order) config.buttonOrder = *launch.order;
    if (s.steeringRotationDeg) config.mapper.steering.targetRotationDeg = *s.steeringRotationDeg;
    if (s.combinedPedals) config.combinedPedals = *s.combinedPedals;
    if (s.centringSpringPercent) config.centringSpringPercent = *s.centringSpringPercent;
    if (s.g25Sequential) config.g25Sequential = *s.g25Sequential;
    if (s.tmxPedalsSwapped) config.tmxPedalsSwapped = *s.tmxPedalsSwapped;
    if (s.rgt) config.rgt = *s.rgt;
}

std::string appUsage() {
    std::string text = "usage: wheelbri --target TARGET --mode MODE [options]\n";
    for (const LaunchOption& option : launchOptions()) {
        const std::string values(option.values);
        text += "  " + std::string(option.name) +
                (option.value == Value::Optional ? " [" + values + "]" : values.empty() ? "" : " " + values) +
                "\n        " + std::string(option.about);
        if (option.value == Value::Optional) {
            text += "; no value: " + (option.fallback.empty() ? "the most it turns" : std::string(option.fallback));
        }
        if (option.targets.size() < 6) text += " - " + namesOf(option.targets);
        text += "\n";
    }
    text += "Left out: the most the wheel turns, separate pedals, no centring spring, logitech,\n"
            "h-pattern, no TrueForce, clutch, normal. The app keeps them as the Mapping tab's.\n"
            "Example: wheelbri --target g25 --mode virtual --steering-rotation 540";
    return text;
}

}  // namespace wheelbri::service

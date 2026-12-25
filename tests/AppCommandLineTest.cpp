// SPDX-License-Identifier: GPL-3.0-or-later
// The Target's options on the command line (service/src/AppCommandLine.cpp): none is needed, any needs the Target, the
// Mode left out is virtual, each option works for the Targets that have it and is refused, by name, for the others, and
// every value is checked, its bounds included.

#include "AppCommandLine.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace wheelbri::service {
namespace {

using Target = ConfigPicker::Target;
using Way = ConfigPicker::Way;

constexpr AppLaunchPc kPc{true, true, true};   // Windows 11 with G HUB
constexpr Target kTargets[] = {Target::G25, Target::G27, Target::G920, Target::G923, Target::RGT, Target::TMX};

AppLaunchArgs typed(const std::vector<std::string>& words) {
    std::vector<const char*> argv{"wheelbri"};
    for (const std::string& word : words) argv.push_back(word.c_str());
    AppLaunchArgs args;
    const int argc = static_cast<int>(argv.size());
    for (int i = 1; i < argc; ++i) EXPECT_TRUE(takeLaunchOption(argc, argv.data(), i, args)) << argv[i];
    return args;
}
AppLaunchResult launch(const std::string& target, std::vector<std::string> more, const AppLaunchPc& pc = kPc,
                       const std::string& mode = "virtual") {
    more.insert(more.begin(), {"--target", target, "--mode", mode});
    return parseAppLaunch(typed(more), true, pc);
}
TargetSettings settings(const std::string& target, const std::vector<std::string>& more) {
    const AppLaunchResult result = launch(target, more);
    EXPECT_TRUE(result.launch) << result.error;
    return result.launch ? result.launch->settings : TargetSettings{};
}
std::string error(const std::string& target, const std::vector<std::string>& more, const AppLaunchPc& pc = kPc,
                  const std::string& mode = "virtual") {
    const AppLaunchResult result = launch(target, more, pc, mode);
    EXPECT_FALSE(result.launch) << target;
    return result.error;
}

TEST(AppCommandLine, OptionsNeedTheTarget) {
    EXPECT_NE(parseAppLaunch({}, true, kPc).error.find("--target is missing"), std::string::npos);   // --check-options
    EXPECT_NE(parseAppLaunch(typed({"--mode", "shim"}), false, kPc).error.find("--target is missing"),
              std::string::npos);
    EXPECT_NE(parseAppLaunch(typed({"--centring-spring"}), false, kPc).error.find("--target is missing"),
              std::string::npos);
    EXPECT_NE(error("g29", {}).find("expected g25, g27, g920, g923, tm_rgt or tm_tmx"), std::string::npos);
    EXPECT_NE(error("g25", {}, kPc, "uhid").find("expected virtual or shim"), std::string::npos);
}

TEST(AppCommandLine, NoOptionsOpenItAsLastLeft) {
    const AppLaunchResult result = parseAppLaunch({}, false, kPc);
    EXPECT_FALSE(result.launch);
    EXPECT_EQ(result.error, "");
}

TEST(AppCommandLine, TheModeLeftOutIsVirtual) {
    const AppLaunchResult result = parseAppLaunch(typed({"--target", "g25"}), false, kPc);
    ASSERT_TRUE(result.launch) << result.error;
    EXPECT_EQ(result.launch->target, Target::G25);
    EXPECT_EQ(result.launch->way, Way::VirtualDevice);
}

// Left out: the defaults, for the settings the Target has, and nothing for the others.
TEST(AppCommandLine, EveryTargetInBothModesWithTheDefaults) {
    for (const Target target : kTargets) {
        for (const char* mode : {"virtual", "shim"}) {
            const auto result = launch(ConfigPicker::profileName(target), {}, kPc, mode);
            ASSERT_TRUE(result.launch) << result.error;
            EXPECT_EQ(result.launch->target, target);
            EXPECT_EQ(result.launch->way == Way::Shim, std::string(mode) == "shim");
            EXPECT_FALSE(result.launch->trueForce);
            const bool logitechOrders = target == Target::G25 || target == Target::G27;
            const bool rgt = target == Target::RGT;
            const bool tmx = target == Target::TMX;
            const TargetSettings& s = result.launch->settings;
            EXPECT_EQ(s.steeringRotationDeg, rgt ? 270.0F : 900.0F);
            EXPECT_EQ(s.combinedPedals, rgt ? std::nullopt : std::optional(false));
            EXPECT_EQ(s.centringSpringPercent, logitechOrders || rgt || tmx ? std::optional(0.0F) : std::nullopt);
            EXPECT_EQ(result.launch->order, logitechOrders ? std::optional(ButtonOrder::Driver) : std::nullopt);
            EXPECT_EQ(s.g25Sequential, target == Target::G25 ? std::optional(false) : std::nullopt);
            EXPECT_EQ(s.rgt, rgt ? std::optional(RgtMode{RgtAxes::Five, RgtPedalSet::Clutch}) : std::nullopt);
            EXPECT_EQ(s.tmxPedalsSwapped, tmx ? std::optional(false) : std::nullopt);
        }
    }
}

// The agreed table, every Target with every option: taken, or refused naming the Targets that have it.
TEST(AppCommandLine, EveryOptionOnEveryTarget) {
    const std::map<std::string, std::pair<std::vector<std::string>, std::vector<Target>>> table{
        {"--steering-rotation", {{"270"}, {std::begin(kTargets), std::end(kTargets)}}},
        {"--combined-pedals", {{}, {Target::G25, Target::G27, Target::G920, Target::G923, Target::TMX}}},
        {"--centring-spring", {{}, {Target::G25, Target::G27, Target::RGT, Target::TMX}}},
        {"--button-order", {{"native"}, {Target::G25, Target::G27}}},
        {"--g25-shifter-mode", {{"s"}, {Target::G25}}},
        {"--g923-trueforce", {{}, {Target::G923}}},
        {"--rgt-pedals", {{"levers-3"}, {Target::RGT}}},
        {"--tmx-pedals", {{"swapped"}, {Target::TMX}}},
    };
    EXPECT_EQ(launchOptions().size(), table.size() + 2);   // and --target, --mode: a new option gets a row here
    for (const auto& [option, row] : table) {
        for (const Target target : kTargets) {
            std::vector<std::string> words{option};
            words.insert(words.end(), row.first.begin(), row.first.end());
            const AppLaunchResult result = launch(ConfigPicker::profileName(target), words);
            const bool has = std::find(row.second.begin(), row.second.end(), target) != row.second.end();
            EXPECT_EQ(result.launch.has_value(), has) << option << " " << ConfigPicker::targetName(target);
            if (!has) {
                EXPECT_NE(result.error.find(option + " is only supported by the "), std::string::npos) << result.error;
                for (const Target owner : row.second) {
                    EXPECT_NE(result.error.find(ConfigPicker::targetName(owner)), std::string::npos) << result.error;
                }
            }
        }
    }
    EXPECT_EQ(error("g25", {"--g923-trueforce"}), "--g923-trueforce is only supported by the G923, not the G25.");
}

TEST(AppCommandLine, SteeringRotationWithinTheTargetsBounds) {
    for (const Target target : kTargets) {
        const std::string name = ConfigPicker::profileName(target);
        const std::string most = target == Target::RGT ? "270" : "900";
        EXPECT_EQ(settings(name, {"--steering-rotation", "90"}).steeringRotationDeg, 90.0F);
        EXPECT_EQ(settings(name, {"--steering-rotation", most}).steeringRotationDeg, std::stof(most));
        for (const std::string& bad : {std::string("89"), std::to_string(std::stoi(most) + 1), std::string("-90"),
                                       std::string("0"), std::string("wide"), std::string("1e3")}) {
            EXPECT_NE(error(name, {"--steering-rotation", bad}).find("expected 90 to " + most + " degrees"),
                      std::string::npos)
                << name << " " << bad;
        }
    }
}

TEST(AppCommandLine, CentringSpringWithAndWithoutANumber) {
    EXPECT_EQ(settings("g25", {"--centring-spring"}).centringSpringPercent, 100.0F);
    EXPECT_EQ(settings("g25", {"--centring-spring", "--combined-pedals"}).centringSpringPercent, 100.0F);
    EXPECT_EQ(settings("g25", {"--centring-spring", "0"}).centringSpringPercent, 0.0F);
    EXPECT_EQ(settings("g25", {"--centring-spring", "50"}).centringSpringPercent, 50.0F);
    EXPECT_EQ(settings("g25", {"--centring-spring", "100"}).centringSpringPercent, 100.0F);
    for (const char* bad : {"101", "-1", "strong"}) {
        EXPECT_NE(error("g25", {"--centring-spring", bad}).find("expected 0 to 100 percent"), std::string::npos);
    }
}

TEST(AppCommandLine, TheOtherValues) {
    EXPECT_EQ(launch("g27", {"--button-order", "logitech"}).launch->order, ButtonOrder::Driver);
    EXPECT_EQ(launch("g27", {"--button-order", "native"}).launch->order, ButtonOrder::Native);
    EXPECT_NE(error("g27", {"--button-order", "driver"}).find("expected logitech or native"), std::string::npos);
    for (const char* s : {"sequential", "s"}) {
        EXPECT_EQ(settings("g25", {"--g25-shifter-mode", s}).g25Sequential, true);
    }
    for (const char* h : {"h-pattern", "h"}) {
        EXPECT_EQ(settings("g25", {"--g25-shifter-mode", h}).g25Sequential, false);
    }
    EXPECT_NE(error("g25", {"--g25-shifter-mode", "x"}).find("sequential (or s)"), std::string::npos);
    EXPECT_EQ(settings("tm_tmx", {"--tmx-pedals", "swapped"}).tmxPedalsSwapped, true);
    EXPECT_EQ(settings("tm_tmx", {"--tmx-pedals", "normal"}).tmxPedalsSwapped, false);
    EXPECT_EQ(settings("tm_rgt", {"--rgt-pedals", "clutch"}).rgt, (RgtMode{RgtAxes::Five, RgtPedalSet::Clutch}));
    EXPECT_EQ(settings("tm_rgt", {"--rgt-pedals", "levers-5"}).rgt, (RgtMode{RgtAxes::Five, RgtPedalSet::Levers}));
    EXPECT_EQ(settings("tm_rgt", {"--rgt-pedals", "levers-3"}).rgt, (RgtMode{RgtAxes::Three, RgtPedalSet::Levers}));
    EXPECT_EQ(settings("tm_rgt", {"--rgt-pedals", "levers-2"}).rgt, (RgtMode{RgtAxes::Two, RgtPedalSet::Levers}));
    EXPECT_NE(error("tm_rgt", {"--rgt-pedals", "levers"}).find("clutch, levers-5, levers-3 or levers-2"),
              std::string::npos);
}

TEST(AppCommandLine, TogglesTakeNoValueAndNothingTwice) {
    EXPECT_EQ(settings("g25", {"--combined-pedals"}).combinedPedals, true);
    EXPECT_NE(error("g25", {"--combined-pedals", "off"}).find("takes no value"), std::string::npos);
    EXPECT_NE(error("g923", {"--g923-trueforce", "on"}).find("takes no value"), std::string::npos);
    EXPECT_NE(error("g25", {"--combined-pedals", "--combined-pedals"}).find("given twice"), std::string::npos);
    EXPECT_NE(parseAppLaunch(typed({"--target", "--mode"}), true, kPc).error.find("--target needs a value: g25"),
              std::string::npos);
}

// An option typed without its value takes its default; the Target has none.
TEST(AppCommandLine, WithoutAValueTheDefault) {
    const auto mode = parseAppLaunch(typed({"--target", "g25", "--mode"}), true, kPc);
    ASSERT_TRUE(mode.launch) << mode.error;
    EXPECT_EQ(mode.launch->way, Way::VirtualDevice);
    for (const Target target : kTargets) {
        EXPECT_EQ(settings(ConfigPicker::profileName(target), {"--steering-rotation"}).steeringRotationDeg,
                  target == Target::RGT ? 270.0F : 900.0F);
    }
    EXPECT_EQ(launch("g25", {"--button-order"}).launch->order, ButtonOrder::Driver);
    EXPECT_EQ(launch("g25", {"--button-order"}, {true, false, false}).launch->order, ButtonOrder::Driver);   // no G HUB
    EXPECT_EQ(settings("tm_rgt", {"--centring-spring"}).centringSpringPercent, 100.0F);
    EXPECT_EQ(settings("g25", {"--g25-shifter-mode"}).g25Sequential, false);
    EXPECT_EQ(settings("tm_rgt", {"--rgt-pedals"}).rgt, (RgtMode{RgtAxes::Five, RgtPedalSet::Clutch}));
    EXPECT_EQ(settings("tm_tmx", {"--tmx-pedals"}).tmxPedalsSwapped, false);
}

TEST(AppCommandLine, WhatThePcCannotDo) {
    EXPECT_TRUE(launch("g923", {"--g923-trueforce"}).launch->trueForce);
    EXPECT_NE(error("g923", {"--g923-trueforce"}, {true, true, false}).find("Logitech G HUB"), std::string::npos);
    EXPECT_NE(error("g923", {"--g923-trueforce"}, {true, false, false}).find("Windows only"), std::string::npos);
    EXPECT_NE(error("g923", {"--g923-trueforce"}, kPc, "shim").find("needs --mode virtual"), std::string::npos);
    EXPECT_NE(error("g25", {}, {false, true, false}).find("--mode virtual needs Windows 11"), std::string::npos);
    EXPECT_TRUE(launch("g25", {}, {false, true, false}, "shim").launch);
}

TEST(AppCommandLine, LaidOverAConfig) {
    EmulatorConfig saved;
    saved.centringSpringPercent = 50.0F;
    saved.combinedPedals = true;
    const AppLaunchArgs args = typed({"--target", "g25", "--mode", "virtual", "--steering-rotation", "540"});
    EmulatorConfig config = saved;
    applyLaunch(*parseAppLaunch(args, true, kPc, LeftOut::Keep).launch, config);
    EXPECT_EQ(config.mapper.steering.targetRotationDeg, 540.0F);
    EXPECT_EQ(config.centringSpringPercent, 50.0F);   // as saved
    EXPECT_TRUE(config.combinedPedals);
    config = saved;
    applyLaunch(*parseAppLaunch(args, true, kPc, LeftOut::Default).launch, config);
    EXPECT_EQ(config.mapper.steering.targetRotationDeg, 540.0F);
    EXPECT_EQ(config.centringSpringPercent, 0.0F);    // the defaults
    EXPECT_FALSE(config.combinedPedals);
}

TEST(AppCommandLine, TheUsageListsEveryOption) {
    for (const LaunchOption& option : launchOptions()) {
        EXPECT_NE(appUsage().find(std::string(option.name)), std::string::npos) << option.name;
    }
}

}  // namespace
}  // namespace wheelbri::service

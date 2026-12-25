// SPDX-License-Identifier: GPL-3.0-or-later
// The live view and the Logs tab (service/src/MappingView.cpp): every tab drawn from a session's state, the live log
// followed from real files, its scrolling, the scroll bars, word wrap and the level button; the Telemetry and Force
// feedback tabs with a real FfbController.

#include "UiFakes.hpp"

#include "AppLogLevel.hpp"
#include "MappingView.hpp"
#include "PaneWindow.hpp"
#include "UiStyle.hpp"

#include "wheelbri/DeviceProfile.hpp"
#include "wheelbri/EmulatorConfig.hpp"
#include "wheelbri/FfbPacket.hpp"
#include "wheelbri/FfbController.hpp"
#include "wheelbri/FfbGroups.hpp"
#include "wheelbri/IniDocument.hpp"
#include "wheelbri/LocalDate.hpp"
#include "wheelbri/Logging.hpp"

#include <gtest/gtest.h>

#include <optional>

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <thread>

namespace wheelbri::service {
namespace {

using uitest::ScriptedWindow;

// A sink that plays everything (or refuses, `refuse`).
class FakeSink final : public IFfbSink {
public:
    bool refuse = false;
    bool play(std::size_t, const FfbEffect&) override { return !refuse; }
    void stop(std::size_t) override {}
    void stopAll() override {}
};

class LiveView : public ::testing::Test {
protected:
    void SetUp() override {
        dir_ = std::filesystem::temp_directory_path() /
               ("wheelbri-liveview-" + std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()));
        std::filesystem::remove_all(dir_);
        std::filesystem::create_directories(dir_ / "logs");
        profile_ = makeProfile("g920");
        MappingView::setOptionalTabs(false, false);
        MappingView::setEditorTabs(false);
        MappingView::startOnShadow(false);   // the List view (the G920 has a picture too); Shadow tests ask for it
    }
    void TearDown() override {
        MappingView::setOptionalTabs(false, false);
        MappingView::setEditorTabs(false);
        std::error_code ec;
        std::filesystem::remove_all(dir_, ec);
    }

    // A mapping with every kind of source: the wheel's axes, an accessory's, none; buttons from the wheel, from an
    // accessory, none, with a second source; a D-pad from buttons.
    [[nodiscard]] static MapperConfig mapping() {
        MapperConfig mapper;
        mapper.steering.sourceAxis = 0;
        mapper.steering.sourceDevice = 0;
        mapper.throttle.sourceAxis = 1;
        mapper.throttle.sourceDevice = 1;   // an accessory
        mapper.brake.sourceAxis = -1;       // none
        mapper.clutch.sourceAxis = 3;
        mapper.clutch.sourceDevice = 0;
        mapper.sourceAxisLabels[0] = "Wheel";
        for (std::size_t t = 0; t < mapper.buttonMap.size(); ++t) {
            mapper.buttonMap[t] = static_cast<int>(t);
            mapper.buttonDevice[t] = 0;
        }
        mapper.buttonMap[1] = -1;          // B from nothing
        mapper.buttonMap[2] = 7;           // X from the accessory's button 7
        mapper.buttonDevice[2] = 1;
        mapper.buttonMap[3] = 0;           // Y from the same button as A: button 0 reaches two
        mapper.buttonSecondary[0][0].index = 9;   // A also from button 9
        mapper.sourceButtonLabels[0] = "Cross";
        mapper.hatButtons.up = 12;
        mapper.buttonMap[12] = -1;   // button 12 drives only the D-pad
        mapper.hatButtons.devices = {0, 0, 0, 0};
        mapper.hatButtons.right = 4;   // a D-pad direction and a button (target 4) at once
        mapper.hatButtons.down = 70;   // out of range: ignored
        mapper.hatButtons.left = -1;
        return mapper;
    }
    [[nodiscard]] std::unique_ptr<MappingView> makeView(const int axes = 6, const int buttons = 20,
                                                        const MapperConfig& mapper = mapping()) {
        auto view = std::make_unique<MappingView>(window_, "Moza R3 Racing Wheel and Wheelbase", axes, buttons,
                                                  *profile_, mapper);
        FilesDisplay files;
        files.logFolder = dir_ / "logs";
        view->setFiles(files);
        return view;
    }
    void draw(MappingView& view, const RawInputs& inputs = {}, const WheelState& state = {},
              const TargetReport& report = {}, const FfbDisplay& ffb = {}) {
        window_.clearDrawing();
        view.draw(inputs, state, report, ffb);
        window_.finish();
    }
    bool clickOn(MappingView& view, const std::string& value, const bool part = false) {
        const auto at = window_.clickOn(value, part);
        if (!at) return false;
        view.onClick(at->x, at->y);
        return true;
    }
    void writeLog(const std::string& stem, const std::vector<std::string>& lines) const {
        std::ofstream out(dir_ / "logs" / (stem + "-" + localDate(WallClock::now()) + "-01.log"), std::ios::app | std::ios::binary);
        for (const std::string& line : lines) out << line << "\n";
    }
    static std::string spdlogLine(const std::string& level, const std::string& logger, const std::string& message) {
        return "[2026-10-20 23:59:59.999] [" + level + "] [" + logger + "] " + message;
    }

    std::filesystem::path dir_;
    ScriptedWindow window_;
    std::unique_ptr<IDeviceProfile> profile_;
};

// The tabs that exist: Rig, Mapping, Logs; Live and Games in the app; Telemetry and Force feedback only when asked for. Keys
// and clicks switch them; a key for a tab that is not there does nothing.
TEST_F(LiveView, TabsAndKeys) {
    EXPECT_EQ(MappingView::visibleTabs().size(), 3U);
    const float three = MappingView::tabsEnd();
    MappingView::setEditorTabs(true);
    MappingView::setOptionalTabs(true, true);
    EXPECT_EQ(MappingView::visibleTabs().size(), 7U);
    EXPECT_GT(MappingView::tabsEnd(), three);
    MappingView::setOptionalTabs(false, false);
    MappingView::setEditorTabs(false);
    auto view = makeView();
    for (const char key : {'g', 't', 'f'}) {
        view->onKey(key);
        EXPECT_EQ(view->tab(), MappingView::Tab::Mapping);
    }
    view->onKey('l');
    EXPECT_EQ(view->tab(), MappingView::Tab::Logs);
    view->onKey('r');
    EXPECT_EQ(view->tab(), MappingView::Tab::WheelSetup);
    draw(*view);   // the window draws the Rig tab itself: only the tab bar here
    EXPECT_TRUE(window_.has("Rig (R)"));
    EXPECT_FALSE(window_.has("AXES"));
    view->onKey('m');
    MappingView::setEditorTabs(true);
    MappingView::setOptionalTabs(true, true);
    for (const auto& [key, tab] : {std::pair{'g', MappingView::Tab::Games}, std::pair{'t', MappingView::Tab::Telemetry},
                                   std::pair{'f', MappingView::Tab::ForceFeedback}}) {
        view->onKey(key);
        EXPECT_EQ(view->tab(), tab);
    }
    // Clicks on the tab buttons; between them and outside the bar nothing changes.
    draw(*view);
    ASSERT_TRUE(clickOn(*view, "Logs (L)"));
    EXPECT_EQ(view->tab(), MappingView::Tab::Logs);
    view->onClick(9000, window_.height() - 14);   // right of every tab
    EXPECT_EQ(view->tab(), MappingView::Tab::Logs);
    view->drawTabBar();
}

// The Mapping tab: every axis with its source (the wheel's, an accessory's, none), the rig's axes it has and not, the
// D-pad, the target's buttons (from an accessory, two sources; from nothing left out) and the rig's (only the mapped
// ones); the last pressed button and where it went, an unmapped one too.
// The target's buttons by the numbers the game sees: with Logitech driver order from 1 (DiRT Rally 2.0 asks for
// "Button 7", the G25's R Wheel, 6 as named); with the native order the wheel's own HID number, from 0.
TEST_F(LiveView, TargetButtonsShowTheGamesNumbers) {
    profile_ = makeProfile("g25");
    MapperConfig mapper;
    for (std::size_t t = 0; t < mapper.buttonMap.size(); ++t) mapper.buttonMap[t] = -1;
    mapper.buttonMap[6] = 34;   // R Wheel <- the rim's R
    mapper.sourceButtonLabels[34] = "R";
    auto view = makeView(8, 40, mapper);
    view->setTab(MappingView::Tab::Mapping);
    view->showShadow(false);   // the List view (the G25 starts with its Shadow view)
    RawInputs inputs;
    draw(*view, inputs);
    inputs.devices[0].buttons = SourceButtons::fromBits(1ULL << 34);
    draw(*view, inputs);
    EXPECT_TRUE(window_.has("Last pressed: G25 7 R Wheel <- Rig 34 R")) << window_.dump();
    EXPECT_TRUE(window_.has("G25  7 R Wheel  <- Rig 34 R", true)) << window_.dump();
    EXPECT_TRUE(window_.has("G25 button (from 1, as games show it)", true)) << window_.dump();

    auto native = makeView(8, 40, mapper);
    native->setTab(MappingView::Tab::Mapping);
    native->setButtonOrder(ButtonOrder::Native);
    inputs.devices[0].buttons = SourceButtons::fromBits(0);
    draw(*native, inputs);
    inputs.devices[0].buttons = SourceButtons::fromBits(1ULL << 34);
    draw(*native, inputs);
    EXPECT_TRUE(window_.has("Last pressed: G25 6 R Wheel <- Rig 34 R")) << window_.dump();
    EXPECT_TRUE(window_.has("G25  6 R Wheel  <- Rig 34 R", true)) << window_.dump();
    EXPECT_FALSE(window_.has("Red 1", true)) << window_.dump();   // fed by nothing: left out
    EXPECT_TRUE(window_.has("G25 button (native, from 0)", true)) << window_.dump();
}

// --- the Shadow view (ShadowView.cpp) -------------------------------------------------------------------------------

// A shipped config (config/<target>.ini) with a Moza R3 rim mapped as those configs did before from_rig (2026-10-23):
// the rim's numbers written out (`buttons`: target, rig button; every other target unmapped), its labels, no shifter.
MapperConfig mozaRimMapping(const char* target, std::initializer_list<std::pair<int, int>> buttons) {
    std::ifstream in(std::filesystem::path(WHEELBRI_CONFIG_DIR) / (std::string(target) + ".ini"), std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    text << "\n[emulator]\nfrom_rig = false\n[steering]\naxis = 0\n[throttle]\naxis = 2\n[brake]\naxis = 5\n[clutch]\n"
            "axis = 6\n[hat]\nup = 4\nright = 5\ndown = 6\nleft = 7\n[button_labels]\nbutton_0 = A\nbutton_1 = B\n"
            "button_2 = X\nbutton_3 = Y\nbutton_4 = Up\nbutton_5 = Right\nbutton_6 = Down\nbutton_7 = Left\n"
            "button_12 = L paddle\nbutton_13 = R paddle\nbutton_21 = Cam\nbutton_22 = Radio\nbutton_24 = Home\n"
            "button_34 = R\nbutton_35 = Start\n[axis_labels]\naxis_0 = Wheel\naxis_2 = Gas pedal\n"
            "axis_5 = Brake pedal\naxis_6 = Clutch pedal\n[buttons]\n";
    for (int t = 0; t < 32; ++t) {
        int source = kUnmapped;
        for (const auto& [target_, rig] : buttons) {
            if (target_ == t) source = rig;
        }
        text << "target_" << t << " = " << source << "\n";
    }
    return loadEmulatorConfig(IniDocument::parse(text.str()).document).config.mapper;
}

// The G25's: the Moza rim's labels on the G25's buttons (A, B, X, Y on the black diamond), no shifter mapped.
MapperConfig g25Mapping() {
    return mozaRimMapping("g25", {{0, 22}, {1, 37}, {2, 24}, {3, 35}, {4, 13}, {5, 12}, {6, 34}, {7, 21}, {15, 3},
                                  {16, 2}, {17, 0}, {18, 1}});
}

// The G920's (and the G923's first 19): A, B, X, Y the rim's, the paddles, Menu, View, the sticks and Xbox.
MapperConfig g920Mapping(const char* target) {
    return mozaRimMapping(target, {{0, 0}, {1, 1}, {2, 2}, {3, 3}, {4, 13}, {5, 12}, {6, 35}, {7, 22}, {8, 34},
                                   {9, 21}, {10, 37}});
}

bool sameColour(const ui::Colour a, const ui::Colour b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

// A text drawn exactly `value` (not part of a longer one) in `colour`.
bool hasIn(const ScriptedWindow& window, const std::string& value, const ui::Colour colour) {
    for (const auto& t : window.last.texts) {
        if (t.value == value && sameColour(t.colour, colour)) return true;
    }
    return false;
}

// A row of the Shadow view's Pressed now: yours (text colour) and the target's (green) on one line.
bool hasPressedRow(const ScriptedWindow& window, const std::string& yours, const std::string& theirs) {
    for (const auto& a : window.last.texts) {
        if (a.value != yours || !sameColour(a.colour, style::kText)) continue;
        for (const auto& b : window.last.texts) {
            if (b.value == theirs && b.y == a.y && b.x > a.x && sameColour(b.colour, style::kActive)) return true;
        }
    }
    return false;
}

// The G25 starts on its Shadow view (the picture), with the Shadow / List switch in the header; the List view is the
// rig's axes and buttons as before. Clicks and S switch, and the choice holds for the next session's view. Every
// target has a picture.
TEST_F(LiveView, ShadowViewIsTheG25sFirstView) {
    profile_ = makeProfile("g25");
    auto view = makeView(8, 40, g25Mapping());
    view->showShadow(true);
    draw(*view);
    EXPECT_TRUE(view->showingShadow());
    EXPECT_TRUE(window_.has("SHADOW")) << window_.dump();
    EXPECT_TRUE(window_.has("PRESSED NOW"));
    EXPECT_TRUE(window_.has("Shadow"));
    EXPECT_TRUE(window_.has("List"));
    EXPECT_FALSE(window_.has("AXES"));
    EXPECT_GT(window_.last.rects.size(), 500U);   // the shapes, drawn row by row

    ASSERT_TRUE(clickOn(*view, "List"));
    draw(*view);
    EXPECT_FALSE(view->showingShadow());
    EXPECT_TRUE(window_.has("AXES"));
    EXPECT_FALSE(window_.has("PRESSED NOW"));
    auto next = makeView(8, 40, g25Mapping());   // the next session's view: still the list
    EXPECT_FALSE(next->showingShadow());
    view->onKey('s');
    EXPECT_TRUE(view->showingShadow());
    view->onKey('l');   // S only on the Mapping tab
    view->onKey('s');
    EXPECT_TRUE(view->showingShadow());
    view->onKey('m');
    ASSERT_TRUE(clickOn(*view, "Shadow"));
    EXPECT_TRUE(view->showingShadow());

    for (const char* target : {"g25", "g27", "g920", "g923", "tm_rgt", "tm_tmx"}) {
        EXPECT_TRUE(ShadowView::hasPicture(*makeProfile(target))) << target;
    }
}

// Every one of the G25's 19 buttons has its place on the picture: each number the game knows drawn once on a
// button, in either order (driver from 1, native from 0). Beside them the rig's labels (g25.ini's Moza rim), and the
// G25's own names where a control has none: Red 2 (rig 37 has no label), the gears (nothing drives them: faint).
TEST_F(LiveView, ShadowViewHasEveryG25ButtonByTheGamesNumber) {
    profile_ = makeProfile("g25");
    for (const ButtonOrder order : {ButtonOrder::Driver, ButtonOrder::Native}) {
        auto view = makeView(8, 40, g25Mapping());
        view->showShadow(true);
        view->setButtonOrder(order);
        draw(*view);
        for (std::size_t b = 0; b < kG25Buttons; ++b) {
            if (b >= 8 && b <= 14) continue;   // the gears: the gate prints 1.., R, as the TH8A's (their numbers: the list)
            const std::string number = std::to_string(gameButtonNumber(*profile_, order, b));
            int drawn = 0;
            for (const auto& t : window_.last.texts) {
                if (t.value == number && t.y > 60) ++drawn;   // on the picture (not the header's)
            }
            EXPECT_GE(drawn, 1) << "button " << b << " (" << number << ")\n" << window_.dump();
        }
    }
    // The labels beside them.
    for (const char* label : {"Radio", "Home", "Start", "Cam", "R", "L paddle", "R paddle", "Y", "X", "A", "B"}) {
        EXPECT_TRUE(hasIn(window_, label, style::kText)) << label << "\n" << window_.dump();
    }
    EXPECT_TRUE(hasIn(window_, "Red 2", style::kText));   // driven by rig 37, which has no label
    for (const char* gear : {"1", "2", "3", "4", "5", "6", "R"}) {
        EXPECT_TRUE(hasIn(window_, gear, style::kFaint)) << gear;   // nothing drives the gears by default
    }
    EXPECT_TRUE(window_.has("Gear 1, Gear 2", true)) << window_.dump();   // named in "Nothing drives"
    EXPECT_TRUE(window_.has("Gas pedal") && window_.has("Brake pedal") && window_.has("Clutch pedal"));
}

// The RGT's picture: Down and Up printed on the paddles' tabs, + and - by the stick, the game's number on Button 3-8,
// 11 and 12 (the stick's base), "F" on the Force button; the rig's labels beside them; the levers (nothing drives
// them) faint; no "?" left.
TEST_F(LiveView, ShadowViewHasEveryRgtButton) {
    profile_ = makeProfile("tm_rgt");
    auto view = makeView(8, 40, mozaRimMapping("tm_rgt", {{0, 12}, {1, 13}, {2, 3}, {3, 2}, {4, 1}, {5, 0}, {6, 21},
                                                       {7, 22}, {8, 34}, {9, 35}}));
    view->showShadow(true);
    draw(*view);
    EXPECT_TRUE(view->showingShadow());
    const auto onPicture = [&](const std::string& value) {
        int n = 0;
        for (const auto& t : window_.last.texts) n += t.value == value && t.y > 60 ? 1 : 0;
        return n;
    };
    for (const char* print : {"DOWN", "UP", "+", "-"}) EXPECT_EQ(onPicture(print), 1) << print << "\n" << window_.dump();
    for (const std::size_t b : {2, 3, 4, 5, 6, 7, 10, 11}) {
        const std::string number = std::to_string(gameButtonNumber(*profile_, ButtonOrder::Driver, b));
        EXPECT_GE(onPicture(number), 1) << "button " << b << " (" << number << ")\n" << window_.dump();
    }
    EXPECT_EQ(onPicture("F"), 1) << window_.dump();
    EXPECT_EQ(onPicture("Force"), 1) << window_.dump();   // its own name (nothing drives it); no "Force: on" stopped
    EXPECT_EQ(onPicture("Force: on") + onPicture("Force: off"), 0);
    for (const char* label : {"L paddle", "R paddle", "Y", "X", "B", "A", "Cam", "Radio", "R", "Start"}) {
        EXPECT_TRUE(hasIn(window_, label, style::kText)) << label << "\n" << window_.dump();
    }
    EXPECT_TRUE(hasIn(window_, "Left lever", style::kFaint));
    EXPECT_TRUE(hasIn(window_, "Right lever", style::kFaint));
    EXPECT_EQ(onPicture("?"), 0);
}

// Every Target's picture keeps its labels inside its half of the window, the longest ones too: every control named
// with more than the 12 characters a label may have (DeviceLabels::kMaxLabel), every button mapped, the RGT's levers
// also "off: Clutch" (PEDAL SET Clutch). No text starts left of the window or runs into the list
// column (columnX: 600 at the design's 960).
TEST_F(LiveView, ShadowViewLabelsStayInsideThePicture) {
    constexpr float kListColumnX = 600;
    constexpr float kWindowWidth = 960;
    constexpr float kWheelZoneBottom = 400;   // the wheel and its labels; the pedals and units below
    for (const char* target : {"g920", "g923", "g25", "g27", "tm_rgt", "tm_tmx"}) {
        for (const bool leversOff : {false, true}) {
            if (leversOff && std::string(target) != "tm_rgt") continue;
            std::ifstream in(std::filesystem::path(WHEELBRI_CONFIG_DIR) / (std::string(target) + ".ini"),
                             std::ios::binary);
            std::stringstream text;
            text << in.rdbuf();
            text << "\n[emulator]\nfrom_rig = false\n[steering]\naxis = 0\n[throttle]\naxis = 2\n[brake]\naxis = 5\n"
                    "[clutch]\naxis = 6\n[left_lever]\naxis = 3\n[right_lever]\naxis = 4\n[hat]\nup = 36\nright = 37\n"
                    "down = 38\nleft = 39\n[button_labels]\n";
            for (int b = 0; b < 40; ++b) {
                text << "button_" << b << " = Long label button " << (b < 10 ? "0" : "") << b << "\n";
            }
            text << "[axis_labels]\n";
            for (int a = 0; a < 8; ++a) text << "axis_" << a << " = Long label of axis " << a << "\n";
            text << "[buttons]\n";
            for (int t = 0; t < 32; ++t) text << "target_" << t << " = " << t << "\n";
            profile_ = makeProfile(target);
            auto view = makeView(8, 40, loadEmulatorConfig(IniDocument::parse(text.str()).document).config.mapper);
            if (std::string(target) == "tm_rgt") {
                view->setRgtMode(RgtMode{RgtAxes::Five, leversOff ? RgtPedalSet::Clutch : RgtPedalSet::Levers});
            }
            view->showShadow(true);
            draw(*view);
            ASSERT_TRUE(view->showingShadow()) << target;
            for (const auto& t : window_.last.texts) {
                if (t.y <= 60 || t.x >= kListColumnX) continue;   // the header; the list column's own texts
                const float end = t.x + static_cast<float>(t.value.size()) * ui::kCharWidth;
                // Beside the list column: the wheel's part; below it the units may use the whole width.
                const float right = t.y < kWheelZoneBottom ? kListColumnX : kWindowWidth - 4;
                const std::string where = std::string(target) + (leversOff ? " (levers off)" : "") + ": \"" + t.value +
                                          "\" at x " + std::to_string(t.x) + ", y " + std::to_string(t.y);
                EXPECT_GE(t.x, 0.0F) << where;
                EXPECT_LE(end, right) << where;
            }
        }
    }
}

// The TMX's picture: the game's number on every one of its 13 buttons (the base's Xbox button too), Y X A B printed
// over theirs, LB and RB under the lower pods; the rig's labels beside the mapped ones, the TMX's own names beside
// the rest.
TEST_F(LiveView, ShadowViewHasEveryTmxButton) {
    profile_ = makeProfile("tm_tmx");
    auto view = makeView(8, 40, mozaRimMapping("tm_tmx", {{0, 12}, {1, 13}, {2, 3}, {4, 1}, {8, 0}, {9, 2}}));
    view->showShadow(true);
    draw(*view);
    ASSERT_TRUE(view->showingShadow());
    const auto onPicture = [&](const std::string& value) {
        int n = 0;
        for (const auto& t : window_.last.texts) n += t.value == value && t.y > 60 ? 1 : 0;
        return n;
    };
    for (std::size_t b = 0; b < kTmxButtons; ++b) {
        const std::string number = std::to_string(gameButtonNumber(*profile_, ButtonOrder::Driver, b));
        EXPECT_GE(onPicture(number), 1) << "button " << b << " (" << number << ")\n" << window_.dump();
    }
    for (const char* print : {"LB", "RB", "TM"}) EXPECT_GE(onPicture(print), 1) << print << "\n" << window_.dump();
    for (const char* label : {"View", "Menu", "LSB", "RSB", "Xbox"}) {
        EXPECT_TRUE(hasIn(window_, label, style::kFaint)) << label << "\n" << window_.dump();
    }
    EXPECT_TRUE(hasIn(window_, "D-pad", style::kDim));
}

// The TMX's accessories, devices of their own: the TH8A (its 7+1 gate printed 1..7 and R, its - and +) and the TSS
// Handbrake (its lever labelled by what drives it, its travel in percent, its - and +) beside the pedals; Pressed now
// names the TH8A's button by its device and the handbrake as a pedal. The List view: the Handbrake row, the TH8A's
// buttons by its own name and numbers.
TEST_F(LiveView, TmxShowsItsTh8aAndTss) {
    profile_ = makeProfile("tm_tmx");
    MapperConfig mapper = mozaRimMapping("tm_tmx", {{13, 112}, {20, 119}});   // Gear 1, Reverse
    mapper.handbrake.sourceAxis = 3;
    mapper.sourceAxisLabels[3] = "Hand";
    auto view = makeView(8, 40, mapper);
    view->showShadow(true);
    WheelState state;
    state.handbrake = 0.5F;
    state.buttons = 1U << kTmxTh8aFirst;
    TargetReport report;
    report.buttons = 1U << kTmxTh8aFirst;
    draw(*view, {}, state, report);
    ASSERT_TRUE(view->showingShadow());
    for (const char* text : {"TH8A", "TSS Handbrake", "R", "-", "+", "Hand", "50%"}) {
        EXPECT_TRUE(window_.has(text)) << text << "\n" << window_.dump();
    }
    EXPECT_TRUE(hasPressedRow(window_, "Hand", "Handbrake 50%")) << window_.dump();
    EXPECT_TRUE(hasPressedRow(window_, "Rig 112", "TH8A 1 Gear 1")) << window_.dump();

    view->setTab(MappingView::Tab::Mapping);
    view->showShadow(false);
    draw(*view, {}, state, report);
    EXPECT_TRUE(window_.has("Handbrake")) << window_.dump();
    EXPECT_TRUE(window_.has("TH8A  1 Gear 1   <- Rig 112", true)) << window_.dump();
    EXPECT_TRUE(window_.has("TH8A  8 Reverse  <- Rig 119", true)) << window_.dump();
}

// An accessory nothing drives is not shown to games: Nothing drives leaves its buttons out (the picture still shows
// them, the TSS's - and + with their own names, as any button nothing drives).
TEST_F(LiveView, TmxUnusedAccessoriesAreNotListed) {
    profile_ = makeProfile("tm_tmx");
    auto view = makeView(8, 40, mozaRimMapping("tm_tmx", {}));
    view->showShadow(true);
    draw(*view);
    EXPECT_TRUE(window_.has("Nothing drives:")) << window_.dump();
    EXPECT_TRUE(window_.has("Xbox", true)) << window_.dump();          // the wheel's own still listed
    for (const char* name : {"Gear 7", "Reverse", "Shifter +", "TSS +,"}) {   // only that list would name them so
        EXPECT_FALSE(window_.has(name, true)) << name << "\n" << window_.dump();
    }
    EXPECT_TRUE(window_.has("TH8A")) << window_.dump();   // the picture is there all the same
}

// The TSS's lever lights from the pivot up by the handbrake's travel, as the pedals do (no bar beside it): nothing
// at rest, a part at half, higher up when pulled fully; its percent green on the base.
TEST_F(LiveView, TssLeverLightsByItsTravel) {
    profile_ = makeProfile("tm_tmx");
    MapperConfig mapper = mozaRimMapping("tm_tmx", {});
    mapper.handbrake.sourceAxis = 3;
    auto view = makeView(8, 40, mapper);
    view->showShadow(true);
    // The highest green row (smallest y) below the title area, or nothing.
    const auto greenTop = [&](const float handbrake) {
        WheelState state;
        state.handbrake = handbrake;
        draw(*view, {}, state);
        std::optional<float> top;
        for (const auto& r : window_.last.rects) {
            if (!r.filled || r.y <= 40 || !sameColour(r.colour, style::kActive)) continue;
            top = top ? std::min(*top, r.y) : r.y;
        }
        return top;
    };
    EXPECT_FALSE(greenTop(0.0F).has_value()) << window_.dump();
    const std::optional<float> half = greenTop(0.5F);
    EXPECT_TRUE(hasIn(window_, "50%", style::kActive)) << window_.dump();
    const std::optional<float> full = greenTop(1.0F);
    ASSERT_TRUE(half.has_value());
    ASSERT_TRUE(full.has_value());
    EXPECT_LT(*full, *half - 30.0F);   // the whole lever is about 160 tall: half lights well short of full
    EXPECT_TRUE(hasIn(window_, "100%", style::kActive));
}

// The RGT's levers: with the pedal set at Levers each tab lights from the bottom by its travel and is labelled by what
// drives it (an unmapped one by its own name, faint); with Clutch the RGT does not report them: both faint, "off: Clutch".
TEST_F(LiveView, ShadowViewLightsRgtLeversByThePedalSet) {
    profile_ = makeProfile("tm_rgt");
    MapperConfig mapper = mozaRimMapping("tm_rgt", {});
    mapper.clutch.sourceAxis = kUnmapped;   // its label ("Clutch pedal") is the left lever's alone
    mapper.leftLever.sourceAxis = 6;
    auto view = makeView(8, 40, mapper);
    view->showShadow(true);
    WheelState state;
    state.leftLever = 0.5F;
    const auto anyGreen = [&] {
        bool green = false;
        for (const auto& r : window_.last.rects) green = green || (r.filled && r.y > 40 && sameColour(r.colour, style::kActive));
        return green;
    };

    view->setRgtMode(RgtMode{RgtAxes::Five, RgtPedalSet::Levers});
    draw(*view, {}, state);
    EXPECT_TRUE(hasIn(window_, "Clutch pedal", style::kActive)) << window_.dump();
    EXPECT_TRUE(hasIn(window_, "Right lever", style::kFaint));
    EXPECT_TRUE(anyGreen());   // nothing else pressed: the left lever's fill
    EXPECT_TRUE(hasPressedRow(window_, "Clutch pedal", "Left lever 50%")) << window_.dump();   // in Pressed now
    EXPECT_TRUE(hasIn(window_, "50%", style::kDark));   // its percent on the lever, as the pedals' on their base
    EXPECT_TRUE(hasIn(window_, "0%", style::kFaint));   // the right lever: nothing drives it

    view->setRgtMode(RgtMode{RgtAxes::Five, RgtPedalSet::Clutch});
    draw(*view, {}, state);
    int off = 0;
    for (const auto& t : window_.last.texts) off += t.value == "off: Clutch" && sameColour(t.colour, style::kFaint) ? 1 : 0;
    EXPECT_EQ(off, 2) << window_.dump();
    EXPECT_FALSE(hasIn(window_, "Clutch pedal", style::kActive));
    EXPECT_FALSE(anyGreen());
    EXPECT_FALSE(window_.has("Left lever 50%"));   // not in Pressed now either
    EXPECT_FALSE(hasIn(window_, "50%", style::kDark));   // no percent on levers the RGT does not report
}

// Every unit beside the pedals has only its name under it (its buttons' labels inside it), the name just under the
// pedals' baseline, and every gate prints its gears as 1.., R (the TH8A's).
TEST_F(LiveView, ShadowViewNamesEachUnitUnderTheBaseline) {
    const auto nameY = [&](const char* name) {
        std::optional<float> y;
        for (const auto& t : window_.last.texts) {
            if (t.value == name) y = t.y;
        }
        return y;
    };
    struct Case {
        const char* target;
        std::vector<const char*> names;
    };
    std::optional<float> first;   // every name at the same height: just under the shared baseline
    for (const Case& c : {Case{"g25", {"G25 Shifter"}}, Case{"g27", {"G27 Shifter"}}, Case{"g920", {"Driving Force Shifter"}},
                          Case{"g923", {"Driving Force Shifter"}}, Case{"tm_rgt", {"Shifter"}},
                          Case{"tm_tmx", {"TH8A", "TSS Handbrake"}}}) {
        profile_ = makeProfile(c.target);
        auto view = makeView(8, 40, mozaRimMapping(c.target, {}));
        view->showShadow(true);
        draw(*view);
        for (const char* name : c.names) {
            const std::optional<float> y = nameY(name);
            ASSERT_TRUE(y.has_value()) << c.target << " " << name << "\n" << window_.dump();
            if (!first) first = y;
            EXPECT_NEAR(*y, *first, 0.5F) << c.target << " " << name;
        }
        if (std::string(c.target) != "tm_rgt") {
            EXPECT_TRUE(window_.has("1") && window_.has("R")) << c.target << "\n" << window_.dump();
        }
    }
}

// Every H gate spaces its prints alike: the engaged gear's print stays clear of the knob (r 11) above a top-row slot
// (gear 3) and under a bottom-row one (gear 4), on the TH8A, the Driving Force Shifter and the G25's gate.
TEST_F(LiveView, GatePrintsClearTheKnob) {
    for (const auto& [target, gear1] : {std::pair{"tm_tmx", 13}, std::pair{"g920", 12}, std::pair{"g25", 8}}) {
        profile_ = makeProfile(target);
        auto view = makeView(8, 40, mozaRimMapping(target, {}));
        view->showShadow(true);
        for (const auto& [gear, up] : {std::pair{2, true}, std::pair{3, false}}) {
            TargetReport report;
            report.buttons = 1U << (gear1 + gear);
            draw(*view, {}, {}, report);
            const std::string print = std::to_string(gear + 1);
            std::vector<float> ys;   // in the gate: the print by the slot and the one on the knob
            for (const auto& t : window_.last.texts) {
                if (t.value == print && t.x >= 420 && t.y >= 370 && sameColour(t.colour, style::kActive)) ys.push_back(t.y);
            }
            ASSERT_EQ(ys.size(), 2U) << target << " gear " << print << "\n" << window_.dump();
            const float apart = std::fabs(ys[0] - ys[1]);
            EXPECT_GE(apart, up ? 17.0F : 18.0F) << target << " gear " << print;
        }
    }
}

// The TSS's lever and what drives it end under the TH8A's top, so the pair reads as one row; its - and + labels sit
// inside its base, above its name.
TEST_F(LiveView, TssStaysUnderTheTh8aTop) {
    profile_ = makeProfile("tm_tmx");
    MapperConfig mapper = mozaRimMapping("tm_tmx", {});
    mapper.handbrake.sourceAxis = 3;
    mapper.sourceAxisLabels[3] = "Moza HB";
    auto view = makeView(8, 40, mapper);
    view->showShadow(true);
    draw(*view);
    float th8aTop = 0;   // its name sits 8 under its 200-tall box
    for (const auto& t : window_.last.texts) {
        if (t.value == "TH8A") th8aTop = t.y - 8.0F - 200.0F;
    }
    ASSERT_GT(th8aTop, 0.0F) << window_.dump();
    bool found = false;
    for (const auto& t : window_.last.texts) {
        if (t.value != "Moza HB") continue;
        found = true;
        EXPECT_GE(t.y, th8aTop) << window_.dump();
    }
    EXPECT_TRUE(found) << window_.dump();
}

// What the game sees pressed lights up: the button (its number dark on green), the D-pad's arm, the pedals' fill by
// how far, the steering arc and degrees; the list on the right says what drives each, yours first.
TEST_F(LiveView, ShadowViewLightsWhatTheGameSees) {
    profile_ = makeProfile("g25");
    MapperConfig mapper = g25Mapping();
    mapper.buttonMap[11] = 4;                        // Gear 4 <- a shifter's button 4 (no label)
    mapper.buttonDevice[11] = 1;
    mapper.steering.targetRotationDeg = 900.0F;
    auto view = makeView(8, 40, mapper);
    std::array<DeviceLabels, MapperConfig::kMaxAccessories> accessories{};
    accessories[0].name = "Shifter";
    accessories[0].vendorId = 0x1234;
    accessories[0].productId = 2;
    view->setAccessories(accessories);
    view->showShadow(true);
    WheelState state;
    state.steering = 120.0F / 450.0F;
    state.brake = 0.85F;
    state.clutch = 1.0F;
    TargetReport report;
    report.buttons = (1U << 5) | (1U << 17) | (1U << 11);   // L Paddle, Blk bottom, Gear 4
    report.hat = 2;                                          // right
    draw(*view, {}, state, report);

    EXPECT_TRUE(hasIn(window_, "6", style::kDark)) << window_.dump();    // L Paddle (driver 6) lit
    EXPECT_TRUE(hasIn(window_, "18", style::kDark));                     // Blk bottom (driver 18) lit
    EXPECT_TRUE(hasIn(window_, "4", style::kActive));                    // Gear 4's print on the knob, as the TH8A's
    EXPECT_TRUE(hasIn(window_, "L paddle", style::kActive));
    EXPECT_TRUE(hasIn(window_, "A", style::kActive));
    EXPECT_TRUE(hasIn(window_, "Right", style::kActive));                // the D-pad's right arm
    EXPECT_TRUE(hasIn(window_, "85%", style::kActive));
    EXPECT_TRUE(hasIn(window_, "100%", style::kActive));
    EXPECT_TRUE(hasIn(window_, "0%", style::kDim));                      // the throttle at rest
    EXPECT_TRUE(window_.has("Wheel +120 deg")) << window_.dump();
    EXPECT_TRUE(window_.has("Steering +120 deg", true));
    EXPECT_TRUE(hasPressedRow(window_, "L paddle", "6 L Paddle")) << window_.dump();
    EXPECT_TRUE(hasPressedRow(window_, "A", "18 Blk bottom"));
    EXPECT_TRUE(hasPressedRow(window_, "Shifter 4", "12 Gear 4"));   // an unlabelled source: its device and number
    EXPECT_TRUE(hasPressedRow(window_, "Right", "Hat right"));
    EXPECT_TRUE(hasPressedRow(window_, "Brake pedal", "Brake 85%"));
    bool green = false;
    for (const auto& r : window_.last.rects) green = green || (r.filled && sameColour(r.colour, style::kActive));
    EXPECT_TRUE(green);

    // Nothing pressed: the list says so, and nothing is green.
    draw(*view);
    EXPECT_TRUE(window_.has("nothing (press a button, a pedal, turn)"));
    for (const auto& r : window_.last.rects) {
        if (r.y > 40) {
            EXPECT_FALSE(sameColour(r.colour, style::kActive)) << r.x << "," << r.y;
        }
    }
}

// The G25's sequential mode (docs/plans/g25-sequential-mode.md): its dial's light reads H, or SEQ in amber; in
// Sequential the gate gives way to a +/- slot with Gear 1 and Gear 2's game numbers (9, 10), Gear 1 lit when pressed;
// in the list Shifter + has Gear 1's number (what the game gets from it in Sequential).
TEST_F(LiveView, ShadowViewShowsTheG25ShifterMode) {
    profile_ = makeProfile("g25");
    const SequentialButtons seq = *profile_->sequentialButtons();
    MapperConfig mapper = g25Mapping();
    mapper.buttonMap[seq.shiftUp] = 13;
    auto view = makeView(8, 40, mapper);
    view->showShadow(true);
    draw(*view);
    EXPECT_TRUE(hasIn(window_, "H", style::kFaint)) << window_.dump();
    EXPECT_FALSE(window_.has("SEQ"));

    view->setSequential(true);
    TargetReport report;
    report.buttons = (1U << kG25FirstGear) | (1U << seq.shiftUp);   // Shifter + held: the game's Gear 1
    draw(*view, {}, WheelState{}, report);
    EXPECT_TRUE(hasIn(window_, "SEQ", style::kCaution)) << window_.dump();
    EXPECT_TRUE(hasIn(window_, "+", style::kActive));
    EXPECT_TRUE(hasIn(window_, "-", style::kDim));
    EXPECT_TRUE(window_.has("9"));
    EXPECT_TRUE(window_.has("10"));
    EXPECT_TRUE(hasPressedRow(window_, "R paddle", "9 Shifter +")) << window_.dump();
}

// The G27 has its own picture: its 23 buttons each by the game's number in either order (the six wheel buttons
// three a side, R / L Wheel 2 and 3 faint: nothing drives them in g27.ini), the shifter without the G25's H knob.
TEST_F(LiveView, ShadowViewHasEveryG27ButtonByTheGamesNumber) {
    profile_ = makeProfile("g27");
    const MapperConfig mapper = mozaRimMapping("g27", {{0, 0}, {1, 1}, {2, 2}, {3, 3}, {4, 13}, {5, 12}, {6, 34},
                                                       {7, 21}, {15, 35}, {16, 22}, {17, 24}, {18, 37}});
    for (const ButtonOrder order : {ButtonOrder::Driver, ButtonOrder::Native}) {
        auto view = makeView(8, 40, mapper);
        view->showShadow(true);
        view->setButtonOrder(order);
        draw(*view);
        ASSERT_TRUE(view->showingShadow());
        for (std::size_t b = 0; b < 23; ++b) {
            if (b >= 8 && b <= 14) continue;   // the gears: the gate prints 1.., R, as the TH8A's (their numbers: the list)
            const std::string number = std::to_string(gameButtonNumber(*profile_, order, b));
            bool drawn = false;
            for (const auto& t : window_.last.texts) drawn = drawn || (t.value == number && t.y > 60);
            EXPECT_TRUE(drawn) << "button " << b << " (" << number << ")\n" << window_.dump();
        }
    }
    for (const char* name : {"R Wheel 2", "L Wheel 2", "R Wheel 3", "L Wheel 3"}) {
        EXPECT_TRUE(hasIn(window_, name, style::kFaint)) << name << "\n" << window_.dump();
    }
    EXPECT_TRUE(hasIn(window_, "Cam", style::kText));       // L Wheel 1 <- the rim's Cam
    EXPECT_TRUE(hasIn(window_, "Start", style::kText));     // Black 1
    EXPECT_FALSE(window_.has("H"));                          // no H / sequential knob on the G27
    EXPECT_TRUE(window_.has("L Wheel 3", true) && window_.has("Gear R, R Wheel 2", true)) << window_.dump();
    bool listed = false;   // the last of "Nothing drives" fits too (the list wraps to four lines)
    for (const auto& t : window_.last.texts) listed = listed || (t.x > 600 && t.value.find("L Wheel 3") != std::string::npos);
    EXPECT_TRUE(listed) << window_.dump();

    // A press lights it: R Wheel 1 (driver 7) dark on green.
    auto view = makeView(8, 40, mapper);
    view->showShadow(true);
    TargetReport report;
    report.buttons = 1U << 6;
    draw(*view, {}, {}, report);
    EXPECT_TRUE(hasIn(window_, "7", style::kDark)) << window_.dump();
    EXPECT_TRUE(hasPressedRow(window_, "R", "7 R Wheel 1")) << window_.dump();
}

// The G920 has its own picture: on each button what the real one has printed there (A B X Y, LSB / RSB, the gears;
// View, Menu and Xbox as symbols), never the game's numbers; beside them the rig's labels (g920.ini's Moza rim), the
// G920's own name where a control has none (Xbox: rig 37 has no label); the Driving Force Shifter's gears faint
// (nothing drives them by default) with no names repeated beside them.
TEST_F(LiveView, ShadowViewShowsTheG920sOwnPrint) {
    const MapperConfig mapper = g920Mapping("g920");
    auto view = makeView(8, 40, mapper);
    view->showShadow(true);
    draw(*view);
    ASSERT_TRUE(view->showingShadow());
    EXPECT_TRUE(window_.has("your labels beside, the G920's own print on the buttons")) << window_.dump();
    EXPECT_TRUE(window_.has("Driving Force Shifter"));
    const auto onPicture = [&](const std::string& value) {
        int n = 0;
        // On the wheel and its labels, not in the Driving Force Shifter (x 426 on, from y 378 down here).
        for (const auto& t : window_.last.texts) n += (t.value == value && t.y > 60 && !(t.x >= 420 && t.y >= 370)) ? 1 : 0;
        return n;
    };
    for (const char* print : {"LSB", "RSB"}) EXPECT_GE(onPicture(print), 1) << print << "\n" << window_.dump();
    for (const char* letter : {"A", "B", "X", "Y"}) EXPECT_GE(onPicture(letter), 2) << letter;   // on it and beside
    EXPECT_TRUE(hasIn(window_, "Y", style::kLetterY)) << window_.dump();   // black buttons, letters in Xbox's colours
    EXPECT_TRUE(hasIn(window_, "LSB", style::kDark));                      // dark print on the light keycap
    for (const char* number : {"7", "8", "9", "10", "11"}) {   // Menu, View, RSB, LSB: no numbers on them; no 11
        EXPECT_EQ(onPicture(number), 0) << number << "\n" << window_.dump();
    }
    for (const char* gear : {"1", "2", "3", "4", "5", "6", "R"}) {
        int faint = 0;
        for (const auto& t : window_.last.texts) faint += (t.value == gear && t.x >= 420 && t.y >= 370 && sameColour(t.colour, style::kFaint)) ? 1 : 0;
        EXPECT_EQ(faint, 1) << gear << "\n" << window_.dump();   // printed by its slot, not repeated beside it
    }
    for (const char* label : {"Cam", "R", "Radio", "Start", "L paddle", "R paddle"}) {
        EXPECT_TRUE(hasIn(window_, label, style::kText)) << label << "\n" << window_.dump();
    }
    EXPECT_TRUE(hasIn(window_, "Xbox", style::kText)) << window_.dump();   // rig 37 drives it, no label: its own
    EXPECT_FALSE(window_.has("Beside a control", true)) << window_.dump();   // no legend under the picture
    EXPECT_FALSE(window_.has("Faint: nothing drives", true));

    // Presses light: A and LSB dark on green, the D-pad's "D-pad", gear 3 on the knob; the list keeps the numbers.
    TargetReport report;
    report.buttons = (1U << 0) | (1U << 9) | (1U << 14);   // A, LSB, Gear 3
    report.hat = 6;                                          // left
    draw(*view, {}, {}, report);
    EXPECT_TRUE(hasIn(window_, "A", style::kDark)) << window_.dump();
    EXPECT_TRUE(hasIn(window_, "LSB", style::kDark));
    EXPECT_TRUE(hasIn(window_, "3", style::kActive));
    EXPECT_TRUE(hasIn(window_, "D-pad", style::kActive));
    EXPECT_TRUE(hasIn(window_, "Cam", style::kActive));
    EXPECT_TRUE(hasPressedRow(window_, "Cam", "10 LSB")) << window_.dump();
    EXPECT_TRUE(hasPressedRow(window_, "A", "1 A"));
}

// The G923 (Xbox and PC) is the G920's picture with its own: the Plus / Minus rocker (+ and - on it) and the dial
// round Enter, each with its label beside the rim (faint: g923.ini maps nothing to them); presses light them.
TEST_F(LiveView, ShadowViewHasTheG923sRockerAndDial) {
    profile_ = makeProfile("g923");
    MapperConfig mapper = g920Mapping("g923");
    auto view = makeView(8, 40, mapper);
    view->showShadow(true);
    draw(*view);
    ASSERT_TRUE(view->showingShadow());
    EXPECT_TRUE(window_.has("your labels beside, the G923's own print on the buttons")) << window_.dump();
    EXPECT_TRUE(window_.has("Driving Force Shifter"));
    for (const char* print : {"+", "-", "LSB", "RSB"}) {
        bool drawn = false;
        for (const auto& t : window_.last.texts) drawn = drawn || (t.value == print && t.y > 60 && !(t.x >= 420 && t.y >= 370));
        EXPECT_TRUE(drawn) << print << "\n" << window_.dump();
    }
    for (const char* name : {"Plus", "Minus", "Dial Right", "Dial Left", "Dial Enter"}) {
        EXPECT_TRUE(hasIn(window_, name, style::kFaint)) << name << "\n" << window_.dump();
    }
    EXPECT_TRUE(hasIn(window_, "Cam", style::kText));   // LSB <- the rim's Cam, as on the G920

    // Plus, Dial Left and Enter pressed: the + dark on green, their names green, green on the dial.
    for (const auto& [target, source] : {std::pair{19, 50}, std::pair{20, 51}, std::pair{22, 52}, std::pair{23, 53}}) {
        mapper.buttonMap[static_cast<std::size_t>(target)] = source;   // rig buttons with no label: the G923's names
        mapper.buttonDevice[static_cast<std::size_t>(target)] = 0;
    }
    auto mapped = makeView(8, 40, mapper);
    mapped->showShadow(true);
    TargetReport report;
    report.buttons = (1U << 19) | (1U << 22) | (1U << 23);
    draw(*mapped, {}, {}, report);
    EXPECT_TRUE(hasIn(window_, "+", style::kDark)) << window_.dump();
    EXPECT_TRUE(hasIn(window_, "-", style::kText));   // Minus: driven now, not pressed
    for (const char* name : {"Plus", "Dial Left", "Dial Enter"}) EXPECT_TRUE(hasIn(window_, name, style::kActive)) << name;
    EXPECT_TRUE(hasIn(window_, "Dial Right", style::kFaint));
}

// The gate's slots sit 32-36 px apart: the rig's gear names show short beside them (Gear 1 as G1, Reverse as R),
// never cut to the same "Gear" on every slot; on the G25's gate and the G920's Driving Force Shifter alike.
TEST_F(LiveView, ShadowViewShortensGearNamesOnTheGate) {
    const std::array<const char*, 7> names = {"Gear 1", "Gear 2", "Gear 3", "Gear 4", "Gear 5", "Gear 6", "Reverse"};
    const std::array<const char*, 7> shown = {"G1", "G2", "G3", "G4", "G5", "G6", "R"};
    for (const auto& [target, gear1] : {std::pair{"g25", std::size_t{8}}, std::pair{"g920", std::size_t{12}}}) {
        profile_ = makeProfile(target);
        MapperConfig mapper = std::string(target) == "g25" ? g25Mapping() : g920Mapping("g920");
        for (std::size_t g = 0; g < names.size(); ++g) {
            const std::size_t button =
                g == 6 ? static_cast<std::size_t>(profile_->gearButton(kReverseGear)) : gear1 + g;
            mapper.buttonMap[button] = static_cast<int>(100 + g);
            mapper.buttonDevice[button] = 0;
            mapper.sourceButtonLabels[100 + g] = names[g];
        }
        auto view = makeView(8, 40, mapper);
        view->showShadow(true);
        draw(*view);
        for (const char* label : shown) {
            EXPECT_TRUE(hasIn(window_, label, style::kText)) << target << " " << label << "\n" << window_.dump();
        }
        EXPECT_FALSE(window_.has("Gear")) << target << "\n" << window_.dump();   // the old cut to 4 characters
    }
}

// The amber mark on the rim follows the steering arc: at full lock left it sits at the arc's left end (150 degrees
// left of the top), not wherever 450 degrees would put it; centred, at the top.
TEST_F(LiveView, ShadowViewRimMarkFollowsTheArc) {
    constexpr float kWheelCx = 276.0F;   // the wheel's centre (ShadowView.cpp kWheelX)
    profile_ = makeProfile("g25");
    MapperConfig mapper = g25Mapping();
    mapper.steering.targetRotationDeg = 900.0F;
    auto view = makeView(8, 40, mapper);
    view->showShadow(true);
    const auto markCentre = [&](const float steering) {
        WheelState state;
        state.steering = steering;
        draw(*view, {}, state);
        float sx = 0;
        float sy = 0;
        float n = 0;
        for (const auto& r : window_.last.rects) {
            if (r.filled && sameColour(r.colour, style::kCaution)) {
                sx += (r.x + r.w / 2) * r.w;
                sy += r.y * r.w;
                n += r.w;
            }
        }
        EXPECT_GT(n, 0.0F);
        return std::pair{sx / n, sy / n};
    };
    const auto [cx0, cy0] = markCentre(0.0F);       // the top: straight above the hub
    const auto [lx, ly] = markCentre(-1.0F);        // full lock left: lower left, 150 degrees round
    const auto [hx, hy] = markCentre(-0.5F);        // half way: 75 degrees left
    EXPECT_NEAR(cx0, kWheelCx, 2.0F);
    EXPECT_LT(lx, kWheelCx - 40.0F);
    EXPECT_GT(ly, cy0 + 150.0F);                    // below the hub's height
    EXPECT_LT(hx, kWheelCx - 80.0F);
    EXPECT_LT(hy, ly);                              // half way is higher up than full lock
}

TEST_F(LiveView, MappingTabShowsEverySource) {
    auto view = makeView();
    std::array<DeviceLabels, MapperConfig::kMaxAccessories> accessories{};
    accessories[0].name = "Pedals";
    accessories[0].vendorId = 0x1234;
    accessories[0].productId = 1;
    accessories[0].buttons[7] = "Clip";
    accessories[1].vendorId = 0x2222;   // no name: its id
    accessories[1].productId = 2;
    view->setAccessories(accessories);
    view->setDevices("virtual G920 on, rig hidden (1 of 1 devices)", false);
    view->setSessionLine("Target G920   Mode Virtual   fixed while running");
    RawInputs inputs;
    inputs.devices[0].axes[0] = 0.5F;
    inputs.devices[0].axes[3] = -0.25F;
    inputs.devices[1].axes[1] = -1.0F;
    WheelState state;
    state.steering = -0.5F;
    state.throttle = 0.4F;
    TargetReport report;
    report.hat = 2;
    report.buttons = 1U;   // A pressed
    draw(*view, inputs, state, report);
    for (const std::string text : {"ax0", "d1.1", "--", "d1 = Pedals, d2 = 2222:0002", "(not on this device)",
                                   "-> steering", "-> clutch", "not used", "-> G920 hat  2", "LIVE",
                                   "Target G920   Mode Virtual   fixed while running",
                                   "Press any button on the wheel to see where it goes."}) {
        EXPECT_TRUE(window_.has(text, true)) << text << "\n" << window_.dump();
    }
    EXPECT_TRUE(window_.has("<- Pedals 7 Clip", true)) << window_.dump();
    EXPECT_TRUE(window_.has("+", true));
    // Only what is mapped: B (fed by nothing) and rig button 19 (reaches nothing) are left out; button 12 (the D-pad
    // only) stays.
    EXPECT_FALSE(window_.has("G920  2 B", true)) << window_.dump();
    EXPECT_FALSE(window_.has("Rig 19", true)) << window_.dump();
    EXPECT_TRUE(window_.has("Rig 12", true)) << window_.dump();
    // Buttons pressed: 0 (two targets), 4 (D-pad right and a target), 12 (D-pad up), 15 (nothing... 15 is target 15).
    inputs.devices[0].buttons = SourceButtons::fromBits(1ULL);
    draw(*view, inputs, state, report);
    EXPECT_TRUE(window_.has("Last pressed: G920 1 A <- Rig 0 Cross  (and others)")) << window_.dump();
    inputs.devices[0].buttons = SourceButtons::fromBits(1ULL | (1ULL << 4));
    draw(*view, inputs, state, report);
    EXPECT_TRUE(window_.has("Last pressed: G920 D-pad right <- Rig 4  (and a button: check [buttons])")) << window_.dump();
    inputs.devices[0].buttons = SourceButtons::fromBits(1ULL << 12);
    draw(*view, inputs, state, report);
    EXPECT_TRUE(window_.has("Last pressed: G920 D-pad up <- Rig 12")) << window_.dump();
    inputs.devices[0].buttons = SourceButtons::fromBits(1ULL << 19);   // target 19 has no name on the G920: not mapped
    draw(*view, inputs, state, report);
    EXPECT_TRUE(window_.has("Last pressed: Rig 19  (not mapped to any G920 button)")) << window_.dump();
    // A warning about the devices, red; no devices: the hint.
    view->setDevices("NOT HIDDEN: Moza R3", true);
    view->setHeaderChars(10);
    view->setShimMode(true);
    draw(*view, inputs, state, report);
    EXPECT_EQ(window_.find("NOT HIDDEN: Moza R3", true)->colour.r, style::kWarning.r);
    view->setDevices("", false);
    view->setSessionLine("");
    draw(*view, inputs, state, report);
    EXPECT_TRUE(window_.has("Move every control and check where it lands.", true));
}

// The accessories' line names each one whole; those past its room are counted, never cut in the middle of a name.
TEST_F(LiveView, AccessoriesPastTheLinesRoomAreCounted) {
    auto view = makeView();
    std::array<DeviceLabels, MapperConfig::kMaxAccessories> accessories{};
    for (std::size_t i = 0; i < accessories.size(); ++i) {
        accessories[i].name = "Accessory " + std::to_string(i + 1) + " long name";
        accessories[i].vendorId = 0x1234;
        accessories[i].productId = static_cast<std::uint16_t>(i + 1);
    }
    view->setAccessories(accessories);
    draw(*view, {}, {}, {});
    std::size_t whole = 0;
    for (std::size_t i = 0; i < accessories.size(); ++i) {
        const std::string number = "d" + std::to_string(i + 1) + " = ";
        if (window_.has(number + accessories[i].name, true)) {
            ++whole;
        } else {
            EXPECT_FALSE(window_.has(number, true)) << number << "cut: " << window_.dump();
        }
    }
    ASSERT_GE(whole, 1U) << window_.dump();
    ASSERT_LT(whole, accessories.size()) << "all fit: the test's names are too short";
    EXPECT_TRUE(window_.has(" +" + std::to_string(accessories.size() - whole) + " more", true)) << window_.dump();
}

// Nothing mapped: both button panels say so.
TEST_F(LiveView, NoButtonMappedSaysSo) {
    MapperConfig none;
    for (std::size_t t = 0; t < none.buttonMap.size(); ++t) none.buttonMap[t] = -1;
    none.hatButtons = {};
    auto view = makeView(6, 20, none);
    draw(*view);
    EXPECT_TRUE(window_.has("(no G920 button is mapped)")) << window_.dump();
    EXPECT_TRUE(window_.has("(no rig button is mapped)")) << window_.dump();
    EXPECT_FALSE(window_.has("<- --", true)) << window_.dump();
}

// A rig button that is only a secondary source (target_N_or) counts as mapped: shown, and where it goes.
TEST_F(LiveView, SecondaryOnlyRigButtonIsMapped) {
    MapperConfig mapper;
    for (std::size_t t = 0; t < mapper.buttonMap.size(); ++t) mapper.buttonMap[t] = -1;
    mapper.hatButtons = {};
    mapper.buttonSecondary[2][0].index = 5;   // X <- Rig 5, as a secondary only
    auto view = makeView(6, 20, mapper);
    RawInputs inputs;
    draw(*view, inputs);
    EXPECT_TRUE(window_.has("Rig 5", true)) << window_.dump();
    EXPECT_TRUE(window_.has("G920  3 X", true)) << window_.dump();
    inputs.devices[0].buttons = SourceButtons::fromBits(1ULL << 5);
    draw(*view, inputs);
    EXPECT_TRUE(window_.has("Last pressed: G920 3 X <- Rig 5")) << window_.dump();
}

// A device with no buttons says so; out-of-range counts are clamped; a wider window has room for longer lines.
TEST_F(LiveView, NoButtonsAndAWideWindow) {
    MapperConfig plain;
    auto view = makeView(99, -3, plain);
    window_.setSize(1600, 1000);
    draw(*view);
    EXPECT_TRUE(window_.has("(the device reports no buttons)")) << window_.dump();
}

// The Logs tab: one row per component (the drivers' Windows only here, left out with the shim), "no log yet",
// a file's size and age; the live log merged from the files, coloured by level; clicking a row opens its folder.
TEST_F(LiveView, LogsTabRowsAndLiveLog) {
    writeLog("wheelbri-shim", {spdlogLine("error", "shim.device", "cannot open the wheel"),
                               spdlogLine("warning", "shim", "a warning"), spdlogLine("debug", "shim.audit", "detail"),
                               spdlogLine("info", "service.averyveryverylongname", "hello"), "a plain line"});
    auto view = makeView();
    view->setTab(MappingView::Tab::Logs);
    FilesDisplay files;
    files.logFolder = dir_ / "logs";
    files.logToFile = false;   // the app's own log: console only
    files.oldFiles = "3 files older than 7 days deleted";
    files.oldFilesFailed = true;
    view->setFiles(files);
    draw(*view);
    // The drivers' rows: in the same folder on Windows (none written yet), not on Linux.
#if defined(_WIN32)
    const std::string driverRow = "no log yet";
    constexpr std::size_t kDriverOpens = 1;   // a click on its row opens the folder
#else
    const std::string driverRow = "Windows only";
    constexpr std::size_t kDriverOpens = 0;   // no folder: nothing to open
#endif
    for (const std::string& text : {std::string("console only (no log file)"), driverRow, std::string("KB, written"),
                                   std::string("cannot open the wheel"), std::string("a plain line"),
                                   std::string("averyveryver."), std::string("old files: 3")}) {
        EXPECT_TRUE(window_.has(text, true)) << text << "\n" << window_.dump();
    }
    EXPECT_EQ(window_.find("cannot open the wheel")->colour.r, style::kWarning.r);
    EXPECT_EQ(window_.find("detail")->colour.r, style::kDim.r);
    EXPECT_EQ(window_.find("old files: ", true)->colour.r, style::kWarning.r);
    // A row opens its folder; one with no folder (a driver's on Linux) logs that there is none; a failure is logged.
    ASSERT_TRUE(clickOn(*view, "Game shim"));
    ASSERT_EQ(window_.opened.size(), 1U);
    ASSERT_TRUE(clickOn(*view, "Wheel driver"));
    EXPECT_EQ(window_.opened.size(), 1U + kDriverOpens);
    window_.openFolderWorks = false;
    view->onKey('o');   // O: the logs folder
    EXPECT_EQ(window_.opened.size(), 2U + kDriverOpens);
    // The shim's session: no driver rows.
    view->setShimMode(true);
    draw(*view);
    EXPECT_FALSE(window_.has("Wheel driver"));
    view->setShimMode(true);   // unchanged: nothing listed again
}

// A folder named like a log file is not one: its row says it cannot be read (it said "0 KB" before the fix, the
// write time's lookup clearing the size's error), and the live log skips it.
TEST_F(LiveView, FolderNamedLikeALog) {
    std::filesystem::create_directories(dir_ / "logs" / ("wheelbri-shim-" + localDate(WallClock::now()) + "-02.log"));
    auto view = makeView();
    view->setTab(MappingView::Tab::Logs);
    FilesDisplay files;
    files.logFolder = dir_ / "logs";
    files.logToFile = false;   // the app's own log is not followed either: nothing to show
    view->setFiles(files);
    draw(*view);
    EXPECT_TRUE(window_.has("Is a directory", true)) << window_.dump();
    EXPECT_FALSE(window_.has("0 KB", true)) << window_.dump();
    EXPECT_TRUE(window_.has("no log lines yet", true)) << window_.dump();
}

// A file's age in seconds, minutes or hours.
TEST_F(LiveView, FileAges) {
    writeLog("wheelbri-shim", {spdlogLine("info", "shim", "old")});
    const auto file = dir_ / "logs" / ("wheelbri-shim-" + localDate(WallClock::now()) + "-01.log");
    for (const auto& [ago, said] : {std::pair<std::chrono::seconds, std::string>{std::chrono::seconds(5 * 60), "5 min ago"},
                                    {std::chrono::seconds(3 * 3600 + 5), "3 h ago"}}) {
        std::filesystem::last_write_time(file, std::filesystem::file_time_type::clock::now() - ago);
        auto view = makeView();
        view->setTab(MappingView::Tab::Logs);
        draw(*view);
        EXPECT_TRUE(window_.has(said, true)) << said << "\n" << window_.dump();
    }
}

// The live log scrolls (keys, wheel), follows new lines at the bottom or holds still while scrolled up, wraps long
// lines (W, or the Wrap button) or scrolls them sideways (Left / Right, Shift + wheel, the sideways bar), and its bars
// are dragged.
TEST_F(LiveView, LiveLogScrollsWrapsAndDrags) {
    std::vector<std::string> lines;
    for (int i = 0; i < 120; ++i) lines.push_back(spdlogLine("info", "service.devices", "line " + std::to_string(i)));
    lines.push_back(spdlogLine("info", "service", "long " + std::string(200, 'x') + " end of the long line"));
    lines.push_back(spdlogLine("info", "service", "words " + [] {
                                   std::string s;
                                   for (int i = 0; i < 40; ++i) s += "word" + std::to_string(i) + " ";
                                   return s;
                               }()));
    writeLog("wheelbri-shim", lines);
    auto view = makeView();
    view->setTab(MappingView::Tab::Logs);
    draw(*view);
    EXPECT_TRUE(window_.has("newest last; wheel or PageUp goes back", true)) << window_.dump();
    for (const char key : {ui::kPageUp, ui::kUp, ui::kHome}) {
        view->onKey(key);
        draw(*view);
    }
    EXPECT_TRUE(window_.has("lines up: End follows the newest", true)) << window_.dump();
    view->onKey(ui::kPageDown);
    view->onKey(ui::kDown);
    view->onScroll(2);
    draw(*view);
    // New lines while scrolled up: the view holds still.
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    writeLog("wheelbri-shim", {spdlogLine("info", "service", "newer line")});
    draw(*view);
    EXPECT_FALSE(window_.has("newer line"));
    view->onKey(ui::kEnd);
    draw(*view);
    EXPECT_TRUE(window_.has("newer line")) << window_.dump();
    // Sideways: Right, Left, the sideways wheel; not on another tab.
    view->onKey(ui::kRight);
    view->onHScroll(3);
    draw(*view);
    view->onKey(ui::kLeft);
    draw(*view);
    // Drag the vertical bar: press on its track, move, release; then on its thumb.
    const float vx = window_.width() - 2 - 8 + 2;
    view->onClick(vx, 400);
    view->onPointer(vx, 300, true);
    draw(*view);
    view->onPointer(vx, 300, false);
    draw(*view);
    view->onClick(vx, 300);
    view->onPointer(vx, 320, true);
    view->onPointer(vx, 320, false);
    // The sideways bar, under the messages.
    const float hy = window_.height() - 34 - 8 - 2 + 2 + 4;
    view->onClick(4 + 35 * 8 + 300, hy);
    view->onPointer(4 + 35 * 8 + 500, hy, true);
    draw(*view);
    view->onClick(4 + 35 * 8 + 2, hy);
    view->onPointer(4 + 35 * 8 + 2, hy, false);
    // Wrap: the long lines on several rows; W again, and the Wrap button.
    view->onKey('w');
    view->onKey(ui::kEnd);
    draw(*view);
    EXPECT_TRUE(window_.has("end of the long line", true)) << window_.dump();
    view->onHScroll(3);   // nothing sideways with wrap
    ASSERT_TRUE(clickOn(*view, "Wrap (W)"));
    draw(*view);
    // The wheel and the bars only on the Logs tab.
    view->setTab(MappingView::Tab::Mapping);
    view->onScroll(1);
    view->onHScroll(1);
    view->onPointer(vx, 300, true);
}

// The level button (V, the app's) steps warn -> info -> debug -> trace -> warn; lit while it writes more than warnings.
TEST_F(LiveView, LevelButton) {
    AppLogLevel::shared().start(dir_ / "app.ini");
    auto view = makeView();
    view->setTab(MappingView::Tab::Logs);
    draw(*view);
    const auto* level = window_.find("Level: ", true);
    ASSERT_NE(level, nullptr) << window_.dump();
    const std::string before = level->value;
    view->onKey('v');
    draw(*view);
    EXPECT_NE(window_.find("Level: ", true)->value, before);
    ASSERT_TRUE(clickOn(*view, "Level: ", true));
    draw(*view);
    // Round to warn again for the other tests.
    while (AppLogLevel::shared().current() != LogLevel::Warn) static_cast<void>(AppLogLevel::shared().next());
}

// The Telemetry tab: the files (recording or not, and why), what is held, and the latest events: buttons pressed
// (mapped, D-pad, nothing) and released, the D-pad, pedals pressed and released with their deepest, effects starting
// and stopping; the first frame only takes what is held then.
TEST_F(LiveView, TelemetryTabEvents) {
    MappingView::setOptionalTabs(true, true);
    auto view = makeView();
    view->setTab(MappingView::Tab::Telemetry);
    FilesDisplay files;
    files.logFolder = dir_ / "logs";
    files.telemetryStatus = "off in the config";
    view->setFiles(files);
    RawInputs inputs;
    inputs.devices[0].buttons = SourceButtons::fromBits(1ULL << 5);   // held when the window opens: not an event
    WheelState state;
    TargetReport report;
    draw(*view, inputs, state, report);
    EXPECT_TRUE(window_.has("not recording   O opens")) << window_.dump();
    EXPECT_TRUE(window_.has("off in the config"));
    EXPECT_TRUE(window_.has("nothing yet: press a button or a pedal"));
    FakeSink sink;
    FfbController controller(sink, FfbSafetyConfig{});
    FfbPacket packet;
    packet.kind = FfbPacket::Kind::SlotState;
    packet.slot = 0;
    packet.playing = true;
    packet.effect.type = FfbEffectType::Constant;
    packet.effect.constantLevel = 0.5F;
    controller.onPacket(packet, 1'000'000);
    controller.update(2'000'000);
    FfbDisplay ffb{&controller, "", false, 3'000'000};
    inputs.devices[0].buttons = SourceButtons::fromBits((1ULL << 0) | (1ULL << 12) | (1ULL << 19));
    report.hat = 0;
    state.throttle = 0.6F;
    draw(*view, inputs, state, report, ffb);
    state.throttle = 0.9F;
    inputs.devices[0].buttons = SourceButtons::fromBits(1ULL << 0);
    report.hat = -1;
    draw(*view, inputs, state, report, ffb);
    state.throttle = 0.0F;
    packet.playing = false;
    controller.onPacket(packet, 4'000'000);
    controller.update(5'000'000);
    draw(*view, inputs, state, report, ffb);
    for (const std::string text : {"Rig 0 Cross pressed -> G920 1 A", "Rig 12 pressed -> G920 D-pad up",
                                   "Rig 19 pressed -> nothing (not mapped)", "Rig 19 released", "G920 D-pad up",
                                   "G920 D-pad centred", "Throttle pressed", "Throttle released (deepest 90%)",
                                   "slot 0 constant starts", "slot 0 constant stops", "Rig 0 Cross"}) {
        EXPECT_TRUE(window_.has(text, true)) << text << "\n" << window_.dump();
    }
    // Recording: the files with their rows; one not there yet has no size; O opens their folder, as does a click.
    TelemetryFiles telemetry;
    telemetry.on = true;
    telemetry.samplesPath = dir_ / "logs" / "telemetry-x.log";
    telemetry.ffbPath = dir_ / "logs" / "ffb-x.log";
    telemetry.rows = 12;
    std::ofstream(telemetry.samplesPath) << "rows";
    view->setTelemetry(telemetry);
    draw(*view, inputs, state, report, ffb);
    EXPECT_TRUE(window_.has("12 rows,", true)) << window_.dump();
    EXPECT_TRUE(window_.has("0 changes"));
    ASSERT_TRUE(clickOn(*view, "Samples"));
    view->onKey('o');
    EXPECT_EQ(window_.opened.size(), 2U);
    EXPECT_EQ(window_.opened.back(), dir_ / "logs");
    // Recording with no ffb file: "-".
    telemetry.ffbPath.clear();
    view->setTelemetry(telemetry);
    draw(*view, inputs, state, report, ffb);
    EXPECT_TRUE(window_.has("-"));
    // More events than fit: the newest shown.
    for (int i = 0; i < 260; ++i) {
        inputs.devices[0].buttons.set(2, !inputs.devices[0].buttons.test(2));
        draw(*view, inputs, state, report, ffb);
    }
}

// The Force feedback tab: no controller (off, or why); a controller with effects playing, stopped, refused, its
// usage and histogram; the watchdog stopping everything.
TEST_F(LiveView, ForceFeedbackTab) {
    MappingView::setOptionalTabs(false, true);
    auto view = makeView();
    view->setTab(MappingView::Tab::ForceFeedback);
    draw(*view);
    EXPECT_TRUE(window_.has("off")) << window_.dump();
    EXPECT_TRUE(window_.has("none yet: start the game and drive"));
    FfbDisplay none;
    none.status = "the wheel has no force feedback";
    draw(*view, {}, {}, {}, none);
    EXPECT_TRUE(window_.has("the wheel has no force feedback"));

    FakeSink sink;
    FfbController controller(sink, FfbSafetyConfig{});
    FfbDisplay ffb{&controller, "", true, 0};
    draw(*view, {}, {}, {}, ffb);
    EXPECT_TRUE(window_.has("no effects from the game yet", true)) << window_.dump();
    EXPECT_TRUE(window_.has("no force feedback played yet", true));
    EXPECT_TRUE(window_.has("last packet from the game never", true));
    std::uint64_t now = 1'000'000;
    const auto send = [&](const std::uint8_t slot, const FfbEffectType type, const bool playing) {
        FfbPacket packet;
        packet.kind = FfbPacket::Kind::SlotState;
        packet.slot = slot;
        packet.playing = playing;
        packet.effect.type = type;
        packet.effect.constantLevel = 0.9F;
        packet.effect.periodic.magnitude = 0.4F;
        packet.effect.periodic.periodMs = 50;
        packet.effect.condition.positiveCoefficient = 0.5F;
        packet.effect.condition.negativeCoefficient = 0.5F;
        packet.effect.condition.positiveSaturation = 1.0F;
        packet.effect.condition.negativeSaturation = 1.0F;
        controller.onPacket(packet, now);
    };
    send(0, FfbEffectType::Constant, true);
    send(1, FfbEffectType::Spring, true);
    send(2, FfbEffectType::Sine, true);
    send(3, FfbEffectType::Damper, false);
    for (int i = 0; i < 50; ++i) {
        now += 5'000'000;
        FfbPacket keep;
        keep.kind = FfbPacket::Kind::KeepAlive;
        controller.onPacket(keep, now);
        controller.update(now);
    }
    ffb.nowNs = now + 2'000'000;
    draw(*view, {}, {}, {}, ffb);
    for (const std::string text : {"level +0.90", "k +0.50/+0.50", "mag 0.40", "3 playing", "ms ago",
                                   "direction inverted", "constant asked", "top "}) {
        EXPECT_TRUE(window_.has(text, true)) << text << "\n" << window_.dump();
    }
    // The game goes silent: the watchdog stops everything.
    now += 2'000'000'000;
    controller.update(now);
    ffb.nowNs = now;
    draw(*view, {}, {}, {}, ffb);
    EXPECT_TRUE(window_.has("game silent for 500 ms", true)) << window_.dump();
    // An effect the wheel refuses: wanted, not playing ("stopped").
    FakeSink refusing;
    refusing.refuse = true;
    FfbController refused(refusing, FfbSafetyConfig{});
    FfbPacket packet;
    packet.kind = FfbPacket::Kind::SlotState;
    packet.playing = true;
    packet.effect.type = FfbEffectType::Constant;
    packet.effect.constantLevel = 0.3F;
    refused.onPacket(packet, 1'000'000);   // wanted, not played yet (no update)
    draw(*view, {}, {}, {}, FfbDisplay{&refused, "", false, 7'000'000});
    EXPECT_TRUE(window_.has("stopped")) << window_.dump();
    // A packet stamped after "now" (clocks apart): no age.
    ffb.nowNs = 0;
    draw(*view, {}, {}, {}, ffb);
}

// The app's tabs (setEditorTabs): Mapping is the editor's (the window draws it), Live right of it is the live page
// (Shadow / List); S goes to Live, and there switches Shadow / List. Without them Mapping is the live page.
TEST_F(LiveView, LiveTabNextToMapping) {
    MappingView::setEditorTabs(true);
    auto view = makeView();
    const std::vector<MappingView::Tab> tabs = MappingView::visibleTabs();
    ASSERT_GE(tabs.size(), 4U);
    EXPECT_EQ(tabs[1], MappingView::Tab::Mapping);
    EXPECT_EQ(tabs[2], MappingView::Tab::Live);
    EXPECT_EQ(tabs[3], MappingView::Tab::Games);
    view->setTab(MappingView::Tab::Mapping);
    draw(*view);
    EXPECT_FALSE(window_.has("LIVE", true));   // the editor's page: the window draws it
    EXPECT_TRUE(window_.has("Live (S)", true));
    view->onKey('s');
    EXPECT_EQ(view->tab(), MappingView::Tab::Live);
    EXPECT_TRUE(view->livePage());
    draw(*view);
    EXPECT_TRUE(window_.has("LIVE", true)) << window_.dump();
    EXPECT_FALSE(view->showingShadow());   // the tests start on List
    view->onKey('s');
    EXPECT_TRUE(view->showingShadow());
    view->onKey('s');
    EXPECT_FALSE(view->showingShadow());
    ASSERT_TRUE(clickOn(*view, "Mapping (M)"));
    EXPECT_EQ(view->tab(), MappingView::Tab::Mapping);
    EXPECT_FALSE(view->livePage());
    MappingView::setEditorTabs(false);
    EXPECT_TRUE(view->livePage());
    const std::vector<MappingView::Tab> without = MappingView::visibleTabs();
    EXPECT_EQ(std::count(without.begin(), without.end(), MappingView::Tab::Live), 0);
}

// The mapping changed while running (UiFrame::mapping): the List view's buttons follow it.
TEST_F(LiveView, NewMappingIsShown) {
    auto view = makeView();
    draw(*view);
    EXPECT_FALSE(window_.has("G920  2 B", true));
    MapperConfig changed = mapping();
    changed.buttonMap[1] = 19;   // B from rig button 19 now
    view->setMapping(changed);
    draw(*view);
    EXPECT_TRUE(window_.has("G920  2 B", true)) << window_.dump();
}

// A pane of the window (the app's side by side): the view draws as if it were the whole window, its width the pane's,
// every draw call moved right by the pane's left edge.
TEST_F(LiveView, PaneWindowMovesTheDrawing) {
    window_.setSize(1920, 748);
    ui::PaneWindow pane(window_);
    EXPECT_FLOAT_EQ(pane.width(), 1920.0F);
    pane.place(960, 960);
    EXPECT_FLOAT_EQ(pane.left(), 960.0F);
    EXPECT_FLOAT_EQ(pane.width(), 960.0F);
    EXPECT_FLOAT_EQ(pane.height(), 748.0F);
    window_.clearDrawing();
    pane.setOrigin(0, 10);
    pane.text(4, 4, "pane", style::kText);
    pane.fill(0, 0, 10, 10, style::kText);
    window_.finish();
    const auto* text = window_.find("pane");
    ASSERT_NE(text, nullptr);
    EXPECT_FLOAT_EQ(text->x, 964.0F);
    EXPECT_FLOAT_EQ(text->y, 14.0F);
    pane.setOrigin(0, 0);
    // A view in it lays out for the pane: its tab bar ends inside it.
    MappingView::setEditorTabs(true);
    auto view = std::make_unique<MappingView>(pane, "Moza R3", 6, 20, *profile_, mapping());
    view->setTab(MappingView::Tab::Live);
    view->setSideBySide(true);
    window_.clearDrawing();
    view->drawLivePage({}, {}, {});
    window_.finish();
    ASSERT_NE(window_.find("LIVE"), nullptr);
    EXPECT_GE(window_.find("LIVE")->x, 960.0F);
    EXPECT_FALSE(window_.has("Logs (L)", true));   // no tab bar: the app draws it across the window
    EXPECT_TRUE(window_.has("Side by side (B)", true));
    // Its button asks once.
    const auto* button = window_.find("Side by side (B)", true);
    view->onClick(button->x - 960 + 2, button->y + 2);
    EXPECT_TRUE(view->takeSideBySideRequest());
    EXPECT_FALSE(view->takeSideBySideRequest());
    MappingView::setEditorTabs(false);
}

// The Live tab's force feedback, in both views: per kind of effect what the game asks and what reaches the wheel;
// without game force feedback, why.
TEST_F(LiveView, ForceFeedbackOnTheLivePage) {
    class NullSink final : public IFfbSink {
    public:
        bool play(std::size_t, const FfbEffect&) override { return true; }
        void stop(std::size_t) override {}
        void stopAll() override {}
    } sink;
    FfbController controller(sink, FfbSafetyConfig{});
    FfbPacket packet;
    packet.kind = FfbPacket::Kind::SlotState;
    packet.slot = 0;
    packet.playing = true;
    packet.effect.type = FfbEffectType::Constant;
    packet.effect.constantLevel = 0.5F;
    controller.onPacket(packet, 0);
    controller.update(1'000'000);
    controller.update(100'000'000);   // past the slew: the wheel gets all of it
    FfbDisplay ffb;
    ffb.controller = &controller;
    MappingView::setEditorTabs(true);
    for (const bool shadow : {true, false}) {
        auto view = makeView();
        view->setTab(MappingView::Tab::Live);
        view->showShadow(shadow);
        draw(*view, {}, {}, {}, ffb);
        EXPECT_TRUE(window_.has("FORCE FEEDBACK")) << window_.dump();
        for (const std::string_view kind : kFfbGroupNames) EXPECT_TRUE(window_.has(std::string(kind))) << kind;
        EXPECT_TRUE(window_.has("50% -> 50%")) << window_.dump();
        EXPECT_TRUE(hasIn(window_, "game", style::kHeading)) << window_.dump();   // the legend, in the bars' colours
        EXPECT_TRUE(hasIn(window_, "wheel", style::kActive));
        const auto* heading = window_.find("FORCE FEEDBACK");
        EXPECT_LT(heading->y + MappingView::kFfbGroupsHeight, window_.height() - 28);   // above the tab bar
        FfbDisplay none;
        none.status = "off ([ffb] game_effects = false)";
        draw(*view, {}, {}, {}, none);
        EXPECT_TRUE(window_.has("off ([ffb] game_effects = false)")) << window_.dump();
    }
    MappingView::setEditorTabs(false);
}

}  // namespace
}  // namespace wheelbri::service

// SPDX-License-Identifier: GPL-3.0-or-later
// The docs' screenshots, one scene per image in docs/images/ that the app draws (the installer's are taken by hand).
// Every scene runs on the user's rig as the emulators have it (S2: the R3 with the pedals, the HGP and the handbrake
// on its base, Catalogue.hpp throughTheBase); running scenes in Mode Virtual, as the docs show the app.
// A new screen: add its scene here, run scripts/make/shots.sh. docs/plans/emulators/30-screenshots.md.

#include "ShotHarness.hpp"

#include "emulators/Catalogue.hpp"
#include "emulators/rig/HShifter.hpp"
#include "emulators/rig/Handbrake.hpp"
#include "emulators/rig/Pedals.hpp"
#include "emulators/rig/WheelBase.hpp"

#include <cmath>
#include <string>
#include <vector>

namespace wheelbri::service::shots {

namespace {

using emulators::EmulatedRigDevice;

const std::string kEscape(1, ui::kEscape);

// The user's rig, the app set to `target`, every device plugged in, a game listed.
void userRig(ShotHarness& h, const std::string& target) {
#ifdef _WIN32
    h.useRig(emulators::throughTheBase(), target, "virtual");
    h.virtualReady();
#else
    // Mode Virtual starts wheelbri-uhid here (a real process): the scenes run in Mode Shim.
    h.useRig(emulators::throughTheBase(), target, "shim");
#endif
    h.listGame();   // NFS 2015 (nfs16.exe) in a folder of its own: the Games tab's game, Mode Shim's game
}

// Every unit of the Shadow view lit: the wheel turned a little, a gear, a paddle, the pedals and the handbrake half
// way. `gear` and `paddle` by "It is".
void holdEverything(ShotHarness& h, const std::string& gear = "Gear 3", const std::string& paddle = "R Paddle") {
    h.onDevice(0, [gear, paddle](EmulatedRigDevice& r3) {
        emulators::turnDeg(r3, -39.0F);
        emulators::shiftTo(r3, gear);
        r3.press(paddle);
        emulators::pressAll(r3, 0.5F, 0.5F, 0.5F);
        emulators::pull(r3, 0.5F);
    });
}

// Running on `target`, the Live tab's Shadow view with everything held.
void liveShadow(ShotHarness& h, const std::string& target, const std::string& name) {
    userRig(h, target);
    h.start();
    h.press("s");
    h.clickWhenShown("Shadow");
    holdEverything(h);
    h.waitFor("Throttle 50%", false);   // PRESSED NOW: the state with everything held reached the view
    h.shot(name);
}

// The Mapping tab's TrueForce switched On (the docs show it so): the app told the SDK is there (only its path is
// asked; nothing is loaded before Start), then the On of the TrueForce row clicked.
void trueForceOn(ShotHarness& h) {
    h.then("the TrueForce SDK seen", [](uitest::ScriptedWindow& w) {
        return w.has("TrueForce", false) && !w.has("needs Logitech G HUB", false);
    });
    h.once([](uitest::ScriptedWindow& w) {
        const auto* row = w.find("TrueForce");
        if (row == nullptr) return uitest::nothing();
        for (const auto& t : w.last.texts) {
            if (t.value == "On" && std::abs(t.y - row->y) < 4) return uitest::click(t.x + 4, t.y + 4);
        }
        return uitest::nothing();
    });
    h.pumps(3);
}

// The game got the state holdEverything set (the throttle half way), and the window drew it.
void heldReached(ShotHarness& h) {
    h.waitForState("everything held", [](const emulators::TargetProbe& p) {
        return p.axis(emulators::ProbeAxis::Throttle) > 0.4F;
    });
    h.pumps(5);
}

// Clicks the "this game" field of the Games tab's button row `row` (its text, e.g. " 3 X"): under that heading.
void thisGameField(ShotHarness& h, const std::string& row) {
    h.waitFor("this game", false);
    h.waitFor(row, false);
    h.once([row](uitest::ScriptedWindow& w) {
        const auto* heading = w.find("this game");
        const auto* line = w.find(row);
        return heading != nullptr && line != nullptr ? uitest::click(heading->x + 20, line->y + 4) : uitest::nothing();
    });
}

// The Games tab's button row just added (this game's control set): its secondaries field opened, the brake added and
// set to press past 86 % on its slider.
void secondaryBrake(ShotHarness& h) {
    // The row's third field: right of this game's control field (its text, "Moza R3: CAM").
    h.once([](uitest::ScriptedWindow& w) {
        const auto* own = w.find("Moza R3: CAM");
        return own != nullptr ? uitest::click(own->x + 230, own->y + 4) : uitest::nothing();
    });
    h.waitFor("What else presses", true);
    h.clickWhenShown("axis 5 Brake");
    // The slider on the brake's row: from just after its "0%" to just before its "100%" (MappingEditPickers.cpp).
    h.then("the brake's slider", [](uitest::ScriptedWindow& w) {
        const auto* brake = w.find("axis 5 Brake");
        if (brake == nullptr) return false;
        for (const auto& t : w.last.texts) {
            if (t.value == "100%" && std::abs(t.y - brake->y - 2) < 4) return true;
        }
        return false;
    });
    h.once([](uitest::ScriptedWindow& w) {
        const auto* brake = w.find("axis 5 Brake");
        float zero = -1;
        float full = -1;
        for (const auto& t : w.last.texts) {
            if (std::abs(t.y - brake->y - 2) >= 4) continue;
            if (t.value == "0%") zero = t.x;
            if (t.value == "100%") full = t.x;
        }
        const float sliderX = zero + 24;
        const float sliderW = full - 6 - sliderX;
        return uitest::click(sliderX + 0.86F * sliderW, brake->y + 4);
    });
    h.waitFor("86%", true);
}

// The docs' walk through a game's buttons, running (changes are in use at once): Add button, X; its control for this
// game, CAM; its secondary, the brake past 86 %; the row done. Each image one scene, up to its stage.
constexpr const char* kButtonStages[] = {"games-buttons-selection", "games-buttons-remapping",
                                         "games-buttons-secondary-remapping-done", "games-buttons-remapping-done"};

void gameButtons(ShotHarness& h, const int stage) {
    userRig(h, "g923");
    h.start();
    h.press("g");
    h.clickWhenShown("NFS 2015");
    h.clickWhenShown("Add button...");
    h.waitFor("Add button: which", true);
    if (stage == 0) return h.shot(kButtonStages[0]);
    h.clickWhenShown("3 X");
    thisGameField(h, " 3 X");
    h.waitFor("What drives", true);
    if (stage == 1) return h.shot(kButtonStages[1]);
    h.clickWhenShown("21 CAM");
    h.waitFor("Moza R3: CAM", false);
    secondaryBrake(h);
    if (stage == 2) return h.shot(kButtonStages[2]);
    h.clickWhenShown("Done");
    h.waitFor("or Brake > 86%", true);
    h.shot(kButtonStages[3]);
}

}  // namespace

std::vector<Scene> scenes() {
    std::vector<Scene> list;
    list.push_back({"rig-base", [](ShotHarness& h) {
                        userRig(h, "g923");
                        h.press("r");
                        h.waitFor("1 connected", true);
                        h.shot("rig-base");
                    }});
    list.push_back({"mapping-base", [](ShotHarness& h) {
                        userRig(h, "g923");
                        h.settings().trueForceSdk = [] { return std::string("C:\\Program Files\\Logi\\trueforce"); };
                        h.press("m");
                        h.waitFor("TRUEFORCE", true);
                        trueForceOn(h);
                        h.shot("mapping-base");
                    }});
    list.push_back({"live-shadow-view", [](ShotHarness& h) {
                        userRig(h, "g923");
                        h.start();
                        h.press("s");
                        h.clickWhenShown("Shadow");
                        h.onDevice(0, [](EmulatedRigDevice& r3) { emulators::turnDeg(r3, -39.0F); });
                        h.waitFor("Steering -39 deg", true);
                        h.shot("live-shadow-view");
                    }});
    for (const auto& [target, name] : std::vector<std::pair<std::string, std::string>>{
             {"g920", "live-shadow-g920"},
             {"g923", "live-shadow-g923"},
             {"g25", "live-shadow-g25"},
             {"g27", "live-shadow-g27"},
             {"tm_rgt", "live-shadow-rgt"},
             {"tm_tmx", "live-shadow-tmx"}}) {
        list.push_back({name, [target, name](ShotHarness& h) { liveShadow(h, target, name); }});
    }
    list.push_back({"rig-axis-mapping", [](ShotHarness& h) {
                        userRig(h, "g923");
                        h.press("r");
                        h.waitFor("1 connected", true);
                        h.clickAt("Steering", false);   // Axis 0's name
                        h.waitFor("Axis 0 on Moza R3", true);
                        h.shot("rig-axis-mapping");
                    }});
    list.push_back({"rig-button-mapping", [](ShotHarness& h) {
                        userRig(h, "g923");
                        h.press("r");
                        h.waitFor("1 connected", true);
                        h.clickAt("R PADDLE", false);
                        h.waitFor("Button 13 on Moza R3", true);
                        h.shot("rig-button-mapping");
                    }});
    list.push_back({"mapping-axis", [](ShotHarness& h) {
                        userRig(h, "g923");
                        h.press("m");
                        h.clickAt("Moza R3: Steering", false);
                        h.waitFor("What drives Steering?", true);
                        h.shot("mapping-axis");
                    }});
    list.push_back({"mapping-buttons", [](ShotHarness& h) {
                        userRig(h, "g923");
                        h.press("m");
                        h.clickAt("Moza R3: A", false);
                        h.waitFor("What drives", true);
                        h.shot("mapping-buttons");
                    }});
    list.push_back({"live-list-view", [](ShotHarness& h) {
                        userRig(h, "g923");
                        h.start();
                        h.press("s");
                        h.clickWhenShown("List");
                        holdEverything(h);
                        heldReached(h);
                        h.shot("live-list-view");
                    }});
    for (const auto& [view, name] : std::vector<std::pair<std::string, std::string>>{
             {"Shadow", "live-side-by-side-shadow"}, {"List", "live-side-by-side-list"}}) {
        list.push_back({name, [view, name](ShotHarness& h) {
                            userRig(h, "g923");
                            h.maximised(true);
                            h.start();
                            h.press("m");
                            h.press("b");
                            h.waitFor("Target G923  Mode", true);
                            h.clickWhenShown(view);
                            holdEverything(h);
                            heldReached(h);
                            h.shot(name);
                            h.press("b");   // side by side is remembered: not for the next scene's app
                            h.pumps(3);
                        }});
    }
    list.push_back({"games", [](ShotHarness& h) {
                        userRig(h, "g923");
                        h.press("g");
                        h.clickWhenShown("NFS 2015");
                        h.waitFor("Add button...", false);
                        h.shot("games");
                    }});
    list.push_back({"games-axis-remapping", [](ShotHarness& h) {
                        userRig(h, "g923");
                        h.press("g");
                        h.clickWhenShown("NFS 2015");
                        h.waitFor("Throttle", false);
                        h.clickAt(">", false);   // the first ">": Throttle's next axis
                        h.waitFor("yours", false);
                        h.shot("games-axis-remapping");
                    }});
    for (int stage = 0; stage < 4; ++stage) {
        list.push_back({kButtonStages[stage], [stage](ShotHarness& h) { gameButtons(h, stage); }});
    }
    list.push_back({"logs", [](ShotHarness& h) {
                        userRig(h, "g923");
                        h.start();
                        h.press("l");
                        h.waitFor("LIVE LOG");
                        h.shot("logs");
                    }});
    return list;
}

}  // namespace wheelbri::service::shots

// SPDX-License-Identifier: GPL-3.0-or-later
// The real app running the real session (Session.cpp: runSession, as the app's Start runs it) on emulated rigs
// (tests/emulators), on a computer that touches nothing (RecordingSessionSystem): what the game gets on the state port,
// what the game's force feedback does on the wheel, the Live tab, Stop. docs/plans/emulators/40-integration.md.

#include "AppHarness.hpp"
#include "RigFakes.hpp"
#include "SessionFakes.hpp"

#include "Session.hpp"
#include "UiStyle.hpp"
#include "emulators/Catalogue.hpp"
#include "emulators/TargetProbe.hpp"
#include "emulators/rig/HShifter.hpp"
#include "emulators/rig/WheelBase.hpp"

#include "wheelbri/FfbPacket.hpp"
#include "wheelbri/HidWheelDevice.hpp"
#include "wheelbri/StatePacket.hpp"
#include "wheelbri/UdpLoopback.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>

namespace wheelbri::service {
namespace {

using emulators::EmulatedRigDevice;
using emulators::RigSetup;
using emulators::TargetProbe;

// Replaces every `from` in the file with `to`.
void replaceInFile(const std::filesystem::path& file, const std::string& from, const std::string& to) {
    std::stringstream text;
    text << std::ifstream(file, std::ios::binary).rdbuf();
    std::string content = text.str();
    for (std::size_t at = content.find(from); at != std::string::npos; at = content.find(from, at + to.size())) {
        content.replace(at, from.size(), to);
    }
    std::ofstream(file, std::ios::binary | std::ios::trunc) << content;
}

class EmuApp : public AppHarness {
protected:
    void SetUp() override {
        AppHarness::SetUp();
        // A parametrized test's name holds a "/": not in a folder's or a lock's name.
        std::string name = ::testing::UnitTest::GetInstance()->current_test_info()->name();
        std::replace(name.begin(), name.end(), '/', '_');
        for (const char* file : {"tm_rgt.ini", "tm_tmx.ini"}) {
            std::filesystem::copy_file(std::filesystem::path(WHEELBRI_CONFIG_DIR) / file, root_ / "builtin" / file);
        }
        // Ports of the test's own (the system's choice), in every config the Mapping tab may pick, so tests running
        // at once (ctest -j) and a WheelBri running on this PC never meet: the game's state is read here, the
        // game's force feedback sent from here.
        receiver_ = UdpLoopbackReceiver::create(0);
        ASSERT_NE(receiver_, nullptr);
        statePort_ = receiver_->localPort();
        {
            const auto free = UdpLoopbackListener::create(0);
            ASSERT_NE(free, nullptr);
            ffbPort_ = free->localPort();
        }
        for (const auto& entry : std::filesystem::directory_iterator(root_ / "builtin")) {
            if (entry.path().filename() == kShimSettings) continue;
            replaceInFile(entry.path(), "state_port = 41329", "state_port = " + std::to_string(statePort_));
            replaceInFile(entry.path(), "ffb_port = 41330", "ffb_port = " + std::to_string(ffbPort_));
        }
        system_ = std::make_unique<uitest::RecordingSessionSystem>(
            "wheelbri-test-" + name + "-" +
            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        SessionOptions base;
        base.system = system_.get();
        settings_.runSession = appSession(base, /*logFileOk=*/true);
        settings_.requestStop = [] { requestStop(); };
        settings_.clearStop = [] { clearStop(); };
        // The app's own checks before a Start in Mode Virtual answer as the stand-in does: its helper, and a Windows
        // that takes the virtual device (the same on every Windows, CI's and Wine's included).
        settings_.privilegedAvailable = [this] { return system_->helper; };
#ifdef _WIN32
        settings_.windowsBuild = [] { return ConfigPicker::kVirtualDeviceMinBuild; };
#endif
    }

    // What the session asked of the computer, in order, but what depends on the user the test runs as (clearing
    // stale hide entries: only elevated).
    [[nodiscard]] std::vector<std::string> asked() const {
        std::vector<std::string> calls;
        for (const std::string& call : system_->calls()) {
            if (call != "clearStaleHide") calls.push_back(call);
        }
        return calls;
    }

    // `setup` as the active rig for `target`, the app set to `way` (shim / virtual), every device plugged in; the
    // wheel (the setup's first device) plays force feedback.
    void useRig(const RigSetup& setup, const std::string& target, const std::string& way) {
        ASSERT_TRUE(setup.writeRigFile(rigsFolder()));
        std::filesystem::create_directories(settings_.stateFile.parent_path());
        std::ofstream(settings_.stateFile) << "[app]\nrig = " << setup.name << "\nway = " << way
                                           << "\ntarget = " << target << "\n";
        devices_.clear();
        fakes_.clear();
        for (const auto& spec : setup.devices) devices_.emplace_back(spec);
        for (const EmulatedRigDevice& device : devices_) {
            fakes_.push_back(uitest::plugInto(FakeDevices::shared(), device));
        }
        FakeDevices::shared().change(fakes_.front(), [](FakeDevice& d) { d.forceFeedback = true; });
        probe_ = std::make_unique<TargetProbe>(target);
    }

    // Changes device `d` (in setup order) by kind, then hands it to the app.
    void onDevice(const std::size_t d, const std::function<void(EmulatedRigDevice&)>& change) {
        once([this, d, change](ScriptedWindow&) {
            change(devices_[d]);
            uitest::pushState(FakeDevices::shared(), fakes_[d], devices_[d]);
            return uitest::nothing();
        });
    }

    // Waits (pumping the window) until the newest state the game got satisfies `until`.
    void waitForState(const std::string& what, std::function<bool(const TargetProbe&)> until) {
        then("the game gets " + what, [this, until = std::move(until)](ScriptedWindow&) {
            while (const auto packet = receiver_->pollLatest()) {
                probe_->take(packet->report);
                ++states_;
            }
            return states_ > 0 && until(*probe_);
        });
    }

    // The game's force feedback as the shim sends it: a constant force at `level` on slot 0.
    void sendConstantForce(const float level) {
        once([this, level](ScriptedWindow&) {
            const auto sender = UdpLoopbackSender::create(ffbPort_);
            FfbPacket packet;
            packet.kind = FfbPacket::Kind::SlotState;
            packet.slot = 0;
            packet.playing = true;
            packet.effect.type = FfbEffectType::Constant;
            packet.effect.constantLevel = level;
            if (sender != nullptr) (void)sender->send(encode(packet));
            return uitest::nothing();
        });
    }

    std::unique_ptr<UdpLoopbackReceiver> receiver_;
    std::uint16_t statePort_ = 0;
    std::uint16_t ffbPort_ = 0;
    std::unique_ptr<uitest::RecordingSessionSystem> system_;
    std::vector<EmulatedRigDevice> devices_;
    std::vector<std::shared_ptr<FakeDevice>> fakes_;
    std::unique_ptr<TargetProbe> probe_;
    std::size_t states_ = 0;
};

// Mode Shim, the user's rig (the R3 with the pedals, the HGP and the handbrake on the base), the G920: Start reaches
// Running with the real session; the game gets the rig on the state port (A, the throttle); the game's force feedback
// reaches the wheel; Stop ends it cleanly. Mode Shim asks the computer for nothing privileged: no helper, no virtual
// device, no fixed driver port; only whether a hide filter was left in the rig's stack (and, run elevated, to clear
// stale hide entries, as every session does).
TEST_F(EmuApp, ShimRunsTheRealSession) {
    useRig({"R3 through the base", {emulators::r3ThroughBase()}}, "g920", "shim");
    listGame();
    waitFor("Ready", false);
    once([this](ScriptedWindow&) { return clickStart(); });
    waitFor("Running ", true, 1000);
    waitForState("the rig at rest", [](const TargetProbe& p) {
        return !p.pressed(p.coreName(CoreButton::A)) && p.axis(emulators::ProbeAxis::Throttle) < 0.01F;
    });
    onDevice(0, [](EmulatedRigDevice& r3) {
        r3.press("A");
        r3.move("Throttle", 1.0F);
    });
    waitForState("A and full throttle", [](const TargetProbe& p) {
        return p.pressed(p.coreName(CoreButton::A)) && p.axis(emulators::ProbeAxis::Throttle) > 0.99F;
    });
    onDevice(0, [](EmulatedRigDevice& r3) { r3.rest(); });
    waitForState("the rig at rest again", [](const TargetProbe& p) {
        return !p.pressed(p.coreName(CoreButton::A)) && p.axis(emulators::ProbeAxis::Throttle) < 0.01F;
    });
    sendConstantForce(0.5F);
    then("the wheel plays the game's force", [this](ScriptedWindow&) {
        return !FakeDevices::shared().forceFeedback(fakes_.front())->calls().empty();
    }, nullptr, 1000);
    once([this](ScriptedWindow&) { return clickStop(); });
    waitFor("Ready", false, 1000);
    EXPECT_EQ(run(), 0);
    EXPECT_GT(states_, 0U);
    EXPECT_TRUE(system_->asked("instanceName"));
    EXPECT_TRUE(system_->asked("checkHide"));   // the leftover filter check
    for (const std::string& call : system_->calls()) {
        EXPECT_TRUE(call == "instanceName" || call == "checkHide" || call == "clearStaleHide")
            << "Mode Shim asked for " << call;
    }
}

#ifdef _WIN32
// Mode Virtual (Windows: the virtual wheel through wheelbri's driver; on Linux the app starts wheelbri-uhid instead,
// a real process, so not here), the rig already set up for hiding: the real session goes through every privileged
// step in the order a real Start does, the game (the virtual wheel's driver) gets the rig on the state port, and Stop
// undoes every step: the filter out of the rig's stack, the rig shown, the virtual wheel gone.
TEST_F(EmuApp, VirtualRunsTheRealSessionWithTheRigHidden) {
    system_->helper = true;
    system_->hideState = HideFilter::State::Ready;
    useRig({"R3 through the base", {emulators::r3ThroughBase()}}, "g920", "virtual");
    waitFor("Ready", false);
    check([](ScriptedWindow& w) { EXPECT_TRUE(w.has("G920 - Virtual", true)) << w.dump(); });
    once([this](ScriptedWindow&) { return clickStart(); });
    waitFor("Running ", true, 1000);
    onDevice(0, [](EmulatedRigDevice& r3) { r3.press("A"); });
    waitForState("A", [](const TargetProbe& p) { return p.pressed(p.coreName(CoreButton::A)); });
    once([this](ScriptedWindow&) { return clickStop(); });
    waitFor("Ready", false, 1000);
    EXPECT_EQ(run(), 0);
    const std::vector<std::string> expected = {
        "instanceName",
        "openSteps",
        "steps.shareLogFolder",
        "steps.setDriverLogLevel",
        "steps.installWheelDriver",
        "steps.hideRig",   // hidden before the filter is put on (Session.cpp: the device restart that loads it)
        "checkHide",       // ensureHideFilter: in every stack already, nothing to put on
        "steps.createVirtualWheel " + std::string(virtualWheel("g920")->instancePrefix),
        "checkHide",       // the rig hidden already: not again
        "checkHide",       // Stop: the rig's interfaces
        "steps.takeHideFilterOff",
        "steps.showRig",
        "steps.removeVirtualWheel",
    };
    EXPECT_EQ(asked(), expected);
}

// Mode Virtual, the first Start on this PC: the hide filter is on no device yet, so Start puts it on (the first-hide
// popup while it does), then the session runs as above.
TEST_F(EmuApp, VirtualFirstStartPutsTheHideFilterOn) {
    system_->helper = true;
    system_->hideState = HideFilter::State::NotInstalled;
    useRig({"R3 through the base", {emulators::r3ThroughBase()}}, "g920", "virtual");
    waitFor("Ready", false);
    once([this](ScriptedWindow&) { return clickStart(); });
    waitFor("Running ", true, 1000);
    once([this](ScriptedWindow&) { return clickStop(); });
    waitFor("Ready", false, 1000);
    EXPECT_EQ(run(), 0);
    const std::vector<std::string> calls = asked();
    const std::string created = "steps.createVirtualWheel " + std::string(virtualWheel("g920")->instancePrefix);
    const auto at = [&calls](const std::string& call) {
        return std::find(calls.begin(), calls.end(), call) - calls.begin();
    };
    ASSERT_LT(at("steps.putHideFilter"), static_cast<std::ptrdiff_t>(calls.size())) << ::testing::PrintToString(calls);
    EXPECT_LT(at("steps.hideRig"), at("steps.putHideFilter"));
    EXPECT_LT(at("steps.putHideFilter"), at(created));
    EXPECT_LT(at(created), at("steps.takeHideFilterOff"));
    EXPECT_EQ(calls.back(), "steps.removeVirtualWheel");
}

// Mode Virtual on the TMX with the HGP and the handbrake on the base: they auto-map to the TMX's TH8A and TSS, each a
// device of its own next to the virtual TMX, each reading the state on its own fixed port; Gear 3 reaches the TH8A's.
TEST_F(EmuApp, VirtualTmxAccessoriesGetTheirOwnState) {
    system_->helper = true;
    system_->hideState = HideFilter::State::Ready;
    useRig({"R3 through the base", {emulators::r3ThroughBase()}}, "tm_tmx", "virtual");
    waitFor("Ready", false);
    once([this](ScriptedWindow&) { return clickStart(); });
    waitFor("Running ", true, 1000);
    onDevice(0, [](EmulatedRigDevice& r3) { emulators::shiftTo(r3, "Gear 3"); });
    waitForState("Gear 3", [](const TargetProbe& p) { return p.pressed("Gear 3"); });
    then("the TH8A's port gets Gear 3", [this](ScriptedWindow&) {
        const std::vector<StatePacket> th8a = system_->publishedOn(kTh8aStatePort);
        if (th8a.empty()) return false;
        TargetProbe probe("tm_tmx");
        probe.take(th8a.back().report);
        return probe.pressed("Gear 3");
    });
    once([this](ScriptedWindow&) { return clickStop(); });
    waitFor("Ready", false, 1000);
    EXPECT_EQ(run(), 0);
    const std::vector<std::string> calls = asked();
    const std::string tmx = "steps.createVirtualWheel " + std::string(virtualWheel("tm_tmx")->instancePrefix);
    const auto created = std::find_if(calls.begin(), calls.end(),
                                      [&tmx](const std::string& c) { return c.rfind(tmx, 0) == 0; });
    ASSERT_NE(created, calls.end()) << ::testing::PrintToString(calls);
    EXPECT_NE(created->find("+TH8A"), std::string::npos) << *created;
    EXPECT_NE(created->find("+TSS"), std::string::npos) << *created;
    EXPECT_TRUE(system_->asked("fixedPortPublisher " + std::to_string(kTh8aStatePort)));
    EXPECT_TRUE(system_->asked("fixedPortPublisher " + std::to_string(kTssStatePort)));
    EXPECT_TRUE(system_->asked("makerFfbDriverInstalled"));   // which force feedback driver drives the virtual TMX
}
#endif

// --- the matrix, app level (docs/plans/emulators/40-integration.md, step 6) ---
// Every target on the user's rig (S2) in Mode Shim, and in Mode Virtual on Windows; the other rigs (S1, S3, S5, S6) on
// the G920 and the TMX in Mode Virtual on Windows, Mode Shim elsewhere (on Linux Mode Virtual starts wheelbri-uhid).
// The full coverage of every control is the loop level's (EmuLoopTest); here the real app and session around it.

struct AppCase {
    RigSetup setup;
    std::string target;
    bool virtualMode = false;
};

std::string appCaseName(const AppCase& c) {
    return c.setup.name.substr(0, c.setup.name.find(' ')) + "_" + c.target + (c.virtualMode ? "_virtual" : "_shim");
}

void PrintTo(const AppCase& c, std::ostream* const out) { *out << appCaseName(c); }

std::vector<AppCase> appCases() {
#ifdef _WIN32
    constexpr bool kVirtual = true;
#else
    constexpr bool kVirtual = false;
#endif
    std::vector<AppCase> all;
    for (const std::string_view target : emulators::kTargets) {
        all.push_back({emulators::throughTheBase(), std::string(target), false});
        if (kVirtual) all.push_back({emulators::throughTheBase(), std::string(target), true});
    }
    for (const RigSetup& setup : {emulators::separateUsb(), emulators::sequentialAndBox(), emulators::fullRig(),
                                  emulators::tooMany()}) {
        for (const char* target : {"g920", "tm_tmx"}) all.push_back({setup, target, kVirtual});
    }
    return all;
}

// The Live tab's List view: the row of the target's button `name` (number `number`, as games show it) green, as a
// pressed one is ("G920  1 A        <- Rig  0 A"); `pressed` false: not green.
bool listRowIs(const uitest::ScriptedWindow& w, const std::string& target, const int number, std::string name,
               const bool pressed) {
    // The row cuts a name to 8 characters, a longer one losing its spaces first (MappingView: "Blk bottom" Blkbotto).
    if (name.size() > 8) std::erase(name, ' ');
    name.resize(std::min<std::size_t>(name.size(), 8));
    for (const auto& t : w.last.texts) {
        if (t.value.rfind(target + " ", 0) != 0) continue;
        const std::size_t arrow = t.value.find("<- Rig");
        if (arrow == std::string::npos) continue;
        std::istringstream row(t.value.substr(target.size(), arrow - target.size()));
        int n = -1;
        std::string rest;
        row >> n;
        std::getline(row >> std::ws, rest);
        while (!rest.empty() && rest.back() == ' ') rest.pop_back();
        if (n != number || rest != name) continue;
        // A pressed one: dark text on a green cell (MappingView).
        const bool green = t.colour.r == style::kDark.r && t.colour.g == style::kDark.g && t.colour.b == style::kDark.b;
        return green == pressed;
    }
    return false;
}

class EmuAppMatrix : public EmuApp, public ::testing::WithParamInterface<AppCase> {};

// Start reaches Running; A on the wheel reaches the game and shows in the Live tab's Shadow and List views; the
// Mapping tab, while running, moves the target's A to the rim's CAM button, and the next state follows it; Stop ends
// clean.
TEST_P(EmuAppMatrix, StartLiveRemapStop) {
    const AppCase& c = GetParam();
    if (c.virtualMode) {
        system_->helper = true;
        system_->hideState = HideFilter::State::Ready;
    }
    useRig(c.setup, c.target, c.virtualMode ? "virtual" : "shim");
    if (!c.virtualMode) listGame();
    const std::string a(probe_->coreName(CoreButton::A));
    const std::string b(probe_->coreName(CoreButton::B));
    // The Live tab's Shadow view lists it under PRESSED NOW by the number the game shows; the List view greens its row.
    const int number = probe_->gameNumber(a);
    const std::string pressedRow = std::to_string(number) + " " + a;
    const std::string shortName(probe_->profile().identity().shortName);
    waitFor("Ready", false, 1000);
    once([this](ScriptedWindow&) { return clickStart(); });
    waitFor("Running ", true, 1000);

    clickWhenShown("Shadow");
    onDevice(0, [](EmulatedRigDevice& r3) { r3.press("A"); });
    waitForState(a, [a](const TargetProbe& p) { return p.pressed(a); });
    waitFor(pressedRow, false);
    clickWhenShown("List");
    then("the List view: " + a + " green", [&shortName, number, a](ScriptedWindow& w) {
        return listRowIs(w, shortName, number, a, true);
    });
    onDevice(0, [](EmulatedRigDevice& r3) { r3.rest(); });
    waitForState("the rig at rest", [a](const TargetProbe& p) { return !p.pressed(a); });
    then("the List view: " + a + " not green", [&shortName, number, a](ScriptedWindow& w) {
        return listRowIs(w, shortName, number, a, false);
    });

    // Rim button 21 is CAM on the R3 (r3Alone): nothing uses it.
    press("m");
    clickWhenShown("Moza R3: A");
    clickWhenShown("21 CAM");
    waitFor("Moza R3: CAM", false);
    onDevice(0, [](EmulatedRigDevice& r3) { r3.pressIndex(21); });
    waitForState(a + " from CAM", [a](const TargetProbe& p) { return p.pressed(a); });
    // The rim's A drives nothing now (B, pressed with it, says the state is new).
    onDevice(0, [](EmulatedRigDevice& r3) {
        r3.rest();
        r3.press("A");
        r3.press("B");
    });
    waitForState(b + " and not " + a, [a, b](const TargetProbe& p) { return p.pressed(b) && !p.pressed(a); });

    once([this](ScriptedWindow&) { return clickStop(); });
    waitFor("Ready", false, 1000);
    EXPECT_EQ(run(), 0);
    if (c.virtualMode) {
        EXPECT_EQ(asked().back(), "steps.removeVirtualWheel");
    }
}

INSTANTIATE_TEST_SUITE_P(Matrix, EmuAppMatrix, ::testing::ValuesIn(appCases()),
                         [](const ::testing::TestParamInfo<AppCase>& info) { return appCaseName(info.param); });

}  // namespace
}  // namespace wheelbri::service

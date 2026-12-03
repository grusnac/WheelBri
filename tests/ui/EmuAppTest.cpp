// SPDX-License-Identifier: GPL-3.0-or-later
// The real app running the real session (Session.cpp: runSession, as the app's Start runs it) on emulated rigs
// (tests/emulators), on a computer that touches nothing (RecordingSessionSystem): what the game gets on the state port,
// what the game's force feedback does on the wheel, the Live tab, Stop. docs/plans/emulators/40-integration.md.

#include "AppHarness.hpp"
#include "RigFakes.hpp"
#include "SessionFakes.hpp"

#include "Session.hpp"
#include "emulators/Catalogue.hpp"
#include "emulators/TargetProbe.hpp"
#include "emulators/rig/WheelBase.hpp"

#include "wheelbri/FfbPacket.hpp"
#include "wheelbri/StatePacket.hpp"
#include "wheelbri/UdpLoopback.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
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
        const std::string name = ::testing::UnitTest::GetInstance()->current_test_info()->name();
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

}  // namespace
}  // namespace wheelbri::service

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "MappingView.hpp"

#include "wheelbri/DeviceLabels.hpp"
#include "wheelbri/DeviceProfile.hpp"
#include "wheelbri/FfbController.hpp"
#include "wheelbri/MapperConfig.hpp"
#include "wheelbri/WheelState.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>

// Where a running session (the wheel read, mapped and published as it changes) shows itself: the `--ui` window of
// the command line service, or the app's window (App.cpp).
namespace wheelbri::service {

// What does not change while a session runs.
struct SessionInfo {
    std::string sourceName;     // the physical wheel
    std::uint16_t vendorId = 0; // its USB ids (the Wheel setup tab finds its profile by them)
    std::uint16_t productId = 0;
    int axes = 0;
    int buttons = 0;
    std::string targetProfile;  // "g920"
    MapperConfig mapper;        // at Start; the Mapping tab can change it while running (UiFrame::mapping)
    // [buttons] order: which numbers the game sees the target's buttons by (the Mapping tab shows those).
    ButtonOrder buttonOrder = ButtonOrder::Driver;
    // The RGT's axis mode and pedal set at Start (Pipeline::rgtMode, [tm_rgt]; then UiFrame::rgtMode); nullopt for
    // every other target.
    std::optional<RgtMode> rgtMode;
    // The G25 shifter's mode at Start (Pipeline::sequential, [g25] shifter; then UiFrame::sequential).
    bool sequential = false;
    // The accessories the mapping reads (device 1, 2, ...; empty ids = none), named from the Wheel setup tab.
    std::array<DeviceLabels, MapperConfig::kMaxAccessories> accessories{};
    FilesDisplay files;
    std::string ffbStatus;      // why there is no game force feedback, when there is none
    bool ffbInvert = false;
    // The virtual devices with --virtual-wheel (the app): "virtual G920 on, rig hidden (1 of 1 devices)";
    // empty without them. `devicesWarning`: something the game needs is missing (e.g. a rig device is not hidden).
    std::string devices;
    bool devicesWarning = false;
};

// What the window draws, copied from the loop's thread about 60 times a second.
struct UiFrame {
    bool ready = false;                           // false until the loop produced its first frame
    RawInputState raw;                            // the wheel's (inputs.devices[0])
    RawInputs inputs;                             // every device's
    WheelState state;                             // what the game reads (Pipeline::publishedState)
    TargetReport report;                          // the same as a report (Pipeline::publishedReport)
    std::optional<FfbController> ffb;             // copy-constructed each time (it cannot be assigned)
    TelemetryFiles telemetry;
    std::string oldFiles;                         // Housekeeping::status()
    bool oldFilesFailed = false;
    std::uint64_t wheelLostMs = 0;                // > 0: the wheel is gone, waiting this long for it to come back
    bool gameIgnoresWheel = false;                // pedals pressed, but the game never used the emulated wheel
    bool gameFfbIdle = false;                     // the game loaded force feedback, started none while you drive
    std::string game;                             // the known game followed (GameWatch::status), empty when none
    std::string gameWarning;                      // what the player should fix for it (GameWatch::warning), or empty
    std::string gameRotation;                     // the rotation it steers with, when not the mapping's (GameWatch)
    // The mapping in use (SessionInfo::mapper until the Mapping tab changes it while running, LiveMapping.hpp), and
    // how many times it changed this session: the window takes a new one when the version moves. Shared, so the
    // frame's 60 copies a second do not copy it.
    std::shared_ptr<const MapperConfig> mapping;
    std::uint64_t mappingVersion = 0;
    ButtonOrder buttonOrder = ButtonOrder::Driver;
    // The RGT's axis mode and pedal set now (Pipeline::rgtMode: Start's, then the Mapping tab's while running);
    // nullopt for every other target.
    std::optional<RgtMode> rgtMode;
    // The G25 shifter's mode now (Pipeline::sequential), and how many times its Mode switch flipped it this session:
    // the app's Mapping tab takes the mode as its setting when the count moves (UiHost::savesWheelSwitches).
    bool sequential = false;
    std::uint32_t shifterFlips = 0;
    // The RGT's Force button: its centring spring switched on or off now (LoopShared::forceOn), and how many presses
    // switched it this session: the same, [tm_rgt] force.
    bool forceOn = true;
    std::uint32_t forcePresses = 0;
    // For the app's Games tab (GameWatch::live).
    std::string gameId;                           // the known game running now, empty when none
    bool gameProfileApplies = false;              // its built-in profile is in use (it fits the target)
    std::uint32_t gamePid = 0;
    std::uint64_t gameForMs = 0;                  // how long it has been followed
    std::uint64_t gameStarts = 0;                 // profiled games started this session: the tab follows each one
    // A game that does not work the way the session runs (GameWatch::wayAdvice): what to tell the user while it runs,
    // and how many such starts this session (the app tells the user once per start, WayNoticeFollower).
    std::string gameWayTitle;
    std::string gameWayText;
    std::uint64_t gameWayNotices = 0;
};

// UiHost::step while the hide filter is put on the rig for the first time (once per installation, ~10-40 s): the app
// shows a popup that says so.
inline constexpr const char* kStepFirstHide = "hiding the wheel, first time: up to a minute";

class UiHost {
public:
    virtual ~UiHost() = default;

    // The session is up: the wheel is open and the devices created. False if the host cannot show it (the
    // session then ends). Called on the thread that runs the session.
    virtual bool sessionStarted(const SessionInfo& info) = 0;

    // kWindowFramesPerSecond (60) times a second, on the same thread. False when the user asked to stop (the window was closed).
    virtual bool frame(const UiFrame& frame) = 0;

    // While the session starts: what it is doing now when that can take a while ("hiding the wheel for the first
    // time"); empty when that is over. The app shows it next to Start. Called on the session's thread.
    virtual void step(const std::string& what) { (void)what; }

    // Whether the host saves the wheel's switches pressed while running, the G25's Mode switch and the RGT's Force
    // button (UiFrame::shifterFlips, forcePresses: the app's Mapping tab). false: the session writes them into its
    // config itself.
    [[nodiscard]] virtual bool savesWheelSwitches() const { return false; }
};

}  // namespace wheelbri::service

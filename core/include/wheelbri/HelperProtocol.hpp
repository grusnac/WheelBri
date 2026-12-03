// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "wheelbri/LogLevel.hpp"
#include "wheelbri/WheelState.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace wheelbri::helper {

// What the app (wheelbri.exe, running as the user) and the WheelBri Helper (wheelbri-helper.exe, a Windows service
// running as SYSTEM) say to each other over a named pipe. The helper does the few steps that need Administrator:
// a fixed list of requests, each checked here before anything is done, and nothing else. Portable and unit-tested;
// the Windows side (pipe, caller checks, the steps themselves) lives in the service.
//
// Safety, kept by the helper whatever the request says:
// - HideRig always names the caller's own process (the pipe tells the helper who it is), never one from the request.
// - PutHideFilter and TakeHideFilterOff only take HID interface instance ids, never a virtual wheel (046D:C262, C299);
//   the helper checks again that each is present and a game controller before it changes anything.
// - No paths, no file names, no command lines: the helper reads none of the user's files and runs only its own
//   scripts from its install folder.
// - When the pipe closes (Stop, crash, logoff) the helper removes the virtual wheel, shows the rig again and takes the
//   filter off the interfaces this connection put it on.

// \\.\pipe\wheelbri-helper
inline constexpr std::string_view kPipeName = R"(\\.\pipe\wheelbri-helper)";
inline constexpr std::uint16_t kVersion = 1;

inline constexpr std::size_t kHeaderSize = 12;
inline constexpr std::size_t kMaxMessage = 8192;   // either way; anything longer is refused unread
// Interfaces in one PutHideFilter or TakeHideFilterOff: every rig device's (kMaxInputDevices) at once, two each, as a
// device may list more than one game-controller interface (HideFilter::Check::interfaces).
inline constexpr std::size_t kMaxDevices = 2 * kMaxInputDevices;
inline constexpr std::size_t kMaxIdLength = 200;   // one instance id
// The longest such request (the header, the count, each id with its length) still fits in one message.
static_assert(kHeaderSize + 1 + kMaxDevices * (2 + kMaxIdLength) <= kMaxMessage);
inline constexpr std::size_t kMaxText = 2000;      // a reply's text (cut at a UTF-8 boundary when longer)

enum class RequestType : std::uint8_t {
    Hello = 1,              // first on every connection: the reply's text is the helper's version
    CreateVirtualWheel = 2,  // the virtual wheel's software device (and the DirectInput entries), for this connection
    RemoveVirtualWheel = 3,
    HideRig = 4,            // only the caller's process may open the filtered devices (AllowedPid = caller)
    ShowRig = 5,            // clears that again
    PutHideFilter = 6,      // devices: the HID interfaces to put wheelbri-hide on (then waits for it to start)
    InstallWheelDriver = 7,  // when Windows' driver store has none
    ShareLogFolder = 8,     // lets the drivers write into the caller's own log folder
    SetLogLevel = 9,        // devices: one app log level (trace, debug, info, warn) for the drivers and the helper
    TakeHideFilterOff = 10,  // devices: the HID interfaces to take wheelbri-hide off (each restarts without it)
};

enum class Status : std::uint8_t {
    Ok = 0,
    Refused = 1,      // the request broke a rule (text says which); nothing was done
    Failed = 2,       // tried and failed (text says why)
    Pending = 3,      // done as far as possible now (the filter is on but not started yet; text says what to do)
    Unsupported = 4,  // a request type this helper does not know (an older helper)
};

// The body's strings ("devices"): PutHideFilter's and TakeHideFilterOff's HID interfaces; SetLogLevel's one level; a
// Hello may carry the app's log level as its one string (the helper takes it for its own log; an older helper ignores
// it); and CreateVirtualWheel may name the wheel, "g920" or "g25", or a classic identity "g25-logi", or the RGT's
// maker's identity "tm_rgt-tm" (requestNameOf in HidWheelDevice.hpp; none: the G920, as an older app asks), then
// kTrueForceProbe for its TrueForce interface, then the wheel's accessories by name ("TH8A", "TSS": VirtualAccessory,
// HidWheelDevice.hpp) for their own devices next to it (an older helper refuses both).
struct Request {
    RequestType type = RequestType::Hello;
    std::uint32_t seq = 0;              // echoed in the reply
    std::vector<std::string> devices;   // PutHideFilter, TakeHideFilterOff, SetLogLevel, Hello (see above)
};

struct Reply {
    std::uint32_t seq = 0;
    Status status = Status::Ok;
    std::string text;
};

// Layout, little-endian. Header (12 bytes): 0 u32 magic ("WEHQ" request, "WEHR" reply), 4 u16 version,
// 6 u8 type (request) or status (reply), 7 u8 reserved 0, 8 u32 seq.
// Request body: u8 device count, then per device u16 length + that many bytes (ASCII).
// Reply body: u16 length + that many bytes of UTF-8 text.
inline constexpr std::uint32_t kRequestMagic = 0x51484557;   // "WEHQ"
inline constexpr std::uint32_t kReplyMagic = 0x52484557;     // "WEHR"

[[nodiscard]] std::vector<std::uint8_t> encode(const Request& request);
[[nodiscard]] std::vector<std::uint8_t> encode(const Reply& reply);   // text cut to kMaxText
// Nullopt with `error` set when the bytes are not exactly one well-formed message of this version. A request of an
// unknown type decodes (so the helper can answer Unsupported); requestProblem says so.
[[nodiscard]] std::optional<Request> decodeRequest(std::span<const std::uint8_t> bytes, std::string& error);
[[nodiscard]] std::optional<Reply> decodeReply(std::span<const std::uint8_t> bytes, std::string& error);

// Empty when the request may be carried out, else why not (the helper answers Refused with it, or Unsupported for
// an unknown type: isKnown).
[[nodiscard]] std::string requestProblem(const Request& request);
[[nodiscard]] bool isKnown(RequestType type);

inline constexpr std::string_view kTrueForceProbe = "trueforce-probe";

// The wheel a CreateVirtualWheel asks for ("g920", "g25", "g25-logi"): its first string, or "g920" when it has none;
// then kTrueForceProbe may follow, then only that wheel's accessories, each once. Nullopt for anything else
// (requestProblem refuses it).
[[nodiscard]] std::optional<std::string> requestVirtualWheel(const Request& request);
// Whether a CreateVirtualWheel also asks for the wheel's TrueForce interface (TrueForce.hpp).
[[nodiscard]] bool requestTrueForceProbe(const Request& request);
// The accessories a CreateVirtualWheel asks for next to the wheel ("TH8A", "TSS"), in its order; empty: none.
[[nodiscard]] std::vector<std::string> requestAccessories(const Request& request);

// The app log level a Hello or SetLogLevel carries: exactly one string naming trace, debug, info or warn. Nullopt
// for anything else (a Hello without one, from an older app).
[[nodiscard]] std::optional<LogLevel> requestLogLevel(const Request& request);

// Empty when `id` is a HID interface instance id the hide filter may go on: "HID\VID_xxxx&PID_xxxx...\<instance>",
// at most kMaxIdLength characters of [A-Za-z0-9&_.#{}-] and backslashes, exactly three parts, no empty part, and not
// a virtual wheel.
[[nodiscard]] std::string hideDeviceProblem(std::string_view id);

// Whether `image` (the caller's program, as Windows names it) is wheelbri.exe (the app) or wheelbri-service.exe (the
// same sessions from a console) in `installFolder`, ignoring case,
// '/' or '\', a trailing separator and a "\\?\" prefix. False for any ".." or "." part, or an empty folder.
[[nodiscard]] bool isInstalledApp(std::string_view image, std::string_view installFolder);

// Whether `image` is WheelBri's own program (wheelbri.exe or wheelbri-service.exe) in any folder, ignoring case and
// '/' or '\'. Not a check of trust (anyone may name a program so): never enough to act on alone.
[[nodiscard]] bool isWheelBriProgram(std::string_view image);

[[nodiscard]] const char* requestName(RequestType type);
[[nodiscard]] const char* statusName(Status status);

}  // namespace wheelbri::helper

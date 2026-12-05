// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace wheelbri::maker_ffb_driver {

// Whether the maker's own DirectInput force feedback driver for a wheel is really installed: the RGT's, Thrustmaster's
// tmffbdrv.dll (VirtualWheel::makerDriver), and the TMX's, Thrustmaster's tmpid.dll (VirtualWheel::makerPidDriver).
// The entry alone does not say it: the RGT's uninstaller (2018.FFD.2, 2026-11-28) leaves the wheel's
// OEMForceFeedback entry in HKCU behind while the class it names goes, and the TMX's package (2026_TTRS_2, 2026-12-05)
// writes its entry and class while it puts tmpid.dll in System32 only for a real TMX plugged in. So the entry (HKCU or
// HKLM) must name a class other than Windows' HID PID one and not be WheelBri's own, that class must have its 64-bit
// InProcServer32, and the DLL named there must exist.

// Thrustmaster's class for tmffbdrv.dll, the one its RGT entry (OEM\VID_044F&PID_B653) names.
inline constexpr std::wstring_view kThrustmasterClsid = L"{C3CF74D5-5C84-4c28-8FD3-0274CBEBF79E}";
// Thrustmaster's class for tmpid.dll, the one its TMX entry (OEM\VID_044F&PID_B67F) names.
inline constexpr std::wstring_view kThrustmasterPidClsid = L"{7EC33D90-19CE-434e-8061-E2F879E204DE}";

enum class Hive { CurrentUser, LocalMachine };

// What the check asks of Windows (VirtualWheelDevice.cpp; the tests: a fake). Registry paths in the 64-bit view, as
// regedit shows them; text values REG_SZ or REG_EXPAND_SZ, expanded.
class Registry {
public:
    virtual ~Registry() = default;
    [[nodiscard]] virtual std::optional<std::wstring> text(Hive hive, const std::wstring& key,
                                                           const std::wstring& value) = 0;
    [[nodiscard]] virtual bool hasValue(Hive hive, const std::wstring& key, const std::wstring& value) = 0;
    [[nodiscard]] virtual bool isFile(const std::wstring& path) = 0;
    // C:\Windows\System32: where a registration naming the DLL without a folder finds it.
    [[nodiscard]] virtual std::wstring systemFolder() = 0;
};

enum class Found {
    Installed,
    NoEntry,         // no OEMForceFeedback entry naming another driver (none, Windows' HID PID one, WheelBri's)
    NotRegistered,   // an entry, but its class has no 64-bit InProcServer32: left behind by an uninstall
    DllMissing,      // an entry and its class, but the DLL it names is not there
};

struct Check {
    Found found = Found::NoEntry;
    Hive hive = Hive::CurrentUser;   // the entry's (all but NoEntry)
    std::wstring clsid;              // the class it names (all but NoEntry)
    std::wstring dll;                // the DLL its class names (Installed, DllMissing)
    [[nodiscard]] bool installed() const { return found == Found::Installed; }
};

// `oemKey`: the wheel's DirectInput OEM key (System\CurrentControlSet\...\Joystick\OEM\VID_xxxx&PID_xxxx), the same
// path in both hives. An installed driver in either hive wins; else the first problem found, HKCU's before HKLM's
// (DirectInput reads HKCU first).
[[nodiscard]] Check check(Registry& registry, const std::wstring& oemKey);

// The registry path a Check names, for the log ("HKCU\System\...\OEMForceFeedback").
[[nodiscard]] std::wstring entryPath(const Check& check, const std::wstring& oemKey);

// What a Check means for the virtual wheel: no maker's entry (Windows' driver, or WheelBri's own), the maker's driver
// installed, or an entry DirectInput follows to a driver that is not there (NotRegistered, DllMissing).
enum class State { None, Installed, NotInPlace };
[[nodiscard]] State stateOf(const Check& check);

}  // namespace wheelbri::maker_ffb_driver

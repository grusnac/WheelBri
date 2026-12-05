// SPDX-License-Identifier: GPL-3.0-or-later
#include "wheelbri/MakerFfbDriver.hpp"

#include <gtest/gtest.h>

#include <map>
#include <set>
#include <string>
#include <tuple>

namespace wheelbri::maker_ffb_driver {
namespace {

const std::wstring kOem =
    L"System\\CurrentControlSet\\Control\\MediaProperties\\PrivateProperties\\Joystick\\OEM\\VID_044F&PID_B653";
const std::wstring kFfb = kOem + L"\\OEMForceFeedback";
const std::wstring kClsid(kThrustmasterClsid);
const std::wstring kClass64 = L"SOFTWARE\\Classes\\CLSID\\" + kClsid + L"\\InProcServer32";
const std::wstring kDll = L"C:\\Windows\\system32\\tmffbdrv.dll";

class FakeRegistry : public Registry {
public:
    std::map<std::tuple<Hive, std::wstring, std::wstring>, std::wstring> values;
    std::set<std::wstring> files;

    void set(const Hive hive, const std::wstring& key, const std::wstring& value, const std::wstring& text) {
        values[{hive, key, value}] = text;
    }
    std::optional<std::wstring> text(const Hive hive, const std::wstring& key, const std::wstring& value) override {
        const auto it = values.find({hive, key, value});
        return it != values.end() ? std::optional(it->second) : std::nullopt;
    }
    bool hasValue(const Hive hive, const std::wstring& key, const std::wstring& value) override {
        return values.contains({hive, key, value});
    }
    bool isFile(const std::wstring& path) override { return files.contains(path); }
    std::wstring systemFolder() override { return L"C:\\Windows\\system32"; }
};

// What Thrustmaster's uninstaller leaves (2026-11-28): the HKCU entry, its class gone.
TEST(MakerFfbDriver, StaleUserEntryIsNotInstalled) {
    FakeRegistry r;
    r.set(Hive::CurrentUser, kFfb, L"CLSID", kClsid);
    r.files.insert(kDll);   // even with the DLL left behind
    const Check c = check(r, kOem);
    EXPECT_FALSE(c.installed());
    EXPECT_EQ(c.found, Found::NotRegistered);
    EXPECT_EQ(c.hive, Hive::CurrentUser);
    EXPECT_EQ(c.clsid, kClsid);
    EXPECT_EQ(entryPath(c, kOem), L"HKCU\\" + kFfb);
}

TEST(MakerFfbDriver, ClassWithoutItsDllIsNotInstalled) {
    FakeRegistry r;
    r.set(Hive::LocalMachine, kFfb, L"CLSID", kClsid);
    r.set(Hive::LocalMachine, kClass64, L"", kDll);
    const Check c = check(r, kOem);
    EXPECT_EQ(c.found, Found::DllMissing);
    EXPECT_EQ(c.hive, Hive::LocalMachine);
    EXPECT_EQ(c.dll, kDll);
}

TEST(MakerFfbDriver, FullInstallIsInstalled) {
    FakeRegistry r;
    r.set(Hive::CurrentUser, kFfb, L"CLSID", kClsid);
    r.set(Hive::LocalMachine, kClass64, L"", kDll);
    r.files.insert(kDll);
    const Check c = check(r, kOem);
    EXPECT_TRUE(c.installed());
    EXPECT_EQ(c.dll, kDll);
}

// A bare file name is in the system folder; quotes come off.
TEST(MakerFfbDriver, BareOrQuotedDllName) {
    for (const std::wstring& named : {std::wstring(L"tmffbdrv.dll"), L"\"" + kDll + L"\""}) {
        FakeRegistry r;
        r.set(Hive::LocalMachine, kFfb, L"CLSID", kClsid);
        r.set(Hive::LocalMachine, kClass64, L"", named);
        r.files.insert(kDll);
        EXPECT_TRUE(check(r, kOem).installed());
    }
}

// The user's own class (HKCU Software\Classes) counts as a 64-bit HKCR sees it.
TEST(MakerFfbDriver, UsersOwnClassCounts) {
    FakeRegistry r;
    r.set(Hive::CurrentUser, kFfb, L"CLSID", kClsid);
    r.set(Hive::CurrentUser, L"Software\\Classes\\CLSID\\" + kClsid + L"\\InProcServer32", L"", kDll);
    r.files.insert(kDll);
    EXPECT_TRUE(check(r, kOem).installed());
}

// A stale HKCU entry next to a real install in HKLM: installed (HKLM's).
TEST(MakerFfbDriver, InstalledInEitherHiveWins) {
    FakeRegistry r;
    r.set(Hive::CurrentUser, kFfb, L"CLSID", L"{00000000-0000-0000-0000-000000000001}");
    r.set(Hive::LocalMachine, kFfb, L"CLSID", kClsid);
    r.set(Hive::LocalMachine, kClass64, L"", kDll);
    r.files.insert(kDll);
    const Check c = check(r, kOem);
    EXPECT_TRUE(c.installed());
    EXPECT_EQ(c.hive, Hive::LocalMachine);
}

// No entry, Windows' HID PID entry, WheelBri's own: no maker's driver, nothing to name.
TEST(MakerFfbDriver, NoOtherDriverEntry) {
    FakeRegistry none;
    EXPECT_EQ(check(none, kOem).found, Found::NoEntry);
    FakeRegistry pid;
    pid.set(Hive::LocalMachine, kFfb, L"CLSID", L"{EEC6993A-B3FD-11D2-A916-00C04FB98638}");
    EXPECT_EQ(check(pid, kOem).found, Found::NoEntry);
    FakeRegistry ours;
    ours.set(Hive::CurrentUser, kFfb, L"CLSID", kClsid);
    ours.set(Hive::CurrentUser, kFfb, L"WheelBri", L"1");
    ours.set(Hive::LocalMachine, kClass64, L"", kDll);
    ours.files.insert(kDll);
    EXPECT_EQ(check(ours, kOem).found, Found::NoEntry);
}

// The TMX (2026_TTRS_2 on a PC that never had a real TMX, 2026-12-05): the installer's entry in HKCU and HKLM and its
// class naming %SystemRoot%\system32\tmpid.dll (as Windows expands it), but the DLL only in the driver store, not
// there: not installed, NotInPlace (games got no force feedback). Once a real TMX put the DLL there: installed.
TEST(MakerFfbDriver, TheTmxEntryWithoutItsDllIsNotInPlace) {
    const std::wstring oem =
        L"System\\CurrentControlSet\\Control\\MediaProperties\\PrivateProperties\\Joystick\\OEM\\VID_044F&PID_B67F";
    const std::wstring ffb = oem + L"\\OEMForceFeedback";
    const std::wstring clsid(kThrustmasterPidClsid);
    const std::wstring dll = L"C:\\Windows\\system32\\tmpid.dll";
    FakeRegistry r;
    r.set(Hive::CurrentUser, ffb, L"CLSID", clsid);
    r.set(Hive::LocalMachine, ffb, L"CLSID", clsid);
    r.set(Hive::LocalMachine, L"SOFTWARE\\Classes\\CLSID\\" + clsid + L"\\InProcServer32", L"", dll);
    const Check c = check(r, oem);
    EXPECT_EQ(c.found, Found::DllMissing);
    EXPECT_EQ(c.hive, Hive::CurrentUser);   // DirectInput reads HKCU first
    EXPECT_EQ(c.dll, dll);
    EXPECT_EQ(stateOf(c), State::NotInPlace);

    r.files.insert(dll);
    EXPECT_EQ(stateOf(check(r, oem)), State::Installed);
}

// Every Check as the virtual wheel sees it: no maker's entry, its driver, or an entry with nothing behind it.
TEST(MakerFfbDriver, StateOfEveryCheck) {
    const auto of = [](const Found found) {
        Check c;
        c.found = found;
        return stateOf(c);
    };
    EXPECT_EQ(of(Found::NoEntry), State::None);
    EXPECT_EQ(of(Found::Installed), State::Installed);
    EXPECT_EQ(of(Found::NotRegistered), State::NotInPlace);
    EXPECT_EQ(of(Found::DllMissing), State::NotInPlace);
}

}  // namespace
}  // namespace wheelbri::maker_ffb_driver

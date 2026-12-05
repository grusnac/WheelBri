// SPDX-License-Identifier: GPL-3.0-or-later
#include "wheelbri/MakerFfbDriver.hpp"

#include "wheelbri/LogitechFfbDriver.hpp"

#include <utility>

namespace wheelbri::maker_ffb_driver {

namespace {

// The registration's DLL as a path: quotes taken off; a bare file name is in the system folder (LoadLibrary would
// find it there first).
std::wstring dllPath(Registry& registry, std::wstring text) {
    if (text.size() >= 2 && text.front() == L'"' && text.back() == L'"') text = text.substr(1, text.size() - 2);
    if (text.empty() || text.find_first_of(L"\\/") != std::wstring::npos) return text;
    std::wstring folder = registry.systemFolder();
    if (folder.empty()) return text;
    if (folder.back() != L'\\') folder += L'\\';
    return folder + text;
}

Check checkEntry(Registry& registry, const Hive hive, const std::wstring& oemKey) {
    Check result;
    const std::wstring path = oemKey + L"\\OEMForceFeedback";
    const std::wstring clsid = registry.text(hive, path, L"CLSID").value_or(L"");
    if (!logitech_ffb::isOtherDriver(clsid, registry.hasValue(hive, path, L"WheelBri"))) return result;
    result.hive = hive;
    result.clsid = clsid;
    result.found = Found::NotRegistered;
    // Its 64-bit class, as a 64-bit HKCR sees it: the user's first, then the machine's.
    const std::wstring sub = L"\\CLSID\\" + clsid + L"\\InProcServer32";
    for (const auto& [classes, root] : {std::pair{Hive::CurrentUser, L"Software\\Classes"},
                                        std::pair{Hive::LocalMachine, L"SOFTWARE\\Classes"}}) {
        const auto dll = registry.text(classes, root + sub, L"");
        if (!dll || dll->empty()) continue;
        result.dll = dllPath(registry, *dll);
        result.found = registry.isFile(result.dll) ? Found::Installed : Found::DllMissing;
        return result;
    }
    return result;
}

}  // namespace

Check check(Registry& registry, const std::wstring& oemKey) {
    Check first;
    for (const Hive hive : {Hive::CurrentUser, Hive::LocalMachine}) {
        Check c = checkEntry(registry, hive, oemKey);
        if (c.installed()) return c;
        if (first.found == Found::NoEntry) first = std::move(c);
    }
    return first;
}

std::wstring entryPath(const Check& check, const std::wstring& oemKey) {
    return std::wstring(check.hive == Hive::CurrentUser ? L"HKCU\\" : L"HKLM\\") + oemKey + L"\\OEMForceFeedback";
}

State stateOf(const Check& check) {
    switch (check.found) {
        case Found::Installed: return State::Installed;
        case Found::NoEntry: return State::None;
        case Found::NotRegistered:
        case Found::DllMissing: return State::NotInPlace;
    }
    return State::None;
}

}  // namespace wheelbri::maker_ffb_driver

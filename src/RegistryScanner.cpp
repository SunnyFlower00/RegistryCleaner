#include "RegistryScanner.h"
#include "RegistryReader.h"
#include "Utils.h"

namespace {
const wchar_t* kUninstall = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall";
}

std::vector<RegistryItem> RegistryScanner::Scan() {
    found_.clear();
    total_ = 0;
    ScanHive(HKEY_LOCAL_MACHINE, RegHive::LocalMachine64, KEY_WOW64_64KEY);
    ScanHive(HKEY_LOCAL_MACHINE, RegHive::LocalMachine32, KEY_WOW64_32KEY);
    ScanHive(HKEY_CURRENT_USER,  RegHive::CurrentUser,    KEY_WOW64_64KEY);
    return found_;
}

void RegistryScanner::ScanHive(HKEY root, RegHive hive, REGSAM view) {
    HKEY uninstall;
    if (RegOpenKeyExW(root, kUninstall, 0, KEY_READ | view, &uninstall) != ERROR_SUCCESS)
        return;

    wchar_t subName[256];
    for (DWORD i = 0;; ++i) {
        DWORD len = 256;
        LONG r = RegEnumKeyExW(uninstall, i, subName, &len, nullptr, nullptr, nullptr, nullptr);
        if (r == ERROR_NO_MORE_ITEMS) break;
        if (r != ERROR_SUCCESS) continue;

        HKEY sub;
        if (RegOpenKeyExW(uninstall, subName, 0, KEY_READ | view, &sub) != ERROR_SUCCESS)
            continue;

        std::wstring displayName, installLoc, uninstStr, iconPath;
        DWORD sysComp = 0;
        RegistryReader::ReadString(sub, L"DisplayName", displayName);
        RegistryReader::ReadString(sub, L"InstallLocation", installLoc);
        RegistryReader::ReadString(sub, L"UninstallString", uninstStr);
        RegistryReader::ReadString(sub, L"DisplayIcon", iconPath);
        RegistryReader::ReadDword(sub, L"SystemComponent", sysComp);
        RegCloseKey(sub);

        if (sysComp == 1 || displayName.empty()) continue;
        ++total_;

        installLoc = Utils::Trim(installLoc);
        std::wstring reason;
        std::wstring checked;
        bool partial = false;

        if (!installLoc.empty() && Utils::PathMissing(installLoc)) {
            reason = L"папка установки не существует: " + installLoc;
            checked = installLoc;
        } else if (!uninstStr.empty() && !Utils::IsMsiCommand(uninstStr)) {
            std::wstring exe = Utils::ExtractExePath(uninstStr);
            if (Utils::IsAbsolutePath(exe) && Utils::PathMissing(exe)) {
                reason = L"деинсталлятор не найден: " + exe;
                checked = exe;
                size_t p = exe.find_last_of(L"\\/");
                if (p != std::wstring::npos && !Utils::PathMissing(exe.substr(0, p)))
                    partial = true;
            }
        }

        bool aliveByIcon = false;
        if (!iconPath.empty()) {
            std::wstring ip = Utils::ExtractExePath(iconPath);
            if (Utils::IsAbsolutePath(ip) && !Utils::MissingExact(ip)) aliveByIcon = true;
        }

        if (!reason.empty() && !aliveByIcon) {
            std::wstring low = Utils::ToLower(reason);
            bool risky = partial
                      || Utils::DriveMissing(checked)
                      || Utils::LooksRelocated(checked)
                      || low.find(L"package cache") != std::wstring::npos
                      || low.find(L"\\windows\\") != std::wstring::npos;
            found_.emplace_back(ItemCategory::Uninstall, hive,
                                std::wstring(kUninstall) + L"\\" + subName, L"",
                                displayName, reason, !risky, checked);
        }
    }
    RegCloseKey(uninstall);
}
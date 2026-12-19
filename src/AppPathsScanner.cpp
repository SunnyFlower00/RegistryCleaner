#include "AppPathsScanner.h"
#include "RegistryReader.h"
#include "Utils.h"

namespace {
const wchar_t* kAppPaths = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths";
}

std::vector<RegistryItem> AppPathsScanner::Scan() {
    found_.clear();
    total_ = 0;
    ScanHive(HKEY_LOCAL_MACHINE, RegHive::LocalMachine64, KEY_WOW64_64KEY);
    ScanHive(HKEY_LOCAL_MACHINE, RegHive::LocalMachine32, KEY_WOW64_32KEY);
    ScanHive(HKEY_CURRENT_USER,  RegHive::CurrentUser,    KEY_WOW64_64KEY);
    return found_;
}

void AppPathsScanner::ScanHive(HKEY root, RegHive hive, REGSAM view) {
    HKEY parent;
    if (RegOpenKeyExW(root, kAppPaths, 0, KEY_READ | view, &parent) != ERROR_SUCCESS)
        return;

    wchar_t sub[256];
    for (DWORD i = 0;; ++i) {
        DWORD len = 256;
        LONG r = RegEnumKeyExW(parent, i, sub, &len, nullptr, nullptr, nullptr, nullptr);
        if (r == ERROR_NO_MORE_ITEMS) break;
        if (r != ERROR_SUCCESS) continue;

        HKEY k;
        if (RegOpenKeyExW(parent, sub, 0, KEY_READ | view, &k) != ERROR_SUCCESS) continue;
        std::wstring def;
        RegistryReader::ReadString(k, L"", def);   // значение по умолчанию = путь к exe
        RegCloseKey(k);
        if (def.empty()) continue;
        ++total_;

        std::wstring exe = Utils::ExtractExeFile(Utils::ExpandEnv(def));
        if (exe.empty() || !Utils::PathMissing(exe)) continue;

        std::wstring keyPath = std::wstring(kAppPaths) + L"\\" + sub;
        found_.emplace_back(ItemCategory::AppPaths, hive, keyPath, L"", sub,
                            L"файл приложения не найден: " + exe,
                            Utils::ConfidentlyStale(exe), exe);
    }
    RegCloseKey(parent);
}
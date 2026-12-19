#include "AutorunScanner.h"
#include "RegistryReader.h"
#include "Utils.h"

std::vector<RegistryItem> AutorunScanner::Scan() {
    found_.clear();
    total_ = 0;

    const wchar_t* keys[] = {
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run",
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\RunOnce"
    };
    const RegHive hives[] = { RegHive::LocalMachine64, RegHive::LocalMachine32, RegHive::CurrentUser };

    for (RegHive h : hives)
        for (const wchar_t* k : keys)
            ScanKey(h, k);
    return found_;
}

void AutorunScanner::ScanKey(RegHive hive, const std::wstring& keyPath) {
    HKEY key;
    if (RegOpenKeyExW(RootOf(hive), keyPath.c_str(), 0, KEY_READ | ViewOf(hive), &key) != ERROR_SUCCESS)
        return;

    DWORD count = 0, maxName = 0;
    RegQueryInfoKeyW(key, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                     &count, &maxName, nullptr, nullptr, nullptr);

    std::vector<wchar_t> nameBuf(maxName + 2);
    for (DWORD i = 0; i < count; ++i) {
        DWORD len = maxName + 1, type = 0;
        if (RegEnumValueW(key, i, nameBuf.data(), &len, nullptr, &type, nullptr, nullptr) != ERROR_SUCCESS)
            continue;
        if (type != REG_SZ && type != REG_EXPAND_SZ) continue;

        std::wstring valueName(nameBuf.data(), len);
        if (valueName.empty()) continue;

        std::wstring command;
        if (!RegistryReader::ReadString(key, valueName.c_str(), command)) continue;
        ++total_;

        // проверяем только понятные случаи: абсолютный путь к .exe
        std::wstring exe = Utils::ExtractExeFile(Utils::ExpandEnv(command));
        if (exe.empty() || !Utils::PathMissing(exe)) continue;

        found_.emplace_back(ItemCategory::Autorun, hive, keyPath, valueName, valueName,
                            L"файл автозапуска не найден: " + exe,
                            Utils::ConfidentlyStale(exe), exe);
    }
    RegCloseKey(key);
}
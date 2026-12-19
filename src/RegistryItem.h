#pragma once
#include <string>
#include <utility>
#include "Platform.h"

enum class RegHive { LocalMachine64, LocalMachine32, CurrentUser };
enum class ItemCategory { Uninstall, Autorun, AppPaths };

inline HKEY RootOf(RegHive h) {
    return h == RegHive::CurrentUser ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE;
}
inline REGSAM ViewOf(RegHive h) {
    return h == RegHive::LocalMachine32 ? KEY_WOW64_32KEY : KEY_WOW64_64KEY;
}

// Одна найденная запись: либо ключ реестра целиком, либо значение внутри ключа
class RegistryItem {
public:
    RegistryItem(ItemCategory category, RegHive hive, std::wstring keyPath, std::wstring valueName,
                 std::wstring name, std::wstring reason, bool confident, std::wstring path)
        : category_(category), hive_(hive), keyPath_(std::move(keyPath)),
          valueName_(std::move(valueName)), name_(std::move(name)),
          reason_(std::move(reason)), confident_(confident), path_(std::move(path)) {}

    ItemCategory Category() const { return category_; }
    RegHive Hive() const { return hive_; }
    const std::wstring& KeyPath() const { return keyPath_; }      // от "SOFTWARE\..." (без корня)
    const std::wstring& ValueName() const { return valueName_; }  // пусто, если запись = ключ
    const std::wstring& Name() const { return name_; }
    const std::wstring& Reason() const { return reason_; }
    const std::wstring& Path() const { return path_; }            // путь, который проверяли
    bool IsConfident() const { return confident_; }
    bool IsValue() const { return !valueName_.empty(); }

    // Последний элемент пути ключа (для Uninstall это имя подраздела)
    std::wstring KeyName() const {
        size_t p = keyPath_.find_last_of(L'\\');
        return p == std::wstring::npos ? keyPath_ : keyPath_.substr(p + 1);
    }

    std::wstring CategoryLabel() const {
        switch (category_) {
            case ItemCategory::Uninstall: return L"Программы";
            case ItemCategory::Autorun:   return L"Автозапуск";
            default:                      return L"App Paths";
        }
    }
    std::wstring CategoryTag() const {
        switch (category_) {
            case ItemCategory::Uninstall: return L"Uninstall";
            case ItemCategory::Autorun:   return L"Autorun";
            default:                      return L"AppPaths";
        }
    }

    std::wstring HiveLabel() const {
        switch (hive_) {
            case RegHive::LocalMachine64: return L"HKLM (64-bit)";
            case RegHive::LocalMachine32: return L"HKLM (32-bit)";
            default:                      return L"HKCU";
        }
    }
    std::wstring HiveTag() const {
        switch (hive_) {
            case RegHive::LocalMachine64: return L"HKLM64";
            case RegHive::LocalMachine32: return L"HKLM32";
            default:                      return L"HKCU";
        }
    }

    // Путь для reg.exe
    std::wstring FullRegPath() const {
        return std::wstring(hive_ == RegHive::CurrentUser ? L"HKCU" : L"HKLM") + L"\\" + keyPath_;
    }
    const wchar_t* RegViewFlag() const {
        return hive_ == RegHive::LocalMachine32 ? L"/reg:32" : L"/reg:64";
    }

    // Путь для regedit (для 32-битного представления добавляется WOW6432Node)
    std::wstring RegeditPath() const {
        if (hive_ == RegHive::CurrentUser) return L"HKEY_CURRENT_USER\\" + keyPath_;
        if (hive_ == RegHive::LocalMachine32 && keyPath_.rfind(L"SOFTWARE\\", 0) == 0)
            return L"HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node\\" + keyPath_.substr(9);
        return L"HKEY_LOCAL_MACHINE\\" + keyPath_;
    }

    // Для журнала
    std::wstring Describe() const {
        return FullRegPath() + (IsValue() ? L" -> " + valueName_ : L"");
    }

    // Ключ игнор-списка (для Uninstall совместим со старым ignored.txt)
    std::wstring IgnoreKey() const {
        if (category_ == ItemCategory::Uninstall) return HiveTag() + L"|" + KeyName();
        return CategoryTag() + L"|" + HiveTag() + L"|" + keyPath_ + L"|" + valueName_;
    }

private:
    ItemCategory category_;
    RegHive hive_;
    std::wstring keyPath_;
    std::wstring valueName_;
    std::wstring name_;
    std::wstring reason_;
    bool confident_;
    std::wstring path_;
};
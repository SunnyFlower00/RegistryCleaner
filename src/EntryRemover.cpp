#include "EntryRemover.h"
#include "Platform.h"
#include "Utils.h"

typedef LONG (WINAPI *RegDeleteTreeW_t)(HKEY, LPCWSTR);

static RegDeleteTreeW_t LoadRegDeleteTree() {
    HMODULE lib = GetModuleHandleW(L"advapi32.dll");
    if (!lib) lib = LoadLibraryW(L"advapi32.dll");
    if (!lib) return nullptr;
    return reinterpret_cast<RegDeleteTreeW_t>(
        reinterpret_cast<void*>(GetProcAddress(lib, "RegDeleteTreeW")));
}

// Защита: удалять можно только записи из известных мест реестра
static bool IsAllowed(const RegistryItem& e) {
    const std::wstring cv = L"software\\microsoft\\windows\\currentversion\\";
    const std::wstring kp = Utils::ToLower(e.KeyPath());

    if (e.IsValue())
        return e.Category() == ItemCategory::Autorun && (kp == cv + L"run" || kp == cv + L"runonce");

    std::wstring prefix;
    if (e.Category() == ItemCategory::Uninstall) prefix = cv + L"uninstall\\";
    else if (e.Category() == ItemCategory::AppPaths) prefix = cv + L"app paths\\";
    else return false;

    if (kp.size() <= prefix.size() || kp.compare(0, prefix.size(), prefix) != 0) return false;
    return kp.find(L'\\', prefix.size()) == std::wstring::npos;   // ровно один уровень
}

static std::wstring OpenError(LONG r) {
    return L"не удалось открыть ключ, код " + Utils::Num(r) +
           (r == ERROR_ACCESS_DENIED ? L" (нужен запуск от имени администратора)" : L"");
}

bool EntryRemover::Remove(const RegistryItem& e, std::wstring& error) {
    if (!IsAllowed(e)) {
        error = L"путь не входит в список разрешённых для удаления";
        return false;
    }

    HKEY root = RootOf(e.Hive());
    REGSAM view = ViewOf(e.Hive());

    if (e.IsValue()) {
        HKEY key;
        LONG r = RegOpenKeyExW(root, e.KeyPath().c_str(), 0, KEY_SET_VALUE | view, &key);
        if (r != ERROR_SUCCESS) { error = OpenError(r); return false; }
        r = RegDeleteValueW(key, e.ValueName().c_str());
        RegCloseKey(key);
        if (r != ERROR_SUCCESS) { error = L"код ошибки " + Utils::Num(r); return false; }
        return true;
    }

    RegDeleteTreeW_t deleteTree = LoadRegDeleteTree();
    if (!deleteTree) { error = L"функция RegDeleteTreeW недоступна"; return false; }

    size_t p = e.KeyPath().find_last_of(L'\\');
    std::wstring parentPath = e.KeyPath().substr(0, p);
    std::wstring leaf = e.KeyPath().substr(p + 1);

    HKEY parent;
    LONG r = RegOpenKeyExW(root, parentPath.c_str(), 0, KEY_READ | KEY_WRITE | view, &parent);
    if (r != ERROR_SUCCESS) { error = OpenError(r); return false; }
    r = deleteTree(parent, leaf.c_str());
    RegCloseKey(parent);
    if (r != ERROR_SUCCESS) { error = L"код ошибки " + Utils::Num(r); return false; }
    return true;
}
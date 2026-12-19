#include "RegistryReader.h"
#include <cwchar>

namespace RegistryReader {

bool ReadString(HKEY key, const wchar_t* value, std::wstring& out) {
    DWORD type = 0, size = 0;
    if (RegQueryValueExW(key, value, nullptr, &type, nullptr, &size) != ERROR_SUCCESS)
        return false;
    if (type != REG_SZ && type != REG_EXPAND_SZ)
        return false;

    std::wstring buf(size / sizeof(wchar_t) + 1, L'\0');
    DWORD sz = size;
    if (RegQueryValueExW(key, value, nullptr, nullptr,
                         reinterpret_cast<LPBYTE>(&buf[0]), &sz) != ERROR_SUCCESS)
        return false;
    buf.resize(wcslen(buf.c_str()));

    if (type == REG_EXPAND_SZ) {
        DWORD n = ExpandEnvironmentStringsW(buf.c_str(), nullptr, 0);
        if (n > 0) {
            std::wstring e(n, L'\0');
            ExpandEnvironmentStringsW(buf.c_str(), &e[0], n);
            e.resize(n - 1);
            buf = e;
        }
    }
    out = buf;
    return true;
}

bool ReadDword(HKEY key, const wchar_t* value, DWORD& out) {
    DWORD type = 0, size = sizeof(DWORD);
    return RegQueryValueExW(key, value, nullptr, &type,
                            reinterpret_cast<LPBYTE>(&out), &size) == ERROR_SUCCESS
           && type == REG_DWORD;
}

} // namespace RegistryReader
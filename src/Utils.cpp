#include "Utils.h"
#include "Platform.h"
#include <cwctype>

namespace Utils {

std::wstring Num(size_t n) {
    if (n == 0) return L"0";
    std::wstring s;
    while (n > 0) {
        s.insert(s.begin(), static_cast<wchar_t>(L'0' + (n % 10)));
        n /= 10;
    }
    return s;
}

std::wstring Pad2(size_t v) {
    std::wstring s = Num(v);
    return s.size() < 2 ? L"0" + s : s;
}

std::wstring ToLower(std::wstring s) {
    for (auto& c : s) c = towlower(c);
    return s;
}

std::wstring Trim(std::wstring s) {
    const wchar_t* ws = L" \t\r\n\"";
    size_t a = s.find_first_not_of(ws);
    if (a == std::wstring::npos) return L"";
    size_t b = s.find_last_not_of(ws);
    return s.substr(a, b - a + 1);
}

std::wstring ExeDir() {
    wchar_t buf[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring p(buf, n);
    size_t pos = p.find_last_of(L"\\/");
    return pos == std::wstring::npos ? L"." : p.substr(0, pos);
}

bool MissingExact(const std::wstring& path) {
    if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) return false;
    DWORD e = GetLastError();
    return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
}

bool PathMissing(const std::wstring& path) {
    if (!MissingExact(path)) return false;
    size_t pos = ToLower(path).find(L"\\system32\\");
    if (pos != std::wstring::npos) {
        std::wstring alt = path;
        alt.replace(pos, 10, L"\\SysWOW64\\");
        if (!MissingExact(alt)) return false;
    }
    return true;
}

bool DriveMissing(const std::wstring& path) {
    if (path.size() < 3 || path[1] != L':') return false;
    return MissingExact(path.substr(0, 3));
}

std::wstring ExtractExePath(const std::wstring& command) {
    std::wstring s = command;
    size_t start = s.find_first_not_of(L" \t");
    if (start == std::wstring::npos) return L"";
    s = s.substr(start);

    if (s[0] == L'"') {
        size_t end = s.find(L'"', 1);
        if (end == std::wstring::npos) return s.substr(1);
        return s.substr(1, end - 1);
    }
    size_t pos = ToLower(s).find(L".exe");
    if (pos != std::wstring::npos) return s.substr(0, pos + 4);

    // вид "C:\app\icon.ico,0": отрезаем индекс значка
    size_t comma = s.find_last_of(L',');
    size_t slash = s.find_last_of(L"\\/");
    if (comma != std::wstring::npos && (slash == std::wstring::npos || comma > slash))
        s = s.substr(0, comma);
    return s;
}

bool IsMsiCommand(const std::wstring& command) {
    std::wstring low = ToLower(command);
    return low.find(L"msiexec") != std::wstring::npos
        || low.find(L"rundll32") != std::wstring::npos;
}

bool IsAbsolutePath(const std::wstring& p) {
    if (p.size() >= 3 && p[1] == L':' && (p[2] == L'\\' || p[2] == L'/')) return true;
    return p.size() >= 2 && p[0] == L'\\' && p[1] == L'\\';   // сетевой путь
}

std::string ToUtf8(const std::wstring& s) {
    if (s.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string out(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &out[0], n, nullptr, nullptr);
    return out;
}

std::wstring FromUtf8(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring out(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &out[0], n);
    return out;
}

bool ReadFileUtf8(const std::wstring& path, std::wstring& out) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD size = GetFileSize(h, nullptr);
    std::string buf(size, '\0');
    DWORD read = 0;
    BOOL ok = (size == 0) ? TRUE : ReadFile(h, &buf[0], size, &read, nullptr);
    CloseHandle(h);
    if (!ok) return false;
    buf.resize(read);
    if (buf.size() >= 3 && (unsigned char)buf[0] == 0xEF &&
        (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF)
        buf.erase(0, 3);
    out = FromUtf8(buf);
    return true;
}

bool WriteFileUtf8(const std::wstring& path, const std::wstring& text, bool bom) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = true;
    if (bom) {
        const unsigned char b[3] = { 0xEF, 0xBB, 0xBF };
        ok = WriteFile(h, b, 3, &written, nullptr) != FALSE;
    }
    std::string bytes = ToUtf8(text);
    if (ok && !bytes.empty())
        ok = WriteFile(h, bytes.data(), (DWORD)bytes.size(), &written, nullptr) != FALSE;
    CloseHandle(h);
    return ok;
}

std::wstring Timestamp() {
    SYSTEMTIME t;
    GetLocalTime(&t);
    return Num(t.wYear) + L"-" + Pad2(t.wMonth) + L"-" + Pad2(t.wDay) + L" " +
           Pad2(t.wHour) + L":" + Pad2(t.wMinute) + L":" + Pad2(t.wSecond);
}

std::wstring ExpandEnv(const std::wstring& s) {
    if (s.find(L'%') == std::wstring::npos) return s;
    DWORD n = ExpandEnvironmentStringsW(s.c_str(), nullptr, 0);
    if (n == 0) return s;
    std::wstring r(n, L'\0');
    ExpandEnvironmentStringsW(s.c_str(), &r[0], n);
    r.resize(n - 1);
    return r;
}

std::wstring ExtractExeFile(const std::wstring& command) {
    std::wstring p = ExtractExePath(command);
    std::wstring low = ToLower(p);
    if (low.size() < 5 || low.compare(low.size() - 4, 4, L".exe") != 0) return L"";
    return IsAbsolutePath(p) ? p : L"";
}

// Предполагается, что файл уже признан отсутствующим
bool ConfidentlyStale(const std::wstring& p) {
    if (DriveMissing(p) || LooksRelocated(p)) return false;
    std::wstring low = ToLower(p);
    if (low.find(L"\\windows\\") != std::wstring::npos ||
        low.find(L"package cache") != std::wstring::npos) return false;
    size_t pos = p.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return false;
    return PathMissing(p.substr(0, pos));      // нет и папки программы
}

bool LooksRelocated(const std::wstring& path) {
    if (path.size() < 4 || path[1] != L':') return false;

    std::wstring rest = path.substr(3);                 // после "D:\"
    while (!rest.empty() && (rest.back() == L'\\' || rest.back() == L'/'))
        rest.pop_back();
    size_t sl = rest.find_first_of(L"\\/");
    std::wstring folder = (sl == std::wstring::npos) ? rest : rest.substr(0, sl);
    if (folder.empty()) return false;

    const wchar_t drives[2] = { path[0], L'C' };
    const wchar_t* bases[] = { L":\\Program Files\\", L":\\Program Files (x86)\\" };

    for (wchar_t d : drives) {
        for (const wchar_t* b : bases) {
            std::wstring candidate = std::wstring(1, d) + b + folder;
            if (!MissingExact(candidate)) return true;
        }
    }
    return false;
}

} // namespace Utils
#include "ReportExporter.h"
#include "Utils.h"

static std::wstring Quote(const std::wstring& s) {
    std::wstring r = L"\"";
    for (wchar_t c : s) {
        if (c == L'"') r += L"\"\"";
        else r += c;
    }
    return r + L"\"";
}

bool ReportExporter::SaveCsv(const std::wstring& path, const std::vector<UninstallEntry>& entries,
                             const IgnoreList& ignore) {
    std::wstring t = L"Программа;Статус;Раздел;Ключ;Причина;Путь\r\n";
    for (const auto& e : entries) {
        std::wstring status = ignore.Contains(e) ? L"Игнорируется"
                            : e.IsConfident()    ? L"Высокая уверенность"
                                                 : L"Нужна проверка";
        t += Quote(e.Name()) + L";" + Quote(status) + L";" + Quote(e.HiveLabel()) + L";" +
             Quote(e.KeyName()) + L";" + Quote(e.Reason()) + L";" + Quote(e.Path()) + L"\r\n";
    }
    return Utils::WriteFileUtf8(path, t, true);   // BOM нужен, чтобы Excel понял кодировку
}
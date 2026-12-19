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

bool ReportExporter::SaveCsv(const std::wstring& path, const std::vector<RegistryItem>& entries,
                             const IgnoreList& ignore) {
    std::wstring t = L"Категория;Программа;Статус;Раздел;Ключ;Значение;Причина;Путь\r\n";
    for (const auto& e : entries) {
        std::wstring status = ignore.Contains(e) ? L"Игнорируется"
                            : e.IsConfident()    ? L"Высокая уверенность"
                                                 : L"Нужна проверка";
        t += Quote(e.CategoryLabel()) + L";" + Quote(e.Name()) + L";" + Quote(status) + L";" +
             Quote(e.HiveLabel()) + L";" + Quote(e.KeyPath()) + L";" + Quote(e.ValueName()) + L";" +
             Quote(e.Reason()) + L";" + Quote(e.Path()) + L"\r\n";
    }
    return Utils::WriteFileUtf8(path, t, true);
}
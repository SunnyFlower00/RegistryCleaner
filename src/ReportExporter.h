#pragma once
#include <string>
#include <vector>
#include "UninstallEntry.h"
#include "IgnoreList.h"

class ReportExporter {
public:
    // Сохраняет все найденные записи в CSV (UTF-8, разделитель ";")
    static bool SaveCsv(const std::wstring& path, const std::vector<UninstallEntry>& entries,
                        const IgnoreList& ignore);
};
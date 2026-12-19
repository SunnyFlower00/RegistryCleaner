#pragma once
#include <vector>
#include "IScanner.h"

// App Paths: пути запуска программ по имени exe, указывающие на несуществующий файл
class AppPathsScanner : public IScanner {
public:
    std::wstring Name() const override { return L"App Paths"; }
    std::vector<RegistryItem> Scan() override;
    int TotalChecked() const override { return total_; }

private:
    void ScanHive(HKEY root, RegHive hive, REGSAM view);

    std::vector<RegistryItem> found_;
    int total_ = 0;
};
#pragma once
#include <vector>
#include "IScanner.h"

// Автозапуск: значения в Run и RunOnce, указывающие на несуществующий exe
class AutorunScanner : public IScanner {
public:
    std::wstring Name() const override { return L"Автозапуск"; }
    std::vector<RegistryItem> Scan() override;
    int TotalChecked() const override { return total_; }

private:
    void ScanKey(RegHive hive, const std::wstring& keyPath);

    std::vector<RegistryItem> found_;
    int total_ = 0;
};
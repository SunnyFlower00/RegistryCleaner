#pragma once
#include <string>
#include <vector>
#include "IScanner.h"

// Установленные программы: раздел Uninstall
class RegistryScanner : public IScanner {
public:
    std::wstring Name() const override { return L"Установленные программы"; }
    std::vector<RegistryItem> Scan() override;
    int TotalChecked() const override { return total_; }

private:
    void ScanHive(HKEY root, RegHive hive, REGSAM view);

    std::vector<RegistryItem> found_;
    int total_ = 0;
};
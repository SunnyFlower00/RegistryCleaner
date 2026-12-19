#pragma once
#include <string>
#include <vector>
#include "RegistryItem.h"

// Общий интерфейс сканера: окно работает с любой категорией одинаково
class IScanner {
public:
    virtual ~IScanner() = default;

    virtual std::wstring Name() const = 0;               // название категории
    virtual std::vector<RegistryItem> Scan() = 0;        // найденные устаревшие записи
    virtual int TotalChecked() const = 0;                // сколько записей проверено
};
#pragma once
#include <string>
#include "RegistryItem.h"

class EntryRemover {
public:
    // Удаляет ключ записи из реестра. При неудаче пишет причину в error.
    static bool Remove(const RegistryItem& entry, std::wstring& error);
};
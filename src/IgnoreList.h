#pragma once
#include <set>
#include <string>
#include "RegistryItem.h"

// Список записей, которые не нужно предлагать к удалению (хранится в ignored.txt рядом с exe)
class IgnoreList {
public:
    IgnoreList();
    bool Load();
    bool Save() const;

    bool Contains(const RegistryItem& e) const;
    void Add(const RegistryItem& e);
    void Remove(const RegistryItem& e);
    void Clear();
    size_t Count() const { return keys_.size(); }

private:
    static std::wstring KeyOf(const RegistryItem& e);

    std::wstring path_;
    std::set<std::wstring> keys_;
};
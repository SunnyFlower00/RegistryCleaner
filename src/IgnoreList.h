#pragma once
#include <set>
#include <string>
#include "UninstallEntry.h"

// Список записей, которые не нужно предлагать к удалению (хранится в ignored.txt рядом с exe)
class IgnoreList {
public:
    IgnoreList();
    bool Load();
    bool Save() const;

    bool Contains(const UninstallEntry& e) const;
    void Add(const UninstallEntry& e);
    void Remove(const UninstallEntry& e);
    void Clear();
    size_t Count() const { return keys_.size(); }

private:
    static std::wstring KeyOf(const UninstallEntry& e);

    std::wstring path_;
    std::set<std::wstring> keys_;
};
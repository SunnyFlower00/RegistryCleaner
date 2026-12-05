#include "IgnoreList.h"
#include "Utils.h"

IgnoreList::IgnoreList() : path_(Utils::ExeDir() + L"\\ignored.txt") {}

std::wstring IgnoreList::KeyOf(const UninstallEntry& e) {
    return e.HiveTag() + L"|" + e.KeyName();
}

bool IgnoreList::Load() {
    keys_.clear();
    std::wstring text;
    if (!Utils::ReadFileUtf8(path_, text)) return false;

    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find(L'\n', start);
        if (end == std::wstring::npos) end = text.size();
        std::wstring line = Utils::Trim(text.substr(start, end - start));
        if (!line.empty()) keys_.insert(line);
        start = end + 1;
    }
    return true;
}

bool IgnoreList::Save() const {
    std::wstring text;
    for (const auto& k : keys_) text += k + L"\r\n";
    return Utils::WriteFileUtf8(path_, text, false);
}

bool IgnoreList::Contains(const UninstallEntry& e) const { return keys_.count(KeyOf(e)) > 0; }
void IgnoreList::Add(const UninstallEntry& e)           { keys_.insert(KeyOf(e)); }
void IgnoreList::Remove(const UninstallEntry& e)        { keys_.erase(KeyOf(e)); }
void IgnoreList::Clear()                                { keys_.clear(); }
#pragma once
#include <string>

// Журнал действий: actions.log рядом с exe (дописывается в конец)
class ActionLog {
public:
    static void Write(const std::wstring& action, const std::wstring& details);
    static std::wstring FilePath();
};
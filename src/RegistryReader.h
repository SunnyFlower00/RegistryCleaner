#pragma once
#include <string>
#include "Platform.h"

// Чтение значений реестра (общее для всех сканеров)
namespace RegistryReader {
    bool ReadString(HKEY key, const wchar_t* value, std::wstring& out);  // REG_SZ / REG_EXPAND_SZ (раскрывает %VAR%)
    bool ReadDword(HKEY key, const wchar_t* value, DWORD& out);
}
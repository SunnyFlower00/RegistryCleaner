#include "ActionLog.h"
#include "Platform.h"
#include "Utils.h"

std::wstring ActionLog::FilePath() {
    return Utils::ExeDir() + L"\\actions.log";
}

void ActionLog::Write(const std::wstring& action, const std::wstring& details) {
    std::wstring clean = details;
    for (auto& c : clean) if (c == L'\r' || c == L'\n') c = L' ';

    std::wstring line = Utils::Timestamp() + L" | " + action + L" | " + clean + L"\r\n";

    HANDLE h = CreateFileW(FilePath().c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;

    DWORD written = 0;
    LARGE_INTEGER size = {};
    if (GetFileSizeEx(h, &size) && size.QuadPart == 0) {
        const unsigned char bom[3] = { 0xEF, 0xBB, 0xBF };
        WriteFile(h, bom, 3, &written, nullptr);
    }
    std::string bytes = Utils::ToUtf8(line);
    WriteFile(h, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr);
    CloseHandle(h);
}
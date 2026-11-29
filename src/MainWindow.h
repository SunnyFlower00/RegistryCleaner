#pragma once
#include "Platform.h"
#include <vector>
#include "UninstallEntry.h"

class MainWindow {
public:
    bool Create(HINSTANCE instance, int showCmd);
    int RunLoop();

private:
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT HandleMessage(UINT, WPARAM, LPARAM);

    void OnCreate();
    void OnSize();
    void OnNotify(LPARAM lParam);
    void OnCommand(int id);

    void Scan();
    void FillList();
    void SetAllChecks(bool onlyConfident, bool value);
    void DeleteChecked();
    void SetStatus(const std::wstring& text);

    void ShowContextMenu(int index);
    void OpenLocation(const UninstallEntry& e);
    void ShowInRegedit(const UninstallEntry& e);
    void CopyText(const std::wstring& text);

    HWND hwnd_ = nullptr;
    HWND list_ = nullptr;
    HWND status_ = nullptr;
    HWND btnScan_ = nullptr, btnSelect_ = nullptr, btnClear_ = nullptr, btnDelete_ = nullptr;
    HFONT font_ = nullptr;
    HINSTANCE instance_ = nullptr;

    std::vector<UninstallEntry> entries_;
    int total_ = 0;
};
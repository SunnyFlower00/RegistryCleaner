#pragma once
#include "Platform.h"
#include <string>
#include <vector>
#include <memory>
#include "IScanner.h"
#include "RegistryItem.h"
#include "IgnoreList.h"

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
    void ExportReport();
    void OpenLog();
    void ResetIgnore();
    void ToggleIgnore(size_t entryIndex);
    void UpdateButtons();
    bool IsChecked(HWND box) const;   // нужен для флажка "Показывать игнорируемые"
    void SetStatus(const std::wstring& text);

    void ShowContextMenu(int row);
    void OpenLocation(const RegistryItem& e);
    void ShowInRegedit(const RegistryItem& e);
    void CopyText(const std::wstring& text);

    HWND hwnd_ = nullptr;
    HWND list_ = nullptr;
    HWND status_ = nullptr;
    HWND btnScan_ = nullptr, btnSelect_ = nullptr, btnClear_ = nullptr, btnDelete_ = nullptr;
    HWND btnExport_ = nullptr, btnLog_ = nullptr, btnResetIgnore_ = nullptr;
    HWND chkShowIgnored_ = nullptr;
    bool isAdmin_ = false;
    HFONT font_ = nullptr;
    HINSTANCE instance_ = nullptr;

    std::vector<RegistryItem> entries_;   // все найденные записи
    std::vector<size_t> view_;              // строка таблицы -> индекс в entries_
    std::vector<std::unique_ptr<IScanner>> scanners_;
    IgnoreList ignore_;
    int total_ = 0;
};
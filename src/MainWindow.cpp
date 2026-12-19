#define UNICODE
#define _UNICODE
#include "MainWindow.h"
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <algorithm>
#ifndef LVS_EX_DOUBLEBUFFER
#define LVS_EX_DOUBLEBUFFER 0x00010000
#endif
#include "Utils.h"
#include "RegistryScanner.h"
#include "BackupManager.h"
#include "RestorePointManager.h"
#include "EntryRemover.h"
#include "ReportExporter.h"
#include "ActionLog.h"
#include "AutorunScanner.h"
#include "AppPathsScanner.h"

namespace {
const wchar_t* kClassName = L"RegistryCleanerWindow";

enum {
    ID_SCAN = 101, ID_SELECT = 102, ID_CLEAR = 103, ID_DELETE = 104,
    ID_LIST = 105, ID_STATUS = 106, ID_EXPORT = 107, ID_LOG = 108, ID_RESET_IGNORE = 109,
    ID_SHOW_IGNORED = 110,
    ID_MENU_OPEN = 201, ID_MENU_REGEDIT = 202, ID_MENU_COPY = 203, ID_MENU_IGNORE = 204
};

bool IsAdmin() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    DWORD elevated = 0, size = 0;
    BOOL ok = GetTokenInformation(token, static_cast<TOKEN_INFORMATION_CLASS>(20),
                                  &elevated, sizeof(elevated), &size);   // 20 = TokenElevation
    CloseHandle(token);
    return ok && elevated != 0;
}
}

// ---------- создание окна ----------

bool MainWindow::Create(HINSTANCE instance, int showCmd) {
    instance_ = instance;

    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES };
    InitCommonControlsEx(&icc);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = kClassName;
    wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    if (!RegisterClassExW(&wc)) return false;

    isAdmin_ = IsAdmin();
    std::wstring title = L"RegistryCleaner - очистка устаревших записей реестра";
    title += isAdmin_ ? L" (администратор)" : L" (режим просмотра)";

    ignore_.Load();

    scanners_.push_back(std::make_unique<RegistryScanner>());
    scanners_.push_back(std::make_unique<AutorunScanner>());
    scanners_.push_back(std::make_unique<AppPathsScanner>());

    hwnd_ = CreateWindowExW(0, kClassName, title.c_str(), WS_OVERLAPPEDWINDOW,
                            CW_USEDEFAULT, CW_USEDEFAULT, 1150, 620,
                            nullptr, nullptr, instance, this);
    if (!hwnd_) return false;

    ShowWindow(hwnd_, showCmd);
    UpdateWindow(hwnd_);
    ShowWindow(hwnd_, showCmd);
    UpdateWindow(hwnd_);
    ActionLog::Write(L"START", isAdmin_ ? L"запуск от администратора" : L"запуск в режиме просмотра");
    Scan();
    if (!isAdmin_)
        MessageBoxW(hwnd_,
            L"Программа запущена в режиме просмотра.\n"
            L"Запустите программу от имени администратора, чтобы удалять записи.",
            L"Режим просмотра", MB_OK | MB_ICONINFORMATION);
    return true;
}

int MainWindow::RunLoop() {
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

LRESULT CALLBACK MainWindow::WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    MainWindow* self = nullptr;
    if (m == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
        self = static_cast<MainWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = h;
    } else {
        self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    }
    if (self) return self->HandleMessage(m, w, l);
    return DefWindowProcW(h, m, w, l);
}

LRESULT MainWindow::HandleMessage(UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_CREATE:  OnCreate(); return 0;
        case WM_SIZE:    OnSize();   return 0;
        case WM_COMMAND: OnCommand(LOWORD(w)); return 0;
        case WM_NOTIFY:  OnNotify(l); return 0;
        case WM_GETMINMAXINFO: {
            auto* mm = reinterpret_cast<MINMAXINFO*>(l);
            mm->ptMinTrackSize.x = 900;
            mm->ptMinTrackSize.y = 380;
            return 0;
        }
        case WM_DESTROY:
            ActionLog::Write(L"EXIT", L"программа закрыта");
            if (font_) DeleteObject(font_);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd_, m, w, l);
}

void MainWindow::OnCreate() {
    NONCLIENTMETRICSW ncm = {};
    ncm.cbSize = sizeof(ncm);
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
    font_ = CreateFontIndirectW(&ncm.lfMessageFont);

    auto makeControl = [&](const wchar_t* cls, const wchar_t* text, int id, DWORD style) {
        HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | style,
                                 0, 0, 10, 10, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                 instance_, nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
        return c;
    };
    btnScan_        = makeControl(L"BUTTON", L"Сканировать", ID_SCAN, BS_PUSHBUTTON);
    btnSelect_      = makeControl(L"BUTTON", L"Отметить высокую уверенность", ID_SELECT, BS_PUSHBUTTON);
    btnClear_       = makeControl(L"BUTTON", L"Снять все", ID_CLEAR, BS_PUSHBUTTON);
    btnDelete_      = makeControl(L"BUTTON", L"Удалить выбранные", ID_DELETE, BS_PUSHBUTTON);
    btnExport_      = makeControl(L"BUTTON", L"Экспорт CSV", ID_EXPORT, BS_PUSHBUTTON);
    btnLog_         = makeControl(L"BUTTON", L"Журнал", ID_LOG, BS_PUSHBUTTON);
    btnResetIgnore_ = makeControl(L"BUTTON", L"Сбросить игнор", ID_RESET_IGNORE, BS_PUSHBUTTON);
    chkShowIgnored_ = makeControl(L"BUTTON", L"Показывать игнорируемые", ID_SHOW_IGNORED, BS_AUTOCHECKBOX);
    UpdateButtons();

    list_ = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                            WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                            0, 0, 10, 10, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_LIST)),
                            instance_, nullptr);
    SendMessageW(list_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    ListView_SetExtendedListViewStyle(list_,
        LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);

    struct Col { const wchar_t* title; int width; };
    const Col cols[] = { { L"Программа", 250 }, { L"Категория", 130 }, { L"Уверенность", 120 },
                         { L"Раздел", 110 }, { L"Причина", 650 } };
    for (int i = 0; i < 5; ++i) {
        LVCOLUMNW c = {};
        c.mask = LVCF_TEXT | LVCF_WIDTH;
        c.pszText = const_cast<LPWSTR>(cols[i].title);
        c.cx = cols[i].width;
        SendMessageW(list_, LVM_INSERTCOLUMNW, i, reinterpret_cast<LPARAM>(&c));
    }

    status_ = CreateWindowExW(0, STATUSCLASSNAMEW, L"", WS_CHILD | WS_VISIBLE,
                              0, 0, 0, 0, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_STATUS)),
                              instance_, nullptr);
    SendMessageW(status_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
}

void MainWindow::OnSize() {
    if (!list_) return;
    RECT rc;
    GetClientRect(hwnd_, &rc);

    SendMessageW(status_, WM_SIZE, 0, 0);
    RECT sr;
    GetWindowRect(status_, &sr);
    int statusH = sr.bottom - sr.top;

    const int pad = 8, btnH = 28, chkH = 22;
    int x = pad;
    auto place = [&](HWND b, int w) {
        MoveWindow(b, x, pad, w, btnH, TRUE);
        x += w + pad;
    };
    place(btnScan_, 110);
    place(btnSelect_, 230);
    place(btnClear_, 90);
    place(btnDelete_, 150);
    place(btnExport_, 110);
    place(btnLog_, 80);
    place(btnResetIgnore_, 130);

    int row2 = pad + btnH + 4;
    MoveWindow(chkShowIgnored_, pad, row2, 220, chkH, TRUE);

    int listTop = row2 + chkH + pad;
    MoveWindow(list_, 0, listTop, rc.right, rc.bottom - listTop - statusH, TRUE);
}

void MainWindow::OnCommand(int id) {
    switch (id) {
        case ID_SCAN:         Scan(); break;
        case ID_SELECT:       SetAllChecks(true, true); break;
        case ID_CLEAR:        SetAllChecks(false, false); break;
        case ID_DELETE:       DeleteChecked(); break;
        case ID_EXPORT:       ExportReport(); break;
        case ID_LOG:          OpenLog(); break;
        case ID_RESET_IGNORE: ResetIgnore(); break;
        case ID_SHOW_IGNORED: FillList(); break;
    }
}

void MainWindow::OnNotify(LPARAM lParam) {
    auto* hdr = reinterpret_cast<NMHDR*>(lParam);
    if (hdr->idFrom != ID_LIST || hdr->code != NM_RCLICK) return;

    POINT pt;
    GetCursorPos(&pt);
    ScreenToClient(list_, &pt);
    LVHITTESTINFO hi = {};
    hi.pt = pt;
    int row = ListView_HitTest(list_, &hi);
    if (row < 0) return;
    ListView_SetItemState(list_, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    ShowContextMenu(row);
}

// ---------- вспомогательное ----------

bool MainWindow::IsChecked(HWND box) const {
    return SendMessageW(box, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

void MainWindow::UpdateButtons() {
    EnableWindow(btnDelete_, isAdmin_ ? TRUE : FALSE);
}

void MainWindow::SetStatus(const std::wstring& text) {
    SendMessageW(status_, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(text.c_str()));
}

// ---------- работа со списком ----------

void MainWindow::Scan() {
    HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    SetStatus(L"Сканирование...");

    entries_.clear();
    total_ = 0;
    for (auto& s : scanners_) {
        std::vector<RegistryItem> found = s->Scan();
        total_ += s->TotalChecked();
        entries_.insert(entries_.end(), found.begin(), found.end());
    }

    std::stable_sort(entries_.begin(), entries_.end(),
        [](const RegistryItem& a, const RegistryItem& b) {
            return a.IsConfident() && !b.IsConfident();
        });

    FillList();
    ActionLog::Write(L"SCAN", L"проверено " + Utils::Num(total_) + L", найдено " + Utils::Num(entries_.size()));
    SetCursor(old);
}

void MainWindow::FillList() {
    bool showIgnored = IsChecked(chkShowIgnored_);
    ListView_DeleteAllItems(list_);
    view_.clear();

    size_t hidden = 0, conf = 0;
    for (size_t i = 0; i < entries_.size(); ++i) {
        bool ign = ignore_.Contains(entries_[i]);
        if (ign && !showIgnored) { ++hidden; continue; }
        if (!ign && entries_[i].IsConfident()) ++conf;
        view_.push_back(i);
    }

    for (size_t row = 0; row < view_.size(); ++row) {
        const RegistryItem& e = entries_[view_[row]];
        bool ign = ignore_.Contains(e);

        LVITEMW it = {};
        it.mask = LVIF_TEXT;
        it.iItem = static_cast<int>(row);
        it.pszText = const_cast<LPWSTR>(e.Name().c_str());
        int r = static_cast<int>(SendMessageW(list_, LVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&it)));

        auto setText = [&](int sub, const std::wstring& s) {
            LVITEMW si = {};
            si.iSubItem = sub;
            si.pszText = const_cast<LPWSTR>(s.c_str());
            SendMessageW(list_, LVM_SETITEMTEXTW, r, reinterpret_cast<LPARAM>(&si));
        };
        setText(1, e.CategoryLabel());
        setText(2, ign ? L"Игнорируется" : (e.IsConfident() ? L"Высокая" : L"Нужна проверка"));
        setText(3, e.HiveLabel());
        setText(4, e.Reason());
    }

    SetStatus(L"Проверено записей: " + Utils::Num(total_) +
              L".  Показано: " + Utils::Num(view_.size()) +
              L"  (высокая уверенность: " + Utils::Num(conf) + L").  Скрыто игнорируемых: " +
              Utils::Num(hidden));
}

void MainWindow::SetAllChecks(bool onlyConfident, bool value) {
    int n = ListView_GetItemCount(list_);
    for (int i = 0; i < n; ++i) {
        const RegistryItem& e = entries_[view_[i]];
        if (value && ignore_.Contains(e)) continue;
        if (onlyConfident && !e.IsConfident()) continue;
        ListView_SetCheckState(list_, i, value ? TRUE : FALSE);
    }
}

// ---------- игнор-список ----------

void MainWindow::ToggleIgnore(size_t idx) {
    const RegistryItem& e = entries_[idx];
    if (ignore_.Contains(e)) {
        ignore_.Remove(e);
        ActionLog::Write(L"UNIGNORE", e.Name() + L" [" + e.Describe() + L"]");
    } else {
        ignore_.Add(e);
        ActionLog::Write(L"IGNORE", e.Name() + L" [" + e.Describe() + L"]");
    }
    ignore_.Save();
    FillList();
}

void MainWindow::ResetIgnore() {
    if (ignore_.Count() == 0) {
        MessageBoxW(hwnd_, L"Игнор-список пуст.", L"RegistryCleaner", MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (MessageBoxW(hwnd_, L"Очистить игнор-список? Записи снова будут предлагаться к удалению.",
                    L"Сброс игнор-списка", MB_YESNO | MB_ICONQUESTION) != IDYES)
        return;
    ActionLog::Write(L"IGNORE_RESET", L"удалено записей из игнор-списка: " + Utils::Num(ignore_.Count()));
    ignore_.Clear();
    ignore_.Save();
    FillList();
}

// ---------- отчёт и журнал ----------

void MainWindow::ExportReport() {
    if (entries_.empty()) {
        MessageBoxW(hwnd_, L"Нечего экспортировать: сначала выполните сканирование.",
                    L"RegistryCleaner", MB_OK | MB_ICONINFORMATION);
        return;
    }
    wchar_t file[MAX_PATH] = L"report.csv";
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd_;
    ofn.lpstrFilter = L"CSV (*.csv)\0*.csv\0Все файлы\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"csv";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) return;

    if (ReportExporter::SaveCsv(file, entries_, ignore_)) {
        ActionLog::Write(L"EXPORT", std::wstring(file));
        SetStatus(L"Отчёт сохранён: " + std::wstring(file));
    } else {
        MessageBoxW(hwnd_, L"Не удалось сохранить файл.", L"Ошибка", MB_OK | MB_ICONERROR);
    }
}

void MainWindow::OpenLog() {
    std::wstring path = ActionLog::FilePath();
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
        MessageBoxW(hwnd_, L"Журнал пока пуст.", L"RegistryCleaner", MB_OK | MB_ICONINFORMATION);
        return;
    }
    std::wstring arg = L"\"" + path + L"\"";
    ShellExecuteW(hwnd_, L"open", L"notepad.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
}

// ---------- удаление ----------

void MainWindow::DeleteChecked() {
    if (!isAdmin_) {
        MessageBoxW(hwnd_,
            L"Программа запущена в режиме просмотра.\n"
            L"Запустите программу от имени администратора, чтобы удалять записи.",
            L"Режим просмотра", MB_OK | MB_ICONINFORMATION);
        return;
    }

    std::vector<size_t> sel;   // индексы в entries_
    int n = ListView_GetItemCount(list_);
    for (int i = 0; i < n; ++i) {
        if (!ListView_GetCheckState(list_, i)) continue;
        size_t idx = view_[i];
        if (ignore_.Contains(entries_[idx])) continue;   // игнорируемые не удаляем
        sel.push_back(idx);
    }

    if (sel.empty()) {
        MessageBoxW(hwnd_, L"Ничего не отмечено галочками.", L"RegistryCleaner", MB_OK | MB_ICONINFORMATION);
        return;
    }

    std::wstring msg = L"Будут удалены записи реестра (" + Utils::Num(sel.size()) + L"):\n\n";
    size_t shown = 0, risky = 0;
    for (size_t idx : sel) {
        if (!entries_[idx].IsConfident()) ++risky;
        if (shown < 10) { msg += L"  - " + entries_[idx].Name() + L" (" + entries_[idx].CategoryLabel() + L")\n"; ++shown; }
    }
    if (sel.size() > shown) msg += L"  ... и ещё " + Utils::Num(sel.size() - shown) + L"\n";
    if (risky > 0)
        msg += L"\nВНИМАНИЕ: записей из группы \"Нужна проверка\": " + Utils::Num(risky) +
               L".\nЭто могут быть системные установщики или перенесённые программы.\n";
    msg += L"\nПеред удалением будут созданы точка восстановления и .reg-копии.\nПродолжить?";

    if (MessageBoxW(hwnd_, msg.c_str(), L"Подтверждение удаления",
                    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
        return;

    HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));

    SetStatus(L"Создаю точку восстановления...");
    std::wstring rpErr;
    bool rpOk = RestorePointManager::Create(L"Очистка реестра: перед удалением записей", rpErr);
    ActionLog::Write(L"RESTORE_POINT", rpOk ? L"создана" : L"не создана: " + rpErr);

    BackupManager backup;
    if (!backup.Prepare()) {
        SetCursor(old);
        ActionLog::Write(L"ERROR", L"не удалось создать папку резервных копий, удаление отменено");
        MessageBoxW(hwnd_, L"Не удалось создать папку для резервных копий. Удаление отменено.",
                    L"Ошибка", MB_OK | MB_ICONERROR);
        return;
    }

    size_t removed = 0, failed = 0, skipped = 0;
    std::wstring errors;
    for (size_t idx : sel) {
        const RegistryItem& e = entries_[idx];
        std::wstring what = e.Name() + L" [" + e.Describe() + L"]";
        SetStatus(L"Удаляю: " + e.Name());

        if (!backup.Backup(e)) {
            ++skipped;
            errors += L"  [пропущено] " + e.Name() + L": бэкап не создан\n";
            ActionLog::Write(L"SKIP", what + L": бэкап не создан");
            continue;
        }
        ActionLog::Write(L"BACKUP", what + L" -> " + backup.Directory());

        std::wstring err;
        if (EntryRemover::Remove(e, err)) {
            ++removed;
            ActionLog::Write(L"DELETE", what);
        } else {
            ++failed;
            errors += L"  [ошибка] " + e.Name() + L": " + err + L"\n";
            ActionLog::Write(L"ERROR", what + L": " + err);
        }
    }
    SetCursor(old);

    std::wstring report = L"Удалено: " + Utils::Num(removed) +
                          L"\nОшибок: " + Utils::Num(failed) +
                          L"\nПропущено: " + Utils::Num(skipped) + L"\n\n";
    report += rpOk ? L"Точка восстановления: создана\n"
                   : L"Точка восстановления: НЕ создана (" + rpErr + L")\n";
    report += L"Резервные копии:\n" + backup.Directory() +
              L"\n\nДля отката дважды щёлкните нужный .reg-файл.";
    if (!errors.empty()) report += L"\n\n" + errors;
    MessageBoxW(hwnd_, report.c_str(), L"Результат",
                MB_OK | ((failed || skipped) ? MB_ICONWARNING : MB_ICONINFORMATION));

    Scan();
}

// ---------- контекстное меню ----------

void MainWindow::ShowContextMenu(int row) {
    if (row < 0 || static_cast<size_t>(row) >= view_.size()) return;
    size_t idx = view_[row];
    const RegistryItem& e = entries_[idx];

    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, ID_MENU_OPEN, L"Открыть расположение");
    AppendMenuW(menu, MF_STRING, ID_MENU_REGEDIT, L"Показать в regedit");
    AppendMenuW(menu, MF_STRING, ID_MENU_COPY, L"Копировать путь программы");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_MENU_IGNORE,
                ignore_.Contains(e) ? L"Убрать из игнор-списка" : L"Игнорировать эту запись");

    POINT pt;
    GetCursorPos(&pt);
    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd_, nullptr);
    DestroyMenu(menu);

    if (cmd == ID_MENU_OPEN) OpenLocation(e);
    else if (cmd == ID_MENU_REGEDIT) ShowInRegedit(e);
    else if (cmd == ID_MENU_COPY) CopyText(e.Path());
    else if (cmd == ID_MENU_IGNORE) ToggleIgnore(idx);
}

void MainWindow::OpenLocation(const RegistryItem& e) {
    std::wstring p = e.Path();
    if (p.empty()) {
        MessageBoxW(hwnd_, L"Для этой записи путь не определён.", L"RegistryCleaner", MB_OK);
        return;
    }
    while (!p.empty() && (p.back() == L'\\' || p.back() == L'/')) p.pop_back();

    // поднимаемся к ближайшей существующей папке (файлы не запускаем)
    for (;;) {
        DWORD a = GetFileAttributesW(p.c_str());
        if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) break;
        size_t pos = p.find_last_of(L"\\/");
        if (pos == std::wstring::npos) { p.clear(); break; }
        p.resize(pos);
        if (p.size() == 2 && p[1] == L':') { p += L'\\'; break; }
    }
    if (p.empty()) return;

    std::wstring arg = L"\"" + p + L"\"";
    ShellExecuteW(hwnd_, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
}

void MainWindow::ShowInRegedit(const RegistryItem& e) {
    std::wstring full = e.RegeditPath();

    // regedit читает LastKey только при запуске, поэтому закрываем уже открытый
    HWND old = FindWindowW(L"RegEdit_RegEdit", nullptr);
    if (old) {
        PostMessageW(old, WM_CLOSE, 0, 0);
        for (int i = 0; i < 30 && FindWindowW(L"RegEdit_RegEdit", nullptr); ++i) Sleep(100);
    }

    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit",
            0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) == ERROR_SUCCESS) {
        RegSetValueExW(k, L"LastKey", 0, REG_SZ,
                       reinterpret_cast<const BYTE*>(full.c_str()),
                       static_cast<DWORD>((full.size() + 1) * sizeof(wchar_t)));
        RegCloseKey(k);
    }
    CopyText(full);   // запасной вариант: вставить в адресную строку regedit
    ShellExecuteW(hwnd_, L"open", L"regedit.exe", nullptr, nullptr, SW_SHOWNORMAL);
}

void MainWindow::CopyText(const std::wstring& text) {
    if (text.empty() || !OpenClipboard(hwnd_)) return;
    EmptyClipboard();
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, (text.size() + 1) * sizeof(wchar_t));
    if (mem) {
        void* dst = GlobalLock(mem);
        memcpy(dst, text.c_str(), (text.size() + 1) * sizeof(wchar_t));
        GlobalUnlock(mem);
        SetClipboardData(CF_UNICODETEXT, mem);
    }
    CloseClipboard();
}
#define UNICODE
#define _UNICODE
#include "MainWindow.h"
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <algorithm>
#ifndef LVS_EX_DOUBLEBUFFER
#define LVS_EX_DOUBLEBUFFER 0x00010000
#endif
#include "Utils.h"
#include "RegistryScanner.h"
#include "BackupManager.h"
#include "RestorePointManager.h"
#include "EntryRemover.h"

namespace {
const wchar_t* kClassName = L"RegistryCleanerWindow";

enum {
    ID_SCAN = 101, ID_SELECT = 102, ID_CLEAR = 103, ID_DELETE = 104,
    ID_LIST = 105, ID_STATUS = 106,
    ID_MENU_OPEN = 201, ID_MENU_REGEDIT = 202, ID_MENU_COPY = 203
};

bool IsAdmin() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;

    // TokenElevation = 20 (числом, на случай старых заголовков)
    DWORD elevated = 0, size = 0;
    BOOL ok = GetTokenInformation(token, static_cast<TOKEN_INFORMATION_CLASS>(20),
                                  &elevated, sizeof(elevated), &size);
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

    std::wstring title = L"RegistryCleaner - очистка устаревших записей реестра";
    title += IsAdmin() ? L" (администратор)" : L" (БЕЗ прав администратора)";

    hwnd_ = CreateWindowExW(0, kClassName, title.c_str(), WS_OVERLAPPEDWINDOW,
                            CW_USEDEFAULT, CW_USEDEFAULT, 1100, 600,
                            nullptr, nullptr, instance, this);
    if (!hwnd_) return false;

    ShowWindow(hwnd_, showCmd);
    UpdateWindow(hwnd_);
    Scan();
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
            mm->ptMinTrackSize.x = 700;
            mm->ptMinTrackSize.y = 350;
            return 0;
        }
        case WM_DESTROY:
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

    auto makeButton = [&](const wchar_t* text, int id) {
        HWND b = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                 0, 0, 10, 10, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                 instance_, nullptr);
        SendMessageW(b, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
        return b;
    };
    btnScan_   = makeButton(L"Сканировать", ID_SCAN);
    btnSelect_ = makeButton(L"Отметить высокую уверенность", ID_SELECT);
    btnClear_  = makeButton(L"Снять все", ID_CLEAR);
    btnDelete_ = makeButton(L"Удалить выбранные", ID_DELETE);

    list_ = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                            WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                            0, 0, 10, 10, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_LIST)),
                            instance_, nullptr);
    SendMessageW(list_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    ListView_SetExtendedListViewStyle(list_,
        LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);

    struct Col { const wchar_t* title; int width; };
    const Col cols[] = { { L"Программа", 280 }, { L"Уверенность", 110 },
                         { L"Раздел", 110 }, { L"Причина", 700 } };
    for (int i = 0; i < 4; ++i) {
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

    const int pad = 8, btnH = 28, top = pad;
    int x = pad;
    auto place = [&](HWND b, int w) {
        MoveWindow(b, x, top, w, btnH, TRUE);
        x += w + pad;
    };
    place(btnScan_, 120);
    place(btnSelect_, 250);
    place(btnClear_, 100);
    place(btnDelete_, 160);

    int listTop = top + btnH + pad;
    MoveWindow(list_, 0, listTop, rc.right, rc.bottom - listTop - statusH, TRUE);
}

void MainWindow::OnCommand(int id) {
    switch (id) {
        case ID_SCAN:   Scan(); break;
        case ID_SELECT: SetAllChecks(true, true); break;
        case ID_CLEAR:  SetAllChecks(false, false); break;
        case ID_DELETE: DeleteChecked(); break;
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
    int idx = ListView_HitTest(list_, &hi);
    if (idx < 0) return;
    ListView_SetItemState(list_, idx, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    ShowContextMenu(idx);
}

// ---------- работа со списком ----------

void MainWindow::SetStatus(const std::wstring& text) {
    SendMessageW(status_, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(text.c_str()));
}

void MainWindow::Scan() {
    HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    SetStatus(L"Сканирование...");

    RegistryScanner scanner;
    entries_ = scanner.Scan();
    total_ = scanner.TotalChecked();

    // сначала записи с высокой уверенностью
    std::stable_sort(entries_.begin(), entries_.end(),
        [](const UninstallEntry& a, const UninstallEntry& b) {
            return a.IsConfident() && !b.IsConfident();
        });

    FillList();

    size_t conf = 0;
    for (const auto& e : entries_) if (e.IsConfident()) ++conf;
    SetStatus(L"Проверено записей: " + Utils::Num(total_) +
              L".  Найдено: " + Utils::Num(entries_.size()) +
              L"  (высокая уверенность: " + Utils::Num(conf) + L")");
    SetCursor(old);
}

void MainWindow::FillList() {
    ListView_DeleteAllItems(list_);
    for (size_t i = 0; i < entries_.size(); ++i) {
        const UninstallEntry& e = entries_[i];
        LVITEMW it = {};
        it.mask = LVIF_TEXT | LVIF_PARAM;
        it.iItem = static_cast<int>(i);
        it.pszText = const_cast<LPWSTR>(e.Name().c_str());
        it.lParam = static_cast<LPARAM>(i);
        int row = static_cast<int>(SendMessageW(list_, LVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&it)));

        auto setText = [&](int sub, const std::wstring& s) {
            LVITEMW si = {};
            si.iSubItem = sub;
            si.pszText = const_cast<LPWSTR>(s.c_str());
            SendMessageW(list_, LVM_SETITEMTEXTW, row, reinterpret_cast<LPARAM>(&si));
        };
        setText(1, e.IsConfident() ? L"Высокая" : L"Нужна проверка");
        setText(2, e.HiveLabel());
        setText(3, e.Reason());
    }
}

void MainWindow::SetAllChecks(bool onlyConfident, bool value) {
    int n = ListView_GetItemCount(list_);
    for (int i = 0; i < n; ++i) {
        if (onlyConfident && !entries_[i].IsConfident()) continue;
        ListView_SetCheckState(list_, i, value ? TRUE : FALSE);
    }
}

// ---------- удаление ----------

void MainWindow::DeleteChecked() {
    std::vector<size_t> sel;
    int n = ListView_GetItemCount(list_);
    for (int i = 0; i < n; ++i)
        if (ListView_GetCheckState(list_, i)) sel.push_back(static_cast<size_t>(i));

    if (sel.empty()) {
        MessageBoxW(hwnd_, L"Ничего не отмечено галочками.", L"RegistryCleaner", MB_OK | MB_ICONINFORMATION);
        return;
    }

    std::wstring msg = L"Будут удалены записи реестра (" + Utils::Num(sel.size()) + L"):\n\n";
    size_t shown = 0, risky = 0;
    for (size_t idx : sel) {
        if (!entries_[idx].IsConfident()) ++risky;
        if (shown < 10) { msg += L"  - " + entries_[idx].Name() + L"\n"; ++shown; }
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

    BackupManager backup;
    if (!backup.Prepare()) {
        SetCursor(old);
        MessageBoxW(hwnd_, L"Не удалось создать папку для резервных копий. Удаление отменено.",
                    L"Ошибка", MB_OK | MB_ICONERROR);
        return;
    }

    size_t removed = 0, failed = 0, skipped = 0;
    std::wstring errors;
    for (size_t idx : sel) {
        const UninstallEntry& e = entries_[idx];
        SetStatus(L"Удаляю: " + e.Name());
        if (!backup.Backup(e)) {
            ++skipped;
            errors += L"  [пропущено] " + e.Name() + L": бэкап не создан\n";
            continue;
        }
        std::wstring err;
        if (EntryRemover::Remove(e, err)) ++removed;
        else { ++failed; errors += L"  [ошибка] " + e.Name() + L": " + err + L"\n"; }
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

void MainWindow::ShowContextMenu(int index) {
    if (index < 0 || static_cast<size_t>(index) >= entries_.size()) return;

    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, ID_MENU_OPEN, L"Открыть расположение");
    AppendMenuW(menu, MF_STRING, ID_MENU_REGEDIT, L"Показать в regedit");
    AppendMenuW(menu, MF_STRING, ID_MENU_COPY, L"Копировать путь программы");

    POINT pt;
    GetCursorPos(&pt);
    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd_, nullptr);
    DestroyMenu(menu);

    const UninstallEntry& e = entries_[index];
    if (cmd == ID_MENU_OPEN) OpenLocation(e);
    else if (cmd == ID_MENU_REGEDIT) ShowInRegedit(e);
    else if (cmd == ID_MENU_COPY) CopyText(e.Path());
}

void MainWindow::OpenLocation(const UninstallEntry& e) {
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

void MainWindow::ShowInRegedit(const UninstallEntry& e) {
    std::wstring tail = L"\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\" + e.KeyName();
    std::wstring full;
    switch (e.Hive()) {
        case RegHive::CurrentUser:     full = L"HKEY_CURRENT_USER\\SOFTWARE" + tail; break;
        case RegHive::LocalMachine32:  full = L"HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node" + tail; break;
        default:                       full = L"HKEY_LOCAL_MACHINE\\SOFTWARE" + tail; break;
    }

    // 1. закрываем уже запущенный regedit (иначе LastKey не будет прочитан)
    HWND old = FindWindowW(L"RegEdit_RegEdit", nullptr);
    if (old) {
        PostMessageW(old, WM_CLOSE, 0, 0);
        for (int i = 0; i < 30 && FindWindowW(L"RegEdit_RegEdit", nullptr); ++i)
            Sleep(100);
    }

    // 2. записываем ключ, на котором должен открыться regedit
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit",
            0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) == ERROR_SUCCESS) {
        RegSetValueExW(k, L"LastKey", 0, REG_SZ,
                       reinterpret_cast<const BYTE*>(full.c_str()),
                       static_cast<DWORD>((full.size() + 1) * sizeof(wchar_t)));
        RegCloseKey(k);
    }

    // 3. запускаем regedit заново
    CopyText(full);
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
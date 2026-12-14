#include "text.h"
#include <windowsx.h>
#include <richedit.h>
#include <dwmapi.h>
#include <commdlg.h>
#include <shlobj.h>
#include <algorithm>

namespace {
constexpr wchar_t cls[] = L"NotepadMinus.01";
HWND win, edit;
fs::path draft, file;
Format fmt;
constexpr int defaultPt = 16;
int dpi = 96, pt = defaultPt, hover = -1;
bool dark, bold, pinned, loading, dirty;
const wchar_t *editorFont = L"MiSans";
HBRUSH paper;
COLORREF bg, ink;

int px(int x) { return MulDiv(x, dpi, 96); }
void error(const wchar_t *s) { MessageBoxW(win, s, L"Notepad---", MB_ICONERROR); }
#ifndef NP_LITE
bool boldLoaded;
bool font(int id) {
    auto r = FindResourceW(nullptr, MAKEINTRESOURCE(id), RT_RCDATA);
    DWORD n = 0;
    return r && AddFontMemResourceEx(LockResource(LoadResource(nullptr, r)), SizeofResource(nullptr, r),
                                     nullptr, &n);
}
#endif

bool installedFonts() {
    constexpr auto path = L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Fonts";
    for (HKEY root : {HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE}) {
        auto present = [&](const wchar_t *name) {
            wchar_t value[MAX_PATH];
            DWORD bytes = sizeof(value);
            return RegGetValueW(root, path, name, RRF_RT_REG_SZ, nullptr, value, &bytes) == ERROR_SUCCESS &&
                   (!wcschr(value, L'\\') || GetFileAttributesW(value) != INVALID_FILE_ATTRIBUTES);
        };
        if (present(L"MiSans (TrueType)") && present(L"MiSans Bold (TrueType)"))
            return true;
    }
    return false;
}
void apply(CHARFORMAT2W &c, bool selected) {
#ifndef NP_LITE
    if ((c.dwEffects & CFE_BOLD) && !boldLoaded) {
        boldLoaded = font(102);
        if (!boldLoaded) {
            error(L"Could not load MiSans Bold.");
            return;
        }
    }
#endif
    bool old = loading;
    loading = true;
    SendMessageW(edit, EM_SETCHARFORMAT, selected ? SCF_SELECTION : SCF_ALL, (LPARAM)&c);
    if (!selected)
        SendMessageW(edit, EM_SETCHARFORMAT, SCF_DEFAULT, (LPARAM)&c);
    loading = old;
}
void appearance() {
    CHARFORMAT2W c{sizeof(c)};
    c.dwMask = CFM_FACE | CFM_SIZE | CFM_COLOR | CFM_BOLD | CFM_CHARSET;
    wcscpy_s(c.szFaceName, editorFont);
    c.bCharSet = DEFAULT_CHARSET;
    c.crTextColor = ink;
    c.yHeight = pt * 20;
    c.dwEffects = bold ? CFE_BOLD : 0;
    apply(c, false);
}
void formatText(bool weight, int delta = 0) {
    CHARRANGE range{};
    SendMessageW(edit, EM_EXGETSEL, 0, (LPARAM)&range);
    bool selected = range.cpMin != range.cpMax;
    CHARFORMAT2W current{sizeof(current)}, change{sizeof(change)};
    if (selected)
        SendMessageW(edit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&current);
    if (weight) {
        bool next = selected ? !((current.dwMask & CFM_BOLD) && (current.dwEffects & CFE_BOLD)) : !bold;
        change.dwMask = CFM_BOLD;
        change.dwEffects = next ? CFE_BOLD : 0;
        if (!selected)
            bold = next;
    } else {
        int base = selected && current.yHeight > 0 ? current.yHeight / 20 : pt;
        int size = delta ? std::clamp(base + delta, 8, 72) : defaultPt;
        change.dwMask = CFM_SIZE;
        change.yHeight = size * 20;
        if (!selected)
            pt = size;
    }
    apply(change, selected);
}
void theme() {
    DWORD light = 1, size = sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size);
    dark = !light;
    bg = dark ? RGB(30, 30, 30) : RGB(250, 250, 250);
    ink = dark ? RGB(230, 230, 230) : RGB(38, 38, 38);
    if (paper)
        DeleteObject(paper);
    paper = CreateSolidBrush(bg);
    BOOL d = dark;
    DwmSetWindowAttribute(win, 20, &d, sizeof(d));
    int round = 2;
    DwmSetWindowAttribute(win, 33, &round, sizeof(round));
    SendMessageW(edit, EM_SETBKGNDCOLOR, 0, bg);
    CHARFORMAT2W color{sizeof(color)};
    color.dwMask = CFM_COLOR;
    color.crTextColor = ink;
    apply(color, false);
    InvalidateRect(win, nullptr, TRUE);
}
wstring content() {
    GETTEXTLENGTHEX l{GTL_PRECISE | GTL_NUMCHARS | GTL_USECRLF, 1200};
    auto n = SendMessageW(edit, EM_GETTEXTLENGTHEX, (WPARAM)&l, 0);
    wstring s(n + 1, 0);
    GETTEXTEX g{DWORD(s.size() * 2), GT_USECRLF, 1200};
    s.resize(SendMessageW(edit, EM_GETTEXTEX, (WPARAM)&g, (LPARAM)s.data()));
    return s;
}
void title() {
    wstring t = file.empty() ? L"Draft" : file.filename().wstring();
    SetWindowTextW(win, ((dirty ? L"*" : L"") + t + L" - Notepad---").c_str());
}
bool flushDraft() {
    if (!file.empty() || !dirty)
        return true;
    KillTimer(win, 1);
    if (!writeText(draft, content(), {}))
        return false;
    dirty = false;
    title();
    return true;
}
fs::path choose(bool save) {
    wchar_t name[32768]{};
    OPENFILENAMEW o{sizeof(o)};
    o.hwndOwner = win;
    o.lpstrFile = name;
    o.nMaxFile = 32768;
    o.lpstrFilter = L"Text files (*.txt)\0*.txt\0All files\0*.*\0";
    o.lpstrDefExt = L"txt";
    o.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    return (save ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o)) ? name : L"";
}
bool saveFile(bool as) {
    auto path = as || file.empty() ? choose(true) : file;
    if (path.empty())
        return false;
    if (!writeText(path, content(), fmt)) {
        error(L"Could not save the file. Check write permissions and available disk space. The file size limit is 32 MiB.");
        return false;
    }
    if (file.empty() && path != draft)
        DeleteFileW(draft.c_str());
    file = path;
    dirty = false;
    title();
    return true;
}
bool leave() {
    if (!dirty)
        return true;
    if (file.empty()) {
        if (flushDraft())
            return true;
        error(L"Could not save the draft. Press Ctrl + Shift + S to save a copy.");
        return false;
    }
    int r = MessageBoxW(win, (L"Save changes to " + file.filename().wstring() + L"?").c_str(), L"Notepad---",
                        MB_YESNOCANCEL | MB_ICONQUESTION);
    return r == IDNO || (r == IDYES && saveFile(false));
}
void load(const fs::path &p) {
    if (!leave())
        return;
    wstring s;
    Format f;
    auto src = p.empty() ? draft : p;
    if (!readText(src, s, f)) {
        if (!p.empty() || GetFileAttributesW(src.c_str()) != INVALID_FILE_ATTRIBUTES ||
            GetLastError() != ERROR_FILE_NOT_FOUND) {
            error(L"Could not open the file. Choose a UTF-8 plain text file no larger than 32 MiB.");
            if (p.empty() && file.empty())
                SendMessageW(edit, EM_SETREADONLY, TRUE, 0);
            return;
        }
    }
    loading = true;
    SetWindowTextW(edit, s.c_str());
    appearance();
    PARAFORMAT2 para{sizeof(para)};
    para.dwMask = PFM_LINESPACING;
    para.bLineSpacingRule = 1;
    SendMessageW(edit, EM_SETSEL, 0, -1);
    SendMessageW(edit, EM_SETPARAFORMAT, 0, (LPARAM)&para);
    SendMessageW(edit, EM_SETSEL, 0, 0);
    SendMessageW(edit, EM_EMPTYUNDOBUFFER, 0, 0);
    SendMessageW(edit, EM_SETREADONLY, FALSE, 0);
    loading = false;
    file = p;
    fmt = f;
    dirty = false;
    title();
}
void pin() {
    pinned = !pinned;
    SetWindowPos(win, pinned ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
    InvalidateRect(win, nullptr, FALSE);
}
void wake(bool toggle) {
    if (toggle) {
        pin();
        return;
    }
    if (IsIconic(win))
        ShowWindow(win, SW_RESTORE);
    SetForegroundWindow(win);
    SetFocus(edit);
}
void zoom(int d) { formatText(false, d); }
bool command(WPARAM key) {
    switch (key) {
    case 'T':
        pin();
        break;
    case 'B':
        formatText(true);
        break;
    case VK_OEM_PLUS:
    case VK_ADD:
        zoom(1);
        break;
    case VK_OEM_MINUS:
    case VK_SUBTRACT:
        zoom(-1);
        break;
    case '0':
    case VK_NUMPAD0:
        zoom(0);
        break;
    case 'S':
        saveFile(GetKeyState(VK_SHIFT) < 0);
        break;
    case 'O': {
        auto p = choose(false);
        if (!p.empty())
            load(p);
        break;
    }
    case 'N':
        if (file.empty() && GetWindowTextLengthW(edit)) {
            if (!saveFile(true))
                break;
        }
        load({});
        break;
    case 'W':
        SendMessageW(win, WM_CLOSE, 0, 0);
        break;
    default:
        return false;
    }
    return true;
}
int button(int x, int y, int w) {
    return y >= 0 && y < px(32) && x < w && x >= w - 3 * px(44) ? (w - x - 1) / px(44) : -1;
}
void paint(HWND h, RECT r) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    FillRect(dc, &r, paper);
    if (pinned) {
        auto brush = CreateSolidBrush(dark ? RGB(255, 255, 255) : RGB(0, 0, 0));
        auto old = SelectObject(dc, brush);
        auto pen = SelectObject(dc, GetStockObject(NULL_PEN));
        RoundRect(dc, r.right / 2 - px(16), px(12), r.right / 2 + px(16), px(15), px(3), px(3));
        SelectObject(dc, pen);
        SelectObject(dc, old);
        DeleteObject(brush);
    }
    int b = px(44), y = px(16), a = px(5);
    for (int i = 0; i < 3; i++) {
        int x = r.right - b * i - b / 2;
        if (hover == i) {
            RECT box{r.right - b * (i + 1), 0, r.right - b * i, px(32)};
            auto brush = CreateSolidBrush(!i     ? RGB(196, 43, 28)
                                          : dark ? RGB(52, 52, 52)
                                                 : RGB(234, 234, 234));
            FillRect(dc, &box, brush);
            DeleteObject(brush);
        }
        auto pen = CreatePen(PS_SOLID, px(1), !i && !hover ? RGB(255, 255, 255) : ink);
        auto old = SelectObject(dc, pen);
        auto line = [&](int u, int v, int m, int n) {
            MoveToEx(dc, u, v, nullptr);
            LineTo(dc, m, n);
        };
        if (i == 0) {
            line(x - a, y - a, x + a + 1, y + a + 1);
            line(x - a, y + a, x + a + 1, y - a - 1);
        }
        if (i == 1) {
            auto prev = SelectObject(dc, GetStockObject(NULL_BRUSH));
            if (IsZoomed(h)) {
                Rectangle(dc, x - a + px(2), y - a, x + a + 1, y + a - px(2) + 1);
                SelectObject(dc, paper);
                Rectangle(dc, x - a, y - a + px(2), x + a - px(2) + 1, y + a + 1);
            } else
                Rectangle(dc, x - a, y - a, x + a + 1, y + a + 1);
            SelectObject(dc, prev);
        }
        if (i == 2)
            line(x - a, y, x + a + 1, y);
        SelectObject(dc, old);
        DeleteObject(pen);
    }
    EndPaint(h, &ps);
}
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    RECT r{};
    GetClientRect(h, &r);
    switch (m) {
    case WM_NCCALCSIZE:
        if (w && IsZoomed(h)) {
            MONITORINFO info{sizeof(info)};
            GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &info);
            ((NCCALCSIZE_PARAMS *)l)->rgrc[0] = info.rcWork;
        }
        return 0;
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)l)->ptMinTrackSize = {px(300), px(180)};
        return 0;
    case WM_NCHITTEST: {
        POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        ScreenToClient(h, &p);
        int x = p.x, y = p.y, a = IsZoomed(h) ? 0 : px(6);
        if (button(x, y, r.right) >= 0)
            return HTCLIENT;
        if (y < a)
            return x < a ? HTTOPLEFT : x >= r.right - a ? HTTOPRIGHT : HTTOP;
        if (y >= r.bottom - a)
            return x < a ? HTBOTTOMLEFT : x >= r.right - a ? HTBOTTOMRIGHT : HTBOTTOM;
        if (x < a)
            return HTLEFT;
        if (x >= r.right - a)
            return HTRIGHT;
        return y < px(32) ? HTCAPTION : HTCLIENT;
    }
    case WM_MOUSEMOVE:
    case WM_MOUSELEAVE: {
        int next = m == WM_MOUSELEAVE ? -1 : button(GET_X_LPARAM(l), GET_Y_LPARAM(l), r.right);
        if (next != hover) {
            hover = next;
            InvalidateRect(h, nullptr, FALSE);
            TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, h, 0};
            TrackMouseEvent(&t);
        }
        return 0;
    }
    case WM_LBUTTONDOWN:
        SetCapture(h);
        SetFocus(edit);
        return 0;
    case WM_LBUTTONUP:
        if (GetCapture() == h) {
            ReleaseCapture();
            switch (button(GET_X_LPARAM(l), GET_Y_LPARAM(l), r.right)) {
            case 0:
                PostMessageW(h, WM_CLOSE, 0, 0);
                break;
            case 1:
                ShowWindow(h, IsZoomed(h) ? SW_RESTORE : SW_MAXIMIZE);
                break;
            case 2:
                ShowWindow(h, SW_MINIMIZE);
                break;
            }
        }
        return 0;
    case WM_CREATE:
        win = h;
        dpi = GetDpiForWindow(h);
        edit = CreateWindowExW(0, MSFTEDIT_CLASS, L"",
                               WS_CHILD | WS_VISIBLE | ES_NOOLEDRAGDROP | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN, 0, 0,
                               0, 0, h, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!edit)
            return -1;
        SendMessageW(edit, EM_SETTEXTMODE, TM_RICHTEXT | TM_MULTILEVELUNDO | TM_MULTICODEPAGE, 0);
        SendMessageW(edit, EM_SETEDITSTYLE, 0, SES_ALLOWBEEPS);
        SendMessageW(edit, EM_EXLIMITTEXT, 0, 32 * 1024 * 1024);
        SendMessageW(edit, EM_SETUNDOLIMIT, 64, 0);
        SendMessageW(edit, EM_SETEVENTMASK, 0, ENM_CHANGE);
        theme();
        return 0;
    case WM_SIZE:
        if (edit && w != SIZE_MINIMIZED)
            MoveWindow(edit, px(24), px(40), r.right - px(48), r.bottom - px(60), TRUE);
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_DPICHANGED: {
        dpi = LOWORD(w);
        auto b = (RECT *)l;
        SetWindowPos(h, nullptr, b->left, b->top, b->right - b->left, b->bottom - b->top, SWP_NOZORDER);
        return 0;
    }
    case WM_SETTINGCHANGE:
    case WM_THEMECHANGED:
        if (edit)
            theme();
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paint(h, r);
        return 0;
    case WM_SETFOCUS:
        if (edit)
            SetFocus(edit);
        return 0;
    case WM_COMMAND:
        if ((HWND)l == edit && HIWORD(w) == EN_CHANGE && !loading) {
            if (!dirty) {
                dirty = true;
                title();
            }
            if (file.empty())
                SetTimer(h, 1, 450, nullptr);
        }
        return 0;
    case WM_TIMER:
        if (w == 1)
            flushDraft();
        return 0;
    case WM_APP + 1:
        if (IsWindowEnabled(h))
            wake(w != 0);
        else
            SetForegroundWindow(GetLastActivePopup(h));
        return 0;
    case WM_QUERYENDSESSION:
        return leave();
    case WM_CLOSE:
        if (leave())
            DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
bool init() {
    if (!LoadLibraryExW(L"Msftedit.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32))
        return false;
#ifdef NP_LITE
    if (!installedFonts())
        editorFont = L"Microsoft YaHei UI";
#else
    boldLoaded = installedFonts();
    if (!boldLoaded && !font(101))
        return false;
#endif
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = cls;
    wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    dpi = GetDpiForSystem();
    return CreateWindowExW(0, cls, L"Notepad---", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT,
                           CW_USEDEFAULT, px(680), px(480), nullptr, nullptr, wc.hInstance,
                           nullptr) != nullptr;
}
#include "hotkey.h"
} // namespace
int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR args, int show) {
    if (!wcscmp(args, L"--keys"))
        return keys();
    if (!wcscmp(args, L"--stop-keys")) {
        keyService(true);
        return 0;
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (wcscmp(args, L"--open") && !keyService())
        spawn(L"--keys");
    HANDLE mutex = CreateMutexW(nullptr, FALSE, L"Local\\NotepadMinus.01");
    if (!mutex)
        return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        for (int i = 0; i < 200; i++) {
            if (HWND other = FindWindowW(cls, nullptr)) {
                DWORD pid = 0;
                GetWindowThreadProcessId(other, &pid);
                AllowSetForegroundWindow(pid);
                PostMessageW(other, WM_APP + 1, 0, 0);
                return 0;
            }
            Sleep(10);
        }
        return 1;
    }
    wchar_t root[MAX_PATH];
    DWORD chars = GetEnvironmentVariableW(L"LOCALAPPDATA", root, MAX_PATH);
    if (!chars || chars >= MAX_PATH)
        return 1;
    auto dir = fs::path(root) / L"NotepadMinus";
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec || !init()) {
        error(L"Could not initialize the editor or its draft folder.");
        return 1;
    }
    draft = dir / L"draft.txt";
    load({});
    ShowWindow(win, show);
    if (!wcscmp(args, L"--open"))
        SetForegroundWindow(win);
    SetFocus(edit);
    MSG msg;
    int wheel = 0;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.hwnd == edit && msg.message == WM_KEYDOWN && msg.wParam == VK_BACK &&
            GetWindowTextLengthW(edit) == 0)
            continue;
        if (msg.hwnd == edit && msg.message == WM_KEYDOWN &&
            ((msg.wParam == 'V' && GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0) ||
             (msg.wParam == VK_INSERT && GetKeyState(VK_SHIFT) < 0))) {
            SendMessageW(edit, EM_PASTESPECIAL, CF_UNICODETEXT, 0);
            continue;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_F1) {
            MessageBoxW(
                win,
#ifdef NP_LITE
                L"Notepad--- Lite  0.2.5\n\n"
#else
                L"Notepad---  0.2.5\n\n"
#endif
                L"Ctrl + Alt + Q    Open or focus the editor. Press again to toggle always on top.\n"
                L"Ctrl + T    Toggle always on top\n"
                L"Ctrl + B    Toggle bold for the selection or the entire document\n"
                L"Ctrl + Plus / Minus or Ctrl + mouse wheel    Adjust font size\n"
                L"Ctrl + 0    Reset font size\n"
                L"Ctrl + N    Return to the draft or start a new one\n"
                L"Ctrl + O    Open a file\nCtrl + S    Save\nCtrl + Shift + S    Save as\n"
                L"Ctrl + W    Close the window\n\n"
                L"MiSans copyright Xiaomi Technology Co., Ltd.",
                L"Notepad---", MB_OK);
            continue;
        }
        if (GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0) {
            if (msg.message == WM_KEYDOWN && command(msg.wParam))
                continue;
            if (msg.message == WM_MOUSEWHEEL) {
                wheel += GET_WHEEL_DELTA_WPARAM(msg.wParam);
                if (int steps = wheel / WHEEL_DELTA)
                    zoom(steps);
                wheel %= WHEEL_DELTA;
                continue;
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    CloseHandle(mutex);
    return 0;
}

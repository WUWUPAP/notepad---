#pragma once
// A second instance of the same EXE runs only this message loop. It never
// constructs the editor or loads the embedded typefaces.
constexpr wchar_t keyClass[] = L"NotepadMinus.Keys.02";
bool spawn(const wchar_t *mode) {
    wchar_t path[32768];
    if (!GetModuleFileNameW(nullptr, path, 32768))
        return false;
    wstring command = L"\"" + wstring(path) + L"\" " + mode;
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(path, command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
        return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}
LRESULT CALLBACK keyProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_HOTKEY && w == 1) {
        if (HWND editor = FindWindowW(cls, nullptr)) {
            DWORD pid = 0;
            GetWindowThreadProcessId(editor, &pid);
            AllowSetForegroundWindow(pid);
            bool toggle = GetForegroundWindow() == editor && !IsIconic(editor);
            PostMessageW(editor, WM_APP + 1, toggle, 0);
        } else if (!spawn(L"--open")) {
            error(L"启动 Notepad-- 失败。");
        }
        return 0;
    }
    if (msg == WM_DESTROY) {
        UnregisterHotKey(h, 1);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}
int keys() {
    HANDLE lock = CreateMutexW(nullptr, FALSE, L"Local\\NotepadMinus.Keys.02");
    if (!lock || GetLastError() == ERROR_ALREADY_EXISTS)
        return 0;
    WNDCLASSW wc{};
    wc.lpfnWndProc = keyProc;
    wc.lpszClassName = keyClass;
    wc.hInstance = GetModuleHandleW(nullptr);
    RegisterClassW(&wc);
    HWND h = CreateWindowExW(0, keyClass, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, wc.hInstance, nullptr);
    if (!h)
        return 1;
    for (int i = 0; !RegisterHotKey(h, 1, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'Q'); ++i) {
        if (i == 20) {
            error(L"Ctrl + Alt + Q 被占用，请先移除旧快捷方式上的热键。");
            return 2;
        }
        Sleep(100);
    }
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0)
        DispatchMessageW(&msg);
    CloseHandle(lock);
    return 0;
}

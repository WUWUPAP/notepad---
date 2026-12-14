#pragma once
// A second instance of the same EXE runs only this message loop. It never
// constructs the editor or loads the embedded typefaces.
constexpr wchar_t keyStop[] = L"Local\\NotepadMinus.StopKeys.03";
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
void dispatchHotkey() {
    if (HWND editor = FindWindowW(cls, nullptr)) {
        DWORD pid = 0;
        GetWindowThreadProcessId(editor, &pid);
        AllowSetForegroundWindow(pid);
        bool toggle = GetForegroundWindow() == editor && !IsIconic(editor);
        PostMessageW(editor, WM_APP + 1, toggle, 0);
    } else if (!spawn(L"--open")) {
        error(L"Could not start Notepad---.");
    }
}
// The named event doubles as single-instance guard and shutdown signal.
bool keyService(bool stop = false) {
    HANDLE h = OpenEventW(stop ? EVENT_MODIFY_STATE : SYNCHRONIZE, FALSE, keyStop);
    if (!h)
        return false;
    if (stop)
        SetEvent(h);
    CloseHandle(h);
    return true;
}
int keys() {
    HANDLE stop = CreateEventW(nullptr, TRUE, FALSE, keyStop);
    if (!stop)
        return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(stop);
        return 0;
    }
    for (int i = 0; !RegisterHotKey(nullptr, 1, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'Q'); ++i) {
        if (i == 20) {
            CloseHandle(stop);
            error(L"Ctrl + Alt + Q is already in use. Check your shortcuts and other hotkey apps.");
            return 2;
        }
        if (WaitForSingleObject(stop, 100) == WAIT_OBJECT_0) {
            CloseHandle(stop);
            return 0;
        }
    }
    // Thread hotkeys need only a message queue. No HWND, timer or polling.
    while (MsgWaitForMultipleObjectsEx(1, &stop, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE) ==
           WAIT_OBJECT_0 + 1) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_HOTKEY && msg.wParam == 1)
                dispatchHotkey();
            else if (msg.message == WM_QUIT)
                SetEvent(stop);
            else
                DispatchMessageW(&msg);
        }
    }
    UnregisterHotKey(nullptr, 1);
    CloseHandle(stop);
    return 0;
}

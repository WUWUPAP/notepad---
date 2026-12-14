#define NP_TEST
#include "../src/main.cpp"
#include <imm.h>
#include <cstdio>
#include <psapi.h>

void pump(int ms) {
    auto end = GetTickCount64() + ms;
    do {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT)
                exit(0);
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        Sleep(5);
    } while (GetTickCount64() < end);
}
void snap(const char *label) {
    PROCESS_MEMORY_COUNTERS_EX c{sizeof(c)};
    GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&c, sizeof(c));
    printf("%-14s %6.2f %6.2f\n", label, c.WorkingSetSize / 1048576., c.PrivateUsage / 1048576.);
    fflush(stdout);
}
int main(int argc, char **argv) {
    std::string mode = argc > 1 ? argv[1] : "rich";
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (mode == "noime" && !ImmDisableIME(GetCurrentThreadId()))
        return 2;
    snap("process");
    if (mode == "edit" || mode == "window") {
        win = CreateWindowExW(0, L"STATIC", L"Notepad-- memory test", WS_OVERLAPPEDWINDOW, 0, 0, 360, 140,
                              nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (mode == "edit")
            edit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_MULTILINE, 0, 0, 300, 100,
                                   win, nullptr, GetModuleHandleW(nullptr), nullptr);
    } else {
        LoadLibraryExW(L"Msftedit.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        snap("library");
        if (!init())
            return 1;
        snap("editor");
        // Test only synthetic content. No real draft or user settings.
        draft = fs::temp_directory_path() / (L"test-np-" + std::to_wstring(GetCurrentProcessId()));
        load({});
        SendMessageW(edit, EM_SETEVENTMASK, 0, 0);

        SetWindowTextW(win, L"Notepad-- memory test");
    }
    SetWindowPos(win, nullptr, 0, 0, 360, 140, SWP_NOACTIVATE | SWP_NOZORDER);
    ShowWindow(win, SW_SHOWNOACTIVATE);
    UpdateWindow(win);
    snap("no focus");
    if (mode != "passive") {
        ShowWindow(win, SW_SHOW);
        SetForegroundWindow(win);
        SetFocus(edit ? edit : win);
    }
    pump(1100);

    snap(GetForegroundWindow() == win ? "active" : "inactive");
    if (edit) {
        SendMessageW(edit, EM_REPLACESEL, FALSE, (LPARAM)L"中文测试 123 MiSans");
        pump(150);
        snap("text");
        if (mode != "edit") {
            command('B');
            pump(150);
            snap("bold");
        }
    }
    pump(1200);
    snap("settled");
    if (mode == "rich") {
        for (int len : {1024, 65536, 524288}) {
            wstring s(len, L'字');
            for (int i = 60; i < len; i += 61)
                s[i] = L'\r';
            SetWindowTextW(edit, s.c_str());
            pump(100);
            snap(std::to_string(len).c_str());
        }
    }
    DestroyWindow(win);
}

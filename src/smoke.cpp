#define NP_TEST
#include "main.cpp"
#include <cstdio>
#define CHECK(x)                                                                                           \
    if (!(x)) {                                                                                            \
        printf("FAIL line %d %s\n", __LINE__, #x);                                                         \
        return 1;                                                                                          \
    }
int main() {
    auto start = GetTickCount64();
    CHECK(init());
    auto tmp = fs::temp_directory_path() / std::to_wstring(GetTickCount64());
    CHECK(fs::create_directory(tmp));
    draft = tmp / L"draft.txt";
    load({});
    printf("init %llu ms\n", GetTickCount64() - start);
    CHECK(!(GetWindowLongW(edit, GWL_STYLE) & ES_READONLY));
    const wchar_t *sample = L"你好 MiSans 0123\r\n第二行。";
    SendMessageW(edit, EM_REPLACESEL, TRUE, (LPARAM)sample);
    CHECK(content() == sample);
    CHECK(dirty && flushDraft());
    SendMessageW(edit, EM_SETSEL, 1, 3);
    for (int i = 0; i < 3; i++) {
        CHARFORMAT2W c{sizeof(c)};
        SendMessageW(edit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&c);
        printf("face %ls height %ld weight %d effects %lu\n", c.szFaceName, c.yHeight, c.wWeight,
               c.dwEffects);
        CHECK(wstring(c.szFaceName) == L"MiSans");
        CHECK(bool(c.dwEffects & CFE_BOLD) == bool(i % 2));
        CHECK(c.yHeight == (defaultPt + i) * 20);
        SendMessageW(edit, EM_SETSEL, 0, 1);
        CHARFORMAT2W first{sizeof(first)};
        SendMessageW(edit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&first);
        CHECK(first.yHeight == defaultPt * 20 && !(first.dwEffects & CFE_BOLD));
        SendMessageW(edit, EM_SETSEL, 1, 3);
        CHECK(!dirty && content() == sample);
        CHARRANGE r;
        SendMessageW(edit, EM_EXGETSEL, 0, (LPARAM)&r);
        CHECK(r.cpMin == 1 && r.cpMax == 3);
        if (i < 2) {
            command('B');
            zoom(1);
        }
    }
    CHECK(boldLoaded);
    zoom(0);
    SendMessageW(edit, EM_SETSEL, 1, 2);
    command('B');
    zoom(3);
    theme();
    CHARFORMAT2W one{sizeof(one)};
    SendMessageW(edit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&one);
    CHECK(one.yHeight == 380 && (one.dwEffects & CFE_BOLD));
    SendMessageW(edit, EM_SETSEL, 2, 2);
    zoom(1);
    SendMessageW(edit, EM_SETSEL, 1, 2);
    SendMessageW(edit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&one);
    CHECK(one.yHeight == 340 && (one.dwEffects & CFE_BOLD));
    CHECK(SendMessageW(edit, EM_CANUNDO, 0, 0));
    auto named = tmp / L"test.txt";
    CHECK(writeText(named, L"一\r\n二", {true, false}));
    load(named);
    CHECK(fmt.bom && !fmt.crlf && content() == L"一\r\n二");
    load({});
    CHECK(content() == sample);

    CHECK(!pinned);
    wake(true);
    CHECK(pinned && (GetWindowLongW(win, GWL_EXSTYLE) & WS_EX_TOPMOST));
    wake(true);
    CHECK(!pinned);
    command('T');
    CHECK(pinned);
    command('T');
    CHECK(!pinned);
    DestroyWindow(win);
    fs::remove(named);
    fs::remove(draft);
    fs::remove(tmp);
    puts("ok");
}

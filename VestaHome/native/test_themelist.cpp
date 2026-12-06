// test_themelist.cpp - themelist.h: the themes of VHContent\Skin (test_themelist.bat).
#include <stdio.h>
#include "themelist.h"

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void TestAdd()
{
    ThemeList l;
    ThemeListClear(&l);
    Check(l.n == 1 && !l.name[0][0], "clear: the standard only");
    ThemeListAdd(&l, L"Mist");
    ThemeListAdd(&l, L"Blue Mist");
    ThemeListAdd(&l, L"carbon");
    Check(l.n == 4, "add: three");
    Check(!wcscmp(l.name[1], L"Blue Mist") && !wcscmp(l.name[2], L"carbon") && !wcscmp(l.name[3], L"Mist"),
          "add: sorted, any case");
    ThemeListAdd(&l, L"blue mist");
    Check(l.n == 4 && !wcscmp(l.name[1], L"Blue Mist"), "add: the same name once (the partition's first)");
    ThemeListAdd(&l, L"");
    Check(l.n == 4, "add: not an empty name");
    ThemeListAdd(&l, L"0123456789012345678901234567890123456789012345678901234567890123");
    Check(l.n == 4, "add: not a name longer than the room");
    ThemeListAdd(&l, L"..");
    Check(l.n == 4, "add: not ..");
    for (int i = 0; i < kThemeMax + 3; i++) {
        wchar_t n[8];
        _snwprintf(n, 8, L"t%02d", i);
        ThemeListAdd(&l, n);
    }
    Check(l.n == kThemeMax, "add: up to the room");
    Check(!l.name[0][0], "add: the standard stays first");
}

static void TestFind()
{
    ThemeList l;
    ThemeListClear(&l);
    ThemeListAdd(&l, L"Blue Mist");
    Check(ThemeListFind(&l, L"") == 0, "find: the standard");
    Check(ThemeListFind(&l, L"blue mist") == 1, "find: any case");
    Check(ThemeListFind(&l, L"Gone") == 0, "find: not there - the standard");
    ThemeListClear(&l);   // (the old names stay in the room: not looked at past n)
    Check(ThemeListFind(&l, L"Blue Mist") == 0, "find: only up to n");
    ThemeListAdd(&l, L"Zed");
    Check(l.n == 2 && !wcscmp(l.name[1], L"Zed"), "add: only up to n");
}

static void TestShift()   // each one before the others: all moved up by one
{
    ThemeList l;
    memset(&l, 0, sizeof(l));
    ThemeListClear(&l);
    ThemeListAdd(&l, L"c");
    ThemeListAdd(&l, L"b");
    ThemeListAdd(&l, L"a");
    Check(l.n == 4 && !wcscmp(l.name[1], L"a") && !wcscmp(l.name[2], L"b") && !wcscmp(l.name[3], L"c"),
          "add: the first place, the others moved");
}

static void TestStep()
{
    Check(ThemeStep(0, 3, 1) == 1, "step: next");
    Check(ThemeStep(2, 3, 1) == 0, "step: past the last - the first");
    Check(ThemeStep(0, 3, -1) == 2, "step: before the first - the last");
    Check(ThemeStep(1, 3, -1) == 0, "step: back");
    Check(ThemeStep(0, 1, 1) == 0, "step: the standard alone");
}

int main()
{
    TestAdd();
    TestFind();
    TestShift();
    TestStep();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

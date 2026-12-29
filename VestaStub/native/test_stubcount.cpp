// stubcount.h: when the loader gives VestaHome up for the stock shell (the user 2026-12-03: only when VestaHome
// really fell, not after quick reboots of the unit or the battery off).
#include "stubcount.h"
#include <stdio.h>
#include <string.h>

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static bool Is(const StubCnt& s, int crashes, int unseen, int running, unsigned long code)
{
    return s.crashes == crashes && s.unseen == unseen && s.running == running && s.code == code;
}

static StubCnt Boots(int n)   // n boots in a row cut short in VestaHome's first minute (power off, a quick reboot)
{
    StubCnt s = StubCntParse("");
    for (int i = 0; i < n; i++) {
        StubCntBoot(&s);
        StubCntStart(&s);
    }
    StubCntBoot(&s);   // the boot after the last one
    return s;
}

static StubCnt Crashes(int n, unsigned long code)   // VestaHome seen falling n times before its minute
{
    StubCnt s = StubCntParse("");
    for (int i = 0; i < n; i++) {
        StubCntStart(&s);
        StubCntEnd(&s, false, true, code);
    }
    return s;
}

int main()
{
    // the file
    Check(Is(StubCntParse(""), 0, 0, 0, 0), "parse: no file - all 0");
    Check(Is(StubCntParse("2"), 2, 0, 0, 0), "parse: the old one number - the crashes");
    Check(Is(StubCntParse("3\r\n"), 3, 0, 0, 0), "parse: the old given-up 3 stays given up");
    Check(Is(StubCntParse("1 17 1 C0000005"), 1, 17, 1, 0xC0000005), "parse: crashes unseen running code (decimal, hex)");
    Check(Is(StubCntParse("-4 x"), 0, 0, 0, 0), "parse: rubbish - 0");
    Check(Is(StubCntParse("2 -1 5"), 2, 0, 1, 0), "parse: a negative unseen - 0, running any - 1");
    char b[64];
    StubCnt w = StubCntParse("1 17 1 C0000005");
    int n = StubCntFormat(w, b, sizeof(b));
    Check(n == 15 && !strcmp(b, "1 17 1 C0000005"), "format: the four fields");
    Check(Is(StubCntParse(b), 1, 17, 1, 0xC0000005), "format: read back the same");
    Check(StubCntFormat(w, b, 4) == 0 && b[0] == 0, "format: no room - empty");
    Check(StubCntFormat(w, b, 15) == 0 && b[0] == 0, "format: no room for the 0 - empty");
    Check(StubCntFormat(w, b, 16) == 15, "format: just enough room");

    // what is a crash
    Check(!StubCntIsCrash(true, 0), "crash: 0 - closed itself (a second copy, the stock shell asked)");
    Check(!StubCntIsCrash(true, 3), "crash: 3 - the Exit button");
    Check(StubCntIsCrash(true, 0xC0000005), "crash: an exception");
    Check(StubCntIsCrash(true, 1), "crash: 1 - no window / killed from a task manager");
    Check(StubCntIsCrash(false, 0), "crash: the code not got - the process vanished");

    // seen falls: 3 in a row before the minute - the stock shell
    Check(StubCntVerdict(Crashes(2, 0xC0000005)) == STUB_GO, "crash: 2 - VestaHome again");
    StubCnt c3 = Crashes(3, 0xC0000005);
    Check(StubCntVerdict(c3) == STUB_CRASHES && c3.code == 0xC0000005 && c3.running == 0, "crash: 3 - the stock shell");
    StubCnt c4 = Crashes(2, 1);
    StubCntFailedStart(&c4, 2);
    Check(StubCntVerdict(c4) == STUB_CRASHES && c4.code == 2 && c4.running == 0, "crash: a failed start counts");
    StubCnt c5 = Crashes(2, 1);
    StubCntStart(&c5);
    StubCntEnd(&c5, false, true, 3);
    Check(Is(c5, 0, 0, 0, 1), "crash: a normal end breaks the row");
    StubCnt c6 = Crashes(2, 1);
    StubCntStart(&c6);
    StubCntEnd(&c6, true, true, 0xC0000005);
    Check(Is(c6, 2, 0, 0, 1), "crash: after its minute - not counted (it lived)");
    StubCnt c7 = Crashes(2, 1);
    StubCntBoot(&c7);
    StubCntStart(&c7);
    StubCntEnd(&c7, false, false, 0);
    Check(StubCntVerdict(c7) == STUB_CRASHES, "crash: the row goes on across boots");

    // unseen ends: a boot cut short in the first minute
    Check(Is(Boots(3), 0, 3, 0, 0) && StubCntVerdict(Boots(3)) == STUB_GO, "unseen: 3 quick reboots - VestaHome");
    Check(StubCntVerdict(Boots(9)) == STUB_GO, "unseen: 9 - VestaHome");
    Check(StubCntVerdict(Boots(10)) == STUB_UNSEEN, "unseen: 10 in a row - the stock shell");
    StubCnt u = Boots(10);
    StubCntBoot(&u);   // the next boot: the mark already cleared, no double count
    Check(u.unseen == 10, "unseen: the boot twice - counted once");
    StubCnt s = StubCntParse("2 9 1 C0000005");
    StubCntLived(&s);
    Check(Is(s, 0, 0, 0, 0xC0000005), "lived: its minute - both rows 0, not running");
    StubCnt p = StubCntParse("1 4 1 1");
    StubCntPause(&p);
    Check(Is(p, 1, 4, 0, 1), "pause: an update - not running, nothing counted");
    StubCnt v = StubCntParse("3 10 0 0");
    Check(StubCntVerdict(v) == STUB_CRASHES, "verdict: the crashes said first");

    // the MCU's host before an update (the video 2026-12-29: the unit reset ~25 s after its start, in the middle of the
    // set): only on the way to VestaHome - after our host the stock shell hung on its logo
    Check(StubHostEarly(false, StubCntParse("")), "host early: no shell asked, no falls - before the installer");
    Check(StubHostEarly(false, StubCntParse("2 8 1 0")), "host early: 9 unseen with this boot - still VestaHome");
    Check(!StubHostEarly(true, StubCntParse("")), "host early: the stock shell asked - not started");
    Check(!StubHostEarly(false, StubCntParse("3 0 0 1")), "host early: given up after falls - not started");
    Check(!StubHostEarly(false, StubCntParse("0 9 1 0")), "host early: the 10th unseen boot - not started");

    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

// test_bootarm.cpp - the boot job's decisions (bootarm.h), on the PC: arming over a flag already set, the boot run
// without a job, our installer's mark found in a file read in pieces.
#include <stdio.h>
#include <string.h>
#include "bootarm.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void ArmChecks()
{
    Check(ArmVerdict(-1, false) == ARM_NEW, "no flag: armed anew");
    Check(ArmVerdict(0x02, false) == ARM_OVER, "0x02 (Main.exe after 3 failed shells, or ours left): ours over it");
    Check(ArmVerdict(0x02, true) == ARM_REFUSE, "0x02 with the recovery test staged: refused");
    Check(ArmVerdict(0x03, false) == ARM_REFUSE, "another value: not ours to touch");
    Check(ArmVerdict(0x00, false) == ARM_REFUSE, "0x00: not ours either");
}

static void NoJobChecks()
{
    Check(NoJobAction(true, false, false) == NOJOB_STUB_OFF, "the stub in place: taken off");
    Check(NoJobAction(true, true, false) == NOJOB_STUB_OFF, "stub and proxy: the stub first");
    Check(NoJobAction(false, true, false) == NOJOB_ROLLBACK, "our proxy in place: rolled back");
    Check(NoJobAction(false, false, true) == NOJOB_HANDOVER, "a factory package on the card: the factory updater");
    Check(NoJobAction(false, false, false) == NOJOB_CLEAR, "nothing of ours, no package: the flag off, the shell "
          "(was: the factory updater, \"Setup not found\" at every boot)");
}

static void StubOnChecks()
{
    Check(StubOnVerdict(true, true, false) == STUBON_UPDATE, "the stub there: updated");
    Check(StubOnVerdict(false, false, false) == STUBON_MOVE, "the shell alone: renamed _orig, the stub in");
    Check(StubOnVerdict(false, true, true) == STUBON_DROP_COPY, "the shell and the same _orig: the copy goes, then as "
          "usual (the user 2026-11-26: the shell put back by hand, its _orig left)");
    Check(StubOnVerdict(false, true, false) == STUBON_REFUSE, "two different shells: not guessed");
}

static void MarkChecks()
{
    BootMarkScan s;
    BootMarkInit(&s, "VHINSTVER:");
    Check(!BootMarkFeed(&s, "abc VHINST", 10), "a part of the mark: not yet");
    Check(BootMarkFeed(&s, "VER:1.2.261126", 14), "the rest in the next piece: found");
    BootMarkInit(&s, "VHINSTVER:");
    Check(BootMarkFeed(&s, "xxVHINSTVER:1", 13), "in one piece");
    BootMarkInit(&s, "VHINSTVER:");
    Check(!BootMarkFeed(&s, "VHINSTVEX:VHINST", 16) && !BootMarkFeed(&s, "VE", 2) && BootMarkFeed(&s, "R:", 2),
          "a near miss, then the mark over three pieces");
    BootMarkInit(&s, "VHINSTVER:");
    Check(BootMarkFeed(&s, "VVHINSTVER:", 11), "a repeated first letter before it");
    BootMarkInit(&s, "VHINSTVER:");
    Check(BootMarkFeed(&s, "VHINSTVHINSTVER:", 16), "a part of the mark that turns out to start it again");
    BootMarkInit(&s, "VHINSTVER:");
    Check(!BootMarkFeed(&s, "aVHINSTV", 8) && BootMarkFeed(&s, "HINSTVER:", 9), "the same over two pieces");
    BootMarkInit(&s, "VHINSTVER:");
    const char* bits[] = { "zzzzV", "HI", "N", "ST", "V", "E", "R", ":" };
    bool got = false, early = false;
    for (int i = 0; i < 8; i++) {
        bool f = BootMarkFeed(&s, bits[i], (int)strlen(bits[i]));
        early = early || (f && i < 7);
        got = got || f;
    }
    Check(got && !early, "a mark over many short pieces: found at its last letter, not before");
    BootMarkInit(&s, "VHINSTVER:");
    Check(!BootMarkFeed(&s, "VHINSTVER", 9) && !BootMarkFeed(&s, "x", 1) && !BootMarkFeed(&s, ":", 1),
          "a letter between: no mark");
    BootMarkInit(&s, "VHINSTVER:");
    Check(!BootMarkFeed(&s, "123456789", 9) && !BootMarkFeed(&s, "VHINSTVE", 8) && BootMarkFeed(&s, "R:", 2),
          "a piece of exactly len - 1, then the mark over the next two");
    BootMarkInit(&s, "VHINSTVER:");
    BootMarkFeed(&s, "VHINSTVER", 9);   // (its tail starts with the mark's first letter)
    BootMarkInit(&s, "VHINSTVER:");
    Check(!BootMarkFeed(&s, "HINSTVER:", 9), "started again: the old tail is gone");
    BootMarkInit(&s, "VHINSTVER:");
    char z[4] = { 'V', 0, 'H', 0 };
    Check(!BootMarkFeed(&s, z, 4) && !BootMarkFeed(&s, "INSTVER:", 8), "zeros break the mark");
}

static void SessionChecks()
{
    Check(SessionStartWhat(true, false) == START_INIT,
          "the CAN panel's firmware (Windows' Init.exe): Init.exe - it starts the shell and the panel");
    Check(SessionStartWhat(false, false) == START_SHELL, "the stock firmware: the shell");
    Check(SessionStartWhat(true, true) == START_SHELL, "the canrec job: the shell alone, the panel left off (COM3 free)");
    Check(SessionStartWhat(false, true) == START_SHELL, "canrec without Init.exe: the shell");
    // Init.exe would not start (the tester's 1.3.6.1, 2026-11-27: err 87): its work done by us - the shell, then the
    // panel as Init.exe would (its exe there, no SwUpdate.flag)
    Check(InitFallbackPanel(true, false), "Init.exe failed: the panel after the shell");
    Check(!InitFallbackPanel(false, false), "no can_panel.exe: no panel");
    Check(!InitFallbackPanel(true, true), "SwUpdate.flag there: no panel (as Init.exe)");
    // the end of the boot run (the desk unit 2026-12-22: Main.exe gone by then, nobody started the shell - the logo
    // for good without the MCU's reset)
    Check(BootStartsShell(0, false), "no shell: started, Main.exe alive or not");
    Check(!BootStartsShell(1, false), "the shell up (the rollback started it): not twice");
    Check(!BootStartsShell(-1, false), "no toolhelp, unknown: not started twice");
    Check(!BootStartsShell(0, true), "the MCU reset on its way: left alone");
    // the set at the boot takes longer than the MCU waits for its host (~25 s, the video 2026-12-29)
    Check(BootHostNeeded(true, true), "the set, our loader in place: it hosts the MCU meanwhile");
    Check(!BootHostNeeded(true, false), "the stock shell in place: no host of ours");
    Check(!BootHostNeeded(false, true), "no set: a few seconds, no host");
}

static void ResultChecks()
{
    Check(BootResultParse("ok\r\nstub on\r\n", 13) == BOOTRES_OK, "ok and the job: success");
    Check(BootResultParse("ok", 2) == BOOTRES_OK, "ok alone (no line end): success");
    Check(BootResultParse("fail\r\nstub on rollback\r\n", 24) == BOOTRES_FAIL, "fail: a failed job");
    Check(BootResultParse("okay\r\n", 6) == BOOTRES_NONE, "not the word ok: none");
    Check(BootResultParse("", 0) == BOOTRES_NONE, "empty (cut by a reset): none");
    Check(BootResultParse("o", 1) == BOOTRES_NONE, "a piece of ok: none");
    Check(BootResultParse("ok\r\n", 1) == BOOTRES_NONE, "only n bytes are read");
    Check(BootResultParse("faile", 5) == BOOTRES_NONE, "not the word fail: none");
    Check(BootResultParse("fail", 4) == BOOTRES_FAIL, "fail alone: a failed job");
    Check(BootResultParse("ok job", 6) == BOOTRES_OK, "ok then a space: success");
    Check(BootResultParse("ok\njob", 6) == BOOTRES_OK, "ok then LF: success");
    char t[16];
    BootResultText(t, sizeof(t), true, "stub on\r\n");
    Check(!strcmp(t, "ok\r\nstub on\r\n") && BootResultParse(t, (int)strlen(t)) == BOOTRES_OK, "written ok: read ok");
    BootResultText(t, sizeof(t), false, "vh stub on rollback\r\n");
    Check(!strcmp(t, "fail\r\nvh stub o") &&BootResultParse(t, (int)strlen(t)) == BOOTRES_FAIL,
          "written fail, a long job cut to the buffer: read fail");
}

static void CleanChecks()
{
    Check(BootCleanVerdict(false, false, false, BOOTRES_OK) == CLEAN_NONE, "no SwDnl.exe on the card: nothing");
    Check(BootCleanVerdict(true, true, false, BOOTRES_OK) == CLEAN_PENDING, "a job waits: kept");
    Check(BootCleanVerdict(true, false, true, BOOTRES_OK) == CLEAN_PENDING,
          "SwUpdate.flag there (a job, Main.exe's after failed shells, a factory update): kept");
    Check(BootCleanVerdict(true, false, false, BOOTRES_FAIL) == CLEAN_FAILED, "the job failed: kept for a retry");
    Check(BootCleanVerdict(true, false, false, BOOTRES_NONE) == CLEAN_NO_RESULT,
          "no result (an installer older than the result file, a reset mid-job): kept");
    Check(BootCleanVerdict(true, false, false, BOOTRES_OK) == CLEAN_REMOVE, "done, nothing pending: removed (ours?)");
    Check(BootCleanVerdict(false, true, true, BOOTRES_FAIL) == CLEAN_NONE, "no exe wins over everything");
    Check(BootCleanOurs(CLEAN_REMOVE, true) == CLEAN_REMOVE, "our installer's mark in it: removed");
    Check(BootCleanOurs(CLEAN_REMOVE, false) == CLEAN_FOREIGN, "no mark (a factory updater, any other file): kept");
    Check(BootCleanOurs(CLEAN_PENDING, true) == CLEAN_PENDING, "the mark never turns a keep into a remove");
}

static void SetOnlyChecks()   // VestaHome's "Обновить" for the set's programs alone (\SDMMC\VestaBundle.only)
{
    Check(SetOnlyMatch("261208-1a2b", 11, "261208-1a2b"), "the mark of this set: its programs alone");
    Check(!SetOnlyMatch("261208-1a2b\r\n", 13, "261208-1a2b"), "a line end after it: not this (VestaHome writes the version alone)");
    Check(SetOnlyMatch("x", 1, "x"), "a one-sign version: matched");
    Check(!SetOnlyMatch("261207-ffff", 11, "261208-1a2b"), "another set's mark (left over): VestaHome too");
    Check(!SetOnlyMatch("261208-1a2", 10, "261208-1a2b"), "a part of the version: no");
    Check(!SetOnlyMatch("261208-1a2bc", 12, "261208-1a2b"), "longer: no");
    Check(!SetOnlyMatch("", 0, ""), "empty mark, no version: no");
    Check(!SetOnlyMatch("x", -1, "x"), "no file: no");
}

static void TenthChecks()   // the set's check on the screen (VL17 2026-12-25)
{
    Check(BootArmTenth(0, 1000) == 0, "nothing yet: 0");
    Check(BootArmTenth(500, 1000) == 4, "half (the tenth is over its bytes): 4");
    Check(BootArmTenth(999, 1000) == 9, "all but a byte: not 100 % yet");
    Check(BootArmTenth(1000, 1000) == 10, "all: 100 %");
    Check(BootArmTenth(0, 0) == 10, "an empty set: done, no division by 0");
    Check(BootArmTenth(4000000000u, 4100000000u) == 9, "4 GB: no overflow");
}

int main()
{
    ResultChecks();
    CleanChecks();
    SessionChecks();
    ArmChecks();
    NoJobChecks();
    StubOnChecks();
    MarkChecks();
    SetOnlyChecks();
    TenthChecks();
    printf("bootarm: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

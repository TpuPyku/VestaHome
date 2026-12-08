// panelstub.h: VestaStub in place of the CAN panel's can_panel.exe (the user 2026-12-04). Exit code: the failed checks.
#include "panelstub.h"
#include <stdio.h>

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static const wchar_t kSelf[] = L"\\ResidentFlash\\CAN\\can_panel.exe";

static void Verdict()
{
    Check(PanelStubVerdict(kSelf, false, true) == PANEL_START, "the panel's name, no flag, the original there: start");
    Check(PanelStubVerdict(L"\\ResidentFlash\\CAN\\CAN_PANEL.EXE", false, true) == PANEL_START, "any case");
    Check(PanelStubVerdict(kSelf, true, true) == PANEL_OFF, "the flag: not started");
    Check(PanelStubVerdict(kSelf, false, false) == PANEL_NONE, "no original: nothing to start");
    Check(PanelStubVerdict(kSelf, true, false) == PANEL_OFF, "the flag says it first");
    Check(PanelStubVerdict(L"\\ResidentFlash\\navigation\\app\\G3NavHMI.exe", false, true) == PANEL_NOT,
          "in place of the shell: not the panel's stub");
    Check(PanelStubVerdict(L"\\ResidentFlash\\CAN\\can_panel_orig.exe", false, true) == PANEL_NOT,
          "the original's name is not ours");
    Check(PanelStubVerdict(L"can_panel.exe", false, true) == PANEL_START, "a bare name");
    Check(PanelStubVerdict(L"\\x\\can_panel.exe.bak", false, true) == PANEL_NOT, "a longer name: not");
}

static void Orig()
{
    wchar_t o[64];
    PanelStubOrig(kSelf, o, 64);
    Check(!wcscmp(o, L"\\ResidentFlash\\CAN\\can_panel_orig.exe"), "the original beside the stub");
    PanelStubOrig(L"can_panel.exe", o, 64);
    Check(!wcscmp(o, L"can_panel_orig.exe"), "a bare name: the bare original");
    wmemset(o, L'X', 64);
    PanelStubOrig(kSelf, o, 20);
    Check(!wcscmp(o, L"\\ResidentFlash\\CAN\\") && o[20] == L'X', "cut to its room, nothing past it");
}

static void Flag()   // the switch's flag beside the stub (the user 2026-12-06: \SDMMC came up too late)
{
    wchar_t f[64];
    PanelStubFlag(kSelf, f, 64);
    Check(!wcscmp(f, L"\\ResidentFlash\\CAN\\CanPanel.off"), "the flag beside the stub");
    PanelStubFlag(L"can_panel.exe", f, 64);
    Check(!wcscmp(f, L"CanPanel.off"), "a bare name: the bare flag");
    wmemset(f, L'X', 64);
    PanelStubFlag(kSelf, f, 20);
    Check(!wcscmp(f, L"\\ResidentFlash\\CAN\\") && f[20] == L'X', "the flag cut to its room, nothing past it");
}

static void Proc()
{
    Check(PanelProcIs(L"can_panel.exe") && PanelProcIs(L"CAN_PANEL_ORIG.EXE"), "the panel runs under either name");
    Check(!PanelProcIs(L"can_panel.exe.bak") && !PanelProcIs(L"VestaHome.exe") && !PanelProcIs(L""), "others: not");
}

int main()
{
    Verdict();
    Orig();
    Flag();
    Proc();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

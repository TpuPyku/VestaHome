// test_panfix.cpp - panfix.h on the PC: the word is replaced only in the known xbtprot.dll, and BTCENDIS then gets the
// function that sends nothing. A made-up image; with the stock DLL's path as the argument - that one too, laid out and
// relocated as the unit's loader does. Exit code: the failed checks.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "panfix.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

static unsigned char* s_im;   // (VirtualAlloc: 64 KB aligned, as the loader's)
static unsigned long& W(unsigned long rva) { return *(unsigned long*)(s_im + rva); }

static unsigned long RealFilter(unsigned long, void*) { return 2; }

static int s_calls;
static unsigned long RealRegister(void* rx, void* txDone, void* filterDone, void** tx, PanFilterFn* filter)
{
    s_calls++;
    *tx = (void*)((char*)rx + (txDone == (void*)2 && filterDone == (void*)3 ? 0x100 : 0));
    *filter = RealFilter;
    return 7;
}

static void MakeUp()
{
    static const unsigned long kWords[][2] = { { 0x7EF28, 0xE92D41F0 }, { 0x7EF54, 0xE58E8000 }, { 0x7EF58, 0xE3A00000 },
        { 0x7EF5C, 0xE8BD81F0 }, { 0x7F96C, 0xE92D43F0 }, { 0x7F984, 0xE59837E0 }, { 0x7F988, 0xE3530005 } };
    memset(s_im, 0, 0x95000);
    for (int i = 0; i < 7; i++)
        W(kWords[i][0]) = kWords[i][1];
    W(0x7EF60) = (unsigned long)s_im + kPanFilterRva;
    W(kPanTableRva) = 2;
    W(kPanTableRva + 8) = (unsigned long)s_im + kPanRegisterRva;
}

static void TestKnown()
{
    unsigned long* t = &W(kPanTableRva);
    MakeUp();
    Check(PanFixKnown(t), "the known build");
    static const unsigned long kEach[] = { kPanTableRva, kPanTableRva + 8, 0x7EF28, 0x7EF54, 0x7EF58, 0x7EF5C, 0x7EF60,
                                           0x7F96C, 0x7F984, 0x7F988 };
    for (int i = 0; i < 10; i++) {
        MakeUp();
        W(kEach[i]) ^= 0x10;
        unsigned long reg = t[2];
        Check(!PanFixKnown(t) && !PanFixApply(t) && t[2] == reg, "one word other: left alone");
    }
    MakeUp();
    Check(!PanFixKnown(t + 1), "a table elsewhere");
}

static void TestHook()
{
    unsigned long* t = &W(kPanTableRva);
    MakeUp();
    unsigned long was = t[2];
    Check(PanFixApply(t) && t[2] != was && (unsigned long)s_panRegister == was, "applied, the original kept");
    Check(!PanFixApply(t) && (unsigned long)s_panRegister == was, "a second time: nothing");
    s_panRegister = RealRegister;
    void* tx = NULL;
    PanFilterFn f = NULL;
    unsigned long r = ((PanRegisterFn)t[2])((void*)0x1000, (void*)2, (void*)3, &tx, &f);
    Check(r == 7 && s_calls == 1 && tx == (void*)0x1100, "the original called with everything");
    Check(f && f != RealFilter && f(1, NULL) == 0 && f(0, NULL) == 0, "the filter answers at once");
}

static void TestStock(const char* path)
{
    FILE* f = fopen(path, "rb");
    if (!f) {
        printf("(no stock xBtProt.dll here: only the made-up image)\n");
        return;
    }
    static unsigned char raw[0x400000];
    fread(raw, 1, sizeof(raw), f);
    fclose(f);
    IMAGE_NT_HEADERS32* nt = (IMAGE_NT_HEADERS32*)(raw + ((IMAGE_DOS_HEADER*)raw)->e_lfanew);
    IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt);
    memset(s_im, 0, 0x400000);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
        memcpy(s_im + s[i].VirtualAddress, raw + s[i].PointerToRawData, s[i].SizeOfRawData);
    unsigned long delta = (unsigned long)s_im - nt->OptionalHeader.ImageBase;
    IMAGE_DATA_DIRECTORY rel = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    for (unsigned long o = 0; o < rel.Size;) {
        IMAGE_BASE_RELOCATION* b = (IMAGE_BASE_RELOCATION*)(s_im + rel.VirtualAddress + o);
        WORD* e = (WORD*)(b + 1);
        for (unsigned long i = 0; i < (b->SizeOfBlock - 8) / 2; i++)
            if (e[i] >> 12 == IMAGE_REL_BASED_HIGHLOW)
                W(b->VirtualAddress + (e[i] & 0xFFF)) += delta;
        o += b->SizeOfBlock;
    }
    Check(PanFixKnown(&W(kPanTableRva)), "the stock xBtProt.dll is the known build");
    Check(PanFixApply(&W(kPanTableRva)) && (unsigned long)s_panRegister == (unsigned long)s_im + 0x7EF28, "... and applied");
}

int main(int argc, char** argv)
{
    s_im = (unsigned char*)VirtualAlloc(NULL, 0x400000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    TestKnown();
    TestHook();
    if (argc > 1)
        TestStock(argv[1]);
    printf("panfix: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

// textdoc.cpp - a text file as lines, the text editor's document (textdoc.h).
#include "textdoc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "validutf8.h"

void TdFree(TextDoc* d)
{
    for (int i = 0; i < d->count; i++)
        free(d->line[i]);
    d->count = 0;
    d->bom = d->ansi = d->ro = false;
}

static wchar_t* Dup(const wchar_t* s)
{
    wchar_t* p = (wchar_t*)malloc((wcslen(s) + 1) * sizeof(wchar_t));
    if (p)
        wcscpy(p, s);
    return p;
}

static bool Set(TextDoc* d, int i, const wchar_t* s)   // line i (i == count: a new last one, counted by the caller)
{
    wchar_t* p = Dup(s);
    if (!p)
        return false;
    if (i < d->count)
        free(d->line[i]);
    d->line[i] = p;
    return true;
}

static bool HasBom(const char* buf)
{
    const unsigned char* u = (const unsigned char*)buf;
    return u[0] == 0xEF && u[1] == 0xBB && u[2] == 0xBF;
}

// How the text is written (its BOM; UTF-8 or the ANSI page); where its first line starts
static char* Encoding(TextDoc* d, char* text)
{
    d->bom = HasBom(text);
    d->ansi = !d->bom && !ValidUtf8((const unsigned char*)text);
    return d->bom ? text + 3 : text;
}

// One line of the text (its CR dropped) as wide characters; false: too long, cut
static bool Widen(const TextDoc* d, const char* p, wchar_t* line)
{
    UINT cp = d->ansi ? CP_ACP : CP_UTF8;
    if (MultiByteToWideChar(cp, 0, p, -1, line, kTdLen) > 0)
        return true;
    int n = MultiByteToWideChar(cp, 0, p, kTdLen / 2, line, kTdLen - 1);   // its first half (ended: was not)
    line[n > 0 ? n : 0] = 0;
    return false;
}

// The line at p cut out of the text (its end zeroed, its CR dropped); where the next one starts
static char* CutLine(char* p)
{
    char* end = strchr(p, '\n');
    if (end)
        *end = 0;
    int n = (int)strlen(p);
    if (n && p[n - 1] == '\r')
        p[--n] = 0;
    return end ? end + 1 : p + n;
}

TdRead TdParse(TextDoc* d, char* text)
{
    TdFree(d);
    char* p = Encoding(d, text);
    bool cut = false;
    while (*p && d->count < kTdMax) {
        char* next = CutLine(p);
        wchar_t line[kTdLen];
        cut = !Widen(d, p, line) || cut;
        if (!Set(d, d->count, line))
            break;
        d->count++;
        p = next;
    }
    d->ro = *p || cut;
    return *p ? TD_LONG : cut ? TD_CUT : TD_OK;
}

static bool WriteLines(HANDLE h, const TextDoc* d)
{
    DWORD w;
    if (d->bom && !WriteFile(h, "\xEF\xBB\xBF", 3, &w, NULL))
        return false;
    for (int i = 0; i < d->count; i++) {
        char line[kTdLen * 3 + 2];
        int n = WideCharToMultiByte(d->ansi ? CP_ACP : CP_UTF8, 0, d->line[i], -1, line, kTdLen * 3, NULL, NULL);
        n = n > 0 ? n - 1 : 0;
        line[n++] = '\r';
        line[n++] = '\n';
        if (!WriteFile(h, line, n, &w, NULL) || (int)w != n)
            return false;
    }
    return true;
}

bool TdSave(const TextDoc* d, const wchar_t* path)
{
    if (d->ro)
        return false;
    wchar_t bak[MAX_PATH + 8];
    _snwprintf(bak, MAX_PATH + 8, L"%s.bak", path);
    bak[MAX_PATH + 7] = 0;
    DeleteFile(bak);
    MoveFile(path, bak);
    HANDLE h = CreateFile(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    bool ok = h != INVALID_HANDLE_VALUE && WriteLines(h, d);
    if (h != INVALID_HANDLE_VALUE)
        CloseHandle(h);
    if (!ok) {   // the old one back
        DeleteFile(path);
        MoveFile(bak, path);
    }
    return ok;
}

int TdKeyLen(const wchar_t* s)
{
    if (s[0] == L'#' || s[0] == L';' || s[0] == L'[')
        return 0;
    const wchar_t* e = wcschr(s, L'=');
    return e && e > s ? (int)(e - s) : 0;
}

void TdPart(const TextDoc* d, int i, wchar_t* buf, int cap)
{
    const wchar_t* s = d->line[i];
    int k = TdKeyLen(s);
    wcsncpy(buf, k ? s + k + 1 : s, cap - 1);
    buf[cap - 1] = 0;
}

bool TdPutPart(TextDoc* d, int i, const wchar_t* text)
{
    wchar_t line[kTdLen * 2];
    int k = TdKeyLen(d->line[i]);
    if (k)
        _snwprintf(line, kTdLen * 2, L"%.*s=%s", k, d->line[i], text);
    else
        _snwprintf(line, kTdLen * 2, L"%s", text);
    line[kTdLen - 1] = 0;
    return wcscmp(line, d->line[i]) && Set(d, i, line);
}

bool TdInsert(TextDoc* d, int i, const wchar_t* s)
{
    wchar_t* p = d->count < kTdMax ? Dup(s) : NULL;
    if (!p)
        return false;
    for (int k = d->count; k > i; k--)
        d->line[k] = d->line[k - 1];
    d->line[i] = p;
    d->count++;
    return true;
}

void TdDelete(TextDoc* d, int i)
{
    free(d->line[i]);
    for (int k = i; k < d->count - 1; k++)
        d->line[k] = d->line[k + 1];
    d->count--;
}

// musdir.cpp - a media browser's folder (see musdir.h).
#include "musdir.h"
#include <stdlib.h>
#include <stdio.h>

int DirNameCmp(const void* a, const void* b)   // (the folders and the files are sorted apart: by name only)
{
    return _wcsicmp(*(const wchar_t* const*)a, *(const wchar_t* const*)b);
}

void DirFree(wchar_t** v, int n)
{
    for (int i = 0; i < n; i++)
        free(v[i]);
}

static wchar_t* Name(const WIN32_FIND_DATA& fd, bool isDir)
{
    size_t len = wcslen(fd.cFileName);
    wchar_t* s = (wchar_t*)malloc((len + 2) * sizeof(wchar_t));
    if (s) {
        wcscpy(s, fd.cFileName);
        if (isDir)
            wcscat(s, L"\\");
    }
    return s;
}

// An entry this pass takes: not hidden, not ".x"; a folder in the folders' pass, a wanted file in the files'.
static bool Takes(const WIN32_FIND_DATA& fd, bool dirs, DirWant want)
{
    bool isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    if (fd.cFileName[0] == L'.' || (fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) || isDir != dirs)
        return false;
    return isDir || want(fd.cFileName);
}

// One pass over `dir`: its folders (dirs) or its wanted files; false - the room ran out (*n == cap).
static bool Pass(const wchar_t* dir, wchar_t** v, int* n, int cap, bool dirs, DirWant want)
{
    wchar_t pat[MAX_PATH];
    _snwprintf(pat, MAX_PATH, L"%s*", dir);
    pat[MAX_PATH - 1] = 0;
    WIN32_FIND_DATA fd;
    HANDLE h = FindFirstFile(pat, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return true;
    bool fits = true;
    do {
        if (!Takes(fd, dirs, want))
            continue;
        if (*n == cap) {
            fits = false;
            break;
        }
        wchar_t* s = Name(fd, dirs);
        if (!s)
            break;
        v[(*n)++] = s;
    } while (FindNextFile(h, &fd));
    FindClose(h);
    return fits;
}

int DirList(const wchar_t* dir, wchar_t** v, int cap, bool folders, DirWant want, bool* cut)
{
    int n = 0;
    bool fits = !folders || Pass(dir, v, &n, cap, true, want);
    int files = n;
    fits = Pass(dir, v, &n, cap, false, want) && fits;
    qsort(v, files, sizeof(wchar_t*), DirNameCmp);
    qsort(v + files, n - files, sizeof(wchar_t*), DirNameCmp);
    *cut = !fits;
    return n;
}

// One folder of the tree (sub: its path inside the top, "" or "A\B\"): its own files, then its subfolders.
static void TreeIn(const wchar_t* top, const wchar_t* sub, wchar_t** v, int* n, int cap, DirWant want, int depth,
                   bool* cut)
{
    enum { kLevel = 2000 };   // the entries of one folder (a card's root with 400+ files)
    wchar_t dir[MAX_PATH];
    _snwprintf(dir, MAX_PATH, L"%s%s", top, sub);
    dir[MAX_PATH - 1] = 0;
    wchar_t** e = (wchar_t**)malloc(kLevel * sizeof(wchar_t*));
    if (!e)
        return;
    bool more;
    int k = DirList(dir, e, kLevel, depth > 0, want, &more);
    int folders = 0;
    while (folders < k && e[folders][wcslen(e[folders]) - 1] == L'\\')
        folders++;
    for (int i = folders; i < k; i++) {   // the files
        if (*n == cap) {
            *cut = true;
            break;
        }
        wchar_t p[MAX_PATH];
        _snwprintf(p, MAX_PATH, L"%s%s", sub, e[i]);
        p[MAX_PATH - 1] = 0;
        v[*n] = _wcsdup(p);
        if (v[*n])
            (*n)++;
    }
    for (int i = 0; i < folders && !*cut; i++) {   // then each subfolder
        wchar_t s[MAX_PATH];
        _snwprintf(s, MAX_PATH, L"%s%s", sub, e[i]);
        s[MAX_PATH - 1] = 0;
        TreeIn(top, s, v, n, cap, want, depth - 1, cut);
    }
    DirFree(e, k);
    free(e);
}

int DirTree(const wchar_t* dir, wchar_t** v, int cap, DirWant want, int depth, bool* cut)
{
    int n = 0;
    *cut = false;
    TreeIn(dir, L"", v, &n, cap, want, depth, cut);
    return n;
}

// ---- "Повтор всего": the folders in the paths' order (DirStepWith)
enum { kSubMax = 2000 };   // the subfolders of one folder looked at

static bool NoFile(const wchar_t*) { return false; }

// Entry e (sorted) taken over the one taken so far (got): how 0 the first, 1 the last, 2 the first after `at`, 3 the
// last before `at`.
static bool PickTakes(int how, const wchar_t* e, const wchar_t* at, int got)
{
    if (how < 2)
        return how == 1 || got < 0;
    int c = _wcsicmp(e, at);
    return how == 2 ? c > 0 && got < 0 : c < 0;
}

// A subfolder of dir ("Name\") into name: how 0 the first, 1 the last, 2 the one after `at`, 3 the one before `at`.
static bool PickSub(const wchar_t* dir, const wchar_t* at, int how, wchar_t* name)
{
    wchar_t** e = (wchar_t**)malloc(kSubMax * sizeof(wchar_t*));
    if (!e)
        return false;
    bool cut;
    int k = DirList(dir, e, kSubMax, true, NoFile, &cut), got = -1;
    for (int i = 0; i < k; i++)
        if (PickTakes(how, e[i], at, got))
            got = i;
    if (got >= 0)
        wcscpy(name, e[got]);
    DirFree(e, k);
    free(e);
    return got >= 0;
}

static void Join(wchar_t* out, const wchar_t* dir, const wchar_t* name)
{
    _snwprintf(out, MAX_PATH, L"%s%s", dir, name);
    out[MAX_PATH - 1] = 0;
}

// cur ("X\") -> its parent into parent, its own name ("Name\") into name.
static void Split(const wchar_t* cur, wchar_t* parent, wchar_t* name)
{
    wcscpy(parent, cur);
    int l = (int)wcslen(parent);
    int i = l - 2;
    while (i >= 0 && parent[i] != L'\\')
        i--;
    wcscpy(name, parent + i + 1);
    parent[i + 1] = 0;
}

static void LastDown(wchar_t* d)   // d -> the last folder under it, the deepest (itself without subfolders)
{
    wchar_t name[MAX_PATH], next[MAX_PATH];
    while (PickSub(d, NULL, 1, name)) {
        Join(next, d, name);
        wcscpy(d, next);
    }
}

// The folder after cur in the paths' order under top (kids: cur's own subfolders first); after the last - top.
static void After(const wchar_t* top, wchar_t* cur, bool kids)
{
    wchar_t name[MAX_PATH], parent[MAX_PATH], next[MAX_PATH];
    if (kids && PickSub(cur, NULL, 0, name)) {
        Join(next, cur, name);
        wcscpy(cur, next);
        return;
    }
    while (_wcsicmp(cur, top)) {
        Split(cur, parent, name);
        if (PickSub(parent, name, 2, next)) {
            Join(cur, parent, next);
            return;
        }
        wcscpy(cur, parent);
    }
}

// The folder before cur in that order; before top - the last of all.
static void Before(const wchar_t* top, wchar_t* cur)
{
    wchar_t name[MAX_PATH], parent[MAX_PATH], prev[MAX_PATH];
    if (!_wcsicmp(cur, top)) {
        LastDown(cur);
        return;
    }
    Split(cur, parent, name);
    if (PickSub(parent, name, 3, prev)) {
        Join(cur, parent, prev);
        LastDown(cur);
        return;
    }
    wcscpy(cur, parent);
}

static bool HasWanted(const wchar_t* dir, DirWant want)
{
    wchar_t* one[1];
    bool cut;
    int n = DirList(dir, one, 1, false, want, &cut);
    DirFree(one, n);
    return n > 0 || cut;
}

static bool Under(const wchar_t* top, const wchar_t* dir)   // dir a folder there, top's or under it
{
    DWORD a = GetFileAttributes(dir);
    return a != 0xFFFFFFFF && (a & FILE_ATTRIBUTE_DIRECTORY) && !_wcsnicmp(dir, top, wcslen(top));
}

bool DirStepWith(const wchar_t* top, const wchar_t* dir, bool tree, int step, DirWant want, wchar_t* out)
{
    enum { kSteps = 5000 };   // (a card's folders gone round at most once)
    if (!Under(top, dir))
        return false;
    wchar_t cur[MAX_PATH];
    wcsncpy(cur, dir, MAX_PATH - 1);
    cur[MAX_PATH - 1] = 0;
    for (int i = 0; i < kSteps; i++) {
        if (step > 0)
            After(top, cur, i > 0 || !tree);
        else
            Before(top, cur);
        bool back = !_wcsicmp(cur, dir);
        if (back || HasWanted(cur, want)) {
            wcscpy(out, cur);
            return !back || tree || HasWanted(cur, want);
        }
    }
    return false;
}

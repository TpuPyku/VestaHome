// camnav.cpp - see camnav.h.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "camnav.h"
#include "camlimit.h"

const CamNavCountry kCamNavCountries[CN_COUNT] = {
    { "RU", L"Россия", "1h1H9k4t4mbnKy1WKs5Y9VBApGuW6qwFV" },
    { "BY", L"Беларусь", "1FauoFsG535LdzRbEHTnVBO6yjEh53KB5" },
    { "UA", L"Украина", "1mpV3eOKR4JTtxOiEbPZMzixV4kNl6y-W" },
    { "KZ", L"Казахстан", "1dJRH4uyQ2vNtpPPXqcaMOp5nyhs0rYvN" } };

const char kCamNavHeader[] = "IDX,X,Y,TYPE,SPEED,DirType,Direction\r\n";

static int CountryBit(const wchar_t* code, int len)   // 0: no such country
{
    for (int c = 0; c < CN_COUNT; c++)
        if (len == 2 && code[0] == (wchar_t)kCamNavCountries[c].code[0] &&
            code[1] == (wchar_t)kCamNavCountries[c].code[1])
            return 1 << c;
    return 0;
}

int CamNavMask(const wchar_t* list)
{
    int mask = 0;
    for (const wchar_t* p = list; *p;) {
        const wchar_t* e = wcschr(p, L',');
        mask |= CountryBit(p, e ? (int)(e - p) : (int)wcslen(p));
        if (!e)
            break;
        p = e + 1;
    }
    return mask;
}

// The chosen countries' codes or names joined with sep, as many whole ones as fit.
static void Join(int mask, wchar_t* out, int cap, bool names)
{
    int n = 0;
    out[0] = 0;
    for (int c = 0; c < CN_COUNT; c++) {
        if (!(mask & 1 << c))
            continue;
        wchar_t code[] = { (wchar_t)kCamNavCountries[c].code[0], (wchar_t)kCamNavCountries[c].code[1], 0 };
        const wchar_t* item = names ? kCamNavCountries[c].name : code;
        const wchar_t* sep = !n ? L"" : names ? L", " : L",";
        int need = (int)(wcslen(sep) + wcslen(item));
        if (n + need >= cap)
            break;
        wcscpy(out + n, sep);
        wcscat(out + n, item);
        n += need;
    }
}

void CamNavList(int mask, wchar_t* out, int cap)
{
    Join(mask, out, cap, false);
}

void CamNavNames(int mask, wchar_t* out, int cap)
{
    Join(mask, out, cap, true);
}

void CamNavUrl(int country, char* url, int cap)
{
    _snprintf(url, cap, "https://drive.google.com/uc?export=download&id=%s", kCamNavCountries[country].driveId);
    url[cap - 1] = 0;
}

bool CamNavCamera(int kind, int speed, int* type, int* limit)
{
    if (kind == 101) {   // New Navitel's 101: only a lane camera (25) and a radar complex (155) are cameras
        *type = 1;
        *limit = 0;
        return speed == 25 || speed == 155;
    }
    if (!CamNavKind(kind))
        return false;
    *type = kind;
    if (kind == 5 && speed % 10 == 5)   // an ambush's subtypes: control at x5 - 5, 125..155 other kinds
        *limit = speed < 120 ? speed - 5 : 0;
    else
        *limit = CamLimit(speed);
    return true;
}

int CamNavKind(int type)
{
    switch (type) {
    case 1:
    case 4:
        return CAMK_SPEED;
    case 3:
        return CAMK_LIGHT;
    case 5:
        return CAMK_AMBUSH;
    }
    return 0;
}

bool CamNavHeader(const char* line)
{
    if (!strncmp(line, "\xef\xbb\xbf", 3))
        line += 3;
    while (*line == ' ')
        line++;
    return !strncmp(line, "IDX,", 4);
}

static bool Space(char c)
{
    return c == ' ' || c == '\t';
}

// A field without its spaces around (cut in place).
static char* Trim(char* s)
{
    while (Space(*s))
        s++;
    for (int n = (int)strlen(s); n && Space(s[n - 1]); n--)
        s[n - 1] = 0;
    return s;
}

// A whole field as a number (Python's float(v)); false: empty or not a number.
static bool Num(const char* f, double* v)
{
    char* end;
    *v = strtod(f, &end);
    return *f && !*end;
}

static char* Sep(char* p)   // the next ',' or ';' (or the end)
{
    while (*p && *p != ',' && *p != ';')
        p++;
    return p;
}

// The line's first 7 fields (',' or ';' between them, cut in place, trimmed); false: fewer.
static bool Fields(char* line, char* f[7])
{
    char* p = line;
    for (int i = 0; i < 7; i++) {
        char* e = Sep(p);
        char end = *e;
        *e = 0;
        f[i] = Trim(p);
        if (!end && i < 6)
            return false;
        p = e + 1;
    }
    return true;
}

// speedcams.parse's row: idx int, X Y numbers, TYPE SPEED DirType Direction int(float(v)); false: a bad line.
static bool Parse(char* f[7], int v[7])
{
    char* end;
    v[0] = (int)strtol(f[0], &end, 10);
    if (!*f[0] || *end)
        return false;
    for (int i = 1; i < 7; i++) {
        double d;
        if (!Num(f[i], &d))
            return false;
        v[i] = (int)d;
    }
    return true;
}

int CamNavRow(const char* line, int kinds, char* out, int cap)
{
    char buf[256];
    if (strlen(line) >= sizeof(buf))
        return 0;
    strcpy(buf, line);
    char* f[7];
    int v[7], type, limit;
    if (!Fields(buf, f) || !Parse(f, v) || !CamNavCamera(v[3], v[4], &type, &limit) || !(CamNavKind(type) & kinds))
        return 0;
    int n = _snprintf(out, cap, "%d,%s,%s,%d,%d,%d,%d\r\n", v[0], f[1], f[2], type, limit, v[5], v[6]);
    return (unsigned)n < (unsigned)cap ? n : 0;   // (-1: no room)
}

void CamNavStart(CamNavParse* p, int kinds)
{
    memset(p, 0, sizeof(*p));
    p->kinds = kinds;
}

static bool Blank(const char* s)
{
    while (*s == ' ')
        s++;
    return !*s;
}

// The line gathered: the header first (else the answer is not the file), then the cameras out.
static bool Line(CamNavParse* p, CamNavEmit emit, void* ctx)
{
    p->line[p->len] = 0;
    bool over = p->over;
    p->len = 0;
    p->over = false;
    if (p->state == CNP_HEADER) {
        if (!over && Blank(p->line))
            return true;
        p->state = !over && CamNavHeader(p->line) ? CNP_ROWS : CNP_REFUSED;
        return p->state == CNP_ROWS;
    }
    char out[300];
    int n = over ? 0 : CamNavRow(p->line, p->kinds, out, sizeof(out));
    if (!n)
        return true;
    if (!emit(ctx, out, n))
        return false;
    p->cams++;
    return true;
}

bool CamNavFeed(CamNavParse* p, const char* data, int n, CamNavEmit emit, void* ctx)
{
    if (p->state == CNP_REFUSED)
        return false;
    for (int i = 0; i < n; i++) {
        char c = data[i];
        if (c == '\n' || c == '\r') {
            if (!Line(p, emit, ctx))
                return false;
        } else if (p->len < (int)sizeof(p->line) - 1) {
            p->line[p->len++] = c;
        } else {
            p->over = true;
        }
    }
    return true;
}

bool CamNavEnd(CamNavParse* p, CamNavEmit emit, void* ctx)
{
    if (p->state != CNP_REFUSED && (p->len || p->over) && !Line(p, emit, ctx))
        return false;
    return p->state == CNP_ROWS;
}

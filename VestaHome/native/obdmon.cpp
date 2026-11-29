// obdmon.cpp - listening to one CAN ID through the ELM327 (obdmon.h)
#include "obdmon.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>

const int* ObdMonIds()
{
    static const int ids[kObdMonIds] = { 0x0C6, 0x186, 0x217, 0x350, 0x4AC, 0x4F8, 0x5D7, 0x5DA, 0x653, 0x6FB };
    return ids;
}

static int HexVal(int c)   // (a wide character too: none past 'f' is a digit)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return -1;
}

// A word of the line ended (len digits): the first one's length kept; any later one must be a byte (2 digits)
static bool WordEnd(int len, int* firstWord)
{
    if (!*firstWord)
        *firstWord = len;
    else if (len && len != 2)
        return false;
    return true;
}

// The line's hex digits (spaces skipped) and its first word's length; false: not all hex, or a word after the first
// not of two digits (a byte)
static bool HexDigits(const char* p, char* hex, int cap, int* n, int* firstWord)
{
    *n = 0;
    *firstWord = 0;
    int word = 0;
    for (; *p; p++) {
        if (*p == ' ') {
            if (!WordEnd(word, firstWord))
                return false;
            word = 0;
        } else if (HexVal(*p) < 0 || *n == cap) {
            return false;
        } else {
            hex[(*n)++] = *p;
            word++;
        }
    }
    return WordEnd(word, firstWord);
}

// Two digits at least; the first word: all of them (no spaces), a byte, or the ID
static bool FrameWords(int n, int firstWord)
{
    return n >= 2 && (firstWord == n || firstWord == 2 || firstWord == 3);
}

// A frame from its hex digits: a first word of odd length (3, or all the digits without spaces) starts with the ID
static int FrameOf(const char* hex, int n, int firstWord, ObdFrame* f)
{
    if (!FrameWords(n, firstWord))
        return OML_OTHER;
    int at = firstWord % 2 ? 3 : 0;
    f->id = at ? HexVal(hex[0]) << 8 | HexVal(hex[1]) << 4 | HexVal(hex[2]) : -1;
    int bytes = n - at;
    if (bytes % 2 || bytes / 2 > 8 || f->id > 0x7FF)
        return OML_OTHER;
    for (f->n = 0; at < n; at += 2)
        f->b[f->n++] = (unsigned char)(HexVal(hex[at]) << 4 | HexVal(hex[at + 1]));
    return OML_FRAME;
}

int ObdMonLine(const char* line, ObdFrame* f)
{
    while (*line == ' ' || *line == '>')
        line++;
    if (!*line)
        return OML_NONE;
    if (strstr(line, "BUFFER FULL"))
        return OML_FULL;
    if (strstr(line, "STOPPED"))
        return OML_STOPPED;
    char hex[24];
    int n, first;
    if (!HexDigits(line, hex, 24, &n, &first))
        return OML_OTHER;
    return FrameOf(hex, n, first, f);
}

void ObdFrameText(const ObdFrame* f, int id, char* out, int cap)
{
    char s[3 + 8 * 3 + 1];   // (the ID: 3 digits at most - 7FF, or the filter's)
    int k = sprintf(s, "%03X", f->id >= 0 ? f->id : id);
    for (int i = 0; i < f->n; i++)
        k += sprintf(s + k, " %02X", f->b[i]);
    strncpy(out, s, cap - 1);
    out[cap - 1] = 0;
}

void ObdMonCmd(char* out, int cap, int id)
{
    _snprintf(out, cap, "ATCRA %03X", id);
    out[cap - 1] = 0;
}

static const wchar_t* HexPrefixSkipped(const wchar_t* s)   // " 0x5D7" -> "5D7"
{
    while (*s == L' ')
        s++;
    bool x = s[0] == L'0' && (s[1] == L'x' || s[1] == L'X');
    return x ? s + 2 : s;
}

bool ObdMonHex(const wchar_t* s, int* id)
{
    s = HexPrefixSkipped(s);
    int v = 0, n = 0;
    for (; HexVal(*s) >= 0 && n < 4; s++, n++)
        v = v << 4 | HexVal(*s);
    while (*s == L' ')
        s++;
    if (!n || n == 4 || *s || v > 0x7FF)
        return false;
    *id = v;
    return true;
}

bool ObdLinePut(ObdLines* l, char c)
{
    if (l->done) {
        l->n = 0;
        l->done = l->over = false;
    }
    if (c == '\r' || c == '\n' || c == '>') {
        l->s[l->n] = 0;
        l->done = l->n > 0;
        return l->done;
    }
    if (l->n < (int)sizeof(l->s) - 1)
        l->s[l->n++] = c;
    else
        l->over = true;
    return false;
}

void ObdMonInit(ObdMon* m, int id)
{
    memset(m, 0, sizeof(*m));
    m->id = id;
}

static void RecPut(ObdMon* m, DWORD ms, const char* text)
{
    char s[128];   // (ms: 10 digits at most, the text: "# " and a line of 80 at most)
    int k = sprintf(s, "%lu %s\r\n", ms, text);
    if (m->recN + k > kObdMonRec) {
        m->lost++;
        return;
    }
    memcpy(m->rec + m->recN, s, k);
    m->recN += k;
}

// One whole line: a frame counted and recorded, the ends of ATMA logged and recorded as "# ..." lines
static int LineDone(ObdMon* m, DWORD ms)
{
    ObdFrame f;
    int kind = m->line.over ? OML_OTHER : ObdMonLine(m->line.s, &f);
    if (kind == OML_FRAME) {
        ObdFrameText(&f, m->id, m->last, sizeof(m->last));
        RecPut(m, ms, m->last);
        m->frames++;
        return OMF_NEW;
    }
    if (kind == OML_NONE || (kind == OML_OTHER && ++m->others > 5))   // (junk: the first few to the log)
        return 0;
    m->fulls += kind != OML_OTHER;
    char t[96];
    sprintf(t, "# %.80s", m->line.s);
    RecPut(m, ms, t);
    sprintf(m->say, "ATMA: %.80s", m->line.s);
    return OMF_SAY;
}

int ObdMonFeed(ObdMon* m, const char* b, int n, DWORD ms)
{
    int r = 0;
    for (int i = 0; i < n; i++) {
        if (ObdLinePut(&m->line, b[i]))
            r |= LineDone(m, ms);
        if (b[i] == '>')
            r |= OMF_RESTART;
    }
    return r;
}

void ObdMonName(wchar_t* out, int cap, int id, const SYSTEMTIME* t)
{
    _snwprintf(out, cap, L"obd_%03X_%02d%02d%02d_%02d%02d%02d.txt", id, t->wYear % 100, t->wMonth, t->wDay, t->wHour,
               t->wMinute, t->wSecond);
    out[cap - 1] = 0;
}

void ObdMonMarkPath(wchar_t* out, int cap, const wchar_t* rec)
{
    int n = (int)wcslen(rec);
    if (n >= 4 && !_wcsicmp(rec + n - 4, L".txt"))
        n -= 4;
    _snwprintf(out, cap, L"%.*s_marks.txt", n, rec);
    out[cap - 1] = 0;
}

static const char* const kMarkKey[OMK_COUNT] = { "door", "wheel", "belt", "light", "handbrake", "drive" };

const wchar_t* ObdMonMarkName(int kind)
{
    static const wchar_t* const names[OMK_COUNT] = { L"Дверь", L"Руль", L"Ремень", L"Свет", L"Ручник", L"Еду" };
    return names[kind];
}

void ObdMonMarkLine(char* out, int cap, DWORD ms, int kind)
{
    _snprintf(out, cap, "%lu %s\r\n", ms, kMarkKey[kind]);
    out[cap - 1] = 0;
}

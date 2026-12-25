// bundle.h - the set of programs installed from the SD card at the boot (the user 2026-12-04: one PC program writes
// the set on the card, the unit installs it at the next boot), kept apart to be tested on the PC (test_bundle.bat).
//
// \SDMemory\VestaBundle\bundle.txt, UTF-8, a line each (# - a note):
//   version=1.0.261204                       the set's version (result.txt keeps it: installed once)
//   part=osmapsce                            the files after it are one part: all in place or none
//   file=<crc32, 8 hex> <size> <where>       <where> as on the unit without the first '\': SDMMC\OSMapsCE\OSMapsCE.exe;
//                                            the file itself on the card: VestaBundle\<where>
//   app=<name> | <path>                      a shortcut for VestaHome's "Программы" (added when the program is there)
//   set=screen.skin=<theme> | set=screen.accent=<paint code>
//                                            VestaHome's theme and accent chosen in the PC program (the user
//                                            2026-12-05), into its VestaHome.ini; these two keys only
// Only the set's own folders are written (BundlePathOk): a card cannot put a file anywhere else on the unit.
#pragma once
#include <stdio.h>
#include <string.h>

enum { MAX_BUNDLE_LINE = 300, kBundlePartMax = 30 };
enum { BL_SKIP, BL_VERSION, BL_PART, BL_FILE, BL_APP, BL_SET, BL_BAD };

struct BundleLine {
    unsigned long crc, size;   // BL_FILE
    char text[MAX_BUNDLE_LINE];   // the version, the part's id, the file's place, the shortcut
};

// Where a set may write (the user 2026-12-04: VestaHome's content, OSMapsCE, VestaFiles; VestaHome itself is the
// installer's own job); CityChase (the user 2026-12-19: the game in the set); DoomCE and YaMapsCE (the user
// 2026-12-21: «в VHS добавь игры и эмулятор, а так же YaMapsCE»; RetroCE and BoomboxCE - add-ons, in VHContent).
static const char* const kBundleRoots[] = { "ResidentFlash\\VHContent\\", "SDMMC\\OSMapsCE\\", "SDMMC\\VestaFiles\\",
                                            "SDMMC\\CityChase\\", "SDMMC\\DoomCE\\", "SDMMC\\YaMapsCE\\",
                                            "SDMemory\\ROMs\\",   // RetroCE's free test games: where to put one's own
                                            NULL };

inline bool BundleNameOk(const char* s, int n)   // one name of a path: not empty, not "." or ".."
{
    return n > 0 && !(n == 1 && s[0] == '.') && !(n == 2 && s[0] == '.' && s[1] == '.');
}

inline int BundleRoot(const char* rel)   // the length of the set's folder rel starts with; 0 - none
{
    for (const char* const* r = kBundleRoots; *r; r++)
        if (!_strnicmp(rel, *r, strlen(*r)))
            return (int)strlen(*r);
    return 0;
}

inline bool BundlePathOk(const char* rel)
{
    int root = BundleRoot(rel);
    if (!root || strchr(rel, ':'))
        return false;
    const char* s = rel + root;
    for (;;) {
        const char* e = strchr(s, '\\');
        int n = e ? (int)(e - s) : (int)strlen(s);
        if (!BundleNameOk(s, n))
            return false;
        if (!e)
            return true;
        s = e + 1;
    }
}

// zlib's crc32(crc, buf, len): 0 to start, the result of the last piece to go on.
inline unsigned long BundleCrc(unsigned long c, const unsigned char* p, unsigned long n)
{
    c = ~c & 0xFFFFFFFFUL;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++)
            c = (c >> 1) ^ (0xEDB88320UL & (0 - (c & 1)));
    }
    return ~c & 0xFFFFFFFFUL;
}

inline bool BundleSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

// A shortcut's path: its second field ("Name | path | class | ..."), spaces round it off; false - none or no room.
inline bool AppLinePath(const char* app, char* out, int cap)
{
    const char* s = strchr(app, '|');
    if (!s)
        return false;
    s++;
    const char* e = strchr(s, '|');
    if (!e)
        e = s + strlen(s);
    while (s < e && BundleSpace(*s)) s++;
    while (e > s && BundleSpace(e[-1])) e--;
    if (e == s || e - s >= cap)
        return false;
    memcpy(out, s, e - s);
    out[e - s] = 0;
    return true;
}

// The next line of p..end (no "\r\n"): its start, its length in *len; NULL past the end.
inline const char* BundleNextLine(const char** p, const char* end, int* len)
{
    if (*p >= end)
        return NULL;
    const char* s = *p;
    const char* e = s;
    while (e < end && *e != '\n') e++;
    *p = e < end ? e + 1 : end;
    *len = (int)(e - s);
    return s;
}

inline bool BundleHex8(const char* s, unsigned long* v)
{
    *v = 0;
    for (int i = 0; i < 8; i++) {
        char c = s[i];
        int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0)
            return false;
        *v = (*v << 4) | (unsigned long)d;
    }
    return true;
}

// "<size> <where>": the size (up to 4 GB - 1), *rest - the place after the space; false - not that.
inline bool BundleSize(const char* s, unsigned long* size, const char** rest)
{
    unsigned __int64 v = 0;
    int digits = 0;
    for (; *s >= '0' && *s <= '9' && digits <= 10; s++, digits++)
        v = v * 10 + (unsigned)(*s - '0');
    *size = (unsigned long)v;
    *rest = s + 1;
    return digits && v <= 0xFFFFFFFFUL && *s == ' ' && s[1];
}

inline int BundleFile(const char* v, BundleLine* out)   // "<crc> <size> <where>"
{
    const char* where;
    if (!BundleHex8(v, &out->crc) || v[8] != ' ' || !BundleSize(v + 9, &out->size, &where))
        return BL_BAD;
    strcpy(out->text, where);
    for (char* c = out->text; *c; c++)
        if (*c == '/')
            *c = '\\';
    return BundlePathOk(out->text) ? BL_FILE : BL_BAD;
}

inline bool BundleIdChar(char c)   // a part's id: a-z, 0-9, '-', '_'
{
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
}

inline int BundlePart(const char* v, BundleLine* out)
{
    int n = 0;
    while (BundleIdChar(v[n]))
        n++;
    if (v[n] || !n || n > kBundlePartMax)
        return BL_BAD;
    strcpy(out->text, v);
    return BL_PART;
}

inline int BundleApp(const char* v, BundleLine* out)
{
    char path[MAX_BUNDLE_LINE];
    const char* bar = strchr(v, '|');
    const char* s = v;
    while (s < bar && BundleSpace(*s)) s++;
    if (!bar || s == bar || !AppLinePath(v, path, sizeof(path)))
        return BL_BAD;
    strcpy(out->text, v);
    return BL_APP;
}

inline int BundleVersion(const char* v, BundleLine* out)
{
    strcpy(out->text, v);
    return v[0] ? BL_VERSION : BL_BAD;
}

inline bool BundleSkinName(const char* s)   // a theme: "" (the standard) or one plain folder name, up to 63
{
    int n = (int)strlen(s);
    return !n || (n < 64 && BundleNameOk(s, n) && !strpbrk(s, "\\/:"));
}

inline bool BundleDigits(const char* s)   // a paint code: 1 to 4 digits
{
    int n = (int)strlen(s);
    return n >= 1 && n <= 4 && (int)strspn(s, "0123456789") == n;
}

inline int BundleSet(const char* v, BundleLine* out)
{
    bool ok = !strncmp(v, "screen.skin=", 12) ? BundleSkinName(v + 12)
                                              : !strncmp(v, "screen.accent=", 14) && BundleDigits(v + 14);
    if (!ok)
        return BL_BAD;
    strcpy(out->text, v);
    return BL_SET;
}

inline int BundleKey(const char* t, BundleLine* out)   // "key=value" to its kind
{
    static const struct { const char* key; int (*value)(const char*, BundleLine*); } k[] = {
        { "version=", BundleVersion }, { "part=", BundlePart }, { "file=", BundleFile }, { "app=", BundleApp },
        { "set=", BundleSet }, { NULL, NULL } };
    for (int i = 0; k[i].key; i++)
        if (!strncmp(t, k[i].key, strlen(k[i].key)))
            return k[i].value(t + strlen(k[i].key), out);
    return BL_BAD;
}

// One line (n bytes, "\r" and spaces at its end are dropped).
inline int BundleParse(const char* line, int n, BundleLine* out)
{
    char t[MAX_BUNDLE_LINE];
    while (n > 0 && BundleSpace(line[n - 1])) n--;
    int i = 0;
    while (i < n && BundleSpace(line[i])) i++;
    if (i == n || line[i] == '#')
        return BL_SKIP;
    if (n >= MAX_BUNDLE_LINE)
        return BL_BAD;
    memcpy(t, line, n);
    t[n] = 0;
    return BundleKey(t, out);
}

// One line of apps.txt is a shortcut to this path (any case); notes ('#', ';') are not.
inline bool AppsLineIs(const char* s, int len, const char* path)
{
    char line[MAX_BUNDLE_LINE], have[MAX_BUNDLE_LINE];
    while (len > 0 && BundleSpace(*s)) { s++; len--; }
    if (!len || *s == '#' || *s == ';' || len >= MAX_BUNDLE_LINE)
        return false;
    memcpy(line, s, len);
    line[len] = 0;
    return AppLinePath(line, have, sizeof(have)) && !_stricmp(have, path);
}

// apps.txt (UTF-8, maybe a BOM) has a shortcut to this path already.
inline bool AppsHasPath(const char* apps, int n, const char* path)
{
    const char* p = apps;
    const char* end = apps + n;
    if (n >= 3 && !memcmp(apps, "\xEF\xBB\xBF", 3))
        p += 3;
    int len;
    const char* s;
    while ((s = BundleNextLine(&p, end, &len)) != NULL)
        if (AppsLineIs(s, len, path))
            return true;
    return false;
}

// The build time in a program's header (PE TimeDateStamp; b, n: the file's start); 0 - not a program.
inline unsigned long PeStamp(const unsigned char* b, unsigned n)
{
    if (n < 64 || b[0] != 'M' || b[1] != 'Z')
        return 0;
    unsigned o = b[60] | b[61] << 8 | b[62] << 16 | (unsigned)b[63] << 24;
    if (o > n || n - o < 12 || memcmp(b + o, "PE\0\0", 4))
        return 0;
    return b[o + 8] | b[o + 9] << 8 | b[o + 10] << 16 | (unsigned long)b[o + 11] << 24;
}

// Old programs are never put over newer ones (the user 2026-12-25); one of them not known - not newer.
inline bool PeNewer(unsigned long here, unsigned long card)
{
    return here && card && here > card;
}

// result.txt: a line a part. BR_KEEP: a newer one on the unit, left as it is - "ok" there (nothing more to install).
enum { BR_OK, BR_FAIL, BR_SKIP, BR_KEEP };

inline void BundleResultLine(char* out, int cap, const char* part, int st, const char* why)
{
    _snprintf(out, cap - 1, "part=%s %s%s%s\r\n", part, st == BR_OK || st == BR_KEEP ? "ok" : st == BR_FAIL ? "fail" : "skip",
              why[0] && st != BR_KEEP ? " " : "", st == BR_KEEP ? "" : why);
    out[cap - 1] = 0;
}

inline bool BundlePut(char* out, int cap, int* len, const char* s, int n)   // n bytes more, room for the 0 kept
{
    if (*len + n >= cap)
        return false;
    memcpy(out + *len, s, n);
    *len += n;
    out[*len] = 0;
    return true;
}

inline int BundleBody(const char* s, int l)   // a line's length without its "\r"
{
    return l && s[l - 1] == '\r' ? l - 1 : l;
}

// One line of the ini (raw bytes with its line end; body without it) out: set in its place when key.
inline bool BundleIniLine(char* out, int cap, int* len, const char* s, int raw, int body, const char* set, bool key)
{
    if (!key)
        return BundlePut(out, cap, len, s, raw);
    return BundlePut(out, cap, len, set, (int)strlen(set)) && BundlePut(out, cap, len, s + body, raw - body);
}

inline bool BundleIniAdd(char* out, int cap, int* len, const char* set)   // set as the last line
{
    bool ended = !*len || out[*len - 1] == '\n';
    return (ended || BundlePut(out, cap, len, "\r\n", 2)) && BundlePut(out, cap, len, set, (int)strlen(set))
           && BundlePut(out, cap, len, "\r\n", 2);
}

// VestaHome.ini (ini, n bytes) with set ("key=value") in: the key's first line replaced (its line end kept), its other
// lines dropped, or set added at the end. out: the new text, 0-terminated; its length, -1 - no room (out not whole).
inline int BundleIniPut(const char* ini, int n, const char* set, char* out, int cap)
{
    int k = (int)(strchr(set, '=') - set) + 1, len = 0, l;
    bool done = false, ok = true;
    const char* p = ini;
    const char* s;
    while (ok && (s = BundleNextLine(&p, ini + n, &l)) != NULL) {
        int body = BundleBody(s, l);
        bool key = body >= k && !strncmp(s, set, k);
        if (key && done)
            continue;
        ok = BundleIniLine(out, cap, &len, s, (int)(p - s), body, set, key);
        done |= key;
    }
    if (ok && !done)
        ok = BundleIniAdd(out, cap, &len, set);
    return ok ? len : -1;
}

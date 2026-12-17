// netlogo.cpp - the internet radio station's logo: its file, its requests, its picture. See netlogo.h.
#include "netlogo.h"
#include <stdio.h>
#include <string.h>
#include "vjson.h"
#include "radiodb.h"

void NlKey(const NcStation& s, char* key)
{
    const char* id = s.uuid[0] ? s.uuid : s.url;
    DWORD h = 2166136261u;   // FNV-1a
    for (const char* p = id; *p; p++)
        h = (h ^ (unsigned char)*p) * 16777619u;
    if (id[0])
        _snprintf(key, kNlKey, "%08X", (unsigned)h);
    else
        key[0] = 0;
}

void NlPath(const NcStation& s, int step, char* out, int cap)
{
    char u8[400], enc[1200];
    out[0] = 0;
    if (step == 0)
        strcpy(u8, s.uuid);
    else if (step == 1)
        strcpy(u8, s.url);
    else if (step != 2 || !WideCharToMultiByte(CP_UTF8, 0, s.name, -1, u8, sizeof(u8), NULL, NULL))
        return;
    if (!u8[0])
        return;
    UrlEncode(u8, enc, sizeof(enc));
    static const char* const kWhat[kNlSteps] = { "byuuid/", "byurl?url=", "bynameexact/" };
    int n = _snprintf(out, cap, "/json/stations/%s%s", kWhat[step], enc);
    if (n < 0 || n >= cap)
        out[0] = 0;   // (cut: no request)
}

bool NlFavicon(const char* json, char* host, int hostCap, char* path, int pathCap, bool* tls)
{
    for (const char* it = JFirst(json); it; it = JNext(it)) {
        char url[400];
        JStr(JKey(it, "favicon"), url, sizeof(url));
        if (RdbSplitUrl(url, host, hostCap, path, pathCap, tls))
            return true;
    }
    return false;
}

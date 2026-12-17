// obdtake.cpp - the poll's answers into ObdInfo (obdtake.h)
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "obdinfo.h"
#include "obdtake.h"

// the engine (2026-10-22: the car widget's lines): the PIDs most cars answer; one a car does not - "NO DATA", -1
const char* const kObdPoll[kObdPolls] = { "010C", "010D", "0105", "ATRV", "0104", "0111", "010F", "0146", "012F",
                                          "0110", "0101" };

int ObdPidBytes(const char* r, const char* want, int* v, int maxN)
{
    char s[128];
    int n = 0;
    for (int i = 0; r[i] && n < 127; i++)
        if (r[i] != ' ')
            s[n++] = r[i];
    s[n] = 0;
    const char* p = strstr(s, want);
    if (!p)
        return 0;
    p += strlen(want);
    int k = 0;
    while (k < maxN && p[0] && p[1]) {
        int x = 0;
        if (sscanf(p, "%2x", &x) != 1)
            break;
        v[k++] = x;
        p += 2;
    }
    return k;
}

// How a value is made of its bytes A, B
enum { TK_A, TK_A40, TK_PCT, TK_AB, TK_RPM };
struct Take {
    const char*   cmd;
    int           kind;
    int           none;   // no answer
    int ObdInfo::*field;
};
static const Take kTake[] = {
    { "010C", TK_RPM, -1, &ObdInfo::rpm },        { "010D", TK_A, -1, &ObdInfo::speed },
    { "0105", TK_A40, -1, &ObdInfo::coolant },    { "0104", TK_PCT, -1, &ObdInfo::load },
    { "0111", TK_PCT, -1, &ObdInfo::throttle },   { "010F", TK_A40, -1000, &ObdInfo::intake },
    { "0146", TK_A40, -1000, &ObdInfo::ambient }, { "012F", TK_PCT, -1, &ObdInfo::fuel },
    { "0110", TK_AB, -1, &ObdInfo::maf100 } };

static int Value(int kind, const int* v)
{
    switch (kind) {
    case TK_A40: return v[0] - 40;
    case TK_PCT: return v[0] * 100 / 255;
    case TK_AB:  return v[0] * 256 + v[1];
    case TK_RPM: return (v[0] * 256 + v[1]) / 4;
    default:     return v[0];
    }
}

static void TakeValue(ObdInfo* o, const Take& t, const char* r)
{
    char want[5] = { '4', '1', t.cmd[2], t.cmd[3], 0 };
    int v[2] = { 0, 0 }, n = t.kind == TK_AB || t.kind == TK_RPM ? 2 : 1;
    o->*t.field = ObdPidBytes(r, want, v, n) == n ? Value(t.kind, v) : t.none;
}

bool ObdTake(ObdInfo* o, const char* cmd, const char* r)
{
    if (!strcmp(cmd, "ATRV")) {   // the adapter's supply voltage, its text
        _snwprintf(o->volt, 12, L"%.10S", r[0] && r[0] != '?' ? r : "");
        o->volt[11] = 0;
        return true;
    }
    if (!strcmp(cmd, "0101")) {   // A: bit 7 the lamp, 0..6 the codes stored
        int v[1] = { 0 };
        bool got = ObdPidBytes(r, "4101", v, 1) == 1;
        o->mil = got ? v[0] >> 7 : -1;
        o->dtcs = got ? v[0] & 0x7F : -1;
        return true;
    }
    for (int i = 0; i < (int)(sizeof(kTake) / sizeof(kTake[0])); i++)
        if (!strcmp(cmd, kTake[i].cmd)) {
            TakeValue(o, kTake[i], r);
            return true;
        }
    return false;
}

bool ObdQuiet(int* run, const char* r)
{
    *run = r[0] ? 0 : *run + 1;
    return *run >= kObdQuietMax;
}

bool ObdSpoke(const char* cmd, const char* r)
{
    if (strncmp(cmd, "01", 2) || strlen(cmd) != 4)
        return false;
    char want[5] = { '4', '1', cmd[2], cmd[3], 0 };
    int v[1];
    return ObdPidBytes(r, want, v, 1) == 1;
}

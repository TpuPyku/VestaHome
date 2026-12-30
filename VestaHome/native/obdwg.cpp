// obdwg.cpp - see obdwg.h.
#include "obdwg.h"
#include "obdinfo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

// ---- the looks (VestaTrip's sensorwg.cpp: kRpm, kSpeed, kPct, kTemp, kVolt, kChart; the coolant 40-130 - the user)
#define GAUGE(lo, hi) PW_GAUGE, { lo, hi, 0, 0, true, true, false, false }, 0
#define WARN(lo, hi, w) PW_GAUGE, { lo, hi, w, 0, true, true, true, false }, 0
#define NONE { 0 }   // (no scale: a chart's own, the 1x1's none)
static const ObdLook kLook[OV_COUNT] = {
    { L"rpm", L"Обороты", L"Обороты", L"об/мин", WARN(0, 7000, 6000) },
    { L"speed", L"Скорость", L"Скорость", L"км/ч", GAUGE(0, 200) },
    { L"cool", L"Температура ОЖ", L"ОЖ", L"°C", WARN(40, 130, 105) },
    { L"load", L"Нагрузка двигателя", L"Нагрузка", L"%", GAUGE(0, 100) },
    { L"throttle", L"Дроссель", L"Дроссель", L"%", GAUGE(0, 100) },
    { L"intake", L"Воздух на впуске", L"Впуск", L"°C", GAUGE(-40, 130) },
    { L"ambient", L"Воздух снаружи", L"Снаружи", L"°C", GAUGE(-40, 130) },
    { L"fuel", L"Топливо в баке", L"Бак", L"%", GAUGE(0, 100) },
    { L"maf", L"Расход воздуха", L"Воздух", L"г/с", PW_CHART, NONE, 600 },
    { L"volt", L"Напряжение", L"Бортсеть", L"В", PW_GAUGE, { 10, 16, 15, 11.8f, true, true, true, true }, 0 },
    { L"mil", L"Check Engine", L"Ошибки", L"", PW_TEXT, NONE, 0 } };
#undef GAUGE
#undef WARN
#undef NONE

const ObdLook& ObdLookOf(int v)
{
    return kLook[v];
}

// ---- the widgets: each value's 1x1, then its 2x2

int ObdWgCount()
{
    int n = 0;
    for (int v = 0; v < OV_COUNT; v++)
        n += kLook[v].kind == PW_TEXT ? 1 : 2;
    return n;
}

void ObdWgOf(int k, int* v, PwKind* kind)
{
    for (*v = 0; *v < OV_COUNT; (*v)++) {
        bool two = kLook[*v].kind != PW_TEXT;
        if (k == 0 || (two && k == 1)) {
            *kind = k ? kLook[*v].kind : PW_TEXT;
            return;
        }
        k -= two ? 2 : 1;
    }
}

void ObdWgKey(int k, wchar_t* out, int cap)
{
    int v;
    PwKind kind;
    ObdWgOf(k, &v, &kind);
    _snwprintf(out, cap, L"obd.%c.%s", kind == PW_GAUGE ? L'g' : kind == PW_CHART ? L'c' : L's', kLook[v].id);
    out[cap - 1] = 0;
}

// ---- the values

static void Say(wchar_t* text, int cap, const wchar_t* fmt, int n = 0)   // fmt with n, cut to its room
{
    _snwprintf(text, cap, fmt, n);
    text[cap - 1] = 0;
}

static bool Volt(const wchar_t* s, float* out)   // ATRV's "14.2V" (or without the V); false: not a number
{
    wchar_t* end;
    double d = wcstod(s, &end);
    if (end == s || (*end && ((*end != L'V' && *end != L'v') || end[1])))
        return false;
    *out = (float)d;
    return true;
}

static int Int(const ObdInfo& o, int v)   // the whole ones; none: NoneOf
{
    static const int ObdInfo::* const kField[] = { &ObdInfo::rpm, &ObdInfo::speed, &ObdInfo::coolant, &ObdInfo::load,
                                                   &ObdInfo::throttle, &ObdInfo::intake, &ObdInfo::ambient,
                                                   &ObdInfo::fuel };
    return o.*kField[v];
}

static int NoneOf(int v)   // no answer: -1, the air's temperatures -1000 (a degree of frost is a value)
{
    return v == OV_INTAKE || v == OV_AMBIENT ? -1000 : -1;
}

static bool Number(const ObdInfo& o, int v, wchar_t* text, int cap, float* num)
{
    if (v == OV_VOLT) {
        if (!Volt(o.volt, num))
            return false;
        PwNumText(*num, text, cap);
        return true;
    }
    int n = v == OV_MAF ? o.maf100 : Int(o, v);
    if (n == NoneOf(v))
        return false;
    if (v == OV_MAF) {   // g/s x 100: one decimal, rounded in whole numbers
        *num = n / 100.0f;
        PwNumText((n + 5) / 10 / 10.0f, text, cap);
    } else {
        *num = (float)n;
        Say(text, cap, L"%d", n);
    }
    return true;
}

static void Mil(const ObdInfo& o, wchar_t* text, int cap, bool* alarm)   // the lamp: the codes kept, "нет", "горит"
{
    *alarm = o.mil == 1;
    if (o.mil < 0)
        Say(text, cap, L"—");
    else if (o.dtcs > 0)
        Say(text, cap, L"%d", o.dtcs);
    else
        Say(text, cap, o.mil ? L"горит" : L"нет");
}

bool ObdValue(const ObdInfo& o, int v, wchar_t* text, int cap, float* num, bool* alarm)
{
    *alarm = false;
    if (v == OV_MIL) {
        Mil(o, text, cap, alarm);
        return false;
    }
    if (Number(o, v, text, cap, num))
        return true;
    Say(text, cap, L"—");
    return false;
}

// ---- the chart's history

void ObdHistTick(ObdHist* h, int span, bool have, float v)
{
    int every = span < 120 ? 1 : span / 60;
    if (++h->sec < every)
        return;
    h->sec = 0;
    if (!have)
        return;
    if (h->n == kPwPoints) {
        memmove(h->pts, h->pts + 1, (kPwPoints - 1) * sizeof(float));
        h->n--;
    }
    h->pts[h->n++] = v;
}

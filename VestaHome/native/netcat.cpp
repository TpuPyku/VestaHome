// netcat.cpp - the internet radio's stations: lines and the radio-browser.info catalogue. See netcat.h.
#include "netcat.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vjson.h"

static void Utf8ToWide(const char* s, wchar_t* out, int cap)   // cut to its room (cap - 1 characters)
{
    wchar_t w[512];
    if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, w, 512))
        w[0] = 0;
    wcsncpy(out, w, cap - 1);
    out[cap - 1] = 0;
}

static void TrimW(wchar_t* s)
{
    int n = (int)wcslen(s), a = 0;
    while (n > 0 && (s[n - 1] == L' ' || s[n - 1] == L'\t'))
        s[--n] = 0;
    while (s[a] == L' ' || s[a] == L'\t')
        a++;
    memmove(s, s + a, (n - a + 1) * sizeof(wchar_t));
}

static bool IsHttp(const char* url)
{
    return !_strnicmp(url, "http://", 7) || !_strnicmp(url, "https://", 8);
}

// The field [from, to) of a line (no further than its end), into out.
static void Part(const char* from, const char* to, char* out, int cap)
{
    int n = (int)(to - from);
    if (n > cap - 1)
        n = cap - 1;
    memcpy(out, from, n);
    out[n] = 0;
    while (n > 0 && (out[n - 1] == '\r' || out[n - 1] == '\n' || out[n - 1] == ' ' || out[n - 1] == '\t'))
        out[--n] = 0;
}

bool NcParseLine(const char* line, NcStation* out)
{
    memset(out, 0, sizeof(*out));
    if (line[0] == '#')
        return false;
    const char* f[4];
    int n = 0;
    f[n++] = line;
    for (const char* p = line; *p && n < 4; p++)
        if (*p == '|')
            f[n++] = p + 1;
    if (n < 2)
        return false;
    const char* end = line + strlen(line);
    char name[200], sub[200];
    Part(f[0], f[1] - 1, name, sizeof(name));
    Part(f[1], n > 2 ? f[2] - 1 : end, out->url, sizeof(out->url));
    if (n > 2)
        Part(f[2], n > 3 ? f[3] - 1 : end, out->uuid, sizeof(out->uuid));
    Part(n > 3 ? f[3] : end, end, sub, sizeof(sub));
    Utf8ToWide(name, out->name, 64);
    TrimW(out->name);
    Utf8ToWide(sub, out->sub, 64);
    return out->name[0] && IsHttp(out->url);
}

int NcFormatLine(const NcStation& s, char* out, int cap)
{
    char name[200], sub[200];
    WideCharToMultiByte(CP_UTF8, 0, s.name, -1, name, sizeof(name), NULL, NULL);
    WideCharToMultiByte(CP_UTF8, 0, s.sub, -1, sub, sizeof(sub), NULL, NULL);
    int n = _snprintf(out, cap, "%s|%s|%s|%s", name, s.url, s.uuid, sub);
    out[cap - 1] = 0;
    return n < 0 ? (int)strlen(out) : n;
}

int NcRecentPut(NcStation* list, int n, int cap, const NcStation& s)
{
    int at = 0;
    while (at < n && strcmp(list[at].url, s.url))
        at++;
    if (at == n && n < cap)
        n++;
    if (at == cap)
        at = cap - 1;
    memmove(&list[1], &list[0], at * sizeof(NcStation));
    list[0] = s;
    return n;
}

static bool Listed(const NcStation* list, int n, const char* url)
{
    for (int i = 0; i < n; i++)
        if (!strcmp(list[i].url, url))
            return true;
    return false;
}

int NcParseText(char* text, NcStation* list, int n, int cap)
{
    char* p = text;
    if (!strncmp(p, "\xEF\xBB\xBF", 3))
        p += 3;
    while (*p && n < cap) {
        char* end = strchr(p, '\n');
        if (end)
            *end = 0;
        if (NcParseLine(p, &list[n]) && !Listed(list, n, list[n].url))
            n++;
        p = end ? end + 1 : p + strlen(p);
    }
    return n;
}

unsigned __int64 NcStamp(unsigned __int64 stamp, bool there, DWORD size, FILETIME written)
{
    const unsigned __int64 kPrime = 1099511628211ull;   // (FNV-1a's, 64-bit: each part in turn)
    stamp = (stamp ^ (there ? 1 : 2)) * kPrime;
    if (there) {
        stamp = (stamp ^ size) * kPrime;
        stamp = (stamp ^ ((unsigned __int64)written.dwHighDateTime << 32 | written.dwLowDateTime)) * kPrime;
    }
    return stamp;
}

bool NcMineDue(DWORD now, DWORD last, bool opened)
{
    return opened || now - last >= (DWORD)kNcMineMs;
}

// ---- Russian names
struct NcWord { const char* key; const wchar_t* ru; };

// The genres: only these tags are shown (the user 2026-11-12: the catalogue's top tags are half places, words and
// names - "méxico", "radio", "música"); several tags of one genre - one row, the one with the most stations.
static const NcWord kTags[] = {
    { "pop", L"Поп" }, { "pop music", L"Поп" }, { "rock", L"Рок" }, { "news", L"Новости" },
    { "classic rock", L"Классический рок" }, { "pop rock", L"Поп-рок" }, { "alternative rock", L"Альтернативный рок" },
    { "classic hits", L"Золотые хиты" }, { "top hits", L"Хиты" }, { "top40", L"Топ-40" }, { "2000s", L"Хиты 2000-х" },
    { "hiphop", L"Хип-хоп" }, { "religious", L"Религия" }, { "gospel", L"Госпел" }, { "funk", L"Фанк" },
    { "salsa", L"Сальса" }, { "edm", L"EDM" }, { "electro", L"Электро" }, { "smooth jazz", L"Смус-джаз" },
    { "punk", L"Панк" }, { "r&b", L"R&B" }, { "soundtrack", L"Саундтреки" }, { "instrumental", L"Инструментальная" },
    { "acoustic", L"Акустика" }, { "opera", L"Опера" }, { "drum and bass", L"Драм-н-бэйс" },
    { "dance", L"Танцевальная" }, { "electronic", L"Электроника" }, { "classical", L"Классика" },
    { "jazz", L"Джаз" }, { "talk", L"Разговорное" }, { "oldies", L"Ретро" }, { "retro", L"Ретро" },
    { "80s", L"Хиты 80-х" }, { "90s", L"Хиты 90-х" }, { "70s", L"Хиты 70-х" }, { "hits", L"Хиты" },
    { "top 40", L"Топ-40" }, { "country", L"Кантри" }, { "chillout", L"Чилаут" }, { "ambient", L"Эмбиент" },
    { "hip-hop", L"Хип-хоп" }, { "hip hop", L"Хип-хоп" }, { "rap", L"Рэп" }, { "house", L"Хаус" },
    { "techno", L"Техно" }, { "trance", L"Транс" }, { "metal", L"Метал" }, { "blues", L"Блюз" },
    { "reggae", L"Регги" }, { "soul", L"Соул" }, { "christian", L"Христианское" }, { "religion", L"Религия" },
    { "sports", L"Спорт" }, { "kids", L"Детское" }, { "children", L"Детское" }, { "chanson", L"Шансон" },
    { "lounge", L"Лаунж" }, { "folk", L"Фолк" }, { "latin", L"Латино" }, { "disco", L"Диско" },
    { "easy listening", L"Лёгкая музыка" }, { "alternative", L"Альтернатива" }, { "indie", L"Инди" },
    { "rnb", L"R&B" }, { "world music", L"Музыка мира" }, { "relax", L"Релакс" }, { "comedy", L"Юмор" },
    { NULL, NULL }
};

static const NcWord kCountries[] = {
    { "RU", L"Россия" }, { "US", L"США" }, { "DE", L"Германия" }, { "FR", L"Франция" },
    { "GB", L"Великобритания" }, { "IT", L"Италия" }, { "ES", L"Испания" }, { "UA", L"Украина" },
    { "BY", L"Беларусь" }, { "KZ", L"Казахстан" }, { "PL", L"Польша" }, { "NL", L"Нидерланды" },
    { "CA", L"Канада" }, { "BR", L"Бразилия" }, { "MX", L"Мексика" }, { "AR", L"Аргентина" },
    { "CN", L"Китай" }, { "JP", L"Япония" }, { "IN", L"Индия" }, { "TR", L"Турция" }, { "GR", L"Греция" },
    { "AT", L"Австрия" }, { "CH", L"Швейцария" }, { "CZ", L"Чехия" }, { "RO", L"Румыния" },
    { "HU", L"Венгрия" }, { "AU", L"Австралия" }, { "SE", L"Швеция" }, { "NO", L"Норвегия" },
    { "FI", L"Финляндия" }, { "DK", L"Дания" }, { "BE", L"Бельгия" }, { "PT", L"Португалия" },
    { "IL", L"Израиль" }, { "LV", L"Латвия" }, { "LT", L"Литва" }, { "EE", L"Эстония" }, { "GE", L"Грузия" },
    { "AM", L"Армения" }, { "AZ", L"Азербайджан" }, { "UZ", L"Узбекистан" }, { "KG", L"Киргизия" },
    { "MD", L"Молдова" }, { "RS", L"Сербия" }, { "BG", L"Болгария" }, { "HR", L"Хорватия" },
    { "ID", L"Индонезия" }, { "KR", L"Южная Корея" }, { "CO", L"Колумбия" }, { "CL", L"Чили" },
    { "PE", L"Перу" }, { "TJ", L"Таджикистан" }, { "TM", L"Туркменистан" }, { NULL, NULL }
};

static bool InCis(const char* code)   // the CIS's members and Turkmenistan (its associate)
{
    static const char* const kCis[] = { "RU", "BY", "KZ", "UZ", "KG", "TJ", "TM", "AM", "AZ", "MD", NULL };
    for (int i = 0; kCis[i]; i++)
        if (!_stricmp(kCis[i], code))
            return true;
    return false;
}

static const NcWord kLangs[] = {
    { "russian", L"Русский" }, { "english", L"Английский" }, { "german", L"Немецкий" },
    { "spanish", L"Испанский" }, { "french", L"Французский" }, { "italian", L"Итальянский" },
    { "ukrainian", L"Украинский" }, { "polish", L"Польский" }, { "portuguese", L"Португальский" },
    { "chinese", L"Китайский" }, { "japanese", L"Японский" }, { "arabic", L"Арабский" },
    { "turkish", L"Турецкий" }, { "dutch", L"Нидерландский" }, { "greek", L"Греческий" },
    { "kazakh", L"Казахский" }, { "belarusian", L"Белорусский" }, { "hindi", L"Хинди" }, { NULL, NULL }
};

static const NcWord* Known(int kind, const char* key)   // its Russian name's entry, NULL: none
{
    const NcWord* t = kind == NC_COUNTRIES || kind == NC_CIS ? kCountries : kind == NC_LANGS ? kLangs : kTags;
    for (; t->key; t++)
        if (!_stricmp(t->key, key))
            return t;
    return NULL;
}

void NcName(int kind, const char* key, const char* name, wchar_t* out, int cap)
{
    const NcWord* t = Known(kind, key);
    if (t) {
        wcsncpy(out, t->ru, cap - 1);
        out[cap - 1] = 0;
        return;
    }
    Utf8ToWide(name ? name : key, out, cap);
    if (out[0] >= L'a' && out[0] <= L'z')
        out[0] = (wchar_t)(out[0] - L'a' + L'A');
}

// ---- the catalogue's answers
static bool Playable(const char* codec)
{
    return !_stricmp(codec, "MP3") || !_stricmp(codec, "AAC") || !_stricmp(codec, "AAC+") || !_stricmp(codec, "OGG");
}

static bool OneStation(const char* it, NcStation* s)
{
    char name[200], codec[16], code[8], country[64];
    memset(s, 0, sizeof(*s));
    JStr(JKey(it, "url_resolved"), s->url, sizeof(s->url));
    if (!s->url[0])
        JStr(JKey(it, "url"), s->url, sizeof(s->url));
    JStr(JKey(it, "codec"), codec, sizeof(codec));
    JStr(JKey(it, "name"), name, sizeof(name));
    if (!IsHttp(s->url) || !Playable(codec) || JNum(JKey(it, "hls"), 0) != 0)
        return false;
    Utf8ToWide(name, s->name, 64);
    TrimW(s->name);
    if (!s->name[0])
        return false;
    JStr(JKey(it, "stationuuid"), s->uuid, sizeof(s->uuid));
    JStr(JKey(it, "countrycode"), code, sizeof(code));
    JStr(JKey(it, "country"), country, sizeof(country));
    wchar_t where[48];
    NcName(NC_COUNTRIES, code, country, where, 48);
    int rate = (int)JNum(JKey(it, "bitrate"), 0);
    wchar_t c[16];
    int k = 0;
    for (; codec[k] && k < 15; k++)   // (ASCII: "aac+" -> "AAC+")
        c[k] = (wchar_t)(codec[k] >= 'a' && codec[k] <= 'z' ? codec[k] - 'a' + 'A' : codec[k]);
    c[k] = 0;
    wchar_t rt[16] = L"";
    if (rate > 0)
        _snwprintf(rt, 16, L" %d", rate);
    _snwprintf(s->sub, 64, L"%s%s%s%s", where, where[0] ? L" · " : L"", c, rt);
    s->sub[63] = 0;
    return true;
}

int NcStations(const char* json, NcStation* out, int cap)
{
    int n = 0;
    for (const char* it = JFirst(json); it && n < cap; it = JNext(it))
        if (OneStation(it, &out[n]))
            n++;
    return n;
}

// A genre row: a known genre not listed yet (the tags come the most stations first)
static bool NewGenre(const char* key, const NcCat* out, int n)
{
    const NcWord* t = Known(NC_TAGS, key);
    for (int i = 0; t && i < n; i++)
        if (!wcscmp(out[i].name, t->ru))
            return false;
    return t != NULL;
}

static bool Shown(int kind, const char* key, const NcCat* out, int n)   // a row of this list
{
    if (!key[0])
        return false;
    return kind == NC_CIS ? InCis(key) : kind == NC_TAGS ? NewGenre(key, out, n) : true;
}

int NcCats(const char* json, int kind, NcCat* out, int cap)
{
    int n = 0;
    for (const char* it = JFirst(json); it && n < cap; it = JNext(it)) {
        NcCat& c = out[n];
        char name[64];
        JStr(JKey(it, "name"), name, sizeof(name));
        if (kind == NC_COUNTRIES || kind == NC_CIS)
            JStr(JKey(it, "iso_3166_1"), c.key, sizeof(c.key));
        else
            strcpy(c.key, name);
        if (!Shown(kind, c.key, out, n))
            continue;
        NcName(kind, c.key, name, c.name, 48);
        c.count = (int)JNum(JKey(it, "stationcount"), 0);
        n++;
    }
    return n;
}

// ---- the requests' paths
void NcCatsPath(int kind, char* out, int cap)
{
    bool countries = kind == NC_COUNTRIES || kind == NC_CIS;
    const char* what = countries ? "countries" : kind == NC_LANGS ? "languages" : "tags";
    _snprintf(out, cap, "/json/%s?order=stationcount&reverse=true&hidebroken=true%s", what,
              countries ? "" : "&limit=100");
    out[cap - 1] = 0;
}

void NcStationsPath(int kind, const char* arg, int offset, bool byName, char* out, int cap)
{
    char enc[200] = "", what[260] = "";
    if (arg)
        UrlEncode(arg, enc, sizeof(enc));
    if (kind == NC_TAG)
        _snprintf(what, sizeof(what), "tag=%s&tagExact=true&", enc);
    else if (kind == NC_COUNTRY)
        _snprintf(what, sizeof(what), "countrycode=%s&", enc);
    else if (kind == NC_LANG)
        _snprintf(what, sizeof(what), "language=%s&languageExact=true&", enc);
    else if (kind == NC_SEARCH)
        _snprintf(what, sizeof(what), "name=%s&", enc);
    what[sizeof(what) - 1] = 0;
    _snprintf(out, cap, "/json/stations/search?%sorder=%s&reverse=%s&hidebroken=true&limit=%d&offset=%d", what,
              byName ? "name" : "clickcount", byName ? "false" : "true", kNcPage, offset);
    out[cap - 1] = 0;
}

void NcClickPath(const char* uuid, char* out, int cap)
{
    _snprintf(out, cap, "/json/url/%s", uuid);
    out[cap - 1] = 0;
}

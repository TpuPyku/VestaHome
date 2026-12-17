// test_netlogo.cpp - netlogo.cpp on the PC: the internet radio station's logo - its file's key, the catalogue's
// requests for it, the picture in the answer. Exit code: the failed checks.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "netlogo.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

static NcStation St(const wchar_t* name, const char* url, const char* uuid)
{
    NcStation s;
    memset(&s, 0, sizeof(s));
    wcscpy(s.name, name);
    strcpy(s.url, url);
    strcpy(s.uuid, uuid);
    return s;
}

static void TestKey()
{
    char a[kNlKey], b[kNlKey], c[kNlKey], d[kNlKey];
    NlKey(St(L"DFM", "https://dfm.ru/a", "f6144014-b087"), a);
    NlKey(St(L"DFM 2", "http://other/b", "f6144014-b087"), b);
    NlKey(St(L"DFM", "https://dfm.ru/a", ""), c);
    NlKey(St(L"DFM", "https://dfm.ru/b", ""), d);
    Check(strlen(a) == 8 && strspn(a, "0123456789ABCDEF") == 8, "8 hex digits");
    Check(!strcmp(a, b), "a catalogue station: by its id, whatever its address");
    Check(strcmp(a, c) && strcmp(c, d), "ours: by the address");
    NlKey(St(L"", "", ""), a);
    Check(!a[0], "no address: none");
    NlKey(St(L"", "h", ""), a);
    NlKey(St(L"", "", "u"), b);
    Check(a[0] && b[0] && strcmp(a, b), "one character: an address, an id");
}

static void TestPath()
{
    char p[300];
    NcStation s = St(L"Русское Радио", "https://ru.ru/a b?x=1", "f6-14");
    NlPath(s, 0, p, sizeof(p));
    Check(!strcmp(p, "/json/stations/byuuid/f6-14"), "by the id");
    NlPath(s, 1, p, sizeof(p));
    Check(!strcmp(p, "/json/stations/byurl?url=https%3A%2F%2Fru.ru%2Fa%20b%3Fx%3D1"), "by the address");
    NlPath(s, 2, p, sizeof(p));
    Check(!strcmp(p, "/json/stations/bynameexact/%D0%A0%D1%83%D1%81%D1%81%D0%BA%D0%BE%D0%B5%20%D0%A0%D0%B0%D0%B4%D0%B8%D0%BE"),
          "by the exact name");
    NlPath(s, 3, p, sizeof(p));
    Check(!p[0], "no more steps");
    NlPath(St(L"DFM", "http://a/b", ""), 0, p, sizeof(p));
    Check(!p[0], "ours: no id step");
    NlPath(s, 2, p, 40);
    Check(!p[0], "cut: no request");
    NlPath(s, 0, p, 27);
    Check(!p[0], "no room for its end: no request");
    NlPath(s, 0, p, 28);
    Check(!strcmp(p, "/json/stations/byuuid/f6-14"), "just the room");
}

static void TestFavicon()
{
    char host[64], path[200];
    bool tls = false;
    Check(NlFavicon("[{\"name\":\"A\",\"favicon\":\"\"},{\"name\":\"B\",\"favicon\":\"http://x.ru:81/a.png\"},"
                    "{\"name\":\"C\",\"favicon\":\"https://img.ru/l/c.png\"}]", host, 64, path, 200, &tls) &&
          !strcmp(host, "img.ru") && !strcmp(path, "/l/c.png") && tls, "the first with a picture we can take");
    Check(NlFavicon("[{\"favicon\":\"http://i.ru\"}]", host, 64, path, 200, &tls) && !strcmp(path, "/") && !tls,
          "plain http, no path");
    Check(!NlFavicon("[]", host, 64, path, 200, &tls) && !NlFavicon("[{\"name\":\"A\"}]", host, 64, path, 200, &tls) &&
          !NlFavicon("", host, 64, path, 200, &tls), "none");
}

int main()
{
    TestKey();
    TestPath();
    TestFavicon();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

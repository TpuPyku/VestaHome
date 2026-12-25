// bundle.h: the set of programs installed from the card (the user 2026-12-04). Exit code: the failed checks.
#include "bundle.h"
#include <stdio.h>

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static int Parse(const char* s, BundleLine* b)
{
    return BundleParse(s, (int)strlen(s), b);
}

static void Lines()
{
    BundleLine b;
    Check(Parse("", &b) == BL_SKIP && Parse("   ", &b) == BL_SKIP && Parse("# a note", &b) == BL_SKIP, "blank, comment");
    Check(Parse("version=1.0.261204", &b) == BL_VERSION && !strcmp(b.text, "1.0.261204"), "the version");
    Check(Parse("version=", &b) == BL_BAD, "an empty version");
    Check(Parse("part=content", &b) == BL_PART && !strcmp(b.text, "content"), "a part");
    Check(Parse("part=Content", &b) == BL_BAD && Parse("part=a b", &b) == BL_BAD && Parse("part=", &b) == BL_BAD,
          "a part's id: lower case letters, digits, '-', '_'");
    Check(Parse("part=0123456789abcdef0123456789abcde", &b) == BL_BAD
          && Parse("part=0123456789abcdef0123456789abcd", &b) == BL_PART, "a part's id: up to 30");
    Check(Parse("file=fa1B2c3D 1234 SDMMC\\OSMapsCE\\OSMapsCE.exe\r", &b) == BL_FILE && b.crc == 0xFA1B2C3DUL
          && b.size == 1234 && !strcmp(b.text, "SDMMC\\OSMapsCE\\OSMapsCE.exe"), "a file: crc, size, where (\\r off)");
    Check(Parse("file=09afAF00 10 SDMMC\\OSMapsCE\\a", &b) == BL_FILE && b.crc == 0x09AFAF00UL && b.size == 10,
          "the crc's digits at their ends, a 0 in the size");
    Check(Parse("file=0a1b2c3d 1 SDMMC\\OSMapsCE\\a", &b) == BL_FILE && b.size == 1, "one digit");
    Check(Parse("part=z9-_a0", &b) == BL_PART, "a part's id: every kind of its letters");
    Check(Parse("part=a/b", &b) == BL_BAD && Parse("part=a:b", &b) == BL_BAD && Parse("part=a{b", &b) == BL_BAD
          && Parse("part=a`b", &b) == BL_BAD && Parse("part=a@b", &b) == BL_BAD, "a part's id: next to its letters - not");
    Check(Parse("file=0a1b2c3d 7 SDMMC/OSMapsCE/Skin/a.png  ", &b) == BL_FILE
          && !strcmp(b.text, "SDMMC\\OSMapsCE\\Skin\\a.png"), "'/' becomes '\\', the spaces after off");
    Check(Parse("file=0a1b2c3 7 SDMMC\\OSMapsCE\\a", &b) == BL_BAD && Parse("file=0a1b2c3g 7 SDMMC\\OSMapsCE\\a", &b) == BL_BAD
          && Parse("file=0a1b2c3d4 7 SDMMC\\OSMapsCE\\a", &b) == BL_BAD, "the crc: exactly 8 hex digits");
    Check(Parse("file=0a1b2c3d x SDMMC\\OSMapsCE\\a", &b) == BL_BAD && Parse("file=0a1b2c3d  SDMMC\\OSMapsCE\\a", &b) == BL_BAD
          && Parse("file=0a1b2c3d 7", &b) == BL_BAD, "the size: digits, then the path");
    Check(Parse("file=0a1b2c3d 4294967295 SDMMC\\OSMapsCE\\a", &b) == BL_FILE && b.size == 4294967295UL
          && Parse("file=0a1b2c3d 4294967296 SDMMC\\OSMapsCE\\a", &b) == BL_BAD, "the size: up to 4 GB - 1");
    Check(Parse("file=0a1b2c3d 7 Windows\\coredll.dll", &b) == BL_BAD, "a file outside the set's folders: refused");
    Check(Parse("app=Files | \\SDMMC\\VestaFiles\\VestaFiles.exe", &b) == BL_APP
          && !strcmp(b.text, "Files | \\SDMMC\\VestaFiles\\VestaFiles.exe"), "a shortcut");
    Check(Parse("app=Files", &b) == BL_BAD && Parse("app= | \\SDMMC\\a.exe", &b) == BL_BAD && Parse("app=A |  ", &b) == BL_BAD,
          "a shortcut: a name and a path");
    Check(Parse("size=7", &b) == BL_BAD && Parse("file", &b) == BL_BAD, "unknown");
    char longer[400];
    memset(longer, 'a', sizeof(longer));
    memcpy(longer, "app=A | \\", 9);
    Check(BundleParse(longer, sizeof(longer), &b) == BL_BAD, "a line longer than its room: refused, not cut");
    Check(BundleParse(longer, MAX_BUNDLE_LINE, &b) == BL_BAD, "a line as long as its room: refused");
    Check(BundleParse(longer, MAX_BUNDLE_LINE - 1, &b) == BL_APP, "one byte shorter: taken");
}

static void Paths()
{
    Check(BundlePathOk("ResidentFlash\\VHContent\\VHPlugins\\VestaAuto\\VestaAuto.exe")
          && BundlePathOk("SDMMC\\OSMapsCE\\OSMapsCE.exe") && BundlePathOk("SDMMC\\VestaFiles\\VestaNote.exe")
          && BundlePathOk("SDMMC\\CityChase\\Sounds\\siren.wav") && BundlePathOk("SDMMC\\DoomCE\\freedoom1.wad")
          && BundlePathOk("SDMMC\\YaMapsCE\\Images\\Bup_N.png")
          && BundlePathOk("ResidentFlash\\VHContent\\VHPlugins\\RetroCE\\VestaPad.dll")
          && BundlePathOk("SDMemory\\ROMs\\NES\\nova.nes") && !BundlePathOk("SDMemory\\VestaBundle\\a")
          && BundlePathOk("sdmmc\\osmapsce\\a.png"), "the set's folders, any case");
    Check(!BundlePathOk("ResidentFlash\\VestaHome\\VestaHome.exe") && !BundlePathOk("ResidentFlash\\navigation\\app\\a.dll")
          && !BundlePathOk("SDMMC\\OSMapsCEx\\a") && !BundlePathOk("SDMemory\\OSMapsCE\\a"), "other folders: not");
    Check(!BundlePathOk("SDMMC\\OSMapsCE\\") && !BundlePathOk("SDMMC\\OSMapsCE"), "the folder itself: not a file");
    Check(!BundlePathOk("SDMMC\\OSMapsCE\\..\\..\\Windows\\a") && !BundlePathOk("SDMMC\\OSMapsCE\\a\\..")
          && !BundlePathOk("\\SDMMC\\OSMapsCE\\a") && !BundlePathOk("SDMMC\\OSMapsCE\\a:b")
          && !BundlePathOk("SDMMC\\OSMapsCE\\a\\\\b") && !BundlePathOk("SDMMC\\OSMapsCE\\a\\"), "no way out of them");
    Check(BundlePathOk("SDMMC\\OSMapsCE\\a..b"), "two dots inside a name: fine");
    Check(BundlePathOk("SDMMC\\OSMapsCE\\a") && BundlePathOk("SDMMC\\OSMapsCE\\.a") && BundlePathOk("SDMMC\\OSMapsCE\\a.")
          && BundlePathOk("SDMMC\\OSMapsCE\\...") && BundlePathOk("SDMMC\\OSMapsCE\\.a.\\b"), "one letter, dots with others");
    Check(!BundlePathOk("SDMMC\\OSMapsCE\\.\\a") && !BundlePathOk("SDMMC\\OSMapsCE\\a\\."), "\".\" alone: not");
}

static void Crc()
{
    const unsigned char t[] = "123456789";
    Check(BundleCrc(0, t, 9) == 0xCBF43926UL, "CRC-32 of the check string");
    Check(BundleCrc(BundleCrc(0, t, 4), t + 4, 5) == 0xCBF43926UL, "in pieces");
    Check(BundleCrc(0, t, 0) == 0, "nothing");
}

static void Apps()
{
    const char* apps = "\xEF\xBB\xBF# Hidden | \\SDMMC\\Hidden.exe\r\n"
                       "OSM maps | \\SDMMC\\OSMapsCE\\OSMapsCE.exe\r\n"
                       "# Files | \\SDMMC\\VestaFiles\\VestaFiles.exe\r\n"
                       "  ; Old | \\SDMMC\\Old.exe\r\n"
                       "Navi|\\SDMMC\\Navi\\Navitel.exe|class!t\n"
                       "Last |  \\SDMMC\\Last.exe  ";
    int n = (int)strlen(apps);
    Check(AppsHasPath(apps, n, "\\SDMMC\\OSMapsCE\\OSMapsCE.exe"), "there");
    Check(AppsHasPath(apps, n, "\\sdmmc\\osmapsce\\osmapsce.EXE"), "any case");
    Check(!AppsHasPath(apps, n, "\\SDMMC\\VestaFiles\\VestaFiles.exe"), "a comment does not count");
    Check(!AppsHasPath(apps, n, "\\SDMMC\\Hidden.exe"), "a comment after the BOM does not either");
    Check(!AppsHasPath(apps, n, "\\SDMMC\\Old.exe"), "nor one with ';' after spaces");
    char lng[MAX_BUNDLE_LINE + 1];
    memset(lng, 'a', sizeof(lng));
    memcpy(lng, "A | \\", 5);
    lng[MAX_BUNDLE_LINE] = 0;
    Check(!AppsHasPath(lng, MAX_BUNDLE_LINE, lng + 4), "a line as long as its room: not read");
    lng[MAX_BUNDLE_LINE - 1] = 0;
    Check(AppsHasPath(lng, MAX_BUNDLE_LINE - 1, lng + 4), "one byte shorter: read");
    Check(AppsHasPath(apps, n, "\\SDMMC\\Navi\\Navitel.exe"), "a third field after it");
    Check(AppsHasPath(apps, n, "\\SDMMC\\Last.exe"), "the last line, no newline, spaces round");
    Check(!AppsHasPath(apps, n, "\\SDMMC\\OSMapsCE"), "a part of a path: not");
    Check(!AppsHasPath(apps, n - 3, "\\SDMMC\\Last.exe"), "the list cut short: its own bytes only");
    Check(!AppsHasPath("", 0, "\\SDMMC\\a.exe"), "no list");
    char path[MAX_BUNDLE_LINE];
    Check(AppLinePath("Files |  \\SDMMC\\VestaFiles\\VestaFiles.exe ", path, sizeof(path))
          && !strcmp(path, "\\SDMMC\\VestaFiles\\VestaFiles.exe"), "a shortcut's path");
    Check(AppLinePath("A | \\b.exe | c", path, sizeof(path)) && !strcmp(path, "\\b.exe"), "only the second field");
    Check(!AppLinePath("A", path, sizeof(path)), "no path");
    Check(!AppLinePath("A | \\0123456789", path, 8), "longer than its room: no path");
    Check(!AppLinePath("A | 1234567", path, 7) && AppLinePath("A | 1234567", path, 8) && !strcmp(path, "1234567"),
          "its room: the path and its 0");
}

static void Result()
{
    char t[160];
    BundleResultLine(t, sizeof(t), "content", BR_OK, "");
    Check(!strcmp(t, "part=content ok\r\n"), "ok");
    BundleResultLine(t, sizeof(t), "osmapsce", BR_FAIL, "no room on SDMMC");
    Check(!strcmp(t, "part=osmapsce fail no room on SDMMC\r\n"), "fail, why");
    BundleResultLine(t, sizeof(t), "files", BR_SKIP, "VestaHome not installed");
    Check(!strcmp(t, "part=files skip VestaHome not installed\r\n"), "skipped");
    BundleResultLine(t, sizeof(t), "files", BR_KEEP, "newer here");
    Check(!strcmp(t, "part=files ok\r\n"), "a newer one kept: ok alone (VestaCore SetPartsOk takes no more)");
    memset(t, 'X', sizeof(t));
    BundleResultLine(t, 12, "content", BR_OK, "");
    Check(!strcmp(t, "part=conten") && t[12] == 'X', "cut to its room, nothing past it");
}

// set=: VestaHome's theme and accent chosen in the PC program (the user 2026-12-05), its two keys only.
static void Sets()
{
    BundleLine b;
    Check(Parse("set=screen.skin=Blue Mist", &b) == BL_SET && !strcmp(b.text, "screen.skin=Blue Mist"), "set: the theme");
    Check(Parse("set=screen.skin=", &b) == BL_SET && !strcmp(b.text, "screen.skin="), "set: the standard theme");
    Check(Parse("set=screen.accent=476", &b) == BL_SET && !strcmp(b.text, "screen.accent=476"), "set: the accent");
    Check(Parse("set=wifi.ap.pass=x", &b) == BL_BAD, "set: no other key");
    Check(Parse("set=screen.skinx=a", &b) == BL_BAD, "set: the key whole");
    Check(Parse("set=screen.skin", &b) == BL_BAD, "set: no '='");
    Check(Parse("set=screen.skin=..", &b) == BL_BAD && Parse("set=screen.skin=.", &b) == BL_BAD, "set: not . or ..");
    Check(Parse("set=screen.skin=a\\b", &b) == BL_BAD && Parse("set=screen.skin=a/b", &b) == BL_BAD
          && Parse("set=screen.skin=c:", &b) == BL_BAD, "set: one plain folder name");
    char longer[96];
    sprintf(longer, "set=screen.skin=%s", "0123456789012345678901234567890123456789012345678901234567890123");
    Check(Parse(longer, &b) == BL_BAD, "set: the theme's name up to 63");
    longer[strlen(longer) - 1] = 0;
    Check(Parse(longer, &b) == BL_SET, "set: 63 taken");
    Check(Parse("set=screen.accent=", &b) == BL_BAD && Parse("set=screen.accent=4a", &b) == BL_BAD
          && Parse("set=screen.accent=12345", &b) == BL_BAD, "set: the accent 1-4 digits");
    Check(Parse("set=screen.accent=1234", &b) == BL_SET, "set: 4 digits");
    Check(Parse("set=screen.accent=7", &b) == BL_SET, "set: 1 digit");
    Check(Parse("set=screen.accent=0", &b) == BL_SET && !strcmp(b.text, "screen.accent=0"), "set: 0 - the theme's own");
}

static void IniPut()
{
    char out[200];
    const char* ini = "a=1\r\nscreen.accent=130\r\nscreen.theme=0\r\n";
    int n = BundleIniPut(ini, (int)strlen(ini), "screen.accent=476", out, sizeof(out));
    Check(n == (int)strlen(out) && !strcmp(out, "a=1\r\nscreen.accent=476\r\nscreen.theme=0\r\n"), "ini: the line replaced");
    n = BundleIniPut(ini, (int)strlen(ini), "screen.skin=Blue Mist", out, sizeof(out));
    Check(n == (int)strlen(out) && !strcmp(out,"a=1\r\nscreen.accent=130\r\nscreen.theme=0\r\nscreen.skin=Blue Mist\r\n"), "ini: added at the end");
    n = BundleIniPut("a=1", 3, "screen.skin=X", out, sizeof(out));
    Check(!strcmp(out, "a=1\r\nscreen.skin=X\r\n"), "ini: a line end before it");
    n = BundleIniPut("", 0, "screen.skin=X", out, sizeof(out));
    Check(!strcmp(out, "screen.skin=X\r\n"), "ini: none before");
    const char* two = "screen.skin=A\r\nb=2\r\nscreen.skin=B\r\n";
    BundleIniPut(two, (int)strlen(two), "screen.skin=C", out, sizeof(out));
    Check(!strcmp(out, "screen.skin=C\r\nb=2\r\n"), "ini: the first line of the key replaced, the others dropped");
    const char* like = "xscreen.skin=A\r\n# screen.skin=B\r\nscreen.skinny=C\r\n";
    BundleIniPut(like, (int)strlen(like), "screen.skin=D", out, sizeof(out));
    Check(!strcmp(out, "xscreen.skin=A\r\n# screen.skin=B\r\nscreen.skinny=C\r\nscreen.skin=D\r\n"), "ini: only the key's own lines");
    const char* lf = "a=1\nscreen.skin=A\nb=2";
    BundleIniPut(lf, (int)strlen(lf), "screen.skin=B", out, sizeof(out));
    Check(!strcmp(out, "a=1\nscreen.skin=B\nb=2"), "ini: LF lines kept");
    Check(BundleIniPut(ini, (int)strlen(ini), "screen.skin=Blue Mist", out, 50) == -1, "ini: no room - -1");
    Check(BundleIniPut(ini, (int)strlen(ini), "screen.accent=476", out, (int)strlen(ini) + 1) == (int)strlen(ini),
          "ini: just the room");
    Check(BundleIniPut(ini, (int)strlen(ini), "screen.accent=476", out, (int)strlen(ini)) == -1,
          "ini: one byte short - -1");
    const char* empty = "screen.skin=\r\nb=2\r\n";
    BundleIniPut(empty, (int)strlen(empty), "screen.skin=Mist", out, sizeof(out));
    Check(!strcmp(out, "screen.skin=Mist\r\nb=2\r\n"), "ini: the key's line with no value replaced");
}

static void Stamps()
{
    unsigned char b[128];
    memset(b, 0, sizeof(b));
    b[0] = 'M'; b[1] = 'Z'; b[60] = 80;
    memcpy(b + 80, "PE\0\0", 4);
    b[88] = 0x44; b[89] = 0x33; b[90] = 0x22; b[91] = 0xF1;
    Check(PeStamp(b, 128) == 0xF1223344ul, "the build time");
    Check(PeStamp(b, 92) == 0xF1223344ul && !PeStamp(b, 91), "its last byte in; one short: none");
    Check(!PeStamp(b, 63), "shorter than the header: none");
    b[63] = 0xFF;
    Check(!PeStamp(b, 128), "the PE far out of the file: none");
    b[63] = 0; b[80] = 'X';
    Check(!PeStamp(b, 128), "no PE there: none");
    b[80] = 'P'; b[0] = 'X';
    Check(!PeStamp(b, 128), "a picture: none");
    b[0] = 'M'; b[1] = 0;
    Check(!PeStamp(b, 128), "M alone: none");
    Check(PeNewer(2, 1) && !PeNewer(1, 1) && !PeNewer(1, 2), "strictly newer");
    Check(!PeNewer(5, 0) && !PeNewer(0, 5), "one not known: not newer");
}

int main()
{
    Lines();
    Paths();
    Crc();
    Apps();
    Result();
    Stamps();
    Sets();
    IniPut();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

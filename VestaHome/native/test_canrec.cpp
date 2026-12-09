// test_canrec.cpp - the CAN panel's COM3 recording (canrec.h), on the PC.
#include <stdio.h>
#include <string.h>
#include "canrec.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

int main()
{
    wchar_t procs[3][40] = { L"nk.exe", L"CAN_PANEL.EXE", L"VestaHome.exe" };
    Check(CanRecPanelAt(procs, 3) == 1, "can_panel.exe found in any case");
    Check(CanRecPanelAt(procs, 1) == -1, "no panel: -1");
    wcscpy(procs[1], L"can_panel.exe.bak");
    Check(CanRecPanelAt(procs, 3) == -1, "another name is not the panel");
    wcscpy(procs[1], L"Can_Panel_Orig.exe");
    Check(CanRecPanelAt(procs, 3) == 1, "under our loader: can_panel_orig.exe");

    unsigned char out[64];
    const unsigned char data[3] = { 0x00, 0xA2, 0xFF };
    int n = CanRecPack(out, 0x01020304, data, 3);
    Check(n == 9, "a chunk: 6 bytes of header and its bytes");
    Check(out[0] == 0x04 && out[1] == 0x03 && out[2] == 0x02 && out[3] == 0x01, "ms since the start, little-endian");
    Check(out[4] == 3 && out[5] == 0, "its length, little-endian");
    Check(out[6] == 0x00 && out[7] == 0xA2 && out[8] == 0xFF, "the bytes as read");
    Check(CanRecPack(out, 0, data, 0) == 0, "nothing read: nothing written");
    Check(CanRecPack(out, 0, data, 1) == 7 && out[6] == 0x00, "one byte read: written");
    static unsigned char big[300];
    big[0] = 0x55;
    unsigned char wide[320] = { 0 };
    Check(CanRecPack(wide, 0, big, 300) == 306 && wide[4] == 44 && wide[5] == 1 && wide[6] == 0x55,
          "300 bytes: the length's high byte");

    wchar_t name[40];
    SYSTEMTIME t = { 2026, 11, 4, 26, 9, 5, 7, 0 };
    CanRecName(name, 40, &t);
    Check(!wcscmp(name, L"com3_261126_090507.bin"), "the file's name by the time");
    wchar_t shortName[10];
    for (int i = 0; i < 10; i++)
        shortName[i] = L'x';
    CanRecName(shortName, 10, &t);
    Check(shortName[9] == 0 && !wcscmp(shortName, L"com3_2611"), "a short buffer: cut and ended");
    wchar_t first[1][40] = { L"can_panel.exe" };
    Check(CanRecPanelAt(first, 1) == 0, "the panel first in the list");
    // the user 2026-11-27: marks while recording (doors, wheel, reverse, drive) beside the recording
    wchar_t mp[MAX_PATH];
    CanRecMarkPath(mp, MAX_PATH, L"\\SDMemory\\VestaLogs\\com3_261127_214806.bin");
    Check(!wcscmp(mp, L"\\SDMemory\\VestaLogs\\com3_261127_214806_marks.txt"), "marks: beside it, _marks.txt");
    CanRecMarkPath(mp, MAX_PATH, L"com3");
    Check(!wcscmp(mp, L"com3_marks.txt"), "marks: a name without .bin");
    // the user 2026-11-27 (after vhcan6): a recording step by step through the panel's functions - each step's mark
    // its number and key; "Пропустить" marks it skipped; "Назад" goes back without a mark
    char line[48];
    CanRecMarkLine(line, 48, 123456, 0, false);
    Check(!strcmp(line, "123456 01 door_fl\r\n"), "mark: ms, the step's number from 1, its key");
    CanRecMarkLine(line, 48, 7, 4, true);
    Check(!strcmp(line, "7 05 trunk skip\r\n"), "mark: a skipped step");
    CanRecMarkLine(line, 48, 9, CRS_COUNT - 1, false);
    Check(!strcmp(line, "9 21 drive\r\n"), "mark: the last step");
    bool unique = true;
    for (int i = 0; i < CRS_COUNT; i++)
        for (int j = i + 1; j < CRS_COUNT; j++)
            unique = unique && strcmp(CanRecSteps()[i].key, CanRecSteps()[j].key) != 0;
    Check(CRS_COUNT == 21 && unique, "21 steps, each its own key");
    wchar_t title[160];
    CanRecStepTitle(title, 160, 0);
    Check(!wcscmp(title, L"Шаг 1 из 21: откройте и закройте переднюю левую дверь"), "the first step's title");
    CanRecStepTitle(title, 160, CRS_COUNT);
    Check(!wcscmp(title, L"Все шаги пройдены — нажмите «стоп»"), "after the last: stop");
    CanRecStepTitle(title, 20, 0);
    Check(wcslen(title) == 19, "the title cut to its buffer");
    Check(CanRecStepAfter(0, CRB_DONE) == 1 && CanRecStepAfter(3, CRB_SKIP) == 4, "done / skip: the next step");
    Check(CanRecStepAfter(CRS_COUNT - 1, CRB_DONE) == CRS_COUNT, "the last done: all done");
    Check(CanRecStepAfter(CRS_COUNT, CRB_DONE) == CRS_COUNT, "all done: stays");
    Check(CanRecStepAfter(3, CRB_BACK) == 2 && CanRecStepAfter(0, CRB_BACK) == 0, "back: the step before, not below 1");
    Check(CanRecStepMarks(CRB_DONE) && CanRecStepMarks(CRB_SKIP) && !CanRecStepMarks(CRB_BACK), "back writes no mark");

    // the user 2026-11-27: the decoded values live on the screen while recording
    VCan3 c;
    memset(&c, 0, sizeof(c));
    wchar_t r[CRR_COUNT][96];
    CanRecRows(r, &c);
    Check(!wcscmp(r[0], L"Скорость — · обороты — · зажигание —"), "rows: nothing seen yet - dashes");
    Check(!wcscmp(r[1], L"ОЖ — · улица —"), "rows: the temperatures, nothing yet");
    Check(!wcscmp(r[2], L"Топливо — · запас —"), "rows: the fuel, nothing yet");
    Check(!wcscmp(r[3], L"Климат — · вентилятор —"), "rows: the climate, nothing yet");
    Check(!wcscmp(r[4], L"БК —"), "rows: the trip computer, nothing yet");
    Check(!wcscmp(r[5], L"GPS нет · кадров 0"), "rows: GPS, nothing yet");
    wchar_t w[24];
    CanWheelText(w, 24, &c);
    Check(!wcscmp(w, L"руль —"), "wheel: nothing yet");
    c.hasCar = true;
    c.carKmh100 = 1234;    // (0xd7: km/h x 100)
    c.hasRpm = true;
    c.rpm = 3000;
    c.hasBody = true;
    c.ign = 5;             // (0x50 data[0] & 7: 5 - the ignition on, 4 - off; can_panel 1.3.6.1)
    c.hasCool = true;
    c.coolC = 88;
    c.hasAir = true;
    c.airC = -3;
    c.hasFuel = true;
    c.fuel2 = 95;          // 47.5 l
    c.rangeKm = 656;
    c.hasClima = true;
    c.climaT = 45;         // 22.5
    c.fan = 0;
    c.hasTrip = true;
    c.use10 = 91;
    c.trip10 = 1902;
    c.used10 = 173;
    c.avg10 = 125;        // (12.5: x % 11 would not be x % 10)
    c.hasWheel = true;
    c.wheel = 32767 - 464; // (0xc6: (raw - 32767) / 15 degrees)
    c.hasPos = true;
    c.hasMove = true;
    c.kn100 = 1000;        // 10 knots = 18.5 km/h
    c.course100 = 35999;
    c.frames = 19292;
    CanRecRows(r, &c);
    Check(!wcscmp(r[0], L"Скорость 12,34 км/ч · обороты 3000 · зажигание вкл"), "rows: the speed, the revs, the ignition");
    Check(!wcscmp(r[1], L"ОЖ 88° · улица -3°"), "rows: the temperatures");
    Check(!wcscmp(r[2], L"Топливо 47,5 л · запас 656 км"), "rows: the fuel in 0.5 l, the range");
    Check(!wcscmp(r[3], L"Климат 22,5° · вентилятор авто"), "rows: the climate x 0.5, the fan 0 - auto");
    Check(!wcscmp(r[4], L"БК 9,1 л/100 · 190,2 км · 17,3 л · 12,5 км/ч"), "rows: the trip computer, each x 0.1");
    Check(!wcscmp(r[5], L"GPS 18,5 км/ч, курс 359° · кадров 19292"), "rows: GPS");
    CanWheelText(w, 24, &c);
    Check(!wcscmp(w, L"руль -30,9°"), "wheel: degrees, the comma");
    c.hasMove = false;
    c.ign = 4;
    c.fuel2 = 94;
    c.climaT = 8;
    c.fan = 15;
    c.wheel = 0;
    CanRecRows(r, &c);
    Check(!wcscmp(r[5], L"GPS есть · кадров 19292"), "rows: a position, no speed yet");
    Check(wcsstr(r[0], L"зажигание выкл") != NULL, "rows: the ignition off");
    Check(!wcscmp(r[2], L"Топливо 47 л · запас 656 км"), "rows: whole litres - no ,0");
    Check(!wcscmp(r[3], L"Климат LOW · вентилятор выкл"), "rows: the climate 8 - LOW, the fan 15 - off");
    CanWheelText(w, 24, &c);
    Check(!wcscmp(w, L"руль 0,0°"), "wheel: raw 0 - 0°");
    c.ign = 3;
    c.climaT = 10;
    c.fan = 4;
    CanRecRows(r, &c);
    Check(wcsstr(r[0], L"зажигание 3") != NULL, "rows: another ignition value - the number");
    Check(!wcscmp(r[3], L"Климат HI · вентилятор 4"), "rows: the climate 10 - HI, the fan's step");
    // the picture's parts: not come yet, off / closed, on / open
    Check(CanPart(false, true) == CNP_NONE && CanPart(true, false) == CNP_OFF && CanPart(true, true) == CNP_ON,
          "part: none, off, on");

    // (the bridge's rule: VestaCore VCan3OwnWanted, its test there - test_vcan3shm)
    VCan3 d;
    memset(&d, 0, sizeof(d));
    CanOut o;
    memset(&o, 0, sizeof(o));
    Check(CanBridgeDue(&d, &o, 1000) == 0, "due: nothing new - nothing");
    d.posN = 1;
    d.wheelN = 3;
    Check(CanBridgeDue(&d, &o, 1000) == (CBO_POS | CBO_ANG), "due: a new position and a new wheel - both");
    Check(CanBridgeDue(&d, &o, 1100) == 0, "due: the same ones again - nothing");
    d.wheelN = 4;
    Check(CanBridgeDue(&d, &o, 1399) == 0, "due: the wheel again within 400 ms - not yet");
    Check(CanBridgeDue(&d, &o, 1400) == CBO_ANG, "due: 400 ms on - the wheel");
    d.posN = 2;
    Check(CanBridgeDue(&d, &o, 1401) == CBO_POS, "due: the next position at once (1/s from the module)");

    Check((CBO_POS & CBO_ANG) == 0, "due: two separate bits");
    CanRecMarkLine(line, 10, 123456, 0, false);
    Check(strlen(line) == 9, "mark: cut to its buffer, ended");
    c.hasCar = true;
    c.carKmh100 = 10000;
    c.hasPos = c.hasMove = true;
    c.kn100 = 10000;       // 100 knots = 185.2 km/h
    CanRecRows(r, &c);
    Check(wcsstr(r[0], L"Скорость 100,00 км/ч") == r[0] && wcsstr(r[5], L"GPS 185,2 км/ч") != NULL,
          "rows: 100 km/h, 100 knots");
    wchar_t w4[4];
    CanWheelText(w4, 4, &c);
    Check(w4[3] == 0, "wheel: a short buffer ended");
    Check(kCanRecMs == 30 * 60 * 1000, "the user 2026-11-27: up to 30 min, till stop");
    wchar_t res[64];
    CanRecResult(res, 64, true, 1024 * 1024 + 1023, CRF_PORT, 0);
    Check(!wcscmp(res, L"записано 1024 КБ"), "result: recorded, its KB");
    CanRecResult(res, 64, false, 0, CRF_FILE, 112);
    Check(!wcscmp(res, L"ошибка F112"), "result: the file not made - F and Windows' error");
    CanRecResult(res, 64, false, 0, CRF_PORT, 55);
    Check(!wcscmp(res, L"ошибка P55"), "result: COM3 not opened - P");
    CanRecResult(res, 64, false, 0, CRF_THREAD, 8);
    Check(!wcscmp(res, L"ошибка T8"), "result: no thread - T");
    wchar_t res4[4];
    CanRecResult(res4, 4, false, 0, CRF_FILE, 112);
    Check(res4[3] == 0, "result: a short buffer ended");
    // the failure's full wording, for the check window (the user 2026-11-29: too long for the button)
    wchar_t ft[160];
    CanRecFailText(ft, 160, CRF_FILE, 5);
    Check(!wcscmp(ft, L"На карту нельзя писать (5): защита от записи или ошибки на карте — проверьте её на ПК"),
          "full: F5 - write protect or a damaged card");
    CanRecFailText(ft, 160, CRF_FILE, 19);
    Check(!wcscmp(ft, L"Карта защищена от записи (19): снимите защиту или проверьте карту на ПК"), "full: F19");
    CanRecFailText(ft, 160, CRF_FILE, 112);
    Check(!wcscmp(ft, L"На карте нет места (112): освободите место"), "full: F112 - full");
    CanRecFailText(ft, 160, CRF_FILE, 3);
    Check(!wcscmp(ft, L"Нет папки для записи (3): карту вынули или она не читается"), "full: F3 - no folder");
    CanRecFailText(ft, 160, CRF_FILE, 87);
    Check(!wcscmp(ft, L"Файл записи не создаётся (87)"), "full: F, another error - its number");
    CanRecFailText(ft, 160, CRF_PORT, 12);
    Check(!wcscmp(ft, L"COM3 занят (12): его держит CAN-панель или другая программа — перезагрузите ГУ"),
          "full: P12 - busy");
    CanRecFailText(ft, 160, CRF_PORT, 5);
    Check(wcsstr(ft, L"COM3 занят (5)") == ft, "full: P5 - busy too");
    CanRecFailText(ft, 160, CRF_PORT, 55);
    Check(!wcscmp(ft, L"COM3 нет на этой прошивке (55)"), "full: P55 - no port");
    CanRecFailText(ft, 160, CRF_PORT, 2);
    Check(wcsstr(ft, L"COM3 нет на этой прошивке (2)") == ft, "full: P2 - no port too");
    CanRecFailText(ft, 160, CRF_PORT, 31);
    Check(!wcscmp(ft, L"COM3 не открылся (31)"), "full: P, another error");
    CanRecFailText(ft, 160, CRF_THREAD, 8);
    Check(!wcscmp(ft, L"Запись не запустилась (8): мало памяти — перезапустите VestaHome"), "full: T");
    CanRecFailText(ft, 160, 'X', 7);
    Check(!wcscmp(ft, L"Ошибка 7"), "full: an unknown kind - the number");
    wchar_t ft4[4];
    CanRecFailText(ft4, 4, CRF_FILE, 5);
    Check(ft4[3] == 0, "full: a short buffer ended");

    // the bridge's lines for VestaHome's own GPS (the panel off: no port gives them - 4123 has no VSP4/VSP5)
    static CanGpsQ q;
    char got[64];
    Check(CanGpsTake(&q, got, 64) == 0, "queue: empty - nothing");
    CanGpsPut(&q, "$GPRMC,1*00\r\n");
    CanGpsPut(&q, "@ANG,2.0,*00\r\n");
    int g = CanGpsTake(&q, got, 64);
    Check(g == 27 && !memcmp(got, "$GPRMC,1*00\r\n@ANG,2.0,*00\r\n", 27), "queue: the lines in order, as they came");
    Check(CanGpsTake(&q, got, 64) == 0, "queue: taken - empty again");
    CanGpsPut(&q, "$GPRMC,1*00\r\n");
    CanGpsPut(&q, "$GPGGA,2*00\r\n");
    Check(CanGpsTake(&q, got, 20) == 13 && !memcmp(got, "$GPRMC,1*00\r\n", 13), "queue: whole lines up to cap");
    Check(CanGpsTake(&q, got, 64) == 13 && !memcmp(got, "$GPGGA,2*00\r\n", 13), "queue: the rest next time");
    for (int i = 0; i < 1000; i++)
        CanGpsPut(&q, "$GPRMC,1*00\r\n");   // nobody takes them (GPS stopped): the old ones go
    CanGpsPut(&q, "$GPGGA,9*00\r\n");
    Check(q.n > 0 && q.n <= (int)sizeof(q.buf), "queue: full - bounded");
    char last[14];
    while ((g = CanGpsTake(&q, got, 64)) > 0)
        memcpy(last, got + g - 13, 13);
    last[13] = 0;
    Check(!strcmp(last, "$GPGGA,9*00\r\n"), "queue: full - the newest line kept");
    char huge[1100];
    memset(huge, 'x', 1099);
    huge[1099] = 0;
    CanGpsPut(&q, huge);
    Check(q.n == 0, "queue: a line longer than the queue is dropped");
    huge[1025] = 0;
    CanGpsPut(&q, huge);
    Check(q.n == 0, "queue: one byte too long - dropped");
    huge[1023] = '\n';
    huge[1024] = 0;
    CanGpsPut(&q, huge);
    Check(q.n == 1024, "queue: a line as long as the queue - kept");
    q.n = 0;
    huge[1010] = '\n';
    huge[1011] = 0;
    CanGpsPut(&q, huge);
    CanGpsPut(&q, "$GPRMC,1*00\r\n");
    Check(q.n == 1024 && q.buf[0] == 'x', "queue: filled to the byte - nothing dropped");
    for (int i = 0; i < 100; i++)
        CanGpsPut(&q, "$GPRMC,1*00\r\n");
    Check(q.buf[0] == '$', "queue: the oldest dropped by whole lines");
    q.n = 0;
    CanGpsPut(&q, "ab\n");
    CanGpsPut(&q, "c\n");
    Check(CanGpsTake(&q, got, 3) == 3 && CanGpsTake(&q, got, 64) == 2, "queue: nothing read past its end");
    CanGpsPut(&q, "abc\n");
    Check(CanGpsTake(&q, got, 3) == 0 && q.n == 4, "queue: a line past cap waits");
    q.n = 0;
    CanGpsPut(&q, "\n");
    Check(CanGpsTake(&q, got, 64) == 1, "queue: a line of its newline alone");

    // vsp.dll's port memory (COM4/COM5 on the panel's firmware): [DWORD count][bytes], 4000 at most
    static unsigned char map[4096];
    CanVspPut(map, "$GPRMC,1*00\r\n");
    Check(*(DWORD*)map == 13 && !memcmp(map + 4, "$GPRMC,1*00\r\n", 13), "vsp: count, then the bytes");
    CanVspPut(map, "@ANG,2.0,*00\r\n");
    Check(*(DWORD*)map == 27 && !memcmp(map + 17, "@ANG,2.0,*00\r\n", 14), "vsp: appended after the reader's rest");
    *(DWORD*)map = 0xFFFFFFF0;   // not a count vsp.dll keeps: started over
    CanVspPut(map, "ab\n");
    Check(*(DWORD*)map == 3 && !memcmp(map + 4, "ab\n", 3), "vsp: a count past 4000 - started over");
    *(DWORD*)map = 4001;
    CanVspPut(map, "ab\n");
    Check(*(DWORD*)map == 3, "vsp: 4001 - started over");
    *(DWORD*)map = 3997;
    CanVspPut(map, "ab\n");
    Check(*(DWORD*)map == 4000, "vsp: filled to 4000 - nothing dropped");
    CanVspPut(map, "cd\n");
    Check(*(DWORD*)map <= 4000 && !memcmp(map + 4 + *(DWORD*)map - 3, "cd\n", 3), "vsp: nobody reads - the oldest go");
    Check(map[4 + 4000] == 0, "vsp: nothing past 4000");
    memset(map, 'x', sizeof(map));
    memcpy(map + 4, "ab\n", 3);
    *(DWORD*)map = 4000;   // full to the byte, a count it keeps: only the oldest line goes
    CanVspPut(map, "cd\n");
    Check(*(DWORD*)map == 4000 && map[4] == 'x', "vsp: 4000 - kept, the first line alone dropped");
    printf("canrec: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

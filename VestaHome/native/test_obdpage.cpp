// test_obdpage.cpp - the OBD2 adapter's page (obdpage.h) on the PC (test_obdpage.bat)
#include <stdio.h>
#include "obdpage.h"

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void TestNames()
{
    static const char* const kYes[] = { "OBDII", "obdii", "WiFi_OBDII", "V-LINK", "Vlink", "Vgate iCar Pro", "Viecar",
                                        "ELM327 v1.5", "KONNWEI", "CLKDevices", "PLXDevices", "KiWi 3", "VEEPEAK",
                                        "CARISTA" };
    static const char* const kNo[] = { "", "Pixel 7", "iPhone", "JBL Flip", "Keenetic-4213", "AndroidAP", "OB D" };
    for (int i = 0; i < (int)(sizeof(kYes) / sizeof(kYes[0])); i++)
        Check(ObdNameLike(kYes[i]), kYes[i]);
    for (int i = 0; i < (int)(sizeof(kNo) / sizeof(kNo[0])); i++)
        Check(!ObdNameLike(kNo[i]), kNo[i]);
    char longName[100];
    memset(longName, 'x', 99);
    longName[99] = 0;
    memcpy(longName + 60, "OBD", 3);
    Check(ObdNameLike(longName), "the last letters looked at");
    memcpy(longName + 60, "xOBD", 4);
    Check(!ObdNameLike(longName), "past the 63rd: cut, not overrun");
}

static ObdNames List(const char (*names)[16], int n)
{
    ObdNames l = { names[0], 16, n };
    return l;
}

static void TestPick()
{
    static const char kOne[3][16] = { "Pixel", "OBDII", "JBL" };
    static const char kTwo[3][16] = { "OBDII", "JBL", "V-LINK" };
    static const char kOther[2][16] = { "Pixel", "" };
    Check(ObdNameNext(List(kOne, 3), 0) == 1 && ObdNameNext(List(kOne, 3), 2) == -1, "the paired adapter by its name");
    Check(ObdNameNext(List(kOne, 1), 0) == -1, "only the names given");
    Check(ObdSearchPick(List(kOne, 3)) == 1, "one adapter in sight: taken");
    Check(ObdSearchPick(List(kTwo, 3)) == OBS_CHOOSE, "two: the user chooses");
    Check(ObdSearchPick(List(kOther, 2)) == OBS_CHOOSE, "no known name: the user chooses");
    Check(ObdSearchPick(List(kOther, 0)) == OBS_NOBODY, "nobody in sight");
}

static ObdPageIn Idle()   // up, nothing known
{
    ObdPageIn in = { true, true, OBD_IDLE, OBF_NONE, false, false, false, true, false, false };
    return in;
}

static void TestState()
{
    ObdPageIn in = Idle();
    Check(ObdPageState(in) == OPG_NONE, "no adapter");
    in.found = true;
    Check(ObdPageState(in) == OPG_FOUND, "found");
    in.failed = true;
    Check(ObdPageState(in) == OPG_FAILED, "found, its tries used up");
    in.failed = false;
    in.want = true;
    Check(ObdPageState(in) == OPG_CONNECTING, "wanted: connecting, between the tries too");
    in.obd = OBD_FAILED;
    Check(ObdPageState(in) == OPG_CONNECTING, "one try failed: still connecting");
    in.net = false;
    Check(ObdPageState(in) == OPG_NET, "wanted, not in its network yet");
    in.net = in.failed = true;
    Check(ObdPageState(in) == OPG_FAILED, "wanted, nobody answers");
    in.obd = OBD_ON;
    Check(ObdPageState(in) == OPG_ON, "connected");
    in.mine = false;
    in.failed = false;
    Check(ObdPageState(in) == OPG_CONNECTING, "the other kind's link is not this page's");
    in.up = false;
    in.mine = true;
    Check(ObdPageState(in) == OPG_OFF, "no Bluetooth: nothing else matters");
}

static void TestPairing()
{
    ObdPageIn in = Idle();
    in.want = in.found = true;
    in.pairing = true;
    Check(ObdPageState(in) == OPG_PAIRING, "pairing before the connect");
    in.find = OBF_SEARCH;
    Check(ObdPageState(in) == OPG_SEARCH, "searching");
    in.find = OBF_CHOOSE;
    Check(ObdPageState(in) == OPG_CHOOSE, "the devices shown");
}

static void TestPhone()
{
    ObdPageIn in = Idle();
    Check(!ObdPhoneInWay(in, ObdPageState(in)), "no phone: the buttons on");
    in.phone = true;
    Check(ObdPhoneInWay(in, ObdPageState(in)), "a phone, no adapter: off");
    in.found = true;
    Check(ObdPhoneInWay(in, ObdPageState(in)), "a phone, the adapter found: off");
    in.failed = true;
    Check(ObdPhoneInWay(in, ObdPageState(in)), "a phone come after the tries: off");
    in.failed = false;
    in.want = true;
    Check(!ObdPhoneInWay(in, ObdPageState(in)), "the adapter chosen in the Bluetooth's settings: the phone being let go");
    in.want = false;
    in.find = OBF_SEARCH;
    Check(!ObdPhoneInWay(in, ObdPageState(in)), "the search: its \"Отмена\" on");
    in.find = OBF_NONE;
    in.up = false;
    Check(!ObdPhoneInWay(in, ObdPageState(in)), "Bluetooth off: said by its own words");
}

int main()
{
    TestNames();
    TestPick();
    TestState();
    TestPairing();
    TestPhone();
    printf("test_obdpage: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

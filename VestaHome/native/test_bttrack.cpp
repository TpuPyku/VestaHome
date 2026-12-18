// bttrack.h: the phone's music on the screens - a song told or not (VL14 2026-12-18: "Not Provided"), the phone's name.
#include "bttrack.h"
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

static BtState Phone(const char* title, int av)
{
    BtState bt;
    memset(&bt, 0, sizeof(bt));
    strcpy(bt.title, title);
    bt.av = av;
    return bt;
}

static void TestTitle()
{
    Check(BtTitleReal("Brick by Boring Brick"), "a song's name - real");
    Check(!BtTitleReal(""), "none - not real");
    Check(!BtTitleReal("Not Provided"), "Android's \"Not Provided\" - not real");
    Check(BtTitleReal("Not Provided Yet"), "a song that only starts so - real");
    Check(BtTitleReal("N"), "one letter - real");
}

static void TestShown()
{
    Check(BtMusicShown(Phone("Celebration Song", 1)), "a song told, the stream not live - shown");
    Check(BtMusicShown(Phone("", 2)), "no song, the stream live - shown (VL14)");
    Check(BtMusicShown(Phone("Not Provided", 2)), "\"Not Provided\", the stream live - shown");
    Check(!BtMusicShown(Phone("Not Provided", 1)), "\"Not Provided\", the stream idle - not shown");
    Check(!BtMusicShown(Phone("", 1)), "nothing told, the stream idle - not shown");
    Check(!BtMusicShown(Phone("", 0)), "no phone - not shown");
    Check(!BtMusicShown(Phone("", -1)), "nothing known yet - not shown");
    Check(!BtMusicShown(Phone("", 3)), "an unknown state - not shown");
}

static void TestName()
{
    BtState bt = Phone("", 2);
    Check(strcmp(BtPhoneName(bt), "") == 0, "nothing known - none");
    strcpy(bt.devAddr, "A4:E2:87:98:D6:9F");
    bt.paired = 3;
    strcpy(bt.pairedAddr[0], "00:11:22:33:44:55");
    strcpy(bt.pairedName[0], "Other");
    strcpy(bt.pairedAddr[1], "A4:E2:87:98:D6:9F");
    strcpy(bt.pairedName[1], "Redmi");
    strcpy(bt.pairedAddr[2], "A4:E2:87:98:D6:90");
    strcpy(bt.pairedName[2], "Near");
    Check(strcmp(BtPhoneName(bt), "Redmi") == 0, "no name told - the paired list's for its address");
    strcpy(bt.devName, "Pixel");
    Check(strcmp(BtPhoneName(bt), "Pixel") == 0, "its name told - that one");
    bt.devName[0] = 0;
    bt.paired = 1;
    Check(strcmp(BtPhoneName(bt), "") == 0, "its address past the list's count - none");
    bt.paired = BT_PAIRED + 5;
    strcpy(bt.pairedAddr[BT_PAIRED - 1], "A4:E2:87:98:D6:9F");
    strcpy(bt.pairedName[BT_PAIRED - 1], "Last");
    strcpy(bt.pairedAddr[1], "-");
    Check(strcmp(BtPhoneName(bt), "Last") == 0, "a count past the list - its last slot still looked at");
    strcpy(bt.pairedAddr[BT_PAIRED - 1], "-");
    strcpy(bt.pairedName[0], "A4:E2:87:98:D6:9F");   // (the memory just past the list's addresses: not looked at;
    strcpy(bt.title, "Song");                        // past its names - the title: told if it were)
    Check(strcmp(BtPhoneName(bt), "") == 0, "a count past the list - nothing past its last slot");
    strcpy(bt.pairedAddr[0], "A4:E2:87:98:D6:9F");
    strcpy(bt.pairedName[0], "First");
    Check(strcmp(BtPhoneName(bt), "First") == 0, "its address in the first slot - that one");
    bt.devAddr[0] = 0;
    strcpy(bt.pairedAddr[0], "");
    Check(strcmp(BtPhoneName(bt), "") == 0, "no address - none, an empty slot not matched");
}

int main()
{
    TestTitle();
    TestShown();
    TestName();
    printf("test_bttrack: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

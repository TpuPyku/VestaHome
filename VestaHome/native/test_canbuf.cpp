// test_canbuf.cpp - canbuf.h: put while there is room, take all at once
#include <stdio.h>
#include <string.h>
#include "canbuf.h"

static int s_fail, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_fail++;
        printf("FAIL: %s\n", what);
    }
}

static CanBuf s_b;
static char   s_out[kCanBufMax];

int main()
{
    Check(CanBufTake(&s_b, s_out) == 0, "empty: nothing taken");
    Check(CanBufPut(&s_b, "@,12,*1A", 8) && CanBufPut(&s_b, "\r\n", 2) && s_b.n == 10, "put: two pieces");
    Check(CanBufTake(&s_b, s_out) == 10 && !memcmp(s_out, "@,12,*1A\r\n", 10), "take: all, in order");
    Check(s_b.n == 0 && CanBufTake(&s_b, s_out) == 0, "take: the buffer empty after");
    Check(CanBufPut(&s_b, "", 0) && s_b.n == 0 && s_b.lost == 0, "put: nothing - nothing");

    static char big[kCanBufMax];
    memset(big, 'x', sizeof(big));
    Check(CanBufPut(&s_b, big, kCanBufMax - 3) && s_b.n == kCanBufMax - 3, "put: almost full");
    Check(!CanBufPut(&s_b, "abcd", 4) && s_b.n == kCanBufMax - 3 && s_b.lost == 4, "no room for all: none put, lost");
    Check(CanBufPut(&s_b, "abc", 3) && s_b.n == kCanBufMax && s_b.lost == 4, "the last bytes of room: put");
    Check(!CanBufPut(&s_b, "d", 1) && s_b.lost == 5, "full: lost counted on");
    Check(CanBufTake(&s_b, s_out) == kCanBufMax && !memcmp(s_out + kCanBufMax - 3, "abc", 3) && s_b.n == 0,
          "take: the full buffer");
    Check(CanBufPut(&s_b, "e", 1) && s_b.n == 1 && s_b.lost == 5, "room again after the take; lost kept");

    printf("%d checks, %d failed\n", s_checks, s_fail);
    return s_fail;
}

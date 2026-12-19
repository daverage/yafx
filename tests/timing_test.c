/* SPDX-License-Identifier: GPL-3.0-only
 * firmware/px_timing.h: the block-time histogram and its percentiles. */
#include <stdio.h>
#include "../firmware/px_timing.h"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
int main(void)
{
    CHECK(pt_pctl(500) == 0, "empty: 0");
    for (int i = 0; i < 1000; i++) pt_add(10u + (uint32_t)(i % 10));            /* 10..19 % */
    pt_add(70); pt_add(300);
    CHECK(pt_n == 1002 && pt_max == 300, "count %u max %u", (unsigned)pt_n, (unsigned)pt_max);
    CHECK(pt_pctl(500) == 20 && pt_pctl(990) == 20, "p50 %u p99 %u", (unsigned)pt_pctl(500), (unsigned)pt_pctl(990));
    CHECK(pt_pctl(999) == 75, "p99.9 over 1002 blocks needs 1001: the 70 %% block's bin (%u)", (unsigned)pt_pctl(999));
    CHECK(pt_pctl(1000) == 300, "the maximum is the last (%u)", (unsigned)pt_pctl(1000));
    pt_reset(); CHECK(pt_n == 0 && pt_max == 0 && pt_pctl(500) == 0, "reset");
    printf("%s timing_test\n", bad ? "FAIL" : "OK"); return bad != 0;
}

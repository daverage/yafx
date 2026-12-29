/* SPDX-License-Identifier: GPL-3.0-only
 * CLOCK SPEED (firmware/px_clock.h): when a start runs at 396 MHz, and when it goes back to 360. */
#include <stdio.h>
#include "../firmware/px_clock.h"
static int n, bad;
static void ok(int c, const char *s) { n++; if (!c) { bad++; printf("FAIL %s\n", s); } }
int main(void)
{
    clk_rec_t r = {0x12345678u, 77u, 9u, 5u};            /* power-on: the RAM is anything */
    ok(clk_decide(&r, 1, 1, 0, 0, 1u) == 1 && !r.bad, "power-on: 396");
    ok(clk_decide(&r, 1, 1, 0, 0, 1u) == 1 && !r.bad, "a quick off and on that keeps the RAM: still 396");
    ok(clk_decide(&r, 1, 1, 0, 0, 0x40u) == 1 && !r.bad, "a restart after an update: 396");
    ok(clk_decide(&r, 0, 1, 0, 0, 1u) == 0 && !r.bad, "the setting off: 360");
    ok(clk_decide(&r, 1, 1, 0, 1, 0x40u) == 1 && !r.bad, "a crash at 360 says nothing about 396");
    ok(clk_decide(&r, 1, 0, 0, 1, 1u) == 0 && !r.bad, "the supply levels not right: 360");
    ok(clk_decide(&r, 1, 1, 1, 1, 1u) == 0 && !r.bad, "the last start did not finish: 360 this time");
    ok(clk_decide(&r, 1, 1, 0, 1, 1u) == 1, "then 396 again");
    ok(clk_decide(&r, 1, 1, 0, 2, 0x40u) == 0 && r.bad, "a crash at 396: 360, marked");
    ok(clk_decide(&r, 1, 1, 0, 2, 0x40u) == 0 && r.bad, "still marked until the setting is saved");
    r.bad = 0;
    ok(clk_decide(&r, 0, 1, 0, 2, 0x40u) == 0 && !r.bad, "saved as 360: 360");
    ok(clk_decide(&r, 1, 1, 0, 2, 0x40u) == 1, "chosen again: 396");
    ok(clk_decide(&r, 1, 1, 0, 2, CLK_RST_WDT) == 0 && r.bad, "a watchdog reset at 396: 360, marked");
    r.bad = 0; r.fast = 0;                               /* saved, chosen again, restarted by an update (clk_drop): the chip may still show the watchdog bit */
    ok(clk_decide(&r, 1, 1, 0, 2, 0x44u) == 1 && !r.bad, "an old watchdog bit after a restart on purpose: 396");
    r.magic = 0x5A5A5A5Au;
    ok(clk_decide(&r, 1, 1, 0, 2, CLK_RST_WDT) == 0 && r.bad, "a watchdog reset that lost the record: 360, marked");
    r.magic = 0x5A5A5A5Au;
    ok(clk_decide(&r, 0, 1, 0, 2, CLK_RST_WDT) == 0 && !r.bad, "the same with the setting at 360: nothing to mark");
    r.magic = 0x5A5A5A5Au;
    ok(clk_decide(&r, 1, 1, 0, 7, 1u) == 1 && !r.bad, "power-on with an old crash count: 396");
    printf("clock_test: %d checks, %d failed\n", n, bad);
    return bad != 0;
}

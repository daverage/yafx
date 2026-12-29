/* SPDX-License-Identifier: GPL-3.0-only
 * YAFX: the CLOCK SPEED setting (GLOBAL): 396 MHz, or the stock 360. As delivered 396 on a BlackBox, 360 on a Pocket X; read once, at the start.
 * 396 needs M-VAVE's supply levels (openpocket.c op_supply_stock: 1.38 V / 1.60 V): without them, or when the last start did not finish, it is 360.
 * Recovery: a crash or a watchdog reset at 396 starts the pedal at 360 and switches the setting off (saved once the start has proved good); the second
 * core failing at 396 brings the clock down at once. The first part is plain C, for tests/clock_test.c and the simulators. */
#pragma once
#include <stdint.h>
#define CLK_FAST_MULT 297u                             /* 24 MHz / 12 x 297 x 2/3 = 396 MHz */
#define ST_CLK_OFF 8u                                  /* st_cfg.lights bit 3: 1 = 360 MHz (stored as "not as delivered": px_store.h CLK_MODEL_OFF) */
#define ED_CLK_SENT 16u                                /* ED_GLOBAL's lights byte: it carries bit 3 (an older page's does not: kept) */
static uint8_t clk_fast;                               /* running at 396 now */
static uint8_t clk_fell;                               /* the pedal went back to 360 by itself, since power-on */

#define CLK_MAGIC 0x36393343u
typedef struct { uint32_t magic, fast, crashes, bad; } clk_rec_t;   /* .noinit: how the last start ran; bad: unstable at 396, not yet in the saved setting */
#define CLK_RST_WDT 4u                                 /* the reset source's watchdog bit */

/* at the start: 1 for 396. want: the setting; supply: its levels read back right; failed: the last start did not finish; crashes: the crash record's
 * count; rst: the reset source. A quick off and on, which can keep the RAM, is neither a crash nor a watchdog: it changes nothing.
 * The watchdog bit was seen both gone and still there after a later soft restart: every restart on purpose goes through clk_drop, which clears
 * fast, so an old bit is not held against 396. A watchdog reset can lose the RAM: with no record, the bit alone counts when 396 is the setting. */
static int clk_decide(clk_rec_t *r, int want, int supply, int failed, uint32_t crashes, uint32_t rst)
{
    if (r->magic != CLK_MAGIC || r->fast > 1u || r->bad > 1u) {
        r->magic = CLK_MAGIC; r->bad = 0; r->crashes = crashes;
        r->fast = want && (rst & CLK_RST_WDT);         /* taken as a run at 396 */
    }
    if (r->fast && (r->crashes != crashes || (rst & CLK_RST_WDT))) r->bad = 1;
    r->crashes = crashes;
    r->fast = want && supply && !failed && !r->bad;
    return (int)r->fast;
}

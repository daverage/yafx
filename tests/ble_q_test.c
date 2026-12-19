/* SPDX-License-Identifier: GPL-3.0-or-later
 * The Bluetooth MIDI input queue (firmware/px_ble_q.h): a burst beyond its 32 entries, FIFO order, the drop and peak counts, recovery. */
#include <stdio.h>
#include "../firmware/px_ble_q.h"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
int main(void)
{
    int acc = 0;
    for (uint32_t i = 0; i < 40; i++) acc += px_ble_push(0xB000u + i);
    CHECK(acc == 32 && bt_drop == 8 && bt_peak == 32, "a burst of 40: %d kept, %u dropped, peak %u", acc, (unsigned)bt_drop, (unsigned)bt_peak);
    uint32_t p; int n = 0, order = 1;
    for (; px_ble_pop(&p); n++) if (p != 0xB000u + (uint32_t)n) order = 0;
    CHECK(n == 32 && order, "the first 32 come out in order (%d, order %d)", n, order);
    CHECK(!px_ble_pop(&p), "empty after the drain");
    for (uint32_t i = 0; i < 5; i++) CHECK(px_ble_push(0xC000u + i), "accepts again after the drain");
    n = 0; order = 1; for (; px_ble_pop(&p); n++) if (p != 0xC000u + (uint32_t)n) order = 0;
    CHECK(n == 5 && order && bt_drop == 8 && bt_peak == 32, "recovery: 5 more in order, drops stay 8, peak stays 32");
    /* the counters survive an index wrap */
    bt_w = bt_r = 0xFFFFFFF0u;
    acc = 0; for (uint32_t i = 0; i < 40; i++) acc += px_ble_push(i);
    CHECK(acc == 32 && bt_drop == 16, "across the index wrap: %d kept, %u dropped", acc, (unsigned)bt_drop);
    printf("%s ble_q_test\n", bad ? "FAIL" : "OK");
    return bad != 0;
}

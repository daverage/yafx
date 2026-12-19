/* SPDX-License-Identifier: GPL-3.0-or-later
 * The Bluetooth MIDI input queue (px_ble.h): one producer (the BLE interrupts), one consumer (the main loop). A message that arrives
 * with all BTQ entries taken is dropped and counted (bt_drop), and the fullest the queue has been is kept (bt_peak): bounded work in
 * the interrupt, one increment and one compare. Its own header so the host can test the order, the counts and the recovery. */
#pragma once
#include <stdint.h>
#ifndef RING_PUBLISH
#define RING_PUBLISH() ((void)0)
#endif
#define BTQ 32u
static uint32_t bt_in_q[BTQ];
static volatile uint32_t bt_w, bt_r;
static volatile uint32_t bt_drop;                  /* messages lost to a full queue since boot (saturates) */
static volatile uint8_t bt_peak;                   /* the most entries waiting at once */
static int px_ble_push(uint32_t pkt)               /* the interrupt side; 0 if full */
{
    const uint32_t used = bt_w - bt_r;
    if (used >= BTQ) { if (bt_drop != 0xFFFFFFFFu) bt_drop++; return 0; }
    bt_in_q[bt_w % BTQ] = pkt;
    RING_PUBLISH();
    bt_w++;
    if (used + 1u > bt_peak) bt_peak = (uint8_t)(used + 1u);
    return 1;
}
static int px_ble_pop(uint32_t *pkt)               /* main loop */
{
    if (bt_r == bt_w) return 0;
    RING_PUBLISH();
    *pkt = bt_in_q[bt_r % BTQ];
    RING_PUBLISH();
    bt_r++;
    return 1;
}

/* SPDX-License-Identifier: GPL-3.0-only
 * YAFX — the web editor over Bluetooth LE MIDI (px_ble.h, px_editor.h; docs/EDITOR-PROTOCOL.md "Over Bluetooth").
 *
 * The editor's frames are SysEx, and BLE-MIDI carries SysEx, so the link needs no service of its own: the stack
 * (third_party/optimist_ble ble_midi.c) turns the notifications into USB-MIDI event packets and back. This file is what
 * sits behind it, two single-producer single-consumer paths, with no hardware in it so the host can test it:
 *   in   bed_in(pkt)          the BLE interrupt: one event packet; the SysEx bytes between F0 and F7 are collected into
 *                             one frame (as usb.c's sx_frame), only when it begins with the editor's header 7D 4F 50.
 *                             Anything else (the update loader's frames, other devices' SysEx) is dropped here: the
 *                             firmware update is never reachable over Bluetooth.
 *   out  bed_send(p, n)       the main loop: one F0..F7 message as event packets in a ring; the stack takes them with
 *                             bed_peek / bed_pop in the next connection events. A message that does not fit whole is
 *                             dropped whole and counted (bed_drop): the editor asks again.
 * The including file provides RING_PUBLISH (optional), BED_NOW (the millisecond), bed_conn (a central is connected). */
#pragma once
#include <stdint.h>
#ifndef RING_PUBLISH
#define RING_PUBLISH() ((void)0)
#endif
#define BED_FRAME_MAX 640u                          /* as usb.c's sx_frame */
#define BED_OUTQ 1024u                              /* event packets: 3 octets each, so 3 KB; the longest reply is under 1 KB, and a state push can follow it */
static uint8_t bed_frame[BED_FRAME_MAX];
static volatile uint32_t bed_frame_len;
static volatile uint8_t bed_ready;                  /* a whole frame waits for the main loop */
static uint32_t bed_pos;
static uint8_t bed_open, bed_collect;
static uint32_t bed_out_q[BED_OUTQ];
static volatile uint32_t bed_w, bed_r;
static volatile uint32_t bed_drop;                  /* replies and pushes lost to a full ring or no listener since boot (saturates) */
static volatile uint32_t bed_frames;                /* editor frames taken in since boot */

static void bed_byte(uint8_t b)
{
    if (b == 0xF0u) { bed_pos = 0; bed_open = 1; bed_collect = !bed_ready; return; }
    if (b == 0xF7u) {
        if (bed_open && bed_collect && bed_pos >= 4u && bed_frame[0] == 0x7Du && bed_frame[1] == 0x4Fu && bed_frame[2] == 0x50u) {
            bed_frame_len = bed_pos;
            RING_PUBLISH();                         /* the length before the flag */
            bed_ready = 1;
            bed_frames++;
        }
        bed_open = 0;
        return;
    }
    if (!bed_open) return;
    if (b & 0x80u) { bed_open = 0; return; }        /* another status cuts a SysEx short */
    if (!bed_collect) return;
    if (bed_pos < BED_FRAME_MAX) bed_frame[bed_pos++] = b; else bed_collect = 0;
    if (bed_pos == 3u && !(bed_frame[0] == 0x7Du && bed_frame[1] == 0x4Fu && bed_frame[2] == 0x50u)) bed_collect = 0;   /* not the editor's: not kept */
}
/* the interrupt: one USB-MIDI event packet (cable/code octet, then up to three data octets); only SysEx (CIN 4..7) is ours */
static void bed_in(uint32_t pkt)
{
    static const uint8_t len[4] = {3, 1, 2, 3};     /* CIN 4: three octets follow; 5: one; 6: two; 7: three */
    const uint32_t cin = pkt & 15u;
    if (cin < 4u || cin > 7u) return;
    for (uint32_t i = 0; i < len[cin - 4u]; i++) bed_byte((uint8_t)(pkt >> (8u + 8u * i)));
}
static int bed_get(const uint8_t **p, uint32_t *n)  /* main loop */
{
    if (!bed_ready) return 0;
    RING_PUBLISH();
    *p = bed_frame;
    *n = bed_frame_len;
    return 1;
}
static void bed_done(void) { RING_PUBLISH(); bed_ready = 0; }

static int bed_send(const uint8_t *p, uint32_t n)   /* main loop: F0..F7; 0 sent, -1 dropped whole */
{
    const uint32_t need = (n + 2u) / 3u;
    if (!bed_conn || n < 2u || BED_OUTQ - (bed_w - bed_r) < need) { if (bed_drop != 0xFFFFFFFFu) bed_drop++; return -1; }
    uint32_t w = bed_w;
    for (uint32_t i = 0; i < n; ) {
        const uint32_t k = n - i >= 3u ? 3u : n - i;
        const uint32_t cin = k == 3u && i + 3u < n ? 4u : k == 3u ? 7u : 4u + k;   /* 4 continues; 5 / 6 / 7 end (as usb.c's ota_wire_send) */
        bed_out_q[w % BED_OUTQ] = cin | (uint32_t)p[i] << 8 | (k > 1u ? (uint32_t)p[i + 1] << 16 : 0u) | (k > 2u ? (uint32_t)p[i + 2] << 24 : 0u);
        w++;
        i += k;
    }
    RING_PUBLISH();                                 /* the packets before the index */
    bed_w = w;
    return 0;
}
static int bed_peek(uint32_t *pkt, uint32_t *t_ms) /* the stack: the next packet, not yet taken */
{
    if (bed_r == bed_w) return 0;
    RING_PUBLISH();
    *pkt = bed_out_q[bed_r % BED_OUTQ];
    *t_ms = BED_NOW();
    return 1;
}
static void bed_pop(void) { if (bed_r != bed_w) { RING_PUBLISH(); bed_r++; } }
static void bed_reset(void)                         /* the link went away: nothing half-sent is left for the next one */
{
    bed_open = 0;
    bed_r = bed_w;
}

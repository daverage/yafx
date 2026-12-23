/* SPDX-License-Identifier: GPL-3.0-only
 * YAFX — Bluetooth LE MIDI (OP_BLE alpha; docs/research/BLUETOOTH-ROUTES.md): Program / Control Change in, and the web editor's SysEx both ways (px_ble_ed.h).
 *
 * The stack is Optimist's, pinned with a YAFX Device Information extension in third_party/optimist_ble (its README: the commit, the rules). This file is
 * the glue, after Optimist's io/midi/midi_ble.c, cut to what the first milestone needs:
 *   - Program Change and Control Change reach px_midi_in exactly as USB's do (px_midi_io.h). The only thing sent is the editor's
 *     replies (px_ble_ed.h, from px_editor.h); no pairing (BLE_SMP_LEGACY 0), no central role.
 *   - The radio's calibration: stock's VM records 106 / 107 / 108 / 187, read in place (ble_vm.c, flash reads only).
 *     Optimist's candidates are the FM-1's (0x0E8000); on our pedals that offset is the update loader's staging area,
 *     so the reader answers only for the first candidate and reads our pedals' stock VM there (BT_VM_AREA, from the
 *     flash map in docs/HARDWARE-HANDBOOK.md). No complete set: the radio is never started (Optimist's rule: nothing
 *     is transmitted uncalibrated). A Pocket X whose VM the install overwrote shows BT NO CAL.
 *   - Started once at boot, before the second core and before any interrupt is on (stock and Optimist start it before
 *     the audio too; Optimist holds the second core while the start-up program runs, after CPU1 faults in BLE builds).
 *   - The boot guard (openpocket.c guard): a boot after one that did not reach OP_BOOT_OK_MS leaves the radio off.
 *   - The radio's interrupts at priority 2 (ble_hw_wl82.c), below the audio (3) and TIMER5 (4).
 * Bluetooth is off by default and is applied at boot from the saved MIDI setting.
 */
#pragma once
#define BLE_DEVICE_NAME "YAFX-"                    /* "YAFX-XXXX", XXXX from the address (ble_cfg.h) */
#define BLE_MANUFACTURER_NAME FELUCCA_USB_MANUFACTURER
#include "ble_stack.c"                             /* third_party/optimist_ble/firmware/src/ble (build.sh OP_BLE=1) */
#include "ble_vm.c"

#ifndef BT_VM_AREA
#define BT_VM_AREA 0xBD000u                        /* stock VM on a BlackBox: found here by the scan (4 KB, BTIF follows at 0xBE000, as on an FM-1) */
#endif
enum { BT_OFF, BT_ON, BT_NO_CAL, BT_SKIPPED };     /* bt_state: what this boot did */
static uint8_t bt_state, bt_conn;
#include "px_ble_q.h"                             /* the input queue: one producer (the BLE interrupts), one consumer (the main loop); drops are counted */
#define bed_conn bt_conn
#define BED_NOW() ms_now()
#include "px_ble_ed.h"                             /* the web editor's SysEx over this link (both ways) */

/* out: the editor's replies and pushes (px_ble_ed.h); nothing else is sent */
BLE_API int ble_app_midi_peek(uint32_t *pkt, uint32_t *t_ms) { return bed_peek(pkt, t_ms); }
BLE_API void ble_app_midi_pop(void) { bed_pop(); }
BLE_API void ble_app_state(void) { bt_conn = (uint8_t)ble_connected(); if (!bt_conn) bed_reset(); }
BLE_API void ble_app_midi_in(uint32_t pkt, uint16_t ts, uint16_t last_ts)
{
    (void)ts; (void)last_ts;
    const uint32_t cin = pkt & 15u;
    if (cin >= 4u && cin <= 7u) { bed_in(pkt); return; }   /* SysEx: the editor's frames only (px_ble_ed.h drops anything else) */
    if (cin != 0xBu && cin != 0xCu) return;       /* Control Change, Program Change: what the pedal answers */
    px_ble_push(pkt);
}

static int bt_vm_rd(void *ctx, uint32_t off, uint8_t *dst, uint32_t n)
{
    (void)ctx;
    if (off < BLE_VM_HW || off + n > BLE_VM_HW + BLE_VM_HW_SIZE) return -1;   /* the other candidates: none here */
    return ota_fread(off - BLE_VM_HW + BT_VM_AREA, dst, n) ? -1 : 0;
}

static void px_ble_diag(const struct ble_vm_info *s);
static void px_ble_boot(uint32_t boot_failed)      /* app_main, first thing: interrupts off, the second core not started */
{
    struct ble_vm_info seen;
    struct ble_rf_trims vm, use;
    static uint8_t copy[BLE_RF_COPY_SIZE];         /* (no copy kept yet: zero, so the VM's set or none) */
    uint8_t a[6];
    int save;
    const int complete = ble_vm_scan(bt_vm_rd, 0, &seen, &vm, 0, 0);
    const int src = ble_rf_choose(complete, &vm, seen.area, copy, &use, &save);
    px_ble_diag(&seen);
    if (!px_bt_on) { bt_state = BT_OFF; return; }  /* the setting (MIDI page, off by default): nothing touched, as a release */
    ble_hw_wl82_attach();                          /* the two vectors, masked: no BLE / RF register written */
    if (src == BLE_RF_NONE) { bt_state = BT_NO_CAL; return; }
    if (!ble_boot_radio(1, boot_failed, 1)) { bt_state = BT_SKIPPED; return; }
    /* the supplies at M-VAVE's own levels before the radio (fm1_sys.h: at the boot loader's 3 / 11, under load some units
     * read flash and SRAM wrong). With the radio on at 3 / 11: bus errors and core 2 lost at the first audio blocks, every
     * boot (2026-12-13). Only with BLUETOOTH on: off keeps the release's levels (v33). */
    fm1_vdc14_raise(7u);
    fm1_sysvdd_raise(15u);
    fm1_wdt_feed();
    fm1_ble_step(FM1_BLE_STEP_STACK_INIT);
    const uint8_t rnd = ble_hw_addr(a);
    ble_init(a, rnd);
    ble_hw_wl82_start(&use);                       /* the radio and the baseband */
    fm1_ble_step(FM1_BLE_STEP_STARTED);
    fm1_wdt_feed();
    ble_enable(1);                                 /* advertising */
    fm1_ble_step(FM1_BLE_STEP_RUNNING);            /* its interrupts stay held: px_ble_go, after audio_start. Not here:
                                                      ota_fread's irq_restore is a bare sti, so the boot's flash reads (the
                                                      preset store, ST_PRESET) would let them in early (crash at 1074 ms) */
    bt_state = BT_ON;
}
static uint32_t bt_go_ms;                          /* when the radio's interrupts were let go (the DSP hold waits 400 ms after) */
static void px_ble_go(void) { if (bt_state == BT_ON) { fm1_ble_irqs_hold(0); bt_go_ms = ms_now(); } }
static char bt_diag[64];                           /* test image: what the calibration scan saw */
static void bt_hex(char **p, uint32_t v, int n) { while (n--) *(*p)++ = "0123456789ABCDEF"[(v >> (n * 4)) & 15u]; }
static void px_ble_diag(const struct ble_vm_info *s)
{
    char *p = bt_diag;
    *p++ = 'A'; bt_hex(&p, s->area, 5); *p++ = ' '; *p++ = 'H'; bt_hex(&p, s->have, 1);
    *p++ = ' '; *p++ = 'N'; bt_hex(&p, s->nrec, 3); *p++ = s->ok187 ? '+' : '-'; *p++ = s->read_err ? 'E' : ' ';
    *p++ = 'V';                                    /* every 4 KB sector from 0xA3000 starting with the VM magic */
    for (uint32_t o = 0xA3000u, k = 0; o < 0x100000u && k < 4; o += 0x1000u) {
        uint8_t m[4];
        if (ota_fread(o, m, 4) == 0 && m[0] == 0x55 && m[1] == 0xAA && m[2] == 0xAA && m[3] == 0x55) {
            *p++ = ' '; bt_hex(&p, o >> 12, 3); k++;
        }
    }
    *p = 0;
}
static void px_ble_status(char *l, uint8_t want)   /* the MIDI page's line under the rows */
{
    const int on = bt_state == BT_ON;
    if (want && bt_state == BT_NO_CAL) b_str(l, "BT: NO RADIO CALIBRATION");
    else if (want && bt_state == BT_SKIPPED) b_str(l, "BT: OFF AFTER A FAILED START");
    else if ((int)want != on) b_str(l, "BT: SWITCH OFF AND ON TO APPLY");
    else if (on && bt_drop) {                      /* messages lost to a full queue: shown so a burst is not silent */
        b_str(l, bt_conn ? "BT: CONNECTED, LOST " : "BT: WAITING, LOST "); b_num(l, bt_drop > 999u ? 999u : bt_drop);
    }
    else if (on) b_str(l, bt_conn ? "BT: CONNECTED" : "BT: WAITING (YAFX-XXXX)");
}
static const char *px_ble_text(void)               /* the boot screen */
{
    switch (bt_state) {
    case BT_ON: return "BT ON (YAFX-XXXX)";
    case BT_NO_CAL: return bt_diag;
    case BT_SKIPPED: return "BT OFF: LAST START FAILED";
    default: return "BT OFF";
    }
}

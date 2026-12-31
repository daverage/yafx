/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — musical MIDI over USB: the glue between usb.c's rings and the pedal (docs/MIDI.md).
 *
 * usb.c (felucca-bsp, unchanged) puts the channel voice messages and the clock / transport bytes of the host into
 * midi_in_q (4-byte USB-MIDI event packets, with the millisecond they arrived) and sends what is put in midi_out_q.
 * SysEx never takes this road: it goes to the update code (ota.c) and the editor (px_editor.h) only.
 * The including file provides px_midi.h, usb.c's rings, PRESET, cur_preset, load_preset, master_vol, ui_mode / ui_item /
 * ui_nitems (ui.h), st_midi, st_usb and st_commit (px_store.h), and ms_now.
 *
 * The ring must be emptied: usb.c leaves the host's USB packet unread (NAK) while the ring is nearly full, and the
 * editor's and installer's SysEx come in the same packets. Nothing drained it before this file.
 */
#pragma once

static px_midi_tx_t mid_tx;

static void midi_persist(void)                  /* the page's HOME: save the settings (the sound is not touched) */
{
    st_midi = px_midi_cfg_pack(&mid_cfg);
    st_cfg.ra_in = px_ra_in; st_cfg.ra_out = px_ra_out;     /* v110: the reamp levels */
    st_usb = (uint8_t)((st_usb & ~1u) | (px_ua_on & 1u));   /* v42: USB AUDIO (px_usb.h then presents the device anew) */
#if OP_BLE
    st_usb = (uint8_t)((st_usb & ~2u) | (uint8_t)((px_bt_on & 1u) << 1));   /* BLUETOOTH, read at the next boot */
#endif
    ui_note("SAVING...", UI_TXT, UI_BG);
    if (!st_ok || st_commit()) {                /* not written: say so (the settings stay in RAM until the next save) */
        ui_note("NOT SAVED", UI_TXT, UI_ALERT);
        for (int i = 0; i < 7; i++) { fm1_wdt_feed(); fm1_delay_ms(100); }
    }
}


/* one received event packet, from either road; *touched: the sound changed */
static void px_midi_in(uint32_t pkt, int free_ui, int *touched)
{
    px_midi_msg_t m = px_midi_decode(&mid_cfg, pkt);
    if (m.type == PXM_IGNORE) return;
    mid_last[0] = m.type; mid_last[1] = m.d1; mid_last[2] = m.d2;
    if (m.type == PXM_PC) {
        if (free_ui && m.d1 < px_preset_count()) {
            cur_preset = m.d1;
            load_preset(cur_preset);
            if (ui_mode == M_EDIT) ui_mode = M_BLOCK;
            if ((int)ui_item >= ui_nitems()) ui_item = 0;
            *touched = 1;
        }
    } else {
        uint32_t mv = master_vol;
        int mset = 0;
        const int scene = px_midi_scene(m.d1, m.d2);
        if (free_ui && scene >= 0) {
            const uint8_t was = ui_scene;
            ui_scene_select((unsigned)scene);          /* (ui.h: nothing without scenes, or past the number in use) */
            if (ui_scene != was) *touched = 1;
        } else if (free_ui && px_midi_cc_apply(&PRESET, m.d1, m.d2, &mv, &mset)) *touched = 1;
        else if (mset) master_vol = mv;
    }
}

/* every main-loop pass */
static void px_midi_service(void)
{
    /* the sound may be changed from the host only while the pedal is on a normal page */
    int free_ui = ui_mode != M_SAVE && ui_mode != M_TUNER && ui_mode != M_MOVE && ui_mode != M_MIDI;
    int touched = 0;
    mid_usb_up = (uint8_t)usb_midi_out_ready();
    while (mi_r != mi_w) {                      /* usb.c's timer interrupt is the only writer */
        const uint32_t pkt = midi_in_q[mi_r % MQ];
        RING_PUBLISH();
        mi_r++;
        px_midi_in(pkt, free_ui, &touched);
    }
#if OP_BLE
    for (uint32_t pkt; px_ble_pop(&pkt); ) px_midi_in(pkt, free_ui, &touched);   /* Bluetooth MIDI: as USB's */
#endif
    if (midi_in_overflow && mi_r == mi_w) midi_in_overflow = 0;   /* usb.c stopped queueing on overflow: start over */
    if (touched) px_midi_tx_sync(&mid_tx, &PRESET, cur_preset);   /* what the host sent is not sent back */
    if (!usb_midi_out_ready()) { px_midi_tx_sync(&mid_tx, &PRESET, cur_preset); return; }
    while (midi_out_room()) {
        uint32_t pkt = px_midi_tx_next(&mid_tx, &mid_cfg, &PRESET, cur_preset);
        if (!pkt) break;
        midi_out_try(pkt);
    }
}

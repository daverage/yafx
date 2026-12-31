/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — the web editor's protocol (docs/EDITOR-PROTOCOL.md): SysEx F0 7D 4F 50 cmd args.. F7.
 *
 * The editor edits PRESET, the very sound the pedal's screen shows and the engine plays (audio_poll applies any change,
 * ui_render redraws what changed), and the 52 slots of the store (px_store.h). Frames come through usb.c's sx_frame
 * (ota_frame_get), replies leave through ota_wire_send, as the FM-1 editor (felucca's editor.c) does; ed_service runs
 * before ota_service, which would take any frame.
 * While watched, a change made on the pedal (knob, buttons, footswitches) is pushed as a STATE frame; a change the
 * editor made itself is not echoed back.
 * The including file provides: PRESET, cur_preset, load_preset, ui_blk / ui_mode / ui_item (ui.h), st_gen, the
 * store (px_store.h), BLK_COL (ui_colors.h), ota_frame_get / ota_frame_done / ota_wire_send, ms_now, OP_VERSION,
 * FELUCCA_ID_PTR, ed_load / ed_flags (the DSP load for PING); (v42) px_ua_on (px_midi.h), st_usb, and with
 * OP_UAUDIO ed_ua_stat(k), USB audio's state (k = 0) and its ED_UA_STATS counts (px_uaudio.h); ed_gate(&level, &open), LEVEL's.
 * An image with a log channel also defines ED_DIAG_LINES
 * and ed_diag_line(i, out), which writes line i (at most ED_DIAG_LEN - 1 characters); without them DIAG gets no reply.
 */
#pragma once

#define ED_H0 0x7Du
#define ED_H1 0x4Fu
#define ED_H2 0x50u
#define ED_PROTO 31u                             /* 31: CAB type USER IR and its slots (IR_LIST .. IR_ERASE); 30: SYNTH NOISE (TRAIN 2, GLOBAL's last byte); 29: four scenes; 28: AMP type FROZEN and its numbers (FROZEN); 27: NAM_LIST .. NAM_ERASE, the clock speed (GLOBAL's lights byte, PING's flags); 26: 14 blocks (AMP 10, CAB 11, DELAY 12, REVERB 13): in SET, FOOTSWITCH's first bytes and gestures they are 32..35, as controls 70..93; GLOBAL's face buttons: 0..9, Valve, then them; 25: FOOTSWITCH: a footswitch controls any setting, latching or momentary; GLOBAL with the face buttons' blocks; 24: footswitch actions Path A (11), Path B (14) and, for a gesture, Swap paths (20); 23: each scene has its own effect types (the scene record carries ten types per other scene); 22: parallel routing, six more bytes in the preset; 21: GLOBAL with HUM FILTER; 20: LEVEL (what the gate hears); 19: TRAIN, GLOBAL with the training; 18: v110, USB_AUDIO sets and reports the reamp levels; 17: Momentary Whammy; 11: Valve Level; 10: per-preset valve; 9: v75, GLOBAL (the global settings, TUNER); 8: v75, SHED (the blocks switched off for the load); 7: v75, ten blocks (BST); 6: v70 OpenPocket Synth, no NAM models or IRs (their commands get no reply); 5: v48, FOOTSWITCH; 4: v42, USB_AUDIO; 3: v38, cabinet IRs (IR_LIST .. IR_ERASE); 2: v37, NAM models */
#define ED_NAME_MAX 13u
#define ED_P_SIZE PX_PRESET_BASE_SIZE          /* the name, then per block on, type, 5 settings and its place in the order: v75: 10 blocks, 94 bytes; v70: 9, 86 */
#define ED_UA_STATS 20u                         /* USB_AUDIO's counts after the state (ed_ua_stat 1..20) */
#ifndef ED_STATS
#define ED_STATS 6u                             /* PING's figures after the flags (ed_stat): the Bluetooth test image has 8 */
#endif
typedef char ed_size_check[sizeof(px_preset_t) == ED_P_SIZE + 10u ? 1 : -1];
enum { ED_INFO = 1, ED_CAT_BLOCK, ED_CAT_TYPE, ED_TEXTS, ED_STATE, ED_SET, ED_ORDER, ED_NAME, ED_PUT, ED_SELECT,
       ED_FOCUS, ED_LIST, ED_SLOT_GET, ED_SLOT_PUT, ED_COMMIT, ED_SAVE, ED_WATCH, ED_PING,
       ED_NAM_LIST, ED_NAM_WRITE, ED_NAM_COMMIT, ED_NAM_ERASE, ED_DIAG,   /* 19..22: the user's NAM captures (px_models.h) */
       ED_IR_LIST, ED_IR_WRITE, ED_IR_COMMIT, ED_IR_ERASE,     /* 24..27: the user's cabinet IRs (px_irs.h; v38's, back in protocol 31) */
       ED_USB_AUDIO,                                           /* v42: 28 */
       ED_FOOTSWITCH,                                          /* v48: 29 */
       ED_SHED,                                                /* v75: 30 */
       ED_GLOBAL, ED_TUNER, ED_SCENE                                    /* v75: 31, 32 */
       , ED_TRAIN = 35                                         /* the level training (px_level.h); 34 is not used */
       , ED_LEVEL                                              /* 36: what the gate hears (engine/px_gate_meter.h) */
       , ED_FROZEN                                             /* 37: a frozen amp's numbers (px_frozen.h) */
};

static uint8_t ed_out[1024];
static uint32_t ed_n;
static struct { uint8_t on; uint32_t last_ms, hash, push_ms, chk_ms; } ed_w;   /* chk_ms (RANKED-UPDATES 08): when the state was last hashed for a push */

static void ed_begin(uint32_t cmd)
{
    ed_out[0] = 0xF0; ed_out[1] = ED_H0; ed_out[2] = ED_H1; ed_out[3] = ED_H2; ed_out[4] = (uint8_t)cmd;
    ed_n = 5;
}
/* a full ed_out drops the byte (no diag counter here): every reply fits, the largest (TEXTS, 101 strings of <= 8) under 1 KiB */
static void ed_b(uint32_t v) { if (ed_n < sizeof ed_out - 1u) ed_out[ed_n++] = (uint8_t)(v & 0x7Fu); }
static void ed_str(const char *s, uint32_t max)
{
    for (uint32_t i = 0; s && s[i] && i < max; i++) ed_b((uint8_t)s[i]);
    ed_b(0);
}
#ifndef OP_BLE_ED
#define OP_BLE_ED OP_BLE                               /* the editor also answers over Bluetooth LE MIDI (px_ble_ed.h) */
#endif
#if OP_BLE_ED
static int bed_send(const uint8_t *p, uint32_t n);      /* px_ble_ed.h (included after this file on the pedal) */
static int bed_get(const uint8_t **p, uint32_t *n);
static void bed_done(void);
static uint8_t ed_ble;                                 /* the last frame came over Bluetooth: replies and pushes go back that way */
#endif
static void ed_send(void)
{
    ed_out[ed_n++] = 0xF7;
#if OP_BLE_ED
    if (ed_ble) { bed_send(ed_out, ed_n); return; }
#endif
    ota_wire_send(ed_out, ed_n);
}
static void ed_preset(const px_preset_t *p)
{
    const uint8_t *b = (const uint8_t *)p;
    for (uint32_t i = 0; i < sizeof *p; i++) ed_b(b[i]);
}

#define ED_SCENE_WIRE3 (sizeof(px_scene_base) + 2u * PX_NBLK)   /* G1 (protocol 23): the record, then the types of the two other scenes (0x7F: the patch's) */
#define ED_SCENE_WIRE (ED_SCENE_WIRE3 + sizeof(px_scene_fourth) + PX_NBLK)   /* protocol 29: a patch that has a fourth scene, in use or hidden: its name, the third other sound, its types */
static void ed_scene_sound(const px_scene_sound *s)
{
    px_scene_sound c = *s;
    c.on[0] &= 0x7Fu; c.valve_on &= 1u;
    for (unsigned b = 0; b < PX_NBLK; b++) for (unsigned k = 0; k < PX_NPAR; k++) c.p[b][k] &= 0x7Fu;
    for (unsigned i = 0; i < sizeof c; i++) ed_b(((const uint8_t *)&c)[i]);
}
static void ed_scene_types(const px_scene_sound *s) { for (unsigned b = 0; b < PX_NBLK; b++) ed_b(px_scene_has_types(s) ? px_scene_type(s, b) : 0x7Fu); }
static void ed_scene_record(const px_scene_record *scene)
{
    ed_b(scene->start);                                /* (wire bytes are 7 bit: the type bits ride in bit 7 of the stored form, so they are taken out: ed_scene_sound) */
    if (!scene->start) return;
    for (unsigned r = 0; r < sizeof scene->name / sizeof scene->name[0]; r++) for (unsigned i = 0; i < sizeof scene->name[0]; i++) ed_b((uint8_t)scene->name[r][i]);
    for (unsigned i = 0; i < 2u; i++) ed_scene_sound(&scene->other[i]);
    for (unsigned i = 0; i < 2u; i++) ed_scene_types(&scene->other[i]);
    if (!px_scene_has_fourth(&scene->d)) return;
    for (unsigned i = 0; i < PX_SCENE_NAME; i++) ed_b((uint8_t)scene->d.name[i]);
    ed_scene_sound(&scene->d.sound);
    ed_scene_types(&scene->d.sound);
}

/* a name character from the editor: printable ASCII kept, anything else '?' (preset, rename and scene names alike) */
static char ed_name_char(uint32_t c) { return (char)(c >= 32u && c <= 126u ? c : '?'); }

static int ed_take_scene_name(char *name)      /* a scene's name as received; 0: not a name */
{
    for (unsigned j = 0; j < PX_SCENE_NAME - 1u; j++) {
        const uint8_t c = (uint8_t)name[j];
        if (c < 32u && c) return 0;                  /* (a control character) */
        if (c) name[j] = ed_name_char(c);
    }
    name[PX_SCENE_NAME - 1u] = 0;
    return 1;
}
static int ed_take_scene_sound(px_scene_sound *sound, const uint8_t *ty)   /* ty: all its types, or all 0x7F (the patch's); 0 = invalid */
{
    if (sound->volume > 100u || sound->valve_drive > 100u ||
        sound->valve_level > PX_VALVE_LEVEL_MAX || sound->valve_on > 1u ||
        sound->on[0] > 127u || sound->on[1] >= (1u << (PX_NBLK - 7))) return 0;
    unsigned shared = 0;
    for (unsigned b = 0; b < PX_NBLK; b++) {
        for (unsigned j = 0; j < PX_NPAR; j++) if (sound->p[b][j] > 100u) return 0;
        if (ty[b] == 0x7Fu) shared++;
        else if (ty[b] >= (uint8_t)px_ntypes((int)b) || px_type_retired((int)b, ty[b])) return 0;
    }
    if (shared == PX_NBLK) return 1;
    if (shared) return 0;
    px_scene_set_types(sound, ty);
    return 1;
}
static int ed_take_scene(px_scene_record *scene, const uint8_t *bytes, uint32_t n)
{
    memset(scene, 0, sizeof *scene);
    if (!n || (n == 1 && !bytes[0])) return 1;
    if ((n != ED_SCENE_WIRE3 && n != ED_SCENE_WIRE) || !bytes[0] || !px_scene_start_valid(bytes[0])) return 0;
    if ((bytes[0] & PX_SCENE_FOUR) && n != ED_SCENE_WIRE) return 0;
    memcpy(scene, bytes, sizeof(px_scene_base));
    for (unsigned i = 0; i < 3u; i++) if (!ed_take_scene_name(scene->name[i])) return 0;
    for (unsigned i = 0; i < 2u; i++) if (!ed_take_scene_sound(&scene->other[i], bytes + sizeof(px_scene_base) + i * PX_NBLK)) return 0;
    if (n == ED_SCENE_WIRE3) return 1;
    memcpy(&scene->d, bytes + ED_SCENE_WIRE3, sizeof scene->d);
    return ed_take_scene_name(scene->d.name) && ed_take_scene_sound(&scene->d.sound, bytes + ED_SCENE_WIRE3 + sizeof scene->d)
        && px_scene_has_fourth(&scene->d);             /* (the fourth always has types of its own) */
}

/* a received preset: every field in range, the name cleaned; 0 = invalid */
static int ed_take_preset(const uint8_t *a, uint32_t n, px_preset_t *q)
{
    uint32_t i, k;
    if (n < sizeof *q) return 0;
    memcpy(q, a, sizeof *q);
    if (q->valve_on > 1u || q->valve_drive > 100u || q->valve_level > PX_VALVE_LEVEL_MAX || q->patch_volume > 100u) return 0;
    if (q->rt_split > PX_NBLK || q->rt_b0 > 127u || q->rt_b1 > 127u || !px_routing_ok(q, q->order)) return 0;   /* D3: 7-bit values, split < merge <= 10, levels 0..100, GATE before the split */
    for (i = 0; i < 14u; i++) {
        uint8_t c = (uint8_t)q->name[i];
        if (i >= ED_NAME_MAX || !c) { for (; i < 14u; i++) q->name[i] = 0; break; }
        q->name[i] = ed_name_char(c);
    }
    for (i = 0; i < PX_NBLK; i++) {
        if (q->on[i] > 1u || q->type[i] >= (uint8_t)px_ntypes((int)i)) return 0;
        for (k = 0; k < PX_NPAR; k++) if (q->p[i][k] > 100u) return 0;
    }
    if (!px_order_valid(q->order)) return 0;
    px_preset_sanitize(q);                             /* F1: a retired type from an old file is switched off (the web app converts files; the pedal does not) */
    return 1;
}

/* the sound differs from what its slot holds (the pedal's "*") */
static uint32_t ed_state_hash(void)
{
    const uint8_t *b = (const uint8_t *)&PRESET;
    uint32_t h = 2166136261u, i;
    for (i = 0; i < sizeof PRESET; i++) h = (h ^ b[i]) * 16777619u;
    h = (h ^ cur_preset) * 16777619u;
    h = (h ^ ui_blk) * 16777619u;
    h = (h ^ (ui_fs | (uint32_t)ui_stomp << 8 | (uint32_t)ui_byp << 9)) * 16777619u;   /* v48: footswitches, STOMP, BYPASS */
    for (i = 0; i < 4u; i++) h = (h ^ ui_fx[i]) * 16777619u;
    h = (h ^ (fxs[0].on | (uint32_t)fxs[1].on << 1)) * 16777619u;
    for (i = 0; i < 4u; i++) h = (h ^ ui_gs[i]) * 16777619u;                  /* v75: their gestures */
    h = (h ^ (ui_scene_start | ui_scene << 3 | ui_scene_mode << 5)) * 16777619u;
    h = (h ^ ui_scene_revision) * 16777619u;
    return (h ^ st_gen) * 16777619u;
}
static void ed_state_frame(void)
{
    ed_begin(ED_STATE);
    ed_b(cur_preset);
    ed_b((ui_dirty() ? 1u : 0u) | (st_saved(cur_preset) ? 2u : 0u));
    ed_b(ui_blk);
    ed_preset(&PRESET);
    ed_b(ui_scene_start); ed_b(ui_scene); ed_b(ui_scene_mode);
    if (ui_scene_start)
        for (unsigned i = 0; i < 3u; i++) ed_str(ui_scene_names[i], PX_SCENE_NAME - 1u);
    ed_b(ui_scene_start ? ui_scene_count : 0u);
    if (ui_scene_start) ed_str(ui_scene_names[3], PX_SCENE_NAME - 1u);   /* protocol 29: D's name, after the count: an older editor stops before it */
}
static void ed_ui_fix(void)                       /* the block page after a type change, a new preset... */
{
    if (ui_mode == M_EDIT && ui_item >= 2u + (uint32_t)px_nparams((int)ui_blk, PRESET.type[ui_blk])) ui_mode = M_BLOCK;
    if (ui_item >= 2u + (uint32_t)px_nparams((int)ui_blk, PRESET.type[ui_blk])) ui_item = 0;
}

/* 0..100, as every setting */
static uint8_t ed_pct(uint32_t v) { return (uint8_t)(v > 100u ? 100u : v); }

/* SET: one setting of PRESET (a block's value, on, type; the valve; the patch volume); 0 = no reply */
static int ed_set(const uint8_t *a, uint32_t n)
{
    if (n < 4u || (a[0] != PX_PATCH_ACTION && a[0] != PX_VALVE_ACTION && px_act_block(a[0]) < 0)) return 0;
    const uint32_t act = a[0], b = px_act_block(act) < 0 ? act : (uint32_t)px_act_block(act);
    uint32_t v = a[3];
    if (act == PX_PATCH_ACTION) {
        if (a[1] || a[2]) return 0;
        fx_take(FX_VOL);                               /* (set by hand: a footswitch that had changed it lets go, also at the value the preset had) */
        v = PRESET.patch_volume = ed_pct(v);
    } else if (act == PX_VALVE_ACTION) {
        if (a[1] < 2u) fx_take(a[1] ? FX_VON : a[2] ? FX_VLEVEL : FX_VDRIVE);
        if (a[1] == 0u && a[2] == 0u) v = PRESET.valve_drive = ed_pct(v);
        else if (a[1] == 0u && a[2] == 1u) v = PRESET.valve_level = (uint8_t)(v > PX_VALVE_LEVEL_MAX ? PX_VALVE_LEVEL_MAX : v);
        else if (a[1] == 1u) v = PRESET.valve_on = v != 0u;
        else return 0;
    } else if (a[1] == 0u) {
        if (a[2] >= PX_NPAR) return 0;
        fx_take(fx_set_of(b, a[2]));
        v = PRESET.p[b][a[2]] = ed_pct(v);
    } else if (a[1] == 1u) {
        fx_take(fx_on_of(b));
        v = PRESET.on[b] = (uint8_t)(v ? 1u : 0u);
    } else if (a[1] == 2u) {
        const uint32_t nt = (uint32_t)px_ntypes((int)b);
        v = pxm_set_type(&PRESET, b, v < nt ? v : nt - 1u, 1);   /* (px_midi.h) */
        ed_ui_fix();
    } else return 0;
    ed_b(act); ed_b(a[1]); ed_b(a[2]); ed_b(v);
    return 1;
}

/* SLOT_PUT: a slot of the store, a preset (bit 0) or the factory one, written now (bit 1) or at COMMIT; 0 = no reply */
static int ed_slot_put(const uint8_t *a, uint32_t n)
{
    if (n < 2u || a[0] >= ST_NSLOT) return 0;
    const uint32_t s = a[0];
    int rc = 0;
    px_preset_t q;
    uint8_t old_slot[ST_SLOT], old_fx[4];
    px_scene_record old_scene;
    st_scene_get(s, &old_scene);
    memcpy(old_fx, st_fx[s], 4);
    memcpy(old_slot, st_slot[s], sizeof old_slot);
    if (a[1] & 1u) {
        if (n < 2u + ED_P_SIZE || !ed_take_preset(a + 2, n - 2u, &q)) rc = 1;
        else {
            px_scene_record scene;
            const uint32_t base = 2u + sizeof q;
            if (!ed_take_scene(&scene, n > base ? a + base : a, n > base ? n - base : 0u)) rc = 1;
            else {
                st_pack_preset(s, &q);
                st_scene_put(s, &scene);
            }
        }
    } else {
        memset(st_slot[s], 0xFF, ST_SLOT);
        st_scene_clear(s);
        memset(st_fx[s], 0xFF, 4);
    }
    if (!rc && (a[1] & 2u) && st_commit()) {    /* not written: RAM keeps what flash holds */
        rc = 2;
        memcpy(st_slot[s], old_slot, sizeof old_slot);
        st_scene_put(s, &old_scene);
        memcpy(st_fx[s], old_fx, 4);
    }
    st_gen++;
    ed_b(s); ed_b((uint32_t)rc);
    return 1;
}

/* v42: USB_AUDIO, the USB AUDIO setting (no argument: read), its streams; v110: the reamp levels */
static void ed_usb_audio(const uint8_t *a, uint32_t n)
{
#if OP_UAUDIO
    static uint8_t unsaved;                        /* RANKED-UPDATES 09, 18: a setting was applied and its write to flash failed: the next request that sets something writes again, even when it sets the same values */
    int rc = 0;
    uint32_t i = n >= 1u && (a[0] & 0x1Fu) ? 1u : 0u, k;
    if (n >= 1u) ua_reamp = (uint8_t)(i && (a[0] & 0x20u));   /* v102 prototype: reamp (bit 5), only with USB audio on */
    if (n >= 1u && i != px_ua_on) {
        px_ua_on = (uint8_t)i;                     /* (px_usb.h presents the USB device anew, after this reply) */
        st_usb = (uint8_t)((st_usb & ~1u) | px_ua_on);
        unsaved = 1;
    }
    if (n >= 3u && a[1] <= PX_RA_MAX && a[2] <= PX_RA_MAX && (a[1] != px_ra_in || a[2] != px_ra_out)) {   /* v110: the reamp levels (stored) */
        px_ra_in = (uint8_t)a[1]; px_ra_out = (uint8_t)a[2];
        st_cfg.ra_in = px_ra_in; st_cfg.ra_out = px_ra_out;
        unsaved = 1;
    }
    if (n >= 1u && unsaved) {                      /* one write for everything this request changed (it was two, each holding the audio) */
        if (st_commit()) rc = 2; else unsaved = 0;
    }
    ed_b(px_ua_on); ed_b((uint32_t)rc); ed_b(ed_ua_stat(0));
    ed_b(ED_UA_STATS);
    for (k = 1; k <= ED_UA_STATS; k++) { i = ed_ua_stat(k); ed_b(i); ed_b(i >> 7); ed_b(i >> 14); ed_b(i >> 21); }
    ed_b(px_ra_in); ed_b(px_ra_out);               /* v110 (protocol 18): REAMP IN and OUT, after the counts */
#else
    (void)a; (void)n;
    ed_b(0); ed_b(1); ed_b(0); ed_b(0);            /* (this image has no USB audio) */
#endif
}

/* SCENE: an action on the scenes (enable, select, default, copy, name, switches, count), or none: read them */
static void ed_scene(const uint8_t *a, uint32_t n)
{
    int rc = 0;
    if (n) {
        if (a[0] == 1u && n == 2u) {
            ui_scene_enable(a[1] != 0u);
        } else if (a[0] == 7u && n == 2u && ui_scene_start && a[1] >= 2u && a[1] <= PX_SCENES) {
            ui_scene_set_count(a[1]);
        } else if (ui_scene_start && n >= 2u && (a[0] == 6u || a[1] < ui_scene_count)) {
            if (a[0] == 2u && n == 2u) ui_scene_select(a[1]);
            else if (a[0] == 3u && n == 2u) ui_scene_default(a[1]);
            else if (a[0] == 4u && n == 2u)
                ui_scene_copy(a[1]);
            else if (a[0] == 5u && n <= 2u + PX_SCENE_NAME - 1u) {
                char name[PX_SCENE_NAME] = {0};
                for (uint32_t k = 2; k < n; k++)
                    name[k - 2] = ed_name_char(a[k]);
                ui_scene_name(a[1], name);
            } else if (a[0] == 6u && n == 2u && a[1] <= 1u) {
                ui_scene_switches(a[1]);
            } else rc = 1;
        } else rc = 1;
    }
    ed_b((unsigned)rc);
    if (!n) {
        px_preset_t q;
        px_scene_record scene;
        ui_scene_pack(&q, &scene);
        ed_preset(&q);
        ed_scene_record(&scene);
    }
}

/* v75 (protocol 9): GLOBAL, the global settings; 11 values (16 with the PA output) to set them (in RAM: COMMIT writes them with the store), none to read */
static void ed_global(const uint8_t *a, uint32_t n)
{
    if (n >= 11u) {
        st_cfg_sanitize(a, 1);                     /* (px_store.h: the store's rules; a high-pass past 140 Hz: 140) */
        if (n >= 16u) {                            /* the PA output (engine/px_pa.h): IR, room 0/1; MIX, DECAY, TONE 0..100 (past 100: kept) */
            st_cfg.g.ir = a[11] == 1u; st_cfg.g.rv = a[12] == 1u;
            if (a[13] <= 100u) st_cfg.g.rv_mix = a[13];
            if (a[14] <= 100u) st_cfg.g.rv_dec = a[14];
            if (a[15] <= 100u) st_cfg.g.rv_tone = a[15];
        }
        if (n >= 17u) st_cfg.g.trn = a[16] & (PX_TRN_LVL | PX_TRN_LIM);   /* what uses the baseline (protocol 19) */
        if (n >= 18u && a[17] <= 3u) st_cfg.g.hum = a[17];   /* HUM FILTER (protocol 21) */
        if (n >= 18u + ST_NBTN) for (uint32_t k = 0; k < ST_NBTN; k++) if (a[18 + k] <= ST_BTN_NONE) st_cfg.btn[k] = a[18 + k];   /* the face button of each block, then Valve (protocol 25) */
        if (n >= 21u + ST_NBTN) {                  /* the training's baseline, put back after an update (protocol 26; docs/pxstore.js) */
            const uint8_t *q = a + 18u + ST_NBTN;
            if (q[0] != 127u) { st_cfg.g.nl = q[0]; st_cfg.g.np = q[1]; st_cfg.g.lp = q[2]; }   /* (127, protocol 30: kept, the byte after them is what is meant) */
            if (n >= 22u + ST_NBTN && q[3] <= 120u) st_cfg.g.nf = q[3];   /* SYNTH NOISE (protocol 30) */
        }
        lt_fix();                                  /* (no baseline: nothing uses it) */
        audio_globals(&st_cfg.g); ui_tn_ref = st_tn_hz();
    }
    ed_b(st_cfg.tn); ed_b(st_cfg.g.hpf / 5u);
    for (uint32_t k = 0; k < 5u; k++) ed_b(st_cfg.g.eq[k]);
    ed_b(st_cfg.g.lim); ed_b(0); ed_b(st_cfg.g.lvl); ed_b(st_cfg.lights);
    ed_b(st_cfg.g.ir); ed_b(st_cfg.g.rv); ed_b(st_cfg.g.rv_mix); ed_b(st_cfg.g.rv_dec); ed_b(st_cfg.g.rv_tone);   /* the PA output (an older pedal's reply ends before) */
    ed_b(st_cfg.g.trn); ed_b(st_cfg.g.nl); ed_b(st_cfg.g.np); ed_b(st_cfg.g.lp);   /* protocol 19: the training (0 0 0 0: never trained) */
    ed_b(st_cfg.g.hum);                            /* protocol 21: HUM FILTER */
    for (uint32_t k = 0; k < ST_NBTN; k++) ed_b(st_cfg.btn[k]);   /* protocol 25: the face buttons */
    ed_b(st_cfg.g.nf);                             /* protocol 30: SYNTH NOISE */
}

/* protocol 19: TRAIN, the level training (px_level.h): 1 and what to switch on at the end (PX_TRN_*) starts it, 0 stops it, nothing: where it is.
 * It is the editor's while the editor asks: 5 s without a word and it stops (ed_service). */
static void ed_train(const uint8_t *a, uint32_t n)
{
    if (n >= 1u) { if (a[0] == 2u) lt_noise(LT_EDITOR); else if (a[0]) lt_start(LT_EDITOR, n >= 2u ? a[1] : 0u); else lt_stop(); }
    px_train_t t; lt_service(&t);
    ed_b(t.state); ed_b(t.pct); ed_b(t.level); ed_b(t.nl); ed_b(t.np); ed_b(t.lp);
}

#ifdef OP_HWFFT_PROBE
#include "px_hwfft_probe.h"
#elif OP_HWFFT
static void hwf_putw(uint32_t v) { ed_b(v); ed_b(v >> 7); ed_b(v >> 14); ed_b(v >> 21); ed_b(v >> 28); }
#endif
static void ed_handle(const uint8_t *a, uint32_t n)   /* a: the args, after the command byte */
{
    uint32_t cmd = a[-1], i, k;
    int rc;
    px_preset_t q;
    const uint32_t h0 = ed_state_hash();               /* (RANKED-UPDATES 19: what the pedal's state was before this command) */
    ed_begin(cmd);
    switch (cmd) {
    case ED_INFO:
        ed_b(ED_PROTO); ed_str(OP_VERSION, 15); ed_str(FELUCCA_ID_PTR, 27);
        ed_b(PX_NBLK); ed_b(PX_NPAR); ed_b(ST_NSLOT); ed_b(ED_NAME_MAX);
        break;
    case ED_CAT_BLOCK:
        if (n < 1u || a[0] >= PX_NBLK) return;
        ed_b(a[0]); ed_str(px_block_label(a[0]), 15); ed_str(px_block_name(a[0]), 31); ed_b((uint32_t)px_ntypes(a[0]));
        { uint32_t c = BLK_COL[a[0]]; ed_b(c); ed_b(c >> 7); ed_b(c >> 14); }
        break;
    case ED_CAT_TYPE: {
        if (n < 2u || a[0] >= PX_NBLK || a[1] >= (uint32_t)px_ntypes(a[0])) return;
        int np = px_nparams(a[0], a[1]);
        uint32_t mask = 0;
        char t[12];
        for (k = 0; k < (uint32_t)np; k++)
            for (i = 0; i <= 100u && !(mask >> k & 1u); i++)
                if (px_param_text(a[0], a[1], (int)k, (int)i, t)) mask |= 1u << k;
        ed_b(a[0]); ed_b(a[1]); ed_str(px_type_name(a[0], a[1]), 31); ed_b((uint32_t)np); ed_b(mask);
        for (k = 0; k < (uint32_t)np; k++) ed_str(px_param_name(a[0], a[1], (int)k), 15);
        break;
    }
    case ED_TEXTS: {
        if (n < 3u || a[0] >= PX_NBLK || a[1] >= (uint32_t)px_ntypes(a[0]) || a[2] >= PX_NPAR) return;
        char t[12];
        ed_b(a[0]); ed_b(a[1]); ed_b(a[2]);
        for (i = 0; i <= 100u; i++) {
            t[8] = 0;
            ed_str(px_param_text(a[0], a[1], a[2], (int)i, t) ? t : "", 8);
        }
        break;
    }
    case ED_STATE:
        ed_state_frame();
        break;
    case ED_SET:
        if (!ed_set(a, n)) return;
        break;
    case ED_ORDER:
        if (n < PX_NBLK) return;
        rc = px_order_valid(a) ? 0 : 1;
        if (!rc) memcpy(PRESET.order, a, PX_NBLK);
        ed_b((uint32_t)rc);
        break;
    case ED_NAME:
        for (i = 0; i < 14u; i++) q.name[i] = 0;
        for (i = 0; i < n && a[i] && i < ED_NAME_MAX; i++) q.name[i] = ed_name_char(a[i]);
        memcpy(PRESET.name, q.name, 14);
        ed_str(PRESET.name, 14);
        break;
    case ED_PUT: {
        if (n < ED_P_SIZE) return;
        rc = ed_take_preset(a, n, &q) ? 0 : 1;
        px_scene_record scene;
        if (!rc && n > sizeof q && !ed_take_scene(&scene, a + sizeof q, n - sizeof q)) rc = 1;
        if (!rc) {
            PRESET = q;
            if (n > sizeof q) {
                ui_scene_load(&scene);
            }
            ed_ui_fix();
        }
        ed_b((uint32_t)rc);
        break;
    }
    case ED_SELECT:
        if (n < 1u) return;
        rc = a[0] < ST_NSLOT ? 0 : 1;
        if (!rc) { cur_preset = a[0]; load_preset(cur_preset); ed_ui_fix(); }
        ed_b(a[0]); ed_b((uint32_t)rc);
        break;
    case ED_FOCUS:
        if (n < 1u || a[0] >= PX_NBLK) return;
        if (ui_mode == M_CHAIN || ui_mode == M_BLOCK || ui_mode == M_EDIT) {
            if (ui_blk != a[0]) { ui_blk = a[0]; ui_item = 0; }
            ui_mode = M_BLOCK;
        }
        ed_b(a[0]);
        break;
    case ED_LIST: {
        if (n < 2u) return;
        uint32_t s = a[0], c = a[1];
        if (s >= ST_NSLOT) s = ST_NSLOT;
        if (c > 26u) c = 26u;
        if (s + c > ST_NSLOT) c = ST_NSLOT - s;
        ed_b(s); ed_b(c);
        for (k = s; k < s + c; k++) { st_get(k, &q); ed_b(st_saved(k) ? 1u : 0u); ed_str(q.name, 14); }
        break;
    }
    case ED_SLOT_GET: {
        if (n < 1u || a[0] >= ST_NSLOT) return;
        st_get(a[0], &q);
        ed_b(a[0]); ed_b(st_saved(a[0]) ? 1u : 0u); ed_preset(&q);
        px_scene_record scene;
        st_scene_of(a[0], &scene);
        ed_scene_record(&scene);
        break;
    }
    case ED_SLOT_PUT:
        if (!ed_slot_put(a, n)) return;
        break;
    case ED_COMMIT:
        rc = st_commit() ? 2 : 0;
        st_gen++;
        ed_b((uint32_t)rc);
        break;
    case ED_SAVE:
        if (n < 1u || a[0] >= ST_NSLOT) return;
        rc = ui_save_patch(a[0]) ? 2 : 0;   /* v48: with its footswitches; v75: and their gestures */
        if (!rc) cur_preset = a[0];
        st_gen++;
        if (!rc) load_preset(cur_preset);
        ed_b(a[0]); ed_b((uint32_t)rc);
        break;
    case ED_WATCH:
        ed_w.on = n >= 1u && a[0] ? 1u : 0u;
        ed_b(ed_w.on);
        break;
    case ED_PING: {
        const uint32_t ld = ed_load();                 /* (each read once: a second read could see a new value past the clamp) */
        ed_b(ld > 127u ? 127u : ld); ed_b(ed_flags());
        for (k = 0; k < 2u; k++) { const uint32_t s = ed_stat(k); ed_b(s > 127u ? 127u : s); }   /* v40.1: the peaks, the late blocks, the clips */
        for (k = 2; k < 4u; k++) { const uint32_t s = ed_stat(k); ed_b(s); ed_b(s >> 7); }
        for (k = 4; k < ED_STATS; k++) { const uint32_t s = ed_stat(k); ed_b(s >> 2); ed_b(s >> 9); }   /* free bytes / 4: the stacks (BLE image: its heap, its tasks) */
#ifdef ED_PROF
        ed_b(ED_PROF);                                 /* v40.2: where the DSP time goes (ed_prof), after their count */
        for (k = 0; k < ED_PROF; k++) { ed_b(ed_prof(k)); ed_b(ed_prof(k) >> 7); }
#ifdef ED_PROF_RESET
        if (n >= 1u && a[0] == 1u) ED_PROF_RESET();    /* 0.18.0: read, then start the timing histogram afresh */
#endif
#endif
        break;
    }
    case ED_USB_AUDIO:
        ed_usb_audio(a, n);
        break;
    case ED_FOOTSWITCH:                                /* v48: the current preset's footswitches, STOMP mode, BYPASS */
        if (n >= 3u) {                                 /* (each: a value to set, or 127 to leave it) */
            for (k = 0; k < 2u; k++) if (a[k] != 127u) ui_act_put((int)k, ui_fs_valid(a[k]) || px_act_block(a[k]) >= 0 ? a[k] : UI_FS_NONE);
            if (a[2] != 127u) {
                ui_scene_mode = 0;
                ui_stomp = a[2] != 0u;
                if (!ui_stomp) ui_byp = ui_whammy_down = 0;
            }
        }
        if (n >= 7u) for (k = 0; k < 4u; k++) if (a[3 + k] != 127u) ui_gs[k] = ui_ga_valid(a[3 + k]) ? a[3 + k] : UI_GA_NONE;
        if (n >= 13u) for (k = 0; k < 2u; k++) {       /* protocol 25: what each controls (px_fsx.h, FX_*; 126 nothing, 127 leave it), 1 momentary, the value it changes to */
            const uint8_t *q3 = a + 7u + 3u * k;
            if (q3[0] < FX_N || q3[0] == 126u) ui_sw_set((int)k, q3[0] == 126u ? FX_NONE : q3[0], q3[1] == 1u, q3[2]);
        }
        for (k = 0; k < 2u; k++) ed_b(fx_has((int)k) ? UI_FS_NONE : ui_fs_get((int)k));
        ed_b(ui_stomp); ed_b(ui_byp);
        for (k = 0; k < 4u; k++) ed_b(ui_ga_resolve(k, ui_gs[k]));
        for (k = 0; k < 2u; k++) {                     /* protocol 25: the same assignments, one way for all (127 nothing; the older Whammy only in the first two bytes); then which are engaged */
            int mom; unsigned v;
            const unsigned c = ui_sw_view((int)k, &mom, &v);
            ed_b(c < FX_N ? c : FX_NONE); ed_b(c < FX_N && mom); ed_b(c < FX_N ? v : 0u);
        }
        ed_b(fxs[0].on | (uint32_t)fxs[1].on << 1);
        break;
    case ED_SCENE:
        ed_scene(a, n);
        break;
    case ED_NAM_LIST:                                  /* the user's captures: per slot there (0/1; protocol 31: 2 = not available, nm_usable), its name, its timing (1: made at 48 kHz) */
        ed_b(PX_NAM_NFACT); ed_b(PX_NAM_NUSER);
        for (i = 0; i < PX_NAM_NUSER; i++) { const int ok = nm_cache[i].ok; ed_b(ok ? 1u : nm_usable(i) ? 0u : 2u); ed_str(ok ? nm_cache[i].name : "", 11); ed_b(ok ? nm_cache[i].timing : 0u); }
        for (i = 0; i < PX_NAM_N; i++) { const int at = px_nam_at((int)i); ed_b(at < 0 ? 64u + (uint32_t)(-1 - at) : (uint32_t)at); }   /* protocol 31: what each place of MODEL is: a built-in model, or 64 + a slot */
        break;
    case ED_NAM_WRITE:                                 /* slot, piece (2 bytes, 7 bits each), then up to 128 packed bytes */
    case ED_NAM_COMMIT:                                /* slot, the header's first 28 bytes, packed */
    case ED_NAM_ERASE:                                 /* slot */
        if (n < (cmd == ED_NAM_WRITE ? 4u : cmd == ED_NAM_COMMIT ? 2u : 1u)) return;
        rc = cmd == ED_NAM_WRITE ? nm_write_piece(a[0], (uint32_t)a[1] | (uint32_t)a[2] << 7, a + 3, n - 3u) : cmd == ED_NAM_COMMIT ? nm_commit(a[0], a + 1, n - 1u) : nm_erase(a[0]);
        if (cmd != ED_NAM_WRITE || (!a[1] && !a[2])) nm_changed(a[0]);   /* (piece 0 empties the slot) */
        ed_b(a[0]); ed_b((uint32_t)rc);
        break;
    case ED_IR_LIST:                                   /* protocol 31: the user's cabinet IRs: the taps (/ 64), then per slot there (0/1) and its name */
        ed_b(PX_IR_LEN / 64u); ed_b(PX_IR_N);
        for (i = 0; i < PX_IR_N; i++) { const int ok = ir_cache[i].ok; ed_b((uint32_t)ok); ed_str(ok ? ir_cache[i].name : "", 11); }
        break;
    case ED_IR_WRITE:                                  /* as the captures': slot, piece (2 bytes), packed samples */
    case ED_IR_COMMIT:                                 /* slot, the header's first 28 bytes, packed */
    case ED_IR_ERASE:                                  /* slot */
        if (n < (cmd == ED_IR_WRITE ? 4u : cmd == ED_IR_COMMIT ? 2u : 1u)) return;
        rc = cmd == ED_IR_WRITE ? ir_write_piece(a[0], (uint32_t)a[1] | (uint32_t)a[2] << 7, a + 3, n - 3u) : cmd == ED_IR_COMMIT ? ir_commit(a[0], a + 1, n - 1u) : ir_erase(a[0]);
        if (cmd != ED_IR_WRITE || (!a[1] && !a[2])) ir_changed(a[0]);   /* (piece 0 empties the slot) */
        ed_b(a[0]); ed_b((uint32_t)rc);
        break;
    case ED_FROZEN: {                                  /* protocol 28: 0 id: read an entry; 1, FZ_DATA bytes packed: write one -> its id */
        if (n < 2u) return;
        if (a[0] == 1u) { rc = fz_put(a + 1, n - 1u, &i); ed_b(1); ed_b(i); ed_b((uint32_t)rc); break; }
        fz_entry_t e;
        const int there = a[0] == 0u && fz_find(a[1], &e);
        ed_b(0); ed_b(a[1]); ed_b(there ? 0u : 1u);
        for (i = 0; there && i < FZ_DATA; i += 7u) {
            uint32_t high = 0;
            for (k = 0; k < 7u && i + k < FZ_DATA; k++) high |= (uint32_t)(e.d[i + k] >> 7) << k;
            ed_b(high);
            for (k = 0; k < 7u && i + k < FZ_DATA; k++) ed_b(e.d[i + k]);
        }
        break;
    }
#ifdef OP_HWFFT_PROBE
    case ED_DIAG:                                      /* (a diagnostic build: firmware/px_hwfft_probe.h) */
        ed_hwfft(a, n);
        break;
#elif OP_HWFFT
    case ED_DIAG:
#ifdef OP_HWFFT_RESEARCH                       /* 0.18.x: the active experiments only in an idle diagnostic build: the release's DIAG is read-only (FFT-only audio shares the unit) */
        if (n >= 17u && a[0] == 1u) {                 /* research: one vector job on a known pattern (px_hwfft.h hwv_try) */
            const uint32_t con = hwf_u7(a + 1), c0 = hwf_u7(a + 6), c1 = hwf_u7(a + 11), zi = a[16];
            const uint32_t sx = n >= 18u ? a[17] & 31u : 0u, sy = n >= 19u ? a[18] & 31u : 0u;
            ed_b(0); hwf_putw((uint32_t)hwv_try(con, c0, c1, zi, sx, sy));
            break;
        }
        if (n >= 4u && a[0] == 2u) {                  /* read hwc_y[off .. off + cnt) (cnt <= 20) */
            const uint32_t off = (uint32_t)a[1] | (uint32_t)a[2] << 7, cnt = a[3] > 20u ? 20u : a[3];
            ed_b(0); for (i = 0; i < cnt && off + i < HWC_W; i++) hwf_putw((uint32_t)hwc_y[off + i]);
            break;
        }
#endif
        /* the FFT unit's state (px_hwfft.h): state, check error x 1e9, jobs, longest (ticks), quiet block's error x 1e9, vector check's difference, whole cab block on the unit */
        { const uint32_t v[7] = { hwf_state, (uint32_t)(hwf_err * 1e9f), hwf_jobs, hwf_maxt, (uint32_t)(hwf_err_q * 1e9f), (uint32_t)hwc_diff, (uint32_t)(px_hw_cab128 != 0) | (uint32_t)hwc_trunc << 1 };
          for (i = 0; i < 7u; i++) { ed_b(v[i]); ed_b(v[i] >> 7); ed_b(v[i] >> 14); ed_b(v[i] >> 21); ed_b(v[i] >> 28); } }
        break;
#endif
    case ED_SHED:                                      /* v75 (protocol 8): the blocks the load safeguard switched off (px_shed.h) */
        if (n >= 1u && a[0] == 1u) ui_restore_shed();    /* 1: bring them back (they fade in at the next block) */
        { const uint32_t m = ed_shed_mask(), c = ed_shed_count(); ed_b(m); ed_b(m >> 7); ed_b(c); ed_b(c >> 7); }
        break;
    case ED_GLOBAL:
        ed_global(a, n);
        break;
    case ED_TRAIN:
        ed_train(a, n);
        break;
    case ED_LEVEL: {                                   /* protocol 20: the gate's level since the last question, as a THRESH setting in half steps */
        uint32_t level = 0, open = 0;
        const int on = ed_gate(&level, &open);
        ed_b(on ? 1u : 0u); ed_b(level); ed_b(level >> 7); ed_b(open);
        break;
    }
    case ED_TUNER: {                                   /* v75: what the tuner hears now, for the editor's stage view: the frequency in 0.01 Hz (21 bits in three 7-bit values) and whether the pedal's tuner page is open;
                                                          1 opens the pedal's tuner page (the output is muted, as from the pedal), 0 closes it */
        if (n >= 1u) {
            if (a[0] == 1u && (ui_mode == M_CHAIN || ui_mode == M_BLOCK || ui_mode == M_EDIT || ui_mode == M_LIST)) tuner_open();
            else if (a[0] == 0u && ui_mode == M_TUNER) tuner_close();
        }
        const float hz = ed_tuner_hz();                /* (NaN, negative or past 21 bits: 0, never an undefined conversion) */
        const uint32_t f = hz > 0.0f && hz < 20000.0f ? (uint32_t)(hz * 100.0f + 0.5f) : 0u;
        ed_b(f); ed_b(f >> 7); ed_b(f >> 14); ed_b(ui_mode == M_TUNER ? 1u : 0u); ed_b(st_cfg.tn);
        break;
    }
#ifdef ED_DIAG_LINES
    case ED_DIAG: {                                    /* read only: nothing here changes the pedal */
        static char l[ED_DIAG_LEN];
        ed_b(ED_DIAG_LINES);
        for (i = 0; i < ED_DIAG_LINES; i++) { ed_diag_line(i, l); ed_str(l, sizeof l - 1u); }
        break;
    }
#endif
    default:
        return;
    }
    {   /* the editor's own change: no push back. Only when this command changed the state: a read (the tuner, the catalogue, the level,
         * a ping, ...) leaves the hash alone, so a knob turned on the pedal just before it is still pushed (before: only LEVEL and PING
         * were spared, and a TUNER read inside 40 ms swallowed the push). */
        const uint32_t h1 = ed_state_hash();
        if (h1 != h0) ed_w.hash = h1;
    }
    ed_send();
}

#define ED_CHECK_MS 5u                                 /* the longest a change on the pedal waits before it is noticed for a push (it then waits for the 40 ms since the last push, as before) */
/* main loop, before ota_service: editor frames; anything else stays for ota_service */
static void ed_service(uint32_t now)
{
    const uint8_t *p;
    uint32_t n;
    if (ed_w.on && now - ed_w.last_ms > 5000u) ed_w.on = 0;    /* the editor went away */
    if (lt_by == LT_EDITOR && now - ed_w.last_ms > 5000u) lt_stop();
    if (ed_w.on && now - ed_w.push_ms >= 40u && now - ed_w.chk_ms >= ED_CHECK_MS) {   /* (hashing the whole state every pass of the main loop, 100s of times a ms, bought nothing) */
        ed_w.chk_ms = now;
        uint32_t h = ed_state_hash();
        if (h != ed_w.hash) { ed_w.hash = h; ed_w.push_ms = now; ed_state_frame(); ed_send(); }
    }
    int via_ble = 0;
    if (!ota_frame_get(&p, &n)) {
#if OP_BLE_ED
        via_ble = bed_get(&p, &n);                     /* Bluetooth: only the editor's own frames get this far */
#endif
        if (!via_ble) return;
    }
    if (n < 4u || p[0] != ED_H0 || p[1] != ED_H1 || p[2] != ED_H2)
        return;
    {
        static uint8_t f[4u + 2u + sizeof(px_preset_t) + ED_SCENE_WIRE]; /* SLOT_PUT with scenes */
        uint32_t k = n > sizeof f ? 0u : n, i;   /* a frame too long for any command: dropped, no reply (no diag counter) */
        for (i = 0; i < k; i++) f[i] = p[i];
#if OP_BLE_ED
        ed_ble = (uint8_t)via_ble;
        if (via_ble) bed_done(); else
#endif
        ota_frame_done();                              /* free the frame buffer before replying */
        ed_w.last_ms = now;
        if (k) ed_handle(f + 4, k - 4u);
    }
}

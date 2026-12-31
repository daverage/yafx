/* SPDX-License-Identifier: GPL-3.0-only
 * YAFX: the numbers of the frozen amps (AMP type FROZEN, engine/px_rig.h rc_frz) in flash.
 *
 * A patch or a scene names its numbers by an id (the AMP block's fifth setting, PX_FRZ_K): the 144-byte preset slots have no room for them. They are kept
 * here, 0xF4000..0xF8000: four sectors that held OpenPocket's cabinet IRs, which YAFX does not use and the update loader leaves alone (loader/ldr_core.c
 * LDR_IR_LO). An entry is 192 bytes, 20 a sector (0xF00.. stays erased, as in the preset store):
 *   magic 'FZ', id, version 1, CRC16 (of the numbers, the id and the version), state (0xFFFF; programmed to 0 when its id is given away), then FZ_DATA bytes:
 *   PX_FRZ_NW floats and what the editor needs to unfreeze them (docs/pxfrozen.js), which the pedal does not read.
 * An entry never changes once written; the same bytes sent again are the entry that is there. The header goes last, so a power cut leaves no half entry.
 * One sector is always kept erased: when the others are full, the one with the fewest entries in use moves into it. A cut in that move leaves entries twice,
 * the same bytes under the same id, and the next write tidies up (fz_room).
 * An id is given away only when no other is free, and never one that a saved patch, a scene or the sound that plays names. */
#pragma once

#define FZ_BASE  0xF4000u
#define FZ_SECS  4u
#define FZ_END   (FZ_BASE + FZ_SECS * 0x1000u)
#define FZ_SIZE  192u
#define FZ_PER   20u                             /* entries a sector */
#define FZ_DATA  (FZ_SIZE - 8u)
typedef struct { uint8_t m0, m1, id, ver; uint16_t crc, state; uint8_t d[FZ_DATA]; } fz_entry_t;
typedef char fz_check[(sizeof(fz_entry_t) == FZ_SIZE && FZ_PER * FZ_SIZE <= 0xF00u && FZ_PER * (FZ_SECS - 1u) >= PX_FRZ_NID && PX_FRZ_NW * 4u <= FZ_DATA) ? 1 : -1];

static uint8_t fz_recent[PX_SCENES] = {0xFF, 0xFF, 0xFF, 0xFF};   /* the ids handed out last: the patch that names them may still be on its way */

static uint32_t fz_off(uint32_t sec, uint32_t k) { return FZ_BASE + sec * 0x1000u + k * FZ_SIZE; }
static uint16_t fz_crc(const fz_entry_t *e) { return (uint16_t)ota_crc16(&e->id, 2, ota_crc16(e->d, FZ_DATA, 0)); }
static int fz_ok(const fz_entry_t *e) { return e->m0 == 'F' && e->m1 == 'Z' && e->ver == 1u && e->id < PX_FRZ_NID && e->state == 0xFFFFu; }   /* (the header alone) */
/* the next whole entry at or after place *at (a sector's place k is sec * FZ_PER + k), read into e; want: only that id, FZ_ANY: any; 0: no more */
#define FZ_ANY 0xFFu
static int fz_next(uint32_t *at, fz_entry_t *e, uint32_t want)
{
    for (; *at < FZ_SECS * FZ_PER; ++*at) {
        const uint32_t off = fz_off(*at / FZ_PER, *at % FZ_PER);
        if (ota_fread(off, e, 8) || !fz_ok(e) || (want != FZ_ANY && e->id != want) || ota_fread(off, e, FZ_SIZE)) continue;
        if (fz_crc(e) == e->crc) return 1;
    }
    return 0;
}
static int fz_find(uint32_t id, fz_entry_t *e)
{
    uint32_t at = 0;
    return id < PX_FRZ_NID && fz_next(&at, e, id);
}
/* the engine's hook (engine/px_dsp.h) */
int px_frz_user(int id, float *w)
{
    fz_entry_t e;
    if (!fz_find((uint32_t)id, &e)) return 0;
    memcpy(w, e.d, PX_FRZ_NW * 4u);
    return 1;
}
/* n bytes from off on are erased */
static int fz_blank(uint32_t off, uint32_t n)
{
    uint32_t w[16];
    for (uint32_t m; n; off += m, n -= m) {
        m = n < sizeof w ? n : (uint32_t)sizeof w;
        if (ota_fread(off, w, m)) return 0;
        for (uint32_t i = 0; i < m / 4u; i++) if (w[i] != 0xFFFFFFFFu) return 0;
    }
    return 1;
}
#define FZ_BIT(m, id) ((m)[(id) >> 5] |= 1u << ((id) & 31u))
#define FZ_HAS(m, id) ((m)[(id) >> 5] >> ((id) & 31u) & 1u)
static void fz_mark(uint32_t *used, int type, uint32_t id) { if (type == PX_AMP_FROZEN && id < PX_FRZ_NID) FZ_BIT(used, id); }
static void fz_used_in(uint32_t *used, const px_preset_t *p, const px_scene_record *s)
{
    fz_mark(used, p->type[PX_B_AMP], p->p[PX_B_AMP][PX_FRZ_K]);
    if (!s->start || !px_scene_start_valid(s->start)) return;
    for (uint32_t i = 0; i < PX_SCENES - 1u; i++) {
        const px_scene_sound *o = PX_SCENE_OTHER_AT(s, i);
        if (i == 2u && !px_scene_has_fourth(&s->d)) break;
        fz_mark(used, px_scene_has_types(o) ? (int)px_scene_type(o, PX_B_AMP) : p->type[PX_B_AMP], o->p[PX_B_AMP][PX_FRZ_K] & 0x7Fu);
    }
}
/* the ids that something names: the saved patches and their scenes, the sound that plays and its scenes, the last ones handed out */
static void fz_used(uint32_t used[2])
{
    px_preset_t p;
    px_scene_record s;
    used[0] = used[1] = 0;
    for (uint32_t k = 0; k < ST_NSLOT; k++) if (st_saved(k)) { st_scene_get(k, &s); fz_used_in(used, (const px_preset_t *)(const void *)st_slot[k], &s); }
    ui_scene_pack(&p, &s);
    fz_used_in(used, &p, &s);
    fz_mark(used, PX_AMP_FROZEN, ui_frozen);
    for (uint32_t i = 0; i < PX_SCENES; i++) fz_mark(used, PX_AMP_FROZEN, fz_recent[i]);
}
/* sector sec: its entries' ids; only = 1: only those that are nowhere else */
static uint32_t fz_held(uint32_t sec, int only)
{
    fz_entry_t e;
    uint32_t here[2] = {0, 0}, else_[2] = {0, 0}, n = 0;
    for (uint32_t at = 0; fz_next(&at, &e, FZ_ANY); at++) FZ_BIT(at / FZ_PER == sec ? here : else_, e.id);
    for (uint32_t id = 0; id < PX_FRZ_NID; id++) n += FZ_HAS(here, id) && !(only && FZ_HAS(else_, id));
    return n;
}
/* the flash place of a new entry, with one sector still erased after it; 0: the flash failed. (audio held) */
static uint32_t fz_room(void)
{
    for (uint32_t pass = 0; pass < 4u; pass++) {
        uint32_t spare = FZ_SECS, sec, k, took, least = ~0u, pick = FZ_SECS;
        for (sec = 0; sec < FZ_SECS; sec++) if (fz_blank(FZ_BASE + sec * 0x1000u, 0x1000u)) spare = sec;
        if (spare == FZ_SECS) {                        /* none erased (a cut move, or what was here before YAFX): one that holds nothing of its own */
            for (sec = 0; sec < FZ_SECS && fz_held(sec, 1); sec++) { }
            if (sec == FZ_SECS || fl_erase4k(FZ_BASE + sec * 0x1000u, &took)) return 0;
            continue;
        }
        for (sec = 0; sec < FZ_SECS; sec++)
            for (k = 0; sec != spare && k < FZ_PER; k++) if (fz_blank(fz_off(sec, k), FZ_SIZE)) return fz_off(sec, k);
        for (sec = 0; sec < FZ_SECS; sec++) if (sec != spare) { const uint32_t n = fz_held(sec, 0); if (n < least) { least = n; pick = sec; } }
        if (least >= FZ_PER) return 0;
        fz_entry_t e;
        uint32_t moved[2] = {0, 0};
        k = 0;
        for (uint32_t at = pick * FZ_PER; fz_next(&at, &e, FZ_ANY) && at / FZ_PER == pick; at++) {
            if (FZ_HAS(moved, e.id)) continue;
            FZ_BIT(moved, e.id);
            const uint32_t off = fz_off(spare, k++);
            if (fl_write(off + 8u, e.d, FZ_DATA) || fl_write(off, (const uint8_t *)&e, 8)) return 0;
        }
        if (k != least || fz_held(spare, 0) != least || fl_erase4k(FZ_BASE + pick * 0x1000u, &took)) return 0;   /* (moved and read back, then erased) */
    }
    return 0;
}
/* the numbers in FZ_DATA bytes: 3 or 4 stages, all finite */
static int fz_valid(const uint8_t *d)
{
    uint32_t w[PX_FRZ_NW];
    memcpy(w, d, sizeof w);
    if (w[0] != 0x40400000u && w[0] != 0x40800000u) return 0;   /* 3.0f, 4.0f */
    for (uint32_t i = 0; i < PX_FRZ_NW; i++) if ((w[i] & 0x7F800000u) == 0x7F800000u) return 0;
    return 1;
}
/* FROZEN 1: an entry's data, packed: its id, the one it has when it is here already. 0 ok, 1 invalid, 2 flash, 3 every id is in use */
static int fz_put(const uint8_t *packed, uint32_t n, uint32_t *id)
{
    static const uint16_t DEAD = 0;
    fz_entry_t e, t;
    uint32_t used[2], there[2] = {0, 0}, at, i;
    *id = PX_FRZ_NONE;
    if (!px_flash_ok) return 2;
    if (nm_unpack7(packed, n, e.d, FZ_DATA) != FZ_DATA || !fz_valid(e.d)) return 1;
    i = PX_FRZ_NID;
    for (at = 0; fz_next(&at, &t, FZ_ANY); at++) {
        if (!memcmp(t.d, e.d, FZ_DATA)) { i = t.id; break; }
        FZ_BIT(there, t.id);
    }
    int rc = 0;
    if (i == PX_FRZ_NID) {
        fz_used(used);
        for (i = 0; i < PX_FRZ_NID && (FZ_HAS(used, i) || FZ_HAS(there, i)); i++) { }
        const int give = i == PX_FRZ_NID;
        if (give) for (i = 0; i < PX_FRZ_NID && FZ_HAS(used, i); i++) { }
        if (i == PX_FRZ_NID) return 3;
        e.m0 = 'F'; e.m1 = 'Z'; e.id = (uint8_t)i; e.ver = 1; e.state = 0xFFFFu; e.crc = fz_crc(&e);
        uint8_t ram[2]; memcpy(ram, &DEAD, 2);         /* (the flash routine reads its source from RAM) */
        st_audio_hold(1);
        for (at = 0; give && !rc && fz_next(&at, &t, i); at++)
            if (fl_write(fz_off(at / FZ_PER, at % FZ_PER) + 6u, ram, 2)) rc = 2;
        const uint32_t off = rc ? 0u : fz_room();
        if (!off || fl_write(off + 8u, e.d, FZ_DATA) || fl_write(off, (const uint8_t *)&e, 8) || ota_fread(off, &t, FZ_SIZE) || memcmp(&t, &e, FZ_SIZE)) rc = 2;
        st_audio_hold(0);
        fz_changed(i);
        if (rc) return rc;
    }
    if (fz_recent[0] != i) { fz_recent[2] = fz_recent[1]; fz_recent[1] = fz_recent[0]; fz_recent[0] = (uint8_t)i; }
    *id = i;
    return 0;
}

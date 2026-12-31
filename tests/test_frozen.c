/* SPDX-License-Identifier: GPL-3.0-only
 * YAFX: host test of the frozen amps' numbers in flash (firmware/px_frozen.h) on a simulated NOR flash: written once and found again, the same numbers
 * kept once, an id that a patch, a scene or the playing sound names never given away, the sectors tidied, a power cut at every step.
 *   cc -O1 -Iengine tests/test_frozen.c engine/px_dsp.c firmware/px_math.c -lm -o build/test_frozen && build/test_frozen */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "px_dsp.h"
#include "../firmware/px_midi.h"

static uint8_t nor[0x100000];
static int fails, ops, cut_at = -1, dead, erases;
#define CHECK(c, what) do { if (!(c)) { printf("FAIL %s\n", what); fails++; } } while (0)
static uint32_t ota_crc16(const uint8_t *p, uint32_t n, uint32_t c)
{
    while (n--) { c ^= (uint32_t)*p++ << 8; for (int i = 0; i < 8; i++) c = c & 0x8000u ? (c << 1) ^ 0x1021u : c << 1; c &= 0xFFFFu; }
    return c;
}
static int ota_fread(uint32_t off, void *p, uint32_t n) { memcpy(p, nor + off, n); return 0; }
static int ours(uint32_t off, uint32_t n) { return off >= 0xF4000u && off + n <= 0xF8000u; }
static int fl_erase4k(uint32_t off, uint32_t *t)
{
    (void)t;
    if (!ours(off, 0x1000) || (off & 0xFFF)) { printf("FAIL erase outside the pool %x\n", off); fails++; return -1; }
    if (dead) return 0;
    if (cut_at >= 0 && ops++ >= cut_at) { dead = 1; for (int i = 0; i < 0x1000; i++) nor[off + (uint32_t)i] |= (uint8_t)rand(); return 0; }   /* (half erased) */
    memset(nor + off, 0xFF, 0x1000); erases++;
    return 0;
}
static int fl_write(uint32_t off, const uint8_t *s, uint32_t n)
{
    if (!ours(off, n) || (off & 0xFFFu) + n > 0xF00u) { printf("FAIL write outside the pool %x\n", off); fails++; return -1; }
    for (uint32_t i = 0; i < n; i++) {
        if (dead || (cut_at >= 0 && ops++ >= cut_at)) { dead = 1; return 0; }
        nor[off + i] &= s[i];
    }
    return 0;
}
static volatile uint8_t a_mute;
static void fm1_wdt_feed(void) {}
static void fm1_delay_ms(int ms) { (void)ms; }
#define FM1_IRQ_ALNK0 11
static void fm1_irq_mask(int n) { (void)n; }
static void fm1_irq_unmask(int n) { (void)n; }
static void a_collect(void) {}
static uint8_t px_flash_ok = 1;
static uint32_t cur_preset;
static px_preset_t PRESET;
static void st_get(uint32_t k, px_preset_t *p);
static void load_preset(uint32_t i) { st_get(i, &PRESET); }
#define ST_IRQ_OFF() ((void)0)
static px_global_t a_gl;
static float ui_tn_ref = 440.0f;
#include "../firmware/px_store.h"
#include "../firmware/px_models.h"
static uint8_t ui_frozen = PX_FRZ_NONE;
static px_scene_record live;                    /* the playing sound's other scenes */
static void ui_scene_pack(px_preset_t *p, px_scene_record *s) { *p = PRESET; *s = live; }
static uint32_t changed = 999;
static void fz_changed(uint32_t id) { changed = id; }
#include "../firmware/px_frozen.h"

static uint32_t pack(const uint8_t *d, uint32_t n, uint8_t *o)
{
    uint32_t w = 0;
    for (uint32_t i = 0; i < n; i += 7u) {
        const uint32_t h = w++; o[h] = 0;
        for (uint32_t k = 0; k < 7u && i + k < n; k++) { o[h] |= (uint8_t)((d[i + k] >> 7) << k); o[w++] = d[i + k] & 0x7Fu; }
    }
    return w;
}
static void numbers(int seed, uint8_t *d)
{
    float f[PX_FRZ_NW];
    memset(d, 0, FZ_DATA);
    f[0] = seed & 1 ? 3.0f : 4.0f;
    for (int i = 1; i < PX_FRZ_NW; i++) f[i] = (float)seed + 0.01f * (float)i;
    memcpy(d, f, sizeof f); d[FZ_DATA - 1u] = (uint8_t)seed;
}
static int put(int seed, uint32_t *id) { uint8_t d[FZ_DATA], o[300]; numbers(seed, d); const uint32_t n = pack(d, FZ_DATA, o); return fz_put(o, n, id); }
static int holds(uint32_t id, int seed) { uint8_t d[FZ_DATA]; float w[PX_FRZ_NW]; numbers(seed, d); return px_frz_user((int)id, w) && !memcmp(w, d, sizeof w); }
static void name(uint32_t slot, uint32_t id)    /* patch `slot` plays that frozen amp */
{
    px_preset_t p; px_preset_factory(&p, (int)slot);
    p.type[PX_B_AMP] = PX_AMP_FROZEN; p.p[PX_B_AMP][PX_FRZ_K] = (uint8_t)id;
    st_pack_preset(slot, &p);
}
static void fresh(int fill)
{
    memset(nor, 0xFF, sizeof nor); memset(nor + FZ_BASE, fill, FZ_END - FZ_BASE); memset(nor + 0xF0000, 0x77, 0x4000); memset(nor + 0xF8000, 0x55, 0x4000);
    memset(st_slot, 0xFF, sizeof st_slot); memset(st_scene, 0, sizeof st_scene); memset(&live, 0, sizeof live); memset(fz_recent, 0xFF, sizeof fz_recent);
    px_preset_factory(&PRESET, 0); ui_frozen = PX_FRZ_NONE;
}

int main(void)
{
    uint32_t id, id2, got[80];
    float w[PX_FRZ_NW];
    for (int fill = 0; fill < 2; fill++) {      /* an erased area, and one full of something else (OpenPocket's cabinets) */
        fresh(fill ? 0x3C : 0xFF);
        CHECK(!px_frz_user(0, w) && !px_frz_user(PX_FRZ_NONE, w), "nothing there: no numbers");
        CHECK(put(7, &id) == 0 && holds(id, 7), "written and read back");
        CHECK(put(7, &id2) == 0 && id2 == id, "the same numbers again: the same id");
        CHECK(put(8, &id2) == 0 && id2 != id && holds(id2, 8) && holds(id, 7), "others: another id");
    }
    {   /* what is refused */
        uint8_t d[FZ_DATA], o[300]; numbers(5, d);
        CHECK(fz_put(o, pack(d, FZ_DATA - 7u, o), &id) == 1 && id == PX_FRZ_NONE, "too short: refused");
        d[3] = 0x41; CHECK(fz_put(o, pack(d, FZ_DATA, o), &id) == 1, "not 3 or 4 stages: refused");
        numbers(5, d); d[7] = 0x7F; d[6] = 0xC0; CHECK(fz_put(o, pack(d, FZ_DATA, o), &id) == 1, "not a number: refused");
        px_flash_ok = 0; CHECK(put(5, &id) == 2, "no flash: refused"); px_flash_ok = 1;
    }
    /* every patch names one; then a great many more come and go */
    fresh(0xFF);
    for (uint32_t s = 0; s < ST_NSLOT; s++) { CHECK(put(100 + (int)s, &got[s]) == 0, "52 patches"); name(s, got[s]); }
    PRESET.type[PX_B_AMP] = PX_AMP_FROZEN;
    CHECK(put(200, &id) == 0, "one more, playing"); PRESET.p[PX_B_AMP][PX_FRZ_K] = (uint8_t)id;
    live.start = 1; px_preset_t sc = PRESET;
    CHECK(put(201, &id2) == 0, "one more, in a scene"); sc.p[PX_B_AMP][PX_FRZ_K] = (uint8_t)id2; px_scene_capture(&live.other[1], &sc); sc.p[PX_B_AMP][PX_FRZ_K] = 0; px_scene_capture(&live.other[0], &sc);
    int good = 1; erases = 0;
    for (int i = 0; i < 300; i++) {
        uint32_t x; const int rc = put(1000 + i, &x);
        good &= rc == 0 && holds(x, 1000 + i) && x != id && x != id2 && changed == x;
        for (uint32_t s = 0; s < ST_NSLOT; s++) good &= x != got[s];
    }
    for (uint32_t s = 0; s < ST_NSLOT; s++) good &= holds(got[s], 100 + (int)s);
    CHECK(good && holds(id, 200) && holds(id2, 201), "300 that nobody keeps: what the patches, the scenes and the sound name is untouched");
    printf("  %d sector erases for 300 writes\n", erases);
    /* a restore: three an entry, and none of the three is given away before its patch arrives */
    { uint32_t a, b, c; good = put(2000, &a) == 0 && put(2001, &b) == 0 && put(2002, &c) == 0; CHECK(good && holds(a, 2000) && holds(b, 2001) && holds(c, 2002), "three in a row are all there"); }
    /* all of them in use */
    fresh(0xFF);
    for (uint32_t i = 0; i < PX_FRZ_NID; i++) {
        CHECK(put(3000 + (int)i, &got[i]) == 0, "60 of them");
        if (i < 52) name(i, got[i]);
        else { px_preset_t p; st_get(i - 52, &p); p.p[PX_B_AMP][PX_FRZ_K] = (uint8_t)got[i]; st_scene[i - 52].start = 1; px_scene_capture(&st_scene[i - 52].other[0], &p); px_scene_capture(&st_scene[i - 52].other[1], &p); }
    }
    CHECK(put(4000, &id) == 3 && id == PX_FRZ_NONE, "every id in use: refused, nothing lost");
    good = 1; for (uint32_t i = 0; i < PX_FRZ_NID; i++) good &= holds(got[i], 3000 + (int)i);
    CHECK(good, "all 60 are there"); CHECK(put(3010, &id) == 0 && id == got[10], "one of them again: its id");
    /* a cut anywhere in a write that has to give an id away and move a sector */
    static uint8_t before[sizeof nor];
    memset(st_slot[3], 0xFF, ST_SLOT); memset(st_slot[20], 0xFF, ST_SLOT); memset(st_slot[40], 0xFF, ST_SLOT); memset(fz_recent, 0xFF, 3);
    st_scene[3].start = 0;
    memcpy(before, nor, sizeof nor);
    good = 1; int cuts = 0, done = 0;
    for (cut_at = 0; !done && cut_at < 9000; cut_at += cut_at < 400 ? 1 : 7, cuts++) {
        memcpy(nor, before, sizeof nor); memset(fz_recent, 0xFF, 3);
        const int c = cut_at; ops = 0; dead = 0;
        put(5000, &id); done = !dead; dead = 0; cut_at = -1;
        memset(fz_recent, 0xFF, 3);
        for (int again = 0; again < 2; again++) {
            for (uint32_t i = 0; i < PX_FRZ_NID; i++) if (i != 3 && i != 20 && i != 40 && i != 55) good &= holds(got[i], 3000 + (int)i);
            good &= put(5000 + again, &id) == 0 && holds(id, 5000 + again);
        }
        if (!good) { printf("  cut at %d\n", c); break; }
        cut_at = c;
    }
    cut_at = -1;
    CHECK(good && done && cuts > 400, "a power cut at any step: what is in use stays, and the next write works");
    for (uint32_t i = 0; i < 0x4000; i++) good &= nor[0xF0000 + i] == 0x77 && nor[0xF8000 + i] == 0x55;
    CHECK(good, "the neighbours are untouched");
    printf(fails ? "%d failures\n" : "frozen amps in flash: all ok\n", fails);
    return fails != 0;
}

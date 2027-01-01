/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — host test of the preset store (firmware/px_store.h) on a simulated NOR flash:
 * save / reload, alternate copies, a power cut at every step of a save, the bytes the update loader reads
 * (0xF00.. of each sector) kept erased, writes only inside the store.
 *   cc -O1 -Iengine tests/test_store.c engine/px_dsp.c -lm -o build/test_store && build/test_store */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "px_dsp.h"
#include "../firmware/px_midi.h"

static uint8_t nor[0x100000];
static int fails, ops, cut_at = -1, dead;          /* power cut: after cut_at flash operations nothing more happens */
#define CHECK(c, what) do { if (!(c)) { printf("FAIL %s\n", what); fails++; } } while (0)
static int in_store(uint32_t off, uint32_t n) { return (off >= 0xC0000u && off + n <= 0xCA000u) || (off >= 0xF8000u && off + n <= 0xFC000u); }

/* ---- the firmware pieces px_store.h uses ---- */
static uint32_t ota_crc16(const uint8_t *p, uint32_t n, uint32_t c)
{
    while (n--) { c ^= (uint32_t)*p++ << 8; for (int i = 0; i < 8; i++) c = c & 0x8000u ? (c << 1) ^ 0x1021u : c << 1; c &= 0xFFFFu; }
    return c;
}
static uint32_t rot_at = ~0u; static int rot_after, rot_reads;   /* a read fault: the byte at rot_at comes back wrong from its rot_after-th read on */
static int ota_fread(uint32_t off, void *p, uint32_t n)
{
    memcpy(p, nor + off, n);
    if (rot_at >= off && rot_at < off + n && ++rot_reads >= rot_after) ((uint8_t *)p)[rot_at - off] ^= 0x01u;
    return 0;
}
static int fl_erase4k(uint32_t off, uint32_t *t)
{
    (void)t;
    if (!in_store(off, 0x1000) || (off & 0xFFF)) { printf("FAIL erase outside the store %x\n", off); fails++; return -1; }
    if (dead || (cut_at >= 0 && ops++ >= cut_at)) { dead = 1; return 0; }
    memset(nor + off, 0xFF, 0x1000);
    return 0;
}
static int fl_write(uint32_t off, const uint8_t *s, uint32_t n)
{
    if (!in_store(off, n)) { printf("FAIL write outside the store %x\n", off); fails++; return -1; }
    for (uint32_t i = 0; i < n; i++) {                 /* a cut can land in the middle of a write */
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
static px_global_t a_gl;                        /* v75: the global settings the engine takes at boot, and the tuner's A (ui.h) */
static float ui_tn_ref = 440.0f;
static uint8_t model_off;                       /* the clock as delivered: 0 a BlackBox (396), ST_CLK_OFF a Pocket X (360) */
#define CLK_MODEL_OFF model_off
#include "../firmware/px_store.h"

static void reboot(void) { memset(st_slot, 0, sizeof st_slot); st_cur = st_seq = 0; st_last = 0; st_midi = 0x55; mid_cfg.chan = 9; st_usb = 0xA5; px_ua_on = 7; px_store_boot(); }
static void loader_bytes_clear(void)
{
    for (uint32_t s = 0xC0000u; s < 0xCA000u; s += 0x1000u)
        for (uint32_t i = 0xF00; i < 0xF80; i++)
            if (nor[s + i] != 0xFF) { printf("FAIL byte %x not erased (update loader record zone)\n", s + i); fails++; return; }
}

int main(void)
{
    px_preset_t p, q, f;
    memset(nor, 0xFF, sizeof nor);
    memset(nor + 0xE8000, 0x77, 0x4000); memset(nor + 0xF0000, 0x77, 0x4000);   /* a ten-block version's store: must not move */
    nor[0xBFFFF] = 0x11; nor[0xCA000] = 0x22;          /* neighbours: must not move */
    reboot();
    CHECK(!st_saved(5) && cur_preset == 0, "empty flash: factory presets, start on slot 1");
    px_preset_factory(&f, 5);
    st_get(5, &q);
    CHECK(!memcmp(&q, &f, sizeof q), "empty flash: slot 6 is its factory preset");

    /* save, reboot, the sound is there and the pedal starts on it */
    px_preset_factory(&p, 5);
    p.p[PX_B_SYN][0] = 99; strcpy(p.name, "MY LEAD");
    CHECK(st_save(5, &p) == 0, "save slot 6");
    reboot();
    st_get(5, &q);
    CHECK(st_saved(5) && !memcmp(&q, &p, sizeof q), "after a reboot: slot 6 holds the saved sound");
    CHECK(cur_preset == 5 && !memcmp(&PRESET, &p, sizeof p), "the pedal starts on the slot saved last");
    st_get(4, &q); px_preset_factory(&f, 4);
    CHECK(!memcmp(&q, &f, sizeof q), "other slots stay factory");

    /* D3: the parallel routing rides in spare bits, and survives a reboot; an unusable one is dropped */
    px_preset_t r, x;
    px_preset_factory(&r, 6);
    { int gi = 0; while (r.order[gi] != PX_B_GATE) gi++;
      r.rt_split = (uint8_t)(gi + 1); r.rt_merge = 9; r.rt_ga = 77; r.rt_gb = 100;
      r.rt_b0 = 0x55; r.rt_b1 = 0x05; }
    CHECK(px_routing_ok(&r, r.order) && st_save(6, &r) == 0, "save slot 7 with a routing");
    reboot();
    st_get(6, &x);
    CHECK(!memcmp(&x, &r, sizeof x), "after a reboot: the routing (split, merge, levels, branch B) is back");
    r.rt_merge = r.rt_split;
    CHECK(st_save(6, &r) == 0, "save an unusable routing");
    st_get(6, &x);
    CHECK(!x.rt_split && !x.rt_merge && !x.rt_ga && !x.rt_gb && !x.rt_b0 && !x.rt_b1 && !memcmp(x.on, r.on, PX_NBLK) && !memcmp(x.order, r.order, PX_NBLK), "it is dropped, the sound is not touched");
    r.rt_split = r.rt_merge = 0; st_save(6, &r);

    /* many saves: the copies alternate, the newest wins; the last slot (in sector 1) works too */
    for (int i = 0; i < 25; i++) {
        p.p[PX_B_DRIVE][0] = (uint8_t)i;
        px_order_default(p.order); if (i % 2) { int s = 0; while (p.order[s] != PX_B_SYN) s++; p.order[0] = PX_B_SYN; p.order[s] = PX_B_GATE; }   /* the synth first, or the default order */
        CHECK(st_save((uint32_t)(i % 2 ? ST_NSLOT - 1u : 0), &p) == 0, "repeated save");
    }
    reboot();
    st_get(0, &q); CHECK(q.p[PX_B_DRIVE][0] == 24 && q.order[0] == PX_B_GATE, "slot 1: the newest of 25 saves");
    st_get(ST_NSLOT - 1u, &q);
    CHECK(q.p[PX_B_DRIVE][0] == 23 && q.order[0] == PX_B_SYN && px_order_valid(q.order), "last slot (second sector): its newest save, with its block order");
    /* the newest copy passes its check and then reads back wrong: the older copy is used, not an empty store; both wrong: an empty one, never a mix */
    {
        const uint32_t newest = st_cur, seq = st_seq;
        rot_at = st_slot_off(newest, 0) + 3u; rot_after = 2; rot_reads = 0; reboot();
        st_get(0, &q);
        CHECK(rot_reads >= 2 && st_ok && st_cur && st_cur != newest && st_seq == seq - 1u && st_saved(0) && q.p[PX_B_DRIVE][0] == 22, "the newest copy fails its second read: the older one, one save back");
        st_get(5, &q); CHECK(st_saved(5) && !strcmp(q.name, "MY LEAD"), "and the other presets are there");
        rot_at = ~0u; reboot();
        st_get(0, &q); CHECK(st_cur == newest && q.p[PX_B_DRIVE][0] == 24, "read right again: the newest copy, nothing was written");
    }
    /* a store of any other format (an older OpenPocket) is left alone: the factory presets, and nothing is written over it */
    {
        static uint8_t keep[0x100000];
        px_preset_t pq;
        px_preset_factory(&pq, 9);
        CHECK(st_save(9, &pq) == 0, "foreign format: a store written");
        { st_hdr_t h; memcpy(&h, nor + st_cur, sizeof h); h.ver = 9u; memcpy(nor + st_cur, &h, sizeof h); }
        memcpy(keep, nor, sizeof nor);
        reboot();
        CHECK(!st_ok && !st_saved(9), "foreign format: not read, the store is not writable");
        CHECK(st_save(9, &pq) != 0 && !memcmp(keep, nor, sizeof nor), "foreign format: a save is refused and flash is untouched");
        memset(nor + 0xC0000, 0xFF, 0xA000); reboot();
        CHECK(st_ok, "foreign format: an erased store is usable again");
    }

    loader_bytes_clear();

    /* v48: a slot's footswitch assignment and the STOMP setting come back after a reboot; an earlier save has none */
    CHECK(st_fs_of(5) == 0xFFu, "a slot saved without footswitches: nothing assigned");
    CHECK(st_save_fs(5, &p, 0xC5u) == 0, "save slot 6 with its footswitches (left SFX, right BYPASS)");
    st_ui = 1u; CHECK(st_save_fs(5, &p, 0xC5u) == 0, "and with STOMP mode on");
    reboot();
    st_get(5, &q);
    CHECK(st_fs_of(5) == 0xC5u && !memcmp(&q, &p, sizeof q) && st_ui == 1u, "after a reboot: the footswitches, the sound and STOMP mode");
    CHECK(st_fs_of(6) == 0xFFu, "a factory slot: nothing assigned");
    st_ui = 0u;

    /* v100: each slot keeps the footswitch mode it was saved in; earlier saves and factory slots have none */
    CHECK(st_mode_of(5) == 0xFFu && st_mode_of(6) == 0xFFu, "a save without a mode, and a factory slot: no footswitch mode");
    CHECK(st_save_scene(5, &p, 0xC5u, 0, 0, 2u, 0) == 0 && st_save_scene(7, &p, 0xFFu, 0, 0, 1u, 0) == 0, "save slot 6 in SCENE mode, slot 8 in STOMP");
    reboot();
    CHECK(st_mode_of(5) == 2u && st_mode_of(7) == 1u && st_fs_of(5) == 0xC5u, "after a reboot: each slot's own footswitch mode");
    CHECK(st_save_fs(7, &p, 0xFFu) == 0 && st_mode_of(7) == 0xFFu, "a save without a mode clears it");
    CHECK(st_save_scene(7, &p, 0xFFu, 0, 0, 9u, 0) == 0 && st_mode_of(7) == 0xFFu, "a mode out of range is stored as none");

    /* v75: the global settings (st_cfg): defaults when the store never had them, kept across a save and a reboot, damaged -> the defaults */
    {
        reboot();
        CHECK(st_cfg.g.hpf == 0 && st_cfg.g.lim == 0 && st_cfg.tn == 0 && st_cfg.g.eq[0] == 24 && st_cfg.g.eq[4] == 24 && ui_tn_ref == 440.0f,
              "global settings: a store that never had them reads the defaults");
        st_cfg.g.hpf = 60; st_cfg.g.eq[2] = 30; st_cfg.g.eq[4] = 10; st_cfg.g.lim = 6; st_cfg.tn = 29;
        px_preset_t gp; px_preset_factory(&gp, 2);
        CHECK(st_save(2, &gp) == 0, "global settings: saved with a preset");
        reboot();
        CHECK(st_cfg.g.hpf == 60 && st_cfg.g.eq[2] == 30 && st_cfg.g.eq[4] == 10 && st_cfg.g.lim == 6 && st_cfg.tn == 29 &&
              a_gl.hpf == 60 && ui_tn_ref == 443.0f, "global settings: kept after a reboot, the engine's copy and the tuner's A (443) set");
        /* a torn or damaged block reads as the defaults, the presets stay */
        nor[st_cur + ST_CFG_OFF + 3] ^= 0x04u;
        reboot();
        CHECK(st_cfg.g.hpf == 0 && st_cfg.tn == 0 && st_saved(2), "global settings: a damaged block reads the defaults, the presets are kept");
        st_cfg.g.hpf = 25; CHECK(st_save(2, &gp) == 0, "(saved again)"); reboot();
        CHECK(st_cfg.g.hpf == 25, "global settings: a save writes a good block again");
        /* CLOCK SPEED (px_clock.h): read alone, before the store */
        CHECK(st_clock_want() == 1 && !(st_cfg.lights & ST_CLK_OFF), "clock: an earlier save is 396");
        const uint8_t li = st_cfg.lights; st_cfg.lights |= ST_CLK_OFF; CHECK(st_commit() == 0, "(clock saved)"); reboot();
        CHECK(st_clock_want() == 0 && st_cfg.lights == (li | ST_CLK_OFF), "clock: 360 is kept, the lights with it");
        const uint8_t was = nor[st_cur + ST_CFG_OFF + 3]; nor[st_cur + ST_CFG_OFF + 3] ^= 1u; CHECK(st_clock_want() == 1, "clock: a damaged block reads the default"); nor[st_cur + ST_CFG_OFF + 3] = was;
        st_cfg.lights = li; CHECK(st_commit() == 0 && st_clock_want() == 1, "clock: the newest copy counts");
        /* a Pocket X: the same save, which never had the setting changed, is 360; both choices are kept */
        model_off = ST_CLK_OFF; reboot();
        CHECK(st_clock_want() == 0 && st_cfg.lights == (li | ST_CLK_OFF), "clock, Pocket X: an earlier save is 360, the lights as they were");
        nor[st_cur + ST_CFG_OFF + 3] ^= 1u; CHECK(st_clock_want() == 0, "clock, Pocket X: a damaged block reads 360"); nor[st_cur + ST_CFG_OFF + 3] ^= 1u;
        st_cfg_defaults(); CHECK(st_cfg.lights == (ST_LIGHTS_DEFAULT | ST_CLK_OFF), "clock, Pocket X: the defaults are 360"); reboot();
        st_cfg.lights = li; CHECK(st_commit() == 0, "(clock saved)"); reboot();
        CHECK(st_clock_want() == 1 && st_cfg.lights == li, "clock, Pocket X: 396 is kept once chosen");
        st_cfg.lights |= ST_CLK_OFF; CHECK(st_commit() == 0, "(clock saved)"); reboot();
        CHECK(st_clock_want() == 0, "clock, Pocket X: 360 again");
        model_off = 0; reboot(); CHECK(st_clock_want() == 1 && st_cfg.lights == li, "(back to a BlackBox)");
        {   /* a stored HIGH-PASS step past the range (with a matching check byte) reads as off, not as a wrapped 8-bit value */
            uint8_t *r = &nor[st_cur + ST_CFG_OFF];
            r[15] ^= (uint8_t)(r[3] ^ 60u); r[3] = 60u;   /* 60 * 5 = 300 used to wrap to 44 Hz */
            reboot();
            CHECK(st_cfg.g.hpf == 0, "global settings: an out-of-range HIGH-PASS reads as off (no 8-bit wrap)");
            st_cfg.g.hpf = 25; CHECK(st_save(2, &gp) == 0, "(saved again)"); reboot();
        }
        /* v110: the reamp levels ride in the block's spare bytes: 0 dB when never set, kept across a reboot, a stray value reads 0 dB */
        CHECK(px_ra_in == PX_RA_ZERO && px_ra_out == PX_RA_ZERO, "reamp levels: 0 dB in a store that never set them");
        st_cfg.ra_in = 30; st_cfg.ra_out = 5; CHECK(st_save(2, &gp) == 0, "(saved with reamp levels)"); reboot();
        CHECK(px_ra_in == 30 && px_ra_out == 5 && st_cfg.g.hpf == 25, "reamp levels: +6 dB in and -19 dB out kept after a reboot, the other settings beside them");
        nor[st_cur + ST_CFG_OFF + 13] = 0x80u; { uint8_t c = 0xA5u; for (uint32_t i = 0; i < 15u; i++) c ^= nor[st_cur + ST_CFG_OFF + i]; nor[st_cur + ST_CFG_OFF + 15] = c; }
        reboot();
        CHECK(px_ra_in == PX_RA_ZERO && px_ra_out == 5, "reamp levels: a value beyond +12 dB reads 0 dB");
        st_cfg.ra_in = st_cfg.ra_out = PX_RA_ZERO;
        /* the PA output (sector 1's block): off in a store that never had it, kept across a reboot, damaged -> off, the rest kept */
        CHECK(!st_cfg.g.ir && !st_cfg.g.rv && st_cfg.g.rv_mix == PX_PA_MIX_DEFAULT && st_cfg.g.rv_dec == PX_PA_DEC_DEFAULT, "PA output: off in a store that never had it");
        st_cfg.g.ir = 1; st_cfg.g.rv = 1; st_cfg.g.rv_mix = 40; st_cfg.g.rv_dec = 70; st_cfg.g.rv_tone = 20;
        CHECK(st_save(2, &gp) == 0, "(saved with the PA output on)"); reboot();
        CHECK(st_cfg.g.ir == 1 && st_cfg.g.rv == 1 && st_cfg.g.rv_mix == 40 && st_cfg.g.rv_dec == 70 && st_cfg.g.rv_tone == 20 &&
              a_gl.ir == 1 && a_gl.rv_dec == 70 && st_cfg.g.hpf == 25, "PA output: kept after a reboot, the engine's copy set, the other settings beside it");
        /* the level training: none in a store that never had it; the baseline and what was learned kept, whatever slot is saved or reset */
        CHECK(!px_trained(&st_cfg.g) && !st_cfg.g.trn, "training: none in a store that never had it");
        {   uint8_t b[7], c[7]; px_learn_pack(51, b); for (int i = 0; i < 7; i++) CHECK(b[i] == 0xFF, "training: nothing learned, the slots' bytes stay erased");
            const uint8_t two[7] = {0x24, 0x31, 0x02, 0x40, 0x13, 0x22, 0x01};
            CHECK(!st_cfg.g.nf, "synth noise: not learned in a store that never had it"); st_cfg.g.nf = 108; st_cfg.g.trn = 3; st_cfg.g.nl = 55; st_cfg.g.np = 32; st_cfg.g.lp = 13; px_learn_unpack(2, two); px_learn_unpack(51, two); px_learn_pack(2, b);
            CHECK(!memcmp(b, two, 7), "training: two corrections a slot, packed as they were read");
            CHECK(st_save(2, &gp) == 0 && st_reset(51) == 0, "(saved with a training, the last slot reset)");
            px_learn_clear(); st_cfg.g.np = st_cfg.g.nf = 0; reboot(); CHECK(st_cfg.g.nf == 108 && a_gl.nf == 108, "synth noise: kept after a reboot, the engine's copy set"); px_learn_pack(51, c); px_learn_pack(2, b);
            CHECK(st_cfg.g.trn == 3 && st_cfg.g.nl == 55 && st_cfg.g.np == 32 && st_cfg.g.lp == 13 && a_gl.np == 32, "training: the baseline kept after a reboot, the engine's copy set");
            CHECK(!memcmp(b, two, 7) && !memcmp(c, two, 7) && !st_saved(51), "training: what was learned kept, also in a slot that holds no preset");
            px_preset_t sq; st_get(51, &sq); px_preset_factory(&f, 51); CHECK(!memcmp(&sq, &f, sizeof f), "training: which is still its factory sound");
            px_learn_clear(); st_cfg.g.trn = st_cfg.g.nl = st_cfg.g.np = st_cfg.g.lp = 0; CHECK(st_save(2, &gp) == 0, "(saved)"); reboot(); }
        nor[st_cur + ST_PA_OFF + 4] ^= 0x01u;
        reboot();
        CHECK(!st_cfg.g.ir && !st_cfg.g.rv && st_cfg.g.rv_mix == PX_PA_MIX_DEFAULT && st_cfg.g.hpf == 25 && st_saved(2), "PA output: a damaged block reads off, the rest kept");
        st_cfg.g.hpf = 0; st_cfg.tn = 0; st_cfg.g.eq[2] = 24; st_cfg.g.eq[4] = 24; st_cfg.g.lim = 0; st_save(2, &gp); st_reset(2);
        reboot();
    }

    loader_bytes_clear();

    /* the MIDI settings ride in the header of the copy: saved with it, back after a power cycle */
    {
        px_preset_t q;
        px_preset_factory(&q, 4);
        mid_cfg.chan = 7; mid_cfg.send = 0;
        st_midi = px_midi_cfg_pack(&mid_cfg);
        CHECK(st_commit() == 0, "settings: a commit without a new sound");
        reboot();
        CHECK(mid_cfg.chan == 7 && !mid_cfg.send, "settings: channel 7, send off survive a power cycle");
        CHECK(st_save(4, &q) == 0, "settings: a preset save");
        reboot();
        CHECK(mid_cfg.chan == 7 && !mid_cfg.send, "settings: still there after a preset save (the header is rewritten with them)");
        {   /* a store written before the settings existed has zero there: the defaults, not the last boot's values */
            st_hdr_t h;
            uint32_t base = st_cur;
            memcpy(&h, nor + base, sizeof h);
            h.pad[0] = 0;
            memcpy(nor + base, &h, sizeof h);
            reboot();
            CHECK(mid_cfg.chan == 0 && mid_cfg.send, "settings: a header with 0 there (every earlier OpenPocket) = omni, send on");
        }
        {   /* a power cut during the commit of settings: the old settings or the new, the presets intact */
            uint32_t olds = 0, news = 0, bad = 0;
            for (int cut = 0; cut < 9000; cut += 11) {
                uint8_t keep[0x100000];
                memcpy(keep, nor, sizeof nor);
                mid_cfg.chan = 12; mid_cfg.send = 1;
                st_midi = px_midi_cfg_pack(&mid_cfg);
                ops = 0; dead = 0; cut_at = cut;
                st_commit();
                cut_at = -1; dead = 0;
                reboot();
                if (mid_cfg.chan == 12) news++; else if (mid_cfg.chan == 0) olds++; else bad++;
                st_get(4, &q);
                if (!st_saved(4)) bad++;
                memcpy(nor, keep, sizeof nor);
            }
            CHECK(bad == 0 && olds > 0 && news > 0, "settings: a power cut during a settings save leaves the old or the new, never a broken store");
        }
    }
    /* v42: the USB AUDIO setting rides in the header too (its second spare byte) */
    {
        px_preset_t q;
        px_preset_factory(&q, 5);
        reboot();
        CHECK(!px_ua_on && !st_usb, "USB audio: off in a store that never set it (every earlier OpenPocket wrote 0 there)");
        mid_cfg.chan = 3; st_midi = px_midi_cfg_pack(&mid_cfg);
        st_usb = 1;
        CHECK(st_commit() == 0, "USB audio: a commit of the setting");
        reboot();
        CHECK(px_ua_on == 1 && st_usb == 1, "USB audio: on survives a power cycle");
        CHECK(mid_cfg.chan == 3, "USB audio: the MIDI settings beside it are kept");
        CHECK(st_save(5, &q) == 0, "USB audio: a preset save");
        reboot();
        CHECK(px_ua_on == 1 && st_saved(5), "USB audio: still on after a preset save");
        {   /* only bit 0 is the setting */
            st_hdr_t h;
            memcpy(&h, nor + st_cur, sizeof h);
            h.pad[1] = 0xFE;
            memcpy(nor + st_cur, &h, sizeof h);
            reboot();
            CHECK(px_ua_on == 0, "USB audio: the byte's other bits do not switch it on");
        }
        st_usb = 0;
        CHECK(st_commit() == 0, "USB audio: a commit of off");
        reboot();
        CHECK(!px_ua_on && !st_usb, "USB audio: off survives a power cycle");
    }
    {
        const unsigned slot = 51;
        px_preset_t patch;
        px_preset_factory(&patch, slot);
        px_scene_record first = {0}, next, got;
        first.start = PX_SCENE_TWO | 1u;
        memcpy(first.name[1], "Rhythm", 7);
        for (unsigned i = 0; i < 2u; i++) px_scene_capture(&first.other[i], &patch);
        first.other[0].volume = 12;
        CHECK(st_save_scene(slot, &patch, 0xFFu, 0, &first, 0xFFu, 0) == 0, "scene bank saves");
        reboot();
        st_scene_of(slot, &got);
        CHECK(!memcmp(&first, &got, sizeof got), "two-scene bank and hidden C survive reboot");
        next = first;
        next.start = 3;
        next.other[0].volume = 78;
        static uint8_t snapshot[sizeof nor];
        memcpy(snapshot, nor, sizeof nor);
        for (int cut = 0; cut < 18500; cut += 47) {
            cut_at = cut;
            dead = ops = 0;
            const int rc = st_save_scene(slot, &patch, 0xFFu, 0, &next, 0xFFu, 0);
            if (rc) {
                st_scene_of(slot, &got);
                CHECK(!memcmp(&first, &got, sizeof got), "failed scene save rolls back the in-memory slot");
            }
            cut_at = -1;
            reboot();
            st_scene_of(slot, &got);
            CHECK(!memcmp(&first, &got, sizeof got) || !memcmp(&next, &got, sizeof got),
                  "power loss leaves one complete scene bank");
            memcpy(nor, snapshot, sizeof nor);
            reboot();
        }
        for (uint32_t sector = ST_SCENE_A; sector < ST_SCENE_B + ST_SCENE_SECS * 0x1000u; sector += 0x1000u)
            for (uint32_t offset = 0xF00; offset < 0xF80; offset++)
                CHECK(nor[sector + offset] == 0xFF, "scene sectors keep the loader record area erased");
        CHECK(st_reset(slot) == 0, "factory reset clears the scene bank");
        reboot();
        st_scene_of(slot, &got);
        CHECK(!got.start && !st_saved(slot), "factory patch returns without scenes");
    }
    {   /* G1: a scene keeps its own effect types through a commit and a power cycle; a scene without the flag plays the patch's */
        const unsigned slot = 50, b = PX_B_DRIVE;
        px_preset_t patch, play;
        px_preset_factory(&patch, slot);
        px_scene_record rec = {0}, got;
        rec.start = PX_SCENE_TWO | 1u;
        for (unsigned i = 0; i < 2u; i++) px_scene_capture(&rec.other[i], &patch);
        uint8_t alt[PX_NBLK];
        memcpy(alt, patch.type, sizeof alt);
        unsigned t = patch.type[b];
        do t = (t + 1u) % 8u; while (t == patch.type[b] || px_type_retired((int)b, (int)t));
        alt[b] = (uint8_t)t;
        px_scene_set_types(&rec.other[0], alt);
        CHECK(st_save_scene(slot, &patch, 0xFFu, 0, &rec, 0xFFu, 0) == 0, "G1: scene bank with its own types saves");
        reboot();
        st_scene_of(slot, &got);
        CHECK(!memcmp(&rec, &got, sizeof got), "G1: the scene's types survive a power cycle");
        play = patch;
        px_scene_apply(&play, &got.other[0]);
        CHECK(play.type[b] == t && play.type[b] != patch.type[b], "G1: applying scene B changes the block's type");
        px_scene_apply(&play, &got.other[1]);
        CHECK(play.type[b] == patch.type[b], "G1: scene C keeps the patch's type");
        got.other[0].valve_on &= (uint8_t)~PX_SCENE_OWN_TYPES;
        play = patch;
        px_scene_apply(&play, &got.other[0]);
        CHECK(!memcmp(play.type, patch.type, sizeof play.type), "G1: a scene without the flag plays the patch's types");
        CHECK(st_reset(slot) == 0, "G1: reset");
    }
    {   /* the fourth scene: a record of its own in 0xF8000 / 0xFA000, written only while a patch has one */
        static uint8_t snapshot[sizeof nor];
        px_preset_t p;
        px_scene_record rec = {0}, next, got, three = {0};
        for (uint32_t k = 0; k < ST_NSLOT; k++) if (st_scene[k].start) st_reset(k);
        px_preset_factory(&p, 30);
        three.start = 1;
        for (unsigned i = 0; i < 2u; i++) px_scene_capture(&three.other[i], &p);
        memset(nor + 0xF8000u, 0xA5, 0x4000);
        CHECK(st_save_scene(1, &p, 0xFFu, 0, &three, 0xFFu, 0) == 0 && st_save_scene(2, &p, 0xFFu, 0, &three, 0xFFu, 0) == 0, "D: (three scenes saved in both copies)");
        { int kept = 1; for (uint32_t i = 0; i < 0x4000u; i++) kept &= nor[0xF8000u + i] == 0xA5; CHECK(kept, "D: patches of three scenes write nothing at 0xF8000"); }
        reboot();
        st_scene_of(1, &got); CHECK(!memcmp(&three, &got, sizeof got), "D: other bytes there are not read as fourth scenes");
        rec = three;
        rec.start = px_scene_start(1, 4);
        memcpy(rec.name[0], "Clean", 5); memcpy(rec.d.name, "Solo", 4);
        px_scene_capture(&rec.d.sound, &p); rec.d.sound.volume = 91;
        const uint32_t slots[3] = {0, 25, 51};         /* the ends of both sectors */
        for (unsigned i = 0; i < 3; i++) { rec.d.sound.volume = (uint8_t)(91 + i); CHECK(st_save_scene(slots[i], &p, 0xFFu, 0, &rec, 0xFFu, 0) == 0, "D: saves"); }
        reboot();
        for (unsigned i = 0; i < 3; i++) { rec.d.sound.volume = (uint8_t)(91 + i); st_scene_of(slots[i], &got); CHECK(!memcmp(&rec, &got, sizeof got), "D: four scenes survive a power cycle"); }
        st_scene_of(1, &got); CHECK(!memcmp(&three, &got, sizeof got), "D: a patch of three scenes beside them is as it was");
        rec.start = px_scene_start(4, 4);
        CHECK(rec.start == 12 && st_save_scene(51, &p, 0xFFu, 0, &rec, 0xFFu, 0) == 0, "D: as the default"); reboot();
        st_scene_of(51, &got); CHECK(!memcmp(&rec, &got, sizeof got) && px_scene_default(got.start) == 4 && px_scene_count(got.start) == 4, "D: the default scene survives a power cycle");
        rec.start = px_scene_start(1, 2);
        CHECK(st_save_scene(51, &p, 0xFFu, 0, &rec, 0xFFu, 0) == 0, "D: hidden"); reboot();
        st_scene_of(51, &got); CHECK(!memcmp(&rec, &got, sizeof got), "D: hidden, its sound stays");
        rec.start = px_scene_start(1, 4);
        CHECK(st_save_scene(51, &p, 0xFFu, 0, &rec, 0xFFu, 0) == 0, "D: in use again"); reboot();
        for (uint32_t s = 0xF8000u; s < 0xFC000u; s += 0x1000u)
            for (uint32_t o = 0xF00; o < 0xF80; o++) CHECK(nor[s + o] == 0xFF, "D: the loader's record area stays erased");
        next = rec; next.start = px_scene_start(2, 4); next.d.sound.volume = 17; next.other[0].volume = 18;
        memcpy(snapshot, nor, sizeof nor);
        int was = 0, is = 0;
        for (int cut = 0; cut < 27000; cut += 61) {
            cut_at = cut; dead = ops = 0;
            if (st_save_scene(51, &p, 0xFFu, 0, &next, 0xFFu, 0)) { st_scene_of(51, &got); CHECK(!memcmp(&rec, &got, sizeof got), "D: a failed save rolls back"); }
            cut_at = -1; reboot();
            st_scene_of(51, &got);
            if (!memcmp(&rec, &got, sizeof got)) was++; else if (!memcmp(&next, &got, sizeof got)) is++; else CHECK(0, "D: a power cut leaves the old four scenes or the new, never a mix");
            memcpy(nor, snapshot, sizeof nor); reboot();
        }
        CHECK(was > 50 && is > 0, "D: (the cuts covered the whole save)");
        /* an earlier version saved the store: another sequence number, nothing at 0xF8000 */
        nor[st_d_off(st_cur, 1) + ST_D_END + 2] ^= 1u; reboot();
        st_scene_of(51, &got);
        CHECK(got.start == 1 && !px_scene_has_fourth(&got.d) && !memcmp(got.other, rec.other, sizeof got.other) && !memcmp(got.name, rec.name, sizeof got.name) && st_saved(51), "D: from another save: three scenes, the rest of the patch as it was");
        st_scene_of(0, &got); CHECK(px_scene_count(got.start) == 4 && got.d.sound.volume == 91, "D: the other sector's stay");
        memcpy(nor, snapshot, sizeof nor); reboot();
        next = rec; next.start = px_scene_start(4, 4);
        CHECK(st_save_scene(51, &p, 0xFFu, 0, &next, 0xFFu, 0) == 0, "D: (the default)");
        nor[st_d_off(st_cur, 1)] ^= 1u; reboot();
        st_scene_of(51, &got); CHECK(got.start == 3 && !px_scene_has_fourth(&got.d), "D: damaged while it is the default: the preset's own sound is C's");
        for (uint32_t k = 0; k < ST_NSLOT; k++) if (st_scene[k].start) st_reset(k);
        reboot(); st_scene_of(0, &got); CHECK(!got.start && !px_scene_has_fourth(&got.d), "D: a factory reset clears it");
    }
    {   /* F1: the pedal converts nothing. A slot that holds a retired type (an old store the web app did not convert) loads with that block off and its first live type,
         * its settings and the other blocks as they were; a Fuzz Face or Hammond value is not turned */
        const uint32_t k = 30;
        px_preset_t p, g;
        px_preset_base(&p); p.on[PX_B_SYN] = 1; p.on[PX_B_DRIVE] = 1; p.type[PX_B_DRIVE] = PX_DRV_FUZZFACE;
        memcpy(p.p[PX_B_DRIVE], (const uint8_t[]){65, 50, 40, 50, 0}, PX_NPAR);
        st_pack_preset(k, &p);
        st_slot[k][offsetof(px_preset_t, type) + PX_B_SYN] = PX_SYN_BS_STRINGS;
        memcpy(st_slot[k] + offsetof(px_preset_t, p) + PX_B_SYN * PX_NPAR, (const uint8_t[]){50, 40, 60, 50, 48}, PX_NPAR);
        CHECK(!st_commit(), "written");
        reboot();
        st_get(k, &g);
        CHECK(!g.on[PX_B_SYN] && g.type[PX_B_SYN] == px_live_type(PX_B_SYN, 0) && !memcmp(g.p[PX_B_SYN], (const uint8_t[]){50, 40, 60, 50, 48}, PX_NPAR), "a retired STRINGS loads as the first live synth, off, settings kept");
        CHECK(g.on[PX_B_DRIVE] && g.type[PX_B_DRIVE] == PX_DRV_FUZZFACE && g.p[PX_B_DRIVE][2] == 40, "F1: the other blocks, and a Fuzz Face value, are not turned by the pedal");
        st_get(40, &g);
        CHECK(!st_saved(40), "a slot never saved stays factory");
    }
    {   /* the face buttons' blocks: a block of their own in sector 1's gap */
        px_preset_t p; px_preset_factory(&p, 2);
        CHECK(st_cfg.btn[PX_B_MOD] == 1 && st_cfg.btn[PX_B_FILTER] == 5 && !st_cfg.btn[PX_B_GATE] && !st_cfg.btn[10] &&
              st_btn_of(px_act_of(PX_B_AMP)) == 2 && st_btn_of(px_act_of(PX_B_CAB)) == 3 && st_btn_of(px_act_of(PX_B_DELAY)) == 4 && st_btn_of(px_act_of(PX_B_REVERB)) == 5, "face buttons: the defaults in a store that never had them");
        const uint8_t hpf = st_cfg.g.hpf;
        st_cfg.btn[PX_B_GATE] = 5; st_cfg.btn[10] = 6; st_cfg.btn[st_btn_at(px_act_of(PX_B_REVERB))] = 0; CHECK(st_save(2, &p) == 0, "(saved)"); reboot();
        CHECK(st_cfg.btn[PX_B_GATE] == 5 && st_cfg.btn[10] == 6 && !st_btn_of(px_act_of(PX_B_REVERB)) && st_btn_of(px_act_of(PX_B_DELAY)) == 4 && st_cfg.btn[PX_B_MOD] == 1 && st_cfg.g.hpf == hpf, "face buttons: kept after a reboot, the other settings beside them");
        nor[st_cur + ST_BTN_OFF + 3] ^= 1u; reboot();
        CHECK(st_cfg.btn[PX_B_GATE] == 0 && st_cfg.btn[10] == 0 && st_saved(2) && st_cfg.g.hpf == hpf, "face buttons: damaged: the defaults, the rest stays");
        CHECK(st_reset(2) == 0, "(reset)");
    }
    {   /* a footswitch that controls any setting: four bytes a preset in the extension sectors' spare bytes */
        static uint8_t snapshot[sizeof nor];
        const uint8_t a[4] = {35, 80, 0x80 | 56, 0}, b[4] = {60, 12, 0xFF, 0xFF}, none[4] = {0xFF, 0xFF, 0xFF, 0xFF};
        uint8_t got[4];
        px_preset_t p;
        px_scene_record sc;
        for (uint32_t k = 0; k < ST_NSLOT; k++) if (st_scene[k].start) st_reset(k);
        px_preset_factory(&p, 3);
        CHECK(st_save_scene(3, &p, 0xFFu, 0, 0, 1u, a) == 0 && st_save_scene(40, &p, 0xFFu, 0, 0, 1u, b) == 0, "any setting: two slots saved");
        reboot();
        st_fx_of(3, got); CHECK(!memcmp(got, a, 4), "any setting: slot 4 (the first extension sector) after a power cycle");
        st_fx_of(40, got); CHECK(!memcmp(got, b, 4), "any setting: slot 41 (the third)");
        st_fx_of(4, got); CHECK(!memcmp(got, none, 4), "any setting: another slot has none");
        CHECK(st_save(7, &p) == 0, "another preset saved"); reboot();
        st_fx_of(3, got); CHECK(!memcmp(got, a, 4), "any setting: kept when another preset is saved");
        {   /* the header's CRC covers the slots and the scene records only */
            st_hdr_t h; memcpy(&h, nor + st_cur, sizeof h);
            uint32_t c = st_crc(); c = ota_crc16((const uint8_t *)st_scene, sizeof st_scene, c);
            CHECK(h.ver == ST_VER && h.crc == (uint16_t)c, "any setting: the header's CRC covers the slots and scenes only");
            st_scene_of(3, &sc); CHECK(!sc.start, "any setting: without scenes the preset has none");
        }
        memcpy(snapshot, nor, sizeof nor);
        nor[st_scene_off(st_cur, 0) + ST_FX_OFF + 1] ^= 1u; reboot();
        st_fx_of(3, got); CHECK(!memcmp(got, none, 4) && st_saved(3), "any setting: damaged bytes read as none, the presets stay");
        st_fx_of(40, got); CHECK(!memcmp(got, b, 4), "any setting: the other sector's stay");
        memcpy(nor, snapshot, sizeof nor);
        nor[st_scene_off(st_cur, 0) + ST_FX_OFF + ST_SCENE_PER * 4u] = 0xFF; reboot();
        st_fx_of(3, got); CHECK(!memcmp(got, none, 4), "any setting: a sector an earlier version wrote: none");
        memcpy(nor, snapshot, sizeof nor); reboot();
        for (int cut = 0; cut < 18500; cut += 53) {
            cut_at = cut; dead = ops = 0;
            const int rc = st_save_scene(3, &p, 0xFFu, 0, 0, 1u, b);
            if (rc) { st_fx_of(3, got); CHECK(!memcmp(got, a, 4), "any setting: a failed save rolls back"); }
            cut_at = -1; reboot();
            st_fx_of(3, got); CHECK(!memcmp(got, a, 4) || !memcmp(got, b, 4), "any setting: a power cut leaves the old or the new");
            memcpy(nor, snapshot, sizeof nor); reboot();
        }
        CHECK(st_reset(3) == 0 && st_reset(40) == 0, "reset"); reboot();
        st_fx_of(3, got); CHECK(!memcmp(got, none, 4), "any setting: a factory reset clears it");
    }
    {   /* the four blocks after the ten: a preset with them on, their settings and a footswitch on one of them */
        px_preset_t p, g; uint8_t got[4];
        const uint8_t a[4] = {90, 0, 70 + 2 * 5 + 1, 64};      /* AMP on / off; DELAY's second setting */
        px_preset_factory(&p, 25);
        p.on[PX_B_AMP] = p.on[PX_B_REVERB] = 1; p.type[PX_B_AMP] = PX_AMP_NAM; p.type[PX_B_REVERB] = PX_REV_AMBIENT; p.p[PX_B_REVERB][4] = 87;
        CHECK(st_save_scene(25, &p, 0xFFu, 0, 0, 1u, a) == 0 && st_save_scene(26, &p, 0xFFu, 0, 0, 1u, a) == 0, "new blocks: saved on both sides of the sector's edge");
        reboot();
        st_get(25, &g); CHECK(!memcmp(&g, &p, sizeof g), "new blocks: slot 26 after a power cycle");
        st_get(26, &g); CHECK(!memcmp(&g, &p, sizeof g), "new blocks: slot 27");
        st_fx_of(26, got); CHECK(!memcmp(got, a, 4), "new blocks: on a footswitch");
        st_reset(25); st_reset(26);
    }
    { int same = 1; for (uint32_t i = 0; i < 0x4000u; i++) if (nor[0xE8000u + i] != 0x77 || nor[0xF0000u + i] != 0x77) same = 0;
      CHECK(same, "a ten-block version's store is not touched"); }
    loader_bytes_clear();
    printf(fails ? "%d FAILED\n" : "store tests passed\n", fails);
    return fails != 0;
}

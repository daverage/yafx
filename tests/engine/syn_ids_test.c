/* Synth2: the SYNTH block's type ids (docs/research/synth2/SYNTH2-PLAN.md). Every id of the v29..v73 catalogue keeps its number; only
 * POLY OCT FUZZ (16) runs; the 27 others are tombstones. Checks:
 *  - the catalogue size and POLY OCT FUZZ's id are the v73 ones; the ids Synth2 appends (ANALOG 28, ARCADE 29) come after STRING DUO (27)
 *  - a tombstone has an empty name (the UI skips it), no controls, and px_type_retired says so
 *  - px_block_canonical leaves a stored tombstone untouched (the type and its five settings are kept)
 *  - a tombstone on the block is bypassed: its output is bit for bit the output with the block off (and no NaN, whatever
 *    its settings), for every id 0..255 (an id beyond the catalogue is a tombstone too, never another sound)
 *  - POLY OCT FUZZ does run (the output differs from the block off) */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "px_dsp.c"
static px_engine e;
static float in[2048], out[2048];
static int bad;
#define CHECK(c, m) do { if (!(c)) { bad++; printf("FAIL %s\n", m); } } while (0)
static void render(const px_preset_t *p, float *o)
{
    px_engine_init(&e, 44100.0f); px_engine_set(&e, p);
    for (int at = 0; at < 2048; at += 64) px_engine_process(&e, in + at, o + at, 64);
}
int main(void)
{
    for (int i = 0; i < 2048; i++) in[i] = 0.3f * sinf(i * 6.2831853f * 110.0f / 44100.0f) + 0.2f * sinf(i * 6.2831853f * 165.0f / 44100.0f);
    CHECK(PX_SYN_OCT_FUZZ == 16 && px_type_retired(PX_B_SYN, PX_SYN_OCT_FUZZ), "POLY OCT FUZZ's id 16 is reserved (v99: in DRIVE)");
    CHECK(PX_SYN_X_CHOIR2 == 33, "the reserved tracker ids end at 33");
    CHECK(px_ntypes(PX_B_SYN) >= 28 && PX_SYN_ORGAN == 34 && PX_SYN_HAMMOND == 51, "the catalogue never shrinks; Synth2's ANALOG and ARCADE are the first appended ids (28, 29)");
    px_preset_t off; px_preset_base(&off);
    for (int z = 0; z < PX_NBLK; z++) off.on[z] = 0;
    static float ref[2048]; render(&off, ref);
    for (int t = 0; t < 256; t++) {
        px_preset_t p = off; p.on[PX_B_SYN] = 1; p.type[PX_B_SYN] = (uint8_t)t;
        for (int k = 0; k < 5; k++) p.p[PX_B_SYN][k] = (uint8_t)(10 + 17 * k + t % 7);
        px_preset_t q = p; px_block_canonical(PX_B_SYN, &q.type[PX_B_SYN], q.p[PX_B_SYN]);
        const int moved = t == PX_SYN_ORGAN || t == PX_SYN_HAMMOND || (t >= PX_SYN_BS_STRINGS && t <= PX_SYN_BS_PIPE) || t == PX_SYN_BS_STRINGS_OCT || t == PX_SYN_BS_CHOIR_OCT   /* (0.14.0) */
            || (t >= PX_SYN_SQ_BRASS && t <= PX_SYN_SQ_FLUTE) || t == PX_SYN_SQUARE;   /* MONO SYNTH */
        if (!moved) CHECK(!memcmp(&p, &q, sizeof p), "px_block_canonical keeps a stored type and its settings");
        else {
            px_preset_t r = q; px_block_canonical(PX_B_SYN, &r.type[PX_B_SYN], r.p[PX_B_SYN]);
            CHECK(px_syn_runs(q.type[PX_B_SYN]) && !memcmp(&q, &r, sizeof q) && (t == PX_SYN_ORGAN || t == PX_SYN_SQUARE || q.p[PX_B_SYN][4] == p.p[PX_B_SYN][4]), "a retired pad or organ becomes a live type, once, its LEVEL kept");
            for (int k = 0; k < 5; k++) CHECK(q.p[PX_B_SYN][k] <= 100, "in range");
        }
        render(&p, out);
        int nan = 0, same = !memcmp(out, ref, sizeof out);
        for (int i = 0; i < 2048; i++) if (out[i] != out[i] || fabsf(out[i]) > 50.0f) nan = 1;
        CHECK(!nan, "no NaN / runaway");
        if (px_syn_runs(t)) {                           /* the waveform-following types (28..33 retired 2026-11-27, 39..44 on 2026-11-28) */
            CHECK(!px_type_retired(PX_B_SYN, t) && px_nparams(PX_B_SYN, t) >= 4 && px_type_name(PX_B_SYN, t)[0], "the waveform-following types are live");
            CHECK(!same, "a waveform-following type sounds");
        }
        else {
            CHECK(same, "a tombstone is bypassed: the output is the block off, bit for bit");
            CHECK(px_type_retired(PX_B_SYN, t), "a tombstone says so");
            if (t < px_ntypes(PX_B_SYN)) CHECK(!px_type_name(PX_B_SYN, t)[0] && px_nparams(PX_B_SYN, t) == 0, "a tombstone has no name and no controls");
        }
    }
    static const struct { uint8_t t, p[5], to, want[5]; } M[] = {   /* 0.14.0: the same voice on the type that replaced it */
        {PX_SYN_BS_STRINGS, {50, 35, 50, 50, 48}, PX_SYN_ENSEMBLE, {10, 29, 50, 50, 48}}, {PX_SYN_BS_STRINGS_OCT, {50, 35, 50, 60, 50}, PX_SYN_ENSEMBLE, {10, 29, 50, 80, 50}},
        {PX_SYN_BS_BRASS, {50, 50, 50, 50, 50}, PX_SYN_ENSEMBLE, {30, 35, 50, 50, 50}}, {PX_SYN_BS_PIPE, {40, 30, 50, 50, 50}, PX_SYN_ENSEMBLE, {50, 40, 50, 50, 50}},
        {PX_SYN_BS_PIPE, {90, 30, 50, 50, 50}, PX_SYN_ENSEMBLE, {70, 40, 50, 50, 50}}, {PX_SYN_BS_PIPE, {0, 100, 50, 50, 50}, PX_SYN_ENSEMBLE, {50, 100, 50, 0, 50}},
        {PX_SYN_BS_CHOIR, {10, 35, 50, 50, 50}, PX_SYN_CHOIR, {50, 35, 50, 50, 50}}, {PX_SYN_BS_CHOIR_OCT, {100, 35, 50, 0, 50}, PX_SYN_CHOIR, {100, 35, 50, 50, 50}},
        {PX_SYN_ORGAN, {10, 50, 25, 50, 50}, PX_SYN_HAMMOND2, {30, 37, 0, 0, 100}}, {PX_SYN_ORGAN, {100, 50, 25, 50, 50}, PX_SYN_HAMMOND2, {90, 0, 0, 0, 100}},
        {PX_SYN_HAMMOND, {30, 60, 35, 30, 50}, PX_SYN_HAMMOND2, {30, 60, 35, 30, 50}},
        {PX_SYN_SQ_BRASS, {50, 40, 50, 0, 45}, PX_SYN_MONO, {30, 60, 0, 0, 45}}, {PX_SYN_SQ_BASS, {30, 30, 50, 30, 50}, PX_SYN_MONO, {10, 48, 15, 0, 50}},
        {PX_SYN_SQ_FLUTE, {45, 20, 30, 0, 50}, PX_SYN_MONO, {90, 57, 0, 0, 50}}, {PX_SYN_SQUARE, {50, 50, 60, 100, 0}, PX_SYN_MONO, {30, 60, 30, 0, 50}},
    };
    for (unsigned i = 0; i < sizeof M / sizeof *M; i++) {
        px_preset_t p = off; p.on[PX_B_SYN] = 1; p.type[PX_B_SYN] = M[i].t; memcpy(p.p[PX_B_SYN], M[i].p, 5); px_preset_canonical(&p);
        CHECK(p.on[PX_B_SYN] && p.type[PX_B_SYN] == M[i].to && !memcmp(p.p[PX_B_SYN], M[i].want, 5), "a saved preset with a retired synth plays its replacement, still on");
    }
    printf("%s: %d problems\n", bad ? "FAILED" : "syn ids ok", bad);
    return bad != 0;
}

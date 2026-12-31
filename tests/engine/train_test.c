/* SPDX-License-Identifier: GPL-3.0-only
 * The trained LEVELLER and LIMITER (engine/px_train.h), and the order gate -> cab -> room.
 *   cc -O2 -Iengine tests/engine/train_test.c firmware/px_math.c -lm -o build/train_test && build/train_test */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "px_dsp.c"
#define SR 44100
#define SECS 8
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } else { printf("ok: "); printf(__VA_ARGS__); printf("\n"); } } while (0)
static float in[SR * SECS], out[SR * SECS], ref[SR * SECS];
static px_engine e, e2;
static int phase;
static void guitar(float *x, int n, float amp)         /* a plucked note every half second */
{
    static const float F[4] = {110.0f, 147.0f, 196.0f, 330.0f};
    for (int i = 0; i < n; i++, phase++) {
        const int note = phase / (SR / 2), t = phase % (SR / 2); const float f = F[note & 3], env = amp * expf(-(float)t / (0.25f * SR));
        float s = 0; for (int h = 1; h <= 6; h++) s += sinf(2.0f * 3.14159265f * f * (float)h * (float)t / SR) / (float)h;
        x[i] = env * s;
    }
}
static float play(px_engine *q, float amp, float secs, float *keep)   /* -> the output's peak */
{
    float a[64], b[64], pk = 0; const int n = (int)(secs * SR) / 64;
    for (int i = 0; i < n; i++) {
        if (amp > 0) guitar(a, 64, amp); else memset(a, 0, sizeof a);
        px_engine_process(q, a, b, 64);
        for (int k = 0; k < 64; k++) if (fabsf(b[k]) > pk) pk = fabsf(b[k]);
        if (keep) memcpy(keep + 64 * i, b, sizeof b);
    }
    return pk;
}
static double db(double x) { return 20 * log10(x + 1e-30); }
static int until(float amp, int state, float most)     /* play until the training gets to a state; -> tenths of a second, -1 never */
{
    px_train_t t;
    for (int i = 0; i < (int)(most * 10); i++) { play(&e, amp, 0.1f, 0); px_train_get(&t); if (t.state == state) return i + 1; }
    return -1;
}
static void plain(px_preset_t *p) { px_preset_base(p); memset(p->on, 0, sizeof p->on); }
static void eqd(px_preset_t *p, int v) { plain(p); p->on[PX_B_EQ] = 1; p->type[PX_B_EQ] = PX_EQ_5BAND; px_type_defaults(PX_B_EQ, PX_EQ_5BAND, p->p[PX_B_EQ]); for (int k = 0; k < 5; k++) p->p[PX_B_EQ][k] = (uint8_t)v; }

int main(void)
{
    px_preset_t p, q; px_global_t g; px_train_t t;
    const float NORMAL = 0.10f, LOUD = 0.30f;

    /* ---- the training ---- */
    plain(&p); px_engine_init(&e, SR); px_engine_set(&e, &p);
    memset(in, 0, sizeof in);
    px_train_get(&t); CHECK(t.state == PX_TRAIN_OFF, "nothing runs until it is started");
    px_train_start(1); px_train_get(&t); CHECK(t.state == PX_TRAIN_LOUD && !t.pct, "started: the loud step, at 0 %%");
    play(&e, 0, 5, 0); px_train_get(&t); CHECK(t.state == PX_TRAIN_LOUD && t.pct == 0 && t.level == 0, "silence does not count");
    { const int a = until(LOUD, PX_TRAIN_NORMAL, 8); CHECK(a > 35 && a < 60, "the loud step: %.1f s of playing", a / 10.0); }
    play(&e, LOUD, 1.5f, 0); px_train_get(&t); CHECK(t.pct == 0, "the next step waits while the player reads it (the loud playing does not count)");
    { const int a = until(NORMAL, PX_TRAIN_DONE, 12); CHECK(a > 60 && a < 90, "the normal step: %.1f s", a / 10.0); }
    px_train_get(&t);
    CHECK(abs(t.np - t.lp - 19) <= 2 && t.nl > t.np, "the baseline: loud peak -%.1f, normal peak -%.1f, normal loudness -%.1f dB", t.lp / 2.0, t.np / 2.0, t.nl / 2.0);
    const px_train_t base = t;
    px_train_start(1); until(NORMAL, PX_TRAIN_NORMAL, 8);
    CHECK(until(NORMAL, PX_TRAIN_ALIKE, 12) > 0, "the same level twice: it says so");
    px_train_start(1); play(&e, LOUD, 1, 0); px_train_start(0); px_train_get(&t); CHECK(t.state == PX_TRAIN_OFF, "stopped");
    play(&e, LOUD, 6, 0); px_train_get(&t); CHECK(t.state == PX_TRAIN_OFF, "and stays stopped");

    /* ---- without a baseline, and off: the engine as it was ---- */
    for (int c = 0; c < 2; c++) {
        eqd(&p, 85); px_global_default(&g); if (c) g.lim = 6;
        px_engine_init(&e, SR); px_engine_globals(&e, &g); px_engine_set(&e, &p); phase = 0; play(&e, LOUD, SECS, ref);
        if (c) { g.lvl = 4; g.trn = PX_TRN_LVL | PX_TRN_LIM; } else { g.nl = base.nl; g.np = base.np; g.lp = base.lp; }
        px_engine_init(&e, SR); px_engine_globals(&e, &g); px_engine_set(&e, &p); phase = 0; play(&e, LOUD, SECS, out);
        CHECK(!memcmp(ref, out, sizeof out), c ? "TRAINED without a baseline: no leveller and the fixed ceiling, bit for bit" : "off, with a baseline: bit for bit the engine as it was");
    }

    /* ---- the trained leveller ---- */
    px_global_default(&g); g.lvl = 1; g.trn = PX_TRN_LVL; g.nl = base.nl; g.np = base.np; g.lp = base.lp;
    eqd(&p, 85); eqd(&q, 20);
    px_learn_clear(); px_engine_init(&e, SR); px_engine_globals(&e, &g); px_engine_set(&e, &p);
    play(&e, 0.01f, 6, 0); CHECK(!e.lv_held && e.lv_meas == 0, "playing 20 dB under normal: nothing is learned from it");
    play(&e, NORMAL, 5, 0); CHECK(e.lv_held, "normal playing: learned");
    const float gp = e.lv_gt;
    px_engine_set(&e, &q); CHECK(!e.lv_held, "another sound: to be learned"); play(&e, NORMAL, 5, 0); const float gq = e.lv_gt;
    CHECK(db(gp) < -4 && db(gq) > 4, "one corrected %+.1f dB, the other %+.1f dB", db(gp), db(gq));
    px_engine_set(&e, &p); CHECK(e.lv_held && fabs(db(e.lv_g / gp)) <= 0.26, "back: corrected at once (%+.2f dB)", db(e.lv_g));
    play(&e, NORMAL * 0.4f, 5, 0); CHECK(fabs(db(e.lv_gt / gp)) <= 0.26, "and it stays, however it is played");
    { px_preset_t r = p; r.patch_volume = 60; r.on[PX_B_MOD] = 0; r.p[PX_B_MOD][0] ^= 1; px_engine_set(&e, &r); CHECK(e.lv_held, "the patch volume and a block that is off are not another sound"); }
    { px_preset_t r = p; r.p[PX_B_EQ][2] = 50; px_engine_set(&e, &p); px_engine_knobs(&e, &r); CHECK(!e.lv_held && e.lv_gt == gp || fabs(db(e.lv_gt / gp)) <= 0.26, "a knob moved: measured again, from where it is");
      play(&e, NORMAL, 5, 0); CHECK(e.lv_held, "(learned)"); px_engine_knobs(&e, &p); CHECK(e.lv_held && fabs(db(e.lv_gt / gp)) <= 0.26, "the knob back: the first correction again"); }
    g.lvl = 7; px_engine_globals(&e, &g); CHECK(e.lv_held && fabs(db(e.lv_gt / gp) - 6) <= 0.26, "another target: no new measurement (%+.1f dB)", db(e.lv_gt / gp));
    g.lvl = 1;

    {   /* 0.22.0: amps and cabs changed level, so what was learned of a sound with one is asked for again; every other sound keeps its correction */
        px_preset_t s; px_preset_factory(&s, 7); for (int b = 0; b < PX_NBLK; b++) s.on[b] = b == PX_B_DRIVE; s.valve_on = 0;
        for (int w = 0; w < 4; w++) {
            if (w == 3) { s.on[PX_B_AMP] = s.on[PX_B_CAB] = 0; s.type[PX_B_DRIVE] = PX_DRV_MUFF; } else if (w) { s.on[PX_B_AMP] = w == 1; s.on[PX_B_CAB] = w == 2; }
            px_engine_init(&e2, SR); px_engine_set(&e2, &s);
            uint32_t h = 2166136261u;                      /* (the key as it was up to 0.21.0) */
            for (int i = 0; i < PX_NBLK; i++) { const int b = e2.ord[i]; if (!s.on[b]) continue;
                h = (h ^ (uint32_t)b) * 16777619u; h = (h ^ s.type[b]) * 16777619u; for (int k = 0; k < PX_NPAR; k++) h = (h ^ s.p[b][k]) * 16777619u; }
            CHECK((lm_key(&e2) == ((h ^ h >> 17) & 0x1FFFFu)) == !w, "%s: %s", w == 0 ? "a drive alone" : w == 1 ? "with an amp" : w == 2 ? "with a cab" : "MUFF (0.26.0)", w ? "learned again" : "its older correction is kept");
        }
    }
    /* ---- what is learned, kept ---- */
    { uint8_t b[PX_LEARN_N / 2][7]; memset(b, 0, sizeof b); for (int i = 0; i < PX_LEARN_N / 2; i++) px_learn_pack(i, b[i]);
      uint32_t was[PX_LEARN_N]; memcpy(was, lm, sizeof was); px_learn_clear();
      uint8_t c[7]; px_learn_pack(9, c); int ff = 1; for (int i = 0; i < 7; i++) ff &= c[i] == 0xFF; CHECK(ff, "nothing learned is erased flash");
      px_engine_set(&e, &p); CHECK(!e.lv_held, "cleared: measured again");
      for (int i = 0; i < PX_LEARN_N / 2; i++) px_learn_unpack(i, b[i]);
      CHECK(!memcmp(was, lm, sizeof was), "packed and read back"); px_engine_set(&e, &p); CHECK(e.lv_held, "and used"); }
    { for (int i = 0; i < 3 * PX_LEARN_N; i++) lm_put((uint32_t)i + 7u, 1.0f, 1.41f); float c = 0; CHECK(lm_find(3 * PX_LEARN_N + 6, &c) == 1.0f && fabsf(c - 1.41f) < 0.01f && lm_find(7, &c) == 0.0f, "full: the oldest makes room"); }

    /* ---- the trained limiter ---- */
    for (int c = 0; c < 4; c++) {                        /* alone; with the leveller; a loud sound alone; with the PA cab and an output EQ */
        static const char *const N[] = {"alone", "with the leveller at +6", "a sound 7 dB louder, alone", "with the cab and the output EQ up"};
        px_global_default(&g); g.lim = 1; g.lvl = c == 1 ? 7 : 0; g.nl = base.nl; g.np = base.np; g.lp = base.lp; if (c == 3) { g.ir = 1; g.eq[2] = 36; }
        if (c == 2) eqd(&p, 85); else plain(&p);
        px_learn_clear(); g.trn = 0; px_engine_init(&e2, SR); px_engine_globals(&e2, &g); px_engine_set(&e2, &p);
        g.trn = PX_TRN_LIM | PX_TRN_LVL; px_engine_init(&e, SR); px_engine_globals(&e, &g); px_engine_set(&e, &p);
        phase = 0; play(&e, NORMAL, 5, 0); phase = 0; play(&e2, NORMAL, 5, 0);
        phase = 0; const float a = play(&e, NORMAL, 4, 0); phase = 0; const float a0 = play(&e2, NORMAL, 4, 0);
        phase = 0; const float b = play(&e, LOUD, 4, 0); phase = 0; const float b0 = play(&e2, LOUD, 4, 0);
        CHECK(fabs(db(a / a0)) < 0.6, "limiter %s: normal playing is left alone (%+.1f dB, %+.1f without)", N[c], db(a), db(a0));
        CHECK(b < b0 * (c == 2 ? 0.88f : 0.75f) && db(b / a) > 0.5 && db(b / a) < 6.5, "limiter %s: loud playing is held %.1f dB over normal (it was %.1f)", N[c], db(b / a), db(b0 / a0));
        if (c == 0) { p.patch_volume = 70; px_engine_set(&e, &p); phase = 0; play(&e, NORMAL, 1, 0); const float v = play(&e, NORMAL, 4, 0); CHECK(fabs(db(v / a) - 6) < 0.6, "a patch volume of +6 dB comes out +6 dB (%+.1f)", db(v / a)); }
    }

    /* ---- SYNTH NOISE (0.25.0): learned from muted strings, refused over playing; MONO SYNTH then holds no note in that noise and still plays ---- */
    { static float nz[SR * 4], y[SR * 4]; double held[2], play_on[2];
      px_preset_factory(&p, 0); plain(&p); p.on[PX_B_SYN] = 1; p.type[PX_B_SYN] = PX_SYN_MONO; px_type_defaults(PX_B_SYN, PX_SYN_MONO, p.p[PX_B_SYN]);
      for (int i = 0; i < SR * 4; i++) nz[i] = 0.002f * sinf(2 * 3.14159265f * 100.0f * (float)i / SR);
      px_global_default(&g); CHECK(!g.nf, "synth noise: not learned by default");
      px_engine_init(&e, SR); px_engine_globals(&e, &g); px_engine_set(&e, &p);
      px_train_start(2); px_train_get(&t); CHECK(t.state == PX_TRAIN_QUIET, "synth noise: started");
      for (int i = 0; i < SR * 4 / 64; i++) px_engine_process(&e, nz + 64 * i, y + 64 * i, 64);
      px_train_get(&t); const uint8_t nf = t.nl;
      CHECK(t.state == PX_TRAIN_LEARNED && nf > 105 && nf < 118, "synth noise: learned, %.1f dB", -0.5 * nf);
      px_train_start(2); play(&e, NORMAL, 4, 0); px_train_get(&t); CHECK(t.state == PX_TRAIN_NOISY, "synth noise: refused over playing");
      for (int c = 0; c < 2; c++) {
          g.nf = c ? nf : 0; px_engine_init(&e, SR); px_engine_globals(&e, &g); px_engine_set(&e, &p); held[c] = play_on[c] = 0;
          for (int i = 0; i < SR * 4 / 64; i++) { px_engine_process(&e, nz + 64 * i, y + 64 * i, 64); held[c] += e.mono.ok; }
          phase = 0;
          for (int i = 0; i < SR * 4 / 64; i++) { float a[64]; guitar(a, 64, NORMAL); for (int k = 0; k < 64; k++) a[k] += nz[64 * i + k]; px_engine_process(&e, a, a, 64); play_on[c] += e.mono.ok; }
          held[c] *= 100.0 * 64 / (SR * 4); play_on[c] *= 100.0 * 64 / (SR * 4);
      }
      CHECK(held[0] > 50 && held[1] < 1, "synth noise: a note held in hum %.0f %% of the time, learned %.0f %%", held[0], held[1]);
      CHECK(play_on[1] > 0.8 * play_on[0], "synth noise: playing over it sounds %.0f %% of the time (%.0f before)", play_on[1], play_on[0]);
      /* 0.27: whatever plays in front of it, turned up: the noise is judged at the input. Behind a DELAY the repeats still play the synth */
      { static const uint8_t F[] = {PX_B_COMP, PX_B_BST, PX_B_PITCH, PX_B_DRIVE}; const px_preset_t p0 = p; int types = 0, hums = 0, plays = 0;
        g.nf = nf;
        for (unsigned f = 0; f < sizeof F; f++) for (int ty = 0; ty < px_ntypes(F[f]); ty++) {
            if (px_type_retired(F[f], ty) || !px_type_name(F[f], ty)[0]) continue;
            p = p0; p.on[F[f]] = 1; p.type[F[f]] = (uint8_t)ty; for (int k = 0; k < PX_NPAR; k++) p.p[F[f]][k] = 100;
            { int n = 0; uint8_t o[PX_NBLK]; o[n++] = F[f]; for (int i = 0; i < PX_NBLK; i++) if (p.order[i] != F[f]) o[n++] = p.order[i]; memcpy(p.order, o, sizeof o); }
            px_engine_init(&e, SR); px_engine_globals(&e, &g); px_engine_set(&e, &p); int h = 0, on = 0;
            for (int i = 0; i < SR * 2 / 64; i++) { px_engine_process(&e, nz + 64 * i, y + 64 * i, 64); h += e.mono.ok; }
            phase = 0; for (int i = 0; i < SR / 64; i++) { float a[64]; guitar(a, 64, NORMAL); px_engine_process(&e, a, a, 64); on += e.mono.ok; }
            types++; hums += h > 0; plays += on > 0; if (h) printf("  behind %s: %d blocks of hum\n", px_type_name(F[f], ty), h);
        }
        CHECK(types > 20 && !hums, "synth noise: behind %d types with everything at 100, the hum plays a note in %d", types, hums);
        CHECK(plays > types * 3 / 4, "synth noise: and playing sounds behind %d of them", plays);
        double rep[2];
        for (int c = 0; c < 2; c++) {
            p = p0; g.nf = c ? nf : 0; p.on[PX_B_DELAY] = 1; p.type[PX_B_DELAY] = 0; p.p[PX_B_DELAY][0] = 60; p.p[PX_B_DELAY][1] = 60; p.p[PX_B_DELAY][2] = 100;
            { int n = 0; uint8_t o[PX_NBLK]; o[n++] = PX_B_DELAY; for (int i = 0; i < PX_NBLK; i++) if (p.order[i] != PX_B_DELAY) o[n++] = p.order[i]; memcpy(p.order, o, sizeof o); }
            px_engine_init(&e, SR); px_engine_globals(&e, &g); px_engine_set(&e, &p); rep[c] = 0; phase = 0;
            for (int i = 0; i < SR * 2 / 64; i++) { float a[64]; guitar(a, 64, NORMAL); if (i > SR / 4 / 64) memset(a, 0, sizeof a); px_engine_process(&e, a, a, 64); if (i > SR / 3 / 64) rep[c] += e.mono.ok; }
        }
        CHECK(rep[0] > 0 && rep[1] > 0.7 * rep[0], "synth noise: a delay's repeats still play it (%.0f blocks, %.0f before)", rep[1], rep[0]);
        p = p0; }
      g.nf = 0; px_engine_globals(&e, &g); }

    /* ---- gate, then cab, then room: the room rings on when the gate has closed ---- */
    { px_preset_factory(&p, 0); plain(&p); p.on[PX_B_GATE] = 1; p.type[PX_B_GATE] = 0; p.p[PX_B_GATE][0] = 60; p.p[PX_B_GATE][1] = 10; p.p[PX_B_GATE][2] = 0;
      double tail[2];
      for (int c = 0; c < 2; c++) {
          px_global_default(&g); g.ir = 1; g.rv = (uint8_t)c; g.rv_mix = 100; g.rv_dec = 80;
          px_engine_init(&e, SR); px_engine_globals(&e, &g); px_engine_set(&e, &p); phase = 0;
          unsigned s = 5; float a[64], b[64]; double w = 0;
          for (int i = 0; i < SR * 2 / 64; i++) {          /* a note, stopped dead at 1 s; the pickup's hiss stays */
              guitar(a, 64, i < SR / 64 ? LOUD : 0.0f);
              for (int k = 0; k < 64; k++) { s = s * 1664525u + 1013904223u; a[k] += 0.0006f * ((float)(s >> 9) / 4194304.0f - 1.0f); }
              px_engine_process(&e, a, b, 64);
              if (i > SR * 13 / 640 && i < SR * 15 / 640) for (int k = 0; k < 64; k++) w += b[k] * b[k];
          }
          tail[c] = 10 * log10(w / (0.2 * SR) + 1e-30);
      }
      CHECK(tail[1] > tail[0] + 20 && tail[1] > -80, "0.3 s after the note the gate is shut (%.0f dBFS), the room still rings (%.0f dBFS)", tail[0], tail[1]); }

    printf(fails ? "train_test: %d FAILED\n" : "train_test: all passed\n", fails);
    return fails != 0;
}

/* SPDX-License-Identifier: GPL-3.0-only
 * The player's baseline for the LEVELLER and the LIMITER (px_global_t.trn, nl, np, lp), included by px_dsp.c.
 *
 * Training, in two steps the firmware's page and the editor show: play as loud as you can, then play normally. It only listens to the guitar (after the
 * input high-pass); nothing it does is heard. A step counts the time the guitar sounds, not the pauses. A step's peak is the fourth highest of its
 * quarter-second peaks, so a knock or one wild note is not the player. Loud has to be 3 dB over normal, or the training says so and is done again.
 *
 * TRAINED leveller: a sound is measured once, over playing near the normal level, and its correction is remembered by what the sound is (a hash of the
 * blocks that are on), so a preset, a scene or a switch heard before comes back corrected at once. The firmware keeps the memory in its preset store.
 * TRAINED limiter: the ceiling is where normal playing peaks in this sound, plus a third of the way to the loud playing (1 .. 6 dB). */
#define TR_FLOOR 1e-5f                                 /* a K-weighted mean square under this (-50 dBFS) is not playing */
#define TR_LOUD_S 4.0f                                 /* s of playing each step takes */
#define TR_NORMAL_S 6.0f
#define TR_ALIKE 6                                     /* half-dB steps: loud has to be this much over normal */

static struct {
    volatile uint8_t ask;                              /* main loop -> audio: 1 start, 2 stop */
    volatile px_train_t r;                             /* audio -> main loop (the state is written last) */
    px_bq k[2];
    float env, pk, hold, sum, top[4];
    uint32_t wait, n, wn;
} tr;
void px_train_start(int on) { tr.ask = on == 2 ? 3u : on ? 1u : 2u; }
void px_train_get(px_train_t *t)
{
    const uint8_t ask = tr.ask;
    t->state = tr.r.state; t->pct = tr.r.pct; t->level = tr.r.level; t->nl = tr.r.nl; t->np = tr.r.np; t->lp = tr.r.lp;
    if (ask) { t->state = ask == 1u ? PX_TRAIN_LOUD : ask == 3u ? PX_TRAIN_QUIET : PX_TRAIN_OFF; t->pct = t->level = 0; }   /* (not taken yet) */
}
static uint8_t tr_code(float lin)                      /* a level as half-dB steps under full scale, 1 .. 120 */
{
    const float c = lin > 1e-6f ? -2.0f * 8.6858896f * logf(lin) + 0.5f : 120.0f;
    return (uint8_t)(c < 1.0f ? 1.0f : c > 120.0f ? 120.0f : c);
}
static float tr_lin(uint8_t c) { return db2lin(-0.5f * (float)c); }
static void tr_step(px_engine *e, uint8_t state, float wait)
{
    tr.env = tr.pk = tr.hold = tr.sum = 0.0f; tr.n = tr.wn = 0; tr.wait = (uint32_t)(wait * e->sr);
    for (int i = 0; i < 4; i++) tr.top[i] = 0.0f;
    tr.r.pct = 0; tr.r.state = state;
}
/* SYNTH NOISE (0.25.0): the highest level MONO SYNTH's detector (px_mono.h, m->fast) shows over two seconds of muted strings. The two halves have to agree
 * within 3 dB, else a string rang or was touched; over TR_QUIET_MAX it would keep soft notes out */
#define TR_QUIET_S 2.0f
#define TR_QUIET_MAX 0.01f
static void tr_quiet(px_engine *e, const float *x, int n)
{
    float hi = 0.0f;
    for (int k = 0; k < n; k++) { tr.env += (px_abs(x[k]) - tr.env) * 0.0224f; if (tr.env > hi) hi = tr.env; }
    tr.hold = hi > tr.hold ? hi : tr.hold * (1.0f - (float)n / (0.3f * e->sr));
    { const int l = 100 - (int)tr_code(tr.hold) * 100 / 120; tr.r.level = (uint8_t)(l < 0 ? 0 : l); }
    if (tr.wait > (uint32_t)n) { tr.wait -= (uint32_t)n; return; }   /* (the strings are being muted) */
    const float need = TR_QUIET_S * e->sr;
    const int half = (float)tr.n >= 0.5f * need;
    if (hi > tr.top[half]) tr.top[half] = hi;
    tr.n += (uint32_t)n;
    if ((float)tr.n < need) { tr.r.pct = (uint8_t)(100.0f * (float)tr.n / need); return; }
    const float a = tr.top[0], b = tr.top[1], m = a > b ? a : b;
    tr.r.nl = tr_code(m); tr.r.pct = 100;
    tr.r.state = m > TR_QUIET_MAX || (m > 5e-4f && (a > 1.41f * b || b > 1.41f * a)) ? PX_TRAIN_NOISY : PX_TRAIN_LEARNED;
}
static void tr_block(px_engine *e, const float *x, int n)
{
    if (tr.ask) {
        if (tr.ask == 1u) {
            bq_highshelf(&tr.k[0], e->sr, 1681.97f, 4.0f); bq_highpass(&tr.k[1], e->sr, 38.14f, 0.5f);
            tr_step(e, PX_TRAIN_LOUD, 0.3f);
        } else if (tr.ask == 3u) tr_step(e, PX_TRAIN_QUIET, 1.0f);
        else tr.r.state = PX_TRAIN_OFF;
        tr.ask = 0;
    }
    if (tr.r.state == PX_TRAIN_QUIET) { tr_quiet(e, x, n); return; }
    if (tr.r.state != PX_TRAIN_LOUD && tr.r.state != PX_TRAIN_NORMAL) return;
    float s = 0.0f, pk = 0.0f;
    for (int k = 0; k < n; k++) {
        const float y = bq_run(&tr.k[1], bq_run(&tr.k[0], x[k])), a = px_abs(x[k]);
        s += y * y; if (a > pk) pk = a;
    }
    tr.hold = pk > tr.hold ? pk : tr.hold * (1.0f - (float)n / (0.3f * e->sr));
    { const int l = 100 - (int)tr_code(tr.hold) * 100 / 120; tr.r.level = (uint8_t)(l < 0 ? 0 : l); }
    if (tr.wait > (uint32_t)n) { tr.wait -= (uint32_t)n; return; }   /* (the last step rings out, the player reads) */
    tr.env += (s / (float)n - tr.env) * (float)n / (0.1f * e->sr);
    if (tr.env < TR_FLOOR) return;
    tr.sum += s; tr.n += (uint32_t)n; tr.wn += (uint32_t)n;
    if (pk > tr.pk) tr.pk = pk;
    if (tr.wn >= (uint32_t)(0.25f * e->sr)) {
        float v = tr.pk;
        for (int i = 0; i < 4; i++) if (v > tr.top[i]) { const float o = tr.top[i]; tr.top[i] = v; v = o; }
        tr.pk = 0.0f; tr.wn = 0;
    }
    const float need = (tr.r.state == PX_TRAIN_LOUD ? TR_LOUD_S : TR_NORMAL_S) * e->sr;
    if ((float)tr.n < need) { tr.r.pct = (uint8_t)(100.0f * (float)tr.n / need); return; }
    if (tr.r.state == PX_TRAIN_LOUD) { tr.r.lp = tr_code(tr.top[3]); tr_step(e, PX_TRAIN_NORMAL, 2.5f); return; }
    tr.r.np = tr_code(tr.top[3]); tr.r.nl = tr_code(sqrtf(tr.sum / (float)tr.n)); tr.r.pct = 100;
    tr.r.state = tr.r.np < tr.r.lp + TR_ALIKE ? PX_TRAIN_ALIKE : PX_TRAIN_DONE;
}

/* ---- the corrections learned: 28 bits each, a 17-bit hash of the sound, how much more it
 * raises the peaks than the loudness (4 bits, half-dB steps) and the correction in half-dB steps from -18 dB (7 bits, 127: empty) ---- */
#define LM_EMPTY 0x0FFFFFFFu
static uint32_t lm[PX_LEARN_N], lm_next;               /* lm: stored as ~entry, so that zeroed memory is empty */
void px_learn_clear(void) { for (int i = 0; i < PX_LEARN_N; i++) lm[i] = 0; lm_next = 0; }
void px_learn_pack(int slot, uint8_t *b)               /* two entries in 7 bytes; none: 0xFF, as erased flash */
{
    for (int i = 0; i < 2; i++) {
        uint32_t v = ~lm[2 * slot + i] & LM_EMPTY;
        for (int j = 0; j < 7; j++, v >>= 4) {
            const int at = 7 * i + j; uint8_t *d = &b[at >> 1];
            *d = at & 1 ? (uint8_t)((*d & 0x0Fu) | (v & 15u) << 4) : (uint8_t)((*d & 0xF0u) | (v & 15u));
        }
    }
}
void px_learn_unpack(int slot, const uint8_t *b)
{
    for (int i = 0; i < 2; i++) {
        uint32_t v = 0;
        for (int j = 6; j >= 0; j--) { const int at = 7 * i + j; v = v << 4 | (b[at >> 1] >> (at & 1 ? 4 : 0) & 15u); }
        lm[2 * slot + i] = (v & 127u) <= 72u ? ~v & LM_EMPTY : 0u;
    }
}
static uint32_t lm_key(const px_engine *e)             /* the sound: the blocks that are on, in their order, and the valve (not the patch volume) */
{
    const px_preset_t *p = &e->cur;
    uint32_t h = 2166136261u;
#define LM_H(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
    for (int i = 0; i < PX_NBLK; i++) {
        const int b = e->ord[i];
        if (!p->on[b]) continue;
        LM_H(b); LM_H(p->type[b]);
        if (b == PX_B_AMP || b == PX_B_CAB) LM_H(22);   /* 0.22.0: their trims changed (px_trim.h): what was learned before no longer fits, so these sounds are measured again */
        if ((b == PX_B_DRIVE && (p->type[b] == PX_DRV_KLON || p->type[b] == PX_DRV_M77 || p->type[b] == PX_DRV_HM2 || p->type[b] == PX_DRV_MUFF)) ||
            (b == PX_B_SFX && p->type[b] == PX_SFX_ACSIM) || (b == PX_B_SYN && (p->type[b] == PX_SYN_ENSEMBLE || p->type[b] == PX_SYN_CHOIR))) LM_H(26);   /* 0.26.0: theirs too */
        for (int k = 0; k < PX_NPAR; k++) LM_H(p->p[b][k]);
    }
    if (p->valve_on) { LM_H(255); LM_H(p->valve_drive); LM_H(p->valve_level); }
#undef LM_H
    return (h ^ h >> 17) & 0x1FFFFu;
}
static float lm_find(uint32_t key, float *crest)       /* the correction (linear), 0: not heard yet */
{
    for (int i = 0; i < PX_LEARN_N; i++) {
        const uint32_t v = ~lm[i] & LM_EMPTY;
        if (!lm[i] || v >> 11 != key) continue;
        *crest = db2lin(0.5f * (float)(v >> 7 & 15u));
        return db2lin(0.5f * (float)(v & 127u) - 18.0f);
    }
    return 0.0f;
}
static void lm_put(uint32_t key, float g, float crest)
{
    const int c = (int)(2.0f * 8.6858896f * logf(crest) + 0.5f);
    const int q = (int)(2.0f * (8.6858896f * logf(g) + 18.0f) + 0.5f);
    int at = -1;
    for (int i = 0; i < PX_LEARN_N && at < 0; i++) if (lm[i] && (~lm[i] & LM_EMPTY) >> 11 == key) at = i;
    for (int i = 0; i < PX_LEARN_N && at < 0; i++) if (!lm[i]) at = i;
    if (at < 0) { at = (int)lm_next; lm_next = (lm_next + 1u) % PX_LEARN_N; }   /* full: the next in turn */
    lm[at] = ~(key << 11 | (uint32_t)(c < 0 ? 0 : c > 15 ? 15 : c) << 7 | (uint32_t)(q < 0 ? 0 : q > 72 ? 72 : q)) & LM_EMPTY;
}

/* OpenPocket — guitar sound engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * px_talkbox.h — FILTER TALK BOX: the envelope wah's follower moves a mouth instead of one peak. Included by px_dsp.c. No pitch tracking, no latency; chords work.
 *   1 BUZZ     what a talk box's driver feeds the tube: the guitar's lows taken down, then a soft clipper whose drive follows the playing level, so a soft note
 *              buzzes as a hard one does (a clean string has little over 1 kHz for the vowels to shape) and a dying one, with its hiss, is let go
 *   2 MOUTH    SENS: how hard a pick opens it; SPEED: how fast it moves. It goes through WORD's vowels, closed to open, and back as the note falls
 *   3 VOWELS   the first three formants of an adult voice, in parallel with alternating signs (no holes between them)
 * WORD TALK says another vowel with each pick. */
enum { TB_OO, TB_OH, TB_AH, TB_EH, TB_EE };
static const float TB_VOWEL[5][6] = {                  /* Hz, and each formant's level */
    {320, 800, 2300, 1.00f, 0.32f, 0.06f},
    {480, 850, 2500, 1.00f, 0.75f, 0.09f},
    {740, 1150, 2600, 0.95f, 1.00f, 0.35f},
    {530, 1850, 2600, 0.95f, 1.10f, 0.60f},
    {290, 2250, 3000, 0.95f, 1.30f, 1.00f},
};
static const uint8_t TB_WORD[4][3] = {{TB_OO, TB_OH, TB_AH}, {TB_EE, TB_EH, TB_AH}, {TB_EE, TB_EH, TB_OO}, {TB_OO, TB_AH, TB_EE}};   /* WOW, YEAH, YOU, WHY */
static const uint8_t TB_SAY[4] = {TB_AH, TB_EE, TB_OH, TB_EH};
#define TB_CR 16
static inline int tb_word(int v) { return (v > 100 ? 100 : v) * 5 / 101; }
static void tb_set(px_tb *s, float sr, const uint8_t *q)   /* WORD, SENS, SPEED, BUZZ, LEVEL */
{
    const float k1 = f01(q[1]), k2 = f01(q[2]);
    s->word = (uint8_t)tb_word(q[0]);
    s->sens = 4.0f + 60.0f * k1 * k1;
    s->ka = onepole_k(sr, 0.008f); s->kb = onepole_k(sr, 0.50f - 0.42f * k2);
    s->km = onepole_k(sr / (float)TB_CR, 0.090f - 0.080f * k2);
    s->kl = onepole_k(sr, 1.0f / (2.0f * PI_F * 350.0f)); s->kd = onepole_k(sr, 0.010f);
    s->kp = onepole_k(sr, 0.040f);
    s->buzz = 0.6f + 11.0f * f01(q[3]) * f01(q[3]);
    s->lvl_t = db2lin((f01(q[4]) - 0.5f) * 24.0f);
    s->w = 2.0f * PI_F / sr;
    if (s->lvl == 0.0f) { s->lvl = s->lvl_t; s->bz = s->buzz; s->since = 1 << 20; }
}
static void tb_tick(px_tb *s)
{
    const float d = s->env * s->sens;
    float t = 1.4f * d / (1.0f + d);                   /* as the envelope wah's: more travel on quiet picks */
    if (t > 1.0f) t = 1.0f;
    s->pos += (t - s->pos) * s->km;
    const float p = 2.0f * s->pos; const int i = p >= 1.0f; const float fr = p - (float)i;
    const float *a, *b;
    if (s->word < 4) { a = TB_VOWEL[TB_WORD[s->word][i]]; b = TB_VOWEL[TB_WORD[s->word][i + 1]]; }
    else { a = TB_VOWEL[TB_OO]; b = TB_VOWEL[TB_SAY[s->say]]; }
    const float g = s->word < 4 ? fr : i ? 1.0f : fr;   /* TALK: from closed lips to this pick's vowel, half way up */
    for (int j = 0; j < 3; j++) {
        const float w = (a[j] + (b[j] - a[j]) * g) * s->w;
        s->ft[j] = w * (1.0f - w * w * (1.0f / 24.0f));   /* 2 sin(w / 2) */
        s->gt[j] = a[3 + j] + (b[3 + j] - a[3 + j]) * g;
    }
    if (s->word == 4 && s->last != s->say) s->last = s->say;
}
static __attribute__((noinline)) void tb_run(px_tb *st, float *restrict xb, int n, float strim)
{
    static const float QD[3] = {1.0f / 6.0f, 1.0f / 9.0f, 1.0f / 11.0f};
    px_tb s = *st;
    for (int k = 0; k < n; k++) {
        const float x = xb[k], a = px_abs(x);
        s.env += (a - s.env) * (a > s.env ? s.ka : s.kb);
        /* a pick (the pads' detector): the peak over its own average, once */
        s.pk = a > s.pk ? a : s.pk * 0.9995f;
        s.slow += (s.pk - s.slow) * 0.0011f;
        if (s.pk < 1.3f * s.slow || s.pk < 1e-3f) s.arm = 1;
        if (s.arm && s.pk > 1.8f * s.slow && s.pk > 2e-3f && s.since > 2646) { s.since = 0; s.arm = 0; s.say = (uint8_t)(s.say >= 3 ? 0 : s.say + 1); }
        if (s.since < (1 << 20)) s.since++;
        if (--s.cr <= 0) { s.cr = TB_CR; tb_tick(&s); }
        s.bz += (s.buzz - s.bz) * 0.002f; s.lvl += (s.lvl_t - s.lvl) * s.kd;
        s.lp += (x - s.lp) * s.kl;
        const float pre = x - 0.6f * s.lp, ap = 0.5f * (px_abs(pre) + a);
        s.ref = ap > s.ref ? s.ref + (ap - s.ref) * 0.05f : s.ref + (ap - s.ref) * s.kp * 0.1f;
        const float u = px_tanh(pre * s.bz / (s.ref + 0.004f)) * (s.ref + 0.0005f) * (1.0f + 1.5f / s.bz);
        float y = 0.06f * u;
        for (int j = 0; j < 3; j++) {
            s.f[j] += (s.ft[j] - s.f[j]) * 0.06f; s.g[j] += (s.gt[j] - s.g[j]) * 0.06f;
            const float hp = u - s.lo[j] - QD[j] * s.bp[j];
            s.bp[j] += s.f[j] * hp; s.lo[j] += s.f[j] * s.bp[j];
            const float v = s.bp[j] * QD[j] * s.g[j];
            y += j == 1 ? -v : v;
        }
        xb[k] = y * s.lvl * strim;
    }
    *st = s;
}

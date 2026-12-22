/* fb_proto.c: host prototype of a feedback-loop "feedbacker" (not the engine).
 * usage: fb_proto in.wav out.wav [harm=2] [level=1.0] [bloom_s=0.6] [tone_hz=2500] [drive=3] [hold_s=6]
 * The loop: a delay of one period of the chosen harmonic (fs / (h f0)), a one-pole damper, a soft clipper; the input is added to the loop and the
 * loop gain G climbs from under 1 (a comb that favours the string's partials) to just over 1 (it sustains and the clipper holds it): the sustained
 * partial is the string's own, with its phase and timbre. f0 comes from a decimated autocorrelation (the engine's tracker replaces it later). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static float *rd(const char *p, long *n, int *sr) {
  FILE *f = fopen(p, "rb"); if (!f) { perror(p); exit(1); } fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
  unsigned char *b = malloc(sz); fread(b, 1, sz, f); fclose(f); long q = 12; *sr = b[24] | b[25] << 8 | b[26] << 16;
  while (q < sz - 8) { unsigned L = b[q+4] | b[q+5] << 8 | b[q+6] << 16 | (unsigned)b[q+7] << 24;
    if (!memcmp(b + q, "data", 4)) { short *s = (short *)(b + q + 8); *n = L / 2; float *o = malloc(*n * 4); for (long i = 0; i < *n; i++) o[i] = s[i] / 32768.0f; return o; }
    q += 8 + L + (L & 1); } exit(1); }
static void wr(const char *p, const float *x, long n, int sr) {
  FILE *o = fopen(p, "wb"); unsigned br = sr * 2, ds = n * 2, cs = 36 + ds, fl = 16, s32 = sr; short fm = 1, ch = 1, ba = 2, bp = 16;
  fwrite("RIFF", 1, 4, o); fwrite(&cs, 4, 1, o); fwrite("WAVEfmt ", 1, 8, o); fwrite(&fl, 4, 1, o); fwrite(&fm, 2, 1, o); fwrite(&ch, 2, 1, o);
  fwrite(&s32, 4, 1, o); fwrite(&br, 4, 1, o); fwrite(&ba, 2, 1, o); fwrite(&bp, 2, 1, o); fwrite("data", 1, 4, o); fwrite(&ds, 4, 1, o);
  for (long i = 0; i < n; i++) { float v = x[i]; v = v > 1 ? 1 : v < -1 ? -1 : v; short s = (short)(v * 32000); fwrite(&s, 2, 1, o); } fclose(o); }
static inline float sat(float u) { u = u > 3 ? 3 : u < -3 ? -3 : u; return u * (27.0f + u * u) / (27.0f + 9.0f * u * u); }   /* tanh-like */
int main(int c, char **v) {
  long n; int sr; float *x = rd(v[1], &n, &sr);
  const int H = c > 3 ? atoi(v[3]) : 2; const float LV = c > 4 ? atof(v[4]) : 1.0f, BL = c > 5 ? atof(v[5]) : 0.6f, TONE = c > 6 ? atof(v[6]) : 2500.0f,
        DR = c > 7 ? atof(v[7]) : 3.0f, HOLD = c > 8 ? atof(v[8]) : 6.0f;
  float *y = calloc(n, 4); static float dl[8192]; int wp = 0; float lp2 = 0;
  /* decimated history for the pitch estimate: 4x, 1024 window */
  const int DEC = 4; float dh[1536 + 64]; int dn = 0; float dacc = 0; int dcnt = 0; float lpd = 0;
  float f0 = 0, f0s = 0, conf = 0; long since = 0; float env = 0, lp = 0, dc_x = 0, dc_y = 0, G = 0.7f, hold_g = 0; int locked = 0;
  float fhs = 0, envf = 0, envs = 0; int snap = 0; long ons = -99999;
  for (long i = 0; i < n; i++) {
    float in = x[i];
    envf += (fabsf(in) - envf) * 0.02f; envs += (fabsf(in) - envs) * 0.0008f;
    if (envf > 2.2f * envs + 0.01f && i - ons > sr / 8) { ons = i; G = G > 0.55f ? 0.55f : G; snap = 1; }
    env += (fabsf(in) - env) * (fabsf(in) > env ? 0.01f : 0.0003f);
    lpd += (in - lpd) * 0.35f; dacc += lpd; if (++dcnt == DEC) { dcnt = 0; memmove(dh, dh + 1, (1536 + 63) * 4); dh[1536 + 63] = dacc / DEC; dacc = 0; if (dn < 2000) dn++; }
    if (i % 256 == 0 && dn > 1600) {   /* pitch: normalised autocorrelation over lags 70..700 Hz (at fs/4) */
      float *w = dh + 64; float r0 = 1e-9f; for (int k = 0; k < 1300; k++) r0 += w[k] * w[k];
      int lo = sr / DEC / 700, hi = sr / DEC / 70 > 160 ? 160 : sr / DEC / 70, best = 0; float bc = 0, cs[200] = {0};
      if (lo < 2) lo = 2;
      for (int L = lo - 1; L <= hi + 1; L++) { float a = 0, b = 1e-9f; for (int k = 0; k < 1300 - 170 + 100; k++) { a += w[k] * w[k + L]; b += w[k + L] * w[k + L]; } cs[L] = a / sqrtf(r0 * b); }
      /* the first peak above 0.85 of the best (avoids octave errors up) */
      float mx = 0; for (int L = lo; L <= hi; L++) if (cs[L] > mx) mx = cs[L];
      for (int L = lo; L <= hi; L++) if (cs[L] > 0.85f * mx && cs[L] >= cs[L-1] && cs[L] >= cs[L+1]) { best = L; bc = cs[L]; break; }
      if (best && mx > 0.7f && env > 0.004f) {
        float a = cs[best-1], b = cs[best], d = cs[best+1], den = a - 2 * b + d, off = den != 0 ? 0.5f * (a - d) / den : 0;
        float f = (float)sr / DEC / (best + off); if (snap && i - ons > sr / 40) { f0s = f; fhs = 0; snap = 0; }
        f0 = f; conf = bc; since = 0; locked = 1; if (f0s == 0) f0s = f;
      } else { since += 256; }
    }
    if (f0 > 0) f0s += (f0 - f0s) * 0.01f;
    /* loop gain: climbs while a note is held (lock, or the loop is sustaining), falls when no note and the hold time is up */
    int active = f0s > 0 && (env > 0.004f || hold_g > 0);
    if (env > 0.004f) hold_g = HOLD * sr; else if (hold_g > 0) hold_g--;
    float Gt = active ? 1.06f : 0.0f; float rate = active ? (1.06f - 0.55f) / (BL * sr) : 1.0f / (0.3f * sr);
    if (G < Gt) G += rate; else if (G > Gt) G -= rate * 3;
    if (getenv("FBDBG") && i % 11025 == 0) fprintf(stderr, "t=%.2f env %.4f f0 %.1f f0s %.1f G %.3f lock %d\n", (double)i / sr, env, f0, f0s, G, locked);
    if (f0s > 0) {
      float fh = f0s * H; if (fhs == 0) fhs = fh; fhs += (fh - fhs) * 0.004f;
      const float rq = (TONE < 20 ? 1.0f / TONE : fhs / TONE); float D; { const double w = 6.283185307 * fhs / sr, kc_ = 1 - exp(-6.283185307 * (TONE < 20 ? TONE * fhs : TONE) / sr), ac = 1 - kc_, kh_ = 1 - exp(-6.283185307 * 0.5 * fhs / sr), ah = 1 - kh_;
        const double lpr = 1 - ac * cos(w), lpi = ac * sin(w);                 /* 1 - a e^{-jw}: the one-pole's denominator; its lag is atan2(lpi, lpr) */
        const double dhr = 1 - ah * cos(w), dhi = ah * sin(w);                  /* the HP: 1 - kh / (1 - ah e^{-jw}) = (1 - ah e^{-jw} - kh) / (1 - ah e^{-jw}) */
        const double nr = dhr - kh_, ni = dhi;                                  /* numerator: (1 - kh) - ah e^{-jw} + ... evaluated as dh - kh */
        const double hp = atan2(ni, nr) - atan2(dhi, dhr);                      /* the HP's phase (a lead) */
        const double phase = -2 * atan2(lpi, lpr) + hp; D = sr / fhs + phase / w; } if (D < 8) D = 8; if (D > 8000) D = 8000;
      float rp = wp - D; if (rp < 0) rp += 8192; int i0 = (int)rp; float fr = rp - i0; float d = dl[i0 & 8191] * (1 - fr) + dl[(i0 + 1) & 8191] * fr;
      const float kc = 1 - expf(-6.2831853f * (TONE < 20 ? TONE * fhs : TONE) / sr);   /* TONE < 20: a multiple of the harmonic */
      lp += (d - lp) * kc; lp2 += (lp - lp2) * kc;
      const float kh = 1 - expf(-6.2831853f * 0.5f * fhs / sr); dc_x += (lp2 - dc_x) * kh; float dcy = lp2 - dc_x;   /* HP at half the harmonic: no DC or rumble in the loop */
      const float rr = (TONE < 20 ? 1.0f / TONE : fhs / TONE); const float u = (0.5f * in + G * 1.118f * (1.0f + rr * rr) * dcy) * DR;   /* G is the net loop gain at the harmonic: the damper's loss is made up */ float o = sat(u) / DR;
      dl[wp & 8191] = o; wp++;
      y[i] = in + 0.5f * LV * o * (G > 0.75f ? (G - 0.75f) / 0.3f > 1 ? 1 : (G - 0.75f) / 0.3f : 0);
    } else y[i] = in;
  }
  wr(v[2], y, n, sr); return 0; }

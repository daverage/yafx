/* fbk_render.c: runs a mono WAV through SFX FEEDBACK (the engine's) for listening. usage: fbk_render in.wav out.wav level bloom harm tol rel [post_gain]
 * build: cc -O2 -I engine -I firmware tools/research/feedback/fbk_render.c engine/px_dsp.c firmware/px_math.c -lm -o build/fbk_render */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "px_dsp.c"
static float *rd(const char *p, long *n, int *sr) {
  FILE *f = fopen(p, "rb"); if (!f) { perror(p); exit(1); } fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
  unsigned char *b = malloc(sz); fread(b, 1, sz, f); fclose(f); long q = 12; *sr = b[24] | b[25] << 8 | b[26] << 16; int ch = b[22], bits = b[34];
  while (q < sz - 8) { unsigned L = b[q+4] | b[q+5] << 8 | b[q+6] << 16 | (unsigned)b[q+7] << 24;
    if (!memcmp(b + q, "data", 4)) { short *s = (short *)(b + q + 8); *n = L / (2 * ch); float *o = malloc(*n * 4); for (long i = 0; i < *n; i++) o[i] = s[i * ch] / 32768.0f; (void)bits; return o; }
    q += 8 + L + (L & 1); } exit(1); }
static void wr(const char *p, const float *x, long n, int sr) {
  FILE *o = fopen(p, "wb"); unsigned br = sr * 2, ds = n * 2, cs = 36 + ds, fl = 16, s32 = sr; short fm = 1, ch = 1, ba = 2, bp = 16;
  fwrite("RIFF", 1, 4, o); fwrite(&cs, 4, 1, o); fwrite("WAVEfmt ", 1, 8, o); fwrite(&fl, 4, 1, o); fwrite(&fm, 2, 1, o); fwrite(&ch, 2, 1, o);
  fwrite(&s32, 4, 1, o); fwrite(&br, 4, 1, o); fwrite(&ba, 2, 1, o); fwrite(&bp, 2, 1, o); fwrite("data", 1, 4, o); fwrite(&ds, 4, 1, o);
  for (long i = 0; i < n; i++) { float v = x[i]; v = v > 1 ? 1 : v < -1 ? -1 : v; short s = (short)(v * 32000); fwrite(&s, 2, 1, o); } fclose(o); }
int main(int c, char **v) {
  long n; int sr; float *x = rd(v[1], &n, &sr);
  px_preset_t p; px_preset_base(&p); for (int k = 0; k < PX_NBLK; k++) p.on[k] = 0;
  p.on[PX_B_SFX] = 1; p.type[PX_B_SFX] = PX_SFX_FEEDBACK;
  for (int i = 0; i < 5; i++) p.p[PX_B_SFX][i] = (uint8_t)(c > 3 + i ? atoi(v[3 + i]) : 50);
  const float pg = c > 8 ? atof(v[8]) : 1.0f;
  float *y = calloc(n + 64, 4), *xi = calloc(n + 64, 4); memcpy(xi, x, n * 4);
  static px_engine e; px_engine_init(&e, (float)sr); px_engine_set(&e, &p);
  for (long at = 0; at + 64 <= n; at += 64) px_engine_process(&e, xi + at, y + at, 64);
  if (pg != 1.0f) for (long i = 0; i < n; i++) y[i] = tanhf(pg * y[i]) / tanhf(pg);
  wr(v[2], y, n, sr); return 0; }

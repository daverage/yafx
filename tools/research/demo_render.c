/* SPDX-License-Identifier: GPL-3.0-only
 * demo_render.c: one effect, at its type defaults, through the engine, for the website demos (docs/audio/*.mp3).
 *   cc -O2 -Iengine -Ifirmware tools/research/demo_render.c firmware/px_math.c -lm -o build/demo_render
 *   build/demo_render in.wav out.wav BLOCK TYPE [p0 p1 p2 p3 p4]     (BLOCK: PITCH or SFX; TYPE: LOWEST_HQ or FEEDBACK)
 * Parameters default to the type's defaults (px_type_defaults). The input is scaled by 0.5, the pedal's ADC full scale in the engine; the
 * output is normalised to a peak of -1 dBFS. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "px_dsp.c"
static float *rd(const char *p, long *n, int *sr) {
  FILE *f = fopen(p, "rb"); if (!f) { perror(p); exit(1); } fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
  unsigned char *b = malloc(sz); fread(b, 1, sz, f); fclose(f); long q = 12; *sr = b[24] | b[25] << 8 | b[26] << 16; int ch = b[22];
  while (q < sz - 8) { unsigned L = b[q+4] | b[q+5] << 8 | b[q+6] << 16 | (unsigned)b[q+7] << 24;
    if (!memcmp(b + q, "data", 4)) { short *s = (short *)(b + q + 8); *n = L / (2 * ch); float *o = malloc(*n * 4); for (long i = 0; i < *n; i++) o[i] = s[i * ch] / 32768.0f; return o; }
    q += 8 + L + (L & 1); } exit(1); }
static void wr(const char *p, const float *x, long n, int sr) {
  FILE *o = fopen(p, "wb"); unsigned br = sr * 2, ds = n * 2, cs = 36 + ds, fl = 16, s32 = sr; short fm = 1, ch = 1, ba = 2, bp = 16;
  fwrite("RIFF", 1, 4, o); fwrite(&cs, 4, 1, o); fwrite("WAVEfmt ", 1, 8, o); fwrite(&fl, 4, 1, o); fwrite(&fm, 2, 1, o); fwrite(&ch, 2, 1, o);
  fwrite(&s32, 4, 1, o); fwrite(&br, 4, 1, o); fwrite(&ba, 2, 1, o); fwrite(&bp, 2, 1, o); fwrite("data", 1, 4, o); fwrite(&ds, 4, 1, o);
  for (long i = 0; i < n; i++) { short s = (short)(x[i] * 32767.0f); fwrite(&s, 2, 1, o); } fclose(o); }
int main(int c, char **v) {
  if (c < 5) { fprintf(stderr, "usage: demo_render in.wav out.wav PITCH|SFX LOWEST_HQ|FEEDBACK [p0..p4]\n"); return 1; }
  long n; int sr; float *x = rd(v[1], &n, &sr);
  const int blk = !strcmp(v[3], "SFX") ? PX_B_SFX : PX_B_PITCH, type = !strcmp(v[4], "FEEDBACK") ? PX_SFX_FEEDBACK : PX_PIT_LOWEST_HQ;
  px_preset_t p; px_preset_base(&p); for (int k = 0; k < PX_NBLK; k++) p.on[k] = 0;
  p.on[blk] = 1; p.type[blk] = (uint8_t)type; px_type_defaults(blk, type, p.p[blk]);
  for (int i = 0; i < 5 && 5 + i < c; i++) p.p[blk][i] = (uint8_t)atoi(v[5 + i]);
  const long tail = sr * 4; float *xi = calloc(n + tail + 64, 4), *y = calloc(n + tail + 64, 4); for (long i = 0; i < n; i++) xi[i] = x[i] * 0.5f;
  static px_engine e; px_engine_init(&e, (float)sr); px_engine_set(&e, &p);
  for (long at = 0; at + 64 <= n + tail; at += 64) px_engine_process(&e, xi + at, y + at, 64);
  float pk = 1e-9f; for (long i = 0; i < n + tail; i++) if (fabsf(y[i]) > pk) pk = fabsf(y[i]);
  for (long i = 0; i < n + tail; i++) y[i] *= 0.891f / pk;
  long end = n + tail; while (end > n && fabsf(y[end - 1]) < 1e-4f) end--;   /* the tail ends where the sound does */
  end += sr / 4; if (end > n + tail) end = n + tail;
  wr(v[2], y, end, sr); return 0; }

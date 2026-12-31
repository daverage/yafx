/* SPDX-License-Identifier: GPL-3.0-only
 * The freeze fitter's engine in the browser (docs/pxfreeze.wasm): tests/fit/freezelib.c, the fitter's view of the engine, with no libc.
 * JavaScript puts its numbers and audio after __heap_base (engine/wasm.sh exports it) and grows the memory as it needs. */
void *memcpy(void *d, const void *s, unsigned n) { char *a = d; const char *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, unsigned n) { char *a = d; while (n--) *a++ = (char)c; return d; }
int memcmp(const void *x, const void *y, unsigned n) { const unsigned char *a = x, *b = y; for (; n; n--, a++, b++) if (*a != *b) return *a < *b ? -1 : 1; return 0; }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *(const unsigned char *)a - *(const unsigned char *)b; }
#define PX_NAM_SLOTS                                    /* the hook below, for a capture the player loaded */
#include "../tests/fit/freezelib.c"
/* that capture: its weights (PXN_NW floats), level and timing. Whatever user slot the chain's MODEL names is this one */
static float fu_w[PXN_NW], fu_level;
static int fu_timing, fu_ok;
float *fz_user(float level_db, int timing) { fu_level = level_db; fu_timing = timing; fu_ok = 1; return fu_w; }
int px_ir_user(int slot, char *name12, float *h) { (void)slot; (void)name12; (void)h; return 0; }   /* (only amps are frozen) */
int px_nam_user(int slot, char *name12, float *level_db, int *timing, float *w)
{
    (void)slot;
    if (!fu_ok) return 0;
    memset(name12, 0, 12); *level_db = fu_level; *timing = fu_timing;
    if (w) memcpy(w, fu_w, sizeof fu_w);
    return 1;
}
int px_frz_user(int id, float *w) { (void)id; (void)w; return 0; }   /* (what is frozen already is not frozen again) */

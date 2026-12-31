/* SPDX-License-Identifier: GPL-3.0-only
 * The freeze fitter's view of the engine (tools/freeze/fit_chain.py): any chain rendered as the pedal plays it, and the AMP block with
 * its numbers given by the caller instead of the table (engine/px_rig.h AV). The engine is included as it is: nothing in it changes.
 *   cc -O2 -w -shared -fPIC -Iengine tests/fit/freezelib.c firmware/px_math.c -lm -o build/freeze/lib.so */
#include "../../engine/px_dsp.c"
static px_engine fz;
static int fz_vlevel = PX_VALVE_LEVEL_UNITY;
void fz_valve_level(int v) { fz_vlevel = v; }          /* the Valve's LEVEL in the chains that follow */

static void fz_blank(px_preset_t *p)
{
    memset(p, 0, sizeof *p); px_order_default(p->order); p->patch_volume = 50;
    p->valve_drive = PX_VALVE_DEFAULT; p->valve_level = PX_VALVE_LEVEL_UNITY;
}
static void fz_play(const float *in, float *out, int n)
{
    float b[64];
    for (int i = 0; i < n; i += 64) {
        const int m = n - i < 64 ? n - i : 64;
        for (int k = 0; k < 64; k++) b[k] = k < m ? in[i + k] : 0.0f;
        px_engine_process(&fz, b, b, 64);
        for (int k = 0; k < m; k++) out[i + k] = b[k];
    }
}
int fz_find(const char *block, const char *type, int *b, int *t)
{
    for (*b = 0; *b < PX_NBLK && strcmp(px_block_label(*b), block); ++*b) { }
    if (*b == PX_NBLK) return -1;
    for (*t = 0; *t < px_ntypes(*b); ++*t) if (!px_type_retired(*b, *t) && !strcmp(px_type_name(*b, *t), type)) return 0;
    return -1;
}
int fz_nam_knob(int model) { return px_nam_knob(model); }
void fz_defaults(int b, int t, int *q) { uint8_t v[PX_NPAR]; px_type_defaults(b, t, v); for (int k = 0; k < PX_NPAR; k++) q[k] = v[k]; }
/* blk: nblk rows of {block, type, 5 settings}, played in the order given (after the gate, before every other block); valve: -1 off, else its drive */
void fz_chain(const int *blk, int nblk, int valve, const float *in, float *out, int n)
{
    px_preset_t p; fz_blank(&p);
    uint8_t def[PX_NBLK]; int no = 0; unsigned used = 1u << PX_B_GATE;
    px_order_default(def); p.order[no++] = PX_B_GATE;
    for (int i = 0; i < nblk; i++) { p.order[no++] = (uint8_t)blk[7 * i]; used |= 1u << blk[7 * i]; }
    for (int i = 0; i < PX_NBLK; i++) if (!((used >> def[i]) & 1u)) p.order[no++] = def[i];
    for (int i = 0; i < nblk; i++, blk += 7) {
        p.on[blk[0]] = 1; p.type[blk[0]] = (uint8_t)blk[1];
        for (int k = 0; k < PX_NPAR; k++) p.p[blk[0]][k] = (uint8_t)blk[2 + k];
    }
    if (valve >= 0) { p.valve_on = 1; p.valve_drive = (uint8_t)valve; p.valve_level = (uint8_t)fz_vlevel; }
    px_engine_init(&fz, 44100.0f); px_engine_set(&fz, &p);
    fz_play(in, out, n);
}
/* a table row as the fitter's numbers: g bias lp hp (4 each), tight bright bright_db bass_f bass_db mid midq scoop treb_f treb_db pres pres_db
 * res res_db vf vdb sag pw out_db (35). Returns the number of stages. */
int fz_row(int t, float *v)
{
    const amp_v *a = &AV[t];
    for (int i = 0; i < 4; i++) { const int s = i < a->n ? i : a->n - 1; v[i] = a->g[s] * 1.1f; v[4 + i] = a->bias[s]; v[8 + i] = a->lp[s]; v[12 + i] = a->hp[s]; }
    float *w = v + 16;
    *w++ = a->tight; *w++ = a->bright ? a->bright : 2500.0f; *w++ = a->bright ? 0.5f * a->bright_db : 0.0f; *w++ = a->bass; *w++ = 0.0f;
    *w++ = a->mid; *w++ = a->midq10 * 0.1f; *w++ = a->scoop; *w++ = a->treb; *w++ = 0.0f; *w++ = a->pres; *w++ = 2.5f;
    *w++ = a->res; *w++ = a->res_db; *w++ = a->vf ? a->vf : 1000.0f; *w++ = a->vdb; *w++ = a->sag100; *w++ = a->pw10 * 0.1f; *w++ = AMP_LVL[t][5];
    return a->n;
}
/* a fit as the pedal holds it (engine/px_rig.h frz_load, PX_FRZ_NW floats): it was made under the trim of the table amp it borrows and plays under FROZEN's */
void fz_slot(const float *v, int nst, float *w)
{
    w[0] = (float)nst;
    memcpy(w + 1, v, (PX_FRZ_NW - 1) * sizeof *w);
    w[PX_FRZ_NW - 1] += AMP_DB[nst >= 4 ? PX_AMP_5150 : PX_AMP_JCM900] - AMP_DB[PX_AMP_FROZEN];
}
/* the AMP block alone with these numbers: what rc_amp works out, from v. The same code and the same cost as a table amp of that many stages.
 * nst < 0: played as a table amp of -nst stages (JCM900's power amp at x2), for the tests that hold the two together */
void fz_amp(const float *v, int nst, const float *in, float *out, int n)
{
    const int table = nst < 0;
    if (table) nst = -nst;
    px_preset_t p; fz_blank(&p);
    p.on[PX_B_AMP] = 1; p.type[PX_B_AMP] = nst >= 4 ? PX_AMP_5150 : nst == 3 ? PX_AMP_JCM900 : PX_AMP_TWIN;
    for (int k = 0; k < PX_NPAR; k++) p.p[PX_B_AMP][k] = 50;
    px_engine_init(&fz, 44100.0f); px_engine_set(&fz, &p);
    px_engine *e = &fz; const float sr = e->sr, osr = sr * PX_OVERSAMPLE, *w = v + 16;
    e->amp_n = nst;
    if (!table) { e->amp_nam = 1; e->nam_in_g = 1.0f; } /* played as the pedal plays a frozen amp (rc_frz): its power amp never at x2, as JCM900's is */
    for (int i = 0; i < nst; i++) {
        e->amp_g[i] = v[i]; e->amp_bias[i] = v[4 + i]; e->amp_boff[i] = amp_triode(v[4 + i]);
        op_lp(&e->amp_lp[i], osr, v[8 + i] * 0.85f); op_hp(&e->amp_hp[i], osr, v[12 + i]);
    }
    bq_highpass(&e->amp_tight, sr, w[0], 0.7f); bq_highshelf(&e->amp_bright, sr, w[1], w[2]);
    bq_lowshelf(&e->ts_low, sr, w[3], w[4]); bq_peak(&e->ts_mid, sr, w[5], w[6], w[7]); bq_highshelf(&e->ts_high, sr, w[8], w[9]);
    bq_highshelf(&e->amp_pres, sr, w[10], w[11]); bq_lowshelf(&e->amp_res, sr, w[12], w[13]); bq_peak(&e->amp_voice, sr, w[14], 0.8f, w[15]);
    e->amp_sagk = w[16] * 0.012f; e->amp_pw = w[17]; e->amp_pwn = 1.0f / px_tanh(w[17]); e->amp_out = powf(10.0f, w[18] * 0.05f);
    fz_play(in, out, n);
}
/* the table's own amp at noon: the test that fz_amp is the engine's amp (fit_chain.py --selftest) */

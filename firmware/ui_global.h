/* SPDX-License-Identifier: GPL-3.0-only
 * Global settings page. Shares the store and live audio settings with the USB editor. */
#pragma once
#include "px_clock.h"
#ifdef ST_NSLOT
typedef char sv_n_check[SV_FACTORY == ST_NSLOT ? 1 : -1];   /* SAVE's FACTORY entry (ui.h) comes right after the last slot */
#endif

enum { GL_EQ,
#if PX_PA
       GL_PA,
#endif
       GL_HPF, GL_HUM, GL_LIMITER, GL_LEVELLER, GL_TRAIN, GL_NOISE, GL_TUNER_LIGHTS, GL_BUTTON_LIGHTS, GL_CLOCK, GL_DIAG, GL_ROWS };
enum { GL_PA_IR, GL_PA_RV, GL_PA_MIX, GL_PA_DEC, GL_PA_TONE, GL_PA_ROWS };   /* the PA OUTPUT page (engine/px_pa.h) */
#if !PX_PA
#define GL_PA 255u                                     /* (no such row: the PA output is not built) */
#endif
static uint8_t gl_row, gl_eq_page, gl_pa_page, gl_tr_page, gl_edit, gl_dirty, gl_redraw, gl_was_dirty, gl_was_lights;
static px_global_t gl_was;                             /* the settings as an edit began (HOME puts them back) */
#define GL_TRN 32u                                     /* LIMITER, LEVELLER: the value is the trained one */

static unsigned global_value(unsigned row)
{
    if (gl_eq_page) return st_cfg.g.eq[row];
    if (gl_pa_page) switch (row) {
    case GL_PA_IR: return st_cfg.g.ir;
    case GL_PA_RV: return st_cfg.g.rv;
    case GL_PA_MIX: return st_cfg.g.rv_mix;
    case GL_PA_DEC: return st_cfg.g.rv_dec;
    default: return st_cfg.g.rv_tone;
    }
    switch (row) {
    case GL_HPF: return st_cfg.g.hpf;
    case GL_HUM: return st_cfg.g.hum;
    case GL_LIMITER: return st_cfg.g.trn & PX_TRN_LIM ? GL_TRN : st_cfg.g.lim;
    case GL_LEVELLER: return st_cfg.g.lvl | (st_cfg.g.trn & PX_TRN_LVL ? GL_TRN : 0u);
    case GL_TRAIN: return px_trained(&st_cfg.g);
    case GL_NOISE: return st_cfg.g.nf;
    case GL_TUNER_LIGHTS: return st_cfg.lights & 3u;
    case GL_BUTTON_LIGHTS: return (st_cfg.lights & 4u) == 0;
    case GL_CLOCK: return (st_cfg.lights & ST_CLK_OFF) == 0;
    default: return 0;
    }
}

static void global_text(char *s, unsigned row, unsigned value)
{
    if (gl_eq_page) { global_db(s, (int)value - 24); return; }
    if (gl_pa_page) { if (row <= GL_PA_RV) b_str(s, value ? "ON" : "OFF"); else b_num(s, value); return; }
    switch (row) {
    case GL_HPF: if (value) { b_num(s, value); b_str(s, " HZ"); } else b_str(s, "OFF"); break;
    case GL_HUM: b_str(s, value == 1u ? "50 HZ" : value == 2u ? "60 HZ" : value ? "AUTO" : "OFF"); break;
    case GL_LIMITER: if (value & GL_TRN) b_str(s, "TRAINED"); else if (value) global_db(s, -(int)value); else b_str(s, "OFF"); break;
    case GL_LEVELLER:                                  /* v107: the target over the guitar; AUTO: measured again after every change */
        if (!value) { b_str(s, "OFF"); break; }
        if (!(value & GL_TRN)) b_str(s, "AUTO ");
        { char t[12] = ""; global_db(t, 2 * ((int)(value & 31u) - 1)); b_str(s, t); }
        break;
    case GL_TRAIN: b_str(s, value ? "RETRAIN" : "START"); break;
    case GL_NOISE: if (value) global_db(s, -(int)value); else b_str(s, "LEARN"); break;
    case GL_BUTTON_LIGHTS: b_str(s, value ? "ON" : "OFF"); break;
    case GL_CLOCK: b_str(s, value ? "396 MHZ" : "360 MHZ"); break;
    case GL_TUNER_LIGHTS: b_str(s, value == 2u ? "STROBE" : value == 1u ? "NEEDLE" : "BLINK"); break;
    default: b_str(s, ">"); break;
    }
}

/* the training's page: what to play, how far it is, how loud the guitar is */
static void global_train_draw(void)
{
    px_train_t t;
    if (lt_service(&t)) gl_dirty = 1;
    const int quiet = t.state == PX_TRAIN_QUIET, playing = t.state == PX_TRAIN_LOUD || t.state == PX_TRAIN_NORMAL || quiet, ok = t.state == PX_TRAIN_DONE || t.state == PX_TRAIN_LEARNED;
    if (gl_redraw) { gl_redraw = 0; uc.full = 1; }
    const uint32_t k[3] = {t.state, playing ? t.pct : 0u, playing ? t.level : 0u};
    if (!ui_page_due(SCR_TRAIN, ui_sum(2166136261u, k, sizeof k))) return;
    static const char *const L[] = {"STOPPED", "PLAY AS LOUD AS YOU CAN", "PLAY AS YOU NORMALLY DO", "TRAINED", "PLAY LOUDER IN STEP 1", "MUTE THE STRINGS", "LEARNED", "NOT QUIET ENOUGH"};
    char s[40] = "";
    if (t.state == PX_TRAIN_DONE) { b_str(s, "LOUD IS "); b_num(s, ((unsigned)t.np - t.lp + 1u) / 2u); b_str(s, " DB OVER NORMAL"); }
    else if (t.state >= PX_TRAIN_QUIET) b_str(s, quiet ? "Volume up" UI_DOT "Home: cancel" : t.state == PX_TRAIN_NOISY ? "MUTE ALL THE STRINGS" : "FOR THE MONO SYNTH");
    else b_str(s, playing ? (t.state == PX_TRAIN_LOUD ? "Step 1 of 2" UI_DOT "Home: cancel" : "Step 2 of 2" UI_DOT "Home: cancel") : t.state == PX_TRAIN_ALIKE ? "NOT LOUD ENOUGH" : "");
    ui_colors(ok ? UI_OK : UI_PAPER, C_INK);
    if (ui_head(lt_want & LT_NOISE ? "SYNTH NOISE" : "LEVEL TRAINING", s, 0, HD_NONE)) { ft_caps = 1; ui_big(PG_Y0, 3u * PG_H, L[t.state], pg.fg, pg.bg); ft_caps = 0; }
    ui_rows(PG_ROWS, 0);
    if (playing) {
        char p[12] = ""; b_num(p, t.pct > 100u ? 100u : t.pct); b_str(p, "%");
        ui_row(3, "PROGRESS", p, t.pct, RW_PLAIN, 0);
        ui_row(4, "GUITAR", "", t.level, RW_PLAIN, 0);
    } else {
        ui_row(3, "", "", -1, RW_PLAIN, 0);
        ui_row(4, ok ? "PUSH: OK" : "PUSH: TRY AGAIN", "", -1, RW_PLAIN, 0);
    }
}
static void global_train(uint8_t want) { if (want & LT_NOISE) lt_noise(LT_PEDAL); else lt_start(LT_PEDAL, want); gl_tr_page = gl_redraw = 1; gl_edit = 0; }
static uint8_t global_untrained(void)                  /* what is set to TRAINED and has no baseline yet */
{
    return px_trained(&st_cfg.g) ? 0u : st_cfg.g.trn;
}
static void global_train_end(void)                     /* cancelled: what waited for it is off */
{
    const uint8_t w = global_untrained();
    lt_stop();
    if (w & PX_TRN_LVL) st_cfg.g.lvl = 0;
    if (w & PX_TRN_LIM) st_cfg.g.lim = 0;
    if (w) { lt_fix(); audio_globals(&st_cfg.g); }
    gl_tr_page = 0; gl_redraw = 1;
}

static void global_draw(void)
{
    if (gl_tr_page) { global_train_draw(); return; }
    static const char *const ROWS[GL_ROWS] = {"OUTPUT EQ",
#if PX_PA
                                            "PA OUTPUT",
#endif
                                            "INPUT HIGH-PASS", "HUM FILTER", "LIMITER", "LEVELLER", "LEVEL TRAINING", "SYNTH NOISE",
                                            "TUNER LIGHTS", "BUTTON LIGHTS", "CLOCK SPEED", "DIAGNOSTICS"};
    static const char *const BANDS[5] = {"80 HZ", "250 HZ", "1 KHZ", "3.5 KHZ", "9 KHZ"};
    static const char *const PA[GL_PA_ROWS] = {"CAB IR", "ROOM REVERB", "REVERB MIX", "REVERB DECAY", "REVERB TONE"};
    const int sub = gl_eq_page || gl_pa_page;
    const unsigned count = gl_eq_page ? 5u : gl_pa_page ? (unsigned)GL_PA_ROWS : GL_ROWS;
    if (gl_redraw) { gl_redraw = 0; uc.full = 1; }
    unsigned k[GL_ROWS + 3u] = {gl_row, gl_edit, (unsigned)gl_eq_page | (unsigned)gl_pa_page << 1};
    for (unsigned i = 0; i < count; i++) k[3u + i] = global_value(i);
    if (!ui_page_due(SCR_GLOBAL, ui_sum(2166136261u, k, sizeof k))) return;
    ui_colors(UI_PAPER, C_INK);
    ui_head(gl_eq_page ? "OUTPUT EQ" : gl_pa_page ? "PA OUTPUT" : "GLOBAL", gl_edit ? UI_EDIT_HINT : sub ? "Push: edit" UI_DOT "Home: back" : gl_row == GL_CLOCK ? (clk_fast ? "At 396 MHz now" UI_DOT "Restart to change" : "At 360 MHz now" UI_DOT "Restart to change") : gl_row == GL_NOISE ? (st_cfg.g.nf ? "Push: off" : "Push: mute the strings") : "SAVED WHEN YOU LEAVE", 0, HD_NONE);
    const uint32_t top = ui_rows(count, gl_row);
    for (uint32_t i = 0; i < PG_ROWS && top + i < count; i++) {
        const unsigned row = top + i, value = global_value(row);
        char s[24] = "";
        global_text(s, row, value);
        ui_row(i, gl_eq_page ? BANDS[row] : gl_pa_page ? PA[row] : ROWS[row], s,
               gl_eq_page ? (int)value * 100 / 48 : gl_pa_page && row > GL_PA_RV ? (int)value : -1,
               row != gl_row ? RW_PLAIN : gl_edit ? RW_EDIT : RW_SEL, 0);
    }
}

static void global_open(void)
{
    ui_tn_have = 0;
    a_tmute = 0;
    ug.fs = ug.fs_b = -1;
    ug.gt[0] = ug.gt[1] = 0;
    ui_mode = M_GLOBAL;
    gl_row = gl_eq_page = gl_pa_page = gl_tr_page = gl_edit = 0;
    gl_redraw = 1;
}

static unsigned global_step(const uint8_t *values, unsigned count, unsigned current, int dd)
{
    if (dd > 0) {
        for (unsigned i = 0; i < count; i++) if (values[i] > current) return values[i];
    } else {
        for (unsigned i = count; i > 0; i--) if (values[i - 1] < current) return values[i - 1];
    }
    return current;
}

/* the next in a list that is not in rising order; a value that is not in it (the editor's finer ones): the nearest below it counts as it */
static unsigned global_next(const uint8_t *values, unsigned count, unsigned current, int dd)
{
    unsigned at = 0;
    for (unsigned i = 0; i < count; i++)
        if ((values[i] & GL_TRN) == (current & GL_TRN) && values[i] <= current && (!at || values[i] >= values[at])) at = i;
    if (dd > 0) return values[at + 1u < count ? at + 1u : at];
    return values[values[at] == current && at ? at - 1u : at];
}

static int global_clamp(int value, int max) { return value < 0 ? 0 : value > max ? max : value; }

static void global_turn(int dd, int fast)
{
    if (gl_tr_page) return;
    if (!gl_edit) {
        gl_row = (uint8_t)ui_row_step(gl_row, gl_eq_page ? 5u : gl_pa_page ? (uint32_t)GL_PA_ROWS : (uint32_t)GL_ROWS, dd);
        return;
    }
    static const uint8_t HPF[] = {0, 20, 25, 30, 40, 55, 70, 80, 100, 120, 140};
    static const uint8_t LIMITER[] = {0, GL_TRN, 1, 2, 4, 6, 8, 12, 18, 24};   /* OFF, TRAINED, -0.5 .. -12 dB */
    static const uint8_t LEVELLER[] = {0, GL_TRN | 1, GL_TRN | 4, GL_TRN | 7, GL_TRN | 10, GL_TRN | 13, 1, 4, 7, 10, 13};   /* OFF; trained 0, +3 .. +12 dB; the same, AUTO */
    const unsigned before = global_value(gl_row);
    if (gl_eq_page) st_cfg.g.eq[gl_row] = (uint8_t)global_clamp((int)before + dd, 48);
    else if (gl_pa_page) {
        const uint8_t v = gl_row <= GL_PA_RV ? (uint8_t)(dd > 0) : (uint8_t)global_clamp((int)before + dd * (fast ? 10 : 5), 100);
        switch (gl_row) {
        case GL_PA_IR: st_cfg.g.ir = v; break;
        case GL_PA_RV: st_cfg.g.rv = v; break;
        case GL_PA_MIX: st_cfg.g.rv_mix = v; break;
        case GL_PA_DEC: st_cfg.g.rv_dec = v; break;
        default: st_cfg.g.rv_tone = v; break;
        }
    }
    else switch (gl_row) {
    case GL_HPF: st_cfg.g.hpf = (uint8_t)global_step(HPF, sizeof HPF, before, dd); break;
    case GL_HUM: st_cfg.g.hum = (uint8_t)global_clamp((int)before + dd, 3); break;
    case GL_LIMITER: {
        const unsigned v = global_next(LIMITER, sizeof LIMITER, before, dd);
        st_cfg.g.lim = v == GL_TRN ? 1u : (uint8_t)v;
        st_cfg.g.trn = (uint8_t)((st_cfg.g.trn & ~PX_TRN_LIM) | (v == GL_TRN ? PX_TRN_LIM : 0u));
        break;
    }
    case GL_LEVELLER: {
        const unsigned v = global_next(LEVELLER, sizeof LEVELLER, before, dd);
        st_cfg.g.lvl = (uint8_t)(v & 31u);
        st_cfg.g.trn = (uint8_t)((st_cfg.g.trn & ~PX_TRN_LVL) | (v & GL_TRN ? PX_TRN_LVL : 0u));
        break;
    }
    case GL_TUNER_LIGHTS: st_cfg.lights = (uint8_t)((st_cfg.lights & ~3u) | (unsigned)global_clamp((int)before + dd, 2)); break;
    case GL_BUTTON_LIGHTS: st_cfg.lights = (uint8_t)((st_cfg.lights & ~4u) | (dd > 0 ? 0u : 4u)); break;
    case GL_CLOCK: st_cfg.lights = (uint8_t)((st_cfg.lights & ~ST_CLK_OFF) | (dd > 0 ? 0u : ST_CLK_OFF)); break;
    }
    if (before != global_value(gl_row)) {
        gl_dirty = 1;
        if (gl_eq_page || gl_pa_page || gl_row <= GL_LEVELLER) audio_globals(&st_cfg.g);
    }
}

static int global_save(void (*then)(void))   /* 1: it failed, the message is up and then() follows it (ui_msg_hold) */
{
    lt_fix();
    if (!gl_dirty) return 0;
    if (!st_commit()) { gl_dirty = 0; return 0; }
    ui_note("GLOBAL SAVE FAILED", UI_TXT, C_ALERT);
    ui_msg_hold(then);
    return 1;
}

static void global_push(void)
{
    if (gl_tr_page) {
        px_train_t t; if (lt_service(&t)) gl_dirty = 1;
        if (t.state == PX_TRAIN_DONE || t.state == PX_TRAIN_LEARNED) global_train_end();
        else if (t.state != PX_TRAIN_LOUD && t.state != PX_TRAIN_NORMAL && t.state != PX_TRAIN_QUIET) global_train(lt_want);
        return;
    }
    if (!gl_eq_page && !gl_pa_page && gl_row == GL_EQ) { gl_eq_page = gl_redraw = 1; gl_row = 0; }
    else if (!gl_eq_page && !gl_pa_page && gl_row == GL_PA) { gl_pa_page = gl_redraw = 1; gl_row = 0; }
    else if (!gl_eq_page && !gl_pa_page && gl_row == GL_DIAG) { if (!global_save(diag_open)) diag_open(); }
    else if (!gl_eq_page && !gl_pa_page && gl_row == GL_TRAIN) global_train(0);
    else if (!gl_eq_page && !gl_pa_page && gl_row == GL_NOISE) {   /* learned: a push forgets it */
        if (st_cfg.g.nf) { st_cfg.g.nf = 0; gl_dirty = 1; audio_globals(&st_cfg.g); } else global_train(LT_NOISE);
    }
    else {
        if (!gl_edit) { gl_was = st_cfg.g; gl_was_lights = st_cfg.lights; gl_was_dirty = gl_dirty; }
        gl_edit ^= 1u;
        if (!gl_edit && global_untrained()) global_train(global_untrained());   /* TRAINED chosen, and no baseline yet: now */
    }
}

static void global_back(void)
{
    if (gl_tr_page) { global_train_end(); return; }
    if (gl_edit) {                     /* the value as it was */
        st_cfg.g = gl_was; st_cfg.lights = gl_was_lights; gl_dirty = gl_was_dirty; gl_edit = 0;
        audio_globals(&st_cfg.g);
        return;
    }
    if (global_untrained()) { global_train(global_untrained()); return; }
    if (gl_eq_page) { gl_eq_page = gl_edit = 0; gl_row = GL_EQ; gl_redraw = 1; return; }
    if (gl_pa_page) { gl_pa_page = gl_edit = 0; gl_row = GL_PA; gl_redraw = 1; return; }
    global_save(0);
    ui_home();
    uc.screen = -1;
    ui_invalidate();
}

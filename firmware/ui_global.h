/* SPDX-License-Identifier: GPL-3.0-only
 * Global settings page. Shares the store and live audio settings with the USB editor. */
#pragma once
#ifdef ST_NSLOT
typedef char sv_n_check[SV_FACTORY == ST_NSLOT ? 1 : -1];   /* SAVE's FACTORY entry (ui.h) comes right after the last slot */
#endif

enum { GL_EQ, GL_PA, GL_HPF, GL_LIMITER, GL_LEVELLER, GL_TUNER_LIGHTS, GL_BUTTON_LIGHTS, GL_DIAG, GL_ROWS };
enum { GL_PA_IR, GL_PA_RV, GL_PA_MIX, GL_PA_DEC, GL_PA_TONE, GL_PA_ROWS };   /* the PA OUTPUT page (engine/px_pa.h) */
static uint8_t gl_row, gl_eq_page, gl_pa_page, gl_edit, gl_dirty, gl_redraw;
static int gl_shown[GL_ROWS];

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
    case GL_LIMITER: return st_cfg.g.lim;
    case GL_LEVELLER: return st_cfg.g.lvl;
    case GL_TUNER_LIGHTS: return st_cfg.lights & 3u;
    case GL_BUTTON_LIGHTS: return (st_cfg.lights & 4u) == 0;
    default: return 0;
    }
}

static void global_text(char *s, unsigned row, unsigned value)
{
    if (gl_eq_page) { global_db(s, (int)value - 24); return; }
    if (gl_pa_page) { if (row <= GL_PA_RV) b_str(s, value ? "ON" : "OFF"); else b_num(s, value); return; }
    switch (row) {
    case GL_HPF: if (value) { b_num(s, value); b_str(s, " HZ"); } else b_str(s, "OFF"); break;
    case GL_LIMITER: if (value) global_db(s, -(int)value); else b_str(s, "OFF"); break;
    case GL_LEVELLER: if (value) global_db(s, 2 * ((int)value - 1)); else b_str(s, "OFF"); break;   /* v107: the target over the guitar */
    case GL_BUTTON_LIGHTS: b_str(s, value ? "ON" : "OFF"); break;
    case GL_TUNER_LIGHTS: b_str(s, value == 2u ? "STROBE" : value == 1u ? "NEEDLE" : "BLINK"); break;
    default: b_str(s, ">"); break;
    }
}

static void global_draw(void)
{
    static const char *const ROWS[GL_ROWS] = {"OUTPUT EQ", "PA OUTPUT", "INPUT HIGH-PASS", "LIMITER", "LEVELLER",
                                            "TUNER LIGHTS", "BUTTON LIGHTS", "DIAGNOSTICS"};
    static const char *const BANDS[5] = {"80 HZ", "250 HZ", "1 KHZ", "3.5 KHZ", "9 KHZ"};
    static const char *const PA[GL_PA_ROWS] = {"CAB IR", "ROOM REVERB", "REVERB MIX", "REVERB DECAY", "REVERB TONE"};
    const int sub = gl_eq_page || gl_pa_page;
    if (gl_redraw) {
        gl_redraw = 0;
        lcd_rect(0, 0, 240, 240, UI_BG);
        ft_box(0, 4, 240, gl_eq_page ? "OUTPUT EQ" : gl_pa_page ? "PA OUTPUT" : "GLOBAL", &FT_MD, BLK, UI_ACC, 1);
        lcd_rect(0, F_Y, 240, 240u - F_Y, UI_PANEL);
        ft_box(0, F_Y + 3u, 240, sub ? "PUSH: EDIT   HOME: BACK" : "PUSH: EDIT   HOME: SAVE/EXIT", &FT_SM, UI_DIM, UI_PANEL, 1);
        for (unsigned i = 0; i < GL_ROWS; i++) gl_shown[i] = -1;
    }
    const unsigned count = gl_eq_page ? 5u : gl_pa_page ? (unsigned)GL_PA_ROWS : GL_ROWS;
    for (unsigned i = 0; i < count; i++) {
        unsigned value = global_value(i);
        int selected = i == gl_row;
        int state = (int)value | selected << 8 | (selected && gl_edit) << 9;
        if (gl_shown[i] == state) continue;
        gl_shown[i] = state;
        uint32_t y = 33u + i * (sub ? 32u : 23u);
        uint16_t bg = selected ? C_CARD : UI_BG;
        char s[16] = "";
        global_text(s, i, value);
        lcd_rect(0, y, 240, sub ? 29u : 22u, bg);
        if (selected) lcd_rect(0, y, 3, sub ? 29u : 22u, UI_ACC);
        ft_box(8, y + 4u, 141, gl_eq_page ? BANDS[i] : gl_pa_page ? PA[i] : ROWS[i], &FT_SM, selected ? UI_TXT : UI_DIM, bg, 0);
        ft_box(151, y + 4u, 80, s, &FT_SM, selected && gl_edit ? UI_ACC : UI_TXT, bg, 2);
    }
}

static void global_open(void)
{
    ui_tn_have = 0;
    a_tmute = 0;
    ug.fs = ug.fs_b = -1;
    ug.gt[0] = ug.gt[1] = 0;
    ui_mode = M_GLOBAL;
    gl_row = gl_eq_page = gl_pa_page = gl_edit = 0;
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

static int global_clamp(int value, int max) { return value < 0 ? 0 : value > max ? max : value; }

static void global_turn(int dd, int fast)
{
    if (!gl_edit) {
        gl_row = (uint8_t)global_clamp((int)gl_row + dd, (gl_eq_page ? 5 : gl_pa_page ? GL_PA_ROWS : GL_ROWS) - 1);
        return;
    }
    static const uint8_t HPF[] = {0, 20, 25, 30, 40, 55, 70, 80, 100, 120, 140};
    static const uint8_t LIMITER[] = {0, 1, 2, 4, 6, 8, 12, 18, 24};
    static const uint8_t LEVELLER[] = {0, 1, 4, 7, 10, 13};   /* OFF, 0, +3, +6, +9, +12 dB */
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
    case GL_LIMITER: st_cfg.g.lim = (uint8_t)global_step(LIMITER, sizeof LIMITER, before, dd); break;
    case GL_LEVELLER: st_cfg.g.lvl = (uint8_t)global_step(LEVELLER, sizeof LEVELLER, before, dd); break;
    case GL_TUNER_LIGHTS: st_cfg.lights = (uint8_t)((st_cfg.lights & 4u) | global_clamp((int)before + dd, 2)); break;
    case GL_BUTTON_LIGHTS: st_cfg.lights = (uint8_t)((st_cfg.lights & 3u) | (dd > 0 ? 0u : 4u)); break;
    }
    if (before != global_value(gl_row)) {
        gl_dirty = 1;
        if (gl_eq_page || gl_pa_page || gl_row <= GL_LEVELLER) audio_globals(&st_cfg.g);
    }
}

static int global_save(void (*then)(void))   /* 1: it failed, the message is up and then() follows it (ui_msg_hold) */
{
    if (!gl_dirty) return 0;
    if (!st_commit()) { gl_dirty = 0; return 0; }
    ft_box(0, F_Y + 3u, 240, "GLOBAL SAVE FAILED", &FT_SM, WHT, RED, 1);
    ui_msg_hold(then);
    return 1;
}

static void global_push(void)
{
    if (!gl_eq_page && !gl_pa_page && gl_row == GL_EQ) { gl_eq_page = gl_redraw = 1; gl_row = 0; }
    else if (!gl_eq_page && !gl_pa_page && gl_row == GL_PA) { gl_pa_page = gl_redraw = 1; gl_row = 0; }
    else if (!gl_eq_page && !gl_pa_page && gl_row == GL_DIAG) { if (!global_save(diag_open)) diag_open(); }
    else gl_edit ^= 1u;
}

static void global_back(void)
{
    if (gl_eq_page) { gl_eq_page = gl_edit = 0; gl_row = GL_EQ; gl_redraw = 1; return; }
    if (gl_pa_page) { gl_pa_page = gl_edit = 0; gl_row = GL_PA; gl_redraw = 1; return; }
    global_save(0);
    ui_home();
    uc.screen = -1;
    ui_invalidate();
}

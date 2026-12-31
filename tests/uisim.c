/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — the pedal's screen on the PC: firmware/ui.h + ui_text.h + fonts.h drawn into a 240x240 RGB565
 * frame buffer, exactly as the pedal streams it (window + pixels). Writes PPM screenshots of a script of actions.
 *   cc -O1 -Iengine -Ifirmware -o build/uisim tests/uisim.c engine/px_dsp.c firmware/px_math.c -lm
 *   build/uisim OUTDIR        -> OUTDIR/NN_name.ppm ; also checks that every pixel is drawn on each full page
 * The frame buffer starts (and is re-poisoned before each full page) in magenta: any pixel left magenta after a
 * full redraw is a gap in the page's layout. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "px_dsp.h"
#include "../firmware/px_midi.h"

#include "simlcd.h"
#define POISON 0xF81F

static void fm1_wdt_feed(void) { }
static void fm1_delay_ms(int ms) { (void)ms; }

static px_preset_t PRESET;
static uint32_t cur_preset = 0;
static uint32_t master_vol = 80;
static volatile uint8_t ua_reamp;                 /* v110: reamp (px_audio.h) */
static px_preset_t saved[52];
static int saved_ok[52];
#include "../firmware/px_scene.h"
static px_scene_record saved_scenes[52];
static void st_get(uint32_t k, px_preset_t *p) { if (saved_ok[k]) *p = saved[k]; else px_preset_factory(p, (int)k); }
static uint8_t saved_mode[52];                             /* v100: footswitch mode per preset (0xFF: none) */
static int st_save(uint32_t k, const px_preset_t *p) { saved[k] = *p; saved_ok[k] = 1; saved_mode[k] = 0xFFu; return 0; }
static int st_reset(uint32_t k) { saved_ok[k] = 0; memset(&saved_scenes[k], 0, sizeof saved_scenes[k]); return 0; }
static int st_saved(uint32_t k) { return saved_ok[k]; }
static uint8_t saved_fs[52], ui_fs = 0xFFu;                 /* v48: footswitch assignments */
static uint8_t st_fs_of(uint32_t k) { return saved_ok[k] ? saved_fs[k] : 0xFFu; }
static uint8_t saved_gs[52][4];                             /* v75: footswitch gestures */
static void st_gs_of(uint32_t k, uint8_t *out) { for (int i = 0; i < 4; i++) out[i] = saved_ok[k] ? saved_gs[k][i] : 0xFFu; }
static uint8_t saved_fx[52][4];                             /* footswitches that control any setting */
static void st_fx_of(uint32_t k, uint8_t *out) { for (int i = 0; i < 4; i++) out[i] = saved_ok[k] ? saved_fx[k][i] : 0xFFu; }
static int st_save_fsg(uint32_t k, const px_preset_t *p, uint8_t fs, const uint8_t *gs) { st_save(k, p); saved_fs[k] = fs; memset(saved_fx[k], 0xFF, 4); for (int i = 0; i < 4; i++) saved_gs[k][i] = gs ? gs[i] : 0xFFu; return 0; }
static int st_save_fs(uint32_t k, const px_preset_t *p, uint8_t fs) { return st_save_fsg(k, p, fs, 0); }
static void load_preset(uint32_t i);
static int a_level_db(int ch) { return ch ? -84 : -62; }
static uint8_t a_pf[PX_NBLK] = {0, 0, 0, 64, 0, 3, 0, 5, 7};   /* v38: CPU per block (the tuner's footer) */
static volatile uint8_t a_tmute;
static int bat_mv = 3920, bat_usb_mv = 0;
static int32_t bat_raw[5] = {612, 1, 0, 3, 91};   /* bat_read's raw values (the tuner page shows them) */
static int bat_pct = -1;                /* (-1: the gauge from bat_mv) */

static void b_num(char *d, uint32_t v) { char t[12]; int n = 0; while (*d) d++; do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v); while (n) *d++ = t[--n]; *d = 0; }
static void b_str(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; }
static int midi_saved;
static void midi_persist(void) { midi_saved++; }
#include "ui_text.h"
#include "ui.h"
static unsigned restore_count;
static void ui_restore_shed(void) { restore_count++; ui_shed = 0; }
static struct { px_global_t g; uint8_t lights, btn[UI_NBTN]; } st_cfg = {{0, {24, 24, 24, 24, 24}, 0}, 1, {[PX_B_MOD] = 1, [PX_B_SYN] = 2, [PX_B_PITCH] = 3, [PX_B_DRIVE] = 4, [PX_B_FILTER] = 5, [PX_VALVE_ACTION + 1] = 2, 3, 4, 5}};
static unsigned st_btn_of(unsigned a) { return st_cfg.btn[a <= PX_VALVE_ACTION ? a : a - PX_ACT_NEW(PX_NB0) + PX_VALVE_ACTION + 1u]; }
static void audio_globals(const px_global_t *g) { (void)g; }
static int st_commit(void) { return 0; }
#include "px_level.h"
#include "ui_global.h"
static void st_scene_of(uint32_t k, px_scene_record *scene) { *scene = saved_scenes[k]; }
static uint8_t st_mode_of(uint32_t k) { return saved_ok[k] && saved_mode[k] <= 2u ? saved_mode[k] : 0xFFu; }
static int st_save_scene(uint32_t k, const px_preset_t *p, uint8_t fs, const uint8_t *gs,
                         const px_scene_record *scene, uint8_t mode, const uint8_t *fx)
{
    saved_scenes[k] = *scene;
    st_save_fsg(k, p, fs, gs);
    saved_mode[k] = mode;
    memcpy(saved_fx[k], fx, 4);
    return 0;
}
static void load_preset(uint32_t i) { st_get(i, &PRESET); ui_fs = st_fs_of(i); st_gs_of(i, ui_gs); st_fx_of(i, ui_fx); px_scene_record scene; st_scene_of(i, &scene); ui_scene_load(&scene); ui_fs_mode_load(st_mode_of(i)); }   /* (v75: and its gestures; v100: and its footswitch mode) */

static const char *g_dir = ".";
static void shot(const char *dir, const char *name)
{
    static int n;
    char p[512];
    snprintf(p, sizeof p, "%s/%02d_%s.ppm", dir, ++n, name);
    FILE *f = fopen(p, "wb");
    fprintf(f, "P6\n240 240\n255\n");
    for (int i = 0; i < 240 * 240; i++) {
        uint16_t c = fb[i];
        unsigned char rgb[3] = {(unsigned char)(((c >> 11) & 31) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63), (unsigned char)((c & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    int holes = 0;
    for (int i = 0; i < 240 * 240; i++) holes += fb[i] == POISON;
    printf("%-28s %6lu px sent%s", name, px_sent, holes ? "" : "\n");
    if (holes) printf("   %d pixels never drawn (magenta)\n", holes);
    px_sent = 0;
}
static void poison(void) { for (int i = 0; i < 240 * 240; i++) fb[i] = POISON; }
static void status(void) { ui_status("DSP 42%", 0); }
static void full(void) { poison(); uc.screen = -1; ui_invalidate(); ui_render(); status(); }


/* ---- the design review's quick wins (F1, F2, F3, F4, F13): text that fits, and the state each screen shows ---- */
static int count_col(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t col)
{
    int n = 0;
    for (uint32_t j = y; j < y + h; j++) for (uint32_t i = x; i < x + w; i++) n += fb[j * 240u + i] == col;
    return n;
}
static int as_drawn_whole(void)        /* the screen, drawn change by change, is what one full drawing gives */
{
    static uint16_t was[240 * 240];
    memcpy(was, fb, sizeof was);
    for (int i = 0; i < 240 * 240; i++) fb[i] = POISON;
    uc.full = 1; ui_render();
    return !memcmp(was, fb, sizeof was);
}
static void play_again(void) { poison(); uc.screen = -1; ui_invalidate(); ui_render(); }
static int quick_wins(const char *d)
{
    char c[16];
    /* F1: every load text the main loop can build fits the box it is drawn in (it used to cut "BYP 2C 150%" to "BYP 2C 15") */
    for (uint32_t l = 0; l <= 999u; l++)
        for (int m = 0; m < 8; m++) {
            int safe = m & 1, bypass = (m >> 1) & 1, late = (m >> 2) & 1;
            ui_load_text(c, l, safe, bypass, late);
            if (ft_width(&FT_SM, c) > ST_W) { printf("F1: \"%s\" is %u px, the box %u\n", c, ft_width(&FT_SM, c), ST_W); return 1; }
        }
    ui_load_text(c, 150, 0, 1, 0);
    if (strcmp(c, "PEAK 150%")) { printf("F1: a peak of 150%% reads \"%s\"\n", c); return 1; }
    ui_load_text(c, 88, 0, 0, 1);
    if (strcmp(c, "DSP 88%!")) { printf("F11: a late block reads \"%s\"\n", c); return 1; }
    if (ft_width(&FT_SM, "OVERLOAD: SWITCH OFF") > ST_EX - 12u || ft_width(&FT_SM, "Dynamics \177 10 of 10") > ST_EX - 12u) { printf("F1: the line under an effect's title no longer fits beside the load figure\n"); return 1; }
    for (int b = 0; b < PX_NBLK; b++) {               /* every tile's label and every type's name fit */
        ft_caps = 1; const uint32_t w = ft_width(&FT_MD, px_block_label(b)); ft_caps = 0;
        if (w > 36u) { printf("the tile's label %s is %u px\n", px_block_label(b), w); return 1; }
        for (int q = 0; q < px_ntypes(b); q++) {
            ft_caps = 1; const uint32_t wt = ft_width(&FT_MD, px_type_name(b, q)); ft_caps = 0;
            if (wt > 172u || ft_width(&FT_LB, px_type_name(b, q)) > 216u || ft_width(&FT_SM, px_type_name(b, q)) > 140u) { printf("the type %s does not fit\n", px_type_name(b, q)); return 1; }
        }
    }
    /* F1: an overload turns the page red and says what to do, on PLAY (the field) and on an effect's page (all of it) */
    load_preset(9); cur_preset = 9; ui_blk = PX_B_SYN; ui_home(); play_again(); ui_status("DSP 42%", UI_ST_NORM);
    if (count_col(0, 0, 240, T_Y0, C_ALERT)) { printf("F1: PLAY is red without an overload\n"); return 1; }
    ui_status("PEAK 150%", UI_ST_BYPASS); ui_render(); shot(d, "play_overload_banner");
    if (count_col(0, 0, 240, 240, C_ALERT) < 240 * 100 || !count_col(12, PG_Y0, 216, 100, UI_TXT)) { printf("F1: PLAY overload: the field is not red, or gives no instruction\n"); return 1; }
    ui_push(); ui_render(); shot(d, "edit_overload_banner");
    if (count_col(0, 0, 240, 240, C_ALERT) < 240 * 100 || !count_col(12, PG_SUB_Y, 140, 15, UI_TXT)) { printf("F1: effect page overload: not red, or no instruction\n"); return 1; }
    ui_status("DSP 42%", UI_ST_NORM); ui_render();
    if (count_col(0, 0, 240, 240, C_ALERT) > 121) { printf("F1: the effect's page stays red after the overload ends\n"); return 1; }
    ui_home(); play_again(); ui_status("DSP 42%", UI_ST_NORM);
    if (count_col(0, 0, 240, 240, C_ALERT)) { printf("F1: PLAY stays red after the overload ends\n"); return 1; }
    /* F3: a footswitch on a block page goes back to PLAY (on the block it was on); the band carries the preset number */
    ui_blk = PX_B_SYN; ui_mode = M_EDIT; ui_item = 2;
    ui_preset_step(1);
    if (ui_mode != M_CHAIN || ui_item != 0 || ui_blk != PX_B_SYN || cur_preset != 10) { printf("F3: a footswitch on a block page must return to PLAY\n"); return 1; }
    ui_preset_step(-1);
    if (cur_preset != 9) { printf("F3: the footswitch must still change the preset\n"); return 1; }
    ui_enter_block(PX_B_SYN); poison(); uc.screen = -1; ui_invalidate(); ui_render();
    PRESET.on[PX_B_SYN] = 0; ui_render();
    cur_preset = 11; load_preset(11); PRESET.on[PX_B_SYN] = 0; ui_render(); shot(d, "edit_band_after_midi_change");   /* (a Program Change keeps the page) */
    if (!as_drawn_whole()) { printf("F3: the page must show the new preset's effect after a MIDI change\n"); return 1; }
    ui_home(); cur_preset = 9; load_preset(9);
    /* F4: an unsaved edit says how to save it, in yellow at the bottom */
    play_again(); ui_status("DSP 42%", UI_ST_NORM);
    if (count_col(150, P_FOOT_Y, 80, 15, UI_ACC)) { printf("F4: SAVE is named without an edit\n"); return 1; }
    PRESET.p[PX_B_SYN][1] ^= 7u; ui_render(); shot(d, "play_edited_save_hint");
    if (!count_col(150, P_FOOT_Y, 80, 15, UI_ACC)) { printf("F4: edited, but PLAY does not name SAVE\n"); return 1; }
    load_preset(9); ui_render();
    if (count_col(150, P_FOOT_Y, 80, 15, UI_ACC)) { printf("F4: the SAVE hint stays after the edit is gone\n"); return 1; }
    /* F13: an off tile of the chain is dark with its label in its block's colour, an on one is filled with it, the selected one is outlined, the wire between the others */
    load_preset(9); ui_blk = PRESET.order[0]; play_again();
    for (int i = 0; i < PX_NBLK; i++) {
        const int b = PRESET.order[i];
        const uint32_t x = T_X0 + (uint32_t)(i % 5) * T_W, y = T_Y0 + (uint32_t)(i / 5) * (T_H + T_GAP);
        if (count_col(x + 3u, y + 3u, 40, T_H - 6u, PRESET.on[b] ? BLK_COL[b] : C_OFF) < 700 || !count_col(x + 7u, y + 8u, 36, 23, PRESET.on[b] ? C_INK : BLK_COL[b])
            || (count_col(x, y, T_W, 2, UI_TXT) == 90) != (i == 0) || (count_col(x, y + T_H / 2u, 3, 2, UI_WIRE) == 6) != (i != 0)) { printf("F13: the chain's cell %d\n", i); return 1; }
    }
    /* the names in sentence case, as the editor shows them (docs/edicons.js pretty) */
    {
        static const char *const N[][2] = {{"FUZZ FACE", "Fuzz face"}, {"UNI-VIBE", "Uni-Vibe"}, {"INPUT HIGH-PASS", "Input high-pass"}, {"SQ BRASS", "SQ brass"}, {"OPTO LA-2", "Opto LA-2"}, {"2.5 KHZ", "2.5 kHz"},
            {"-5TH", "-5th"}, {"+m3", "+m3"}, {"G#2", "G#2"}, {"-1 STEP", "-1 step"}, {"WHAMMY +12", "Whammy +12"}, {"5 BAND", "5 band"}, {"HUM", "Hum"}, {"My Lead", "My Lead"}, {"440 MS", "440 ms"}, {"P90", "P90"}};
        char t[41];
        for (unsigned i = 0; i < sizeof N / sizeof N[0]; i++)
            if (strcmp(ft_pretty(N[i][0], t), N[i][1])) { printf("names: %s reads %s\n", N[i][0], ft_pretty(N[i][0], t)); return 1; }
        ft_caps = 1;                                   /* titles and values: capitals, with the units as units */
        const int caps = !strcmp(ft_pretty("2.5 KHZ", t), "2.5 kHz") && !strcmp(ft_pretty("FUZZ FACE", t), "FUZZ FACE") && !strcmp(ft_pretty("-1.5 DB", t), "-1.5 dB") && !strcmp(ft_pretty("440 MS", t), "440 ms");
        ft_caps = 0;
        if (!caps) { printf("names: a title's capitals\n"); return 1; }
    }
    return 0;
}

/* ---- the full overhaul (v42): the design review's F4 to F17, through ui.h's own controls (ui_buttons, ui_turn, ui_action) ---- */
static uint32_t T = 100000u;                            /* the simulated clock (ms); ui_buttons runs every 5 ms as the main loop */
static void hold(uint32_t mask, uint32_t ms) { for (uint32_t t = 0; t < ms; t += 5u) { ui_buttons(T, mask); T += 5u; } }
static void tap(int b) { hold(1u << b, 40); hold(0, 5); }
#define CHECK(c, m) do { if (!(c)) { printf("%s\n", m); return 1; } } while (0)
/* the diagnostics as pictures (v42): each figure beside its graphic, colours by state, two pages turned by the knob */
static int px_at(uint32_t x, uint32_t y, uint16_t c) { return fb[y * 240u + x] == c; }
static int diagnostics(const char *d)
{
    char b[48];
    ui_dg.load = 61; ui_dg.peak = 70; ui_dg.cores = 2; ui_dg.split = 1; ui_dg.guard = 93; ui_dg.cl[0] = 52; ui_dg.cl[1] = 56;
    ui_dg.late = 0; ui_dg.bypass = 0;
    diag_draw(); shot(d, "diagnostics");
    CHECK(dg_page == 0 && count_col(12, 60, 220, 6, UI_OK) && !count_col(12, 60, 220, 6, UI_ACC), "diag: a load of 61 % is a green bar");
    CHECK(px_at(12 + dg_w(93, 100, 220) - 1, 58, UI_TXT) && px_at(12 + dg_w(93, 100, 220) - 1, 67, UI_TXT), "diag: the guard's tick at 93 %");
    CHECK(count_col(88, 93, 144, 6, UI_OK) && count_col(88, 109, 144, 6, UI_OK), "diag: a bar for each core");
    {
        uint8_t top[DG_BLK];
        int n = dg_top(top, DG_BLK);
        CHECK(n == 4 && top[0] == PX_B_SYN && top[1] == PX_B_FILTER && top[2] == PX_B_DRIVE && top[3] == PX_B_EQ, "diag: CPU per block, costliest first");
        CHECK(count_col(52, 165, 148, 5, UI_ACC) && !count_col(52, 180, 148, 5, UI_ACC), "diag: the heaviest block highlighted, the others not");
    }
    CHECK(count_col(8, 122, 70, 18, UI_OK) && !count_col(8, 122, 70, 18, UI_BAD), "diag: no late block: a green chip");
    ui_dg.load = 86; diag_draw();
    CHECK(count_col(12, 60, 220, 6, UI_ACC) && !count_col(12, 60, 220, 6, UI_OK), "diag: above 80 % the load turns amber");
    ui_dg.late = 1; bat_raw[2] = 3; diag_draw(); shot(d, "diagnostics_late");
    CHECK(count_col(12, 60, 220, 6, UI_BAD) && count_col(8, 122, 70, 18, UI_BAD), "diag: a late block: the load and its chip in red");
    ui_dg.late = 0; bat_raw[2] = 0; ui_dg.load = 61; ui_dg.split = 0; diag_draw();
    CHECK(!count_col(88, 93, 144, 6, UI_OK), "diag: no layer split: no core bars (CPU0 --)");
    ui_dg.split = 1;
    /* every figure fits its box at its widest */
    dg_pct(b, "DSP ", 999); CHECK(ft_width(&FT_MD, b) <= 120u, "diag: DSP 999% fits");
    dg_pct(b, "PEAK ", 999); CHECK(ft_width(&FT_SM, b) <= 104u, "diag: PEAK 999% fits");
    CHECK(ft_width(&FT_SM, "CPU1 100%") <= 74u && ft_width(&FT_SM, "LATE 9999") <= 64u && ft_width(&FT_SM, "CLIP 9999") <= 70u
          && ft_width(&FT_SM, "BYPASS OFF") <= 76u && ft_width(&FT_SM, "PK 999%") <= 64u && ft_width(&FT_SM, "CORES BOTH") <= 76u
          && ft_width(&FT_SM, "GUARD 93%") <= 80u, "diag: the chips and core figures fit");
    CHECK(ft_width(&FT_SM, "SOFT CLIP: 99999 BLOCKS") <= 200u && ft_width(&FT_SM, "RAW  C9 4095  CH 1") <= DG_W
          && ft_width(&FT_SM, "R -199 DB") <= 70u && ft_width(&FT_SM, "CUT 9999") <= 84u, "diag: page 2's figures fit");
    /* the knob turns the page; both pages are drawn whole */
    poison(); ui_turn(1, 0); CHECK(dg_page == 1, "diag: the knob turns to page 2");
    diag_draw(); shot(d, "diagnostics_2");
    CHECK(count_col(82, 58, 150, 8, UI_OK) && count_col(82, 58, 150, 8, ft_mix(UI_BAD, UI_BG, 5)), "diag: an input meter, green, with its clip zone");
    CHECK(!px_at(DG_X, 112, UI_BAD), "diag: no recent soft clip: the marker is dark");
    bat_raw[3]++; diag_draw(); CHECK(px_at(DG_X + 2, 114, UI_BAD), "diag: a new soft clip lights the marker");
    for (int i = 0; i < 25; i++) diag_draw();
    CHECK(!px_at(DG_X + 2, 114, UI_BAD), "diag: the marker goes dark again");
    CHECK(count_col(DG_X + 3, 159, 40, 16, UI_OK), "diag: the battery's cell is filled");
    poison(); ui_turn(-1, 0); diag_draw(); shot(d, "diagnostics_1_again");
    CHECK(dg_page == 0, "diag: and back to page 1");
    return 0;
}
static void turns(int n) { for (int i = 0; i < (n < 0 ? -n : n); i++) ui_turn(n < 0 ? -1 : 1, 0); }
static int footswitch_page(const char *d)     /* LEFT and RIGHT on the FOOTSWITCHES page; ends there, on LEFT DOUBLE */
{
    const px_preset_t was = PRESET;
    CHECK(uf.row == 0 && !uf.sub, "Footswitches opens on LEFT");
    tap(UB_PUSH); CHECK(uf.sub == 1 && ui_mode == M_FOOTSWITCH, "PUSH on LEFT opens the footswitch's page");
    ui_render(); shot(d, "footswitch_nothing");
    tap(UB_PUSH); turns(7); CHECK(ui_fs_get(0) == PX_B_DRIVE && !fx_has(0), "CONTROL: DRIVE, on / off: the code earlier versions know");
    tap(UB_PUSH); turns(1); tap(UB_PUSH); turns(1);
    CHECK(fx_has(0) && fx_ctl(0) == PX_B_DRIVE * PX_NPAR && !fx_mom(0) && (ui_fs & 15u) == 15u, "SETTING: DRIVE's first setting, latching; ui_fs reads nothing");
    CHECK(ui_fx[1] == (PRESET.p[PX_B_DRIVE][0] <= 50u ? 100u : 0u), "CHANGE TO starts at the far end from the preset's value");
    tap(UB_PUSH); turns(1); tap(UB_PUSH); ui_fx[1] = 50; turns(5); CHECK(ui_fx[1] == 55, "CHANGE TO: the knob sets the value");
    ui_render(); shot(d, "footswitch_setting");
    tap(UB_HOME); CHECK(ui_fx[1] != 55 && uf.sub == 1 && !uf.editing, "HOME puts the value back and stays on the page");
    turns(1); tap(UB_PUSH); turns(1); tap(UB_PUSH); CHECK(fx_mom(0), "ACTION: MOMENTARY");
    ui_render(); CHECK(as_drawn_whole(), "the footswitch's page, drawn change by change"); shot(d, "footswitch_momentary");
    turns(1); tap(UB_PUSH); turns(4); tap(UB_PUSH);
    { int m; unsigned v; const unsigned c = ui_sw_view(0, &m, &v); CHECK(c == FX_VDRIVE + 0u || uf_group(c) != PX_B_DRIVE, "CONTROL again: another block"); }
    tap(UB_HOME); CHECK(!uf.sub && ui_mode == M_FOOTSWITCH, "HOME: back to the list");
    ui_render(); shot(d, "footswitches_assigned");
    CHECK(!memcmp(&was, &PRESET, sizeof was), "assigning a footswitch changes nothing in the sound");
    CHECK(ui_dirty(), "an assignment is part of the preset: EDITED");
    {   /* a Program Change or the editor loads another preset in the middle of an edit: HOME must not give it the old one's assignment */
        const uint32_t slot = cur_preset; const px_preset_t mine = PRESET; const uint8_t fs = ui_fs, sm = ui_stomp; uint8_t fx[4]; memcpy(fx, ui_fx, 4);
        tap(UB_PUSH); tap(UB_PUSH); turns(1);
        load_preset(slot + 1u); const uint8_t fs2 = ui_fs; uint8_t fx2[4]; memcpy(fx2, ui_fx, 4);
        CHECK(uf.editing && memcmp(fx2, uf.fx, 4), "another preset loaded while a footswitch is being edited: it has its own assignment");
        tap(UB_HOME); CHECK(!uf.editing && ui_fs == fs2 && !memcmp(ui_fx, fx2, 4), "HOME then leaves the new preset's assignment alone");
        tap(UB_HOME); load_preset(slot); PRESET = mine; ui_fs = fs; memcpy(ui_fx, fx, 4); ui_stomp = sm;
    }
    ui_fs_put(0, UI_FS_NONE); turns(2);
    return 0;
}
static void both(int a, int b) { hold(1u << a, 60); hold(1u << a | 1u << b, 60); hold(0, 5); }
static int face_buttons(const char *d)        /* FX MOD AMP CAB DLY REV: a press selects, a hold edits; HOME with another: the shortcuts */
{
    uint8_t was[UI_NBTN]; memcpy(was, st_cfg.btn, sizeof was);
    load_preset(9); cur_preset = 9; ui_home(); ui_blk = PX_B_GATE;
    const px_preset_t p = PRESET;
    /* the defaults: each restored block shares the button of its own name with the block that was there */
    { static const uint8_t TWO[4][3] = {{UB_AMP, PX_B_SYN, PX_B_AMP}, {UB_CAB, PX_B_PITCH, PX_B_CAB}, {UB_DLY, PX_B_DRIVE, PX_B_DELAY}, {UB_REV, PX_B_FILTER, PX_B_REVERB}};
      for (int i = 0; i < 4; i++) {
          uint32_t seen = 0; ui_blk = PX_B_GATE;
          for (int k = 0; k < 2; k++) { tap(TWO[i][0]); seen |= 1u << ui_blk; }
          CHECK(seen == (1u << TWO[i][1] | 1u << TWO[i][2]) && !memcmp(&p, &PRESET, sizeof p), "AMP CAB DLY REV: each steps through its two blocks and switches nothing");
      }
      ui_blk = PX_B_GATE; }
    for (int i = PX_VALVE_ACTION + 1; i < (int)UI_NBTN; i++) st_cfg.btn[i] = 6;   /* from here: one block on each, as the checks below were written */
    tap(UB_DLY); CHECK(ui_mode == M_CHAIN && ui_blk == PX_B_DRIVE, "a press selects the button's block on PLAY");
    tap(UB_DLY); CHECK(ui_mode == M_CHAIN && ui_blk == PX_B_DRIVE && !memcmp(&p, &PRESET, sizeof p), "again, with one block: nothing, and nothing switched");
    hold(1u << UB_DLY, 450); CHECK(ui_mode == M_CHAIN, "held 0.45 s: not yet");
    hold(1u << UB_DLY, 100); CHECK(ui_mode == M_BLOCK && ui_blk == PX_B_DRIVE, "held 0.5 s: its page");
    hold(0, 5); CHECK(ui_mode == M_BLOCK, "the release does nothing more");
    ui_turn(1, 0); { const uint32_t it = ui_item; tap(UB_DLY); CHECK(ui_mode == M_BLOCK && ui_item == it, "its only block, already open: the page stays as it is"); }
    tap(UB_REV); CHECK(ui_mode == M_BLOCK && ui_blk == PX_B_FILTER, "on a page, another button: that block's page");
    tap(UB_HOME); CHECK(ui_mode == M_CHAIN, "HOME: PLAY");
    tap(UB_HOME); CHECK(ui_mode == M_LIST, "HOME on PLAY: the patch list"); tap(UB_HOME);
    /* several blocks on one button, one on none, one button empty */
    st_cfg.btn[PX_B_FILTER] = 4; st_cfg.btn[PX_VALVE_ACTION] = 4; st_cfg.btn[PX_B_GATE] = 6;
    ui_blk = PX_B_MOD;
    const int fd = ui_pos_of(PX_B_FILTER) < ui_pos_of(PX_B_DRIVE); const uint32_t b1 = fd ? PX_B_FILTER : PX_B_DRIVE, b2 = fd ? PX_B_DRIVE : PX_B_FILTER;
    tap(UB_DLY); CHECK(ui_blk == b1, "three on DLY: the first along the chain");
    tap(UB_DLY); CHECK(ui_blk == b2 && !ui_vsel_on(), "then the second");
    tap(UB_DLY); CHECK(ui_vsel_on() && ui_mode == M_CHAIN, "then Valve"); ui_render(); CHECK(as_drawn_whole(), "Valve selected: no tile outlined, drawn change by change"); shot(d, "play_valve");
    hold(1u << UB_DLY, 550); hold(0, 5); CHECK(ui_mode == M_VALVE, "held: Valve's page");
    tap(UB_DLY); CHECK(ui_mode == M_BLOCK && ui_blk == b1, "a press there: the page of the next, round again");
    tap(UB_HOME); tap(UB_DLY); tap(UB_DLY); CHECK(ui_vsel_on(), "Valve again"); ui_turn(1, 0); CHECK(!ui_vsel_on(), "the knob goes on along the tiles");
    { const uint32_t b = ui_blk; tap(UB_REV); hold(1u << UB_REV, 600); hold(0, 5); CHECK(ui_mode == M_CHAIN && ui_blk == b, "a button with no block does nothing"); }
    for (int i = 0; i < 8; i++) { tap(UB_FX); CHECK(ui_blk != PX_B_GATE, "a block on no button is never reached by one"); }
    { const uint8_t st = ui_stomp, fs = ui_fs; ui_stomp = 1;
      hold(1u << UB_FSDN, 60);
      ui_fs_put(0, UI_FS_NONE);
      uint32_t seen = 0;
      for (int i = 0; i < 3; i++) { hold(1u << UB_FSDN | 1u << UB_DLY, 60); seen |= 1u << ui_fs_get(0); hold(1u << UB_FSDN, 60); }
      CHECK(seen == (1u << PX_B_DRIVE | 1u << PX_B_FILTER | 1u << PX_VALVE_ACTION) && ui_mode == M_CHAIN, "a footswitch held: DLY steps through its three blocks for it");
      hold(0, 400); ui_stomp = st; ui_fs = fs; ui_byp = 0; }
    memcpy(st_cfg.btn, was, sizeof was); PRESET = p;
    /* the shortcuts, in either order; neither button does its own thing */
    ui_home();
    both(UB_HOME, UB_PUSH); CHECK(ui_byp && ui_mode == M_CHAIN, "HOME + PUSH: BYPASS");
    both(UB_PUSH, UB_HOME); CHECK(!ui_byp && ui_mode == M_CHAIN, "PUSH + HOME: and back");
    const uint8_t m = ui_fs_mode();
    both(UB_CAB, UB_HOME); CHECK(ui_fs_mode() != m && ui_mode == M_CHAIN, "HOME + CAB: the footswitch mode");
    for (int i = 0; i < 3 && ui_fs_mode() != m; i++) both(UB_HOME, UB_CAB);
    CHECK(ui_fs_mode() == m, "and round to the first");
    hold(1u << UB_HOME, 60); hold(1u << UB_HOME | 1u << UB_PUSH, 900); CHECK(ui_byp && ui_mode == M_CHAIN, "kept down: no tuner, no SAVE"); hold(0, 5); both(UB_HOME, UB_PUSH);
    hold(1u << UB_CAB, 850); hold(0, 5); CHECK(ui_mode == M_BLOCK && ui_fs_mode() == m, "hold CAB: its block's page, not the mode"); tap(UB_HOME);
    hold(1u << UB_FX, 850); hold(0, 5); CHECK(ui_mode == M_BLOCK || ui_mode == M_VALVE, "hold FX: a page of its blocks, not MIDI"); tap(UB_HOME);
    PRESET = p; ui_vsel = 0; ui_byp = 0; full();
    return 0;
}
static int overhaul(const char *d)
{
    char c[16];
    load_preset(9); cur_preset = 9; ui_blk = PX_B_SYN; ui_mode = M_CHAIN; ui_item = 0; full();
    /* F6: a click of PUSH on PLAY opens the block at its release, no wait; a 2nd one within 350 ms makes it MOVE */
    hold(1u << UB_PUSH, 60); CHECK(ui_mode == M_CHAIN, "F6: PUSH acts at its release");
    hold(0, 5); CHECK(ui_mode == M_BLOCK && ui_blk == PX_B_SYN, "F6: one click opens the block at once");
    hold(1u << UB_PUSH, 60); hold(0, 5); CHECK(ui_mode == M_MOVE && ui_blk == PX_B_SYN, "F6: a 2nd click within 350 ms: MOVE");
    tap(UB_HOME); CHECK(ui_mode == M_CHAIN, "MOVE: HOME puts the block back");
    tap(UB_PUSH); hold(0, 400); tap(UB_PUSH); CHECK(ui_mode == M_EDIT, "F6: a 2nd click after 350 ms edits the model, as on any block page");
    tap(UB_HOME);
    tap(UB_PUSH); ui_turn(1, 0); ui_turn(-1, 0); tap(UB_PUSH); CHECK(ui_mode == M_EDIT, "F6: the knob between the clicks: no MOVE");
    tap(UB_HOME);
    hold(1u << UB_PUSH, 850); CHECK(ui_mode == M_SAVE, "hold PUSH: SAVE");
    hold(0, 5); CHECK(ui_mode == M_SAVE, "the release of that hold stays on SAVE");
    tap(UB_HOME); CHECK(ui_mode == M_CHAIN, "HOME leaves SAVE");
    hold(1u << UB_HOME, 60); hold(1u << UB_HOME | 1u << UB_FX, 60); hold(0, 5); CHECK(ui_mode == M_MIDI, "HOME + FX: MIDI");
    tap(UB_HOME); CHECK(ui_mode == M_CHAIN, "HOME leaves MIDI");
    /* F5: both footswitches: the first acts at once, the other within 150 ms takes that step back and opens the tuner */
    hold(1u << UB_FSUP, 60); CHECK(cur_preset == 10, "F5: the first footswitch acts at its press");
    poison();
    hold(1u << UB_FSUP | 1u << UB_FSDN, 60);
    CHECK(ui_mode == M_TUNER && cur_preset == 9 && a_tmute, "F5: both footswitches: the step back, the tuner, muted");
    tuner_draw(108.0f); shot(d, "tuner_flat");
    CHECK(count_col(10, 102, 46, 23, C_INK) && !count_col(184, 102, 46, 23, C_INK), "F12: flat: an arrow on the left, toward in tune");
    tuner_draw(112.5f); CHECK(!count_col(10, 102, 46, 23, C_INK) && count_col(184, 102, 46, 23, C_INK), "F12: sharp: the arrow on the right");
    tuner_draw(110.0f); CHECK(!count_col(10, 102, 46, 23, C_INK) && !count_col(184, 102, 46, 23, C_INK), "F12: in tune: no arrow");
    CHECK(count_col(0, 0, 240, 240, UI_OK) > 240 * 120, "F12: in tune: the whole screen is green");
    hold(0, 300);
    hold(1u << UB_FSDN, 40); hold(1u << UB_FSDN | 1u << UB_FSUP, 40); hold(0, 300);
    CHECK(ui_mode == M_CHAIN && cur_preset == 9 && !a_tmute, "F5: both footswitches leave the tuner, the preset as it was");
    tap(UB_FSUP); hold(0, 200); tap(UB_FSDN); hold(0, 200);
    CHECK(ui_mode == M_CHAIN && cur_preset == 9, "F5: footswitches 200 ms apart are two presses");
    tap(UB_FSUP); tap(UB_FSDN); hold(0, 200);
    CHECK(ui_mode == M_CHAIN && cur_preset == 9, "F5: one footswitch released before the other goes down: two presses");
    /* F12: hold HOME for the tuner, then release and hold again for global settings. */
    hold(1u << UB_HOME, 750); CHECK(ui_mode == M_TUNER, "hold HOME 0.7 s: the tuner");
    hold(1u << UB_HOME, 700); CHECK(ui_mode == M_TUNER, "F12: one continuous hold stays on the tuner");
    hold(0, 5); hold(1u << UB_HOME, 750); hold(0, 5);
    CHECK(ui_mode == M_GLOBAL && !a_tmute, "F12: a second hold opens Global and restores audio");
    poison();
    ui_render(); shot(d, "global");
    tap(UB_PUSH); poison(); ui_render(); shot(d, "global_output_eq");
    tap(UB_PUSH); ui_turn(1, 0); CHECK(st_cfg.g.eq[0] == 25, "Global: adjust the selected output EQ band in half-dB steps");
    tap(UB_HOME); CHECK(gl_eq_page && !gl_edit && st_cfg.g.eq[0] == 24, "Global: HOME while editing puts the value back and stays");
    tap(UB_PUSH); ui_turn(1, 0); tap(UB_PUSH); CHECK(st_cfg.g.eq[0] == 25 && !gl_edit, "Global: PUSH keeps it");
    tap(UB_HOME); CHECK(ui_mode == M_GLOBAL && !gl_eq_page, "Global: HOME returns from EQ to the list");
    { const uint8_t r = gl_row; gl_row = 0; ui_turn(-1, 0); CHECK(gl_row == GL_ROWS - 1, "Global: the rows go round"); gl_row = r; }
    {   /* the level training: TRAINED chosen with no baseline starts it; cancelled, the control is off; done, it is on, and RETRAIN is there */
        static px_engine te; px_preset_t tp; px_train_t t;
        px_preset_base(&tp); memset(tp.on, 0, sizeof tp.on); px_engine_init(&te, 44100.0f); px_engine_set(&te, &tp);
#define TR_PLAY(amp, sec) do { for (unsigned at = 0; at < (unsigned)(44100 * (sec)); ) { float x[64], y[64]; \
            for (int k = 0; k < 64; k++, at++) { const float s = (float)(at % 22050u) / 44100.0f; x[k] = (amp) * expf(-3.0f * s) * sinf(1231.5f * s); } \
            px_engine_process(&te, x, y, 64); } } while (0)
        gl_row = 0; for (int i = 0; i < GL_LEVELLER; i++) ui_turn(1, 0);
        tap(UB_PUSH); ui_turn(1, 0); CHECK(global_value(GL_LEVELLER) == (GL_TRN | 1u), "LEVELLER: the first setting is 0 dB");
        ui_render(); shot(d, "global_leveller_trained");
        tap(UB_PUSH); CHECK(gl_tr_page, "TRAINED with no baseline: confirming it opens the training");
        TR_PLAY(0.6f, 2); poison(); ui_render(); shot(d, "train_loud");
        tap(UB_HOME); CHECK(ui_mode == M_GLOBAL && !gl_tr_page && !st_cfg.g.lvl && !st_cfg.g.trn, "the training cancelled: the leveller is off, the list again");
        TR_PLAY(0.6f, 1); px_train_get(&t); CHECK(t.state == PX_TRAIN_OFF, "and the engine stops listening");
        tap(UB_PUSH); ui_turn(1, 0); ui_turn(1, 0); tap(UB_HOME); CHECK(!gl_tr_page && !st_cfg.g.lvl && !st_cfg.g.trn, "HOME instead of PUSH: no training, still off");
        tap(UB_PUSH); ui_turn(1, 0); ui_turn(1, 0); tap(UB_PUSH); CHECK(gl_tr_page, "PUSH: the training");
        TR_PLAY(0.6f, 5); ui_render(); TR_PLAY(0.2f, 6); poison(); gl_redraw = 1; ui_render(); shot(d, "train_normal");
        TR_PLAY(0.2f, 5); ui_render(); shot(d, "train_done");
        CHECK(!gl_tr_page || (st_cfg.g.lvl == 4 && st_cfg.g.trn == PX_TRN_LVL && px_trained(&st_cfg.g)), "done: the leveller is on at +3 dB, trained");
        tap(UB_PUSH); CHECK(!gl_tr_page && st_cfg.g.lvl == 4, "PUSH: back to the list");
        ui_turn(-1, 0); tap(UB_PUSH); ui_turn(1, 0); tap(UB_PUSH); CHECK(!gl_tr_page && st_cfg.g.lim == 1 && (st_cfg.g.trn & PX_TRN_LIM), "LIMITER TRAINED with a baseline: on at once");
        tap(UB_PUSH); ui_turn(1, 0); CHECK(st_cfg.g.lim == 1 && !(st_cfg.g.trn & PX_TRN_LIM), "one further: the fixed -0.5 dB"); ui_turn(1, 0); CHECK(st_cfg.g.lim == 2, "then -1 dB"); ui_turn(-1, 0); ui_turn(-1, 0); CHECK(global_value(GL_LIMITER) == GL_TRN, "and back"); tap(UB_PUSH);
        ui_turn(1, 0); tap(UB_PUSH); for (int i = 0; i < 20; i++) ui_turn(1, 0); CHECK(st_cfg.g.lvl == 13 && (st_cfg.g.trn & PX_TRN_LVL), "LEVELLER: the last is +12 dB"); ui_render(); shot(d, "global_leveller_12"); tap(UB_PUSH);
        ui_turn(1, 0); tap(UB_PUSH); CHECK(gl_tr_page, "LEVEL TRAINING: RETRAIN");
        const uint8_t np = st_cfg.g.np; TR_PLAY(0.3f, 5); TR_PLAY(0.3f, 12); ui_render(); shot(d, "train_alike"); px_train_get(&t);
        CHECK(t.state == PX_TRAIN_ALIKE && st_cfg.g.np == np, "loud no louder than normal: it says so, the old baseline stays");
        tap(UB_PUSH); px_train_get(&t); CHECK(t.state == PX_TRAIN_LOUD, "PUSH: again"); tap(UB_HOME);
        CHECK(!gl_tr_page && st_cfg.g.np == np && st_cfg.g.lvl == 13, "a retraining cancelled changes nothing");
        ui_turn(1, 0); CHECK(gl_row == GL_NOISE && !st_cfg.g.nf, "SYNTH NOISE: after LEVEL TRAINING, not learned"); ui_render(); shot(d, "global_noise");
        tap(UB_PUSH); CHECK(gl_tr_page, "PUSH: it listens"); TR_PLAY(0.3f, 1); ui_render(); shot(d, "noise_quiet"); TR_PLAY(0.3f, 3); ui_render(); shot(d, "noise_refused");
        px_train_get(&t); CHECK(t.state == PX_TRAIN_NOISY && !st_cfg.g.nf, "SYNTH NOISE: playing is refused");
        tap(UB_PUSH); TR_PLAY(0.0f, 4); ui_render(); shot(d, "noise_learned"); CHECK(st_cfg.g.nf && st_cfg.g.np == np, "SYNTH NOISE: learned, the training kept");
        tap(UB_PUSH); CHECK(!gl_tr_page && st_cfg.g.nf, "PUSH: back to the list"); tap(UB_PUSH); CHECK(!gl_tr_page && !st_cfg.g.nf, "PUSH on a learned value: off");
    }
    gl_row = 0; for (int i = 0; i < GL_DIAG; i++) ui_turn(1, 0);
    tap(UB_PUSH);
    CHECK(ui_mode == M_DIAG && !a_tmute, "F12: diagnostics opens from the Global list");
    if (diagnostics(d)) return 1;
    ui_shed = 1u << PX_B_SYN;
    diag_draw(); shot(d, "diagnostics_restore_blocks");
    tap(UB_PUSH);
    CHECK(ui_mode == M_DIAG && restore_count == 1 && !ui_shed, "Diagnostics: PUSH restores the shed blocks and keeps the page open");
    tap(UB_FX); CHECK(ui_mode == M_CHAIN, "any control leaves the diagnostics");
    ui_shed = 1u << PX_B_SYN;
    ui_render(); shot(d, "play_restore_blocks");
    hold(1u << UB_FX, 60);
    hold((1u << UB_FX) | (1u << UB_PUSH), 60);
    hold(0, 5);
    CHECK(restore_count == 2 && ui_mode == M_CHAIN, "PLAY: FX+PUSH restores without either button opening a page");
    full();
    /* F11: the load figure in plain words, amber when high, red when a block ran late */
    CHECK(ui_load_kind(85, 0, 0, 0) == UI_ST_HIGH && ui_load_kind(80, 0, 0, 0) == UI_ST_NORM && ui_load_kind(85, 1, 0, 0) == UI_ST_NORM
          && ui_load_kind(85, 0, 0, 1) == UI_ST_LATE && ui_load_kind(85, 0, 1, 1) == UI_ST_BYPASS,
          "F11: the load's kind");
    ui_load_text(c, 42, 0, 0, 0); CHECK(!strcmp(c, "DSP 42%"), "F11: the load reads DSP 42%");
    ui_status("DSP 85%", UI_ST_HIGH); ui_render(); shot(d, "play_dsp_high");
    CHECK(count_col(ST_PX, P_TOP, ST_W, 15, UI_ACC) && !count_col(ST_PX, P_TOP, ST_W, 15, C_ALERT), "F11: a high load in amber on dark");
    ui_status("DSP 91%!", UI_ST_LATE); ui_render(); CHECK(count_col(ST_PX, P_TOP, ST_W, 15, C_ALERT), "F11: a late block on red");
    ui_status("DSP 42%", UI_ST_NORM); ui_render();
    /* F8: HOME on PLAY: the preset list; the knob browses without loading, PUSH loads, HOME goes back */
    poison(); tap(UB_HOME); CHECK(ui_mode == M_LIST, "F8: HOME on PLAY: the preset list"); ui_render(); shot(d, "preset_list");
    for (int i = 0; i < 3; i++) ui_turn(1, 0);
    ui_render(); shot(d, "preset_list_browsed");
    CHECK(cur_preset == 9 && ls_at == 12, "F8: the knob browses without loading");
    tap(UB_PUSH); CHECK(cur_preset == 12 && ui_mode == M_CHAIN, "F8: PUSH loads the preset shown and returns to PLAY");
    tap(UB_HOME); ui_turn(-1, 0); tap(UB_HOME); CHECK(ui_mode == M_CHAIN && cur_preset == 12, "F8: HOME leaves the list without loading");
    tap(UB_HOME); tap(UB_FSUP); CHECK(ui_mode == M_CHAIN && cur_preset == 13, "F8: a footswitch on the list steps and shows PLAY");
    { const int was = PRESET.on[PX_B_SYN]; ui_blk = PX_B_AMP; tap(UB_HOME); tap(UB_AMP); CHECK(ui_mode == M_CHAIN && ui_blk == PX_B_SYN && PRESET.on[PX_B_SYN] == was, "F8: the AMP button on the list: PLAY, with SYNTH selected"); }
    { ui_blk = PX_B_CAB; tap(UB_HOME); tap(UB_CAB); CHECK(ui_mode == M_CHAIN && ui_blk == PX_B_PITCH, "F8: the CAB button selects PITCH"); }
    ui_home(); full();
    /* F4: one unsaved edit survives a preset change and comes back with its slot */
    load_preset(9); cur_preset = 9; full();
    PRESET.p[PX_B_SYN][1] ^= 7u;
    uint8_t ed = PRESET.p[PX_B_SYN][1];
    ui_preset_step(1); CHECK(cur_preset == 10 && !ui_dirty(), "F4: the next preset plays as saved");
    ui_preset_step(-1); ui_render(); shot(d, "play_edit_kept");
    CHECK(ui_dirty() && PRESET.p[PX_B_SYN][1] == ed, "F4: back on the edited preset: the edit is back, EDITED");
    ui_preset_step(1); ui_preset_step(1); ui_preset_step(-1); ui_preset_step(-1);
    CHECK(ui_dirty() && PRESET.p[PX_B_SYN][1] == ed, "F4: the edit waits while other presets play");
    ui_preset_step(1); PRESET.p[PX_B_SYN][2] ^= 3u; ui_preset_step(-1);
    CHECK(!ui_dirty(), "F4: an edit elsewhere takes the place of the first");
    ui_preset_step(1); CHECK(ui_dirty(), "F4: that edit is kept in turn");
    load_preset(10); PRESET.p[PX_B_SYN][1] ^= 5u; { px_preset_t q = PRESET; ui_preset_step(1); st_save(10, &q); st_gen++; } ui_preset_step(-1);
    CHECK(!ui_dirty() && st_saved(10), "F4: a slot saved over meanwhile: the kept edit is dropped");
    st_reset(10); st_gen++; load_preset(9); cur_preset = 9;
    /* F9: the block page's selection goes in the order drawn: ON at the top, MODEL, the settings */
    ui_blk = PX_B_SYN; ui_mode = M_BLOCK; ui_item = 0;
    ui_turn(-1, 0); CHECK(ui_item == 1u, "F9: back from MODEL: ON");
    ui_turn(1, 0); CHECK(ui_item == 0u, "F9: on from ON: MODEL");
    ui_turn(1, 0); CHECK(ui_item == 2u, "F9: on from MODEL: the first setting");
    ui_item = 1; ui_turn(-1, 0); CHECK((int)ui_item == ui_nitems() - 1, "F9: back from ON: the last setting");
    ui_turn(1, 0); CHECK(ui_item == 1u, "F9: on from the last setting: ON");
    if (face_buttons(d)) return 1;
    /* F10: FX steps through its blocks in the preset's chain order, as the tiles read */
    load_preset(9); cur_preset = 9; ui_home(); ui_blk = PX_B_MOD;   /* (from a block outside the FX group) */
    for (int i = 0, last = -1; i < 5; i++) {
        tap(UB_FX);
        int pos = ui_pos_of(ui_blk);
        CHECK(ui_mode == M_CHAIN && !ui_vsel_on() && !st_btn_of(ui_blk) && pos > last, "F10: FX goes on along the chain, on PLAY");
        last = pos;
    }
    tap(UB_FX); CHECK(ui_mode == M_CHAIN && ui_vsel_on(), "F10: Valve follows the utility blocks");
    poison(); ui_invalidate(); ui_render(); shot(d, "play_valve_selected");
    tap(UB_PUSH); CHECK(ui_mode == M_VALVE, "F10: PUSH opens the Valve page");
    poison(); ui_invalidate(); ui_render(); shot(d, "valve_input_off");
    tap(UB_PUSH); CHECK(PRESET.valve_on, "Valve: PUSH on its first row switches it, as on an effect's page");
    ui_turn(1, 0); CHECK(ui_item == 1u && PRESET.valve_drive == PX_VALVE_DEFAULT, "Valve: the knob moves to a row and changes nothing");
    tap(UB_PUSH); ui_turn(8, 0); tap(UB_HOME); CHECK(ui_mode == M_VALVE && PRESET.valve_drive == PX_VALVE_DEFAULT, "Valve: HOME puts an edit back");
    tap(UB_PUSH); ui_turn(8, 0); ui_render(); shot(d, "valve_input_on"); tap(UB_PUSH);
    CHECK(PRESET.valve_on && PRESET.valve_drive == PX_VALVE_DEFAULT + 8, "F10: Drive edited, kept by PUSH");
    ui_turn(1, 0); tap(UB_PUSH); ui_turn(3, 0); ui_render(); shot(d, "valve_input_level");
    CHECK(PRESET.valve_level == PX_VALVE_LEVEL_UNITY + 3u && PRESET.valve_drive == PX_VALVE_DEFAULT + 8,
          "F10: PARA changes Level independently of Drive");
    tap(UB_PUSH); ui_turn(1, 0); CHECK(ui_item == 0u, "Valve: the rows go round"); tap(UB_PUSH); CHECK(!PRESET.valve_on, "Valve: and off again");
    tap(UB_HOME); tap(UB_HOME); tap(UB_FX); CHECK(ui_mode == M_PATCH, "F10: HOME, then FX: Patch Settings");
    poison(); ui_invalidate(); ui_render(); shot(d, "patch_settings");
    uint8_t gateControls[PX_NPAR]; memcpy(gateControls, PRESET.p[PX_B_GATE], PX_NPAR);
    { const uint8_t v = PRESET.patch_volume; tap(UB_PUSH); ui_turn(4, 0); ui_render(); CHECK(PRESET.patch_volume == v + 4, "Patch: PUSH, then the knob changes the volume"); tap(UB_PUSH); }
    CHECK(!memcmp(gateControls, PRESET.p[PX_B_GATE], PX_NPAR), "patch volume does not alter gate controls");
    ui_turn(1, 0); ui_turn(1, 0); tap(UB_PUSH); CHECK(ui_mode == M_FOOTSWITCH, "PUSH on its row opens Footswitches");
    ui_render(); shot(d, "footswitches");
    {   /* PATHS: the patch page's fourth row */
        tap(UB_HOME); CHECK(ui_mode == M_PATCH, "HOME from Footswitches: the patch page");
        ui_turn(1, 0); tap(UB_PUSH); CHECK(ui_mode == M_PATHS, "PUSH on the PATHS row opens Paths");
        PRESET.rt_split = 0; ui_render(); shot(d, "paths_off");
        tap(UB_PUSH); CHECK(PRESET.rt_split > 0 && PRESET.rt_merge == PX_NBLK && px_routing_ok(&PRESET, PRESET.order), "PUSH on ROUTING switches parallel on: split after the gate, merge at the end");
        const uint8_t sp0 = PRESET.rt_split;
        ui_turn(1, 0); tap(UB_PUSH); ui_turn(-8, 0); CHECK(PRESET.rt_ga == 72, "PATH A: PUSH, the knob lowers the level"); tap(UB_PUSH);
        ui_turn(1, 0); tap(UB_PUSH); ui_turn(50, 1); CHECK(PRESET.rt_gb == 100, "PATH B: the level stops at 100 (+6 dB)"); tap(UB_HOME); CHECK(PRESET.rt_gb == 80, "HOME while editing puts the level back");
        ui_turn(1, 0); tap(UB_PUSH); ui_turn(3, 0); tap(UB_PUSH); CHECK(PRESET.rt_split == sp0 + 3, "SPLIT: the knob moves the split later");
        ui_turn(1, 0); tap(UB_PUSH); ui_turn(2, 0); CHECK(PRESET.rt_merge == PX_NBLK, "MERGE: stops at the end of the chain"); ui_turn(-2, 0); tap(UB_PUSH);
        CHECK(PRESET.rt_merge == PX_NBLK - 2 && px_routing_ok(&PRESET, PRESET.order), "MERGE: the knob moves the merge earlier");
        {   /* PATH on an effect's page: A <-> B */
            ui_home(); ui_blk = PRESET.order[PRESET.rt_split]; tap(UB_PUSH); CHECK(ui_mode == M_BLOCK && ui_has_path(), "an effect inside the paths has a PATH row");
            const int bb0 = px_rt_branch_b(&PRESET, (int)ui_blk);
            ui_turn(-1, 0); ui_turn(-1, 0); ui_turn(-1, 0);          /* ON, then round the end to the last row */
            while (ui_item != (uint32_t)(2 + ui_np())) ui_turn(1, 0);
            tap(UB_PUSH); CHECK(ui_mode == M_BLOCK && px_rt_branch_b(&PRESET, (int)ui_blk) != bb0, "PUSH on PATH moves the effect to the other path");
            ui_render(); shot(d, "block_path_row");
            tap(UB_PUSH); CHECK(px_rt_branch_b(&PRESET, (int)ui_blk) == bb0, "and back");
            ui_home(); ui_blk = PRESET.order[0]; tap(UB_PUSH); CHECK(!ui_has_path(), "the gate, before the split, has no PATH row"); ui_home();
            ui_ve_open(M_PATHS, 0); up.row = UP_MERGE; up.editing = 0;
        }
        PRESET.rt_b0 = 0x0A; const uint8_t keep = PRESET.rt_b0, kms = PRESET.rt_merge;
        ui_render(); shot(d, "paths_on");
        ui_turn(-1, 0); ui_turn(-1, 0); ui_turn(-1, 0); ui_turn(-1, 0); tap(UB_PUSH); CHECK(!PRESET.rt_split, "ROUTING off: nothing is routed");
        tap(UB_PUSH); CHECK(PRESET.rt_split == sp0 + 3 && PRESET.rt_merge == kms && PRESET.rt_b0 == keep, "ROUTING on again: the paths come back as they were");
        tap(UB_PUSH); PRESET.rt_split = 0; PRESET.rt_merge = 0; PRESET.rt_b0 = PRESET.rt_b1 = 0; PRESET.rt_ga = PRESET.rt_gb = 80;
        tap(UB_HOME); ui_turn(-1, 0); tap(UB_PUSH); CHECK(ui_mode == M_FOOTSWITCH, "back to Footswitches for the tests that follow");
    }
    if (footswitch_page(d)) return 1;
    CHECK(ui_ga_resolve(0, ui_gs[0]) == UI_GA_NEXT && ui_ga_resolve(2, ui_gs[2]) == UI_GA_NEXT,
          "unassigned left and right double taps use Next Patch");
    tap(UB_PUSH); ui_turn(1, 0); ui_render(); shot(d, "footswitch_action_edit");
    tap(UB_HOME);
    CHECK(ui_gs[0] == UI_GA_DEFAULT && !uf.editing, "HOME cancels a gesture edit");
    tap(UB_PUSH); ui_turn(1, 0); tap(UB_PUSH);
    CHECK(ui_gs[0] == UI_GA_NEXT && ui_dirty(), "PUSH applies a change to the live patch");
    ui_gs[0] = UI_GA_DEFAULT;
    tap(UB_HOME);
    CHECK(ui_mode == M_PATCH && ui_item == 2u, "Footswitches returns to its row of Patch Settings");
    ui_home(); list_open();
    tap(UB_FX); CHECK(ui_mode == M_PATCH, "patch list FX opens patch volume independently of effects");
    ui_render(); shot(d, "patch_volume_from_list");
    /* Configure an entire scene patch with the pedal controls. */
    const uint32_t scene_slot = cur_preset;
    ui_turn(1, 0); tap(UB_PUSH);
    CHECK(ui_mode == M_SCENES && !ui_scene_start, "PUSH on its row opens Scenes");
    tap(UB_PUSH); tap(UB_HOME);
    CHECK(!ui_scene_start && !sc.editing, "HOME cancels enabling scenes");
    tap(UB_PUSH); tap(UB_PUSH);
    CHECK(ui_scene_start == 1 && ui_scene == 0, "Scenes enables A, B and C with A as default");
    ui_turn(1, 0); tap(UB_PUSH); ui_turn(1, 0); tap(UB_PUSH);
    CHECK(ui_scene == 1, "Scenes menu selects B");
    ui_turn(1, 0); tap(UB_PUSH);
    for (int i = 0; i < 6; i++) ui_turn(1, 1);
    for (int i = 0; i < 4; i++) ui_turn(1, 0);
    tap(UB_FX);
    CHECK(!strcmp(ui_scene_names[1], "B"), "Scenes name uses the knob and FX confirms");
    PRESET.patch_volume = 72;
    ui_turn(1, 0); tap(UB_PUSH); tap(UB_PUSH);
    ui_turn(1, 0); tap(UB_PUSH); ui_turn(-1, 0); tap(UB_PUSH);
    CHECK(ui_scene_start == 3 && ui_sounds[2].volume == 72, "Scenes copies B to C and sets C as the default");
    ui_turn(1, 0); tap(UB_PUSH); tap(UB_PUSH);
    CHECK(ui_scene_mode, "Scenes can enable scene footswitches");
    full(); shot(d, "scene_settings");
    hold(1u << UB_PUSH, 850); hold(0, 5);
    CHECK(ui_mode == M_SAVE, "hold PUSH on Scenes opens Save");
    tap(UB_PUSH);
    CHECK(ui_scene == 2 && PRESET.patch_volume == 72 && !strcmp(ui_scene_names[1], "B") && !ui_dirty(),
          "saved scenes recall the default sound and name");
    tap(UB_FSDN);
    CHECK(ui_scene == 1, "left footswitch recalls B after save");
    tap(UB_HOME); tap(UB_FX); ui_turn(1, 0); tap(UB_PUSH);
    ui_turn(-1, 0); tap(UB_PUSH); ui_turn(-1, 0); tap(UB_PUSH);
    CHECK(ui_scene_count == 2 && ui_scene_start == 1, "Scene Count 2 hides C and resets C as default");
    full(); shot(d, "scene_count_two");
    tap(UB_HOME); tap(UB_HOME);
    tap(UB_FSUP);
    CHECK(ui_scene == 0, "right switch toggles B to A in two-scene mode");
    full(); shot(d, "play_two_scenes");
    /* four scenes: a new D has the sound that plays, the switches go round all four, hiding it keeps it */
    hold(0, 500);                     /* (past the double tap of the switches above) */
    PRESET.patch_volume = 33;
    ui_scene_set_count(4);
    CHECK(ui_scene_count == 4 && ui_sounds[3].volume == 33 && !strcmp(ui_scene_names[3], ""), "Scene Count 4: D starts as the sound that plays");
    tap(UB_FSDN); CHECK(ui_scene == 3, "left switch goes from A to D");
    PRESET.patch_volume = 44; full(); shot(d, "play_scene_d");
    tap(UB_FSUP); CHECK(ui_scene == 0 && PRESET.patch_volume == 33, "right switch goes from D to A");
    ui_scenes_open(); sc.row = SC_COUNT; ui_scenes_push();
    CHECK(sc.editing && sc.value == 4, "Scene Count shows 4");
    ui_turn(1, 0); CHECK(sc.value == 4 || sc.value == 2, "Scene Count stays within 2 to 4");
    sc.value = 4; ui_turn(-1, 0); CHECK(sc.value == 3, "Scene Count: 4 to 3"); ui_turn(-1, 0); CHECK(sc.value == 2, "3 to 2"); ui_turn(1, 0); CHECK(sc.value == 3, "2 to 3"); ui_turn(1, 0); CHECK(sc.value == 4, "3 to 4");
    tap(UB_PUSH); full(); CHECK(as_drawn_whole(), "Scene Count 4, drawn"); shot(d, "scene_count_four");
    ui_home(); ui_scene_set_count(3); ui_scene_set_count(4);
    CHECK(ui_sounds[3].volume == 44, "D hidden and shown again keeps its sound");
    {   /* packed and loaded again with each scene as the default */
        px_preset_t base; px_scene_record rec;
        for (unsigned def = 1; def <= 4; def++) {
            ui_scene_start = (uint8_t)def; ui_scene_select(0); ui_scene_pack(&base, &rec);
            CHECK(rec.start == (8u | def), "four scenes: the start byte");
            PRESET = base; ui_scene_load(&rec);
            CHECK(ui_scene == def - 1u && ui_scene_count == 4 && ui_sounds[3].volume == 44 && ui_sounds[0].volume == 33 && ui_sounds[2].volume == 72, "four scenes: packed and loaded, each scene has its own sound");
        }
        ui_scene_select(3); ui_scene_set_count(3);
        CHECK(ui_scene == 0 && ui_scene_start == 1, "D hidden while it plays and is the default: A");
        ui_scene_set_count(4);
    }
    {   /* a footswitch that controls scene D */
        ui_scene_select(1); ui_scene_mode = 0; ui_stomp = 1; hold(0, 500);
        ui_fx[0] = (uint8_t)(fx_scene_code(3)); ui_fx[1] = 0;
        CHECK(fx_scene(fx_scene_code(3)) == 3 && fx_scene(FX_NONE) < 0, "scene D's control number");
        char t[40] = ""; ui_sw_text(t, 0); CHECK(!strcmp(t, "SCENE D"), "a footswitch's text: SCENE D");
        tap(UB_FSDN); CHECK(ui_scene == 3, "a footswitch that controls SCENE D selects it");
        ui_fx[0] = ui_fx[1] = 0xFF; ui_stomp = 0; ui_home();
    }
    ui_scene_mode = 0;
    st_reset(scene_slot); st_gen++; load_preset(scene_slot);
    /* F17: SYN's page is SYNTH. v50 gave NOISE GATE a second model (SMART GATE), so no block has a single
     * model any more: check the other side, a block of several types says which one it is on */
    CHECK(!strcmp(ui_block_name(PX_B_SYN), "SYNTH"), "F17: SYN's page is SYNTH");
    ui_blk = PX_B_GATE; ui_mode = M_EDIT; ui_item = 0; full(); shot(d, "edit_gate_types");
    CHECK(px_ntypes(PX_B_GATE) >= 2 && count_col(0, PG_Y0, 236, PG_ROWS * PG_H, ui_page_fg()) > 236 * 28, "F17: NOISE GATE: the list of its types, the one in use marked");
    ui_turn(1, 0); ui_render(); CHECK(as_drawn_whole(), "F17: the next type");
    ui_blk = PX_B_SYN; full(); for (int i = 0; i < 9; i++) { ui_turn(1, 0); ui_render(); } shot(d, "edit_synth_types");
    CHECK(as_drawn_whole(), "F17: the list scrolled, drawn piece by piece, as drawn whole");
    /* F15, F16: SAVE says a copy keeps its name; RESTORE FACTORY says RESTORE and does nothing on a factory sound */
    ui_home(); load_preset(9); cur_preset = 9; full();
    poison(); save_open(); save_knob(1); save_draw(); shot(d, "save_copy_keeps_name");
    CHECK(count_col(0, 205, 240, 35, C_INK), "F15: SAVE to another slot says the name stays");
    while (sv_dest != SV_FACTORY) save_knob(-1);
    save_draw(); shot(d, "save_restore_nothing");
    CHECK(sv_dest == SV_FACTORY && !st_saved(9), "F16: RESTORE FACTORY");
    tap(UB_PUSH); CHECK(ui_mode == M_SAVE && !st_saved(9), "F16: PUSH does nothing when there is nothing to restore");
    tap(UB_HOME); CHECK(ui_mode == M_CHAIN, "HOME leaves SAVE");
    full();
    return 0;
}

static int more_pages(const char *d)    /* the pages the scripts above do not open: BYPASS, a scene's name being written, a message */
{
    load_preset(9); cur_preset = 9; ui_home(); ui_byp = 1; poison(); ui_render(); shot(d, "play_bypassed");
    CHECK(count_col(0, 0, 240, 240, C_ALERT) > 240 * 160, "BYPASS: the screen is red");
    ui_byp = 0; poison(); ui_render(); status(); shot(d, "play_after_bypass");
    ui_scene_enable(1); ui_scene_name(0, "RHYTHM"); ui_scenes_open(); sc.row = SC_NAME; ui_scenes_push(); sc.cursor = 2; poison(); ui_render(); shot(d, "scene_name_edit");
    sc.cursor = 3; ui_render(); CHECK(as_drawn_whole(), "a scene's name: the next letter");
    ui_home(); load_preset(9); poison(); ui_render();
    save_open(); ui_render(); ui_mode = M_SAVE; save_confirm(); shot(d, "save_done"); ui_msg_end(); st_reset(9); st_gen++; load_preset(9);
    ui_gs[0] = UI_GA_DEFAULT; ui_foot_open(); ui_turn(1, 0); ui_turn(1, 0); tap(UB_PUSH); ui_turn(1, 0); poison(); ui_render(); shot(d, "footswitch_long_value"); ui_home();
    full();
    return 0;
}
/* v75: footswitch gestures: a double tap (STOMP mode) and a hold, per footswitch, each an action; the press's own toggle is taken back for a hold */
static int gestures(void)
{
    int bad = 0;
#define GCHECK(c, what) do { if (!(c)) { printf("gestures: %s\n", what); bad++; } } while (0)
    load_preset(9); cur_preset = 9; ui_mode = M_CHAIN; ui_item = 0; ui_stomp = 1; ui_byp = 0;
    ui_fs = 0xFFu; ui_fs_put(0, PX_B_BST); ui_fs_put(1, PX_B_EQ);
    PRESET.on[PX_B_BST] = 0; PRESET.on[PX_B_EQ] = 0; PRESET.on[PX_B_COMP] = 0;
    ui_gs[0] = PX_B_COMP; ui_gs[1] = UI_GA_NEXT; ui_gs[2] = UI_GA_TUNER; ui_gs[3] = UI_GA_MODE;     /* left: double COMP, hold next preset; right: double tuner, hold mode */
    hold(0, 500);
    tap(UB_FSDN); hold(0, 500);
    GCHECK(PRESET.on[PX_B_BST] == 1 && PRESET.on[PX_B_COMP] == 0, "a single tap: its own toggle, no gesture");
    tap(UB_FSDN); hold(0, 500);                                   /* BST off again */
    tap(UB_FSDN); hold(0, 120); tap(UB_FSDN); hold(0, 500);
    GCHECK(PRESET.on[PX_B_BST] == 0 && PRESET.on[PX_B_COMP] == 1, "a double tap: the two toggles cancel, the action runs (COMP on)");
    tap(UB_FSDN); hold(0, 450); tap(UB_FSDN); hold(0, 500);
    GCHECK(PRESET.on[PX_B_BST] == 0 && PRESET.on[PX_B_COMP] == 1, "two taps 450 ms apart: two single taps, no gesture");
    { const uint32_t was = cur_preset; PRESET.on[PX_B_BST] = 0;
      hold(1u << UB_FSDN, 800); hold(0, 300);
      GCHECK(PRESET.on[PX_B_BST] == 0 && cur_preset != was, "a hold: its own toggle is taken back, the next preset plays"); }
    load_preset(9); cur_preset = 9; ui_stomp = 1; ui_fs = 0xFFu; ui_fs_put(0, PX_B_BST); ui_fs_put(1, PX_B_EQ); ui_gs[0] = 0xFF; ui_gs[1] = 0xFF; ui_gs[2] = UI_GA_TUNER; ui_gs[3] = 0xFF;
    PRESET.on[PX_B_BST] = 0; hold(0, 500);
    hold(1u << UB_FSDN, 900); hold(0, 300);
    GCHECK(PRESET.on[PX_B_BST] == 1, "no hold gesture set: the press's toggle stands");
    PRESET.on[PX_B_BST] = 0; PRESET.on[PX_B_EQ] = 0; hold(0, 400);
    tap(UB_FSUP); hold(0, 120); tap(UB_FSUP); hold(0, 200);
    GCHECK(ui_mode == M_TUNER && PRESET.on[PX_B_EQ] == 0, "a double tap on the right: the tuner, the toggles cancelled");
    hold(1u << UB_FSUP, 60); hold(0, 300);
    GCHECK(ui_mode == M_CHAIN, "any switch leaves the tuner");
    ui_gs[0] = PX_B_COMP; PRESET.on[PX_B_COMP] = 0; PRESET.on[PX_B_BST] = 0; hold(0, 400);
    hold(1u << UB_FSDN | 1u << UB_FSUP, 60); hold(0, 300);
    GCHECK(ui_mode == M_TUNER && PRESET.on[PX_B_COMP] == 0, "both footswitches: the tuner, no gesture");
    hold(1u << UB_FSDN, 60); hold(0, 400);
    /* PATCH mode: a hold works (its step taken back), a double tap does not */
    ui_stomp = 0; load_preset(9); cur_preset = 9; ui_gs[0] = PX_B_COMP; ui_gs[1] = UI_GA_TUNER; ui_gs[2] = 0xFF; ui_gs[3] = 0xFF; PRESET.on[PX_B_COMP] = 0; hold(0, 400);
    hold(1u << UB_FSDN, 800); hold(0, 300);
    GCHECK(ui_mode == M_TUNER && cur_preset == 9, "PATCH mode: a hold takes its preset step back and opens the tuner");
    hold(1u << UB_FSDN, 60); hold(0, 400);
    ui_gs[1] = 0xFF; tap(UB_FSUP); hold(0, 120); tap(UB_FSUP); hold(0, 400);
    { px_preset_t as; st_get(cur_preset, &as); GCHECK(PRESET.on[PX_B_COMP] == as.on[PX_B_COMP], "PATCH mode: a double tap runs no gesture"); }   /* (as the slot it stepped to has it) */
    /* v100: SCENE mode: the press steps the scene at once; a double tap or a hold takes the step(s) back, then its action runs */
    load_preset(9); cur_preset = 9; PRESET.on[PX_B_COMP] = 0; ui_scene_enable(1); ui_scene_switches(1); hold(0, 400);   /* (COMP off in all three scenes, whatever the factory preset has) */
    ui_gs[0] = 0xFF; ui_gs[1] = UI_GA_TUNER; ui_gs[2] = PX_B_COMP; ui_gs[3] = 0xFF; PRESET.on[PX_B_COMP] = 0;
    tap(UB_FSUP); hold(0, 500);
    GCHECK(ui_scene_mode && ui_scene == 1u && PRESET.on[PX_B_COMP] == 0, "SCENE mode: a single tap steps A to B at once, no gesture");
    tap(UB_FSUP); hold(0, 120); tap(UB_FSUP); hold(0, 500);
    GCHECK(ui_scene == 1u && PRESET.on[PX_B_COMP] == 1, "SCENE mode: a double tap (B to C to A) returns to B, then its action runs in B");
    tap(UB_FSUP); hold(0, 450); tap(UB_FSUP); hold(0, 500);
    GCHECK(ui_scene == 0u && PRESET.on[PX_B_COMP] == 0, "SCENE mode: two taps 450 ms apart are two scene steps (B to C to A), no gesture");
    hold(1u << UB_FSDN, 800);
    GCHECK(ui_scene == 0u && ui_mode == M_TUNER, "SCENE mode: a hold takes its step back (still A), then opens the tuner");
    hold(0, 300); hold(1u << UB_FSDN, 60); hold(0, 400);
    GCHECK(ui_mode != M_TUNER, "SCENE mode: a switch leaves the tuner");
    ui_gs[1] = 0xFF; { const unsigned sc = ui_scene; hold(1u << UB_FSDN, 900); hold(0, 400);
    GCHECK(ui_scene == (sc + ui_scene_count - 1u) % ui_scene_count, "SCENE mode: no hold gesture set: the press's step stands"); }
    ui_scene_switches(0);
    /* The default follows both footswitches; an explicit Off is distinct. */
    load_preset(9); cur_preset = 9; ui_stomp = 1; hold(0, 500);
    tap(UB_FSDN); hold(0, 120); tap(UB_FSDN); hold(0, 500);
    GCHECK(cur_preset == 10, "STOMP with default left double tap advances one patch");
    tap(UB_FSUP); hold(0, 120); tap(UB_FSUP); hold(0, 500);
    GCHECK(cur_preset == 11, "STOMP with default right double tap advances one patch");
    ui_gs[2] = UI_GA_NONE;
    tap(UB_FSUP); hold(0, 120); tap(UB_FSUP); hold(0, 500);
    GCHECK(cur_preset == 11, "explicit Off disables a double tap");
    ui_scene_enable(1); ui_scene_switches(1); hold(0, 500);
    tap(UB_FSDN); hold(0, 120); tap(UB_FSDN); hold(0, 500);
    GCHECK(cur_preset == 12, "SCENE default double tap advances one patch");
    /* the gestures are part of the preset: EDITED until they are saved, kept with the slot */
    ui_stomp = 1; load_preset(9); cur_preset = 9; ui_gs[0] = 0xFF; ui_gs[1] = 0xFF; ui_gs[2] = 0xFF; ui_gs[3] = 0xFF;
    GCHECK(!ui_dirty(), "unchanged gestures: not edited");
    ui_gs[1] = UI_GA_TUNER; GCHECK(ui_dirty(), "a gesture set: the preset reads EDITED");
    st_save_fsg(9, &PRESET, ui_fs, ui_gs); load_preset(9);
    GCHECK(ui_gs[1] == UI_GA_TUNER && !ui_dirty(), "saved with the slot: back after loading it, not edited");
    GCHECK(ui_ga_valid(PX_VALVE_ACTION) && ui_ga_valid(UI_GA_PA) && ui_ga_valid(UI_GA_PB) && ui_ga_valid(UI_GA_SWAP) && !ui_ga_valid(13) && !ui_ga_valid(21) && !ui_ga_valid(0xFF) &&
           ui_ga_valid(PX_B_BST) && ui_ga_valid(12) && ui_ga_valid(UI_GA_MODE), "action codes include Valve alongside the blocks and other actions");
    {   /* parallel routing: a footswitch mutes a path, or swaps them; nothing without routing; a new preset clears it */
        PRESET.rt_split = 0; ui_pmute = 0; ui_gesture(UI_GA_PA); ui_gesture(UI_GA_SWAP);
        GCHECK(ui_pmute == 0, "path actions do nothing while routing is off");
        PRESET.rt_split = 1; PRESET.rt_merge = PX_NBLK;
        ui_gesture(UI_GA_PB); GCHECK(ui_pmute == 2, "Path B on a gesture mutes B");
        ui_gesture(UI_GA_PB); GCHECK(ui_pmute == 0, "and again lets it through");
        ui_gesture(UI_GA_SWAP); GCHECK(ui_pmute == 2, "Swap from nothing muted: A alone");
        ui_gesture(UI_GA_SWAP); GCHECK(ui_pmute == 1, "Swap again: B alone");
        ui_gesture(UI_GA_SWAP); GCHECK(ui_pmute == 2, "and back to A alone");
        ui_pmute = 0; ui_fs_put(0, UI_FS_PA); ui_fs_toggle(0); GCHECK(ui_pmute == 1 && ui_fs_get(0) == UI_FS_PA, "a stomp footswitch assigned Path A mutes A");
        ui_fs_mode_load(0xFF); GCHECK(ui_pmute == 0, "loading a preset clears the muted paths");
        {   /* the play screen with two paths: the tiles between split and merge carry A or B (lower case: muted) */
            int gi = 0; while (PRESET.order[gi] != PX_B_GATE) gi++;
            PRESET.rt_split = (uint8_t)(gi + 1); PRESET.rt_merge = PX_NBLK; PRESET.rt_ga = PRESET.rt_gb = 80;
            const unsigned mb = (1u << PX_B_SYN) | (1u << PX_B_DRIVE) | (1u << PX_B_FILTER);
            PRESET.rt_b0 = (uint8_t)(mb & 127u); PRESET.rt_b1 = (uint8_t)(mb >> 7);
            ui_home(); poison(); ui_render(); shot(g_dir, "play_two_paths");
            ui_stomp = 0; ui_page_redraw(); poison(); ui_render(); shot(g_dir, "play_two_paths_patch"); ui_stomp = 1;
            PRESET.rt_b0 = (uint8_t)(mb & 127u); PRESET.rt_b1 = (uint8_t)(mb >> 7);
            ui_pmute = 2; ui_page_redraw(); poison(); ui_render(); shot(g_dir, "play_two_paths_b_muted");
            ui_pmute = 0;
        }
        PRESET.rt_split = 0; PRESET.rt_merge = 0; ui_fs_put(0, UI_FS_NONE);
    }
    st_reset(9); st_gen++; load_preset(9); cur_preset = 9; ui_stomp = 0; ui_byp = 0; hold(0, 300);
#undef GCHECK
    return bad;
}
/* a footswitch that controls any setting (px_fsx.h) */
static uint8_t heard(unsigned c) { px_preset_t p = PRESET; ui_fx_apply(&p); return *fx_ref(&p, c); }
static int any_setting(const char *d)
{
    int bad = 0;
#define FCHECK(c, what) do { if (!(c)) { printf("any setting: %s\n", what); bad++; } } while (0)
#define FRESH() do { hold(0, 500); st_reset(9); st_gen++; load_preset(9); cur_preset = 9; ui_mode = M_CHAIN; ui_item = 0; ui_stomp = 1; ui_byp = 0; ui_scene_mode = 0; memset(ui_gs, UI_GA_NONE, 4); hold(0, 500); } while (0)
    const unsigned G = PX_B_DRIVE * PX_NPAR;
    FRESH(); PRESET.p[PX_B_DRIVE][0] = 30; ui_sw_set(0, G, 0, 80);
    const px_preset_t was = PRESET;
    tap(UB_FSDN); FCHECK(heard(G) == 80 && !memcmp(&was, &PRESET, sizeof was), "LATCH: a press changes the sound, not the preset");
    hold(0, 500); FCHECK(heard(G) == 80, "LATCH: it stays after the release");
    tap(UB_FSDN); FCHECK(heard(G) == 30, "LATCH: a second press: the preset's value");
    hold(0, 500); tap(UB_FSDN); hold(0, 400); ui_blk = PX_B_DRIVE; ui_mode = M_EDIT; ui_item = 2; ui_turn(1, 0); hold(0, 20);
    FCHECK(heard(G) == 81 && PRESET.p[PX_B_DRIVE][0] == 81 && !fxs[0].on, "LATCH: turning the setting itself takes over, on from the value shown");
    PRESET.p[PX_B_DRIVE][0] = 30;
    ui_home(); hold(0, 500); tap(UB_FSDN); FCHECK(heard(G) == 80, "and the next press switches again");
    px_type_defaults(PX_B_DRIVE, 1, PRESET.p[PX_B_DRIVE]); PRESET.type[PX_B_DRIVE] ^= 1u; hold(0, 20); FCHECK(!fxs[0].on, "another type: off again");

    FRESH(); PRESET.p[PX_B_DRIVE][0] = 30; ui_sw_set(1, G, 1, 80); ui_gs[2] = PX_B_COMP; ui_gs[3] = UI_GA_TUNER;
    const uint8_t comp = PRESET.on[PX_B_COMP];
    hold(1u << UB_FSUP, 1200); FCHECK(heard(G) == 80 && ui_mode == M_CHAIN, "MOMENTARY: while held, and no hold gesture");
    hold(0, 60); FCHECK(heard(G) == 30, "MOMENTARY: released: the preset's value");
    hold(1u << UB_FSUP, 60); hold(0, 60); hold(1u << UB_FSUP, 60); hold(0, 60); FCHECK(PRESET.on[PX_B_COMP] == comp && heard(G) == 30, "MOMENTARY: tapped quickly: no double tap");
    hold(1u << UB_FSUP, 300); hold(1u << UB_FSUP | 1u << UB_FSDN, 60); FCHECK(ui_mode == M_CHAIN && heard(G) == 80, "MOMENTARY: the other footswitch later is its own");
    hold(0, 500);
    hold(1u << UB_FSUP, 60); hold(1u << UB_FSUP | 1u << UB_FSDN, 60); FCHECK(ui_mode == M_TUNER && !fxs[1].on, "both together: the tuner, the setting let go");
    hold(0, 300); tap(UB_FSDN); hold(0, 500);
    hold(1u << UB_FSUP, 300); load_preset(9); PRESET.p[PX_B_DRIVE][0] = 22; hold(1u << UB_FSUP, 60); FCHECK(heard(G) == 22, "another preset while held: that preset's own sound");
    hold(0, 100); FCHECK(heard(G) == 22, "and the release changes nothing");
    FRESH(); ui_sw_set(1, G, 1, 80); hold(1u << UB_FSUP, 300); ui_stomp_toggle(); hold(1u << UB_FSUP, 30); FCHECK(!fxs[1].on, "out of STOMP mode: let go"); hold(0, 300); ui_stomp = 1;

    FRESH(); PRESET.on[PX_B_MOD] = 0; ui_sw_set(0, FX_ON + PX_B_MOD, 1, 0); hold(1u << UB_FSDN, 200);
    FCHECK(heard(FX_ON + PX_B_MOD) == 1 && !PRESET.on[PX_B_MOD] && ui_fx_view()->on[PX_B_MOD], "MOMENTARY on / off: on while held; the lights and the tiles follow");
    hold(0, 60); FCHECK(heard(FX_ON + PX_B_MOD) == 0, "and off again");
    ui_sw_set(0, FX_ON + PX_B_MOD, 0, 0); FCHECK(ui_fs_get(0) == PX_B_MOD && ui_fx[0] == 0xFF, "LATCH on / off is the older assignment");
    hold(0, 500); tap(UB_FSDN); FCHECK(PRESET.on[PX_B_MOD] == 1, "which switches the preset's block, as always");
    static const uint8_t VC[3] = {FX_VDRIVE, FX_VLEVEL, FX_VOL};
    for (int i = 0; i < 3; i++) {
        FRESH(); ui_sw_set(0, VC[i], 0, 7); tap(UB_FSDN); FCHECK(heard(VC[i]) == 7, "Valve's Drive and Level and the patch volume"); hold(0, 500); tap(UB_FSDN); FCHECK(heard(VC[i]) != 7, "and back");
    }
    ui_sw_set(0, FX_VLEVEL, 0, 100); FCHECK(ui_fx[1] == PX_VALVE_LEVEL_MAX, "Valve Level stops at its end");
    FRESH(); ui_sw_set(0, FX_BYP, 1, 0); hold(1u << UB_FSDN, 200); FCHECK(ui_byp, "MOMENTARY BYPASS: while held"); hold(0, 60); FCHECK(!ui_byp, "and back");
    hold(1u << UB_FSDN, 200); load_preset(9); FCHECK(!ui_byp, "another preset while held: not left in BYPASS"); hold(0, 100);
    FRESH(); PRESET.rt_split = 1; PRESET.rt_merge = PX_NBLK; ui_sw_set(0, FX_PB, 1, 0); hold(1u << UB_FSDN, 200); FCHECK(ui_pmute == 2, "MOMENTARY Path B: muted while held"); hold(0, 60); FCHECK(!ui_pmute, "and back");
    PRESET.rt_split = PRESET.rt_merge = 0; hold(1u << UB_FSDN, 200); FCHECK(!ui_pmute, "Path B without routing: nothing"); hold(0, 60);

    FRESH(); ui_scene_enable(1); ui_stomp = 1; PRESET.p[PX_B_DRIVE][0] = 30; ui_scene_copy(1); ui_scene_copy(2); ui_scene_select(1); PRESET.p[PX_B_DRIVE][0] = 60; ui_scene_select(0);
    ui_sw_set(0, FX_SCENE + 1, 1, 0); ui_sw_set(1, G, 0, 90);
    hold(1u << UB_FSDN, 200); FCHECK(ui_scene == 1, "MOMENTARY scene B: while held"); hold(0, 60); FCHECK(ui_scene == 0, "and back to A");
    hold(1u << UB_FSDN, 200); ui_scene_select(2); hold(0, 60); FCHECK(ui_scene == 2, "a scene chosen while held stays");
    ui_scene_select(0); ui_sw_set(0, FX_SCENE + 1, 0, 0); hold(0, 500); tap(UB_FSDN); FCHECK(ui_scene == 1, "LATCH scene B"); hold(0, 500); tap(UB_FSDN); FCHECK(ui_scene == 0, "pressed again: the scene before");
    hold(0, 500); tap(UB_FSUP); FCHECK(heard(G) == 90, "a setting latched in A"); hold(0, 500); tap(UB_FSDN); FCHECK(ui_scene == 1 && heard(G) == 60, "another scene plays its own value"); hold(0, 500);
    ui_scene_select(0); hold(0, 500); ui_sw_set(1, G, 1, 90); hold(1u << UB_FSUP, 300); hold(1u << UB_FSUP | 1u << UB_FSDN, 60); FCHECK(ui_scene == 1 && heard(G) == 90, "a held setting stays held in another scene");
    hold(1u << UB_FSDN, 60); FCHECK(heard(G) == 60 && PRESET.p[PX_B_DRIVE][0] == 60, "and its release: that scene's value"); hold(0, 300);
    ui_scene_enable(0); hold(1u << UB_FSDN, 60); FCHECK(ui_scene == 0, "a scene switch without scenes: nothing"); hold(0, 300);

    FRESH(); PRESET.p[PX_B_DRIVE][0] = 30; ui_sw_set(0, G, 0, 80); ui_sw_set(1, G + 1u, 1, 10); hold(0, 300); tap(UB_FSDN); hold(0, 300);
    ui_save_patch(9); st_gen++; FCHECK(saved[9].p[PX_B_DRIVE][0] == 30, "saving with the switch on keeps the preset's own value");
    load_preset(9); FCHECK(fx_ctl(0) == G && !fx_mom(0) && ui_fx[1] == 80 && fx_ctl(1) == G + 1u && fx_mom(1) && !ui_dirty() && heard(G) == 30, "the assignments come back with the preset, not engaged");
    ui_goto(10); FCHECK(!fx_has(0) && !fx_has(1), "another preset has its own"); ui_goto(9); ui_fx[1] = 70; ui_goto(10); ui_goto(9); FCHECK(ui_fx[1] == 70 && ui_dirty(), "an unsaved assignment is kept while another preset is looked at");
    hold(0, 300); hold(1u << UB_FSDN, 60); hold(1u << UB_FSDN | 1u << UB_MOD, 60); FCHECK(ui_fs_get(0) == PX_B_MOD && !fx_has(0) && !fxs[0].on, "hold the footswitch and press a block's button: the quick assignment replaces it"); hold(0, 500);
    ui_fx[0] = FX_N; ui_fx[1] = 0; ui_fx[2] = G; ui_fx[3] = 101; ui_fx_check(); FCHECK(ui_fx[0] == 0xFF && ui_fx[2] == 0xFF, "a byte that is no assignment reads as none");
    /* the four blocks after the ten: a setting, on / off, the quick assignment, a gesture */
    FRESH(); { const unsigned D = fx_set_of(PX_B_DELAY, 2), R = fx_on_of(PX_B_REVERB);
      PRESET.p[PX_B_DELAY][2] = 30; PRESET.on[PX_B_REVERB] = 0; ui_sw_set(0, D, 0, 90); ui_sw_set(1, R, 1, 0); hold(0, 300);
      tap(UB_FSDN); FCHECK(heard(D) == 90 && PRESET.p[PX_B_DELAY][2] == 30, "DELAY's MIX on a footswitch, away from the preset's own value"); hold(0, 300);
      tap(UB_FSDN); FCHECK(heard(D) == 30, "and back"); hold(0, 300);
      hold(1u << UB_FSUP, 60); FCHECK(heard(R) == 1, "REVERB on while the footswitch is held"); hold(0, 300); FCHECK(heard(R) == 0, "and off");
      FCHECK(D == 82 && R == 93 && fx_blk(D) == PX_B_DELAY && fx_par(D) == 2 && fx_blk(R) == PX_B_REVERB && fx_par(R) < 0, "their numbers, as stored and on the wire");
      ui_act_put(0, px_act_of(PX_B_AMP)); FCHECK(ui_fs_act(0) == 32 && fx_ctl(0) == 90 && !fx_mom(0), "the quick assignment of AMP is its on / off");
      const int amp = PRESET.on[PX_B_AMP]; ui_gesture(32); FCHECK(PRESET.on[PX_B_AMP] == !amp, "a gesture switches AMP"); ui_gesture(32);
      hold(0, 500); tap(UB_FSDN); FCHECK(heard(fx_on_of(PX_B_AMP)) == !amp && PRESET.on[PX_B_AMP] == amp, "AMP latched on a footswitch");
      ui_blk = PX_B_AMP; ui_mode = M_BLOCK; ui_item = 1; ui_push(); hold(0, 20); FCHECK(heard(fx_on_of(PX_B_AMP)) == amp && !fxs[0].on, "PUSH on its page: away from what is shown"); ui_home(); }
    /* the line on PLAY: every setting's name, on both sides, fits its buffer, and the usual case its box */
    unsigned worst = 0; char wt[UI_INFO] = "";
    for (int b = 0; b < PX_NBLK; b++) for (int t = 0; t < px_ntypes(b); t++) for (int k = 0; k < px_nparams(b, t); k++) {
        char s[UI_INFO] = ""; PRESET.type[b] = (uint8_t)t; ui_fx[0] = ui_fx[2] = (uint8_t)fx_set_of((unsigned)b, (unsigned)k); ui_fx[1] = ui_fx[3] = 0; ui_sw_line(s);
        const unsigned w = ft_width(&FT_SM, s); if (w > worst) { worst = w; strcpy(wt, s); }
    }
    printf("PLAY's footswitch line, the widest: %u px of 230, \"%s\"\n", worst, wt);
    FRESH(); ui_sw_set(0, G, 0, 80); ui_sw_set(1, FX_ON + PX_B_MOD, 1, 0); PRESET.on[PX_B_MOD] = 0; ui_home(); hold(1u << UB_FSUP, 300); poison(); ui_render(); status(); shot(d, "play_any_setting");
    hold(0, 100); ui_render(); FCHECK(as_drawn_whole(), "PLAY after a momentary switch");
    FRESH(); ui_stomp = 0;
#undef FCHECK
#undef FRESH
    return bad;
}
static void midi_at(uint32_t row) { if (mi_edit) midi_push(); while (mi_row != row) midi_knob(1); midi_push(); }   /* to a row, then PUSH */
int main(int argc, char **argv)
{
    const char *d = argc > 1 ? argv[1] : ".";
    g_dir = d;
    load_preset(9);
    cur_preset = 9;
    ui_blk = PX_B_SYN;
    full(); shot(d, "play");
    ui_knob(1, 0); ui_render(); shot(d, "play_knob_next_block");
    ui_knob(-1, 0); ui_push(); poison(); ui_render(); status(); shot(d, "edit_amp_model");
    ui_knob(1, 0); ui_knob(1, 0); ui_render(); shot(d, "edit_amp_gain_selected");
    ui_push(); for (int i = 0; i < 8; i++) ui_knob(1, 0); ui_render(); shot(d, "edit_amp_gain_editing");
    ui_push(); ui_home(); poison(); ui_render(); status(); shot(d, "play_edited");
    ui_enter_block(PX_B_DRIVE); poison(); ui_render(); status(); shot(d, "edit_drive");
    ui_knob(1, 0); ui_render(); shot(d, "edit_delay_onoff_selected");
    ui_enter_block(PX_B_DRIVE); PRESET.on[PX_B_DRIVE] ^= 1u; ui_render(); shot(d, "edit_drive_off");
    ui_home(); ui_blk = PX_B_GATE; ui_mode = M_BLOCK; full(); shot(d, "edit_gate");
    ui_home(); cur_preset = 13; load_preset(13); ui_blk = PX_B_FILTER; poison(); ui_render(); status(); shot(d, "play_smooth_lead");
    ui_move_start(); ui_knob(-1, 0); ui_render(); shot(d, "play_move");
    ui_move_cancel(); cur_preset = 23; load_preset(23); master_vol = 100; bat_mv = 3640; full(); ui_status("PEAK 97%", UI_ST_BYPASS); ui_render(); shot(d, "play_acoustic_bypass_vol100_bat12");
    bat_usb_mv = 5000; ui_render(); shot(d, "play_usb");
    bat_usb_mv = 0; bat_mv = 3920; master_vol = 80;
    save_open(); save_draw(); shot(d, "save");
    save_knob(1); save_draw(); shot(d, "save_other_slot");
    save_close(); ui_render(); status();
    tuner_open(); tuner_draw(110.5f); shot(d, "tuner_a_flat");
    {   /* v37: no battery reading: the icon shows an empty cell and "--" (it was hidden) */
        int m = bat_mv; bat_mv = 0; tuner_close(); poison(); ui_render(); status(); shot(d, "play_battery_unknown"); bat_mv = m;
        tuner_open(); tuner_draw(110.5f);
    }
    tuner_draw(110.0f); shot(d, "tuner_a_ok");
    tuner_close(); poison(); ui_render(); status(); shot(d, "play_after_tuner");
    px_midi_cfg_unpack(&mid_cfg, 0);
    midi_open(); midi_draw(); shot(d, "midi_defaults");
    midi_knob(1); if (mi_row != MI_SEND || mid_cfg.chan) { printf("midi: the knob must move to a row and change nothing\n"); return 1; }
    midi_knob(-1); midi_knob(-1); if (mi_row != MI_ROWS - 1) { printf("midi: the rows must go round\n"); return 1; }
    midi_at(MI_CHAN); midi_knob(5); midi_home(); if (mid_cfg.chan || mi_edit || ui_mode != M_MIDI) { printf("midi: HOME must put an edit back and stay\n"); return 1; }
    midi_at(MI_CHAN); midi_knob(1); midi_knob(1); midi_draw(); shot(d, "midi_channel_2");
    midi_at(MI_SEND); midi_knob(1); mid_usb_up = 1; midi_push(); mid_last[0] = PXM_CC; mid_last[1] = 25; mid_last[2] = 127; midi_draw(); shot(d, "midi_send_off_host_cc");
    mid_last[0] = PXM_PC; mid_last[1] = 11; midi_draw(); shot(d, "midi_last_pc");   /* (v99: the CLOCK > DELAY row removed) */
    mid_c1_off = 2; midi_draw(); shot(d, "midi_core2_off_late"); mid_c1_off = 0; midi_draw();   /* v41: the 2nd core retired */
    /* v42: the fourth row, USB AUDIO: the setting follows the row only when the page is left */
    midi_at(MI_UAUDIO); midi_knob(1); midi_draw(); shot(d, "midi_usb_audio_on");
    if (px_ua_on) { printf("midi: USB AUDIO must not change while the page is open\n"); return 1; }
    /* v110: three more rows, REAMP, REAMP IN and REAMP OUT. REAMP is live and needs USB audio on (still off: the row cannot be switched) */
    midi_at(MI_REAMP);
    if (ua_reamp || mi_edit) { printf("midi: REAMP must not switch on while USB AUDIO is off\n"); return 1; }
    midi_draw(); shot(d, "midi_reamp_needs_usb");
    midi_at(MI_RIN); midi_knob(1); midi_knob(1); midi_knob(1);
    if (px_ra_in != PX_RA_ZERO + 3u) { printf("midi: REAMP IN +3 dB\n"); return 1; }
    midi_draw(); shot(d, "midi_reamp_in_plus3");
    midi_at(MI_ROUT); for (int i = 0; i < 30; i++) midi_knob(-1);
    if (px_ra_out != 0u) { printf("midi: REAMP OUT stops at -24 dB\n"); return 1; }
    midi_draw(); shot(d, "midi_reamp_out_minus24");
    for (int i = 0; i < 40; i++) { midi_knob(1); } 
    if (px_ra_out != PX_RA_MAX) { printf("midi: REAMP OUT stops at +12 dB\n"); return 1; }
    for (int i = 0; i < 12; i++) midi_knob(-1);
    midi_push(); midi_home(); poison(); uc.screen = -1; ui_invalidate(); ui_render(); status();
    if (midi_saved != 1 || ui_mode != M_CHAIN) { printf("midi: leaving the page after a change must save once and return to the chain\n"); return 1; }
    if (!px_ua_on) { printf("midi: leaving the page must set USB AUDIO as the row showed\n"); return 1; }
    if (px_ra_in != PX_RA_ZERO + 3u || px_ra_out != PX_RA_ZERO) { printf("midi: the reamp levels set on the page\n"); return 1; }
    {   /* REAMP switches live with USB audio on, is never stored, and leaving with USB audio off clears it */
        midi_open(); midi_at(MI_REAMP); midi_knob(1);
        if (!ua_reamp) { printf("midi: REAMP must switch on with USB AUDIO on\n"); return 1; }
        midi_draw(); shot(d, "midi_reamp_on"); midi_close();
        if (!ua_reamp) { printf("midi: leaving the page keeps reamp on\n"); return 1; }
        ua_reamp = 0;
    }
    midi_open(); midi_close();
    if (midi_saved != 1) { printf("midi: leaving without a change must not save\n"); return 1; }
    midi_open(); midi_at(MI_UAUDIO); midi_knob(-1); midi_close();
    if (midi_saved != 2 || px_ua_on) { printf("midi: USB AUDIO off again must save once more\n"); return 1; }
    mid_cfg.chan = 16; midi_open(); midi_push(); midi_knob(1); midi_draw(); shot(d, "midi_channel_wraps_to_omni");
    if (mid_cfg.chan != 0) { printf("midi: channel 16 + 1 must wrap to omni\n"); return 1; }
    midi_knob(-1); if (mid_cfg.chan != 16) { printf("midi: omni - 1 must wrap to 16\n"); return 1; }
    {   /* FROZEN: only where a sound has it; turned away from, it can be turned back with its numbers, until a preset is loaded */
        const px_preset_t was = PRESET;
        load_preset(9); ui_home(); ui_blk = PX_B_AMP; ui_mode = M_EDIT; ui_item = 0;
        PRESET.type[PX_B_AMP] = PX_AMP_NAM; ui_turn(1, 0);
        CHECK(PRESET.type[PX_B_AMP] == PX_AMP_JCM900B, "FROZEN: a sound without it: not in the list");
        PRESET.type[PX_B_AMP] = PX_AMP_FROZEN; PRESET.p[PX_B_AMP][PX_FRZ_K] = 7; PRESET.on[PX_B_AMP] = 1;
        poison(); uc.screen = -1; ui_invalidate(); ui_render(); shot(d, "edit_frozen_amp");
        CHECK(ui_np() == 4, "FROZEN: four settings");
        ui_turn(1, 0); CHECK(PRESET.type[PX_B_AMP] == PX_AMP_JCM900B && PRESET.p[PX_B_AMP][PX_FRZ_K] == 50, "FROZEN: turned to JCM900 B, with its settings");
        ui_turn(-1, 0); CHECK(PRESET.type[PX_B_AMP] == PX_AMP_FROZEN && PRESET.p[PX_B_AMP][PX_FRZ_K] == 7, "FROZEN: turned back, with its numbers");
        ui_turn(-1, 0); ui_fs_mode_load(0xFFu); ui_turn(1, 0); CHECK(PRESET.type[PX_B_AMP] == PX_AMP_JCM900B, "FROZEN: another preset loaded: gone from the list");
        PRESET = was; ui_home();
    }
    return quick_wins(d) || overhaul(d) || more_pages(d) || gestures() || any_setting(d);
}

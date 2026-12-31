/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket X — UI v6 (YAFX): tiles. Every effect has a colour and a short name, no pictures. PLAY is the chain on black; every
 * other page is a title and up to five rows on a field of colour: an effect's own, or pale blue; an overload is red, a note in
 * tune green. No flicker: nothing is cleared, every element is a fixed box, redrawn in one pixel stream and only when it changed.
 *
 *  PLAY                                   EDIT (an effect), and every settings page
 *  +------------------------------+       +------------------------------+
 *  | DSP 42%  Vol 80  Patch   [ ] |       | ENSEMBLE                  o  |  o: the effect is on
 * -|-[GT ]-[BST]-[DYN]-[PIT]-[SYN]+       | Synth . 5 of 10      DSP 42% |
 *  |+-----------------------------+       | Tone                      62 |  a row: its name, its value
 *  |+[FLT]-[DRV]-[SFX]-[EQ ]-[MOD]|-      | ###################......... |  and its bar
 *  |                              |       |#Attack####################35#|  the selected one, dark
 *  | 21 String pad                |       | Release                   48 |
 *  | Ensemble          Push: edit |       | ...                          |
 *  +------------------------------+       +------------------------------+
 *
 * Controls (ui_buttons, ui_turn and ui_action below: the main loop and the simulator both use them):
 * KNOB = select / adjust; PUSH = open / edit / confirm; HOME = back to PLAY, on PLAY the preset list (v42), hold 0.7 s =
 * tuner, release and hold again = GLOBAL; FOOTSWITCHES = next / previous preset, both together = tuner (v42);
 * FX MOD AMP CAB DLY REV = select the button's block on PLAY, again = its next one in chain order; hold = edit it. Which blocks a button has is a global
 * setting (st_cfg.btn, the web editor). Hold PUSH = SAVE (into one of the 52 slots, in flash). HOME with another button: FX = MIDI,
 * CAB = the footswitch mode, PUSH = BYPASS.
 * Double-click PUSH on PLAY = MOVE the selected block: KNOB moves it along the chain, PUSH drops it, HOME puts it back.
 * Patch volume is independent of the gate, on PATCH SETTINGS (HOME, then FX).
 * v48: HOME + CAB = STOMP mode on / off (PATCH mode: the footswitches change presets). In STOMP mode each footswitch
 * switches what the preset assigns it: a block on / off, or BYPASS (the dry guitar, DSP off); both together = tuner.
 * To assign: hold the footswitch and press a block button (MOD AMP CAB DLY REV), or FX to step through GT BST CMP PIT SYN SFX EQ
 * MOD DLY REV, BYPASS, nothing (v75: BST, PRE / BOOST, is a block like the others). The assignment is part of the preset (EDITED, hold PUSH to save).
 */
#pragma once
#include "px_scene.h"

enum { M_CHAIN, M_BLOCK, M_EDIT, M_TUNER, M_SAVE, M_MOVE, M_MIDI, M_LIST, M_DIAG, M_VALVE, M_GLOBAL, M_PATCH, M_SCENES, M_FOOTSWITCH, M_PATHS };
static uint32_t st_gen;                 /* bumped on each save: the "EDITED" reference reloads */
static void st_get(uint32_t k, px_preset_t *p);
static int st_save(uint32_t k, const px_preset_t *p);
static int st_save_fs(uint32_t k, const px_preset_t *p, uint8_t fs);   /* v48: with the footswitches' assignment */
static void st_scene_of(uint32_t k, px_scene_record *scene);
static int st_save_scene(uint32_t k, const px_preset_t *p, uint8_t fs, const uint8_t *gs,
                         const px_scene_record *scene, uint8_t mode, const uint8_t *fx);
static int ui_gs_diff(void);
static uint8_t st_fs_of(uint32_t k);
static unsigned st_btn_of(unsigned act);  /* the face button of a block (px_act_of) or Valve (PX_VALVE_ACTION), 0..5 FX MOD AMP CAB DLY REV, 6 none */
#define UI_NBTN (PX_NBLK + 1u)
static void st_gs_of(uint32_t k, uint8_t *out);
static int st_reset(uint32_t k);
static int st_saved(uint32_t k);
static void ui_restore_shed(void);
static void save_draw(void);
static void midi_draw(void);
static void list_draw(void);
static void global_open(void);
static void global_draw(void);
static void global_turn(int dd, int fast);
static void global_push(void);
static void global_back(void);
static uint32_t ui_mode = M_CHAIN, ui_blk = PX_B_SYN, ui_item = 0;
static uint8_t ui_vsel;                /* PLAY: Valve is selected (it has no tile): ui_blk + 1 as it was then, so choosing any block ends it */
static int ui_vsel_on(void) { return ui_vsel == ui_blk + 1u; }
#define UI_PAGE (ui_mode == M_BLOCK || ui_mode == M_EDIT)   /* the block page has the focus */

#define C_OFF   UI_SEL                 /* a tile switched off */
#define C_BAR   UI_LINE                /* the empty part of a bar on a dark page */
#define C_INK   UI_BG                  /* dark text on a colour */
#define C_ALERT UI_ALERT
#include "ui_colors.h"                 /* BLK_COL: the blocks' colours (also the web editor's, px_editor.h) */

/* geometry (font heights: FT_SM 15, FT_LB 17, FT_MD 23, FT_NM 35, FT_HG 44, FT_XL 86) */
#define P_TOP    7u                    /* PLAY: load, volume, footswitch mode, battery */
#define T_X0     5u                    /* PLAY: the chain, three rows of five cells, a 40 x 50 tile in each */
#define T_Y0     28u
#define T_GAP    3u                    /* between the rows (the wire back to the left runs there) */
#define T_ROWS   3u
#define T_Y1     (T_Y0 + (T_ROWS - 1u) * (T_H + T_GAP))   /* the last row */
#define T_W      46u
#define T_H      40u
#define P_NAME_Y 157u                  /* PLAY: the number and the name */
#define P_INFO_Y 195u                  /* PLAY: scene, footswitches, or how to bring shed effects back */
#define P_FOOT_Y 216u                  /* PLAY: the selected effect, and what PUSH does */
#define PG_SUB_Y 43u                   /* a page: the line under its title */
#define PG_Y0    65u                   /* a page: its rows */
#define PG_H     35u
#define PG_ROWS  5u
#define F_Y      221u                  /* the bottom line of the diagnostics */
#define ST_W     68u                   /* the load figure's box (wide enough for "Safe 999%" and "Peak 999%") */
#define ST_PX    10u                   /* its x on PLAY */
#define ST_EX    160u                  /* its x on an effect's page */
#define UI_DOT   " \177 "              /* a middle dot between two facts (fonts.h) */

static void num3(char *b, uint32_t v)  /* number without leading zeros */
{
    int i = 0;
    if (v >= 100u) b[i++] = (char)('0' + v / 100u);
    if (v >= 10u) b[i++] = (char)('0' + (v / 10u) % 10u);
    b[i++] = (char)('0' + v % 10u); b[i] = 0;
}
static void num2(char *b, uint32_t v)  /* two digits: a slot number, 01..99 */
{
    b[0] = (char)('0' + v / 10u); b[1] = (char)('0' + v % 10u); b[2] = 0;
}
static void ui_db_tenths(char *s, int tenths)   /* "-1.5", "+3", "0": tenths of a dB (the patch volume: (v - 50) * 3) */
{
    unsigned m = (unsigned)(tenths < 0 ? -tenths : tenths);
    if (tenths) b_str(s, tenths < 0 ? "-" : "+");
    b_num(s, m / 10u);
    if (m % 10u) { b_str(s, "."); b_num(s, m % 10u); }
}
static void global_db(char *s, int steps)   /* half-dB steps: "-1.5 DB" (the global page, the valve level) */
{
    unsigned magnitude = (unsigned)(steps < 0 ? -steps : steps);
    if (steps) b_str(s, steps < 0 ? "-" : "+");
    b_num(s, magnitude / 2u);
    if (magnitude & 1u) b_str(s, ".5");
    b_str(s, " DB");
}
/* words as large as they fit in a box: one or two lines, from the largest font that fits */
static void ui_big(uint32_t y, uint32_t h, const char *s, uint16_t fg, uint16_t bg)
{
    static const op_font *const F[3] = {&FT_HG, &FT_NM, &FT_MD};
    const uint32_t x = 12u, w = 220u;
    char t[41], l[2][41];
    const op_font *f = &FT_MD;
    uint32_t n = 1, i, k;
    s = ft_pretty(s, t);
    for (i = 0; s[i] && i < 40u; i++) l[0][i] = s[i];
    l[0][i] = 0; l[1][0] = 0;
    for (k = 0; k < 3u; k++) {
        uint32_t best = ~0u, cut = 0;
        f = F[k]; n = 1;
        if (ft_width(f, l[0]) <= w) break;
        if (2u * f->h > h) continue;
        for (i = 1; l[0][i]; i++) {                    /* the space that gives the two most even lines */
            if (l[0][i] != ' ') continue;
            l[0][i] = 0;
            const uint32_t a = ft_width(f, l[0]), b = ft_width(f, l[0] + i + 1u), m = a > b ? a : b;
            l[0][i] = ' ';
            if (m < best) { best = m; cut = i; }
        }
        if (best <= w) {
            for (i = 0; l[0][cut + 1u + i]; i++) l[1][i] = l[0][cut + 1u + i];
            l[1][i] = 0; l[0][cut] = 0; n = 2;
            break;
        }
    }
    const uint32_t top = (h - n * f->h) / 2u;
    if (top) lcd_rect(0, y, 240, top, bg);
    for (k = 0; k < n; k++) {
        lcd_rect(0, y + top + k * f->h, x, f->h, bg);
        ft_box(x, y + top + k * f->h, 240u - x, l[k], f, fg, bg, 0);
    }
    if (h > top + n * f->h) lcd_rect(0, y + top + n * f->h, 240, h - top - n * f->h, bg);
}
/* a line of text in a box taller than its font */
static void ui_tbox(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const char *s, const op_font *f, uint16_t fg, uint16_t bg, int align)
{
    const uint32_t top = (h - f->h) / 2u;
    if (top) lcd_rect(x, y, w, top, bg);
    ft_box(x, y + top, w, s, f, fg, bg, align);
    if (h > top + f->h) lcd_rect(x, y + top + f->h, w, h - top - f->h, bg);
}
static uint32_t ui_sum(uint32_t h, const void *p, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    for (uint32_t i = 0; i < n; i++) h = (h ^ b[i]) * 16777619u;
    return h;
}
static uint32_t ui_sum_str(uint32_t h, const char *s) { for (; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u; return h * 16777619u; }

/* what the load figure stands for: the overload banner (BYPASS), a late block (the figure in red), little headroom left
 * (v42: the figure in amber) */
enum { UI_ST_NORM, UI_ST_LATE, UI_ST_BYPASS, UI_ST_HIGH };
#define UI_LOAD_HIGH 80u               /* above this load the figure turns amber */

/* ---- cache of what is on screen ---- */
enum { SCR_PLAY, SCR_EDIT, SCR_VALVE, SCR_PATCH, SCR_SCENES, SCR_FOOT, SCR_GLOBAL, SCR_TRAIN, SCR_MIDI, SCR_LIST, SCR_SAVE, SCR_OVERLOAD, SCR_BYPASS, SCR_PATHS };
static struct {
    int full, screen;                  /* screen: SCR_..., -1 another page was drawn over it */
    uint32_t preset, vol; char name[14];
    char play_info[100];
    uint8_t tile_on[PX_NBLK], tile_sel[PX_NBLK], tile_blk[PX_NBLK], tile_rt[PX_NBLK];
    uint32_t foot;                     /* what PLAY's bottom line shows */
    int fsm;                           /* the footswitch mode it shows */
    char status[12]; int status_kind;
} uc;
static void ui_invalidate(void) { uc.full = 1; }
static void ui_page_redraw(void) { lcd_rect(0, 0, 240, 240, UI_BG); uc.screen = -1; ui_invalidate(); }
/* a message left on screen for UI_MSG_MS (SAVED, an error) without stalling the main loop: ui_buttons times it (it runs
 * every pass) and then calls ui_msg_then (NULL: redraw the page). Until then the screen is held: ui_render and ui_status
 * draw nothing. A button pressed or the knob turned meanwhile ends it at once, then acts as usual. */
#define UI_MSG_MS 700u
static uint8_t ui_msg;                 /* 0 none, 1 shown (its time starts at the next ui_buttons), 2 timing */
static uint32_t ui_msg_t;
static void (*ui_msg_then)(void);
static void ui_msg_hold(void (*then)(void)) { ui_msg = 1; ui_msg_then = then; }
static void ui_msg_end(void)
{
    void (*then)(void) = ui_msg_then;
    if (!ui_msg) return;
    ui_msg = 0; ui_msg_then = 0;
    if (then) then(); else ui_page_redraw();
}
static void ui_msg_tick(uint32_t now)
{
    if (ui_msg == 1u) { ui_msg = 2; ui_msg_t = now; }
    else if (ui_msg == 2u && now - ui_msg_t >= UI_MSG_MS) ui_msg_end();
}
/* ---- a page: a title, a line under it, five rows. Each part remembers what it shows and draws only a change; the parts cover
 * the whole screen, so a page is never cleared ---- */
static struct { uint16_t bg, fg; uint32_t key, head, row[PG_ROWS], top, n, scroll; } pg;
static int ui_page_due(int screen, uint32_t key)   /* is page "screen", whose contents sum to key, to be drawn? */
{
    if (uc.screen != screen || uc.full) {
        if (uc.screen != screen) pg.top = 0;
        uc.screen = screen; uc.full = 0;
        pg.head = pg.scroll = 0; pg.n = 0;
        for (uint32_t i = 0; i < PG_ROWS; i++) pg.row[i] = 0;
    } else if (pg.key == key) return 0;
    pg.key = key;
    return 1;
}
static void ui_colors(uint16_t bg, uint16_t fg) { pg.bg = bg; pg.fg = fg; }
enum { HD_NONE, HD_DOT, HD_ON, HD_OFF };   /* at the title's right: a red dot (it is on), ON or OFF as the selected item */
static int ui_head(const char *title, const char *sub, int inv, int mark)   /* inv: the title is the selected item */
{
    const uint16_t bg = inv ? pg.fg : pg.bg, fg = inv ? pg.bg : pg.fg;
    const uint32_t k[2] = {(uint32_t)bg | (uint32_t)fg << 16, (uint32_t)mark};
    const uint32_t h = ui_sum_str(ui_sum_str(ui_sum(2166136261u, k, sizeof k), title), sub) | 1u, w = mark ? 172u : 228u;
    if (h == pg.head) return 0;
    pg.head = h;
    lcd_rect(0, 0, 240, 6, bg); lcd_rect(0, 6, 12, 35, bg);
    ft_caps = 1;
    ui_tbox(12, 6, w, 35, title, ft_width(&FT_NM, title) <= w ? &FT_NM : &FT_MD, fg, bg, 0);
    if (mark == HD_DOT) {
        lcd_rect(184, 6, 33, 35, bg); lcd_rect(217, 6, 11, 9, bg); lcd_rect(217, 26, 11, 15, bg); lcd_rect(228, 6, 12, 35, bg);
        ui_rbox(217, 15, 11, 11, 5, C_ALERT, bg);
    } else if (mark) {
        lcd_rect(184, 6, 4, 35, bg); lcd_rect(188, 6, 40, 4, bg); lcd_rect(188, 37, 40, 4, bg); lcd_rect(228, 6, 12, 35, bg);
        lcd_rect(188, 10, 40, 2, fg); ft_box(188, 12, 40, mark == HD_ON ? "ON" : "OFF", &FT_MD, bg, fg, 1); lcd_rect(188, 35, 40, 2, fg);
    }
    ft_caps = 0;
    lcd_rect(0, 41, 240, PG_SUB_Y - 41u, bg); lcd_rect(0, PG_SUB_Y, 12, 15, bg);
    ft_box(12, PG_SUB_Y, 228, sub, &FT_SM, ft_mix(fg, bg, 12), bg, 0);
    lcd_rect(0, PG_SUB_Y + 15u, 240, PG_Y0 - PG_SUB_Y - 15u, bg);
    return 1;
}
static uint32_t ui_rows(uint32_t n, uint32_t sel)   /* n rows, sel selected: the first one shown; a scroll mark when they do not all fit */
{
    if (sel < pg.top) pg.top = sel;
    if (sel >= pg.top + PG_ROWS) pg.top = sel - PG_ROWS + 1u;
    if (n <= PG_ROWS) pg.top = 0; else if (pg.top > n - PG_ROWS) pg.top = n - PG_ROWS;
    if ((n > PG_ROWS) != (pg.n > PG_ROWS)) for (uint32_t i = 0; i < PG_ROWS; i++) pg.row[i] = 0;   /* (the rows' width changes) */
    pg.n = n;
    const uint32_t k[4] = {n, pg.top, pg.bg, pg.fg}, h = ui_sum(2166136261u, k, sizeof k) | 1u;
    if (n > PG_ROWS && h != pg.scroll) {
        const uint32_t all = PG_ROWS * PG_H, len = all * PG_ROWS / n, at = (all - len) * pg.top / (n - PG_ROWS);
        lcd_rect(236, PG_Y0, 4, at, ft_mix(pg.fg, pg.bg, 3));
        lcd_rect(236, PG_Y0 + at, 4, len, pg.fg);
        lcd_rect(236, PG_Y0 + at + len, 4, all - at - len, ft_mix(pg.fg, pg.bg, 3));
    }
    pg.scroll = h;
    return pg.top;
}
enum { RW_PLAIN, RW_SEL, RW_EDIT };    /* RW_EDIT: the knob changes it: "< 35 >" */
static int ui_row(uint32_t i, const char *label, const char *value, int bar, int st, uint32_t salt)   /* row i on the screen; bar: 0..100, -1 none; 1: it was drawn */
{
    uint16_t bg = st ? pg.fg : pg.bg, fg = st ? pg.bg : pg.fg;
    if (st == RW_EDIT) { if (pg.fg == C_INK) fg = UI_TXT; else { bg = UI_TXT; fg = C_INK; } }
    const uint32_t k[4] = {(uint32_t)bg | (uint32_t)fg << 16, (uint32_t)bar, (uint32_t)st, salt};
    const uint32_t h = ui_sum_str(ui_sum_str(ui_sum(2166136261u, k, sizeof k), label), value) | 1u;
    if (i >= PG_ROWS || h == pg.row[i]) return 0;
    pg.row[i] = h;
    char v[32] = "";
    if (value[0]) { if (st == RW_EDIT) b_str(v, "< "); b_str(v, value); if (st == RW_EDIT) b_str(v, " >"); }
    const uint32_t y = PG_Y0 + i * PG_H, th = bar < 0 ? PG_H : 28u, edge = pg.n > PG_ROWS ? 8u : 12u;
    const uint32_t lw = ft_width(&FT_LB, label);
    const op_font *vf = &FT_MD;
    ft_caps = 1;
    uint32_t vw = ft_width(vf, v);
    ft_caps = 0;
    if (st == RW_EDIT && vw && lw + 8u + vw > 216u) { v[0] = 0; b_str(v, value); ft_caps = 1; vw = ft_width(vf, v); ft_caps = 0; }   /* (too long for the arrows) */
    if (vw && lw + 8u + vw > 216u) { vf = &FT_SM; vw = ft_width(vf, v); }
    const uint32_t room = 216u - vw;
    lcd_rect(0, y, 12, th, bg);
    ui_tbox(12, y, room, th, label, lw + (vw ? 8u : 0u) <= room ? &FT_LB : &FT_SM, fg, bg, 0);
    ft_caps = vf == &FT_MD;
    if (vw) ui_tbox(228u - vw, y, vw, th, v, vf, fg, bg, 0);
    ft_caps = 0;
    lcd_rect(228, y, edge, th, bg);
    if (bar >= 0) {
        const uint32_t w = (uint32_t)(bar > 100 ? 100 : bar) * 216u / 100u;
        lcd_rect(0, y + 28u, 12, 5, bg);
        if (w) lcd_rect(12, y + 28u, w, 5, fg);
        if (w < 216u) lcd_rect(12u + w, y + 28u, 216u - w, 5, ft_mix(fg, bg, 3));
        lcd_rect(228, y + 28u, edge, 5, bg); lcd_rect(0, y + 33u, 228u + edge, 2, bg);
    }
    return 1;
}
static void ui_rows_end(uint32_t i)    /* the rows from i on are empty */
{
    for (; i < PG_ROWS; i++) {
        const uint32_t h = 2u | (uint32_t)pg.bg << 8;
        if (pg.row[i] != h) { pg.row[i] = h; lcd_rect(0, PG_Y0 + i * PG_H, 240, PG_H, pg.bg); }
    }
}
static void ui_line(uint32_t y, uint32_t h, const char *s, const op_font *f, int align)   /* a line of its own, as wide as the page */
{
    lcd_rect(0, y, 12, h, pg.bg); ui_tbox(12, y, 216, h, s, f, pg.fg, pg.bg, align); lcd_rect(228, y, 12, h, pg.bg);
}
static void ui_note(const char *s, uint16_t fg, uint16_t bg)   /* a message over the bottom row */
{
    lcd_rect(0, 205, 12, 35, bg); ui_tbox(12, 205, 228, 35, s, &FT_LB, fg, bg, 0);
    pg.row[PG_ROWS - 1u] = 0;
}
static int ui_np(void) { return px_nparams((int)ui_blk, PRESET.type[ui_blk]); }
/* parallel routing: an effect between the split and the merge has one more row, PATH: A or B (PUSH switches it) */
static int ui_has_path(void)
{
    if (!PRESET.rt_split || !px_routing_ok(&PRESET, PRESET.order)) return 0;
    for (int i = (int)PRESET.rt_split; i < (int)PRESET.rt_merge; i++) if (PRESET.order[i] == ui_blk) return 1;
    return 0;
}
static int ui_nitems(void) { return 2 + ui_np() + ui_has_path(); }     /* 0 = type, 1 = on/off, 2.. = parameters */
static const char *ui_block_name(int b) { return b == PX_B_SYN ? "SYNTH" : px_block_name(b); }   /* (the documents' name) */

static void ui_order_fix(void) { if (!px_order_valid(PRESET.order)) px_order_default(PRESET.order); }
static int ui_pos_of(uint32_t b) { for (int i = 0; i < PX_NBLK; i++) if (PRESET.order[i] == b) return i; return 0; }

static int bat_percent(int mv)         /* a Li-ion cell at rest: 4.15 V full, 3.30 V empty */
{
    static const int16_t V[12] = {3300, 3500, 3630, 3690, 3720, 3750, 3790, 3840, 3900, 3970, 4050, 4150};
    static const int8_t P[12] = {0, 5, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100};
    if (mv <= V[0]) return 0;
    for (int i = 1; i < 12; i++) if (mv < V[i]) return P[i - 1] + (P[i] - P[i - 1]) * (mv - V[i - 1]) / (V[i] - V[i - 1]);
    return 100;
}
/* battery, top right of PLAY: a cell, red when low; "USB" when the 5 V supply is there, "--" while there is no reading */
static int ui_battery(int *usb)        /* the battery's percent (-1: no reading); usb: the 5 V supply is there */
{
    *usb = bat_usb_mv > 4300;
    return bat_pct >= 0 ? bat_pct : bat_mv ? bat_percent(bat_mv) : -1;
}
static void draw_battery(int force)
{
    static int last = -100;
    int usb, pct = ui_battery(&usb), key = usb ? 1000 : pct;
    if (!force && key == last) return;
    last = key;
    if (usb || pct < 0) {
        ft_box(194, P_TOP, 36, usb ? "USB" : "--", &FT_SM, usb ? UI_OK : UI_DIM, UI_BG, 2);
        lcd_rect(230, P_TOP, 10, 15, UI_BG);
        return;
    }
    const uint16_t c = pct <= 15 ? UI_BAD : UI_TXT;
    const uint32_t x = 208u, y = P_TOP + 3u;            /* the cell: 20 x 10 and its tip */
    lcd_rect(194, P_TOP, 46, 3, UI_BG); lcd_rect(194, y + 10u, 46, 2, UI_BG);
    lcd_rect(194, y, 14, 10, UI_BG); lcd_rect(x + 22u, y, 10, 10, UI_BG);
    lcd_rect(x, y, 20, 1, c); lcd_rect(x, y + 9u, 20, 1, c); lcd_rect(x, y + 1u, 1, 8, c); lcd_rect(x + 19u, y + 1u, 1, 8, c);
    lcd_rect(x + 20u, y, 2, 3, UI_BG); lcd_rect(x + 20u, y + 3u, 2, 4, c); lcd_rect(x + 20u, y + 7u, 2, 3, UI_BG);
    const uint32_t f = (uint32_t)pct * 18u / 100u;
    if (f) lcd_rect(x + 1u, y + 1u, f, 8, pct <= 15 ? UI_BAD : UI_OK);
    if (f < 18u) lcd_rect(x + 1u + f, y + 1u, 18u - f, 8, UI_BG);
}

#define UI_INFO 100                    /* the longest line that says what the scene, the footswitches and the paths are */
/* ---- status bar / footer, shared ---- */
static px_preset_t ui_ref;             /* what the current slot holds */
static px_scene_sound ui_sounds[PX_SCENES];
static char ui_scene_names[PX_SCENES][PX_SCENE_NAME];
static uint8_t ui_scene_start, ui_scene, ui_scene_mode, ui_scene_recall;
static uint8_t ui_scene_count = 3, ui_scene_d;   /* ui_scene_d: there is a fourth scene, in use or hidden */
static uint32_t ui_scene_revision;

static void ui_scene_pack(px_preset_t *base, px_scene_record *record)
{
    *base = PRESET;
    memset(record, 0, sizeof *record);
    record->start = px_scene_start(ui_scene_start, ui_scene_count);
    if (!ui_scene_start) return;
    px_scene_sound active;
    px_scene_capture(&active, &PRESET);
    for (unsigned i = 0; i < 3u + ui_scene_d; i++) memcpy(PX_SCENE_NAME_AT(record, i), ui_scene_names[i], PX_SCENE_NAME);
    unsigned other = 0;
    for (unsigned i = 0; i < 3u + ui_scene_d; i++) {
        const px_scene_sound *sound = i == ui_scene ? &active : &ui_sounds[i];
        if (i + 1u == ui_scene_start) px_scene_apply(base, sound);
        else { *PX_SCENE_OTHER_AT(record, other) = *sound; other++; }
    }
}

static void ui_scene_load(const px_scene_record *record)
{
    ui_scene_revision++;
    ui_scene_start = (uint8_t)px_scene_default(record->start);
    ui_scene_count = (uint8_t)px_scene_count(record->start);
    ui_scene_d = ui_scene_start && px_scene_has_fourth(&record->d);
    ui_scene = ui_scene_start ? ui_scene_start - 1u : 0u;
    if (!ui_scene_start) ui_scene_mode = 0;
    for (unsigned i = 0; i < PX_SCENES; i++) memcpy(ui_scene_names[i], PX_SCENE_NAME_AT(record, i), PX_SCENE_NAME);
    unsigned other = 0;
    for (unsigned i = 0; i < PX_SCENES; i++) {
        if (!ui_scene_start || i == ui_scene || (i == 3u && !ui_scene_d)) px_scene_capture(&ui_sounds[i], &PRESET);
        else { ui_sounds[i] = *PX_SCENE_OTHER_AT(record, other); other++; }
    }
}

static void ui_scene_select(unsigned scene)
{
    if (!ui_scene_start || scene >= ui_scene_count || scene == ui_scene) return;
    px_scene_capture(&ui_sounds[ui_scene], &PRESET);
    ui_scene = (uint8_t)scene;
    px_scene_apply(&PRESET, &ui_sounds[scene]);
    ui_scene_recall = 1;
}

static void ui_scene_enable(int enabled)
{
    if (!!ui_scene_start == !!enabled) return;
    const px_scene_record empty = {0};
    ui_scene_load(&empty);
    ui_scene_start = enabled ? 1u : 0u;
}

static void ui_scene_set_count(unsigned count)
{
    if (!ui_scene_start || count == ui_scene_count || count < 2u || count > PX_SCENES) return;
    if (count == 4u && !ui_scene_d) { px_scene_capture(&ui_sounds[3], &PRESET); ui_scene_d = 1; }   /* a new D: the sound that plays */
    if (ui_scene >= count) ui_scene_select(0);
    if (ui_scene_start > count) ui_scene_start = 1;
    ui_scene_count = (uint8_t)count;
    ui_scene_revision++;
}

static void ui_scene_default(unsigned scene)
{
    ui_scene_start = (uint8_t)(scene + 1u);
    ui_scene_revision++;
}

static void ui_scene_copy(unsigned scene)
{
    px_scene_capture(&ui_sounds[scene], &PRESET);
    ui_scene_revision++;
}

static void ui_scene_name(unsigned scene, const char *name)
{
    memset(ui_scene_names[scene], 0, PX_SCENE_NAME);
    for (unsigned i = 0; i < PX_SCENE_NAME - 1u && name[i]; i++)
        ui_scene_names[scene][i] = name[i];
    ui_scene_revision++;
}

static uint8_t ui_fx[4] = {0xFF, 0xFF, 0xFF, 0xFF};   /* the footswitches that control any setting (px_fsx.h), beside ui_fs */
static void st_fx_of(uint32_t k, uint8_t *out);
static int ui_fx_diff(void) { uint8_t s[4]; st_fx_of(cur_preset, s); return memcmp(s, ui_fx, 4) != 0; }
static int ui_dirty(void)              /* the preset differs from what its slot holds (hold PUSH to save) */
{
    static uint32_t ref_slot = ~0u, ref_gen = ~0u;
    static px_scene_record saved;
    if (ref_slot != cur_preset || ref_gen != st_gen) {
        st_get(cur_preset, &ui_ref);
        st_scene_of(cur_preset, &saved);
        ref_slot = cur_preset;
        ref_gen = st_gen;
    }
    px_preset_t base;
    px_scene_record live;
    ui_scene_pack(&base, &live);
    return memcmp(&ui_ref, &base, sizeof base) || memcmp(&saved, &live, sizeof live) ||
           ui_fs != st_fs_of(cur_preset) || ui_gs_diff() || ui_fx_diff();
}
/* v75: the footswitches' gestures, beside ui_fs: [0] left double tap, [1] left hold, [2] right double tap, [3] right hold; each an action: 0..9 a block on / off, 12 BYPASS,
 * 16 the tuner, 17 the next preset, 18 the previous preset, 19 footswitch mode. 15 is explicitly off; 0xFF uses the default. */
static uint8_t ui_gs[4] = {0xFF, 0xFF, 0xFF, 0xFF};
static uint8_t ui_fs_mode(void);
static int ui_save_patch(uint32_t k)
{
    px_preset_t base;
    px_scene_record scene;
    ui_scene_pack(&base, &scene);
    return st_save_scene(k, &base, ui_fs, ui_gs, &scene, ui_fs_mode(), ui_fx);
}

static int ui_gs_diff(void) { uint8_t s[4]; st_gs_of(cur_preset, s); return memcmp(s, ui_gs, 4) != 0; }
enum { UI_GA_PA = 11, UI_GA_BYP = 12, UI_GA_PB = 14, UI_GA_NONE = 15, UI_GA_TUNER = 16, UI_GA_NEXT = 17, UI_GA_PREV = 18, UI_GA_MODE = 19, UI_GA_SWAP = 20, UI_GA_DEFAULT = 0xFF };
static int ui_ga_valid(uint32_t a) { return px_act_block(a) >= 0 || a == PX_VALVE_ACTION || a == UI_GA_PA || a == UI_GA_PB || a == UI_GA_BYP || (a >= UI_GA_TUNER && a <= UI_GA_SWAP); }
static uint8_t ui_ga_resolve(unsigned gesture, uint8_t action)
{
    if (action == UI_GA_DEFAULT) return gesture & 1u ? UI_GA_NONE : UI_GA_NEXT;
    return ui_ga_valid(action) ? action : UI_GA_NONE;
}
/* v48: STOMP mode (the footswitches' assignment: below, at ui_fs_toggle) */
#define UI_FS_BYP    12u              /* (the same code as the gesture's UI_GA_BYP) */
#define UI_FS_WHAMMY 13u
#define UI_FS_PA     11u              /* parallel routing: mute / unmute path A (never written by older firmware) */
#define UI_FS_PB     14u              /* ... path B */
#define UI_FS_NONE   15u
static uint8_t ui_pmute;               /* parallel routing: the paths a footswitch has muted (bit 0 A, bit 1 B); not saved, cleared with a new preset */
static uint8_t ui_stomp, ui_byp;       /* STOMP mode; BYPASS engaged (the main loop hands it to the audio) */
static uint8_t ui_whammy_down;       /* one bit per footswitch, cleared on release */
static void ui_scene_switches(int enabled)
{
    ui_scene_mode = (uint8_t)enabled;
    if (enabled) ui_stomp = ui_byp = ui_whammy_down = 0;
}
static uint8_t ui_frozen = PX_FRZ_NONE;  /* the type was turned away from FROZEN on the pedal: the numbers it had, so that it can be turned back (until a preset is loaded) */
static int ui_type_shown(int b, int t) { return px_type_name(b, t)[0] && (!px_type_made(b, t) || PRESET.type[b] == t || ui_frozen < PX_FRZ_NID); }   /* (a retired type has no name; FROZEN only where there is one) */
static void ui_fx_reset(void);
static void ui_fx_check(void);
/* v100: the footswitch mode is saved with each preset (px_store.h, ST_MODE_OFF): 0 PATCH, 1 STOMP, 2 SCENE */
static uint8_t ui_fs_mode(void) { return ui_scene_mode ? 2u : ui_stomp ? 1u : 0u; }
static void ui_fs_mode_load(uint8_t m)          /* after ui_scene_load; m > 2 (none saved): the mode stays as it is */
{
    ui_whammy_down = 0; ui_pmute = 0;
    ui_fx_reset(); ui_fx_check();
    if (m > 2u) return;
    ui_scene_mode = m == 2u && ui_scene_start;
    ui_stomp = m == 1u;
    if (!ui_stomp) ui_byp = 0;
}
static int ui_fs_valid(uint32_t t) { return t < PX_NB0 || t == PX_VALVE_ACTION || t == UI_FS_BYP || t == UI_FS_WHAMMY || t == UI_FS_PA || t == UI_FS_PB; }
/* a path's mute from a footswitch: only while routing is on. SWAP: A alone, then B alone, then A alone ... (from anything else: A alone) */
static void ui_path_mute(unsigned which) { if (PRESET.rt_split) ui_pmute ^= (uint8_t)(1u << which); }
static void ui_path_swap(void) { if (PRESET.rt_split) ui_pmute = (uint8_t)(ui_pmute == 2u ? 1u : 2u); }
#include "px_fsx.h"
static uint32_t ui_fs_get(int i) { if (fx_has(i)) return UI_FS_SET; uint32_t t = (uint32_t)(ui_fs >> (4 * i)) & 15u; return ui_fs_valid(t) ? t : UI_FS_NONE; }   /* (v75: 10 blocks, 0..9, 9 BST; 10 is PX_VALVE_ACTION; 11 means nothing) */
static int ui_whammy_pitch(void) { return PRESET.on[PX_B_PITCH] && PRESET.type[PX_B_PITCH] == PX_PIT_WHAMMY; }
static int ui_feedback_sfx(void) { return PRESET.on[PX_B_SFX] && PRESET.type[PX_B_SFX] == PX_SFX_FEEDBACK; }   /* 0.19.3: SFX FEEDBACK takes the momentary footswitch as WHAMMY does: its LEVEL is 0 until the switch is held */
static int ui_whammy_enabled(void)
{
    return ui_stomp && (ui_whammy_pitch() || ui_feedback_sfx())
        && (ui_fs_get(0) == UI_FS_WHAMMY || ui_fs_get(1) == UI_FS_WHAMMY);
}
static int ui_whammy_unison(void)
{
    return ui_whammy_enabled() && (!ui_whammy_down || ui_byp);
}
static void draw_status(int force)
{
    if (force || uc.vol != master_vol) {
        char b[10] = "VOL "; num3(b + 4, master_vol);
        ft_box(88, P_TOP, 50, b, &FT_SM, UI_DIM, UI_BG, 0);
        uc.vol = master_vol;
    }
    if (force || uc.fsm != (int)ui_fs_mode()) {
        uc.fsm = (int)ui_fs_mode();
        ft_box(146, P_TOP, 48, uc.fsm == 2 ? "SCENE" : uc.fsm ? "STOMP" : "PATCH", &FT_SM, uc.fsm ? UI_TXT : UI_DIM, UI_BG, 0);
    }
    draw_battery(force);
}
/* the DSP load, from the main loop: "DSP 42%", "DSP 88%!" (a block ran late), "SAFE 42%", "PEAK 150%" (bypassed). v42: which
 * cores ran is on the diagnostics page (ui_dg). Every text fits ST_W (tests/uisim.c checks the worst ones). */
static struct {                        /* the main loop's last DSP figures, for the diagnostics page */
    uint32_t load, peak, cl[2];        /* the load (the peak while bypassed), the peak since the preset, each core's (layer split) */
    uint8_t cores, split, guard, late, bypass;   /* cores: 0 C0, 1 C1, 2 both ("2C"); guard: the safety bypass's limit, % */
} ui_dg = {.guard = 85};
static uint16_t ui_shed;                               /* v75: the blocks the load safeguard switched off (px_shed.h): the status reads SHED */
static void ui_load_text(char *c, uint32_t l, int safe, int bypass, int late)
{
    if (l > 999u) l = 999u;
    c[0] = 0;
    b_str(c, safe ? "SAFE " : bypass ? "PEAK " : ui_shed ? "SHED " : ua_reamp ? "RMP " : "DSP ");   /* (v110: Rmp = reamp is on: the computer's playback is the input) */
    b_num(c, l); b_str(c, "%");
    if (!safe && !bypass && late) b_str(c, "!");
}
static int ui_load_kind(uint32_t l, int safe, int bypass, int late)
{
    return bypass ? UI_ST_BYPASS : late ? UI_ST_LATE : !safe && (l > UI_LOAD_HIGH || ui_shed) ? UI_ST_HIGH : UI_ST_NORM;
}
/* an effect's page: its colour, dark ink on it; switched off: dark, with its colour for the ink; overload: red */
static uint16_t ui_page_bg(void) { return uc.status_kind == UI_ST_BYPASS ? C_ALERT : PRESET.on[ui_blk] ? BLK_COL[ui_blk] : C_OFF; }
static uint16_t ui_page_fg(void) { return uc.status_kind == UI_ST_BYPASS ? UI_TXT : PRESET.on[ui_blk] ? C_INK : BLK_COL[ui_blk]; }
static void ui_status_draw(void)       /* the load figure: amber when high, on a red chip when a block ran late */
{
    uint16_t bg = UI_BG, fg = UI_DIM;
    if (uc.screen == SCR_EDIT) {
        const int inv = ui_mode == M_BLOCK && !ui_item;   /* (the title is selected: the head's colours are swapped) */
        bg = inv ? ui_page_fg() : ui_page_bg(); fg = inv ? ui_page_bg() : ui_page_fg();
    }
    if (uc.status_kind == UI_ST_LATE) { bg = C_ALERT; fg = UI_TXT; }
    else if (uc.status_kind == UI_ST_HIGH) { bg = C_INK; fg = UI_ACC; }
    ft_box(uc.screen == SCR_EDIT ? ST_EX : ST_PX, uc.screen == SCR_EDIT ? PG_SUB_Y : P_TOP, ST_W, uc.status, &FT_SM, fg, bg,
           uc.status_kind == UI_ST_LATE || (uc.screen == SCR_EDIT && uc.status_kind == UI_ST_HIGH) ? 1 : uc.screen == SCR_EDIT ? 2 : 0);
}
static void ui_status(const char *s, int kind)
{
    const int was = uc.status_kind;
    int same = was == kind;
    for (int i = 0; i < 12; i++) { if (uc.status[i] != s[i]) same = 0; if (!s[i]) break; }
    if (same && !uc.full) return;
    for (int i = 0; i < 12; i++) { uc.status[i] = s[i]; if (!s[i]) break; }
    uc.status[11] = 0;
    uc.status_kind = kind;
    if (ui_msg || uc.full || !(ui_mode == M_CHAIN || ui_mode == M_MOVE || UI_PAGE)) return;   /* (the screen is held, or the next ui_render draws it) */
    if ((was == UI_ST_BYPASS) != (kind == UI_ST_BYPASS)) { uc.full = 1; return; }   /* an overload comes or goes: another page */
    if (uc.screen == SCR_PLAY || uc.screen == SCR_EDIT) ui_status_draw();
}
static const char *const UI_BN[PX_NBLK] = {"GATE", "DYNAMICS", "PITCH", "SYNTH", "SPECIAL", "EQ", "MOD", "DRIVE", "FILTER", "BOOST", "AMP", "CAB", "DELAY", "REVERB"};   /* the editor's names, docs/edicons.js */
static const char *ui_sw_name(uint32_t t) { return px_act_block(t) >= 0 ? UI_BN[px_act_block(t)] : t == PX_VALVE_ACTION ? "VALVE" : t == UI_FS_BYP ? "BYPASS" : t == UI_FS_WHAMMY ? (ui_feedback_sfx() && !ui_whammy_pitch() ? "FEEDBACK" : "WHAMMY") : t == UI_FS_PA ? "PATH A" : t == UI_FS_PB ? "PATH B" : "--"; }
static void ui_sw_text(char *s, int i)  /* what footswitch i controls, added to s */
{
    if (!fx_has(i)) { b_str(s, ui_sw_name(ui_fs_get(i))); return; }
    const unsigned c = fx_ctl(i);
    char l[2] = {(char)('A' + fx_scene(c)), 0};
    if (fx_par(c) >= 0) { b_str(s, px_block_label(fx_blk(c))); b_str(s, " "); b_str(s, fx_setting_name(c)); }
    else if (fx_blk(c) >= 0) b_str(s, UI_BN[fx_blk(c)]);
    else if (fx_scene(c) >= 0) { b_str(s, "SCENE "); b_str(s, l); }
    else b_str(s, c == FX_VDRIVE ? "VALVE DRIVE" : c == FX_VLEVEL ? "VALVE LEVEL" : c == FX_VON ? "VALVE" : c == FX_VOL ? "VOLUME" : c == FX_PA ? "PATH A" : c == FX_PB ? "PATH B" : "BYPASS");
}
static void ui_sw_line(char *t) { b_str(t, "L "); ui_sw_text(t, 0); b_str(t, "  R "); ui_sw_text(t, 1); }

/* ===================================================== PLAY ======== */
static const char *ui_type_label(int b, int t)   /* (v75: a retired type never reaches the screen: px_preset_sanitize turns it into a live type, off) */
{ return px_type_name(b, t); }
static void ui_play_info(char *t)      /* the line under the name: what the footswitches do, or how to bring shed effects back */
{
    t[0] = 0;
    if (ui_shed) { b_str(t, "FX + PUSH: RESTORE EFFECTS"); return; }
    if (ui_scene_start) {
        char a[2] = {(char)('A' + ui_scene), 0};
        b_str(t, "SCENE "); b_str(t, a);
        if (ui_scene_names[ui_scene][0]) { b_str(t, "  "); b_str(t, ui_scene_names[ui_scene]); }
        if (ui_stomp) b_str(t, "  ");
    }
    if (ui_stomp) ui_sw_line(t);
    if (PRESET.rt_split && px_routing_ok(&PRESET, PRESET.order)) {         /* parallel routing: how many effects on each path */
        int na = 0, nb = 0;
        for (int i = (int)PRESET.rt_split; i < (int)PRESET.rt_merge; i++) { if (px_rt_branch_b(&PRESET, PRESET.order[i])) nb++; else na++; }
        char c[3] = {0, 0, 0};
        if (t[0]) b_str(t, "  ");
        b_str(t, "A:"); c[0] = (char)('0' + na % 10); if (na > 9) { c[0] = '1'; c[1] = (char)('0' + na % 10); } b_str(t, c);
        c[0] = c[1] = 0; b_str(t, " B:"); c[0] = (char)('0' + nb % 10); if (nb > 9) { c[0] = '1'; c[1] = (char)('0' + nb % 10); } b_str(t, c);
        if (ui_pmute) b_str(t, ui_pmute == 3 ? "  MUTED" : ui_pmute & 1 ? "  A MUTED" : "  B MUTED");
    }
}
static void draw_name(int force)
{
    int nchg = force || uc.preset != cur_preset;
    for (int i = 0; i < 14; i++) if (uc.name[i] != PRESET.name[i]) nchg = 1;
    if (nchg) {
        char b[4]; num2(b, cur_preset + 1u);
        const uint32_t x = 10u + ft_width(&FT_NM, b) + 9u;
        ft_box(10, P_NAME_Y, x - 10u, b, &FT_NM, UI_ACC, UI_BG, 0);
        if (ft_width(&FT_NM, PRESET.name) <= 236u - x) ft_box(x, P_NAME_Y, 240u - x, PRESET.name, &FT_NM, UI_TXT, UI_BG, 0);
        else {                                         /* (smaller, on the same baseline) */
            lcd_rect(x, P_NAME_Y, 240u - x, 9, UI_BG);
            ft_box(x, P_NAME_Y + 9u, 240u - x, PRESET.name, &FT_MD, UI_TXT, UI_BG, 0);
            lcd_rect(x, P_NAME_Y + 32u, 240u - x, 3, UI_BG);
        }
        uc.preset = cur_preset;
        for (int i = 0; i < 14; i++) uc.name[i] = PRESET.name[i];
    }
    char info[UI_INFO];
    memset(info, 0, sizeof info);
    ui_play_info(info);
    if (force || memcmp(uc.play_info, info, sizeof info)) {
        ft_box(10, P_INFO_Y, 230, info, &FT_SM, ui_shed ? UI_ACC : UI_DIM, UI_BG, 0);
        memcpy(uc.play_info, info, sizeof info);
    }
}
/* ---- the chain: cell i shows block PRESET.order[i]: a tile in its colour when it is on, dark with its name in the colour when
 * off, a white outline around the selected one; the wire runs through them ---- */
/* D5: the parallel routing on the unit: a block between the split and the merge carries its branch, 'A' or 'B' (0: not in a branch, or no routing) */
static char ui_tile_branch(int i)
{
    if (!PRESET.rt_split || !px_routing_ok(&PRESET, PRESET.order) || i < (int)PRESET.rt_split || i >= (int)PRESET.rt_merge) return 0;
    const int bb = px_rt_branch_b(&PRESET, PRESET.order[i]) != 0;
    return (char)((ui_pmute >> bb & 1u ? 'a' : 'A') + bb);      /* (lower case: a footswitch has muted that path) */
}
static int ui_tile_on(int i) { const char br = ui_tile_branch(i); return ui_fx_view()->on[PRESET.order[i]] != 0 && !(br >= 'a'); }   /* (a muted path's tiles look switched off) */
static void draw_tile(int i)
{
    const int b = PRESET.order[i], on = ui_tile_on(i), sel = b == (int)ui_blk && !ui_vsel_on();
    const uint32_t x = T_X0 + (uint32_t)(i % 5) * T_W, y = T_Y0 + (uint32_t)(i / 5) * (T_H + T_GAP), tx = x + 3u, ty = y + 3u;
    const uint16_t bg = on ? BLK_COL[b] : C_OFF, fg = on ? C_INK : BLK_COL[b], ring = sel ? UI_TXT : UI_BG;
    lcd_rect(x, y, T_W, 2, ring); lcd_rect(x, y + T_H - 2u, T_W, 2, ring);
    lcd_rect(x + 2u, y + 2u, T_W - 4u, 1, UI_BG); lcd_rect(x + 2u, y + T_H - 3u, T_W - 4u, 1, UI_BG);
    for (uint32_t s = 0; s < 2u; s++) {                /* the sides: the outline, or the wire */
        const uint32_t rx = s ? x + T_W - 2u : x, gx = s ? x + T_W - 3u : x + 2u, wx0 = s ? x + T_W - 3u : x;
        if (sel) { lcd_rect(rx, y + 2u, 2, T_H - 4u, ring); lcd_rect(gx, y + 3u, 1, T_H - 6u, UI_BG); continue; }
        lcd_rect(rx, y + 2u, 2, T_H - 4u, UI_BG); lcd_rect(gx, y + 3u, 1, T_H - 6u, UI_BG);
        lcd_rect(wx0, y + T_H / 2u, 3, 2, UI_WIRE);
    }
    if (sel) for (uint32_t c = 0; c < 4u; c++) lcd_rect(c & 1u ? x + T_W - 1u : x, c & 2u ? y + T_H - 1u : y, 1, 1, UI_BG);
    for (uint32_t k = 0; k < 4u; k++) {                /* the two rows at the top and at the bottom, with the corners cut */
        const uint32_t in = k & 1u ? 1u : 2u, yy = k < 2u ? ty + k : ty + T_H - 5u - k;
        lcd_rect(tx, yy, in, 1, UI_BG); lcd_rect(tx + in, yy, 40u - 2u * in, 1, bg); lcd_rect(tx + 40u - in, yy, in, 1, UI_BG);
    }
    lcd_rect(tx, ty + 2u, 40, T_H - 10u, bg);
    ft_caps = 1;
    if (ui_tile_branch(i)) ft_box(tx + 4u, ty + 17u, 36, px_block_label(b), &FT_SM, fg, bg, 0);   /* (under its path's letter) */
    else ft_box(tx + 4u, ty + 5u, 36, px_block_label(b), &FT_MD, fg, bg, 0);
    ft_caps = 0;
    { const char br = ui_tile_branch(i);
      if (br) {                                        /* its path: a bar along the top (A teal, B yellow) and the letter; the split and the merge are a tick on the wire */
          const char s[2] = {(char)(br & ~32), 0};
          lcd_rect(tx + 2u, ty, 36, 3, (br & ~32) == 'A' ? UI_WIRE : UI_ACC);
          ft_box(tx + 4u, ty + 3u, 16, s, &FT_SM, fg, bg, 0);
      }
      if (PRESET.rt_split && px_routing_ok(&PRESET, PRESET.order)) {
          if (i == (int)PRESET.rt_split) lcd_rect(x, y + T_H / 2u - 9u, 2, 18, UI_TXT);
          if (i == (int)PRESET.rt_merge - 1) lcd_rect(x + T_W - 2u, y + T_H / 2u - 9u, 2, 18, UI_TXT);
      } }
    uc.tile_rt[i] = (uint8_t)ui_tile_branch(i);
    uc.tile_on[i] = (uint8_t)on; uc.tile_sel[i] = (uint8_t)sel; uc.tile_blk[i] = (uint8_t)b;
}
static void draw_tiles(int force)
{
    ui_order_fix();
    if (force) {                                       /* around the cells: the wire in, from the end of each row to the start of the next, and out after the last tile */
        const uint32_t r = T_X0 + 5u * T_W;
        for (uint32_t k = 0; k < T_ROWS; k++) {
            const uint32_t y = T_Y0 + k * (T_H + T_GAP), w = y + T_H / 2u, last = k + 1u == T_ROWS;
            lcd_rect(0, y, T_X0, T_H, UI_BG); lcd_rect(r, y, 240u - r, T_H, UI_BG);
            if (!last) lcd_rect(0, y + T_H, 240, T_GAP, UI_BG);
            if (k) { lcd_rect(2, y - T_GAP, 2, w + 2u - y + T_GAP, UI_WIRE); lcd_rect(4, w, 1, 2, UI_WIRE); } else lcd_rect(0, w, T_X0, 2, UI_WIRE);
            if (last) {
                const uint32_t n = PX_NBLK - 5u * k, x = T_X0 + n * T_W;    /* (the cells after the last block: the wire goes on) */
                if (n < 5u) { lcd_rect(x, y, r - x, T_H, UI_BG); lcd_rect(x, w, r - x, 2, UI_WIRE); }
                lcd_rect(r, w, 240u - r, 2, UI_WIRE);
            } else {
                lcd_rect(r, w, 3, 2, UI_WIRE); lcd_rect(r + 1u, w, 2, y + T_H - w, UI_WIRE); lcd_rect(2, y + T_H, r + 1u, 2, UI_WIRE);
            }
        }
    }
    for (int i = 0; i < PX_NBLK; i++) {
        int b = PRESET.order[i], on = ui_tile_on(i), sel = (b == (int)ui_blk && !ui_vsel_on());
        if (force || uc.tile_blk[i] != b || uc.tile_on[i] != on || uc.tile_sel[i] != sel || uc.tile_rt[i] != (uint8_t)ui_tile_branch(i)) draw_tile(i);
    }
}
static void draw_foot(int force)       /* the selected effect's type, and what PUSH does: "Hold: save" while the sound differs from its slot */
{
    const int b = (int)ui_blk, t = PRESET.type[b], mv = ui_mode == M_MOVE, d = !mv && !ui_shed && ui_dirty(), vs = !mv && ui_vsel_on();
    const uint32_t key = (uint32_t)b | (uint32_t)t << 4 | (uint32_t)mv << 12 | (uint32_t)d << 13 | (uint32_t)(PRESET.on[b] != 0) << 14 | (uint32_t)vs << 15 | (uint32_t)(PRESET.valve_on != 0) << 16;
    if (!force && key == uc.foot) return;
    uc.foot = key;
    char s[40] = "";
    if (mv) { b_str(s, "MOVING "); b_str(s, UI_BN[b]); } else b_str(s, vs ? "VALVE INPUT" : ui_type_label(b, t));
    ft_box(10, P_FOOT_Y, 140, s, &FT_SM, vs ? (PRESET.valve_on ? UI_TXT : UI_DIM) : PRESET.on[b] || mv ? BLK_COL[b] : UI_DIM, UI_BG, 0);
    ft_box(150, P_FOOT_Y, 80, mv ? "PUSH: DROP" : d ? "HOLD: SAVE" : "PUSH: EDIT", &FT_SM, d ? UI_ACC : UI_DIM, UI_BG, 2);
}
static void draw_play(int f)
{
    if (f) {                                           /* the background, drawn once, around the fixed boxes */
        lcd_rect(0, 0, 240, P_TOP, UI_BG); lcd_rect(0, P_TOP, ST_PX, 15, UI_BG);
        lcd_rect(ST_PX + ST_W, P_TOP, 88u - ST_PX - ST_W, 15, UI_BG); lcd_rect(138, P_TOP, 8, 15, UI_BG);
        lcd_rect(0, P_TOP + 15u, 240, T_Y0 - P_TOP - 15u, UI_BG);
        lcd_rect(0, T_Y1 + T_H, 240, P_NAME_Y - T_Y1 - T_H, UI_BG); lcd_rect(0, P_NAME_Y, 10, 240u - P_NAME_Y, UI_BG);
        lcd_rect(10, P_NAME_Y + 35u, 230, P_INFO_Y - P_NAME_Y - 35u, UI_BG);
        lcd_rect(10, P_INFO_Y + 15u, 230, P_FOOT_Y - P_INFO_Y - 15u, UI_BG);
        lcd_rect(230, P_FOOT_Y, 10, 15, UI_BG); lcd_rect(10, P_FOOT_Y + 15u, 230, 240u - P_FOOT_Y - 15u, UI_BG);
        ui_status_draw();
    }
    draw_status(f);
    draw_tiles(f);
    draw_name(f);
    draw_foot(f);
}
/* an overload while playing: what to do, how much it is, and the selected effect (the knob and the buttons work as on PLAY) */
static void draw_overload(void)
{
    const int b = (int)ui_blk;
    const uint32_t k[3] = {ui_blk, PRESET.type[b], PRESET.on[b]};
    if (!ui_page_due(SCR_OVERLOAD, ui_sum_str(ui_sum(2166136261u, k, sizeof k), uc.status))) return;
    char s[40] = "";
    ui_colors(C_ALERT, UI_TXT);
    ui_head("OVERLOAD", "EFFECTS ARE BYPASSED", 0, HD_NONE);
    ft_caps = 1; ui_line(65, 50, "SWITCH AN", &FT_HG, 0); ui_line(115, 50, "EFFECT OFF", &FT_HG, 0); ft_caps = 0;
    ui_line(165, 35, uc.status, &FT_LB, 0);
    b_str(s, UI_BN[b]); b_str(s, PRESET.on[b] ? " IS ON" : " IS OFF");
    lcd_rect(0, 200, 240, P_FOOT_Y - 200u, C_ALERT); lcd_rect(0, P_FOOT_Y, 12, 15, C_ALERT);
    ft_box(12, P_FOOT_Y, 136, s, &FT_SM, UI_TXT, C_ALERT, 0); ft_box(148, P_FOOT_Y, 80, "PUSH: EDIT", &FT_SM, UI_TXT, C_ALERT, 2);
    lcd_rect(228, P_FOOT_Y, 12, 15, C_ALERT); lcd_rect(0, P_FOOT_Y + 15u, 240, 240u - P_FOOT_Y - 15u, C_ALERT);
}

/* ===================================================== EDIT ======== */
static void draw_types(void)           /* the type is being changed: the effect's types */
{
    uint8_t list[64];
    uint32_t n = 0, at = 0;
    for (int q = 0; q < px_ntypes((int)ui_blk) && n < sizeof list; q++)
        if (ui_type_shown((int)ui_blk, q)) { if (q <= (int)PRESET.type[ui_blk]) at = n; list[n++] = (uint8_t)q; }
    if (ui_head(ui_block_name((int)ui_blk), "CHOOSE THE TYPE", 0, PRESET.on[ui_blk] ? HD_DOT : HD_NONE)) ui_status_draw();
    const uint32_t top = ui_rows(n, at);
    for (uint32_t i = 0; i < PG_ROWS && top + i < n; i++)
        ui_row(i, ui_type_label((int)ui_blk, list[top + i]), "", -1, top + i == at ? RW_SEL : RW_PLAIN, 0);
    ui_rows_end(n);
}
static void draw_edit(void)
{
    const px_preset_t *h = ui_fx_view();               /* (with what a footswitch changes) */
    const int b = (int)ui_blk, t = PRESET.type[b], on = h->on[b] != 0, np = ui_np(), item = (int)ui_item, pos = ui_pos_of(ui_blk);
    const int hp = ui_has_path(), pb = hp ? px_rt_branch_b(&PRESET, b) : 0;
    const int k[9] = {b, t, on, item, (int)ui_mode, pos, uc.status_kind, hp, pb};
    if (!ui_page_due(SCR_EDIT, ui_sum(ui_sum(2166136261u, k, sizeof k), h->p[b], PX_NPAR))) return;
    ui_colors(ui_page_bg(), ui_page_fg());
    if (ui_mode == M_EDIT && !item) { draw_types(); return; }
    char s[40] = "";
    if (uc.status_kind == UI_ST_BYPASS) b_str(s, "OVERLOAD: SWITCH OFF");
    else { char q[41]; ft_pretty(UI_BN[b], q); b_str(s, q); b_str(s, UI_DOT); b_num(s, (uint32_t)pos + 1u); b_str(s, " of "); b_num(s, PX_NBLK); }
    if (ui_head(ui_type_label(b, t), s, ui_mode == M_BLOCK && !item, item == 1 ? (on ? HD_ON : HD_OFF) : on ? HD_DOT : HD_NONE)) ui_status_draw();
    const uint32_t top = ui_rows((uint32_t)(np + hp), item >= 2 ? (uint32_t)item - 2u : 0u);   /* (6 rows with PATH: the page scrolls) */
    for (int i = 0; i < np; i++) {
        if ((uint32_t)i < top || (uint32_t)i >= top + PG_ROWS) continue;
        const int v = h->p[b][i] > 100u ? 100 : h->p[b][i];
        char x[16];
        if (!px_param_text(b, t, i, v, x)) num3(x, (uint32_t)v);   /* "+5TH", "440 MS"... */
        ui_row((uint32_t)i - top, px_param_name(b, t, i), x, v, item != i + 2 ? RW_PLAIN : ui_mode == M_EDIT ? RW_EDIT : RW_SEL, 0);
    }
    if (hp && (uint32_t)np >= top && (uint32_t)np < top + PG_ROWS) ui_row((uint32_t)np - top, "PATH", pb ? "B" : "A", -1, item != np + 2 ? RW_PLAIN : RW_SEL, 0);
    ui_rows_end((uint32_t)(np + hp) - top);
}

static void ui_page_header(const char *title)   /* the diagnostics: cleared, its title */
{
    lcd_rect(0, 0, 240, 240, UI_BG);
    ft_caps = 1; ft_box(12, 7, 228, title, &FT_MD, UI_TXT, UI_BG, 0); ft_caps = 0;
}
static void ui_hint(const char *s) { ft_box(0, F_Y, 240, s, &FT_SM, UI_DIM, UI_BG, 1); }   /* what the controls do, at its bottom */
/* ---- render: sends only what changed to the screen ---- */
/* Every list page works alike (VALVE, PATCH, SCENES, FOOTSWITCHES, MIDI, GLOBAL): the knob moves to a row, round the ends; PUSH opens it,
 * or edits it: the knob then changes it, PUSH keeps it and HOME puts it back. An effect's ON row switches at the PUSH, as on its page. */
#define UI_EDIT_HINT "Push: apply" UI_DOT "Home: cancel"
static uint32_t ui_row_step(uint32_t at, uint32_t n, int dd) { return (at + (dd > 0 ? 1u : n - 1u)) % n; }
static struct { uint8_t on, was, scene; uint32_t slot; } ve;   /* VALVE and PATCH: the row (ui_item) is being edited; what it was, and whose */
static uint8_t *ui_ve_val(void)        /* the selected row's value; 0: a row without one */
{
    if (ui_mode == M_PATCH) return ui_item ? 0 : &PRESET.patch_volume;
    return ui_item == 1u ? &PRESET.valve_drive : ui_item == 2u ? &PRESET.valve_level : 0;
}
static int ui_ve_on(void) { return ve.on && ui_ve_val(); }
static void ui_ve_open(uint32_t mode, uint32_t row) { ui_mode = mode; ui_item = row; ve.on = 0; }
static int ui_ve_st(uint32_t row) { return row != ui_item ? RW_PLAIN : ui_ve_on() ? RW_EDIT : RW_SEL; }
static void ui_ve_turn(int dd, int fast)
{
    if (!ui_ve_on()) { ui_item = ui_row_step(ui_item, ui_mode == M_PATCH ? 4u : 3u, dd); return; }
    const int sw = fx_take(ui_mode == M_PATCH ? FX_VOL : ui_item == 1u ? FX_VDRIVE : FX_VLEVEL);
    const int max = ui_mode == M_VALVE && ui_item == 2u ? (int)PX_VALVE_LEVEL_MAX : 100, v = (sw < 0 ? (int)*ui_ve_val() : sw) + dd * (fast ? 5 : 1);
    *ui_ve_val() = (uint8_t)(v < 0 ? 0 : v > max ? max : v);
}
static int ui_ve_cancel(void)          /* HOME: 1: an edit was ended (put back, unless another preset or scene came meanwhile) */
{
    if (!ui_ve_on()) return 0;
    if (ve.slot == cur_preset && ve.scene == (uint8_t)ui_scene) *ui_ve_val() = ve.was;
    ve.on = 0;
    return 1;
}
static void ui_valve_draw(void)
{
    const px_preset_t *h = ui_fx_view();
    const uint32_t k[5] = {h->valve_on, h->valve_drive, h->valve_level, ui_item, (uint32_t)ui_ve_on()};
    if (!ui_page_due(SCR_VALVE, ui_sum(2166136261u, k, sizeof k))) return;
    char drive[16] = "", level[16] = "";
    b_num(drive, (unsigned)px_valve_drive_db(h->valve_drive));
    b_str(drive, " DB");
    global_db(level, (int)h->valve_level - (int)PX_VALVE_LEVEL_UNITY);
    ui_colors(UI_PAPER, C_INK);
    ui_head("VALVE", ui_ve_on() ? UI_EDIT_HINT : ui_item ? "Push: edit" UI_DOT "FX: next" : "Push: on / off" UI_DOT "FX: next", 0, h->valve_on ? HD_DOT : HD_NONE);
    ui_rows(3, 0);
    ui_row(0, "VALVE", h->valve_on ? "ON" : "OFF", -1, ui_ve_st(0), 0);
    ui_row(1, "DRIVE", drive, h->valve_drive, ui_ve_st(1), 0);
    ui_row(2, "LEVEL", level, (int)h->valve_level * 100 / (int)PX_VALVE_LEVEL_MAX, ui_ve_st(2), 0);
    ui_rows_end(3);
}
static void ui_patch_draw(void)
{
    const px_preset_t *h = ui_fx_view();
    const uint32_t k[4] = {h->patch_volume, cur_preset, ui_item, (uint32_t)ui_ve_on()};
    if (!ui_page_due(SCR_PATCH, ui_sum_str(ui_sum(2166136261u, k, sizeof k), PRESET.name))) return;
    char value[16] = "", s[32], q[41];
    ui_db_tenths(value, ((int)h->patch_volume - 50) * 3);
    b_str(value, " DB");
    num2(s, cur_preset + 1u); b_str(s, "  "); b_str(s, ft_pretty(PRESET.name, q));
    ui_colors(UI_PAPER, C_INK);
    ui_head("PATCH", ui_ve_on() ? UI_EDIT_HINT : s, 0, HD_NONE);
    ui_rows(4, ui_item);
    ui_row(0, "VOLUME", value, h->patch_volume, ui_ve_st(0), 0);
    ui_row(1, "SCENES", ">", -1, ui_ve_st(1), 0);
    ui_row(2, "FOOTSWITCHES", ">", -1, ui_ve_st(2), 0);
    ui_row(3, "PATHS", PRESET.rt_split ? "ON >" : "OFF >", -1, ui_ve_st(3), 0);
    ui_rows_end(4);
}
enum { SC_ENABLE, SC_ACTIVE, SC_NAME, SC_COPY, SC_DEFAULT, SC_SWITCHES, SC_COUNT, SC_ROWS };
static struct {
    uint8_t row, editing, value, cursor, source;
    char name[PX_SCENE_NAME];
} sc;

static void ui_scenes_open(void)
{
    memset(&sc, 0, sizeof sc);
    ui_mode = M_SCENES;
}

static void ui_scenes_draw(void)
{
    const uint32_t k[7] = {ui_scene_revision, sc.row, sc.editing, sc.value, sc.cursor, ui_scene, (uint32_t)ui_fs_mode()};
    if (!ui_page_due(SCR_SCENES, ui_sum(ui_sum(2166136261u, k, sizeof k), sc.name, sizeof sc.name))) return;
    static const char *const labels[SC_ROWS] = {"SCENES", "ACTIVE", "NAME", "COPY TO", "DEFAULT", "FOOTSWITCHES", "SCENE COUNT"};
    ui_colors(UI_PAPER, C_INK);
    ui_head("SCENES", !sc.editing ? "Push: edit" UI_DOT "Hold: save" : sc.row == SC_NAME ? "Push: next" UI_DOT "FX: done"
                                  : UI_EDIT_HINT, 0, ui_scene_start ? HD_DOT : HD_NONE);
    const uint32_t n = ui_scene_start ? SC_ROWS : 1u, top = ui_rows(n, sc.row);
    for (uint32_t i = 0; i < PG_ROWS && top + i < n; i++) {
        const uint32_t row = top + i;
        const int selected = row == sc.row, editing = selected && sc.editing;
        const char *value = "";
        char letter[2] = {0};
        uint32_t salt = 0;
        switch (row) {
        case SC_ENABLE: value = (editing ? sc.value : ui_scene_start) ? "ON" : "OFF"; break;
        case SC_COUNT: { const unsigned value_n = (editing ? sc.value : ui_scene_count) ; value = value_n == 2u ? "2 (A/B)" : value_n == 3u ? "3 (A/B/C)" : "4 (A/B/C/D)"; break; }
        case SC_ACTIVE: letter[0] = (char)('A' + (editing ? sc.value : ui_scene)); value = letter; break;
        case SC_NAME: if (!editing) value = ui_scene_names[ui_scene]; else salt = ui_sum(2166136261u + sc.cursor, sc.name, sizeof sc.name) | 1u; break;
        case SC_COPY: if (editing) letter[0] = (char)('A' + sc.value); value = letter; break;
        case SC_DEFAULT: letter[0] = (char)('A' + (editing ? sc.value : ui_scene_start - 1u)); value = letter; break;
        case SC_SWITCHES: value = (editing ? sc.value : ui_scene_mode) ? "SCENE" : ui_stomp ? "STOMP" : "PATCH"; break;
        }
        if (ui_row(i, labels[row], value, -1, editing ? RW_EDIT : selected ? RW_SEL : RW_PLAIN, salt) && salt)
            for (uint32_t c = 0; c < PX_SCENE_NAME - 1u; c++) {   /* its letters, the one the knob turns in a box */
                const char ch[2] = {sc.name[c] == ' ' ? '_' : sc.name[c], 0};
                const int at = c == sc.cursor;
                ft_caps = 1; ft_box(228u - (PX_SCENE_NAME - 1u - c) * 14u, PG_Y0 + i * PG_H + 6u, 14, ch, &FT_MD, at ? C_INK : UI_TXT, at ? UI_TXT : C_INK, 1); ft_caps = 0;
            }
    }
    ui_rows_end(n);
}

static void ui_scenes_turn(int delta, int fast)
{
    const unsigned count = ui_scene_start ? SC_ROWS : 1u;
    const unsigned direction = delta > 0 ? 1u : count - 1u;
    if (!sc.editing) sc.row = (sc.row + direction) % count;
    else if (sc.row == SC_NAME) {
        const int step = fast ? 5 : 1;
        const int ch = sc.name[sc.cursor] - ' ';
        sc.name[sc.cursor] = (char)(' ' + (ch + 95 + delta * step) % 95);
    } else if (sc.row == SC_COUNT) sc.value = (uint8_t)(2u + ui_row_step(sc.value - 2u, PX_SCENES - 1u, delta));   /* 2, 3, 4 */
    else if (sc.row == SC_ENABLE || sc.row == SC_SWITCHES) sc.value ^= 1u;
    else {
        const unsigned step = delta > 0 ? 1u : ui_scene_count - 1u;
        do { sc.value = (sc.value + step) % ui_scene_count; } while (sc.row == SC_COPY && sc.value == ui_scene);
    }
}

static void ui_scenes_name_done(void)
{
    unsigned len = PX_SCENE_NAME - 1u;
    while (len && sc.name[len - 1u] == ' ') len--;
    sc.name[len] = 0;
    ui_scene_name(sc.source, sc.name);
    sc.editing = 0;
}

static void ui_scenes_push(void)
{
    if (!sc.editing) {
        if (sc.row != SC_ENABLE && !ui_scene_start) return;
        sc.editing = 1;
        switch (sc.row) {
        case SC_COUNT: sc.value = ui_scene_count; break;
        case SC_ENABLE: sc.value = !ui_scene_start; break;
        case SC_ACTIVE: sc.value = ui_scene; break;
        case SC_NAME: {
            const char *name = ui_scene_names[ui_scene];
            unsigned i = 0;
            for (; i < PX_SCENE_NAME - 1u && name[i]; i++) sc.name[i] = name[i];
            for (; i < PX_SCENE_NAME - 1u; i++) sc.name[i] = ' ';
            sc.cursor = 0; sc.source = ui_scene;
            break;
        }
        case SC_COPY: sc.value = (ui_scene + 1u) % ui_scene_count; break;
        case SC_DEFAULT: sc.value = ui_scene_start - 1u; break;
        case SC_SWITCHES: sc.value = !ui_scene_mode; break;
        }
        return;
    }
    if (sc.row == SC_NAME) {
        if (sc.cursor == PX_SCENE_NAME - 2u) ui_scenes_name_done();
        else sc.cursor++;
        return;
    }
    if ((sc.row == SC_ACTIVE || sc.row == SC_DEFAULT || sc.row == SC_COPY) && sc.value >= ui_scene_count) {
        sc.editing = 0;
        return;
    }
    switch (sc.row) {
    case SC_COUNT: ui_scene_set_count(sc.value); break;
    case SC_ENABLE: ui_scene_enable(sc.value); break;
    case SC_ACTIVE: ui_scene_select(sc.value); break;
    case SC_COPY: ui_scene_copy(sc.value); break;
    case SC_DEFAULT: ui_scene_default(sc.value); break;
    case SC_SWITCHES: ui_scene_switches(sc.value); break;
    }
    sc.editing = 0;
}

static struct { uint8_t row, editing, action, sub, srow, fs, fx[4], load; } uf;   /* sub: a footswitch's own page (1 left, 2 right), its row; fs, fx: what HOME puts back, unless another preset was loaded (load) */
static const uint8_t UI_GA_OPTIONS[] = {
    UI_GA_NEXT, UI_GA_PREV, UI_GA_TUNER, UI_GA_MODE, UI_GA_NONE, UI_GA_BYP, PX_VALVE_ACTION, UI_GA_SWAP, UI_GA_PA, UI_GA_PB,
    PX_B_GATE, PX_B_BST, PX_B_COMP, PX_B_PITCH, PX_B_SYN, PX_B_FILTER, PX_B_DRIVE, PX_B_SFX, PX_B_EQ, PX_B_MOD,
    PX_ACT_NEW(PX_B_AMP), PX_ACT_NEW(PX_B_CAB), PX_ACT_NEW(PX_B_DELAY), PX_ACT_NEW(PX_B_REVERB),
    UI_GA_DEFAULT
};

static const char *ui_ga_name(uint8_t action, unsigned row)
{
    if (px_act_block(action) >= 0) return px_block_label(px_act_block(action));
    switch (action) {
    case PX_VALVE_ACTION: return "VALVE";
    case UI_GA_BYP: return "BYPASS";
    case UI_GA_PA: return "PATH A";
    case UI_GA_PB: return "PATH B";
    case UI_GA_SWAP: return "A/B SWAP";
    case UI_GA_NEXT: return "NEXT PATCH";
    case UI_GA_PREV: return "PREV PATCH";
    case UI_GA_TUNER: return "TUNER";
    case UI_GA_MODE: return "SWITCH MODE";
    case UI_GA_DEFAULT: return row & 1u ? "OFF" : "DEFAULT";
    default: return "OFF";
    }
}

/* ---- PATHS: parallel routing on the unit (the patch page's fourth row). ROUTING on / off; A and B level; where the split and the merge are ---- */
enum { UP_ON, UP_A, UP_B, UP_SPLIT, UP_MERGE, UP_ROWS };
static struct { uint8_t row, editing, was; } up;
static uint8_t up_mem[6], up_mem_ok;    /* the layout of the last time routing was on (rt_split, rt_merge, rt_ga, rt_gb, rt_b0, rt_b1): it comes back with ROUTING ON */
static void ui_paths_open(void) { memset(&up, 0, sizeof up); ui_mode = M_PATHS; }
static int up_gate(void) { for (int i = 0; i < PX_NBLK; i++) if (PRESET.order[i] == PX_B_GATE) return i; return 0; }
static void up_routing(int on)
{
    if (!on) {
        if (PRESET.rt_split) {
            up_mem[0] = PRESET.rt_split; up_mem[1] = PRESET.rt_merge; up_mem[2] = PRESET.rt_ga; up_mem[3] = PRESET.rt_gb; up_mem[4] = PRESET.rt_b0; up_mem[5] = PRESET.rt_b1; up_mem_ok = 1;
        }
        PRESET.rt_split = PRESET.rt_merge = 0; PRESET.rt_ga = PRESET.rt_gb = PX_RT_UNITY; PRESET.rt_b0 = PRESET.rt_b1 = 0; ui_pmute = 0;
        return;
    }
    ui_order_fix();
    const int s = up_gate() + 1;
    if (s >= PX_NBLK) return;                          /* the gate is last: no room for a split after it */
    PRESET.rt_split = (uint8_t)s; PRESET.rt_merge = PX_NBLK; PRESET.rt_ga = PRESET.rt_gb = PX_RT_UNITY; PRESET.rt_b0 = PRESET.rt_b1 = 0;
    if (up_mem_ok) {
        const px_preset_t keep = PRESET;
        PRESET.rt_split = up_mem[0]; PRESET.rt_merge = up_mem[1]; PRESET.rt_ga = up_mem[2]; PRESET.rt_gb = up_mem[3]; PRESET.rt_b0 = up_mem[4]; PRESET.rt_b1 = up_mem[5];
        if (!px_routing_ok(&PRESET, PRESET.order)) PRESET = keep;
    }
}
static int up_n(void) { return PRESET.rt_split ? UP_ROWS : 1; }
static uint8_t *up_val(void) { return up.row == UP_A ? &PRESET.rt_ga : up.row == UP_B ? &PRESET.rt_gb : up.row == UP_SPLIT ? &PRESET.rt_split : up.row == UP_MERGE ? &PRESET.rt_merge : 0; }
static void up_level(char *s, unsigned v)         /* a path's level as a gain in dB (80 is 0 dB, 100 is +6 dB) */
{
    if (!v) { b_str(s, "OFF"); return; }
    const float g = v <= PX_RT_UNITY ? (float)v / (float)PX_RT_UNITY : 1.0f + (float)((int)v - (int)PX_RT_UNITY) / 20.0f, t = 86.8589f * logf(g);
    ui_db_tenths(s, (int)(t < 0.0f ? t - 0.5f : t + 0.5f));
    b_str(s, " DB");
}
static void up_turn(int dd, int fast)
{
    if (!up.editing) { up.row = (uint8_t)ui_row_step(up.row, (uint32_t)up_n(), dd); return; }
    int v = (int)*up_val() + dd * (up.row <= UP_B && fast ? 5 : 1), lo = 0, hi = 100;
    if (up.row == UP_SPLIT) { lo = up_gate() + 1; hi = (int)PRESET.rt_merge - 1; }
    if (up.row == UP_MERGE) { lo = (int)PRESET.rt_split + 1; hi = PX_NBLK; }
    *up_val() = (uint8_t)(v < lo ? lo : v > hi ? hi : v);
}
static void up_draw(void)
{
    const uint32_t k[9] = {PRESET.rt_split, PRESET.rt_merge, PRESET.rt_ga, PRESET.rt_gb, up.row, up.editing, PRESET.order[0] | PRESET.order[up_gate()] << 8, (uint32_t)up_gate(), PRESET.rt_b0 | PRESET.rt_b1 << 8};
    if (!ui_page_due(SCR_PATHS, ui_sum(2166136261u, k, sizeof k))) return;
    char a[16] = "", b[16] = "", sp[24] = "AFTER ", mg[24] = "";
    ui_order_fix();
    ui_colors(UI_PAPER, C_INK);
    ui_head("PATHS", up.editing ? UI_EDIT_HINT : up.row ? "Push: edit" UI_DOT "FX: next" : "Push: on / off" UI_DOT "FX: next", 0, PRESET.rt_split ? HD_DOT : HD_NONE);
    ui_rows((uint32_t)up_n(), up.row);
    ui_row(UP_ON, "ROUTING", PRESET.rt_split ? "ON" : "OFF", -1, up.row != UP_ON ? RW_PLAIN : RW_SEL, 0);
    if (PRESET.rt_split) {
        up_level(a, PRESET.rt_ga); up_level(b, PRESET.rt_gb);
        b_str(sp, px_block_label(PRESET.order[PRESET.rt_split - 1u]));
        b_str(mg, "BEFORE "); b_str(mg, PRESET.rt_merge < PX_NBLK ? px_block_label(PRESET.order[PRESET.rt_merge]) : "END");
        ui_row(UP_A, "PATH A", a, PRESET.rt_ga, up.row != UP_A ? RW_PLAIN : up.editing ? RW_EDIT : RW_SEL, 0);
        ui_row(UP_B, "PATH B", b, PRESET.rt_gb, up.row != UP_B ? RW_PLAIN : up.editing ? RW_EDIT : RW_SEL, 0);
        ui_row(UP_SPLIT, "SPLIT", sp, -1, up.row != UP_SPLIT ? RW_PLAIN : up.editing ? RW_EDIT : RW_SEL, 0);
        ui_row(UP_MERGE, "MERGE", mg, -1, up.row != UP_MERGE ? RW_PLAIN : up.editing ? RW_EDIT : RW_SEL, 0);
    }
    ui_rows_end((uint32_t)up_n());
}
static void ui_foot_open(void)
{
    memset(&uf, 0, sizeof uf);
    ui_mode = M_FOOTSWITCH;
}

/* LEFT PRESS and RIGHT PRESS (rows 0 and 1; the gestures follow, 2 .. 5) open a page of their own: what the press controls in STOMP mode, which of its settings,
 * the value it changes to, LATCH or MOMENTARY. The knob changes the assignment at once; HOME puts it back */
enum { UF_CONTROL, UF_SETTING, UF_VALUE, UF_ACTION };
enum { UFG_VALVE = PX_NBLK, UFG_VOL, UFG_BYP, UFG_PA, UFG_PB, UFG_SCENE, UFG_NONE = UFG_SCENE + PX_SCENES };
static unsigned uf_group(unsigned c)   /* CONTROL: a block, Valve, the volume ... */
{
    if (fx_blk(c) >= 0) return (unsigned)fx_blk(c);
    if (c <= FX_VON) return UFG_VALVE;
    if (fx_scene(c) >= 0) return UFG_SCENE + (unsigned)fx_scene(c);
    return c < FX_N ? UFG_VOL + c - FX_VOL : UFG_NONE;
}
static unsigned uf_nset(unsigned g) { return g < PX_NBLK ? 1u + (unsigned)px_nparams((int)g, PRESET.type[g]) : g == UFG_VALVE ? 3u : 1u; }
static unsigned uf_code(unsigned g, unsigned n)   /* setting n of a group: ON / OFF first */
{
    if (g < PX_NBLK) return n ? fx_set_of(g, n - 1u) : fx_on_of(g);
    if (g == UFG_VALVE) return n ? FX_VDRIVE + n - 1u : FX_VON;
    return g < UFG_SCENE ? FX_VOL + g - UFG_VOL : g < UFG_NONE ? fx_scene_code(g - UFG_SCENE) : FX_NONE;
}
static unsigned uf_rows(uint8_t *row)  /* the page's rows as it stands */
{
    int mom; unsigned v, n = 0;
    const unsigned c = ui_sw_view(uf.sub - 1, &mom, &v), g = uf_group(c);
    row[n++] = UF_CONTROL;
    if (g <= UFG_VALVE) row[n++] = UF_SETTING;
    if (c < FX_N && fx_max(c) > 1u) row[n++] = UF_VALUE;
    if (c < FX_N) row[n++] = UF_ACTION;
    return n;
}
static void uf_pick(unsigned c)        /* another control: its value starts away from the one the preset has */
{
    int mom; unsigned v;
    const unsigned was = ui_sw_view(uf.sub - 1, &mom, &v);
    if (was >= FX_N) mom = 0;
    v = c < FX_N && fx_max(c) > 1u && 2u * *fx_ref(&PRESET, c) <= fx_max(c) ? fx_max(c) : 0u;
    ui_sw_set(uf.sub - 1, c, mom, v);
}
static void uf_turn(int dd, int fast)
{
    uint8_t row[4]; int mom; unsigned v;
    const unsigned n = uf_rows(row), c = ui_sw_view(uf.sub - 1, &mom, &v), g = uf_group(c);
    if (!uf.editing) { uf.srow = (uint8_t)ui_row_step(uf.srow, n, dd); return; }
    if (row[uf.srow] == UF_CONTROL) {
        static const uint8_t STEP[] = {UFG_NONE, PX_B_GATE, PX_B_BST, PX_B_COMP, PX_B_PITCH, PX_B_SYN, PX_B_FILTER, PX_B_DRIVE, PX_B_SFX, PX_B_EQ, PX_B_MOD, PX_B_AMP, PX_B_CAB, PX_B_DELAY, PX_B_REVERB,
                                       UFG_VALVE, UFG_VOL, UFG_BYP, UFG_PA, UFG_PB, UFG_SCENE, UFG_SCENE + 1, UFG_SCENE + 2, UFG_SCENE + 3};
        const unsigned m = sizeof STEP - PX_SCENES + (ui_scene_start ? ui_scene_count : 0u);
        unsigned k = 0;
        while (k < m && STEP[k] != g) k++;
        uf_pick(uf_code(STEP[ui_row_step(k < m ? k : 0u, m, dd)], 0));
    } else if (row[uf.srow] == UF_SETTING) {
        unsigned k = 0;
        const unsigned m = uf_nset(g);
        while (k < m && uf_code(g, k) != c) k++;
        uf_pick(uf_code(g, ui_row_step(k < m ? k : 0u, m, dd)));
    } else if (row[uf.srow] == UF_VALUE) {
        const int to = (int)v + dd * (fast ? 5 : 1), max = (int)fx_max(c);
        ui_sw_set(uf.sub - 1, c, mom, (unsigned)(to < 0 ? 0 : to > max ? max : to));
    } else ui_sw_set(uf.sub - 1, c, !mom, v);
}
static void uf_draw(void)
{
    uint8_t row[4]; int mom; unsigned v;
    const unsigned n = uf_rows(row), c = ui_sw_view(uf.sub - 1, &mom, &v), g = uf_group(c);
    if (uf.srow >= n) uf.srow = (uint8_t)(n - 1u);
    const uint32_t k[8] = {uf.sub, uf.srow, uf.editing, c, (uint32_t)mom, v, g < PX_NBLK ? PRESET.type[g] : 0u, (uint32_t)ui_stomp};
    if (!ui_page_due(SCR_FOOT, ui_sum(2166136261u, k, sizeof k))) return;
    ui_colors(UI_PAPER, C_INK);
    ui_head(uf.sub == 1u ? "LEFT PRESS" : "RIGHT PRESS", uf.editing ? UI_EDIT_HINT : "Push: edit" UI_DOT "Home: back", 0, HD_NONE);
    ui_rows(n, uf.srow);
    for (unsigned i = 0; i < n; i++) {
        char t[16] = ""; int bar = -1;
        const char *label = "CONTROL", *value = t;
        if (row[i] == UF_CONTROL) {
            char l[2] = {(char)('A' + g - UFG_SCENE), 0};
            if (g < PX_NBLK) value = px_block_label((int)g);
            else if (g == UFG_VOL) value = "VOLUME";
            else if (g >= UFG_SCENE && g < UFG_NONE) { b_str(t, "SCENE "); b_str(t, l); }
            else value = c == FX_NONE ? "NOTHING" : ui_sw_name(g == UFG_VALVE ? PX_VALVE_ACTION : c == FX_BYP ? UI_FS_BYP : c == FX_PA ? UI_FS_PA : c == FX_PB ? UI_FS_PB : UI_FS_WHAMMY);
        } else if (row[i] == UF_SETTING) {
            label = "SETTING";
            value = fx_max(c) == 1u ? "ON / OFF" : fx_par(c) >= 0 ? fx_setting_name(c) : c == FX_VDRIVE ? "DRIVE" : "LEVEL";
        } else if (row[i] == UF_VALUE) {
            label = "CHANGE TO"; fx_text(t, c, v); bar = (int)(v * 100u / fx_max(c));
        } else { label = "ACTION"; value = mom ? "MOMENTARY" : "LATCH"; }
        ui_row(i, label, value, bar, i != uf.srow ? RW_PLAIN : uf.editing ? RW_EDIT : RW_SEL, 0);
    }
    ui_rows_end(n);
    if (n < 5u) ui_line(PG_Y0 + 4u * PG_H, PG_H, ui_stomp ? "" : "WORKS IN STOMP MODE (HOME + CAB)", &FT_SM, 0);
}

#define UF_ROWS 6u
static void ui_foot_draw(void)
{
    if (uf.sub) { uf_draw(); return; }
    const uint32_t k[7] = {ui_sum(2166136261u, ui_gs, 4), ui_sum(2166136261u, ui_fx, 4), ui_fs, uf.row, uf.editing, uf.action, ui_sum(2166136261u, PRESET.type, sizeof PRESET.type)};
    if (!ui_page_due(SCR_FOOT, ui_sum(2166136261u, k, sizeof k))) return;
    static const char *const labels[] = {"LEFT", "RIGHT", "LEFT DOUBLE", "LEFT HOLD", "RIGHT DOUBLE", "RIGHT HOLD"};
    ui_colors(UI_PAPER, C_INK);
    ui_head("FOOTSWITCHES", uf.editing ? UI_EDIT_HINT : uf.row < 2u ? "Push: open" UI_DOT "In Stomp mode" : uf.row & 1u ? "Push: edit" UI_DOT "Hold: save" : "Push: edit" UI_DOT "Default: next patch", 0, HD_NONE);
    const unsigned top = ui_rows(UF_ROWS, uf.row);
    for (unsigned row = top; row < top + PG_ROWS; row++) {
        const int editing = row == uf.row && uf.editing;
        char t[UI_INFO] = "";
        if (row < 2u) { ui_sw_text(t, (int)row); b_str(t, " >"); }
        ui_row(row - top, labels[row], row < 2u ? t : ui_ga_name(editing ? uf.action : ui_gs[row - 2u], row), -1, editing ? RW_EDIT : row == uf.row ? RW_SEL : RW_PLAIN, 0);
    }
}

static void ui_foot_turn(int delta, int fast)
{
    if (uf.sub) { uf_turn(delta, fast); return; }
    if (!uf.editing) {
        uf.row = (uint8_t)ui_row_step(uf.row, UF_ROWS, delta);
        return;
    }
    /* A hold has no factory action. Show one OFF choice for it. */
    unsigned count = sizeof UI_GA_OPTIONS - (uf.row & 1u);
    unsigned i = 0;
    while (i < count && UI_GA_OPTIONS[i] != uf.action) i++;
    if (i == count) i = 0;
    uf.action = UI_GA_OPTIONS[(i + (delta > 0 ? 1u : count - 1u)) % count];
}

/* BYPASS engaged (STOMP mode, a footswitch or gesture): the whole play screen says so, so it can't be missed on stage. */
static int ui_byp_screen(void) { return ui_mode == M_CHAIN && ui_byp; }   /* (any footswitch mode: a gesture can engage it in SCENE and PATCH too) */
static void ui_byp_draw(void)
{
    const uint32_t k[6] = {cur_preset, ui_fs, (uint32_t)ui_fs_mode(), ui_scene, ui_fx[0] | (uint32_t)ui_fx[2] << 8, ui_sum(2166136261u, PRESET.type, sizeof PRESET.type)};
    if (!ui_page_due(SCR_BYPASS, ui_sum_str(ui_sum(2166136261u, k, sizeof k), PRESET.name))) return;
    char t[UI_INFO], q[41];
    ui_colors(C_ALERT, UI_TXT);
    ui_head("BYPASSED", "THE GUITAR PLAYS DRY", 0, HD_NONE);
    num2(t, cur_preset + 1u);
    ui_line(65, 95, t, &FT_XL, 0);
    ui_line(160, 45, ft_pretty(PRESET.name, q), ft_width(&FT_NM, PRESET.name) <= 216u ? &FT_NM : &FT_MD, 0);
    t[0] = 0;
    if (ui_stomp) ui_sw_line(t);
    else if (ui_scene_mode) { b_str(t, "SCENE "); char s[2] = {(char)('A' + ui_scene), 0}; b_str(t, s); }
    else b_str(t, "PATCH MODE");
    ui_line(205, 35, t, &FT_SM, 0);
}
static void ui_render(void)
{
    if (ui_msg) return;                /* a timed message holds the screen (ui_msg_hold) */
    if (ui_byp_screen()) { ui_byp_draw(); return; }
    switch (ui_mode) {
    case M_TUNER: case M_DIAG: return;                 /* (the main loop draws them every 100 ms: tuner_draw, diag_draw) */
    case M_SAVE: save_draw(); return;
    case M_MIDI: midi_draw(); return;
    case M_LIST: list_draw(); return;
    case M_PATCH: ui_patch_draw(); return;
    case M_FOOTSWITCH: ui_foot_draw(); return;
    case M_PATHS: up_draw(); return;
    case M_VALVE: ui_valve_draw(); return;
    case M_GLOBAL: global_draw(); return;
    case M_SCENES:
        if (!ui_scene_start && sc.row != SC_ENABLE) sc.row = sc.editing = 0;
        ui_scenes_draw();
        return;
    }
    if (UI_PAGE) { draw_edit(); return; }
    if (uc.status_kind == UI_ST_BYPASS && ui_mode == M_CHAIN) { draw_overload(); return; }
    const int f = uc.full || uc.screen != SCR_PLAY;
    uc.screen = SCR_PLAY; uc.full = 0;
    draw_play(f);
}

/* ---- actions ---- */
static void ui_enter_block(uint32_t b)
{
    ui_blk = b; ui_vsel = 0; ui_mode = M_BLOCK; ui_item = 0;
}
static uint8_t mv_orig[PX_NBLK];            /* the order before the move (HOME puts it back) */
static void ui_move_start(void)
{
    ui_order_fix();
    for (int i = 0; i < PX_NBLK; i++) mv_orig[i] = PRESET.order[i];
    ui_mode = M_MOVE;
}
static void ui_move_drop(void) { ui_mode = M_CHAIN; }
static void ui_move_cancel(void) { for (int i = 0; i < PX_NBLK; i++) PRESET.order[i] = mv_orig[i]; ui_mode = M_CHAIN; }
static void ui_knob(int dd, int fast)
{
    if (ui_mode == M_CHAIN) {                          /* along the chain, in the preset's order */
        ui_order_fix();
        ui_blk = PRESET.order[(ui_pos_of(ui_blk) + PX_NBLK + dd) % PX_NBLK];
    } else if (ui_mode == M_MOVE) {                    /* the grabbed block swaps with its neighbour */
        int i = ui_pos_of(ui_blk), j = i + (dd > 0 ? 1 : -1);
        if (j >= 0 && j < PX_NBLK) { uint8_t t = PRESET.order[i]; PRESET.order[i] = PRESET.order[j]; PRESET.order[j] = t; }
    } else if (ui_mode == M_BLOCK) {                   /* v42: in the order drawn: ON (item 1) at the top, MODEL, the settings */
        int n = ui_nitems(), p;
        if (ui_item >= (uint32_t)n) ui_item = 0;
        p = ui_item < 2u ? 1 - (int)ui_item : (int)ui_item;
        p = (p + n + dd) % n;
        ui_item = (uint32_t)(p < 2 ? 1 - p : p);
    } else if (ui_mode == M_EDIT) {
        if (ui_item == 0u) {
            int nt = px_ntypes((int)ui_blk);
            int type = PRESET.type[ui_blk];
            do { type = (type + nt + dd) % nt; } while (!ui_type_shown((int)ui_blk, type));
            const int frz = px_type_made((int)ui_blk, PRESET.type[ui_blk]);
            if (frz) ui_frozen = PRESET.p[ui_blk][PX_FRZ_K];
            if (PRESET.type[ui_blk] != (uint8_t)type) px_type_defaults((int)ui_blk, type, PRESET.p[ui_blk]);   /* v76: a new type starts at its own settings */
            PRESET.type[ui_blk] = (uint8_t)type;
            if (px_type_made((int)ui_blk, type)) PRESET.p[ui_blk][PX_FRZ_K] = ui_frozen;
        } else if (ui_item >= 2u) {
            int k = (int)ui_item - 2;
            const int sw = fx_take(fx_set_of(ui_blk, (unsigned)k));   /* (on from the value shown) */
            int v = (sw < 0 ? PRESET.p[ui_blk][k] : sw) + dd * (fast ? 5 : 1);
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            PRESET.p[ui_blk][k] = (uint8_t)v;
        }
    }
}
static void ui_push(void)
{
    if (ui_mode == M_PATCH || ui_mode == M_VALVE) {
        if (ui_ve_on()) ve.on = 0;
        else if (ui_ve_val()) { ve.on = 1; ve.was = *ui_ve_val(); ve.slot = cur_preset; ve.scene = (uint8_t)ui_scene; }
        else if (ui_mode == M_VALVE) { const int sw = fx_take(FX_VON); PRESET.valve_on = !(sw < 0 ? PRESET.valve_on : sw); }   /* (away from what is shown) */
        else if (ui_item == 1u) ui_scenes_open();
        else if (ui_item == 3u) ui_paths_open();
        else ui_foot_open();
        return;
    }
    if (ui_mode == M_MOVE) { ui_move_drop(); return; }
    if (ui_mode == M_CHAIN && ui_vsel_on()) { ui_ve_open(M_VALVE, 0); return; }
    if (ui_mode == M_CHAIN) { ui_mode = M_BLOCK; ui_item = 0; }
    else if (ui_mode == M_BLOCK) {
        if (ui_item == 1u) { const int sw = fx_take(fx_on_of(ui_blk)); PRESET.on[ui_blk] = !(sw < 0 ? PRESET.on[ui_blk] : sw); }
        else if (ui_has_path() && ui_item == (uint32_t)(2 + ui_np())) {      /* PATH: A <-> B */
            if (ui_blk < 7u) PRESET.rt_b0 ^= (uint8_t)(1u << ui_blk); else PRESET.rt_b1 ^= (uint8_t)(1u << (ui_blk - 7u));
        } else ui_mode = M_EDIT;
    } else ui_mode = M_BLOCK;
}
static void ui_home(void) { if (ui_mode == M_MOVE) ui_move_cancel(); ui_mode = M_CHAIN; ui_item = 0; }

/* ===================================================== save page ======== */
/* hold PUSH: SAVE. KNOB picks the slot (01..52, then "FACTORY": this slot back to its factory preset), PUSH saves,
 * HOME cancels. Saving to another slot copies the sound there and moves to it. */
#define SV_FACTORY 52u
static void ui_page_close(void) { ui_mode = M_CHAIN; ui_item = 0; ui_page_redraw(); }   /* back to PLAY, drawn whole */
static uint32_t sv_dest;
static void save_open(void) { ui_mode = M_SAVE; sv_dest = cur_preset; uc.screen = -1; }
static void save_draw(void)
{
    const uint32_t k[3] = {sv_dest, cur_preset, st_gen};
    if (!ui_page_due(SCR_SAVE, ui_sum(2166136261u, k, sizeof k))) return;
    char b[4], r[40] = "THIS PRESET", q[41];
    const int restore = sv_dest == SV_FACTORY, can = !restore || st_saved(cur_preset);   /* (v42: nothing to restore: PUSH does nothing) */
    const int copy = !restore && sv_dest != cur_preset;
    ui_colors(UI_PAPER, C_INK);
    ui_head(restore ? "RESTORE" : "SAVE", !can ? "Knob: slot" UI_DOT "Home: cancel" : restore ? "Push: restore" UI_DOT "Home: cancel" : "Knob: slot" UI_DOT "Push: save", 0, HD_NONE);
    num2(b, (restore ? cur_preset : sv_dest) + 1u);
    ui_line(65, 100, b, &FT_XL, 1);
    if (restore) { r[0] = 0; b_str(r, can ? "BACK TO THE FACTORY SOUND" : "ALREADY THE FACTORY SOUND"); }
    else if (copy) { px_preset_t d; st_get(sv_dest, &d); r[0] = 0; b_str(r, "Replaces "); b_str(r, ft_pretty(d.name, q)); }
    ui_line(165, 40, r, ft_width(&FT_LB, r) <= 216u ? &FT_LB : &FT_SM, 1);
    /* v42: the pedal cannot rename: a copy keeps the name (the web editor renames) */
    ui_line(205, 35, copy ? "RENAME IT IN THE EDITOR" : "", &FT_SM, 1);
}
static void save_close(void) { ui_page_close(); }
static void save_knob(int dd)
{
    sv_dest = (sv_dest + SV_FACTORY + 1u + (uint32_t)(dd > 0 ? 1 : SV_FACTORY)) % (SV_FACTORY + 1u);
}
static void save_confirm(void)
{
    int rc;
    if (sv_dest == SV_FACTORY && !st_saved(cur_preset)) return;
    ui_note("SAVING...", UI_TXT, C_INK);
    if (sv_dest == SV_FACTORY) { rc = st_reset(cur_preset); }
    else { rc = ui_save_patch(sv_dest); if (!rc) cur_preset = sv_dest; }
    st_gen++;
    if (!rc) load_preset(cur_preset);
    {
        char b[16] = "ERROR -";
        if (rc) { b[7] = (char)('0' + (uint32_t)(-rc) % 10u); b[8] = 0; }
        ui_note(rc ? b : "SAVED", rc ? UI_TXT : C_INK, rc ? C_ALERT : UI_OK);
    }
    ui_mode = M_CHAIN; ui_item = 0;    /* (as save_close; the page is cleared when the message ends) */
    ui_msg_hold(0);
}
/* ===================================================== MIDI page ======== */
/* HOME + FX: the MIDI settings (docs/MIDI.md). KNOB changes the selected row, PUSH moves to the next row and, after the
 * last one, leaves; HOME leaves. The settings are saved (a flash write, as SAVE) only if something changed.
 * v42: a fourth row, USB AUDIO (docs/USB-AUDIO.md): the row shows mi_ua, and the setting (px_ua_on) follows only on
 * leaving, because a change takes the pedal off USB for a second. */
#if OP_UAUDIO && OP_BLE
enum { MI_CHAN, MI_SEND, MI_UAUDIO, MI_REAMP, MI_RIN, MI_ROUT, MI_BT, MI_ROWS };   /* OP_BLE: BLUETOOTH, applied at the next power-on */
#elif OP_UAUDIO
enum { MI_CHAN, MI_SEND, MI_UAUDIO, MI_REAMP, MI_RIN, MI_ROUT, MI_ROWS };   /* (v99: CLOCK > DELAY removed; v110: the reamp rows) */
#else
enum { MI_CHAN, MI_SEND, MI_ROWS };
#endif
static uint32_t mi_row;
static uint8_t mi_orig, mi_ua, mi_ra_in, mi_ra_out, mi_edit;
static struct { uint8_t cfg, ua, reamp, in, out;
#if OP_BLE
    uint8_t bt;
#endif
 } mi_was;   /* as the edit began (HOME puts it back) */
#if OP_BLE
static uint8_t mi_bt;                           /* the BLUETOOTH row (px_bt_on follows on leaving) */
static void px_ble_status(char *l, uint8_t want);   /* px_ble.h: the radio's state for the MIDI page */
static uint8_t bt_conn;                         /* (px_ble.h's, a tentative definition here: a central is connected) */
static volatile uint32_t bt_drop;               /* (px_ble_q.h's: messages lost to a full queue) */
#endif
static void midi_persist(void);                 /* openpocket.c: writes the settings to the store */
static void midi_open(void)
{
    ui_mode = M_MIDI; mi_row = mi_edit = 0; mi_orig = px_midi_cfg_pack(&mid_cfg); mi_ua = px_ua_on;
#if OP_BLE
    mi_bt = px_bt_on;
#endif
#if OP_UAUDIO
    mi_ra_in = px_ra_in; mi_ra_out = px_ra_out;
#endif
    uc.screen = -1;
}
static void midi_draw(void)
{
    uint32_t h = mi_row | (uint32_t)mi_edit << 3 | (uint32_t)px_midi_cfg_pack(&mid_cfg) << 4 | (uint32_t)mid_usb_up << 12 |
                 (uint32_t)mid_last[0] << 13 | (uint32_t)mid_last[1] << 16 | (uint32_t)mid_last[2] << 23 | (uint32_t)mi_ua << 31;
    h ^= (uint32_t)mid_c1_off * 0x27D4EB2Fu;
#if OP_UAUDIO
    h ^= ((uint32_t)px_ra_in | (uint32_t)px_ra_out << 6 | (uint32_t)ua_reamp << 12 | (uint32_t)px_ua_on << 13) * 0x9E3779B1u;
#endif
#if OP_BLE
    h ^= ((uint32_t)mi_bt | (uint32_t)bt_conn << 1) * 0x85EBCA6Bu;
    h ^= (bt_drop > 999u ? 999u : bt_drop) * 0xC2B2AE35u;
#endif
    if (!ui_page_due(SCR_MIDI, h)) return;
#if OP_UAUDIO && OP_BLE
    static const char *const NAME[MI_ROWS] = {"CHANNEL", "SEND", "USB AUDIO", "REAMP", "REAMP IN", "REAMP OUT", "BLUETOOTH"};
#elif OP_UAUDIO
    static const char *const NAME[MI_ROWS] = {"CHANNEL", "SEND", "USB AUDIO", "REAMP", "REAMP IN", "REAMP OUT"};
#else
    static const char *const NAME[MI_ROWS] = {"CHANNEL", "SEND"};
#endif
    char v[MI_ROWS][8];
    if (mid_cfg.chan) { v[0][0] = (char)(mid_cfg.chan >= 10 ? '0' + mid_cfg.chan / 10 : ' '); v[0][1] = (char)('0' + mid_cfg.chan % 10); v[0][2] = 0; }
    else { v[0][0] = 'O'; v[0][1] = 'M'; v[0][2] = 'N'; v[0][3] = 'I'; v[0][4] = 0; }
    v[1][0] = 0;
    b_str(v[1], mid_cfg.send ? "ON" : "OFF");
#if OP_UAUDIO
    v[MI_UAUDIO][0] = 0;
    b_str(v[MI_UAUDIO], mi_ua ? "ON" : "OFF");
    v[MI_REAMP][0] = 0;
    b_str(v[MI_REAMP], ua_reamp ? "ON" : px_ua_on ? "OFF" : "NO USB");   /* (v110: reamp is live and never stored; it needs USB audio on) */
    for (uint32_t q = 0; q < 2u; q++) {
        const int db = (int)(q ? px_ra_out : px_ra_in) - (int)PX_RA_ZERO;   /* 1 dB steps, 0 dB at PX_RA_ZERO */
        char *s = v[MI_RIN + q];
        s[0] = 0;
        if (db) { s[0] = db < 0 ? '-' : '+'; s[1] = 0; b_num(s, (uint32_t)(db < 0 ? -db : db)); }
        else b_num(s, 0u);
        b_str(s, " DB");
    }
#endif
#if OP_UAUDIO && OP_BLE
    v[MI_BT][0] = 0;
    b_str(v[MI_BT], mi_bt ? "ON" : "OFF");
#endif
    /* under the title: the second core retired (v41: one core left until a power cycle), else the last message, else the host */
    char l[40] = "";
    if (mid_c1_off) {
        static const char *const WHY[] = {"", "MISREAD", "LATE", "UNTIL POWER-OFF", "FAULT", "SILENT"};
        b_str(l, "CORE 2 OFF: "); b_str(l, mid_c1_off <= 5u ? WHY[mid_c1_off] : "?");
#if OP_BLE
        if (mid_c1_off == 4u) {                   /* (test image: where core 2 faulted) */
            char h[9]; l[0] = 0;
            b_str(l, "C2 FAULT "); hex8(h, fm1_cpu1_fault.pc); b_str(l, h); b_str(l, " "); hex8(h, fm1_cpu1_fault.dbg); b_str(l, h);
        }
#endif
    }
    else if (mid_last[0] == PXM_PC) { b_str(l, "LAST: PC "); b_num(l, mid_last[1] + 1u); }
    else if (mid_last[0] == PXM_CC) { b_str(l, "LAST: CC "); b_num(l, mid_last[1]); b_str(l, " = "); b_num(l, mid_last[2]); }
#if OP_BLE
    else if (mi_bt || bt_conn) px_ble_status(l, mi_bt);
#endif
    else b_str(l, mid_usb_up ? "USB: HOST CONNECTED" : "USB: NO HOST");
    ui_colors(UI_PAPER, C_INK);
    ui_head("MIDI", mi_edit ? UI_EDIT_HINT : l, 0, HD_NONE);
    const uint32_t top = ui_rows(MI_ROWS, mi_row);
    for (uint32_t i = 0; i < PG_ROWS && top + i < MI_ROWS; i++)
        ui_row(i, NAME[top + i], v[top + i], -1, top + i != mi_row ? RW_PLAIN : mi_edit ? RW_EDIT : RW_SEL, 0);
    ui_rows_end(MI_ROWS);
}
static void midi_close(void)
{
#if OP_UAUDIO
    const int ra_changed = mi_ra_in != px_ra_in || mi_ra_out != px_ra_out;
#else
    const int ra_changed = 0;
#endif
#if OP_BLE
    if (mi_bt != px_bt_on) { px_bt_on = mi_bt; mi_orig = (uint8_t)~px_midi_cfg_pack(&mid_cfg); }   /* (forces the save) */
#endif
    if (px_midi_cfg_pack(&mid_cfg) != mi_orig || mi_ua != px_ua_on || ra_changed) { px_ua_on = mi_ua; midi_persist(); }
#if OP_UAUDIO
    if (!px_ua_on) ua_reamp = 0;                  /* (reamp needs USB audio) */
#endif
    ui_page_close();
}
static void midi_knob(int dd)
{
    if (!mi_edit) { mi_row = ui_row_step(mi_row, MI_ROWS, dd); return; }
    if (mi_row == MI_CHAN) mid_cfg.chan = (uint8_t)((mid_cfg.chan + 17u + (uint32_t)(dd > 0 ? 1 : 16)) % 17u);
    else if (mi_row == MI_SEND) mid_cfg.send ^= 1u;
#if OP_UAUDIO
    else if (mi_row == MI_REAMP) { if (px_ua_on) ua_reamp ^= 1u; }          /* v110: live, never stored; only with USB audio on */
    else if (mi_row == MI_RIN || mi_row == MI_ROUT) {
        uint8_t *q = mi_row == MI_RIN ? &px_ra_in : &px_ra_out;
        if (dd > 0 && *q < PX_RA_MAX) (*q)++; else if (dd < 0 && *q > 0u) (*q)--;
    }
#endif
#if OP_UAUDIO && OP_BLE
    else if (mi_row == MI_BT) mi_bt ^= 1u;        /* saved on leaving; the radio follows at the next power-on */
#endif
    else mi_ua ^= 1u;
}
static void midi_push(void)
{
    if (mi_edit) { mi_edit = 0; return; }
    mi_was.cfg = px_midi_cfg_pack(&mid_cfg); mi_was.ua = mi_ua;
#if OP_BLE
    mi_was.bt = mi_bt;
#endif
#if OP_UAUDIO
    if (mi_row == MI_REAMP && !px_ua_on) return;      /* ("NO USB": nothing to switch) */
    mi_was.reamp = ua_reamp; mi_was.in = px_ra_in; mi_was.out = px_ra_out;
#endif
    mi_edit = 1;
}
static void midi_home(void)
{
    if (!mi_edit) { midi_close(); return; }
    mi_edit = 0;
    px_midi_cfg_unpack(&mid_cfg, mi_was.cfg); mi_ua = mi_was.ua;
#if OP_BLE
    mi_bt = mi_was.bt;
#endif
#if OP_UAUDIO
    ua_reamp = mi_was.reamp; px_ra_in = mi_was.in; px_ra_out = mi_was.out;
#endif
}

/* v42: one unsaved edit survives a preset change by foot or from the list: stepping away keeps it, coming back to its slot
 * gives it back (still EDITED). An edit elsewhere takes its place; it is dropped if its slot was saved over meanwhile. */
static px_preset_t ui_kept;
#ifndef ST_HI
#define ST_HI
#endif
static px_scene_record ui_kept_scenes ST_HI;
static uint8_t ui_kept_active, ui_kept_fs, ui_kept_gs[4], ui_kept_fx[4];
static uint32_t ui_kept_slot = ~0u, ui_kept_sum;     /* (the sum of what the slot held when the edit was kept) */
static uint32_t ui_slot_sum(uint32_t k)  /* all that ui_goto gives back, as slot k stores it: the sound, scenes, footswitches, gestures */
{
    px_preset_t p;
    px_scene_record scene;
    uint8_t fs = st_fs_of(k), gs[4], fx[4];
    st_get(k, &p);
    st_scene_of(k, &scene);
    st_gs_of(k, gs);
    st_fx_of(k, fx);
    uint32_t h = ui_sum(2166136261u, &p, sizeof p);
    h = ui_sum(h, &scene, sizeof scene);
    h = ui_sum(h, &fs, 1);
    h = ui_sum(h, fx, sizeof fx);
    return ui_sum(h, gs, sizeof gs);
}
static void ui_goto(uint32_t n)
{
    if (ui_dirty()) {
        ui_scene_pack(&ui_kept, &ui_kept_scenes);
        ui_kept_active = ui_scene;
        ui_kept_fs = ui_fs;
        memcpy(ui_kept_gs, ui_gs, sizeof ui_gs);
        memcpy(ui_kept_fx, ui_fx, sizeof ui_fx);
        ui_kept_slot = cur_preset;
        ui_kept_sum = ui_slot_sum(cur_preset);
    }
    cur_preset = n;
    load_preset(n);
    if (ui_kept_slot == n) {
        if (ui_slot_sum(n) == ui_kept_sum) {
            PRESET = ui_kept;
            ui_scene_load(&ui_kept_scenes);
            ui_scene_select(ui_kept_active);
            ui_fs = ui_kept_fs;
            memcpy(ui_gs, ui_kept_gs, sizeof ui_gs);
            memcpy(ui_fx, ui_kept_fx, sizeof ui_fx);
        }
        ui_kept_slot = ~0u;
    }
}
static int ui_stepped;                 /* the last footswitch's step (+1, -1; 0: none): both footswitches take it back */
static void ui_preset_step(int dd)
{
    int n = px_preset_count();
    ui_goto((uint32_t)(((int)cur_preset + n + dd) % n));
    ui_stepped = dd;
    if (UI_PAGE || ui_mode == M_LIST || ui_mode == M_VALVE) { ui_mode = M_CHAIN; ui_item = 0; }
}
/* the FX button's blocks (the FX light follows them: px_lights.h) */
/* v70: FX is INPUT / TONE / UTILITY: the gate, the compressor, the special effects and the EQ; v75: and PRE / BOOST (BST) */
/* the face buttons FX MOD AMP CAB DLY REV (bt 0..5): each has the blocks st_cfg.btn gives it, Valve (PX_VALVE_ACTION) as one of them, in the preset's chain
 * order with Valve last; as an action (px_act_of). next: the one after the selected block; else the selected one, if it is the button's. -1: the button has none */
static int ui_btn_block(unsigned bt, int next)
{
    ui_order_fix();
    const int at = ui_vsel_on() ? PX_NBLK : (int)ui_pos_of(ui_blk), n = PX_NBLK + 1;
    const unsigned cur = at < PX_NBLK ? px_act_of(PRESET.order[at]) : PX_VALVE_ACTION;
    const int mine = st_btn_of(cur) == bt;
    if (mine && !next) return (int)cur;
    for (int i = 0; i < n; i++) {
        const int p = mine ? (at + 1 + i) % n : i, b = p < PX_NBLK ? (int)px_act_of(PRESET.order[p]) : (int)PX_VALVE_ACTION;
        if (st_btn_of((unsigned)b) == bt) return b;
    }
    return -1;
}
static void list_close(void);
static void ui_btn_go(int b, int page) /* select it, on PLAY or on its page */
{
    if (ui_mode == M_LIST) list_close();
    if (b == PX_VALVE_ACTION) ui_vsel = (uint8_t)(ui_blk + 1u); else { ui_blk = (uint32_t)px_act_block((unsigned)b); ui_vsel = 0; }
    if (page && b == PX_VALVE_ACTION) ui_ve_open(M_VALVE, 0);
    else { ve.on = 0; ui_mode = page ? M_BLOCK : M_CHAIN; ui_item = 0; }
}
static void ui_btn_select(unsigned bt) /* a press: the button's next block; on an effect's page, that block's page */
{
    const int page = UI_PAGE || ui_mode == M_VALVE, b = ui_btn_block(bt, 1);
    if (b < 0 || (page && b == (ui_vsel_on() ? (int)PX_VALVE_ACTION : (int)px_act_of(ui_blk)))) return;   /* (its only block, already open) */
    ui_btn_go(b, page);
}
static void ui_btn_edit(unsigned bt)   /* held: the page of the button's selected block */
{
    const int b = ui_btn_block(bt, 0);
    if (b >= 0) ui_btn_go(b, 1);
}


/* ===================================================== preset list ======== */
/* v42: HOME on PLAY: the knob browses the presets by name without loading them, PUSH loads the one in the middle, HOME goes back */
static uint32_t ls_at;
static void list_open(void) { ui_mode = M_LIST; ls_at = cur_preset; uc.screen = -1; }
static void list_draw(void)
{
    const uint32_t n = (uint32_t)px_preset_count(), k[3] = {ls_at, cur_preset, st_gen};
    if (!ui_page_due(SCR_LIST, ui_sum(2166136261u, k, sizeof k))) return;
    char s[40] = "";
    b_num(s, ls_at + 1u); b_str(s, " of "); b_num(s, n);
    if (ls_at == cur_preset) b_str(s, UI_DOT "playing");
    ui_colors(UI_PAPER, C_INK);
    ui_head("PRESETS", s, 0, HD_NONE);
    ui_rows(PG_ROWS, 0);
    for (uint32_t i = 0; i < PG_ROWS; i++) {
        const uint32_t p = (ls_at + n - 2u + i) % n;
        px_preset_t q;
        char b[48], name[41];
        st_get(p, &q);
        num2(b, p + 1u); b_str(b, "  "); b_str(b, ft_pretty(q.name, name));
        ui_row(i, b, "", -1, i == 2u ? RW_SEL : RW_PLAIN, 0);
    }
}
static void list_knob(int dd) { int n = px_preset_count(); ls_at = (uint32_t)(((int)ls_at + n + dd) % n); }
static void list_close(void) { ui_mode = M_CHAIN; ui_item = 0; uc.screen = -1; ui_invalidate(); }
static void list_load(void) { if (ls_at != cur_preset) ui_goto(ls_at); list_close(); }

/* ===================================================== tuner ======== */
/* v42: the tuner only; the readings for a photo are on the diagnostics page, HOME held on past the tuner */
static const char *NOTE_N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static int tn_last_note = -2, tn_last_x = -1, tn_last_c = 1000, tn_last_dir = 2;
/* v75: the reference A of the tuner, 415 .. 466 Hz (the PARA knob on the tuner page, one hertz a detent); ui_tn_dirty: it changed, for the main loop to keep;
 * ui_tn_fresh: the page was just opened, for the main loop to start its smoothing again */
static float ui_tn_ref = 440.0f;
static uint8_t ui_tn_dirty, ui_tn_fresh, tn_in_tune;
static int tn_last_ok;
static int ui_tn_c;                                    /* v75: the reading for the lights (px_lights.h): the cents off, and whether there is a note */
static uint8_t ui_tn_have;
static uint16_t tn_bg(void) { return tn_last_ok == 1 ? UI_OK : UI_PAPER; }   /* in tune: the whole screen is green */
static uint16_t tn_track(void) { return ft_mix(C_INK, tn_bg(), 3); }
static void tuner_ref_text(void)
{
    char b[40] = "A = "; num3(b + 4, (uint32_t)(ui_tn_ref + 0.5f)); b_str(b, " Hz" UI_DOT "Hold Home: global");
    ft_box(12, PG_SUB_Y, 228, b, &FT_SM, ft_mix(C_INK, tn_bg(), 12), tn_bg(), 0);
}
static void tuner_ref_turn(int dd)
{
    float r = ui_tn_ref + (float)dd;
    if (r < 415.0f) r = 415.0f;
    if (r > 466.0f) r = 466.0f;
    if (r == ui_tn_ref) return;
    ui_tn_ref = r; ui_tn_dirty = 1; tuner_ref_text();
    tn_last_note = -2; tn_last_c = 1000;                     /* the note is read again against the new A */
}
#define TN_NOTE_Y 70u
#define TN_BAR_Y  172u                 /* the bar, 12 high, 2 px a cent */
static void tuner_frame(void)          /* the page but for the reading, in the colour of tn_last_ok */
{
    const uint16_t bg = tn_bg();
    lcd_rect(0, 0, 240, 240, bg);
    ft_caps = 1; ft_box(12, 6, 228, "TUNER", &FT_NM, C_INK, bg, 0); ft_caps = 0;
    tuner_ref_text();
    lcd_rect(12, TN_BAR_Y, 216, 12, tn_track());
    lcd_rect(119, TN_BAR_Y - 6u, 2, 24, C_INK);
    tn_last_note = -2; tn_last_x = -1; tn_last_c = 1000; tn_last_dir = 2;
}
static void tuner_open(void)
{
    ui_mode = M_TUNER;
    a_tmute = 1;                                              /* v36: silent while tuning */
    tn_in_tune = 0; tn_last_ok = 0; ui_tn_fresh = 1;
    tuner_frame();
}
static void tuner_close(void) { ui_tn_have = 0; a_tmute = 0; ui_mode = M_CHAIN; uc.screen = -1; ui_invalidate(); }
static void tuner_draw(float hz)       /* hz <= 0: no note */
{
    int note = -1, c = 0; float cents = 0.0f;
    if (hz > 20.0f) {
        float st = 12.0f * logf(hz / ui_tn_ref) * 1.44269504f;   /* semitones from the reference A */
        int r = (int)(st + (st >= 0 ? 0.5f : -0.5f));
        cents = (st - (float)r) * 100.0f;
        note = ((r % 12) + 12 + 9) % 12;                      /* A = 9 */
        c = (int)(cents + (cents >= 0 ? 0.5f : -0.5f));
    }
    ui_tn_have = note >= 0; ui_tn_c = c;                      /* (the lights') */
    if (note < 0) tn_in_tune = 0;                             /* in tune from 4 cents, until 7 (v75: it does not flicker at the edge) */
    else if (c > -4 && c < 4) tn_in_tune = 1;
    else if (c < -7 || c > 7) tn_in_tune = 0;
    int ok = note >= 0 && tn_in_tune;
    if (ok != tn_last_ok) { tn_last_ok = ok; tuner_frame(); }
    const uint16_t bg = tn_bg();
    if (note != tn_last_note) {
        ft_box(56, TN_NOTE_Y, 128, note < 0 ? "-" : NOTE_N[note], &FT_XL, note < 0 ? ft_mix(C_INK, bg, 6) : C_INK, bg, 1);
        tn_last_note = note;
    }
    int dir = note < 0 || ok ? 0 : c < 0 ? -1 : 1;           /* which way to turn: an arrow toward in tune, on the side the note is */
    if (dir != tn_last_dir) {
        ft_box(10, 102, 46, dir < 0 ? ">>" : "", &FT_MD, C_INK, bg, 1);
        ft_box(184, 102, 46, dir > 0 ? "<<" : "", &FT_MD, C_INK, bg, 1);
        tn_last_dir = dir;
    }
    if (c != tn_last_c || note < 0) {
        char b[12] = "";
        if (note >= 0) { int a = c < 0 ? -c : c; b[0] = (char)(c < 0 ? '-' : '+'); num3(b + 1, (uint32_t)a); b_str(b, " ct"); }
        ft_box(60, 203, 120, b, &FT_MD, C_INK, bg, 1);
        tn_last_c = note < 0 ? 1000 : c;
    }
    int x = -1;
    if (note >= 0) { x = 120 + c * 2; if (x < 22) x = 22; if (x > 216) x = 216; }
    if (x != tn_last_x) {                                     /* needle: erase the old one, draw the new one */
        if (tn_last_x >= 0) {
            lcd_rect((uint32_t)tn_last_x - 5u, TN_BAR_Y, 10, 12, tn_track());
            lcd_rect(119, TN_BAR_Y - 6u, 2, 24, C_INK);
        }
        if (x >= 0) lcd_rect((uint32_t)x - 5u, TN_BAR_Y, 10, 12, C_INK);
        tn_last_x = x;
    }
}

/* ===================================================== diagnostics ======== */
/* v42 (on the tuner page before): what a bug report needs a photo of, as pictures with every figure written beside them.
 * HOME held on past the tuner; the knob turns the page (1: the DSP, 2: input and power); any control leaves. The sound
 * plays. Colours: green, amber above UI_LOAD_HIGH, red when a block ran late or the effects are bypassed. */
#define DG_X   12u
#define DG_W   220u
#define DG_BLK 4                       /* the blocks shown in "CPU PER BLOCK": the costliest, the first one highlighted */
static uint32_t dg_page, dg_hash[4], dg_clip_seen, dg_clip_hold;
static uint16_t dg_col(uint32_t pct, int bad) { return bad ? UI_BAD : pct > UI_LOAD_HIGH ? UI_ACC : UI_OK; }
static uint32_t dg_w(uint32_t v, uint32_t full, uint32_t w) { return v >= full ? w : v * w / full; }
/* a bar of w px for v of full, and a white tick at tick (0: none) with 2 px above and below it */
static void dg_bar(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t v, uint32_t full, uint16_t col, uint32_t tick)
{
    uint32_t f = dg_w(v, full, w);
    lcd_rect(x, y - 2u, w, 2, UI_BG); lcd_rect(x, y + h, w, 2, UI_BG);
    if (f) lcd_rect(x, y, f, h, col);
    if (f < w) lcd_rect(x + f, y, w - f, h, C_BAR);
    if (tick) { uint32_t t = dg_w(tick, full, w); lcd_rect(x + (t ? t - 1u : 0u), y - 2u, 2, h + 4u, UI_TXT); }
}
static void dg_chip(uint32_t x, uint32_t y, uint32_t w, const char *s, uint16_t col)   /* a counter: its text on a dark chip */
{
    ui_rbox(x, y, w, 18, 4, UI_SEL, UI_BG);
    ft_box(x + 3u, y + 2u, w - 6u, s, &FT_SM, col, UI_SEL, 1);
}
static int dg_top(uint8_t *idx, int n)  /* the costliest blocks (a_pf), most first: how many */
{
    uint8_t used[PX_NBLK] = {0};
    int c = 0;
    for (; c < n; c++) {
        int best = -1;
        for (int k = 0; k < PX_NBLK; k++) if (!used[k] && a_pf[k] && (best < 0 || a_pf[k] > a_pf[best])) best = k;
        if (best < 0) break;
        used[best] = 1; idx[c] = (uint8_t)best;
    }
    return c;
}
static void dg_pct(char *b, const char *label, uint32_t v) { b[0] = 0; b_str(b, label); b_num(b, v > 999u ? 999u : v); b_str(b, "%"); }
static int dg_changed(int k, uint32_t h) { if (h == dg_hash[k]) return 0; dg_hash[k] = h; return 1; }
static uint32_t dg_mix(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
static void diag_dsp(void)             /* page 1: the load against the guard, each core, the counters, the CPU per block */
{
    static const char *const CORES[3] = {"C0", "C1", "BOTH"};
    uint32_t late = (uint32_t)bat_raw[2], clip = (uint32_t)bat_raw[3], pk = (uint32_t)bat_raw[4];
    int bad = ui_dg.late || ui_dg.bypass;
    uint16_t c = dg_col(ui_dg.load, bad);
    char b[32];
    uint32_t h = 2166136261u;
    h = dg_mix(h, ui_dg.load); h = dg_mix(h, ui_dg.peak); h = dg_mix(h, ui_dg.cores); h = dg_mix(h, ui_dg.guard); h = dg_mix(h, (uint32_t)bad);
    if (dg_changed(0, h)) {
        dg_pct(b, "DSP ", ui_dg.load);
        ft_box(DG_X, 34, 120, b, &FT_MD, c, UI_BG, 0);
        dg_pct(b, "PEAK ", ui_dg.peak);
        ft_box(128, 38, 104, b, &FT_SM, UI_TXT, UI_BG, 2);
        dg_bar(12, 60, 220, 6, ui_dg.load, 100, c, ui_dg.guard);
        b[0] = 0; b_str(b, "CORES "); b_str(b, CORES[ui_dg.cores < 3u ? ui_dg.cores : 0u]);
        ft_box(DG_X, 70, 76, b, &FT_SM, UI_TXT, UI_BG, 0);
        dg_pct(b, "GUARD ", ui_dg.guard);
        ft_box(152, 70, 80, b, &FT_SM, UI_DIM, UI_BG, 2);
    }
    h = 2166136261u;
    for (int k = 0; k < 2; k++) h = dg_mix(h, ui_dg.cl[k]);
    h = dg_mix(h, ui_dg.split); h = dg_mix(h, ui_dg.guard);
    if (dg_changed(1, h)) {
        for (uint32_t k = 0; k < 2u; k++) {                  /* each core (with the layer split; else "--") */
            uint32_t y = 88u + k * 16u;
            b[0] = 0; b_str(b, k ? "CPU1 " : "CPU0 ");
            if (ui_dg.split) { b_num(b, ui_dg.cl[k]); b_str(b, "%"); } else b_str(b, "--");
            ft_box(DG_X, y, 74, b, &FT_SM, ui_dg.split ? UI_TXT : UI_DIM, UI_BG, 0);
            dg_bar(88, y + 5u, 144, 6, ui_dg.split ? ui_dg.cl[k] : 0u, 100, dg_col(ui_dg.cl[k], 0), ui_dg.guard);
        }
    }
    h = dg_mix(dg_mix(dg_mix(dg_mix(2166136261u, late), clip), pk), ui_dg.bypass);
    if (dg_changed(2, h)) {                                /* the counters since boot, red (or amber) once not zero */
        dg_pct(b, "PK ", pk);                              /* (the highest block load since boot) */
        ft_box(88, 70, 64, b, &FT_SM, dg_col(pk, pk >= 100u), UI_BG, 1);
        b[0] = 0; b_str(b, "LATE "); b_num(b, late > 9999u ? 9999u : late); dg_chip(8, 122, 70, b, late ? UI_BAD : UI_OK);
        b[0] = 0; b_str(b, "CLIP "); b_num(b, clip > 9999u ? 9999u : clip); dg_chip(79, 122, 76, b, clip ? UI_ACC : UI_OK);
        dg_chip(156, 122, 82, ui_dg.bypass ? "BYPASS ON" : "BYPASS OFF", ui_dg.bypass ? UI_BAD : UI_OK);
    }
    uint8_t top[DG_BLK];
    int n = dg_top(top, DG_BLK);
    h = 2166136261u;
    for (int i = 0; i < n; i++) h = dg_mix(dg_mix(h, top[i]), a_pf[top[i]]);
    if (dg_changed(3, dg_mix(h, (uint32_t)n))) {
        ft_box(DG_X, 143, 140, "CPU PER BLOCK %", &FT_SM, UI_DIM, UI_BG, 0);
        for (int i = 0; i < DG_BLK; i++) {                   /* sorted, the heaviest in amber */
            uint32_t y = 160u + (uint32_t)i * 15u;
            if (i >= n) { lcd_rect(0, y, 240, 15, UI_BG); continue; }
            const char *l = px_block_label(top[i]);
            ft_box(DG_X, y, 40, l, &FT_SM, i ? UI_TXT : UI_TXT, UI_BG, 0);
            dg_bar(52, y + 5u, 148, 5, a_pf[top[i]], 100, i ? UI_DIM : UI_ACC, 0);
            b[0] = 0; b_num(b, a_pf[top[i]]);
            ft_box(202, y, 34, b, &FT_SM, i ? UI_TXT : UI_ACC, UI_BG, 2);
        }
    }
}
#define DG_DB_MIN 90                    /* the input meters: -90 dB to full scale; the last 3 dB are the clip zone */
static int r_str(char *b, int32_t v) { if (v < 0) { b[0] = '-'; b[1] = '-'; return 2; } char t[8]; t[0] = 0; b_num(t, (uint32_t)v); int i = 0; while (t[i]) { b[i] = t[i]; i++; } return i; }
static void diag_power(void)           /* page 2: the input levels, the output's soft clip, the battery, the raw readings */
{
    char b[40];
    int lv[2] = {a_level_db(0), a_level_db(1)};
    uint32_t clip = (uint32_t)bat_raw[3];
    if (clip != dg_clip_seen) { dg_clip_seen = clip; dg_clip_hold = 20u; }   /* lit for 20 draws (2 s) after a clip */
    else if (dg_clip_hold) dg_clip_hold--;
    uint32_t h = dg_mix(dg_mix(2166136261u, (uint32_t)lv[0]), (uint32_t)lv[1]);
    if (dg_changed(0, h)) {
        for (int ch = 0; ch < 2; ch++) {                     /* "L -62 DB" and a meter: green, amber above -18, red above -6 */
            uint32_t y = 54u + (uint32_t)ch * 18u;
            int v = lv[ch] < -DG_DB_MIN ? -DG_DB_MIN : lv[ch] > 0 ? 0 : lv[ch];
            b[0] = 0; b_str(b, ch ? "R " : "L ");
            if (lv[ch] <= -199) b_str(b, "---"); else { if (lv[ch] < 0) b_str(b, "-"); b_num(b, (uint32_t)(lv[ch] < 0 ? -lv[ch] : lv[ch])); }
            b_str(b, " DB");
            ft_box(DG_X, y, 70, b, &FT_SM, UI_TXT, UI_BG, 0);
            uint32_t w = 150u, zone = w * 3u / DG_DB_MIN, f = dg_w((uint32_t)(v + DG_DB_MIN), DG_DB_MIN, w);
            lcd_rect(82, y + 2u, w, 2, UI_BG); lcd_rect(82, y + 12u, w, 2, UI_BG);
            if (f) lcd_rect(82, y + 4u, f, 8, v > -6 ? UI_BAD : v > -18 ? UI_ACC : UI_OK);
            if (f < w - zone) lcd_rect(82 + f, y + 4u, w - zone - f, 8, C_BAR);
            if (f < w) { uint32_t s = f > w - zone ? f : w - zone; lcd_rect(82 + s, y + 4u, w - s, 8, ft_mix(UI_BAD, UI_BG, 5)); }   /* the clip zone */
        }
    }
    h = dg_mix(dg_mix(2166136261u, clip), dg_clip_hold ? 1u : 0u);
    if (dg_changed(1, h)) {                                  /* the output: a marker lit while it reaches the soft clipper */
        lcd_rect(DG_X, 112, 14, 14, dg_clip_hold ? UI_BAD : C_BAR);
        b[0] = 0; b_str(b, "SOFT CLIP: "); b_num(b, clip); b_str(b, " BLOCKS");
        ft_box(32, 111, 200, b, &FT_SM, dg_clip_hold ? UI_BAD : UI_TXT, UI_BG, 0);
    }
    int usb, pct = ui_battery(&usb);
    h = dg_mix(dg_mix(dg_mix(2166136261u, (uint32_t)bat_mv), (uint32_t)usb), (uint32_t)pct);
    if (dg_changed(2, h)) {                                  /* the battery: a cell, its volts, its percent (or USB) */
        uint16_t c = usb ? UI_OK : pct <= 15 ? UI_BAD : pct <= 30 ? UI_ACC : UI_OK;
        uint32_t f = pct < 0 ? 0u : (uint32_t)pct * 40u / 100u;
        lcd_rect(DG_X, 156, 46, 22, UI_TXT); lcd_rect(DG_X + 2u, 158, 42, 18, UI_BG); lcd_rect(DG_X + 46u, 162, 3, 10, UI_TXT);
        if (f) lcd_rect(DG_X + 3u, 159, f, 16, c);
        if (f < 40u) lcd_rect(DG_X + 3u + f, 159, 40u - f, 16, UI_BG);
        b[0] = 0;
        if (bat_mv) { b_num(b, (uint32_t)bat_mv / 1000u); b_str(b, "."); b_num(b, (uint32_t)bat_mv / 100u % 10u); b_num(b, (uint32_t)bat_mv / 10u % 10u); b_str(b, " V"); }
        else b_str(b, "-- V");
        ft_box(68, 156, 90, b, &FT_MD, UI_TXT, UI_BG, 0);
        b[0] = 0;
        if (usb) b_str(b, "USB"); else if (pct >= 0) { b_num(b, (uint32_t)pct); b_str(b, "%"); } else b_str(b, "--");
        ft_box(158, 160, 74, b, &FT_SM, c, UI_BG, 2);
    }
    h = dg_mix(dg_mix(2166136261u, (uint32_t)bat_raw[0]), (uint32_t)bat_raw[1]);
    if (dg_changed(3, h)) {                                  /* the battery's raw reading (PC9) and the status bit beside it */
        int i = 0; b[0] = 0; b_str(b, "RAW  C9 "); while (b[i]) i++;
        i += r_str(b + i, bat_raw[0]); b[i] = 0; b_str(b, "  CH "); while (b[i]) i++; i += r_str(b + i, bat_raw[1]); b[i] = 0;
        ft_box(DG_X, 190, DG_W, b, &FT_SM, UI_DIM, UI_BG, 0);
    }
}
static int dg_footer;
static void diag_frame(void)           /* the page's fixed parts */
{
    ui_page_header("DIAGNOSTICS");
    {
        char b[16]; b[0] = 0;
        b_str(b, dg_page ? "2/2" : "1/2");
#ifdef OP_VERSION
        b_str(b, "  " OP_VERSION);
#endif
        ft_box(150, 12, 82, b, &FT_SM, UI_DIM, UI_BG, 2);
    }
    if (dg_page) {
        ft_box(DG_X, 36, DG_W, "INPUT (DB BELOW FULL SCALE)", &FT_SM, UI_DIM, UI_BG, 0);
        ft_box(DG_X, 94, DG_W, "OUTPUT", &FT_SM, UI_DIM, UI_BG, 0);
        ft_box(DG_X, 138, DG_W, "BATTERY", &FT_SM, UI_DIM, UI_BG, 0);
    }
    for (int k = 0; k < 4; k++) dg_hash[k] = ~0u;
    dg_footer = -1;
}
static void diag_open(void)
{
    ui_mode = M_DIAG;
    a_tmute = 0;                                              /* (the sound plays: the figures are of it) */
    dg_page = 0;
    dg_clip_seen = (uint32_t)bat_raw[3]; dg_clip_hold = 0;   /* (the marker lights for a clip from now on) */
    diag_frame();
}
static void diag_turn(void) { dg_page ^= 1u; diag_frame(); }
static void diag_close(void) { ui_page_close(); }
static void diag_draw(void)
{
    if (dg_page) diag_power(); else diag_dsp();
    int can_restore = ui_shed != 0;
    if (dg_footer != can_restore) {
        dg_footer = can_restore;
        ui_hint(can_restore ? "PUSH: RESTORE   HOME: BACK" : "KNOB: PAGE   HOME: BACK");
    }
}

/* ===================================================== controls ======== */
/* What each control does on each page, in one place: the main loop (openpocket.c) and the simulator (tests/edsim.c) give
 * ui_buttons the debounced buttons and ui_turn the knob; the simulator's named gestures call ui_action. */
enum { UB_FSUP, UB_FSDN, UB_PUSH, UB_HOME, UB_FX, UB_MOD, UB_AMP, UB_CAB, UB_DLY, UB_REV, UB_N };   /* a button: bit 1 << UB_x */
enum { UA_SAVE = UB_N, UA_MOVE, UA_TUNER, UA_MIDI, UA_FEET, UA_STOMP, UA_BYP, UA_EDIT };   /* the gestures (a button's plain press is its UB_x); UA_EDIT + 0..5: hold FX MOD AMP CAB DLY REV */
#define UI_HOLD_PUSH 800u              /* hold PUSH: SAVE */
#define UI_HOLD_HOME 700u              /* hold HOME: the tuner; release and hold again for GLOBAL */
#define UI_HOLD_EDIT 500u              /* hold FX MOD AMP CAB DLY REV: edit the button's block */
#define UI_CLICK2    350u              /* PUSH again within this, after a click opened a block from PLAY: MOVE that block */
#define UI_FEET      150u              /* the other footswitch within this: both, the tuner */
#define UI_HOLD_FS   700u              /* v75: a footswitch held this long: its hold gesture */
#define UI_DTAP      320u              /* v75: a footswitch pressed again within this: its double tap */
static struct {
    uint32_t held, t[UB_N], clk_t, fs_t;
    uint8_t fired[UB_N], clk, clk_blk;
    int8_t fs, fs_dir;                 /* the last footswitch pressed (-1: none) and the step it made */
    uint8_t fs_set;                    /* v48: a button assigned the held footswitch (its toggle taken back once) */
    int8_t fs_b;                       /* v48: that footswitch */
    uint32_t gt[2];                    /* v75: the last plain press of each footswitch (the double tap's first), 0: none */
    uint8_t gt_slot[2], gt_mode[2];    /* a double tap belongs to one patch and mode */
    uint8_t gs[4];                     /* v75: the gestures of the preset that was playing at the press (a PATCH-mode press changes the preset) */
    uint8_t sc_tap, sc_press;          /* v100: SCENE mode: the scene before a double tap's first press, and before this press */
} ug = {.fs = -1, .fs_b = -1};
/* ---- v48: STOMP mode. ui_fs (the edit buffer's assignment, beside PRESET): low 4 bits the left footswitch (UB_FSDN),
 * high 4 the right one (UB_FSUP); 0..9 a block (v75; 0..8 before), UI_FS_BYP BYPASS, anything else nothing (px_store.h keeps it per slot) */
static int ui_fs_idx(int b) { return b == UB_FSUP ? 1 : 0; }
static void ui_fs_put(int i, uint32_t t)
{
    if (ui_fs_get(i) != t) ui_whammy_down &= (uint8_t)~(1u << i);
    ui_fx_release(i); fx_back[i] = 0xFF;
    ui_fx[2 * i] = ui_fx[2 * i + 1] = 0xFF;
    ui_fs = (uint8_t)((ui_fs & ~(15u << (4 * i))) | ((t & 15u) << (4 * i)));
}
static void ui_fs_toggle(int i)        /* a footswitch in STOMP mode: what it is assigned, on / off */
{
    uint32_t t = ui_fs_get(i);
    if (t == UI_FS_SET) ui_fx_press(i);
    else if (t < PX_NB0) PRESET.on[t] ^= 1u;
    else if (t == PX_VALVE_ACTION) PRESET.valve_on ^= 1u;
    else if (t == UI_FS_BYP) ui_byp ^= 1u;
    else if (t == UI_FS_PA || t == UI_FS_PB) ui_path_mute(t == UI_FS_PB);
    else if (t == UI_FS_WHAMMY && ui_whammy_enabled() && !ui_byp
             && (ug.held & (1u << (i ? UB_FSUP : UB_FSDN)))) ui_whammy_down |= 1u << i;
    ui_stepped = t != UI_FS_NONE && t != UI_FS_WHAMMY && !fx_mom(i);           /* (both footswitches take a toggle back, as they take a step back) */
}
static void ui_stomp_toggle(void)
{
    if (ui_scene_mode) ui_scene_mode = 0;
    else if (ui_stomp && ui_scene_start) { ui_stomp = 0; ui_scene_mode = 1; }
    else ui_stomp ^= 1u;
    if (!ui_stomp) ui_byp = ui_whammy_down = 0;     /* PATCH mode never leaves the sound bypassed */
}
static void ui_act_put(int i, uint32_t t) /* t: ui_fs_put's codes, and PX_ACT_NEW's: those blocks are kept as controls (px_fsx.h) */
{
    if (t >= PX_ACT_NEW(PX_NB0) && px_act_block(t) >= 0) { if (ui_fs_act(i) != t) ui_sw_set(i, fx_on_of((unsigned)px_act_block(t)), 0, 0); }
    else ui_fs_put(i, t);
}
/* holding footswitch i, a block button or FX assigns it (FX steps through every block, BYPASS, WHAMMY and nothing; the others through their own blocks) */
static void ui_fs_assign(int i, int b)
{
    uint32_t t;
    if (b == UB_FX) {
        /* v70: every block; special assignments are after the block list. */
        static const uint8_t STEP[] = {PX_VALVE_ACTION, PX_B_GATE, PX_B_BST, PX_B_COMP, PX_B_PITCH, PX_B_SYN, PX_B_FILTER, PX_B_DRIVE, PX_B_SFX,
                                       PX_B_EQ, PX_B_MOD, PX_ACT_NEW(PX_B_AMP), PX_ACT_NEW(PX_B_CAB), PX_ACT_NEW(PX_B_DELAY), PX_ACT_NEW(PX_B_REVERB), UI_FS_BYP, UI_FS_WHAMMY, UI_FS_PA, UI_FS_PB, UI_FS_NONE};
        uint32_t cur = ui_fs_act(i); int k = 0;
        for (unsigned q = 0; q < sizeof STEP; q++) if (STEP[q] == cur) { k = (int)q + 1; break; }
        t = STEP[(unsigned)k % sizeof STEP];
    } else if (b >= UB_MOD && b <= UB_REV) {
        const uint32_t cur = ui_fs_act(i), at = px_act_block(cur) >= 0 ? (uint32_t)px_act_block(cur) : UI_NBTN - 1u;   /* (the blocks by id, then Valve) */
        uint32_t k = 1;
#define FS_AT(j) ((j) % UI_NBTN < PX_NBLK ? px_act_of((j) % UI_NBTN) : PX_VALVE_ACTION)
        while (k <= UI_NBTN && st_btn_of(FS_AT(at + k)) != (unsigned)(b - UB_FX)) k++;
        if (k > UI_NBTN) return;       /* (a button with no block) */
        t = FS_AT(at + k);
#undef FS_AT
    } else return;
    ui_act_put(i, t);
}
static void ui_paths_action(int a)
{
    if (a == UB_PUSH) {
        if (up.row == UP_ON) up_routing(!PRESET.rt_split);
        else if (up.editing) up.editing = 0;
        else { up.was = *up_val(); up.editing = 1; }
    } else if (a == UB_HOME) {
        if (up.editing) { *up_val() = up.was; up.editing = 0; }
        else ui_ve_open(M_PATCH, 3);
    } else if (a == UA_SAVE && !up.editing) save_open();
}
static void uf_action(int a)
{
    if (a == UB_PUSH) {
        if (!uf.editing) { uf.fs = ui_fs; memcpy(uf.fx, ui_fx, 4); uf.load = fx_loads; }
        uf.editing ^= 1u;
    } else if (a == UB_HOME) {
        if (!uf.editing) { uf.sub = 0; return; }
        if (uf.load == fx_loads) { ui_fx_release(uf.sub - 1); ui_fs = uf.fs; memcpy(ui_fx, uf.fx, 4); }
        uf.editing = 0;
    } else if (a == UA_SAVE && !uf.editing) save_open();
}
static void ui_action(int a)
{
    switch (ui_mode) {
    case M_SAVE: if (a == UB_PUSH) save_confirm(); else if (a == UB_HOME) save_close(); return;
    case M_MIDI: if (a == UB_PUSH) midi_push(); else if (a == UB_HOME) midi_home(); return;
    case M_TUNER: if (a == UA_TUNER) global_open(); else tuner_close(); return;
    case M_SCENES:
        if (a == UB_PUSH) ui_scenes_push();
        else if (a == UB_HOME) {
            if (sc.editing) sc.editing = 0;
            else ui_ve_open(M_PATCH, 1);       /* (its row) */
        } else if (a == UB_FX && sc.editing && sc.row == SC_NAME) ui_scenes_name_done();
        else if (a == UA_SAVE && !sc.editing) save_open();
        return;
    case M_FOOTSWITCH:
        if (uf.sub) { uf_action(a); return; }
        if (a == UB_PUSH && uf.row < 2u) { uf.sub = (uint8_t)(uf.row + 1u); uf.srow = 0; return; }
        if (a == UB_PUSH) {
            if (uf.editing) ui_gs[uf.row - 2u] = uf.action;
            else {
                uf.action = ui_gs[uf.row - 2u];
                if (!ui_ga_valid(uf.action) && !(uf.action == UI_GA_DEFAULT && !(uf.row & 1u))) uf.action = UI_GA_NONE;
            }
            uf.editing ^= 1u;
        } else if (a == UB_HOME) {
            if (uf.editing) uf.editing = 0;
            else ui_ve_open(M_PATCH, 2);
        } else if (a == UA_SAVE && !uf.editing) save_open();
        return;
    case M_PATHS: ui_paths_action(a); return;
    case M_GLOBAL: if (a == UB_PUSH) global_push(); else if (a == UB_HOME) global_back(); return;
    case M_DIAG:
        if (a == UB_PUSH && ui_shed) ui_restore_shed();
        else if (a != UA_TUNER) diag_close();
        return;
    case M_MOVE: if (a == UB_PUSH) ui_move_drop(); else if (a == UB_HOME) ui_move_cancel(); return;
    }
    switch (a) {
    case UB_FSUP: if (ui_scene_mode) ui_scene_select((ui_scene + 1u) % ui_scene_count); else if (ui_stomp) ui_fs_toggle(1); else ui_preset_step(+1); break;
    case UB_FSDN: if (ui_scene_mode) ui_scene_select((ui_scene + ui_scene_count - 1u) % ui_scene_count); else if (ui_stomp) ui_fs_toggle(0); else ui_preset_step(-1); break;
    case UA_STOMP: ui_stomp_toggle(); break;
    case UB_PUSH: if (ui_mode == M_LIST) list_load(); else ui_push(); break;
    case UB_HOME: if (ui_mode == M_CHAIN) list_open(); else if (ui_mode == M_LIST) list_close();
                  else if ((ui_mode == M_VALVE || ui_mode == M_PATCH) && ui_ve_cancel()) break; else ui_home(); break;
    case UB_FX:
        if (ui_mode == M_LIST) { list_load(); ui_ve_open(M_PATCH, 0); }
        else ui_btn_select(0);
        break;
    case UA_SAVE: save_open(); break;
    case UA_MOVE: ui_vsel = 0; if (ui_mode == M_CHAIN) ui_move_start(); break;
    case UA_TUNER: case UA_FEET: tuner_open(); break;
    case UA_MIDI: midi_open(); break;
    case UA_BYP: ui_byp ^= 1u; break;
    default: if (a >= UB_MOD && a <= UB_REV) ui_btn_select((unsigned)(a - UB_FX)); else if (a >= UA_EDIT && a < UA_EDIT + 6) ui_btn_edit((unsigned)(a - UA_EDIT));
    }
}
/* v75: a footswitch gesture's action */
static void ui_gesture(uint8_t a)
{
    if (!ui_ga_valid(a)) return;
    if (px_act_block(a) >= 0) PRESET.on[px_act_block(a)] ^= 1u;
    else if (a == PX_VALVE_ACTION) PRESET.valve_on ^= 1u;
    else if (a == UI_GA_BYP) ui_byp ^= 1u;
    else if (a == UI_GA_PA || a == UI_GA_PB) ui_path_mute(a == UI_GA_PB);
    else if (a == UI_GA_SWAP) ui_path_swap();
    else if (a == UI_GA_TUNER) ui_action(UA_TUNER);
    else if (a == UI_GA_NEXT) ui_preset_step(+1);
    else if (a == UI_GA_PREV) ui_preset_step(-1);
    else ui_stomp_toggle();
}
static void ui_turn(int dd, int fast)  /* the PARA knob, one detent (fast: turned quickly) */
{
    ui_msg_end();
    ug.clk = 0;
    if (ui_mode == M_SAVE) save_knob(dd);
    else if (ui_mode == M_MIDI) midi_knob(dd);
    else if (ui_mode == M_LIST) list_knob(dd);
    else if (ui_mode == M_DIAG) diag_turn();
    else if (ui_mode == M_TUNER) tuner_ref_turn(dd);              /* v75: the reference A */
    else if (ui_mode == M_GLOBAL) global_turn(dd, fast);
    else if (ui_mode == M_SCENES) ui_scenes_turn(dd, fast);
    else if (ui_mode == M_FOOTSWITCH) ui_foot_turn(dd, fast);
    else if (ui_mode == M_PATHS) up_turn(dd, fast);
    else if (ui_mode == M_PATCH || ui_mode == M_VALVE) ui_ve_turn(dd, fast);
    else ui_knob(dd, fast);
}
static void ui_press(int b, uint32_t now)   /* a button's plain press: at its press, PUSH HOME FX at a short release */
{
    if (ui_mode == M_GLOBAL || ui_mode == M_SCENES || ui_mode == M_FOOTSWITCH || ui_mode == M_PATHS) { ui_action(b); return; }
    if (b == UB_FSUP || b == UB_FSDN) {        /* v42: both footswitches = the tuner. The first acts at once, as always; the
                                                * other one soon after, while the first is still down, takes its step back
                                                * and opens the tuner */
        ug.clk = 0;
        if (ui_scene_mode) {                   /* v100: the scene changes at once; a hold or a double tap takes it back (ui_buttons) */
            const int i = ui_fs_idx(b);
            if (!(ug.fs == b && ug.gt[i] && now - ug.gt[i] < UI_DTAP &&
                  ug.gt_slot[i] == cur_preset && ug.gt_mode[i] == ui_fs_mode())) ug.sc_tap = (uint8_t)ui_scene;
            ug.sc_press = (uint8_t)ui_scene;
            ug.fs = ug.fs_b = (int8_t)b; ug.fs_t = now; ug.fs_set = 0; ug.fs_dir = 0;
            ui_action(b);
            return;
        }
        if (ug.fs >= 0 && ug.fs != b && (ug.held >> ug.fs & 1u) && now - ug.fs_t < UI_FEET) {
            int d = ug.fs_dir;
            ui_whammy_down = 0; ui_fx_let_go();
            ug.fs = -1;
            if (ui_stomp) { if (d) ui_fs_toggle(ui_fs_idx(ug.fs_b)); ui_action(UA_FEET); }   /* v48: the toggle back */
            else if (d) { ui_preset_step(-d); ui_action(UA_FEET); }
            return;
        }
        ug.fs = (int8_t)b; ug.fs_b = (int8_t)b; ug.fs_t = now; ui_stepped = 0; ug.fs_set = 0;
        ui_action(b);
        ug.fs_dir = (int8_t)ui_stepped;
        return;
    }
    if (ui_stomp && (b == UB_FX || (b >= UB_MOD && b <= UB_REV)) && ug.fs_b >= 0 && (ug.held >> ug.fs_b & 1u)) {
        /* v48: a footswitch held in STOMP mode, a block button: assign it (its own toggle at the press taken back) */
        int i = ui_fs_idx(ug.fs_b);
        if (!ug.fs_set) {
            if (ug.fs_dir) ui_fs_toggle(i);
            ug.fs_set = 1;
            ug.fs = -1;
            ug.gt[i] = 0;
        }
        ui_fs_assign(i, b);
        return;
    }
    if (b == UB_PUSH) {                        /* v42: a click on PLAY opens the block at once; a 2nd one soon after: MOVE it */
        if (ug.clk && ui_mode == M_BLOCK && ui_item == 0u && ui_blk == ug.clk_blk) {
            ug.clk = 0;
            ui_mode = M_CHAIN;
            ui_action(UA_MOVE);
            return;
        }
        int chain = ui_mode == M_CHAIN;
        ui_action(UB_PUSH);
        ug.clk = (uint8_t)(chain && ui_mode == M_BLOCK); ug.clk_t = now; ug.clk_blk = (uint8_t)ui_blk;
        return;
    }
    ug.clk = 0;
    ui_action(b);
}
static void ui_buttons(uint32_t now, uint32_t held)   /* every pass: which buttons are down (debounced), bit 1 << UB_x */
{
    uint32_t dn = held & ~ug.held, up = ug.held & ~held;
    ug.held = held;
    if (dn) ui_msg_end();
    ui_msg_tick(now);
    if (ug.clk && now - ug.clk_t >= UI_CLICK2) ug.clk = 0;
    const uint32_t restore = (1u << UB_FX) | (1u << UB_PUSH);
    if (ui_mode == M_CHAIN && ui_shed && (held & restore) == restore && (dn & restore) &&
        ((dn & (1u << UB_FX)) || !ug.fired[UB_FX]) && ((dn & (1u << UB_PUSH)) || !ug.fired[UB_PUSH])) {
        ui_restore_shed();
        ug.fired[UB_FX] = ug.fired[UB_PUSH] = 1;
        ug.clk = 0;
        dn &= ~restore;
    }
    if (ui_mode == M_CHAIN || UI_PAGE || ui_mode == M_VALVE || ui_mode == M_PATCH || ui_mode == M_LIST) {   /* HOME together with another button, in either order */
        static const uint8_t WITH[3][2] = {{UB_FX, UA_MIDI}, {UB_CAB, UA_STOMP}, {UB_PUSH, UA_BYP}};
        for (int i = 0; i < 3; i++) {
            const int b = WITH[i][0];
            const uint32_t both = 1u << UB_HOME | 1u << b;
            if ((held & both) != both || !(dn & both) || (!(dn >> UB_HOME & 1u) && ug.fired[UB_HOME]) || (!(dn >> b & 1u) && ug.fired[b])) continue;
            ug.fired[UB_HOME] = ug.fired[b] = 1; ug.clk = 0;
            dn &= ~both;
            ui_action(WITH[i][1]);
            break;
        }
    }
    for (int b = 0; b < UB_N; b++) {
        const int fsw = b == UB_FSUP || b == UB_FSDN;
        const int timed = !fsw;        /* (these have a hold: they act at the release) */
        const uint32_t hold = b == UB_PUSH ? UI_HOLD_PUSH : b == UB_HOME ? UI_HOLD_HOME : UI_HOLD_EDIT;
        const int momentary = fsw && ui_stomp && (ui_fs_get(ui_fs_idx(b)) == UI_FS_WHAMMY || fx_mom(ui_fs_idx(b)));
        if (fsw && (up >> b & 1u)) {
            ui_whammy_down &= (uint8_t)~(1u << ui_fs_idx(b));
            if (fx_mom(ui_fs_idx(b))) ui_fx_release(ui_fs_idx(b));
        }
        if (dn >> b & 1u) {
            const uint8_t tap_slot = (uint8_t)cur_preset, tap_mode = ui_fs_mode();
            if (momentary) ug.gt[ui_fs_idx(b)] = 0;
            ug.t[b] = now; ug.fired[b] = (uint8_t)momentary;
            if (fsw) memcpy(ug.gs, ui_gs, 4);
            if (!timed) ui_press(b, now);
            else if (b >= UB_FX && ui_stomp && ug.fs_b >= 0 && (held >> ug.fs_b & 1u)) { ui_press(b, now); ug.fired[b] = 1; }   /* (it assigns the held footswitch: at once) */
            if (fsw && !momentary && ui_mode != M_TUNER && ui_mode != M_DIAG && ui_mode != M_GLOBAL && ui_mode != M_SCENES && ui_mode != M_FOOTSWITCH && ui_mode != M_PATHS) {
                const int i = ui_fs_idx(b);
                if (ug.fs != b) { ug.gt[0] = ug.gt[1] = 0; }             /* (both footswitches: the tuner; no tap of either counts) */
                else if (tap_mode && ug.gt_mode[i] == tap_mode && ug.gt_slot[i] == tap_slot &&
                         ug.gt[i] && now - ug.gt[i] < UI_DTAP && ui_ga_valid(ui_ga_resolve(2u * i, ug.gs[2 * i]))) {
                    ug.gt[i] = 0;
                    ug.fired[b] = 1;
                    ug.fs = -1;
                    if (ui_scene_mode) ui_scene_select(ug.sc_tap);   /* v100: back to the scene before the first tap */
                    ui_gesture(ui_ga_resolve(2u * i, ug.gs[2 * i]));
                }
                else {
                    ug.gt[i] = tap_mode ? now : 0;
                    ug.gt_slot[i] = tap_slot;
                    ug.gt_mode[i] = tap_mode;
                }
            }
        }
        else if (timed && (held >> b & 1u) && !ug.fired[b] && now - ug.t[b] >= hold) {
            ug.fired[b] = 1; ug.clk = 0;
            ui_action(b == UB_PUSH ? UA_SAVE : b == UB_HOME ? UA_TUNER : UA_EDIT + b - UB_FX);
        }
        else if (fsw && !momentary && (held >> b & 1u) && !ug.fired[b] && ug.fs == b && !ug.fs_set && ui_mode != M_TUNER && ui_mode != M_DIAG && ui_mode != M_GLOBAL && ui_mode != M_SCENES && ui_mode != M_FOOTSWITCH && ui_mode != M_PATHS &&
                 ui_ga_valid(ug.gs[2 * ui_fs_idx(b) + 1]) && now - ug.t[b] >= UI_HOLD_FS) {   /* v75: a hold: the press's own step is taken back, then the action */
            const int i = ui_fs_idx(b);
            ug.fired[b] = 1; ug.gt[i] = 0;
            if (ui_scene_mode) ui_scene_select(ug.sc_press);   /* v100: the press's scene step taken back */
            else if (ug.fs_dir) { if (ui_stomp) ui_fs_toggle(i); else ui_preset_step(-ug.fs_dir); }
            ug.fs = -1;
            ui_gesture(ug.gs[2 * i + 1]);
        }
        if ((up >> b & 1u) && timed && !ug.fired[b]) ui_press(b, now);
    }
    if (ui_byp || ui_mode == M_TUNER || !ui_whammy_enabled()) ui_whammy_down = 0;
    ui_fx_service();
}

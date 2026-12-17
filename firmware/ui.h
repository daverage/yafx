/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket X — UI v5 (YAFX): colour fields. The screen takes the colour of what it shows: PLAY the colour of the preset's
 * leading effect, an effect's page its own, the tuner green when in tune, an overload red. Names and values are as large as the
 * screen allows; every effect is an icon (docs/edicons.js). No flicker: nothing is cleared, every element is a fixed box redrawn
 * in one pixel stream, and only when it changed.
 *
 *  PLAY                                   EDIT (an effect)
 *  +------------------------------+       +------------------------------+
 *  | 21    DSP 42%  Vol 80  [] 78%|       | (icon) Ensemble           On |  all in the effect's colour
 *  |                              |       | Attack                       |  the selected setting
 *  |  String                      |       |  35                          |  its value (dark while the knob changes it)
 *  |  pad                         |       |                              |
 *  | +3 dB            Hold to save|       |                              |
 *  | [][][][][][][][][][]         |  the  | [##] [# ] [##] [# ] [##]     |  all its settings, the selected one cream
 *  | Ensemble                  On |  chain| 21  Push: edit       DSP 42% |
 *  +------------------------------+       +------------------------------+
 *
 * Controls (ui_buttons, ui_turn and ui_action below: the main loop and the simulator both use them):
 * KNOB = select / adjust; PUSH = open / edit / confirm; HOME = back to PLAY, on PLAY the preset list (v42), hold 0.7 s =
 * tuner, release and hold again = GLOBAL; FOOTSWITCHES = next / previous preset, both together = tuner (v42);
 * AMP CAB DLY REV MOD = that block's page (press again = on/off); FX = the next of GT, BST, CMP, SFX, EQ in the
 * preset's chain order (v42). Hold PUSH = SAVE (into one of the 52 slots, in flash). Hold FX = MIDI.
 * Double-click PUSH on PLAY = MOVE the selected block: KNOB moves it along the chain, PUSH drops it, HOME puts it back.
 * Patch volume is independent of the gate, on PATCH SETTINGS (FX after Valve Level).
 * v48: hold CAB = STOMP mode on / off (PATCH mode: the footswitches change presets). In STOMP mode each footswitch
 * switches what the preset assigns it: a block on / off, or BYPASS (the dry guitar, DSP off); both together = tuner.
 * To assign: hold the footswitch and press a block button (MOD AMP CAB DLY REV), or FX to step through GT BST CMP PIT SYN SFX EQ
 * MOD DLY REV, BYPASS, nothing (v75: BST, PRE / BOOST, is a block like the others). The assignment is part of the preset (EDITED, hold PUSH to save).
 */
#pragma once
#include "px_scene.h"

enum { M_CHAIN, M_BLOCK, M_EDIT, M_TUNER, M_SAVE, M_MOVE, M_MIDI, M_LIST, M_DIAG, M_VALVE, M_GLOBAL, M_PATCH, M_SCENES, M_FOOTSWITCH };
static uint32_t st_gen;                 /* bumped on each save: the "EDITED" reference reloads */
static void st_get(uint32_t k, px_preset_t *p);
static int st_save(uint32_t k, const px_preset_t *p);
static int st_save_fs(uint32_t k, const px_preset_t *p, uint8_t fs);   /* v48: with the footswitches' assignment */
static void st_scene_of(uint32_t k, px_scene_record *scene);
static int st_save_scene(uint32_t k, const px_preset_t *p, uint8_t fs, const uint8_t *gs,
                         const px_scene_record *scene, uint8_t mode);
static int ui_gs_diff(void);
static uint8_t st_fs_of(uint32_t k);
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
#define UI_PAGE (ui_mode == M_BLOCK || ui_mode == M_EDIT)   /* the block page has the focus */

#define C_OFF  UI_SEL                  /* a block switched off */
#define C_LINE UI_LINE                 /* thin lines */
#define C_BAR  UI_LINE                 /* the empty part of a bar */
#define C_INK  UI_BG                   /* dark text on a colour */
#include "ui_colors.h"                 /* BLK_COL: the blocks' colours (also the web editor's, px_editor.h) */

/* geometry (font heights: FT_SM 15, FT_MD 23, FT_NM 35, FT_HG 55, FT_XL 86, the icons 20 px) */
#define P_TOP    8u                    /* PLAY: number, load, volume, battery */
#define P_NAME_Y 33u                   /* PLAY: the name, up to P_INFO_Y */
#define P_INFO_Y 146u                  /* PLAY: scene, footswitches or patch level; "Hold to save" */
#define T_Y0     166u                  /* PLAY: the chain, 10 cells */
#define T_W      24u
#define T_H      40u
#define P_SEL_Y  211u                  /* PLAY: the selected effect */
#define E_LBL_Y  40u                   /* EDIT: the selected setting's name */
#define E_VAL_Y  66u                   /* EDIT: its value */
#define E_VAL_H  88u
#define E_BAR_Y  162u                  /* EDIT: a bar for each setting */
#define E_BAR_H  48u
#define F_Y      218u                  /* the bottom line of every page but PLAY */
#define ST_W     66u                   /* the load figure's box (wide enough for "Safe 999%" and "Peak 999%") */
#define ST_PX    52u                   /* its x on PLAY */
#define ST_EX    162u                  /* its x on an effect's page */
#define C_ALERT  UI_ALERT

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
static uint16_t ui_shade(uint16_t c) { return ft_mix(C_INK, c, 4); }   /* a block's colour, darker: the empty part of a bar on it */
/* the colour a preset is known by: that of its leading effect, the first of these that is on; none is on: cream */
static uint16_t ui_color_of(const px_preset_t *p)
{
    static const uint8_t LEAD[PX_NBLK] = {PX_B_SYN, PX_B_PITCH, PX_B_DRIVE, PX_B_MOD, PX_B_FILTER, PX_B_SFX, PX_B_BST, PX_B_EQ, PX_B_COMP, PX_B_GATE};
    for (int i = 0; i < PX_NBLK; i++) if (p->on[LEAD[i]]) return BLK_COL[LEAD[i]];
    return UI_TXT;
}
/* words as large as they fit in a box: one or two lines, from the largest font that fits (digits: FT_XL first), in one pass */
static int ui_digits(const char *s) { for (; *s; s++) if (!((*s >= '0' && *s <= '9') || *s == '+' || *s == '-' || *s == '.')) return 0; return 1; }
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
    if (ui_digits(s) && ft_width(&FT_XL, s) <= w && FT_XL.h <= h) f = &FT_XL;
    else for (k = 0; k < 3u; k++) {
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
static void ui_icon(uint32_t x, uint32_t y, int b, uint16_t fg, uint16_t bg)   /* a block's icon, 20 x 20 */
{
    const char g[2] = {(char)('0' + b), 0};
    ft_box(x, y, 20, g, &FT_IC, fg, bg, 0);
}

/* what the load figure stands for: the overload banner (BYPASS), a late block (the figure in red), little headroom left
 * (v42: the figure in amber) */
enum { UI_ST_NORM, UI_ST_LATE, UI_ST_BYPASS, UI_ST_HIGH };
#define UI_LOAD_HIGH 80u               /* above this load the figure turns amber */

/* ---- cache of what is on screen ---- */
static struct {
    int full, screen;                  /* screen: 0 PLAY, 1 EDIT, 2.. the settings pages, -1 another page was drawn over it */
    uint32_t preset, vol; char name[14];
    int dirty;
    uint16_t field;                    /* PLAY's colour */
    char play_info[40];
    uint8_t tile_on[PX_NBLK], tile_sel[PX_NBLK], tile_blk[PX_NBLK], tile_mv[PX_NBLK];
    int info_b, info_t, info_on, info_m;
    int blk, type, item, mode, on;
    uint8_t val[PX_NPAR];
    int hint; uint32_t bnum;
    char status[12]; int status_kind;
} uc;
static void ui_invalidate(void) { uc.full = 1; }
static void ui_page_redraw(void) { lcd_rect(0, 0, 240, 240, UI_BG); uc.screen = -1; ui_invalidate(); }
/* a message left on screen for UI_MSG_MS (SAVED, an error) without stalling the main loop: ui_buttons times it (it runs
 * every pass) and then calls ui_msg_then (NULL: redraw the page). Until then the screen is held: ui_render and ui_status
 * draw nothing. A button pressed or the knob turned meanwhile ends it at once, then acts as usual. */
#define UI_MSG_MS 700u
static int ui_byp_shown = -1;          /* the full-screen BYPASS (ui_byp_draw): what it shows, -1 not up */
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
static int ui_np(void) { return px_nparams((int)ui_blk, PRESET.type[ui_blk]); }
static int ui_nitems(void) { return 2 + ui_np(); }     /* 0 = type, 1 = on/off, 2.. = parameters */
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
/* battery, top right of PLAY: a cell and "78%", "USB" when the 5 V supply is there, "--" while there is no reading; on red when low */
static int ui_battery(int *usb)        /* the battery's percent (-1: no reading); usb: the 5 V supply is there */
{
    *usb = bat_usb_mv > 4300;
    return bat_pct >= 0 ? bat_pct : bat_mv ? bat_percent(bat_mv) : -1;
}
static void draw_battery(int force)
{
    static int last = -100;
    int usb, pct = ui_battery(&usb), key = usb ? 1000 + (pct < 0 ? 0 : pct) : pct;
    if (!force && key == last) return;
    last = key;
    const int low = !usb && pct >= 0 && pct <= 15;
    const uint16_t bg = low ? C_ALERT : uc.field, fg = low || uc.field == C_ALERT ? UI_TXT : C_INK;
    const uint32_t x = 176u, y = P_TOP + 4u;            /* the cell: 18 x 10 and its tip */
    lcd_rect(x - 4u, P_TOP, 60, 4, bg); lcd_rect(x - 4u, y + 10u, 60, 4, bg);
    lcd_rect(x - 4u, y, 4, 10, bg);
    lcd_rect(x, y, 18, 1, fg); lcd_rect(x, y + 9u, 18, 1, fg); lcd_rect(x, y + 1u, 1, 8, fg); lcd_rect(x + 17u, y + 1u, 1, 8, fg);
    lcd_rect(x + 18u, y, 2, 3, bg); lcd_rect(x + 18u, y + 3u, 2, 4, fg); lcd_rect(x + 18u, y + 7u, 2, 3, bg);
    const uint32_t f = pct < 0 ? (usb ? 16u : 0u) : (uint32_t)pct * 16u / 100u;
    if (f) lcd_rect(x + 1u, y + 1u, f, 8, fg);
    if (f < 16u) lcd_rect(x + 1u + f, y + 1u, 16u - f, 8, bg);
    char b[8] = "USB";
    if (!usb && pct < 0) { b[0] = '-'; b[1] = '-'; b[2] = 0; }
    else if (!usb) { num3(b, (uint32_t)pct); b_str(b, "%"); }
    lcd_rect(x + 20u, y, 4, 10, bg);
    ft_box(x + 24u, P_TOP + 1u, 32, b, &FT_SM, fg, bg, 0);
}

/* ---- status bar / footer, shared ---- */
static px_preset_t ui_ref;             /* what the current slot holds */
static px_scene_sound ui_sounds[PX_SCENES];
static char ui_scene_names[PX_SCENES][PX_SCENE_NAME];
static uint8_t ui_scene_start, ui_scene, ui_scene_mode, ui_scene_recall;
static uint8_t ui_scene_count = PX_SCENES;
static uint32_t ui_scene_revision;

static void ui_scene_pack(px_preset_t *base, px_scene_record *record)
{
    *base = PRESET;
    memset(record, 0, sizeof *record);
    record->start = (uint8_t)(ui_scene_start | (ui_scene_start && ui_scene_count == 2u ? PX_SCENE_TWO : 0u));
    if (!ui_scene_start) return;
    px_scene_sound active;
    px_scene_capture(&active, &PRESET);
    memcpy(record->name, ui_scene_names, sizeof record->name);
    unsigned other = 0;
    for (unsigned i = 0; i < PX_SCENES; i++) {
        const px_scene_sound *sound = i == ui_scene ? &active : &ui_sounds[i];
        if (i + 1u == ui_scene_start) px_scene_apply(base, sound);
        else record->other[other++] = *sound;
    }
}

static void ui_scene_load(const px_scene_record *record)
{
    uc.hint = -1;
    ui_scene_revision++;
    ui_scene_start = record->start & (PX_SCENE_TWO - 1u);
    ui_scene_count = record->start & PX_SCENE_TWO ? 2u : PX_SCENES;
    ui_scene = ui_scene_start ? ui_scene_start - 1u : 0u;
    if (!ui_scene_start) ui_scene_mode = 0;
    memcpy(ui_scene_names, record->name, sizeof ui_scene_names);
    unsigned other = 0;
    for (unsigned i = 0; i < PX_SCENES; i++) {
        if (!ui_scene_start || i == ui_scene) px_scene_capture(&ui_sounds[i], &PRESET);
        else ui_sounds[i] = record->other[other++];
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
    if (!ui_scene_start || count == ui_scene_count || (count != 2u && count != PX_SCENES)) return;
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
    uc.hint = -1;
    ui_scene_revision++;
}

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
           ui_fs != st_fs_of(cur_preset) || ui_gs_diff();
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
    return st_save_scene(k, &base, ui_fs, ui_gs, &scene, ui_fs_mode());
}

static int ui_gs_diff(void) { uint8_t s[4]; st_gs_of(cur_preset, s); return memcmp(s, ui_gs, 4) != 0; }
enum { UI_GA_BYP = 12, UI_GA_NONE = 15, UI_GA_TUNER = 16, UI_GA_NEXT = 17, UI_GA_PREV = 18, UI_GA_MODE = 19, UI_GA_DEFAULT = 0xFF };
static int ui_ga_valid(uint32_t a) { return a < PX_NBLK || a == PX_VALVE_ACTION || a == UI_GA_BYP || (a >= UI_GA_TUNER && a <= UI_GA_MODE); }
static uint8_t ui_ga_resolve(unsigned gesture, uint8_t action)
{
    if (action == UI_GA_DEFAULT) return gesture & 1u ? UI_GA_NONE : UI_GA_NEXT;
    return ui_ga_valid(action) ? action : UI_GA_NONE;
}
/* v48: STOMP mode (the footswitches' assignment: below, at ui_fs_toggle) */
#define UI_FS_BYP    12u              /* (the same code as the gesture's UI_GA_BYP) */
#define UI_FS_WHAMMY 13u
#define UI_FS_NONE   15u
#define UI_HOLD_CAB 800u               /* hold CAB: STOMP mode on / off */
static uint8_t ui_stomp, ui_byp;       /* STOMP mode; BYPASS engaged (the main loop hands it to the audio) */
static uint8_t ui_whammy_down;       /* one bit per footswitch, cleared on release */
static void ui_scene_switches(int enabled)
{
    ui_scene_mode = (uint8_t)enabled;
    if (enabled) ui_stomp = ui_byp = ui_whammy_down = 0;
}
/* v100: the footswitch mode is saved with each preset (px_store.h, ST_MODE_OFF): 0 PATCH, 1 STOMP, 2 SCENE */
static uint8_t ui_fs_mode(void) { return ui_scene_mode ? 2u : ui_stomp ? 1u : 0u; }
static void ui_fs_mode_load(uint8_t m)          /* after ui_scene_load; m > 2 (none saved): the mode stays as it is */
{
    ui_whammy_down = 0;
    if (m > 2u) return;
    ui_scene_mode = m == 2u && ui_scene_start;
    ui_stomp = m == 1u;
    if (!ui_stomp) ui_byp = 0;
}
static int ui_fs_valid(uint32_t t) { return t < PX_NBLK || t == PX_VALVE_ACTION || t == UI_FS_BYP || t == UI_FS_WHAMMY; }
static uint32_t ui_fs_get(int i) { uint32_t t = (uint32_t)(ui_fs >> (4 * i)) & 15u; return ui_fs_valid(t) ? t : UI_FS_NONE; }   /* (v75: 10 blocks, 0..9, 9 BST; 10 is PX_VALVE_ACTION; 11 means nothing) */
static int ui_whammy_enabled(void)
{
    return ui_stomp && PRESET.on[PX_B_PITCH] && PRESET.type[PX_B_PITCH] == PX_PIT_WHAMMY
        && (ui_fs_get(0) == UI_FS_WHAMMY || ui_fs_get(1) == UI_FS_WHAMMY);
}
static int ui_whammy_unison(void)
{
    return ui_whammy_enabled() && (!ui_whammy_down || ui_byp);
}
static uint16_t ui_ink(void) { return uc.field == C_ALERT ? UI_TXT : C_INK; }   /* PLAY's text colour */
static void draw_status(int force)
{
    if (uc.screen != 0) return;
    if (force || uc.vol != master_vol) {
        char b[10] = "VOL "; num3(b + 4, master_vol);
        ft_box(122, P_TOP + 1u, 46, b, &FT_SM, ui_ink(), uc.field, 0);
        uc.vol = master_vol;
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
static uint16_t ui_page_bg(void);
static uint16_t ui_page_fg(void);
static void ui_status(const char *s, int kind)
{
    if (ui_mode == M_TUNER || ui_mode == M_SAVE || ui_mode == M_MIDI || ui_mode == M_LIST || ui_mode == M_DIAG || ui_mode == M_GLOBAL || ui_mode == M_SCENES || ui_mode == M_FOOTSWITCH) return;
    if (ui_msg || ui_byp_shown >= 0 || uc.screen > 1) {   /* the screen is held (a message, BYPASS) or a settings page is up: kept for PLAY */
        for (int i = 0; i < 12; i++) { uc.status[i] = s[i]; if (!s[i]) break; }
        uc.status[11] = 0; uc.status_kind = kind;
        return;
    }
    int same = uc.status_kind == kind;
    for (int i = 0; i < 12; i++) { if (uc.status[i] != s[i]) same = 0; if (!s[i]) break; }
    if (same && !uc.full) return;
    int was = uc.status_kind;
    for (int i = 0; i < 12; i++) { uc.status[i] = s[i]; if (!s[i]) break; }
    uc.status[11] = 0;
    uc.status_kind = kind;
    if ((was == UI_ST_BYPASS) != (kind == UI_ST_BYPASS)) { uc.full = 1; return; }   /* an overload comes or goes: the whole page changes colour */
    /* plain on the page's colour; on a dark chip in amber when high, on a red one when a block ran late */
    uint16_t bg = kind == UI_ST_LATE ? C_ALERT : kind == UI_ST_HIGH ? C_INK : uc.screen ? ui_page_bg() : uc.field;
    uint16_t fg = kind == UI_ST_LATE ? UI_TXT : kind == UI_ST_HIGH ? UI_ACC : uc.screen ? ui_page_fg() : ui_ink();
    if (uc.screen) ft_box(ST_EX, F_Y, ST_W, s, &FT_SM, fg, bg, kind == UI_ST_NORM ? 2 : 1);
    else ft_box(ST_PX, P_TOP + 1u, ST_W, s, &FT_SM, fg, bg, 1);
}
/* an effect's page: its colour, dark ink on it; switched off: dark, with its colour for the text that names it; overload: red */
static uint16_t ui_page_bg(void) { return uc.status_kind == UI_ST_BYPASS ? C_ALERT : PRESET.on[ui_blk] ? BLK_COL[ui_blk] : UI_PANEL; }
static uint16_t ui_page_fg(void) { return uc.status_kind != UI_ST_BYPASS && PRESET.on[ui_blk] ? C_INK : UI_TXT; }
static const char *const UI_BN[PX_NBLK] = {"GATE", "DYNAMICS", "PITCH", "SYNTH", "SPECIAL", "EQ", "MOD", "DRIVE", "FILTER", "BOOST"};   /* the editor's names, docs/edicons.js */
static const char *ui_sw_name(uint32_t t) { return t < PX_NBLK ? UI_BN[t] : t == PX_VALVE_ACTION ? "VALVE" : t == UI_FS_BYP ? "BYPASS" : t == UI_FS_WHAMMY ? "WHAMMY" : "--"; }
static void draw_hint(int force)       /* EDIT's bottom line: the preset's number and what the controls do */
{
    const int alert = uc.status_kind == UI_ST_BYPASS, key = (int)ui_mode | alert << 4 | (int)ui_item << 5;
    if (!force && uc.hint == key) return;
    uc.hint = key;
    char t[40]; num2(t, cur_preset + 1u);
    b_str(t, alert ? "   OVERLOAD: SWITCH OFF" : ui_mode == M_EDIT ? "   PUSH: DONE" : ui_item == 1u ? "   PUSH: ON / OFF" : "   PUSH: EDIT");
    lcd_rect(0, F_Y, 12, 15, ui_page_bg());
    ft_box(12, F_Y, ST_EX - 12u, t, &FT_SM, ui_page_fg(), ui_page_bg(), 0);
}

/* ===================================================== PLAY ======== */
static const char *ui_type_label(int b, int t)   /* (v75: a retired type never reaches the screen: px_preset_canonical turns it into a live type, off) */
{ return px_type_name(b, t); }
static void ui_play_info(char *t)      /* the line under the name: the overload, what the footswitches do, or the patch level */
{
    t[0] = 0;
    if (uc.status_kind == UI_ST_BYPASS) { b_str(t, "OVERLOAD: SWITCH AN EFFECT OFF"); return; }
    if (ui_shed) { b_str(t, "FX + PUSH: RESTORE EFFECTS"); return; }
    if (ui_scene_start) {
        char a[2] = {(char)('A' + ui_scene), 0};
        if (!ui_scene_names[ui_scene][0]) b_str(t, "SCENE ");
        b_str(t, a);
        if (ui_scene_names[ui_scene][0]) { b_str(t, "  "); b_str(t, ui_scene_names[ui_scene]); }
        if (ui_stomp) b_str(t, "  ");
    }
    if (ui_stomp) { b_str(t, "L "); b_str(t, ui_sw_name(ui_fs_get(0))); b_str(t, "  R "); b_str(t, ui_sw_name(ui_fs_get(1))); }
    if (!t[0]) { ui_db_tenths(t, ((int)PRESET.patch_volume - 50) * 3); b_str(t, " DB"); }
}
static void draw_play_top(int force)
{
    const uint16_t bg = uc.field, fg = ui_ink();
    if (force || uc.preset != cur_preset) {
        char b[4]; num2(b, cur_preset + 1u);
        ft_box(12, P_TOP - 2u, 34, b, &FT_MD, fg, bg, 0);
        uc.preset = cur_preset;
    }
    int nchg = force;
    for (int i = 0; i < 14; i++) if (uc.name[i] != PRESET.name[i]) nchg = 1;
    if (nchg) {
        ui_big(P_NAME_Y, P_INFO_Y - P_NAME_Y, PRESET.name, fg, bg);
        for (int i = 0; i < 14; i++) uc.name[i] = PRESET.name[i];
    }
    char info[40];
    memset(info, 0, sizeof info);
    ui_play_info(info);
    const int alert = uc.status_kind == UI_ST_BYPASS, d = ui_dirty() && !alert && !ui_shed;   /* the sound differs from its saved slot */
    if (force || d != uc.dirty || memcmp(uc.play_info, info, sizeof info)) {
        ft_box(12, P_INFO_Y, d ? 144u : 228u, info, &FT_SM, fg, bg, 0);
        if (d) ft_box(156, P_INFO_Y, 84, "HOLD TO SAVE", &FT_SM, UI_TXT, C_INK, 1);
        memcpy(uc.play_info, info, sizeof info); uc.dirty = d;
    }
}
/* ---- the chain: cell i shows block PRESET.order[i]: its colour when it is on, a cream frame on the selected one ---- */
static void draw_tile(int i)
{
    int b = PRESET.order[i];
    const uint32_t x = (uint32_t)i * T_W, y = T_Y0;
    int on = PRESET.on[b] != 0, sel = (b == (int)ui_blk), mv = sel && ui_mode == M_MOVE;
    const uint16_t bg = mv ? UI_TXT : on ? BLK_COL[b] : C_OFF, fg = on || mv ? C_INK : UI_DIM, fr = sel ? UI_TXT : bg;
    lcd_rect(x, y, T_W, 3, fr); lcd_rect(x, y + T_H - 3u, T_W, 3, fr);
    lcd_rect(x, y + 3u, 2, T_H - 6u, fr); lcd_rect(x + T_W - 2u, y + 3u, 2, T_H - 6u, fr);
    lcd_rect(x + 2u, y + 3u, 20, 7, bg); lcd_rect(x + 2u, y + 30u, 20, 7, bg);
    ui_icon(x + 2u, y + 10u, b, fg, bg);
    uc.tile_on[i] = (uint8_t)on; uc.tile_sel[i] = (uint8_t)sel; uc.tile_blk[i] = (uint8_t)b; uc.tile_mv[i] = (uint8_t)mv;
}
static void draw_tiles(int force)
{
    ui_order_fix();
    for (int i = 0; i < PX_NBLK; i++) {
        int b = PRESET.order[i], on = PRESET.on[b] != 0, sel = (b == (int)ui_blk), mv = sel && ui_mode == M_MOVE;
        if (force || uc.tile_blk[i] != b || uc.tile_on[i] != on || uc.tile_sel[i] != sel || uc.tile_mv[i] != mv) draw_tile(i);
    }
}
static void draw_info(int force)       /* the selected effect: its type, on / off */
{
    int b = (int)ui_blk, t = PRESET.type[b], on = PRESET.on[b] != 0, mv = ui_mode == M_MOVE;
    if (!force && uc.info_b == b && uc.info_t == t && uc.info_on == on && uc.info_m == mv) return;
    ft_box(12, P_SEL_Y, 168, ui_type_label(b, t), &FT_MD, on ? BLK_COL[b] : UI_DIM, UI_BG, 0);
    lcd_rect(180, P_SEL_Y, 60, 6, UI_BG); lcd_rect(180, P_SEL_Y + 21u, 60, 2, UI_BG);
    ft_box(180, P_SEL_Y + 6u, 48, mv ? "MOVE" : on ? "ON" : "OFF", &FT_SM, mv ? UI_TXT : on ? BLK_COL[b] : UI_DIM, UI_BG, 2);
    lcd_rect(228, P_SEL_Y + 6u, 12, 15, UI_BG);
    uc.info_b = b; uc.info_t = t; uc.info_on = on; uc.info_m = mv;
}

/* ===================================================== EDIT ======== */
static void draw_head(void)             /* the icon, the type (the effect's name while the type is selected), on / off */
{
    const uint16_t bg = ui_page_bg(), fg = ui_page_fg();
    const int on = PRESET.on[ui_blk] != 0 || uc.status_kind == UI_ST_BYPASS;   /* (on red: in its text colour) */
    ui_icon(12, 10, (int)ui_blk, on ? fg : BLK_COL[ui_blk], bg);
    ft_box(40, 9, 158, ui_item ? ui_type_label((int)ui_blk, PRESET.type[ui_blk]) : ui_block_name((int)ui_blk), &FT_MD, on ? fg : BLK_COL[ui_blk], bg, 0);
    ft_box(198, 14, 30, PRESET.on[ui_blk] ? "ON" : "OFF", &FT_SM, fg, bg, 2);
}
static void draw_value(int label)      /* the selected item, as large as it fits; dark while the knob changes it */
{
    const int ed = ui_mode == M_EDIT, k = (int)ui_item - 2, t = PRESET.type[ui_blk];
    const uint16_t bg = ed ? (PRESET.on[ui_blk] ? C_INK : UI_TXT) : ui_page_bg();
    const uint16_t fg = ed ? (PRESET.on[ui_blk] ? BLK_COL[ui_blk] : C_INK) : ui_page_fg();
    char b[16];
    if (label) {
        lcd_rect(0, E_LBL_Y - 2u, 240, 2, bg); lcd_rect(0, E_LBL_Y + 23u, 240, E_VAL_Y - E_LBL_Y - 23u, bg);
        lcd_rect(0, E_LBL_Y, 12, 23, bg);
        char n[24] = "TYPE";                           /* "Type  3 / 8" on a block of several types */
        uint32_t at = 0, all = 0;                      /* (a retired type has no name) */
        for (int q = 0; q < px_ntypes((int)ui_blk); q++) if (px_type_name((int)ui_blk, q)[0]) { all++; if (q <= t) at++; }
        if (all > 1u) { b_str(n, "  "); b_num(n, at); b_str(n, " / "); b_num(n, all); }
        ft_box(12, E_LBL_Y, 228, k >= 0 ? px_param_name((int)ui_blk, t, k) : ui_item ? "EFFECT" : n, &FT_MD, fg, bg, 0);
    }
    if (k < 0) { ui_big(E_VAL_Y, E_VAL_H, ui_item ? (PRESET.on[ui_blk] ? "ON" : "OFF") : ui_type_label((int)ui_blk, t), fg, bg); return; }
    uint32_t v = PRESET.p[ui_blk][k]; if (v > 100u) v = 100u;
    if (!px_param_text((int)ui_blk, t, k, (int)v, b)) num3(b, v);   /* "+5TH", "440 MS"... */
    ui_big(E_VAL_Y, E_VAL_H, b, fg, bg);
}
static void draw_bar(int k)            /* setting k's bar */
{
    const int np = ui_np(), sel = (int)ui_item == k + 2;
    const uint32_t w = (216u - 4u * (uint32_t)(np - 1)) / (uint32_t)np, x = 12u + (uint32_t)k * (w + 4u);
    uint32_t v = PRESET.p[ui_blk][k]; if (v > 100u) v = 100u;
    const uint32_t h = v * E_BAR_H / 100u;
    const int on = PRESET.on[ui_blk] != 0;
    if (h < E_BAR_H) lcd_rect(x, E_BAR_Y, w, E_BAR_H - h, on ? ui_shade(ui_page_bg()) : C_BAR);
    if (h) lcd_rect(x, E_BAR_Y + E_BAR_H - h, w, h, sel ? UI_TXT : on ? C_INK : UI_DIM);
    uc.val[k] = (uint8_t)PRESET.p[ui_blk][k];
}
static void draw_edit(int force)
{
    const int type = PRESET.type[ui_blk], np = ui_np(), on = PRESET.on[ui_blk] != 0, item = (int)ui_item;
    if (force || uc.blk != (int)ui_blk || uc.type != type || uc.on != on || uc.bnum != cur_preset) {
        const uint16_t bg = ui_page_bg();
        if (force || uc.blk != (int)ui_blk || uc.on != on || uc.bnum != cur_preset) {   /* the page's colour: its edges */
            lcd_rect(0, 0, 240, 9, bg); lcd_rect(0, 32, 240, E_LBL_Y - 34u, bg);
            lcd_rect(0, 9, 12, 23, bg); lcd_rect(12, 9, 20, 1, bg); lcd_rect(12, 30, 20, 2, bg); lcd_rect(32, 9, 8, 23, bg);
            lcd_rect(198, 9, 42, 5, bg); lcd_rect(198, 29, 42, 3, bg); lcd_rect(228, 14, 12, 15, bg);
            lcd_rect(0, E_VAL_Y + E_VAL_H, 240, E_BAR_Y - E_VAL_Y - E_VAL_H, bg);
            lcd_rect(0, E_BAR_Y + E_BAR_H, 240, F_Y - E_BAR_Y - E_BAR_H, bg);
            lcd_rect(ST_EX, F_Y, ST_W, 15, bg); lcd_rect(ST_EX + ST_W, F_Y, 240u - ST_EX - ST_W, 15, bg); lcd_rect(0, F_Y + 15u, 240, 240u - F_Y - 15u, bg);
            uc.hint = -1;
            if (!force) { char t[12]; memcpy(t, uc.status, sizeof t); const int full = uc.full; uc.full = 1; ui_status(t, uc.status_kind); uc.full = full; }
        }
        uc.blk = (int)ui_blk; uc.type = type; uc.item = item; uc.mode = (int)ui_mode; uc.on = on; uc.bnum = cur_preset;
        draw_head(); draw_value(1);
        lcd_rect(0, E_BAR_Y, 240, E_BAR_H, bg);
        for (int k = 0; k < np; k++) draw_bar(k);
        return;
    }
    int value = 0;
    if (uc.item != item || uc.mode != (int)ui_mode) {    /* the selection moved, or the knob now changes it */
        const int old = uc.item;
        uc.item = item; uc.mode = (int)ui_mode;
        if (!old != !item) draw_head();
        if (old != item) {
            if (old >= 2 && old - 2 < np) draw_bar(old - 2);
            if (item >= 2) draw_bar(item - 2);
        }
        draw_value(1);
        value = 1;
    }
    for (int k = 0; k < np; k++) if (uc.val[k] != PRESET.p[ui_blk][k]) { draw_bar(k); if (!value && k == item - 2) draw_value(0); }
}

static void ui_page_header(const char *title)   /* a settings page: cleared, its title */
{
    lcd_rect(0, 0, 240, 240, UI_BG);
    ft_box(12, 7, 228, title, &FT_MD, UI_TXT, UI_BG, 0);
}
static void ui_hint(const char *s) { ft_box(0, F_Y + 3u, 240, s, &FT_SM, UI_DIM, UI_BG, 1); }   /* what the controls do, at a page's bottom */
/* one row of a settings page: selected, dark on amber; while the knob changes it, dark on cream */
static void ui_set_row(uint32_t y, uint32_t h, const char *label, const char *value, const op_font *vf, int sel, int edit, int live)
{
    const uint32_t vh = vf == &FT_MD ? 23u : 15u;
    const uint16_t bg = edit ? UI_TXT : sel ? UI_ACC : UI_BG;
    lcd_rect(0, y, 240, h, bg);
    ft_box(12, y + (h - 15u + 1u) / 2u, 112, label, &FT_SM, sel ? C_INK : live ? UI_TXT : UI_DIM, bg, 0);
    ft_box(124, y + (h - vh + 1u) / 2u, 104, value, vf, sel ? C_INK : UI_DIM, bg, 2);
}
/* ---- render: sends only what changed to the screen ---- */
static void ui_valve_draw(void)
{
    static unsigned shown;
    const int edit_level = ui_item == 1u;
    const unsigned state = PRESET.valve_drive | (unsigned)PRESET.valve_on << 8
                         | (unsigned)PRESET.valve_level << 9 | (unsigned)edit_level << 16;
    if (uc.screen != 2 || uc.full) {
        uc.screen = 2; uc.full = 0; shown = ~0u;
        ui_page_header("VALVE INPUT");
    }
    if (shown == state) return;
    shown = state;
    char drive[16] = "", level[16] = "";
    b_num(drive, (unsigned)px_valve_drive_db(PRESET.valve_drive));
    b_str(drive, " DB");
    global_db(level, (int)PRESET.valve_level - (int)PX_VALVE_LEVEL_UNITY);
    ui_set_row(40, 36, "VALVE", PRESET.valve_on ? "ON" : "OFF", &FT_MD, 0, 0, PRESET.valve_on);   /* (PUSH switches it: never selected) */
    ui_set_row(80, 36, "DRIVE", drive, &FT_MD, !edit_level, !edit_level, 1);
    ui_set_row(120, 36, "LEVEL", level, &FT_MD, edit_level, edit_level, 1);
    ui_hint(edit_level ? "FX: NEXT   PUSH: ON/OFF" : "FX: LEVEL   PUSH: ON/OFF");
}
static void ui_patch_draw(void)
{
    static unsigned shown = ~0u;
    if (uc.screen != 3 || uc.full) {
        uc.screen = 3; uc.full = 0; shown = ~0u;
        ui_page_header("PATCH SETTINGS");
        ui_hint("PUSH: SCENES  FX: SWITCHES");
    }
    if (shown != PRESET.patch_volume) {
        shown = PRESET.patch_volume;
        char value[16] = "";
        ui_db_tenths(value, ((int)shown - 50) * 3);
        b_str(value, " DB");
        ft_box(12, E_LBL_Y, 228, "PATCH VOLUME", &FT_MD, UI_ACC, UI_BG, 0);
        ui_big(E_VAL_Y, E_VAL_H, value, UI_TXT, UI_BG);
    }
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
    static uint32_t last_revision;
    static int last_row, last_editing, last_value, last_cursor, last_scene, last_mode;
    static char last_name[PX_SCENE_NAME];
    const int redraw = uc.screen != 4 || uc.full;
    if (redraw) {
        uc.screen = 4;
        uc.full = 0;
        ui_page_header("SCENES");
    }
    if (!redraw && last_revision == ui_scene_revision && last_row == sc.row &&
        last_editing == sc.editing && last_value == sc.value && last_cursor == sc.cursor &&
        last_scene == ui_scene && last_mode == ui_scene_mode &&
        !memcmp(last_name, sc.name, sizeof last_name)) return;
    last_revision = ui_scene_revision;
    last_row = sc.row; last_editing = sc.editing; last_value = sc.value; last_cursor = sc.cursor;
    last_scene = ui_scene; last_mode = ui_scene_mode;
    memcpy(last_name, sc.name, sizeof last_name);

    static const char *const labels[SC_ROWS] = {"SCENES", "ACTIVE", "NAME", "COPY TO", "DEFAULT", "FOOTSWITCHES", "SCENE COUNT"};
    for (unsigned row = 0; row < SC_ROWS; row++) {
        const int selected = row == sc.row;
        const int editing = selected && sc.editing;
        const int live = row == SC_ENABLE || ui_scene_start;
        const unsigned y = 36u + row * 25u;
        const char *value = "";
        char letter[2] = {0};
        if (row == SC_ENABLE) value = (editing ? sc.value : ui_scene_start) ? "ON" : "OFF";
        else if (ui_scene_start) {
            switch (row) {
            case SC_COUNT: value = (editing ? sc.value : ui_scene_count) == 2u ? "2 (A/B)" : "3 (A/B/C)"; break;
            case SC_ACTIVE: letter[0] = (char)('A' + (editing ? sc.value : ui_scene)); value = letter; break;
            case SC_NAME: value = ui_scene_names[ui_scene]; break;
            case SC_COPY: if (editing) letter[0] = (char)('A' + sc.value); value = letter; break;
            case SC_DEFAULT: letter[0] = (char)('A' + (editing ? sc.value : ui_scene_start - 1u)); value = letter; break;
            case SC_SWITCHES: value = (editing ? sc.value : ui_scene_mode) ? "SCENE" : ui_stomp ? "STOMP" : "PATCH"; break;
            }
        }
        ui_set_row(y, 24, labels[row], row == SC_NAME && editing ? "" : value, &FT_SM, selected, editing, live);
        if (row == SC_NAME && editing)
            for (unsigned i = 0; i < PX_SCENE_NAME - 1u; i++) {
                const char ch[2] = {sc.name[i] == ' ' ? '_' : sc.name[i], 0};
                ft_box(124u + i * 12u, y + 5u, 12, ch, &FT_SM, i == sc.cursor ? UI_TXT : C_INK,
                       i == sc.cursor ? C_INK : UI_TXT, 1);
            }
    }
    const char *hint = !sc.editing ? "PUSH: EDIT   HOME: BACK" :
        sc.row == SC_NAME ? "PUSH: NEXT   FX: DONE" : "PUSH: APPLY   HOME: CANCEL";
    ui_hint(hint);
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
    } else if (sc.row == SC_COUNT) sc.value = (uint8_t)(5u - sc.value);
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

static struct { uint8_t row, editing, action; } uf;
static const uint8_t UI_GA_OPTIONS[] = {
    UI_GA_NEXT, UI_GA_PREV, UI_GA_TUNER, UI_GA_MODE, UI_GA_NONE, UI_GA_BYP, PX_VALVE_ACTION,
    PX_B_GATE, PX_B_BST, PX_B_COMP, PX_B_PITCH, PX_B_SYN, PX_B_FILTER, PX_B_DRIVE, PX_B_SFX, PX_B_EQ, PX_B_MOD,
    UI_GA_DEFAULT
};

static const char *ui_ga_name(uint8_t action, unsigned row)
{
    if (action < PX_NBLK) return px_block_label(action);
    switch (action) {
    case PX_VALVE_ACTION: return "VALVE";
    case UI_GA_BYP: return "BYPASS";
    case UI_GA_NEXT: return "NEXT PATCH";
    case UI_GA_PREV: return "PREV PATCH";
    case UI_GA_TUNER: return "TUNER";
    case UI_GA_MODE: return "SWITCH MODE";
    case UI_GA_DEFAULT: return row & 1u ? "OFF" : "NEXT (DEFAULT)";
    default: return "OFF";
    }
}

static void ui_foot_open(void)
{
    memset(&uf, 0, sizeof uf);
    ui_mode = M_FOOTSWITCH;
}

static void ui_foot_draw(void)
{
    static uint32_t shown;
    static unsigned shown_edit;
    uint32_t gestures = (uint32_t)ui_gs[0] | (uint32_t)ui_gs[1] << 8 |
                        (uint32_t)ui_gs[2] << 16 | (uint32_t)ui_gs[3] << 24;
    unsigned edit = uf.row | uf.editing << 2 | uf.action << 3;
    if (uc.screen != 5 || uc.full) {
        uc.screen = 5;
        uc.full = 0;
        shown_edit = ~0u;
        ui_page_header("FOOTSWITCHES");
        ft_box(0, 184, 240, "DOUBLE TAP: STOMP / SCENE", &FT_SM, UI_DIM, UI_BG, 1);
    }
    if (shown == gestures && shown_edit == edit) return;
    shown = gestures;
    shown_edit = edit;
    static const char *const labels[] = {"LEFT DOUBLE", "LEFT HOLD", "RIGHT DOUBLE", "RIGHT HOLD"};
    for (unsigned row = 0; row < 4; row++) {
        int editing = row == uf.row && uf.editing;
        ui_set_row(40u + row * 32u, 30, labels[row], ui_ga_name(editing ? uf.action : ui_gs[row], row), &FT_SM, row == uf.row, editing, 1);
    }
    ui_hint(uf.editing ? "PUSH: APPLY  HOME: CANCEL" : "PUSH: EDIT  HOLD: SAVE");
}

static void ui_foot_turn(int delta)
{
    if (!uf.editing) {
        uf.row = (uint8_t)((uf.row + (delta > 0 ? 1u : 3u)) % 4u);
        return;
    }
    /* A hold has no factory action. Show one OFF choice for it. */
    unsigned count = sizeof UI_GA_OPTIONS - (uf.row & 1u);
    unsigned i = 0;
    while (i < count && UI_GA_OPTIONS[i] != uf.action) i++;
    if (i == count) i = 0;
    uf.action = UI_GA_OPTIONS[(i + (delta > 0 ? 1u : count - 1u)) % count];
}

/* BYPASS engaged (STOMP mode, a footswitch or gesture): the whole play screen says so, so it can't be missed on stage.
 * Drawn once per change (the preset, the footswitches' assignment); leaving it redraws the page. */
static int ui_byp_screen(void) { return ui_mode == M_CHAIN && ui_byp; }   /* (any footswitch mode: a gesture can engage it in SCENE and PATCH too) */
static void ui_byp_draw(void)
{
    int shown = ui_byp_shown;
    const int key = (int)cur_preset | (int)ui_fs << 8 | (int)ui_fs_mode() << 16 | (int)ui_scene << 18;
    if (!uc.full && shown == key) return;
    ui_byp_shown = key; uc.full = 0; uc.screen = -1;        /* (-1: the page redraws in full when BYPASS ends) */
    char t[40];
    lcd_rect(0, 0, 240, 240, C_ALERT);
    ui_big(56, 80, "BYPASSED", UI_TXT, C_ALERT);
    num2(t, cur_preset + 1u); b_str(t, "  "); b_str(t, PRESET.name);
    ft_box(12, 140, 228, t, &FT_MD, UI_TXT, C_ALERT, 0);
    t[0] = 0;
    if (ui_stomp) { b_str(t, "L "); b_str(t, ui_sw_name(ui_fs_get(0))); b_str(t, "  R "); b_str(t, ui_sw_name(ui_fs_get(1))); }
    else if (ui_scene_mode) { b_str(t, "SCENE "); char s[2] = {(char)('A' + ui_scene), 0}; b_str(t, s); }
    else b_str(t, "PATCH MODE");
    ft_box(12, F_Y, 228, t, &FT_SM, UI_TXT, C_ALERT, 0);
}
static void ui_render(void)
{
    if (ui_msg) return;                /* a timed message holds the screen (ui_msg_hold) */
    if (ui_byp_screen()) { ui_byp_draw(); return; }
    ui_byp_shown = -1;
    if (ui_mode == M_TUNER || ui_mode == M_DIAG) return;   /* (the main loop draws them every 100 ms: tuner_draw, diag_draw) */
    if (ui_mode == M_SAVE) { save_draw(); return; }
    if (ui_mode == M_MIDI) { midi_draw(); return; }
    if (ui_mode == M_LIST) { list_draw(); return; }
    if (ui_mode == M_PATCH) { ui_patch_draw(); return; }
    if (ui_mode == M_FOOTSWITCH) { ui_foot_draw(); return; }
    if (ui_mode == M_SCENES) {
        if (!ui_scene_start && sc.row != SC_ENABLE) sc.row = sc.editing = 0;
        ui_scenes_draw();
        return;
    }
    if (ui_mode == M_VALVE) { ui_valve_draw(); return; }
    if (ui_mode == M_GLOBAL) { global_draw(); return; }
    const int scr = UI_PAGE ? 1 : 0;
    const uint16_t field = uc.status_kind == UI_ST_BYPASS ? C_ALERT : ui_color_of(&PRESET);
    if (scr != uc.screen) { uc.screen = scr; uc.full = 1; }
    if (scr == 0 && field != uc.field) { uc.field = field; uc.full = 1; }
    const int f = uc.full;
    if (scr == 0) {
        if (f) {                                                 /* the page's background, drawn once, around the fixed boxes */
            lcd_rect(0, 0, 240, P_TOP - 2u, field);
            lcd_rect(0, P_TOP - 2u, 12, 23, field); lcd_rect(46, P_TOP - 2u, 194, 3, field);
            lcd_rect(46, P_TOP + 1u, ST_PX - 46u, 15, field); lcd_rect(ST_PX + ST_W, P_TOP + 1u, 122u - ST_PX - ST_W, 15, field);
            lcd_rect(168, P_TOP + 1u, 4, 15, field); lcd_rect(232, P_TOP + 1u, 8, 15, field); lcd_rect(46, P_TOP + 16u, 194, 5, field);
            lcd_rect(0, P_TOP + 21u, 240, P_NAME_Y - P_TOP - 21u, field);
            lcd_rect(0, P_INFO_Y, 12, 15, field); lcd_rect(0, P_INFO_Y + 15u, 240, T_Y0 - P_INFO_Y - 15u, field);
            lcd_rect(0, T_Y0 + T_H, 240, P_SEL_Y - T_Y0 - T_H, UI_BG);
            lcd_rect(0, P_SEL_Y, 12, 23, UI_BG); lcd_rect(0, P_SEL_Y + 23u, 240, 240u - P_SEL_Y - 23u, UI_BG);
        }
        draw_status(f);
        draw_play_top(f);
        draw_tiles(f);
        draw_info(f);
    } else {
        draw_edit(f);
        draw_hint(f);
    }
    if (f) { char s[12]; for (int i = 0; i < 12; i++) s[i] = uc.status[i]; uc.full = 1; ui_status(s, uc.status_kind); uc.full = 0; }
}

/* ---- actions ---- */
static void ui_enter_block(uint32_t b)
{
    if (ui_blk == b && UI_PAGE) PRESET.on[b] ^= 1u;   /* 2nd press on the same button: on/off */
    ui_blk = b; ui_mode = M_BLOCK; ui_item = 0;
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
        int n = ui_nitems(), p = ui_item < 2u ? 1 - (int)ui_item : (int)ui_item;
        p = (p + n + dd) % n;
        ui_item = (uint32_t)(p < 2 ? 1 - p : p);
    } else if (ui_mode == M_EDIT) {
        if (ui_item == 0u) {
            int nt = px_ntypes((int)ui_blk);
            int type = PRESET.type[ui_blk];
            do { type = (type + nt + dd) % nt; } while (!px_type_name((int)ui_blk, type)[0]);
            if (PRESET.type[ui_blk] != (uint8_t)type) px_type_defaults((int)ui_blk, type, PRESET.p[ui_blk]);   /* v76: a new type starts at its own settings */
            PRESET.type[ui_blk] = (uint8_t)type;
        } else if (ui_item >= 2u) {
            int k = (int)ui_item - 2;
            int v = PRESET.p[ui_blk][k] + dd * (fast ? 5 : 1);
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            PRESET.p[ui_blk][k] = (uint8_t)v;
        }
    }
}
static void ui_push(void)
{
    if (ui_mode == M_PATCH) { ui_scenes_open(); return; }
    if (ui_mode == M_VALVE) { PRESET.valve_on ^= 1u; return; }
    if (ui_mode == M_MOVE) { ui_move_drop(); return; }
    if (ui_mode == M_CHAIN) { ui_mode = M_BLOCK; ui_item = 0; }
    else if (ui_mode == M_BLOCK) {
        if (ui_item == 1u) PRESET.on[ui_blk] ^= 1u;
        else ui_mode = M_EDIT;
    } else ui_mode = M_BLOCK;
}
static void ui_home(void) { if (ui_mode == M_MOVE) ui_move_cancel(); ui_mode = M_CHAIN; ui_item = 0; }

/* ===================================================== save page ======== */
/* hold PUSH: SAVE. KNOB picks the slot (01..52, then "FACTORY": this slot back to its factory preset), PUSH saves,
 * HOME cancels. Saving to another slot copies the sound there and moves to it. */
#define SV_FACTORY 52u
static void ui_page_close(void) { ui_mode = M_CHAIN; ui_item = 0; ui_page_redraw(); }   /* back to PLAY, drawn whole */
static uint32_t sv_dest, sv_shown = ~0u;
static void save_open(void)
{
    ui_mode = M_SAVE; sv_dest = cur_preset; sv_shown = ~0u;
    ui_page_header("SAVE");
    ft_box(60, 12, 168, PRESET.name, &FT_SM, UI_DIM, UI_BG, 2);
}
static void save_draw(void)
{
    if (sv_shown == sv_dest) return;
    sv_shown = sv_dest;
    char b[20];
    int restore = sv_dest == SV_FACTORY, can = !restore || st_saved(cur_preset);   /* (v42: nothing to restore: PUSH does nothing) */
    ui_hint(!can ? "KNOB: SLOT   HOME: NO" : restore ? "PUSH: RESTORE   HOME: NO" : "KNOB: SLOT  PUSH: SAVE  HOME: NO");
    /* v42: the pedal cannot rename: a copy keeps the name (the web editor renames) */
    ft_box(12, 186, 228, restore || sv_dest == cur_preset ? "" : "THE NAME STAYS: RENAME IN THE EDITOR", &FT_SM, UI_DIM, UI_BG, 0);
    if (restore) {
        ui_big(44, 92, "RESTORE FACTORY", UI_ACC, UI_BG);
        b[0] = 0; b_str(b, "SLOT "); num2(b + 5, cur_preset + 1u);
        ft_box(12, 144, 228, can ? b : "ALREADY FACTORY", &FT_MD, UI_TXT, UI_BG, 0);
        return;
    }
    px_preset_t d;
    st_get(sv_dest, &d);
    num2(b, sv_dest + 1u);
    ui_big(44, 92, b, UI_ACC, UI_BG);
    char r[32] = "THIS SLOT";
    if (sv_dest != cur_preset) { char q[41]; r[0] = 0; b_str(r, "Replaces "); b_str(r, ft_pretty(d.name, q)); }
    ft_box(12, 144, 228, r, &FT_MD, UI_TXT, UI_BG, 0);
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
    ft_box(12, 182, 228, "SAVING...", &FT_MD, UI_ACC, UI_BG, 0);
    if (sv_dest == SV_FACTORY) { rc = st_reset(cur_preset); }
    else { rc = ui_save_patch(sv_dest); if (!rc) cur_preset = sv_dest; }
    st_gen++;
    if (!rc) load_preset(cur_preset);
    {
        char b[16] = "ERROR -";
        if (rc) { b[7] = (char)('0' + (uint32_t)(-rc) % 10u); b[8] = 0; }
        ft_box(12, 182, 228, rc ? b : "SAVED", &FT_MD, rc ? UI_BAD : UI_OK, UI_BG, 0);
    }
    ui_mode = M_CHAIN; ui_item = 0;    /* (as save_close; the page is cleared when the message ends) */
    ui_msg_hold(0);
}
/* ===================================================== MIDI page ======== */
/* hold FX: the MIDI settings (docs/MIDI.md). KNOB changes the selected row, PUSH moves to the next row and, after the
 * last one, leaves; HOME leaves. The settings are saved (a flash write, as SAVE) only if something changed.
 * v42: a fourth row, USB AUDIO (docs/USB-AUDIO.md): the row shows mi_ua, and the setting (px_ua_on) follows only on
 * leaving, because a change takes the pedal off USB for a second. */
#if OP_UAUDIO
enum { MI_CHAN, MI_SEND, MI_UAUDIO, MI_REAMP, MI_RIN, MI_ROUT, MI_ROWS };   /* (v99: CLOCK > DELAY removed; v110: the reamp rows) */
#else
enum { MI_CHAN, MI_SEND, MI_ROWS };
#endif
static uint32_t mi_row, mi_shown_hash = ~0u;
static uint8_t mi_orig, mi_ua, mi_ra_in, mi_ra_out;
static void midi_persist(void);                 /* openpocket.c: writes the settings to the store */
static void midi_open(void)
{
    ui_mode = M_MIDI; mi_row = 0; mi_shown_hash = ~0u; mi_orig = px_midi_cfg_pack(&mid_cfg); mi_ua = px_ua_on;
#if OP_UAUDIO
    mi_ra_in = px_ra_in; mi_ra_out = px_ra_out;
#endif
    ui_page_header("MIDI");
    ui_hint("KNOB: SET   PUSH: NEXT   HOME: OK");
}
static void midi_draw(void)
{
    uint32_t h = mi_row | (uint32_t)px_midi_cfg_pack(&mid_cfg) << 4 | (uint32_t)mid_usb_up << 12 |
                 (uint32_t)mid_last[0] << 13 | (uint32_t)mid_last[1] << 16 | (uint32_t)mid_last[2] << 23 | (uint32_t)mi_ua << 31;
    h ^= (uint32_t)mid_c1_off * 0x27D4EB2Fu;
#if OP_UAUDIO
    h ^= ((uint32_t)px_ra_in | (uint32_t)px_ra_out << 6 | (uint32_t)ua_reamp << 12 | (uint32_t)px_ua_on << 13) * 0x9E3779B1u;
#endif
    if (h == mi_shown_hash) return;
    mi_shown_hash = h;
#if OP_UAUDIO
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
    const uint32_t pitch = MI_ROWS > 3u ? 22u : 30u;   /* (v110: six rows of 22 px; four of 30 before) */
    for (uint32_t r = 0; r < MI_ROWS; r++) {
        const int sel = r == mi_row;
        ui_set_row((MI_ROWS > 3u ? 33u : 36u) + r * pitch, MI_ROWS > 3u ? 22u : 24u, NAME[r], v[r], MI_ROWS > 3u ? &FT_SM : &FT_MD, sel, sel, 1);
    }
    const uint32_t yb = MI_ROWS > 3u ? 166u : 162u;
    ft_box(0, yb, 240, mid_usb_up ? "USB: HOST CONNECTED" : "USB: NO HOST", &FT_SM, mid_usb_up ? UI_OK : UI_DIM, UI_BG, 1);
    char l[24]; l[0] = 0;
    if (mid_last[0] == PXM_PC) { b_str(l, "LAST: PC "); b_num(l, mid_last[1] + 1u); }
    else if (mid_last[0] == PXM_CC) { b_str(l, "LAST: CC "); b_num(l, mid_last[1]); b_str(l, " = "); b_num(l, mid_last[2]); }
    else b_str(l, "LAST: NONE");
    ft_box(0, yb + (MI_ROWS > 3u ? 18u : 24u), 240, l, &FT_SM, UI_TXT, UI_BG, 1);
    /* v41: the second core retired (one core left until a power cycle: presets that need both go to BYP), and why */
    char c[32]; c[0] = 0;
    if (mid_c1_off) {
        static const char *const WHY[] = {"", "MISREAD", "LATE", "UNTIL POWER-OFF", "FAULT", "SILENT"};
        b_str(c, "CORE 2 OFF: "); b_str(c, mid_c1_off <= 5u ? WHY[mid_c1_off] : "?");
    }
    ft_box(0, yb + (MI_ROWS > 3u ? 37u : 42u), 240, c, &FT_SM, UI_BAD, UI_BG, 1);
}
static void midi_close(void)
{
#if OP_UAUDIO
    const int ra_changed = mi_ra_in != px_ra_in || mi_ra_out != px_ra_out;
#else
    const int ra_changed = 0;
#endif
    if (px_midi_cfg_pack(&mid_cfg) != mi_orig || mi_ua != px_ua_on || ra_changed) { px_ua_on = mi_ua; midi_persist(); }
#if OP_UAUDIO
    if (!px_ua_on) ua_reamp = 0;                  /* (reamp needs USB audio) */
#endif
    ui_page_close();
}
static void midi_knob(int dd)
{
    if (mi_row == MI_CHAN) mid_cfg.chan = (uint8_t)((mid_cfg.chan + 17u + (uint32_t)(dd > 0 ? 1 : 16)) % 17u);
    else if (mi_row == MI_SEND) mid_cfg.send ^= 1u;
#if OP_UAUDIO
    else if (mi_row == MI_REAMP) { if (px_ua_on) ua_reamp ^= 1u; }          /* v110: live, never stored; only with USB audio on */
    else if (mi_row == MI_RIN || mi_row == MI_ROUT) {
        uint8_t *q = mi_row == MI_RIN ? &px_ra_in : &px_ra_out;
        if (dd > 0 && *q < PX_RA_MAX) (*q)++; else if (dd < 0 && *q > 0u) (*q)--;
    }
#endif
    else mi_ua ^= 1u;
}
static void midi_push(void) { if (++mi_row >= MI_ROWS) midi_close(); }

/* v42: one unsaved edit survives a preset change by foot or from the list: stepping away keeps it, coming back to its slot
 * gives it back (still EDITED). An edit elsewhere takes its place; it is dropped if its slot was saved over meanwhile. */
static px_preset_t ui_kept;
static px_scene_record ui_kept_scenes;
static uint8_t ui_kept_active, ui_kept_fs, ui_kept_gs[4];
static uint32_t ui_kept_slot = ~0u, ui_kept_sum;     /* (the sum of what the slot held when the edit was kept) */
static uint32_t ui_sum(uint32_t h, const void *p, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    for (uint32_t i = 0; i < n; i++) h = (h ^ b[i]) * 16777619u;
    return h;
}
static uint32_t ui_slot_sum(uint32_t k)  /* all that ui_goto gives back, as slot k stores it: the sound, scenes, footswitches, gestures */
{
    px_preset_t p;
    px_scene_record scene;
    uint8_t fs = st_fs_of(k), gs[4];
    st_get(k, &p);
    st_scene_of(k, &scene);
    st_gs_of(k, gs);
    uint32_t h = ui_sum(2166136261u, &p, sizeof p);
    h = ui_sum(h, &scene, sizeof scene);
    h = ui_sum(h, &fs, 1);
    return ui_sum(h, gs, sizeof gs);
}
static void ui_goto(uint32_t n)
{
    if (ui_dirty()) {
        ui_scene_pack(&ui_kept, &ui_kept_scenes);
        ui_kept_active = ui_scene;
        ui_kept_fs = ui_fs;
        memcpy(ui_kept_gs, ui_gs, sizeof ui_gs);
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
#define UI_NFX 5
static const uint8_t UI_FXB[UI_NFX] = {PX_B_GATE, PX_B_BST, PX_B_COMP, PX_B_SFX, PX_B_EQ};
static int ui_is_fx(uint32_t b) { for (int i = 0; i < UI_NFX; i++) if (UI_FXB[i] == b) return 1; return 0; }
static void ui_fx_cycle(void)          /* FX: the next of its blocks along the preset's chain, as the tiles read (v42), else the first */
{
    if (ui_mode == M_VALVE && ui_item == 1u) { ui_mode = M_PATCH; ui_item = 0; return; }
    int restart = ui_mode == M_PATCH;  /* from PATCH SETTINGS: the first FX block again */
    if (restart) ui_mode = M_CHAIN;
    if (ui_mode == M_VALVE && ui_item == 0u) { ui_item = 1; return; }
    ui_order_fix();
    int from = !restart && ui_mode != M_VALVE && ui_is_fx(ui_blk) ? ui_pos_of(ui_blk) + 1 : 0;
    for (int i = from; i < PX_NBLK; i++) {
        uint32_t b = PRESET.order[i];
        if (ui_is_fx(b)) { ui_blk = b; ui_mode = M_BLOCK; ui_item = 0; return; }
    }
    ui_mode = M_VALVE; ui_item = 0;
}


/* ===================================================== preset list ======== */
/* v42: HOME on PLAY: the knob browses the presets by name without loading them, PUSH loads the one in the middle, HOME goes
 * back. The one in the middle is in its preset's colour, with the effects that are on; the playing preset's number is amber. */
static uint32_t ls_at, ls_shown = ~0u;
static void list_open(void) { ui_mode = M_LIST; ls_at = cur_preset; ls_shown = ~0u; uc.screen = -1; }
static void list_row(uint32_t y, uint32_t k)
{
    px_preset_t q;
    char b[4];
    st_get(k, &q);
    num2(b, k + 1u);
    lcd_rect(0, y, 240, 11, UI_BG); lcd_rect(0, y + 34u, 240, 10, UI_BG); lcd_rect(0, y + 11u, 12, 23, UI_BG);
    ft_box(12, y + 11u, 32, b, &FT_MD, k == cur_preset ? UI_ACC : UI_DIM, UI_BG, 0);
    ft_box(44, y + 11u, 196, q.name, &FT_MD, UI_DIM, UI_BG, 0);
}
static void list_draw(void)
{
    uint32_t key = ls_at | cur_preset << 8 | st_gen << 16;
    if (key == ls_shown) return;
    ls_shown = key;
    const uint32_t n = (uint32_t)px_preset_count();
    list_row(0, (ls_at + n - 2u) % n); list_row(44, (ls_at + n - 1u) % n);
    list_row(152, (ls_at + 1u) % n); list_row(196, (ls_at + 2u) % n);
    px_preset_t q;
    char b[20];
    st_get(ls_at, &q);
    const uint16_t c = ui_color_of(&q);
    num2(b, ls_at + 1u);
    lcd_rect(0, 88, 240, 3, c); lcd_rect(0, 91, 12, 35, c);
    ft_box(12, 91, 38, b, &FT_NM, C_INK, c, 0);
    ft_box(50, 91, 190, q.name, ft_width(&FT_NM, q.name) <= 186u ? &FT_NM : &FT_MD, C_INK, c, 0);
    if (ft_width(&FT_NM, q.name) > 186u) lcd_rect(50, 114, 190, 12, c);
    uint32_t x = 12;                                   /* the effects that are on, in chain order */
    lcd_rect(0, 126, 12, 20, c); lcd_rect(0, 146, 240, 6, c);
    if (!px_order_valid(q.order)) px_order_default(q.order);
    for (int i = 0; i < PX_NBLK && x < 172u; i++) if (q.on[q.order[i]]) { ui_icon(x, 126, q.order[i], C_INK, c); lcd_rect(x + 20u, 126, 4, 20, c); x += 24u; }
    b[0] = 0;
    if (ls_at == cur_preset) b_str(b, "PLAYING"); else { ui_db_tenths(b, ((int)q.patch_volume - 50) * 3); b_str(b, " DB"); }
    lcd_rect(x, 126, 240u - x, 2, c); lcd_rect(x, 143, 240u - x, 3, c);
    ft_box(x, 128, 228u - x, b, &FT_SM, C_INK, c, 2); lcd_rect(228, 128, 12, 15, c);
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
static uint16_t tn_bg(void) { return tn_last_ok == 1 ? UI_OK : UI_BG; }      /* in tune: the whole screen is green */
static uint16_t tn_fg(void) { return tn_last_ok == 1 ? C_INK : UI_TXT; }
static uint16_t tn_quiet(void) { return tn_last_ok == 1 ? C_INK : UI_DIM; }
static uint16_t tn_track(void) { return tn_last_ok == 1 ? ui_shade(UI_OK) : C_BAR; }
static void tuner_ref_text(void)
{
    char b[12] = "A = "; num3(b + 4, (uint32_t)(ui_tn_ref + 0.5f));
    ft_box(140, 12, 88, b, &FT_SM, tn_quiet(), tn_bg(), 2);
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
#define TN_BAR_Y 172u
static void tuner_frame(void)          /* the page but for the reading, in the colour of tn_last_ok */
{
    const uint16_t bg = tn_bg();
    lcd_rect(0, 0, 240, 240, bg);
    ft_box(12, 7, 120, "TUNER", &FT_MD, tn_fg(), bg, 0);
    tuner_ref_text();
    lcd_rect(18, TN_BAR_Y, 204, 10, tn_track());
    lcd_rect(119, TN_BAR_Y - 8u, 2, 26, tn_fg());
    ft_box(12, TN_BAR_Y + 18u, 40, "-50", &FT_SM, tn_quiet(), bg, 0);
    ft_box(188, TN_BAR_Y + 18u, 40, "+50", &FT_SM, tn_quiet(), bg, 2);
    ft_box(0, F_Y + 3u, 240, "KNOB: REFERENCE   HOLD HOME: GLOBAL", &FT_SM, tn_quiet(), bg, 1);
    tn_last_note = -2; tn_last_x = -1; tn_last_c = 1000; tn_last_dir = 2;
}
static void tuner_open(void)
{
    ui_mode = M_TUNER;
    a_tmute = 1;                                              /* v36: silent while tuning */
    tn_in_tune = 0; tn_last_ok = 0; ui_tn_fresh = 1;
    tuner_frame();
}
static void tuner_close(void) { ui_tn_have = 0; a_tmute = 0; ui_mode = M_CHAIN; lcd_rect(0, 0, 240, 240, UI_BG); uc.screen = -1; ui_invalidate(); }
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
        ft_box(56, 42, 128, note < 0 ? "-" : NOTE_N[note], &FT_XL, note < 0 ? UI_DIM : tn_fg(), bg, 1);
        tn_last_note = note;
    }
    int dir = note < 0 || ok ? 0 : c < 0 ? -1 : 1;           /* which way to turn: an arrow toward in tune, on the side the note is */
    if (dir != tn_last_dir) {
        ft_box(10, 76, 46, dir < 0 ? ">>" : "", &FT_MD, UI_ACC, bg, 1);
        ft_box(184, 76, 46, dir > 0 ? "<<" : "", &FT_MD, UI_ACC, bg, 1);
        tn_last_dir = dir;
    }
    if (c != tn_last_c || note < 0) {
        char b[12] = "";
        if (note >= 0) { int a = c < 0 ? -c : c; b[0] = (char)(c < 0 ? '-' : '+'); num3(b + 1, (uint32_t)a); b_str(b, " ct"); }
        ft_box(60, 136, 120, b, &FT_MD, tn_fg(), bg, 1);
        tn_last_c = note < 0 ? 1000 : c;
    }
    int x = -1;
    if (note >= 0) { x = 120 + c * 2; if (x < 22) x = 22; if (x > 216) x = 216; }
    if (x != tn_last_x) {                                     /* needle: erase the old one, draw the new one */
        if (tn_last_x >= 0) {
            lcd_rect((uint32_t)tn_last_x - 3u, TN_BAR_Y, 7, 10, tn_track());
            lcd_rect(119, TN_BAR_Y - 8u, 2, 26, tn_fg());
        }
        if (x >= 0) lcd_rect((uint32_t)x - 3u, TN_BAR_Y, 7, 10, ok ? C_INK : UI_ACC);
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
enum { UA_SAVE = UB_N, UA_MOVE, UA_TUNER, UA_MIDI, UA_FEET, UA_STOMP };   /* the gestures (a button's plain press is its UB_x) */
#define UI_HOLD_PUSH 800u              /* hold PUSH: SAVE */
#define UI_HOLD_HOME 700u              /* hold HOME: the tuner; release and hold again for GLOBAL */
#define UI_HOLD_FX   800u              /* hold FX: MIDI */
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
    ui_fs = (uint8_t)((ui_fs & ~(15u << (4 * i))) | ((t & 15u) << (4 * i)));
}
static void ui_fs_toggle(int i)        /* a footswitch in STOMP mode: what it is assigned, on / off */
{
    uint32_t t = ui_fs_get(i);
    if (t < PX_NBLK) PRESET.on[t] ^= 1u;
    else if (t == PX_VALVE_ACTION) PRESET.valve_on ^= 1u;
    else if (t == UI_FS_BYP) ui_byp ^= 1u;
    else if (t == UI_FS_WHAMMY && ui_whammy_enabled() && !ui_byp
             && (ug.held & (1u << (i ? UB_FSUP : UB_FSDN)))) ui_whammy_down |= 1u << i;
    ui_stepped = t != UI_FS_NONE && t != UI_FS_WHAMMY;           /* (both footswitches take a toggle back, as they take a step back) */
}
static void ui_stomp_toggle(void)
{
    if (ui_scene_mode) ui_scene_mode = 0;
    else if (ui_stomp && ui_scene_start) { ui_stomp = 0; ui_scene_mode = 1; }
    else ui_stomp ^= 1u;
    if (!ui_stomp) ui_byp = ui_whammy_down = 0;     /* PATCH mode never leaves the sound bypassed */
}
/* the block of each block button, MOD AMP CAB DLY REV (UB_MOD..UB_REV; v99: DLY is DRIVE, REV FILTER) */
static const uint8_t UI_BLK_OF[5] = {PX_B_MOD, PX_B_SYN, PX_B_PITCH, PX_B_DRIVE, PX_B_FILTER};
/* holding footswitch i, a block button or FX assigns it (FX steps through every block, BYPASS, WHAMMY and nothing) */
static void ui_fs_assign(int i, int b)
{
    uint32_t t;
    if (b == UB_FX) {
        /* v70: every block; special assignments are after the block list. */
        static const uint8_t STEP[] = {PX_VALVE_ACTION, PX_B_GATE, PX_B_BST, PX_B_COMP, PX_B_PITCH, PX_B_SYN, PX_B_FILTER, PX_B_DRIVE, PX_B_SFX,
                                       PX_B_EQ, PX_B_MOD, UI_FS_BYP, UI_FS_WHAMMY, UI_FS_NONE};
        uint32_t cur = ui_fs_get(i); int k = 0;
        for (unsigned q = 0; q < sizeof STEP; q++) if (STEP[q] == cur) { k = (int)q + 1; break; }
        t = STEP[(unsigned)k % sizeof STEP];
    } else if (b >= UB_MOD && b <= UB_REV) t = UI_BLK_OF[b - UB_MOD];
    else return;
    ui_fs_put(i, t);
}
static void ui_action(int a)
{
    switch (ui_mode) {
    case M_SAVE: if (a == UB_PUSH) save_confirm(); else if (a == UB_HOME) save_close(); return;
    case M_MIDI: if (a == UB_PUSH) midi_push(); else if (a == UB_HOME) midi_close(); return;
    case M_TUNER: if (a == UA_TUNER) global_open(); else tuner_close(); return;
    case M_SCENES:
        if (a == UB_PUSH) ui_scenes_push();
        else if (a == UB_HOME) {
            if (sc.editing) sc.editing = 0;
            else { ui_mode = M_PATCH; ui_item = 0; }
        } else if (a == UB_FX && sc.editing && sc.row == SC_NAME) ui_scenes_name_done();
        else if (a == UA_SAVE && !sc.editing) save_open();
        return;
    case M_FOOTSWITCH:
        if (a == UB_PUSH) {
            if (uf.editing) ui_gs[uf.row] = uf.action;
            else {
                uf.action = ui_gs[uf.row];
                if (!ui_ga_valid(uf.action) && !(uf.action == UI_GA_DEFAULT && !(uf.row & 1u))) uf.action = UI_GA_NONE;
            }
            uf.editing ^= 1u;
        } else if (a == UB_HOME) {
            if (uf.editing) uf.editing = 0;
            else ui_mode = M_PATCH;
        } else if (a == UB_FX && !uf.editing) {
            ui_mode = M_PATCH;
            ui_fx_cycle();
        } else if (a == UA_SAVE && !uf.editing) save_open();
        return;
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
    case UB_HOME: if (ui_mode == M_CHAIN) list_open(); else if (ui_mode == M_LIST) list_close(); else ui_home(); break;
    case UB_FX:
        if (ui_mode == M_LIST) { list_load(); ui_mode = M_PATCH; ui_item = 0; }
        else if (ui_mode == M_PATCH) ui_foot_open();
        else ui_fx_cycle();
        break;
    case UA_SAVE: save_open(); break;
    case UA_MOVE: if (ui_mode == M_CHAIN) ui_move_start(); break;
    case UA_TUNER: case UA_FEET: tuner_open(); break;
    case UA_MIDI: midi_open(); break;
    default: if (a >= UB_MOD && a <= UB_REV) ui_enter_block(UI_BLK_OF[a - UB_MOD]);
    }
}
/* v75: a footswitch gesture's action */
static void ui_gesture(uint8_t a)
{
    if (!ui_ga_valid(a)) return;
    if (a < PX_NBLK) PRESET.on[a] ^= 1u;
    else if (a == PX_VALVE_ACTION) PRESET.valve_on ^= 1u;
    else if (a == UI_GA_BYP) ui_byp ^= 1u;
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
    else if (ui_mode == M_FOOTSWITCH) ui_foot_turn(dd);
    else if (ui_mode == M_PATCH) {
        int v = (int)PRESET.patch_volume + dd * (fast ? 5 : 1);
        PRESET.patch_volume = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
    }
    else if (ui_mode == M_VALVE) {
        uint8_t *knob = ui_item ? &PRESET.valve_level : &PRESET.valve_drive;
        const int max = ui_item ? (int)PX_VALVE_LEVEL_MAX : 100;
        const int value = (int)*knob + dd * (fast ? 5 : 1);
        *knob = (uint8_t)(value < 0 ? 0 : value > max ? max : value);
    }
    else ui_knob(dd, fast);
}
static void ui_press(int b, uint32_t now)   /* a button's plain press: at its press, PUSH HOME FX at a short release */
{
    if (ui_mode == M_GLOBAL || ui_mode == M_SCENES || ui_mode == M_FOOTSWITCH) { ui_action(b); return; }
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
            ui_whammy_down = 0;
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
    for (int b = 0; b < UB_N; b++) {
        int timed = b == UB_PUSH || b == UB_HOME || b == UB_FX || b == UB_CAB;   /* (these have a hold: they act at the release) */
        uint32_t hold = b == UB_PUSH ? UI_HOLD_PUSH : b == UB_HOME ? UI_HOLD_HOME : b == UB_CAB ? UI_HOLD_CAB : UI_HOLD_FX;
        const int fsw = b == UB_FSUP || b == UB_FSDN;
        const int momentary = fsw && ui_stomp && ui_fs_get(ui_fs_idx(b)) == UI_FS_WHAMMY;
        if (fsw && (up >> b & 1u)) ui_whammy_down &= (uint8_t)~(1u << ui_fs_idx(b));
        if (dn >> b & 1u) {
            const uint8_t tap_slot = (uint8_t)cur_preset, tap_mode = ui_fs_mode();
            if (momentary) ug.gt[ui_fs_idx(b)] = 0;
            ug.t[b] = now; ug.fired[b] = (uint8_t)momentary;
            if (fsw) memcpy(ug.gs, ui_gs, 4);
            if (!timed) ui_press(b, now);
            if (fsw && !momentary && ui_mode != M_TUNER && ui_mode != M_DIAG && ui_mode != M_GLOBAL && ui_mode != M_SCENES && ui_mode != M_FOOTSWITCH) {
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
            ui_action(b == UB_PUSH ? UA_SAVE : b == UB_HOME ? UA_TUNER : b == UB_CAB ? UA_STOMP : UA_MIDI);
        }
        else if (fsw && !momentary && (held >> b & 1u) && !ug.fired[b] && ug.fs == b && !ug.fs_set && ui_mode != M_TUNER && ui_mode != M_DIAG && ui_mode != M_GLOBAL && ui_mode != M_SCENES && ui_mode != M_FOOTSWITCH &&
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
}

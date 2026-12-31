/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — a simulated pedal for the web editor tests (tests/test_editor.mjs) and the hosted simulator
 * (tools/sim.mjs, docs/SIMULATOR.md).
 *
 * It runs, natively on the PC, the pedal's own editor code (firmware/px_editor.h), preset store (firmware/px_store.h),
 * screen (firmware/ui.h, drawn into the frame buffer of tests/simlcd.h) and engine catalogue (engine/px_dsp.c), on a
 * 1 MiB flash array. As tests/devsim.c: MIDI SysEx through stdin/stdout, one message per line in hex; '#' lines are
 * for the harness:
 *   out  "#port NAME"            the USB port appears
 *   in   "#pedal set B K V"      a knob turned on the pedal: parameter K of block B = V
 *   in   "#pedal on B V"         a block switched on/off on the pedal
 *   in   "#pedal preset N"       a footswitch: slot N (0..51)
 *   in   "#pedal focus B"        a block button
 *   in   "#dump"                 prints "#state SLOT|NAME|WRITES_OK|FOCUS|ON|TYPE|AMP P|ORDER" (the current sound)
 * and, for the hosted simulator, each answered by one line that starts with the same word:
 *   in   "#press NAME"           a control, as the pedal's main loop (openpocket.c) dispatches it: fs_up fs_dn fx home
 *                                push mod amp cab dly rev, push_long (SAVE), dpush (double click: MOVE), home_fx (MIDI),
 *                                feet (both footswitches: tuner), home_long (hold HOME: tuner, on the tuner: diagnostics),
 *                                home_cab (HOME + CAB: STOMP mode on / off), home_push (BYPASS), fx_long mod_long .. rev_long (edit the button's block).
 *                                "#press ok" / "#press err REASON"
 *   in   "#down NAME"            a button goes down / comes up, timed as the main loop times it: fs_up fs_dn fx home push
 *   in   "#up NAME"              mod amp cab dly rev. "#down ok" / "#up ok" / "... err REASON"
 *   in   "#knob N [fast]"        the PARA knob turned N detents (negative: the other way)
 *   in   "#vol N"                the MASTER knob, 0..100
 *   in   "#bat MV [USB_MV]"      the battery voltage (and the 5 V supply) the screen shows
 *   in   "#hz F"                 the pitch the tuner page hears (0: none)
 *   in   "#guitar L N"          how loud the training's simulated guitar plays, loud and normal, % of full scale
 *   in   "#gate N O"           what the gate hears (LEVEL): N half steps of THRESH, 0..200; O 1: it is open
 *   in   "#dsp load N"           the load the status text shows, measured by the page that runs the sound (tools/sim/)
 *   in   "#dsp bypass 0|1"       the bypass state: the status text shows "BYP" and the sound passes the dry input
 *   in   "#status"               one JSON line: slot, mode, focused block, volume, the whole current sound, ...
 *   in   "#screen"               "#screen " + 240*240 RGB565 pixels, 4 hex digits each, row by row
 *   in   "#flash PATH"           writes the 1 MiB flash to PATH
 * Built with -DOP_BLE_TEST=1 it also answers DIAG, as the Bluetooth test image does, from the real text code (ble_diag.h):
 *   in   "#ble adv I T"          advertising; the counters i and t
 *   in   "#ble failed S C"       FAILED, step S, code C
 *   in   "#ble safe"             the boot after a watchdog reset in the first 6 s: safe mode, Bluetooth off
 *   edsim [FLASH.bin] [--persist FILE] [--dump OUT.bin]
 * --persist FILE: the flash lives in FILE (read at the start when it exists, written again after each change);
 * --dump OUT.bin: the flash is written to OUT.bin when stdin closes.
 * Built with -DOP_BLE_TEST=1 it also answers DIAG, as the Bluetooth test image does, from the real text code (ble_diag.h):
 *   in   "#ble adv I T"          advertising; the counters i and t
 *   in   "#ble failed S C"       FAILED, step S, code C
 *   in   "#ble safe"             the boot after a watchdog reset in the first 6 s: safe mode, Bluetooth off */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/time.h>
#include <unistd.h>
#include <math.h>
#include "../engine/px_dsp.h"
#include "simlcd.h"

static uint8_t nor[0x100000];
#define FL_IN(off, n, lo, hi) ((uint32_t)(off) >= (lo) && (uint32_t)(off) <= (hi) && (uint32_t)(n) <= (hi) - (uint32_t)(off))
#define OP_VERSION "v39"
static const char *FELUCCA_ID_PTR = "PocketX_939";

static uint32_t ms_now(void)
{
    struct timeval tv;
    gettimeofday(&tv, 0);
    return (uint32_t)(tv.tv_sec * 1000u + tv.tv_usec / 1000u);
}
static uint32_t ota_crc16(const uint8_t *p, uint32_t n, uint32_t c)   /* as ota.c: poly 0x1021, init 0 */
{
    uint32_t i;
    while (n--) {
        c ^= (uint32_t)*p++ << 8;
        for (i = 0; i < 8u; i++) c = c & 0x8000u ? (c << 1) ^ 0x1021u : c << 1;
        c &= 0xFFFFu;
    }
    return c;
}

/* ---- flash (only the preset store may be written, as FL_RANGE_OK on the pedal) ---- */
#define ED_FL_OK(off, n) (FL_IN(off, n, 0xAA000u, 0xBA000u) || FL_IN(off, n, 0xC0000u, 0xE0000u) || FL_IN(off, n, 0xF4000u, 0xFC000u) || \
                          FL_IN(off, n, 0xE4000u, 0xE8000u) || FL_IN(off, n, 0xEC000u, 0xF0000u))
static int writes_ok = 1;
static int flash_dirty;
static int ota_fread(uint32_t off, void *p, uint32_t n) { if (off + n > sizeof nor) return -1; memcpy(p, nor + off, n); return 0; }
static int fl_fail_n, fl_erases;                        /* "#failflash N": the next N erases fail; "#erases": how many there were */
static int fl_erase4k(uint32_t off, uint32_t *took)
{
    *took = 0;
    fl_erases++;
    if (fl_fail_n > 0) { fl_fail_n--; return -1; }
    if (!ED_FL_OK(off, 0x1000u) || (off & 0xFFFu)) { writes_ok = 0; return -1; }
    memset(nor + off, 0xFF, 0x1000u);
    flash_dirty = 1;
    return 0;
}
static int fl_write(uint32_t off, const void *p, uint32_t n)
{
    const uint8_t *s = p;
    if (!ED_FL_OK(off, n)) { writes_ok = 0; return -1; }
    for (uint32_t i = 0; i < n; i++) nor[off + i] &= s[i];
    flash_dirty = 1;
    return 0;
}

/* ---- what px_store.h's audio hold touches on the pedal ---- */
static volatile uint8_t a_mute;
static void fm1_wdt_feed(void) { }
static void fm1_delay_ms(int ms) { (void)ms; }
#define FM1_IRQ_ALNK0 0
static void fm1_irq_mask(int i) { (void)i; }
static void fm1_irq_unmask(int i) { (void)i; }
static void a_collect(void) { }
#define ST_IRQ_OFF()
static uint8_t px_flash_ok = 1;

/* ---- the pedal's UI state (openpocket.c, ui.h) ---- */
static px_preset_t PRESET;
static uint32_t cur_preset;
static void st_get(uint32_t k, px_preset_t *p);
static uint8_t ui_fs = 0xFFu;                          /* v48: the footswitches' assignment (ui.h) */
static uint8_t st_fs_of(uint32_t k);
static void st_gs_of(uint32_t k, uint8_t *out);
static uint8_t st_mode_of(uint32_t k);
static void load_preset(uint32_t i);
static uint32_t master_vol = 80;
static int bat_mv = 3920, bat_usb_mv = 0;
static int32_t bat_raw[5] = {612, 1, 0, 3, 91};   /* bat_read's raw values (the tuner page shows them) */
static int bat_pct = -1;                /* (-1: the gauge from bat_mv) */
static int a_level_db(int ch) { return ch ? -84 : -62; }
static uint8_t a_pf[PX_NBLK + 1] = {0};   /* v38: CPU per block (the tuner's footer) */
static volatile uint8_t a_tmute;
static float tuner_hz;
static volatile uint8_t ua_reamp;                                /* v102 prototype: reamp (px_uaudio.h) */
#include "../firmware/px_midi.h"          /* (ui.h's MIDI page, #10) */
static void midi_persist(void) { }
static void b_num(char *d, uint32_t v) { char t[12]; int n = 0; while (*d) d++; do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v); while (n) *d++ = t[--n]; *d = 0; }
static void b_str(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; }
#include "../firmware/ui_text.h"
#include "../firmware/ui.h"
static void load_preset(uint32_t i) { st_get(i, &PRESET); ui_fs = st_fs_of(i); st_gs_of(i, ui_gs); st_fx_of(i, ui_fx); px_scene_record scene; st_scene_of(i, &scene); ui_scene_load(&scene); ui_fs_mode_load(st_mode_of(i)); }   /* (v75: and its gestures; v100: and its footswitch mode) */
static uint32_t dsp_load = 42u;
static int dsp_bypass;
static uint32_t ed_load(void) { return dsp_load; }
static px_global_t a_gl;                               /* v75: the global settings: the simulator has no audio to apply them to */
/* the level training listens to a guitar: here an engine of its own hears one played as the page asks, loud then normal ("#guitar LOUD NORMAL", % of full
 * scale; faster than a person, so that a test does not wait) */
static float tr_amp[2] = {0.6f, 0.2f}, tr_hum = 0.002f;   /* tr_hum: the muted strings' hum, for SYNTH NOISE ("#hum N", 1/10000 of full scale) */
static void train_play(void)
{
    static px_engine *te; static unsigned at;
    px_train_t t;
    px_train_get(&t);
    if (t.state != PX_TRAIN_LOUD && t.state != PX_TRAIN_NORMAL && t.state != PX_TRAIN_QUIET) return;
    if (!te) { te = malloc(sizeof *te); px_engine_init(te, 44100.0f); px_preset_t p; px_preset_base(&p); memset(p.on, 0, sizeof p.on); px_engine_set(te, &p); }
    for (int b = 0; b < 24; b++) {
        float x[64], y[64];
        for (int k = 0; k < 64; k++, at++) { const float s = (float)(at % 22050u) / 44100.0f; x[k] = t.state == PX_TRAIN_QUIET ? tr_hum * sinf(2.0f * 3.14159265f * 100.0f * s) : tr_amp[t.state == PX_TRAIN_NORMAL] * expf(-3.0f * s) * sinf(2.0f * 3.14159265f * 196.0f * s); }
        px_engine_process(te, x, y, 64);
    }
}
static void audio_globals(const px_global_t *g) { a_gl = *g; }
static float ed_tuner_hz(void);
static uint32_t dsp_shed, dsp_nshed;                   /* v75: the blocks the load safeguard switched off (#dsp shed MASK), how many times */
#include "../firmware/px_clock.h"
static uint32_t ed_flags(void) { return (dsp_bypass ? 1u : 0u) | 2u | (dsp_shed ? 4u : 0u) | (clk_fast ? 8u : 0u); }
static uint32_t ed_shed_mask(void) { return dsp_shed; }
static float ed_tuner_hz(void) { return tuner_hz; }
static uint32_t ed_shed_count(void) { return dsp_nshed; }
static void ui_restore_shed(void) { dsp_shed = 0; }
static uint32_t gate_level, gate_open;                 /* "#gate N O" */
static int ed_gate(uint32_t *level, uint32_t *open) { *level = gate_level; *open = gate_open; return PRESET.on[PX_B_GATE]; }
static uint32_t ed_stat(uint32_t k) { return k < 2u ? dsp_load : k < 4u ? 0u : 4096u; }
static uint32_t ed_ua_stat(uint32_t k) { return k == 0u && ua_reamp ? 16u : 0u; }   /* v42: USB audio's figures: no computer records here */

/* ---- SysEx in/out ---- */
static uint8_t frame[2048];
static uint32_t frame_len, frame_full;
static int ota_frame_get(const uint8_t **p, uint32_t *n) { if (!frame_full) return 0; *p = frame; *n = frame_len; return 1; }
static void ota_frame_done(void) { frame_full = 0; }
static int ota_wire_send(const uint8_t *p, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) printf("%02x", p[i]);
    printf("\n");
    fflush(stdout);
    return 0;
}

#include "../firmware/px_midi.h"
#define ST_BOOT_ALSO() do { nm_scan(); (void)ir_replay(); ir_scan(); } while (0)
static void nm_scan(void);
static int ir_replay(void);
static void ir_scan(void);
#include "../firmware/px_store.h"
#include "../firmware/px_models.h"
static void nm_changed(uint32_t slot) { (void)slot; }
#include "../firmware/px_irs.h"
static void ir_changed(uint32_t slot) { (void)slot; }
static void fz_changed(uint32_t id) { (void)id; }
#include "../firmware/px_frozen.h"
#include "../firmware/px_level.h"
#include "../firmware/ui_global.h"
/* the editor over Bluetooth LE MIDI: the pedal's own px_ble_ed.h behind the pinned stack's BLE-MIDI codec (stdin "ble <hex>": one notification in; stdout "ble <hex>": one out) */
#define OP_BLE_ED 1
static uint8_t bed_conn_v = 1;
#define bed_conn bed_conn_v
#define BED_NOW() ms_now()
#include "../firmware/px_ble_ed.h"
#include "../third_party/optimist_ble/firmware/src/ble/ble_midi.c"
#include "../firmware/px_editor.h"

static struct ble_midi_dec ble_dec;
static uint32_t ble_cap = 20;                          /* ATT MTU - 3 (--ble-cap N) */
static void ble_sink(void *ctx, uint32_t pkt, uint16_t ts) { (void)ctx; (void)ts; bed_in(pkt); }
static void ble_flush(const struct ble_midi_enc *e, const uint8_t *buf)
{
    uint16_t n = ble_midi_enc_len(e);
    if (!n) return;
    printf("ble ");
    for (uint16_t i = 0; i < n; i++) printf("%02x", buf[i]);
    printf("\n");
    fflush(stdout);
}
static void ble_drain(void)
{
    uint8_t buf[512];
    struct ble_midi_enc e;
    uint32_t pkt, t;
    ble_midi_enc_begin(&e, buf, (uint16_t)ble_cap);
    while (bed_peek(&pkt, &t)) {
        int r = ble_midi_enc_add(&e, pkt, t);
        if (!r) {
            if (!ble_midi_enc_len(&e)) break;
            ble_flush(&e, buf);
            ble_midi_enc_begin(&e, buf, (uint16_t)ble_cap);
            continue;
        }
        bed_pop();
    }
    ble_flush(&e, buf);
}

static int hexv(int c) { return c <= '9' ? c - '0' : (c | 32) - 'a' + 10; }
static int closed;
static void pedal(const char *l)
{
    int b, k, v;
    if (sscanf(l, "set %d %d %d", &b, &k, &v) == 3 && b >= 0 && b < PX_NBLK && k >= 0 && k < PX_NPAR) PRESET.p[b][k] = (uint8_t)v;
    else if (sscanf(l, "on %d %d", &b, &v) == 2 && b >= 0 && b < PX_NBLK) PRESET.on[b] = (uint8_t)(v != 0);
    else if (sscanf(l, "preset %d", &v) == 1 && v >= 0 && v < (int)ST_NSLOT) { cur_preset = (uint32_t)v; load_preset(cur_preset); }
    else if (sscanf(l, "focus %d", &b) == 1 && b >= 0 && b < PX_NBLK) { ui_blk = (uint32_t)b; ui_mode = M_BLOCK; }
}

/* ---- the controls: ui.h's own dispatch (ui_action, ui_turn, ui_buttons), as the pedal's main loop (openpocket.c) uses it ---- */
static const char *const BUTTON[] = {"fs_up", "fs_dn", "push", "home", "fx", "mod", "amp", "cab", "dly", "rev"};   /* (UB_ order) */
enum { N_BUTTON = sizeof BUTTON / sizeof *BUTTON };
static const struct { const char *name; int act; } GESTURE[] = {
    {"push_long", UA_SAVE}, {"dpush", UA_MOVE}, {"home_long", UA_TUNER}, {"feet", UA_FEET},
    {"home_fx", UA_MIDI}, {"home_cab", UA_STOMP}, {"home_push", UA_BYP},
    {"fx_long", UA_EDIT}, {"mod_long", UA_EDIT + 1}, {"amp_long", UA_EDIT + 2}, {"cab_long", UA_EDIT + 3}, {"dly_long", UA_EDIT + 4}, {"rev_long", UA_EDIT + 5}};
static char last_press[32];
static uint32_t n_press;
static void noted(const char *n) { snprintf(last_press, sizeof last_press, "%s", n); n_press++; }
static const char *press(const char *n)
{
    int a = -1;
    uint32_t i;
    for (i = 0; i < N_BUTTON; i++) if (!strcmp(n, BUTTON[i])) a = (int)i;
    for (i = 0; i < sizeof GESTURE / sizeof *GESTURE; i++) if (!strcmp(n, GESTURE[i].name)) a = GESTURE[i].act;
    if (a < 0) return "unknown control";
    if (a == UA_MOVE && ui_mode != M_CHAIN) return "dpush: only on the chain page";
    ui_action(a);
    noted(n);
    return 0;
}
static int knob_pos;                                   /* detents turned since the start: where the knob points */
static void knob(int n, int fast)
{
    knob_pos += n;
    for (int i = 0; i < (n < 0 ? -n : n); i++) ui_turn(n < 0 ? -1 : 1, fast);
}

/* ---- a button held down, timed by ui_buttons as on the pedal: the footswitches act at the press, the
 * others at the release or after a hold; both footswitches within 150 ms open the tuner ---- */
static uint32_t held;
static void buttons_at(uint32_t now)                   /* ui_buttons, and what acted as last_press: a press, a release, a hold */
{
    static const char *const HOLD[UB_N] = {[UB_PUSH] = "push_long", [UB_HOME] = "home_long", [UB_FX] = "fx_long", [UB_MOD] = "mod_long", [UB_AMP] = "amp_long",
                                             [UB_CAB] = "cab_long", [UB_DLY] = "dly_long", [UB_REV] = "rev_long"};
    uint32_t was = ug.held;
    uint8_t fired[UB_N];
    memcpy(fired, ug.fired, sizeof fired);
    ui_buttons(now, held);
    static const struct { int b; const char *n; } WITH[] = {{UB_FX, "home_fx"}, {UB_CAB, "home_cab"}, {UB_PUSH, "home_push"}};   /* HOME with another button: both have acted, in this pass, by a press */
    for (int i = 0; i < 3; i++) {
        const uint32_t two = 1u << UB_HOME | 1u << WITH[i].b;
        if ((held & two) == two && (held & ~was & two) && ug.fired[UB_HOME] && ug.fired[WITH[i].b]) { noted(WITH[i].n); return; }
    }
    for (int b = 0; b < UB_N; b++) {
        uint32_t m = 1u << b;
        if (HOLD[b] && !fired[b] && ug.fired[b]) noted(HOLD[b]);
        else if (!HOLD[b] && !(was & m) && (held & m)) noted(BUTTON[b]);
        else if (HOLD[b] && (was & m) && !(held & m) && !fired[b]) noted(BUTTON[b]);
    }
}
static int button(const char *n)
{
    for (int i = 0; i < N_BUTTON; i++) if (!strcmp(n, BUTTON[i])) return i;
    return -1;
}
static const char *button_set(const char *n, int down, uint32_t now)
{
    int b = button(n);
    if (b < 0) return "unknown button";
    held = down ? held | 1u << b : held & ~(1u << b);
    buttons_at(now);
    return 0;
}
static void buttons_service(uint32_t now) { buttons_at(now); }

/* ---- what the host asks for ---- */
static void frame_draw(void)                           /* what the main loop does after each pass */
{
    ui_render();
    char c[12];
    ui_dg.load = ui_dg.peak = dsp_load; ui_dg.cores = 2; ui_dg.split = 1; ui_dg.guard = 93; ui_dg.bypass = (uint8_t)dsp_bypass;
    ui_dg.cl[0] = dsp_load; ui_dg.cl[1] = dsp_load * 9u / 10u;
    ui_shed = (uint16_t)dsp_shed;
    ui_load_text(c, dsp_load, 0, dsp_bypass, 0);
    ui_status(c, ui_load_kind(dsp_load, 0, dsp_bypass, 0));
    if (ui_mode == M_TUNER) tuner_draw(tuner_hz);
    if (ui_mode == M_DIAG) diag_draw();
}
static void json_str(const char *s)
{
    putchar('"');
    for (; *s; s++) { if (*s == '"' || *s == '\\') putchar('\\'); putchar(*s); }
    putchar('"');
}
static void json_list(const uint8_t *a, int n)
{
    putchar('[');
    for (int i = 0; i < n; i++) printf("%s%d", i ? "," : "", a[i]);
    putchar(']');
}
static void status(void)
{
    static const char *const MODE[] = {"chain", "block", "edit", "tuner", "save", "move", "midi", "list", "diag", "valve", "global", "patch", "scenes", "footswitch", "paths"};
    _Static_assert(sizeof MODE / sizeof *MODE == M_PATHS + 1, "edsim: a ui_mode without a name in MODE[]");
    frame_draw();
    printf("#status {\"slot\":%u,\"name\":", cur_preset);
    json_str(PRESET.name);
    printf(",\"dirty\":%d,\"saved\":%d,\"mode\":\"%s\",\"block\":%u,\"item\":%u,\"volume\":%u,\"battery_mv\":%d,\"usb_mv\":%d,"
           "\"tuner_hz\":%.2f,\"writes_ok\":%d,\"frame\":%u,\"dsp\":{\"load\":%u,\"bypass\":%u,\"core1\":%u},"
           "\"last_press\":", ui_dirty(), st_saved(cur_preset), MODE[ui_mode], ui_blk, ui_item, master_vol, bat_mv, bat_usb_mv,
           (double)tuner_hz, writes_ok, fb_gen, ed_load(), ed_flags() & 1u, ed_flags() >> 1 & 1u);
    json_str(last_press);
    printf(",\"stomp\":%u,\"bypass\":%u,\"fs\":[%u,%u]", ui_stomp, ui_byp, ui_fs_get(0), ui_fs_get(1));   /* v48 */
    printf(",\"whammyUnison\":%s", ui_whammy_unison() ? "true" : "false");
    int sw = 0;                                        /* what the footswitches are changing now (px_fsx.h): [control, value] */
    const px_preset_t *heard = ui_fx_view();
    printf(",\"switched\":[");
    for (int i = 0; i < 2; i++) if (fx_held(i)) printf("%s[%u,%u]", sw++ ? "," : "", fxs[i].ctl, *fx_ref((px_preset_t *)heard, fxs[i].ctl));
    printf("]");
    printf(",\"global\":{\"hpf\":%u,\"hum\":%u,\"lim\":%u,\"lvl\":%u,\"hush\":%u,\"ir\":%u,\"rv\":%u,\"rvMix\":%u,\"rvDecay\":%u,\"rvTone\":%u,\"trn\":%u,\"nl\":%u,\"np\":%u,\"lp\":%u,\"eq\":",
           a_gl.hpf, a_gl.hum, a_gl.lim, a_gl.lvl, 0, a_gl.ir, a_gl.rv, a_gl.rv_mix, a_gl.rv_dec, a_gl.rv_tone, a_gl.trn, a_gl.nl, a_gl.np, a_gl.lp);
    json_list(a_gl.eq, 5);
    printf(",\"lights\":%u,\"buttons\":[", st_cfg.lights);
    for (unsigned i = 0; i < ST_NBTN; i++) printf("%s%u", i ? "," : "", st_cfg.btn[i]);
    printf("]}");
    printf(",\"presses\":%u,\"knob\":%d,\"held\":[", n_press, knob_pos);
    for (int i = 0, n = 0; i < N_BUTTON; i++) if (held >> i & 1u) { printf(n++ ? "," : ""); json_str(BUTTON[i]); }
    printf("],\"preset\":{\"valveOn\":%s,\"valveDrive\":%u,\"patchVolume\":%u,\"valveLevel\":%u,\"name\":",
           PRESET.valve_on ? "true" : "false", (unsigned)PRESET.valve_drive, (unsigned)PRESET.patch_volume, (unsigned)PRESET.valve_level);
    json_str(PRESET.name);
    printf(",\"on\":"); json_list(PRESET.on, PX_NBLK);
    printf(",\"type\":"); json_list(PRESET.type, PX_NBLK);
    printf(",\"order\":"); json_list(PRESET.order, PX_NBLK);
    printf(",\"p\":[");
    for (int b = 0; b < PX_NBLK; b++) { printf(b ? "," : ""); json_list(PRESET.p[b], PX_NPAR); }
    printf("]}}\n");
    fflush(stdout);
}
static void screen(void)
{
    frame_draw();
    printf("#screen ");
    for (int i = 0; i < 240 * 240; i++) printf("%04x", fb[i]);
    printf("\n");
    fflush(stdout);
}
static int write_flash(const char *path)                /* whole, or not at all: a session never reads half a flash */
{
    char tmp[1024];
    FILE *f;
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    f = fopen(tmp, "wb");
    if (!f) return -1;
    if (fwrite(nor, 1, sizeof nor, f) != sizeof nor) { fclose(f); remove(tmp); return -1; }
    if (fclose(f)) { remove(tmp); return -1; }
    return rename(tmp, path);
}
static const char *persist;

static void command(const char *l)
{
    int v, w;
    char name[32];
    double d;
    if (!strncmp(l, "#pedal ", 7)) pedal(l + 7);
    else if (!strcmp(l, "#dump")) {           /* "#state SLOT|NAME|WRITES_OK|FOCUS|ON..|TYPE..|P(AMP)..|ORDER.." */
        int i;
        printf("#state %u|%s|%d|%u|", cur_preset, PRESET.name, writes_ok, ui_blk);
        for (i = 0; i < PX_NBLK; i++) printf("%d%s", PRESET.on[i], i < PX_NBLK - 1 ? "," : "|");
        for (i = 0; i < PX_NBLK; i++) printf("%d%s", PRESET.type[i], i < PX_NBLK - 1 ? "," : "|");
        for (i = 0; i < PX_NPAR; i++) printf("%d%s", PRESET.p[PX_B_SYN][i], i < PX_NPAR - 1 ? "," : "|");
        for (i = 0; i < PX_NBLK; i++) printf("%d%s", PRESET.order[i], i < PX_NBLK - 1 ? "," : "|");
        printf("%u,%u,%u,%u,%u,%u\n", PRESET.rt_split, PRESET.rt_merge, PRESET.rt_ga, PRESET.rt_gb, PRESET.rt_b0, PRESET.rt_b1);   /* D5: the parallel routing */
        fflush(stdout);
    } else if (sscanf(l, "#press %31s", name) == 1) {
        const char *err = press(name);
        printf(err ? "#press err %s\n" : "#press ok\n", err);
        fflush(stdout);
    } else if (sscanf(l, "#down %31s", name) == 1) {
        const char *err = button_set(name, 1, ms_now());
        printf(err ? "#down err %s\n" : "#down ok\n", err);
        fflush(stdout);
    } else if (sscanf(l, "#up %31s", name) == 1) {
        const char *err = button_set(name, 0, ms_now());
        printf(err ? "#up err %s\n" : "#up ok\n", err);
        fflush(stdout);
    } else if ((w = sscanf(l, "#knob %d %31s", &v, name)) >= 1) {
        knob(v, w == 2 && !strcmp(name, "fast"));
        printf("#knob ok\n");
        fflush(stdout);
    } else if (sscanf(l, "#vol %d", &v) == 1) {
        master_vol = (uint32_t)(v < 0 ? 0 : v > 100 ? 100 : v);
        printf("#vol ok\n");
        fflush(stdout);
    } else if ((w = sscanf(l, "#bat %d %d", &v, &bat_usb_mv)) >= 1) {
        bat_mv = v;
        if (w == 1) bat_usb_mv = 0;
        printf("#bat ok\n");
        fflush(stdout);
    } else if (sscanf(l, "#hz %lf", &d) == 1) {
        tuner_hz = (float)d;
        printf("#hz ok\n");
        fflush(stdout);
    } else if (sscanf(l, "#dsp load %d", &v) == 1 && v >= 0 && v <= 999) {
        dsp_load = (uint32_t)v;
        printf("#dsp ok\n");
        fflush(stdout);
    } else if (sscanf(l, "#dsp shed %d", &v) == 1 && v >= 0 && v < 1024) {
        dsp_shed = (uint32_t)v; if (v) dsp_nshed++;
        printf("#dsp ok\n");
        fflush(stdout);
    } else if (sscanf(l, "#dsp bypass %d", &v) == 1) {
        dsp_bypass = v != 0;
        printf("#dsp ok\n");
        fflush(stdout);
    } else if (sscanf(l, "#gate %d %d", &v, &w) == 2) {
        gate_level = (uint32_t)(v < 0 ? 0 : v > 200 ? 200 : v); gate_open = w != 0;
        printf("#gate ok\n");
        fflush(stdout);
    } else if (sscanf(l, "#hum %d", &v) == 1) {
        tr_hum = (float)v / 10000.0f; printf("#hum ok\n");
    } else if (sscanf(l, "#guitar %d %d", &v, &w) == 2) {
        tr_amp[0] = (float)v * 0.01f; tr_amp[1] = (float)w * 0.01f;
        printf("#guitar ok\n");
        fflush(stdout);
    } else if (!strcmp(l, "#status")) status();
    else if (!strcmp(l, "#screen")) screen();
    else if (!strncmp(l, "#failflash ", 11)) { fl_fail_n = atoi(l + 11); printf("#failflash ok\n"); fflush(stdout); }
    else if (!strcmp(l, "#erases")) { printf("#erases %d\n", fl_erases); fflush(stdout); }
    else if (!strncmp(l, "#flash ", 7)) {
        printf(write_flash(l + 7) ? "#flash err\n" : "#flash ok\n");
        fflush(stdout);
    }
}
static void poll_in(uint32_t ms)
{
    static char line[8192];
    static size_t ll;
    fd_set fs;
    struct timeval tv = {0, (long)ms * 1000};
    if (frame_full || bed_ready || closed) return;
    FD_ZERO(&fs);
    FD_SET(0, &fs);
    if (select(1, &fs, 0, 0, &tv) <= 0) return;
    for (;;) {
        char c;
        ssize_t r = read(0, &c, 1);
        if (r <= 0) { closed = 1; return; }
        if (c == '\n') break;
        if (ll < sizeof line - 1) line[ll++] = c;
    }
    line[ll] = 0;
    ll = 0;
    if (line[0] == '#') { command(line); return; }
    if (!strncmp(line, "ble ", 4)) {
        uint32_t n = 0, i;
        uint8_t m[512];
        for (i = 4; line[i] && line[i + 1] && n < sizeof m; i += 2) m[n++] = (uint8_t)(hexv(line[i]) << 4 | hexv(line[i + 1]));
        ble_midi_dec(&ble_dec, m, (uint16_t)n, ble_sink, 0);
        return;
    }
    {
        uint32_t n = 0, i;
        uint8_t m[4096];
        for (i = 0; line[i] && line[i + 1] && n < sizeof m; i += 2) m[n++] = (uint8_t)(hexv(line[i]) << 4 | hexv(line[i + 1]));
        if (n >= 2 && m[0] == 0xF0 && m[n - 1] == 0xF7 && n - 2 <= sizeof frame) {   /* usb.c: the bytes between F0 and F7 */
            memcpy(frame, m + 1, n - 2);
            frame_len = n - 2;
            frame_full = 1;
        }
    }
}

int main(int argc, char **argv)
{
    const char *dump = 0;
    memset(nor, 0xFF, sizeof nor);
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--dump") && i + 1 < argc) dump = argv[++i];
        else if (!strcmp(argv[i], "--ble-cap") && i + 1 < argc) ble_cap = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--persist") && i + 1 < argc) persist = argv[++i];
        else { FILE *f = fopen(argv[i], "rb"); if (f) { if (fread(nor, 1, sizeof nor, f)) { } fclose(f); } }
    }
    if (persist) {                                      /* a session's flash: left as it was, or blank the first time */
        FILE *f = fopen(persist, "rb");
        if (f) {
            if (fread(nor, 1, sizeof nor, f) != sizeof nor) { fprintf(stderr, "edsim: %s: need 1 MiB\n", persist); return 2; }
            fclose(f);
        }
    }
    px_store_boot();                                    /* the slots, the last one saved, the settings (as the pedal boots) */
    uc.screen = -1;
    ui_invalidate();
    printf("#port YAFX\n");
    fflush(stdout);
    while (!closed) {
        poll_in(5);
        train_play();
        ed_service(ms_now());
        ble_drain();
        buttons_service(ms_now());
        frame_draw();
        if (persist && flash_dirty) { flash_dirty = 0; if (write_flash(persist)) fprintf(stderr, "edsim: cannot write %s\n", persist); }
    }
    if (dump) { FILE *f = fopen(dump, "wb"); if (f) { fwrite(nor, 1, sizeof nor, f); fclose(f); } }
    return 0;
}

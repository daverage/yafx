/* SPDX-License-Identifier: GPL-3.0-only
 * YAFX: a footswitch (STOMP mode) that controls any setting, LATCH or MOMENTARY.
 *
 * ui_fs (px_store.h) has four bits a footswitch and every code is taken, so an assignment of this kind stands beside it: two bytes a
 * footswitch, ui_fx[2 * i] what it controls (FX_*, bit 7 momentary; 0xFF none) and ui_fx[2 * i + 1] the value it changes to. While one is
 * set, that footswitch's bits in ui_fs read 15 (nothing), which is all an older firmware sees. A latching on / off, Valve, path or
 * BYPASS has a code in ui_fs and is kept there, so a preset that uses only those stays as earlier versions wrote it.
 *
 * A setting, an effect's or Valve's on / off and the patch volume are changed on the way to the engine (ui_to_px, px_audio.h): PRESET keeps its own value,
 * so the switch never makes the preset EDITED and a save never keeps a switched value. BYPASS, the paths and the scenes have a state of
 * their own, which the switch changes and a momentary one puts back.
 * Included by ui.h, after the scenes, the paths and BYPASS. */
#pragma once

enum {
    FX_ON = PX_NB0 * PX_NPAR,          /* 0 .. 49: setting k of block b (0..9), b * 5 + k; 50 .. 59: block b on / off */
    FX_VDRIVE = FX_ON + PX_NB0, FX_VLEVEL, FX_VON, FX_VOL, FX_PA, FX_PB, FX_BYP, FX_SCENE,
    FX_SET2 = FX_SCENE + 3,            /* 70 .. 89: the settings of the blocks after those, (b - 10) * 5 + k; 90 .. 93: them on / off */
    FX_ON2 = FX_SET2 + (PX_NBLK - PX_NB0) * PX_NPAR, FX_SCENE_D = FX_ON2 + PX_NBLK - PX_NB0,   /* 94: scene D (A, B, C: 67 .. 69) */
    FX_N
};
static int fx_blk(unsigned c)          /* the block a control belongs to; -1: none */
{
    return c < FX_ON ? (int)(c / PX_NPAR) : c < FX_VDRIVE ? (int)(c - FX_ON) : c < FX_SET2 || c >= FX_SCENE_D ? -1
         : (int)(c < FX_ON2 ? PX_NB0 + (c - FX_SET2) / PX_NPAR : PX_NB0 + c - FX_ON2);
}
static int fx_par(unsigned c) { return c < FX_ON ? (int)(c % PX_NPAR) : c >= FX_SET2 && c < FX_ON2 ? (int)((c - FX_SET2) % PX_NPAR) : -1; }   /* which of its settings; -1: not a setting */
static unsigned fx_set_of(unsigned b, unsigned k) { return b < PX_NB0 ? b * PX_NPAR + k : FX_SET2 + (b - PX_NB0) * PX_NPAR + k; }
static unsigned fx_on_of(unsigned b) { return b < PX_NB0 ? FX_ON + b : FX_ON2 + b - PX_NB0; }
static int fx_scene(unsigned c) { return c >= FX_SCENE && c < FX_SET2 ? (int)(c - FX_SCENE) : c == FX_SCENE_D ? 3 : -1; }   /* which scene; -1: not one */
static unsigned fx_scene_code(unsigned s) { return s < 3u ? FX_SCENE + s : FX_SCENE_D; }
#define FX_WHAMMY 126u                 /* (ui_sw_view only: the older momentary Whammy / Feedback) */
#define FX_NONE 127u
#define FX_MOM  0x80u
#define UI_FS_SET 16u                  /* ui_fs_get: the footswitch has an assignment of this kind */
typedef char fx_codes_check[(FX_ON == 50 && FX_SET2 == 70 && FX_ON2 == 90 && FX_SCENE_D == 94 && PX_SCENES == 4u) ? 1 : -1];   /* (stored and on the wire: never renumber) */

static struct { uint8_t on, ctl, base, type, scene; } fxs[2];   /* engaged: by which assignment, the value and type PRESET had, the scene it was in */
static uint8_t fx_loads;                                        /* counts the presets loaded: a page still editing the one before */
static uint8_t fx_back[2] = {0xFF, 0xFF};                       /* a scene switch: the scene to go back to */

static unsigned fx_ctl(int i) { return ui_fx[2 * i] & 0x7Fu; }
static int fx_has(int i) { return fx_ctl(i) < FX_N; }
static int fx_mom(int i) { return fx_has(i) && (ui_fx[2 * i] & FX_MOM); }
static unsigned fx_max(unsigned c)     /* the largest value of a control; 1: on / off, 0: it has no value */
{
    return fx_par(c) >= 0 || c == FX_VDRIVE || c == FX_VOL ? 100u : c == FX_VLEVEL ? PX_VALVE_LEVEL_MAX : fx_blk(c) >= 0 || c == FX_VON ? 1u : 0u;
}
static uint8_t *fx_ref(px_preset_t *p, unsigned c)              /* where a preset keeps it; 0: not in the preset, or no control there */
{
    const int b = fx_blk(c), k = fx_par(c);
    if (b >= 0) return k < 0 ? &p->on[b] : px_par_fixed(b, p->type[b], k) ? 0 : &p->p[b][k];
    return c == FX_VDRIVE ? &p->valve_drive : c == FX_VLEVEL ? &p->valve_level : c == FX_VON ? &p->valve_on : c == FX_VOL ? &p->patch_volume : 0;
}
static int fx_held(int i) { return ui_stomp && fxs[i].on && fx_ref(&PRESET, fxs[i].ctl) != 0; }   /* footswitch i is changing the preset's sound */
static void ui_fx_apply(px_preset_t *p)                         /* p, a copy of PRESET: with what the footswitches change */
{
    for (int i = 0; i < 2; i++) {
        if (!fx_held(i)) continue;
        *fx_ref(p, fxs[i].ctl) = fx_max(fxs[i].ctl) == 1u ? !fxs[i].base : ui_fx[2 * i + 1];
    }
}
static uint32_t ui_fx_sig(void)        /* changes when what the footswitches do to the sound changes */
{
    uint32_t s = 0;
    for (int i = 0; i < 2; i++) s = s << 16 | (fx_held(i) ? 0x8000u | (uint32_t)fxs[i].ctl << 8 | ui_fx[2 * i + 1] : 0u);
    return s;
}
static const px_preset_t *ui_fx_view(void)                      /* the preset as it sounds (the lights, the tiles) */
{
    static px_preset_t heard;
    if (!fx_held(0) && !fx_held(1)) return &PRESET;
    heard = PRESET;
    ui_fx_apply(&heard);
    return &heard;
}

static int fx_take(unsigned c)         /* control c is being set by hand while a footswitch changes it: the switch lets go. The value it had given it; -1: no switch had it */
{
    int v = -1;
    for (int i = 0; i < 2; i++) if (fx_held(i) && fxs[i].ctl == c) v = *fx_ref((px_preset_t *)ui_fx_view(), c);
    for (int i = 0; i < 2; i++) if (fxs[i].on && fxs[i].ctl == c) fxs[i].on = 0;
    return v;
}
static void fx_grab(int i, unsigned c)
{
    const uint8_t *v = fx_ref(&PRESET, c);
    fxs[i].base = v ? *v : 0u;
    fxs[i].type = fx_par(c) >= 0 ? PRESET.type[fx_blk(c)] : 0u;
    fxs[i].scene = ui_scene;
}
static void ui_fx_release(int i)       /* back to the preset's own; a momentary switch puts back what it switched */
{
    const unsigned c = fxs[i].ctl;
    if (!fxs[i].on) return;
    fxs[i].on = 0;
    if (c == FX_BYP) ui_byp = ui_stomp ? fxs[i].base : 0u;
    else if ((c == FX_PA || c == FX_PB) && PRESET.rt_split) ui_pmute = (uint8_t)((ui_pmute & ~(1u << (c - FX_PA))) | fxs[i].base << (c - FX_PA));
    else if (fx_scene(c) >= 0 && ui_scene == fx_scene(c)) ui_scene_select(fx_back[i]);   /* (another scene chosen meanwhile stays) */
}
static void ui_fx_reset(void)          /* another preset is loaded: nothing engaged; what a held switch did outside the preset is undone */
{
    fx_loads++;
    ui_frozen = PX_FRZ_NONE;
    for (int i = 0; i < 2; i++) {
        if (fxs[i].on && fxs[i].ctl == FX_BYP) ui_byp = fxs[i].base;
        fxs[i].on = 0;
        fx_back[i] = 0xFF;
    }
}
static void ui_fx_let_go(void) { for (int i = 0; i < 2; i++) if (fxs[i].on && fx_mom(i)) ui_fx_release(i); }   /* the held ones */
static void ui_fx_press(int i)         /* a latching one: pressed again, it goes back */
{
    const unsigned c = fx_ctl(i);
    const int mom = fx_mom(i);
    if (!fx_has(i) || (mom && fxs[i].on)) return;
    if (fx_scene(c) >= 0) {
        const uint8_t to = (uint8_t)fx_scene(c), was = ui_scene;
        if (!ui_scene_start || to >= ui_scene_count) return;
        if (was != to) { fx_back[i] = was; ui_scene_select(to); if (mom) { fxs[i].on = 1; fxs[i].ctl = (uint8_t)c; } }
        else if (!mom) ui_scene_select(fx_back[i] < ui_scene_count ? fx_back[i] : ui_scene_start - 1u);
        return;
    }
    if (fxs[i].on) { ui_fx_release(i); return; }
    if ((c == FX_PA || c == FX_PB) && !PRESET.rt_split) return;
    fx_grab(i, c);
    fxs[i].on = 1; fxs[i].ctl = (uint8_t)c;
    if (c == FX_BYP) { fxs[i].base = ui_byp; ui_byp ^= 1u; }
    else if (c == FX_PA || c == FX_PB) { fxs[i].base = (uint8_t)(ui_pmute >> (c - FX_PA) & 1u); ui_path_mute(c == FX_PB); }
}
/* every pass, after the buttons. The preset's own value moved (the knob, the editor, MIDI) or its effect has another type: that is what
 * plays, a latched switch is off again. Another scene: a latched one is off, a held one stays, on that scene's value */
static void ui_fx_service(void)
{
    if (ui_mode == M_TUNER) ui_fx_let_go();
    for (int i = 0; i < 2; i++) {
        if (!fxs[i].on) continue;
        const unsigned c = fxs[i].ctl;
        if (!ui_stomp) { ui_fx_release(i); continue; }
        const uint8_t *v = fx_ref(&PRESET, c);
        if (!v) continue;
        if (fxs[i].scene != ui_scene) { if (fx_mom(i)) fx_grab(i, c); else fxs[i].on = 0; }
        else if (*v != fxs[i].base || (fx_par(c) >= 0 && PRESET.type[fx_blk(c)] != fxs[i].type)) fxs[i].on = 0;
    }
}

/* ---- the assignment, one view of both kinds: what the footswitch controls (FX_*), 1 momentary, the value it changes to ---- */
static const uint8_t FX_OF_FS[16] = {FX_ON, FX_ON + 1, FX_ON + 2, FX_ON + 3, FX_ON + 4, FX_ON + 5, FX_ON + 6, FX_ON + 7, FX_ON + 8, FX_ON + 9,
                                     FX_VON, FX_PA, FX_BYP, FX_WHAMMY, FX_PB, FX_NONE};
static uint32_t ui_fs_get(int i);
static uint32_t ui_fs_act(int i)       /* the block, or other thing, the footswitch turns on and off: ui_fs_get's codes, and PX_ACT_NEW's for a block that has none there */
{
    const unsigned c = fx_ctl(i);
    return fx_has(i) && !fx_mom(i) && c >= FX_ON2 && c < FX_SCENE_D ? px_act_of((unsigned)fx_blk(c)) : ui_fs_get(i);
}
static void ui_fs_put(int i, uint32_t t);
static unsigned ui_sw_view(int i, int *mom, unsigned *val)
{
    if (fx_has(i)) { *mom = fx_mom(i); *val = ui_fx[2 * i + 1]; return fx_ctl(i); }
    const unsigned c = FX_OF_FS[ui_fs_get(i) & 15u];
    *mom = c == FX_WHAMMY; *val = 0;
    return c;
}
static void ui_sw_set(int i, unsigned c, int mom, unsigned val)
{
    if (!mom || c >= FX_N) {           /* (a latching switch with a code of its own; nothing) */
        unsigned t = 0;
        while (t < 15u && FX_OF_FS[t] != c) t++;
        if (t < 15u || c >= FX_N) { ui_fs_put(i, t); return; }
    }
    const uint8_t b = (uint8_t)(c | (mom ? FX_MOM : 0u));
    if (ui_fx[2 * i] != b) { ui_fs_put(i, UI_FS_NONE); ui_fx[2 * i] = b; }
    ui_fx[2 * i + 1] = (uint8_t)(val > fx_max(c) ? fx_max(c) : val);
}
/* the four bytes from the store: one that does not read as an assignment is none */
static void ui_fx_check(void)
{
    for (int i = 0; i < 2; i++) if (!fx_has(i) || ui_fx[2 * i + 1] > fx_max(fx_ctl(i))) ui_fx[2 * i] = ui_fx[2 * i + 1] = 0xFFu;
}
static const char *fx_setting_name(unsigned c) { const int b = fx_blk(c), k = fx_par(c); return k < px_nparams(b, PRESET.type[b]) ? px_param_name(b, PRESET.type[b], k) : "--"; }
static void fx_text(char *s, unsigned c, unsigned v)            /* a value as its own page shows it */
{
    char x[12] = "";
    if (fx_par(c) >= 0) { if (!px_param_text(fx_blk(c), PRESET.type[fx_blk(c)], fx_par(c), (int)v, x)) num3(x, v); b_str(s, x); }
    else if (c == FX_VDRIVE) { b_num(s, (unsigned)px_valve_drive_db((uint8_t)v)); b_str(s, " DB"); }
    else if (c == FX_VLEVEL) global_db(s, (int)v - (int)PX_VALVE_LEVEL_UNITY);
    else if (c == FX_VOL) { ui_db_tenths(s, ((int)v - 50) * 3); b_str(s, " DB"); }
}

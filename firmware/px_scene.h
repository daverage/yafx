/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stddef.h>

#define PX_SCENES 3u
#define PX_SCENE_NAME 10u
#define PX_SCENE_TWO 4u

typedef struct {
    uint8_t on[2];
    uint8_t p[PX_NBLK][PX_NPAR];
    uint8_t valve_on, valve_drive, valve_level, volume;
} px_scene_sound;

typedef struct {
    /* Zero means scenes are disabled, otherwise the default scene plus one.
     * PX_SCENE_TWO marks an enabled patch with C hidden. Its sound stays in other[].
     * The default sound lives in the ordinary preset record. */
    uint8_t start;
    char name[PX_SCENES][PX_SCENE_NAME];
    px_scene_sound other[PX_SCENES - 1u];
} px_scene_record;

static inline int px_scene_start_valid(unsigned start)
{
    return start <= PX_SCENES || start == (PX_SCENE_TWO | 1u) || start == (PX_SCENE_TWO | 2u);
}

/* G1: a scene holds its own effect types. They ride in spare bits of the bytes the scene already has (the flash plan has no room for 20 more bytes per patch):
 * bit 7 of each block's first five settings (settings are 0..100) carry the type's low five bits, bit 7 of on[0] carries SYN's sixth (its ids reach 56), and bit 7 of
 * valve_on says "this scene has its own types" (a scene saved before has none and plays the patch's types). On the wire (px_editor.h) the bits are plain bytes. */
#define PX_SCENE_OWN_TYPES 0x80u
static inline int px_scene_has_types(const px_scene_sound *s) { return (s->valve_on & PX_SCENE_OWN_TYPES) != 0; }
static inline unsigned px_scene_type(const px_scene_sound *s, unsigned b)
{
    unsigned t = 0;
    for (unsigned k = 0; k < PX_NPAR; k++) t |= (unsigned)(s->p[b][k] >> 7) << k;
    if (b == PX_B_SYN) t |= (unsigned)(s->on[0] >> 7) << 5;
    return t;
}
static inline void px_scene_set_types(px_scene_sound *s, const uint8_t *type)
{
    for (unsigned b = 0; b < PX_NBLK; b++) {
        for (unsigned k = 0; k < PX_NPAR; k++) s->p[b][k] = (uint8_t)((s->p[b][k] & 0x7Fu) | ((type[b] >> k & 1u) << 7));
        if (b == PX_B_SYN) s->on[0] = (uint8_t)((s->on[0] & 0x7Fu) | ((type[b] >> 5 & 1u) << 7));
    }
    s->valve_on |= PX_SCENE_OWN_TYPES;
}

static inline void px_scene_capture(px_scene_sound *s, const px_preset_t *p)
{
    s->on[0] = s->on[1] = 0;
    for (unsigned b = 0; b < PX_NBLK; b++)
        s->on[b / 7u] |= (uint8_t)((p->on[b] != 0) << (b % 7u));
    memcpy(s->p, p->p, sizeof s->p);
    s->valve_on = p->valve_on != 0;
    s->valve_drive = p->valve_drive;
    s->valve_level = p->valve_level;
    s->volume = p->patch_volume;
    px_scene_set_types(s, p->type);
}

static inline void px_scene_apply(px_preset_t *p, const px_scene_sound *s)
{
    for (unsigned b = 0; b < PX_NBLK; b++) {
        p->on[b] = (s->on[b / 7u] >> (b % 7u)) & 1u;
        for (unsigned k = 0; k < PX_NPAR; k++) p->p[b][k] = s->p[b][k] & 0x7Fu;
        if (px_scene_has_types(s)) {                   /* (a type the catalogue does not have, from a damaged record: the patch's is kept) */
            const unsigned t = px_scene_type(s, b);
            if (!px_type_retired((int)b, (int)t)) p->type[b] = (uint8_t)t;
        }
    }
    p->valve_on = s->valve_on & 1u;
    p->valve_drive = s->valve_drive;
    p->valve_level = s->valve_level;
    p->patch_volume = s->volume;
}

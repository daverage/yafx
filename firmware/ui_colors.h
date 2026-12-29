/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — the blocks' colours (RGB565), on the pedal's screen and in the web editor (px_editor.h CAT_BLOCK;
 * docs/edicons.js has the same colours in full). The dark ink (UI_BG) reads on each of them: contrast 5 or more. */
#pragma once
static const uint16_t BLK_COL[PX_NBLK] = {
    0x3EF5, 0x5D9F,   /* GT (GATE): green, DYN (COMP): blue */
    0xC767,           /* PIT (PITCH): lime */
    0xFBC4,           /* SYN: orange */
    0xFBF8,           /* SFX: pink */
    0xCEFF,           /* EQ: pale blue */
    0xACFF,           /* MOD: lavender */
    0xFB2A,           /* DRV (DRIVE): red */
    0x471F,           /* FLT (FILTER): cyan */
    0xFE66,           /* BST: yellow */
    0xFD0C,           /* AMP: apricot */
    0xDDB1,           /* CAB: tan */
    0x7EBF,           /* DLY (DELAY): sky */
    0x9F54,           /* REV (REVERB): mint */
};

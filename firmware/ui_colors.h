/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — the blocks' colours (RGB565), on the pedal's screen and in the web editor (px_editor.h CAT_BLOCK;
 * docs/edicons.js has the same colours in full). The dark ink (UI_BG) reads on each of them: contrast 5 or more. */
#pragma once
static const uint16_t BLK_COL[PX_NBLK] = {
    0x6D3A, 0x6D3A,   /* GT (GATE), DYN (COMP): blue */
    0xA45A,           /* PIT (PITCH): purple */
    0xEBC6,           /* SYN: orange */
    0xDC36,           /* SFX: pink */
    0x7611,           /* EQ: green */
    0x951C,           /* MOD: lavender */
    0x4DF6,           /* DRV (DRIVE): teal */
    0x9E0A,           /* FLT (FILTER): lime */
    0xDDC9,           /* BST: yellow */
};

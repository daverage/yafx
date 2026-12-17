/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — the screen's palette (RGB565): openpocket.c on the pedal, tests/simlcd.h on the PC; docs/editor.css and
 * docs/yafx.css have the same colours in full. The blocks' colours: ui_colors.h. UI_BG is also the dark ink on every colour. */
#pragma once
enum { UI_BG = 0x10A3, UI_PANEL = 0x2125, UI_SEL = 0x2125, UI_LINE = 0x3A29,   /* a blue black, and what lies on it */
       UI_TXT = 0xEFBE, UI_DIM = 0xAD97, UI_ACC = 0xFE66,                      /* white, quiet text, yellow */
       UI_PAPER = 0xDF3D, UI_WIRE = 0x3C73,                                    /* the settings pages' pale blue, the chain's wire */
       UI_OK = 0x4EEE, UI_BAD = 0xFB2A, UI_ALERT = 0xE105 };                   /* green, red text, a red field (white on it) */

/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — the screen's palette (RGB565): openpocket.c on the pedal, tests/simlcd.h on the PC. The blocks' colours:
 * ui_colors.h. UI_BG is also the dark ink on a block's colour, on amber and on cream. */
#pragma once
enum { UI_BG = 0x18A2, UI_PANEL = 0x20E3, UI_SEL = 0x2923, UI_LINE = 0x39A5,   /* a warm black, and what lies on it */
       UI_TXT = 0xF75B, UI_DIM = 0xA4D1, UI_ACC = 0xEC89,                      /* cream, quiet text, amber */
       UI_OK = 0x7611, UI_BAD = 0xDA88, UI_ALERT = 0xC1A5 };                   /* green, red text, a red field (cream on it) */

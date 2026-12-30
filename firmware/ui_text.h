/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — screen drawing over lcd_win / lcd_px / lcd_end / lcd_rect (firmware/openpocket.c on the pedal,
 * tests/uisim.c on the PC): anti-aliased text and rounded boxes. */
#pragma once
/* ================= ANTI-ALIASED text (Inter and Barlow Condensed, 4-bit alpha) =================
 * ft_box(x, y, w, ...) draws a box of fixed width w and of the font's height: padding + text + padding,
 * in a single pixel stream (background included). Nothing is cleared first: no flicker. align 0 = left,
 * 1 = centre, 2 = right. Text that is too long is clipped. Capitals are shown in sentence case (ft_pretty). */
#include "fonts.h"
static int ft_glyph(const op_font *f, char c)
{
    if (f->n == 96 && c >= ' ') return c - ' ';        /* (the full fonts hold 0x20..0x7E in order, then a middle dot, fonts.h) */
    for (int i = 0; i < f->n; i++) if (f->chars[i] == c) return i;
    return 0;                                          /* unknown -> 1st character (space) */
}
/* names, labels and messages are stored in capitals and shown in sentence case: "FUZZ FACE" is "Fuzz face", "100 HZ" "100 Hz".
 * Text with a lower-case letter in it is left alone. The editor does the same (docs/edicons.js pretty). out: 41 bytes. */
static int ft_word(const char *w, uint32_t n, const char *list)      /* is w[0..n) one of the list's space-separated words? */
{
    while (*list) {
        uint32_t i = 0;
        while (i < n && list[i] == w[i]) i++;
        if (i == n && (list[i] == ' ' || !list[i])) return 1;
        while (*list && *list != ' ') list++;
        while (*list == ' ') list++;
    }
    return 0;
}
static uint8_t ft_caps;                /* 1: a title or a value: the capitals stay, the units are still written as units */
static const char *ft_pretty(const char *s, char *out)
{
    uint32_t n = 0;
    for (; s[n] && n < 40u; n++) { if (s[n] >= 'a' && s[n] <= 'z') return s; out[n] = s[n]; }
    out[n] = 0;
    for (uint32_t i = 0; i < n;) {
        uint32_t e = i, letter = 0, mark = 0;
        while (e < n && ((s[e] >= 'A' && s[e] <= 'Z') || (s[e] >= '0' && s[e] <= '9') || s[e] == '#')) {
            if (s[e] >= 'A') letter = 1; else mark = 1;
            e++;
        }
        const uint32_t len = e - i;
        if (!len) { i++; continue; }
        if (!letter || len < 2u || (mark && s[i] >= 'A') ||
            ft_word(s + i, len, "LFO EQ CE EP SQ HQ POG LA SR DSP MIDI USB PA IR SFX FX PC CC CPU YAFX")) { i = e; continue; }
        if (ft_word(s + i, len, "HZ")) out[i + 1u] = 'z';
        else if (ft_word(s + i, len, "KHZ")) { out[i] = 'k'; out[i + 2u] = 'z'; }
        else if (ft_word(s + i, len, "DB")) out[i] = 'd';
        else if (ft_caps && !ft_word(s + i, len, "MS")) { i = e; continue; }
        else {                                         /* a capital: at the start ("Uni-Vibe": of both) and after a wide gap */
            uint32_t w0 = i;                           /* the first character of what the hyphen joins */
            while (w0 && s[w0 - 1u] != ' ') w0--;
            const int first = i == 0u || (i > 1u && !w0 && s[i - 1u] == '-' && s[i - 2u] >= 'A' && s[i - 2u] <= 'Z') ||
                              (i > 1u && s[i - 1u] == ' ' && s[i - 2u] == ' ');
            const uint32_t from = ft_word(s + i, len, "MS") ? 0u : first ? 1u : 0u;
            for (uint32_t k = from; k < len; k++) if (out[i + k] >= 'A' && out[i + k] <= 'Z') out[i + k] = (char)(out[i + k] + 32);
        }
        i = e;
    }
    return out;
}
static uint32_t ft_width(const op_font *f, const char *s)
{
    uint32_t w = 0;
    char t[41];
    s = ft_pretty(s, t);
    while (*s) w += f->adv[ft_glyph(f, *s++)];
    return w;
}
static uint16_t ft_mix(uint16_t fg, uint16_t bg, uint32_t a)   /* a = 0..15 */
{
    uint32_t r = (((fg >> 11) & 31u) * a + ((bg >> 11) & 31u) * (15u - a)) / 15u;
    uint32_t g = (((fg >> 5) & 63u) * a + ((bg >> 5) & 63u) * (15u - a)) / 15u;
    uint32_t b = ((fg & 31u) * a + (bg & 31u) * (15u - a)) / 15u;
    return (uint16_t)((r << 11) | (g << 5) | b);
}
static uint32_t ft_code(const op_font *f, uint32_t i) { return (f->bits[i >> 1] >> ((i & 1u) ? 0 : 4)) & 15u; }
static uint32_t ft_box(uint32_t x, uint32_t y, uint32_t w, const char *s, const op_font *f,
                       uint16_t fg, uint16_t bg, int align)
{
    uint8_t gi[40]; uint32_t n = 0, tw = 0;
    char t[41];
    if (x >= 240u || w == 0u) return 0;
    s = ft_pretty(s, t);
    if (x + w > 240u) w = 240u - x;
    while (n < 40u && s[n]) {                          /* characters that fit in the box */
        int g = ft_glyph(f, s[n]);
        if (tw + f->adv[g] > w) break;
        gi[n] = (uint8_t)g; tw += f->adv[g]; n++;
    }
    uint32_t lpad = align == 1 ? (w - tw) / 2u : (align == 2 ? w - tw : 0u), rpad = w - tw - lpad;
    uint16_t pal[16];
    for (uint32_t a = 0; a < 16u; a++) pal[a] = ft_mix(fg, bg, a);
    uint16_t at[40], left[40]; uint8_t val[40];   /* packed: the next code of each character, the pixels its last code still has */
    if (f->packed) for (uint32_t k = 0; k < n; k++) { at[k] = (uint16_t)(2u * f->off[gi[k]]); left[k] = 0; }
    lcd_win(x, y, w, f->h);
    for (uint32_t r = 0; r < f->h; r++) {
        for (uint32_t i = 0; i < lpad; i++) lcd_px(bg);
        for (uint32_t k = 0; k < n; k++) {
            uint32_t a = f->adv[gi[k]];
            if (f->packed) {                           /* the rows come in order, so each character is unpacked as it is drawn */
                while (a) {
                    if (!left[k]) {
                        uint32_t v = ft_code(f, at[k]++), run = 1u, more;
                        val[k] = (uint8_t)v;
                        if (v == 0u || v == 15u) do { more = ft_code(f, at[k]++); run += more; } while (more == 15u);
                        left[k] = (uint16_t)run;
                    }
                    const uint32_t m = left[k] < a ? left[k] : a;
                    const uint16_t col = pal[val[k]];
                    for (uint32_t c = 0; c < m; c++) lcd_px(col);
                    left[k] = (uint16_t)(left[k] - m); a -= m;
                }
                continue;
            }
            const uint8_t *b = f->bits + f->off[gi[k]];
            uint32_t p = r * a;
            for (uint32_t c = 0; c < a; c++, p++) lcd_px(pal[(b[p >> 1] >> ((p & 1u) ? 0 : 4)) & 15u]);
        }
        for (uint32_t i = 0; i < rpad; i++) lcd_px(bg);
        if ((r & 7u) == 7u) fm1_wdt_feed();
    }
    lcd_end();
    return tw;
}


/* rounded box: corners of radius r (0..6) in the background colour bg, one pixel stream per corner row */
static void ui_rbox(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t r, uint16_t col, uint16_t bg)
{
    static const uint8_t IN[7][6] = {{0}, {1}, {1, 0}, {2, 1, 0}, {2, 1, 0, 0}, {3, 2, 1, 1, 0}, {3, 2, 1, 1, 0, 0}};
    if (r > 6u) r = 6u;
    if (2u * r > h) r = h / 2u;
    if (2u * r > w) r = w / 2u;
    for (uint32_t i = 0; i < r; i++) {
        uint32_t k = IN[r][i];
        for (int side = 0; side < 2; side++) {
            uint32_t yy = side ? y + h - 1u - i : y + i;
            if (k) { lcd_rect(x, yy, k, 1, bg); lcd_rect(x + w - k, yy, k, 1, bg); }
            lcd_rect(x + k, yy, w - 2u * k, 1, col);
        }
    }
    lcd_rect(x, y + r, w, h - 2u * r, col);
}

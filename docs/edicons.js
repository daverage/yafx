// SPDX-License-Identifier: GPL-3.0-only
/* YAFX: what the pedal's screen and the editor share for each effect: its icon and its colour, by block id (px_dsp.h PX_B_*).
 * tools/mkfont.py draws the pedal's icon font from these paths; the colours are firmware/ui_colors.h's (tests/test_look.mjs). */
export const ICONS = [   /* 24 x 24, stroked */
  "M5 4v16M19 4v16M5 12h4M15 12h4M12 9v6",                                  // GT gate
  "M3 12h3M18 12h3M9 5l3 4 3-4M9 19l3-4 3 4",                               // DYN dynamics
  "M8 20V4M4 8l4-4 4 4M16 4v16M12 16l4 4 4-4",                              // PIT pitch
  "M3 5h18v14H3zM9 5v8M15 5v8M9 19v-6M15 19v-6",                            // SYN synth
  "M12 3v6M12 15v6M3 12h6M15 12h6M6 6l3 3M18 18l-3-3M18 6l-3 3M6 18l3-3",   // SFX special
  "M5 20V10M5 6V4M12 20v-4M12 12V4M19 20V9M19 5V4M3 8h4M10 14h4M17 7h4",    // EQ
  "M2 12c3-9 6-9 10 0s7 9 10 0",                                            // MOD modulation
  "M2 12h2l2-6h4l3 12h4l2-6h3",                                             // DRV drive
  "M2 8h9c4 0 4-4 6 2l4 9",                                                 // FLT filter
  "M5 14l7-8 7 8M5 20l7-8 7 8",                                             // BST boost
];
export const COLORS = ["#6fa5d8", "#6fa5d8", "#a888d8", "#f07a35", "#dd86b6", "#74c48a", "#95a0e8", "#4dbdb2", "#9fc456", "#e2b94b"];
export const SHORT = ["Gate", "Dynamics", "Pitch", "Synth", "Special", "EQ", "Mod", "Drive", "Filter", "Boost"];
const LABELS = ["GT", "DYN", "PIT", "SYN", "SFX", "EQ", "MOD", "DRV", "FLT", "BST"];
// what a catalogue's names look like on the page: every block gets a title, its icon and its colour, every type and setting a title
export function dress(cat) {
  for (const B of cat.blocks) {
    const i = LABELS.indexOf(B.label);
    B.title = SHORT[i] || pretty(B.name); B.icon = ICONS[i] || "M4 4h16v16H4z"; B.color = COLORS[i] || B.color;
    for (const t of B.types) { t.title = pretty(t.name); for (const p of t.params) p.title = pretty(p.name); }
  }
  return cat;
}

/* names are stored in capitals; shown in sentence case (firmware/ui_text.h ft_pretty does the same on the pedal). Text with a
 * lower-case letter is left alone. */
const KEEP = new Set(["LFO", "EQ", "CE", "EP", "SQ", "HQ", "POG", "LA", "SR", "DSP", "MIDI", "USB", "PA", "IR", "SFX", "FX", "PC", "CC", "CPU", "YAFX"]);
const UNIT = { HZ: "Hz", KHZ: "kHz", DB: "dB", MS: "ms" };
export function pretty(s) {
  s = String(s ?? "");
  if (/[a-z]/.test(s)) return s;
  return s.replace(/[A-Z0-9#]+/g, (w, at) => {
    if (UNIT[w]) return UNIT[w];
    if (KEEP.has(w) || w.length < 2 || /^[A-Z].*[0-9#]/.test(w)) return w;
    const first = at === 0 || (at > 1 && !s.slice(0, at).includes(" ") && s[at - 1] === "-" && /[A-Z]/.test(s[at - 2])) || (at > 1 && s.slice(at - 2, at) === "  ");
    return first ? w[0] + w.slice(1).toLowerCase() : w.toLowerCase();
  });
}

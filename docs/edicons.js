// SPDX-License-Identifier: GPL-3.0-only
/* YAFX: what the pedal's screen and the editor share for each effect: its colour and its names, by block id (px_dsp.h PX_B_*).
 * The colours are firmware/ui_colors.h's (tests/test_look.mjs). */
export const COLORS = ["#38dfb0", "#5db2ff", "#c3f03a", "#ff7a1f", "#ff7cc6", "#cfdfff", "#ab9dff", "#ff6455", "#3fe3ff", "#ffd02e", "#ffa263", "#deb68c", "#7bd7ff", "#9ceba5"];
export const SHORT = ["Gate", "Dynamics", "Pitch", "Synth", "Special", "EQ", "Mod", "Drive", "Filter", "Boost", "Amp", "Cab", "Delay", "Reverb"];
const LABELS = ["GT", "DYN", "PIT", "SYN", "SFX", "EQ", "MOD", "DRV", "FLT", "BST", "AMP", "CAB", "DLY", "REV"];
// what a catalogue's names look like on the page: every block gets a title and its colour, every type and setting a title
export function dress(cat) {
  for (const B of cat.blocks) {
    const i = LABELS.indexOf(B.label);
    B.title = SHORT[i] || pretty(B.name); B.color = COLORS[i] || B.color;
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

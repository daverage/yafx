// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket web editor: will a type fit? What the pedal said it carries (PING), less the block in question, plus what that block would cost.
// PING's shares are an average over a second, so they lag an edit: the reading is kept from before it, and the blocks changed since count at the table's
// figure (docs/pxcost.js). An estimate, to mark a choice: it never stops one.
import { costFit, COST_MEASURED } from "./pxcost.js";

export const LOAD_LIMIT = 85;          // where the pedal sheds a block
// where the editor says "may not fit": the estimate can sit a few points either side of the real load, so it warns below the limit (232 chains measured on
// 2026-12-30: the pedal shed 8, and the estimate put the lowest at 74.6; at 74 none is missed and 11 of the 224 that were not shed are warned)
export const WARN_AT = 74;

// a reading to judge by: the PING, and the sound it was taken with. shed: the blocks the pedal had switched off for the load
export const reading = (ping, preset, shed = []) => ({ load: ping.load, prof: ping.prof || null, on: preset.on.map(Boolean), type: [...preset.type], order: [...(preset.order || [])], rtSplit: preset.rtSplit || 0, rtMerge: preset.rtMerge || 0, rtB: preset.rtB || 0, valveOn: !!preset.valveOn, shed: [...shed], c1: ping.c1 !== false, fast: !!ping.fast, out: ping.profOut });
// the table's figures are at 360 MHz: what they come to on a pedal that runs at 396 (CLOCK SPEED; x: a reading or a PING)
export const clockScale = (x) => (x && x.fast ? 360 / 396 : 1);

const tableCost = (blocks, b, type) => costFit(blocks[b].label, blocks[b].types[type]?.name);
// what block b took in the reading
export function shareIn(r, blocks, b) {
  if (!r.on[b] || r.shed.includes(b)) return 0;
  return r.prof ? r.prof[b] || 0 : tableCost(blocks, b, r.type[b]) * clockScale(r);
}
// what block b costs as it runs now: the share the pedal measured for it (its settings count), else the table's figure for the type
export function ownCost(r, blocks, preset, b) {
  const live = r && r.prof && r.on[b] && preset.on[b] && r.type[b] === preset.type[b] && !r.shed.includes(b) ? r.prof[b] : 0;
  return live > 0 ? live : tableCost(blocks, b, preset.type[b]) * clockScale(r);
}
// What the second core takes off the sum of the blocks' figures. Each figure is the block alone; behind an octave or a synth whose bank the two cores share
// (px_engine_tail_wants, engine/px_tail.h) the chain's end runs on the second core and the bank evens the two out: the load is half of all
// that is not a bank, the firmware's own work included, and most (BANK_SHARE) of the banks' figures. MONO SYNTH, SMART HARMONY and FEEDBACK (TRACKERS) hand the end over
// too, but do nearly all their work on the first core: alone they count as blocks at the chain's front. Fitted to 60 chains measured on a BlackBox and checked on others (2026-12-30: 12 with an amp off by 1 point on
// average, 12 at most; 8 and 39 before).
// With parallel paths the end of each path, the merge and what follows it go over together. NAM's own figure already has both cores in it: beside such a bank
// they even out a little better (POLY OCTAVE + NAM). Not on one core.
// Without such a bank a chain that is heavy enough is shared too (tail_heavy): the end runs on the second core while the first does the rest, so the load is the
// larger of the two (the first with the firmware's own work, idle), and the smaller comes off. The pedal decides by a fixed table, HEAVY (px_tail.h TAIL_COST, thousands of cycles a block), not by what it measures.
const BANKS = { SYN: ["ARCADE", "ENSEMBLE", "CHOIR", "HAMMOND", "MONO SYNTH"], PIT: ["POLY OCTAVE", "POG OCTAVE HQ", "LOWEST OCTAVE HQ", "SMART HARMONY", "DETUNE"], SFX: ["FEEDBACK"], DRV: ["POLY OCT FUZZ"] };
const TRACKERS = ["MONO SYNTH", "SMART HARMONY", "FEEDBACK"], BANK_SHARE = 0.87, DETUNE_SHARE = 1.3;   // (DETUNE is no bank: two voices, and it costs more beside a chain's end)
const TAIL = ["AMP", "CAB", "DLY", "REV", "MOD", "EQ"], NAM_BANK = 8;
// the blocks of the chain's end, last first over the order: atEnd(i, b) says whether block b at place i is one (engine/px_tail.h tail_heavy). A block that is not of the
// kind ends its own path; after the merge it ends both, and nothing before the split goes over
function ends(blocks, preset) {
  const rt = !!preset.rtSplit, open = [true, true];
  return (i, b) => {
    const tail = TAIL.includes(blocks[b].label), post = !rt || i >= preset.rtMerge, path = !post && ((preset.rtB || 0) >> b) & 1 ? 1 : 0;
    if (rt && i < preset.rtSplit || post && !tail) open[0] = open[1] = false;
    else if (!tail) open[path] = false;
    return open[path];
  };
}
export const HEAVY = {
  GT: { "NOISE GATE": 1, "TIGHT GATE": 5, "NOISE SUPPRESSOR": 8 },
  DYN: { "SQUASH": 3, "STUDIO": 3, "OPTO LA-2": 3, "SLOW SWELL": 4 },
  PIT: { "OCTAVER": 15, "WHAMMY": 44, "PITCH SHIFT": 112, "BASS SIM": 61, "HARMONIZER": 113 },
  SFX: { "RING MOD": 7, "BITCRUSHER": 1, "SLICER": 3, "LO-FI RADIO": 8, "ACOUSTIC SIM": 84 },
  EQ: { "5 BAND": 1, "GRAPHIC 5": 1, "PARAMETRIC": 1 },
  MOD: { "CE CHORUS": 11, "DIMENSION": 16, "FLANGER": 10, "PHASE 90": 20, "SMALL STONE": 6, "UNI-VIBE": 12, "OPTO TREMOLO": 3, "BIAS TREMOLO": 6, "HARMONIC TREM": 5, "ROTARY": 20, "VIBRATO": 9 },
  DRV: { "FUZZ FACE": 72, "ACOUSTIC DRIVE": 31, "TS9": 48, "KLON": 50, "M77 OD": 50, "SWEDE HM-2": 60, "RODENT": 56, "MUFF": 66, "BRIT CRUNCH": 81, "MONARCH": 92 },
  FLT: { "FIXED WAH": 4, "ENVELOPE WAH": 4, "AUTO WAH": 5, "TALK BOX": 23, "FOOT WAH": 5 },
  BST: { "EP BOOST": 24, "MAXIMIZER": 26, "ENHANCE": 7, "ACOUSTIC PRE": 18, "SIGNATURE": 21, "RANGE MASTER": 57, "BMBOOST": 8 },
  AMP: { "TWIN": 82, "AC15 TB": 127, "JCM900 A": 130, "JCM900 B": 130, "JCM2000": 147, "MARK IV": 146, "SHIRLEY": 126, "PRO MOD": 150, "5150": 145, "NAM": 145, "FROZEN": 145 },
  CAB: { "1x12 US OPEN": 31, "2x12 BLUE": 31, "4x12 GREEN": 28, "4x12 T75": 28, "4x12 V30": 30, "1x12 CREAM": 28, "DI (NO CAB)": 3, "USER IR": 47 },
  DLY: { "DIGITAL": 17, "ANALOG BBD": 21, "MEMORY MAN": 21, "TAPE EP-3": 22, "SPACE ECHO": 27, "REVERSE": 19, "LO-FI": 23, "DUAL TAP": 23 },
  REV: { "ROOM": 51, "HALL": 51, "CATHEDRAL": 51, "PLATE": 41, "SPRING": 55, "SHIMMER": 64, "GATED": 57, "AMBIENT": 49 },
};
export const HEAVY_BASE = 10, HEAVY_VALVE = 30, HEAVY_FROM = 280, HEAVY_WORTH = 40;
function heavy(blocks, preset, on) {
  const order = preset.order || [], atEnd = ends(blocks, preset);
  let all = HEAVY_BASE + (preset.valveOn ? HEAVY_VALVE : 0), tail = 0;
  for (let i = order.length - 1; i >= 0; i--) {
    const b = order[i], label = blocks[b]?.label;
    if (label !== "GT" && !on.includes(b)) continue;       // (the gate always runs)
    const end = atEnd(i, b);
    const c = HEAVY[label]?.[blocks[b].types[preset.type[b]]?.name] || 0;
    all += c; if (end) tail += c;
  }
  return all >= HEAVY_FROM && tail >= HEAVY_WORTH;
}
export function relief(blocks, preset, share = (b) => tableCost(blocks, b, preset.type[b])) {
  const name = (b) => blocks[b].types[preset.type[b]]?.name, on = preset.on.flatMap((v, b) => (v && blocks[b] ? [b] : []));
  const bank = (b) => !!BANKS[blocks[b].label]?.includes(name(b)), amp = blocks.findIndex((B) => B.label === "AMP");
  if (amp < 0) return 0;
  if (name(amp) === "NAM") return on.includes(amp) && on.some(bank) ? NAM_BANK : 0;
  const banks = on.some(bank);
  if (!on.some((b) => ["AMP", "CAB", "DLY", "REV"].includes(blocks[b].label))) return 0;
  if (!banks && !heavy(blocks, preset, on)) return 0;
  const order = preset.order || [], atEnd = ends(blocks, preset);
  const split = on.some((b) => bank(b) && !TRACKERS.includes(name(b))), idle = COST_MEASURED.idle;
  let tail = 0, head = 0, shared = 0, sum = 0;
  for (let i = order.length - 1; i >= 0; i--) {
    const b = order[i];
    if (!on.includes(b)) continue;
    const end = atEnd(i, b);
    const c = share(b); sum += c;
    if (end) tail += c; else if (split && bank(b)) shared += c * (name(b) === "DETUNE" ? DETUNE_SHARE : BANK_SHARE); else head += c;
  }
  if (!tail) return 0;
  const load = Math.max(idle + head, tail, split ? (idle + head + tail) / 2 + shared : 0);
  return Math.max(0, Math.min(tail, idle + sum - load));   // (never more than the end itself, the part that goes over)
}
// the load of everything but block b, for the sound as it is now
export function othersLoad(r, blocks, preset, b) {
  let sum = r.load - shareIn(r, blocks, b);
  preset.on.forEach((on, x) => {
    if (x === b || (!!on === r.on[x] && preset.type[x] === r.type[x] && !r.shed.includes(x))) return;
    sum += (on ? tableCost(blocks, x, preset.type[x]) * clockScale(r) : 0) - shareIn(r, blocks, x);
  });
  return Math.max(0, sum);
}
// the load with block b on as `type`, taking `cost`: the figures added up, less what the second core takes off (relief) in that sound; what it takes off now is in the reading
export function loadWith(r, blocks, preset, b, type, cost) {
  const others = othersLoad(r, blocks, preset, b);
  if (!r.c1) return others + cost;
  const then = { ...preset, on: preset.on.map((v, x) => (x === b ? 1 : v)), type: preset.type.map((v, x) => (x === b ? type : v)) };
  const now = { ...r, on: r.on.map((v, x) => v && !r.shed.includes(x)) };
  return Math.max(0, others + cost + (relief(blocks, now) - relief(blocks, then)) * clockScale(r));
}
// the load once `gone` (blocks, the amp among them) and the Valve, when it goes in too, are one frozen amp of that many stages: everything that stays, as it
// costs now, and the amp. Added up, not taken off the reading: a NAM's load is already evened out over both cores. The table's idle has the
// Leveller on; what the pedal's output stage really takes is in the reading (0.7 % with it off). On the pedal (2026-12-30, 21 chains with a cab, Leveller off): 0.3 points high
const FROZEN_COST = { 3: 24, 4: 27.8 }, LIVE_VALVE = 5, OUT_IN_IDLE = 2.6;
export function frozenLoad(r, blocks, preset, gone, valveGoes, stages) {
  const k = clockScale(r), amp = blocks.findIndex((B) => B.label === "AMP"), like = blocks[amp].types.findIndex((t) => t.name === (stages === 3 ? "JCM900 A" : "5150"));
  const then = { ...preset, valveOn: preset.valveOn && !valveGoes, on: preset.on.map((v, b) => (b === amp ? 1 : gone.includes(b) ? 0 : v)), type: preset.type.map((t, b) => (b === amp ? like : t)) };
  const rest = then.on.reduce((a, v, b) => a + (v && b !== amp && blocks[b] ? ownCost(r, blocks, preset, b) : 0), 0);
  return rest + (r.out == null ? 0 : r.out - k * OUT_IN_IDLE) + k * (COST_MEASURED.idle + FROZEN_COST[stages] + (then.valveOn ? LIVE_VALVE : 0) - (r.c1 ? relief(blocks, then) : 0));
}
export const pct = (v) => (v > 0 && v < 1 ? "under 1%" : `${Math.round(v)}%`);

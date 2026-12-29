// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket web editor: will a type fit? What the pedal said it carries (PING), less the block in question, plus what that block would cost.
// PING's shares are an average over a second, so they lag an edit: the reading is kept from before it, and the blocks changed since count at the table's
// figure (docs/pxcost.js). An estimate, to mark a choice: it never stops one.
import { costPct, costFit } from "./pxcost.js";

export const LOAD_LIMIT = 85;          // where the pedal sheds a block
// where the editor says "may not fit": the estimate can sit up to 6 points over the real load, so it warns below the limit (WP B1: of 130 measured chains the pedal
// shed 14, and the estimate put the lowest at 79; at 75 none is missed and 6 of the 116 that were not shed are warned)
export const WARN_AT = 75;

// a reading to judge by: the PING, and the sound it was taken with. shed: the blocks the pedal had switched off for the load
export const reading = (ping, preset, shed = []) => ({ load: ping.load, prof: ping.prof || null, on: preset.on.map(Boolean), type: [...preset.type], order: [...(preset.order || [])], rtSplit: preset.rtSplit || 0, rtMerge: preset.rtMerge || 0, shed: [...shed], c1: ping.c1 !== false, fast: !!ping.fast });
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
// (px_engine_tail_wants, engine/px_tail.h) the chain's end runs on the second core and the bank evens the two out: about half of all that is not the bank.
// With parallel paths only what comes after the merge counts as the end. NAM's own figure already has both cores in it: beside such a bank
// they even out a little better (POLY OCTAVE + NAM), beside parallel paths they share it a dearer way (px_engine_lp_wants). Not on one core.
const BANKS = { SYN: ["ARCADE", "ENSEMBLE", "CHOIR", "HAMMOND", "MONO SYNTH"], PIT: ["POLY OCTAVE", "POG OCTAVE HQ", "LOWEST OCTAVE HQ", "SMART HARMONY", "DETUNE"], SFX: ["FEEDBACK"], DRV: ["POLY OCT FUZZ"] };
const TAIL = ["AMP", "CAB", "DLY", "REV", "MOD", "EQ"], NAM_BANK = 8, NAM_PARALLEL = 10;
export function relief(blocks, preset, share = (b) => tableCost(blocks, b, preset.type[b])) {
  const name = (b) => blocks[b].types[preset.type[b]]?.name, on = preset.on.flatMap((v, b) => (v && blocks[b] ? [b] : []));
  const bank = (b) => !!BANKS[blocks[b].label]?.includes(name(b)), amp = blocks.findIndex((B) => B.label === "AMP");
  if (amp < 0) return 0;
  if (name(amp) === "NAM") return !on.includes(amp) ? 0 : preset.rtSplit ? -NAM_PARALLEL : on.some(bank) ? NAM_BANK : 0;
  if (!on.some(bank)) return 0;
  if (!on.some((b) => ["AMP", "CAB", "DLY", "REV"].includes(blocks[b].label))) return 0;
  const order = preset.order || [], merge = preset.rtSplit ? preset.rtMerge : 0;
  let tail = 0, head = 0, end = true;
  for (let i = order.length - 1; i >= 0; i--) {
    const b = order[i];
    if (!on.includes(b)) continue;
    end &&= i >= merge && TAIL.includes(blocks[b].label);
    if (end) tail += share(b); else if (!bank(b)) head += share(b);
  }
  return Math.min(tail, (tail + head) / 2);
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
export const pct = (v) => (v > 0 && v < 1 ? "under 1%" : `${Math.round(v)}%`);

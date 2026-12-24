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
export const reading = (ping, preset, shed = []) => ({ load: ping.load, prof: ping.prof || null, on: preset.on.map(Boolean), type: [...preset.type], shed: [...shed] });

const tableCost = (blocks, b, type) => costFit(blocks[b].label, blocks[b].types[type]?.name);
// what block b took in the reading
export function shareIn(r, blocks, b) {
  if (!r.on[b] || r.shed.includes(b)) return 0;
  return r.prof ? r.prof[b] || 0 : tableCost(blocks, b, r.type[b]);
}
// what block b costs as it runs now: the share the pedal measured for it (its settings count), else the table's figure for the type
export function ownCost(r, blocks, preset, b) {
  const live = r && r.prof && r.on[b] && preset.on[b] && r.type[b] === preset.type[b] && !r.shed.includes(b) ? r.prof[b] : 0;
  return live > 0 ? live : tableCost(blocks, b, preset.type[b]);
}
// the load of everything but block b, for the sound as it is now
export function othersLoad(r, blocks, preset, b) {
  let sum = r.load - shareIn(r, blocks, b);
  preset.on.forEach((on, x) => {
    if (x === b || (!!on === r.on[x] && preset.type[x] === r.type[x] && !r.shed.includes(x))) return;
    sum += (on ? tableCost(blocks, x, preset.type[x]) : 0) - shareIn(r, blocks, x);
  });
  return Math.max(0, sum);
}
export const pct = (v) => (v > 0 && v < 1 ? "under 1%" : `${Math.round(v)}%`);

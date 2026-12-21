// SPDX-License-Identifier: GPL-3.0-only
// Parallel routing (protocol 22) as the editor reasons about it, without the page: the pedal's rules (px_routing_ok), the branch of a block, the cost of each part.
import { costPct } from "./pxcost.js";

export const UNITY = 80;
// the gain of a branch level as the engine takes it (px_rt_gain) and its text
export const gainOf = (v) => (v <= UNITY ? v / UNITY : 1 + (v - UNITY) / 20);
export const levelText = (v) => (v <= 0 ? "Off" : `${(20 * Math.log10(gainOf(v))).toFixed(1).replace("-0.0", "0.0")} dB`);

// where a block sits: "pre" (before the split), "A", "B", "post" (after the merge) or null (no routing)
export function branchOf(p, b) {
  if (!p.rtSplit) return null;
  const pos = p.order.indexOf(b);
  if (pos < p.rtSplit) return "pre";
  if (pos >= p.rtMerge) return "post";
  return (p.rtB >> b) & 1 ? "B" : "A";
}
// the preset as the pedal's rules want it, or why not
export function routingProblem(p) {
  if (!p.rtSplit) return "";
  if (p.rtSplit >= p.rtMerge || p.rtMerge > p.order.length) return "The split must come before the merge.";
  if (!p.order.slice(0, p.rtSplit).includes(0)) return "The gate must come before the split.";
  return "";
}
// routing on: split right after the gate, merge at the end, nothing on branch B yet, both levels at 0 dB. null when the gate is last
export function routingOn(p) {
  const split = p.order.indexOf(0) + 1;
  return split >= p.order.length ? null : { rtSplit: split, rtMerge: p.order.length, rtGa: UNITY, rtGb: UNITY, rtB: 0 };
}
export const routingOff = () => ({ rtSplit: 0, rtMerge: 0, rtGa: UNITY, rtGb: UNITY, rtB: 0 });
// what each part of the chain asks of the DSP, in percent (the table's figures: docs/pxcost.js)
export function routeCost(p, blocks) {
  const out = { pre: 0, A: 0, B: 0, post: 0 };
  for (const b of p.order) {
    if (!p.on[b]) continue;
    const where = branchOf(p, b) || "pre";
    out[where] += costPct(blocks[b].label, blocks[b].types[p.type[b]]?.name);
  }
  return out;
}


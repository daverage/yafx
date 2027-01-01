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
// the chain as four lists: before the split, branch A, branch B, after the merge (each in signal order)
export function lanes(p) {
  const L = { pre: [], A: [], B: [], post: [] };
  for (const b of p.order) L[branchOf(p, b) || "pre"].push(b);
  return L;
}
// the four lists back into the preset's fields (order, split, merge, branch mask)
// (the mask keeps the branch of the effects outside the paths, so that they come back to the same path when a marker is dragged over them)
export function fromLanes(L, mask = 0) {
  const mid = L.A.length + L.B.length;
  const rtB = L.B.reduce((m, b) => m | 1 << b, L.A.reduce((m, b) => m & ~(1 << b), mask));
  return { order: [...L.pre, ...L.A, ...L.B, ...L.post], rtSplit: L.pre.length, rtMerge: L.pre.length + mid, rtB };
}
// block b dropped into zone ("pre", "A", "B", "post") at index idx: the new lists, or null when the pedal's rules forbid it
// (the gate stays before the split; the two branches keep at least one effect between them)
export function dropInto(L, b, zone, idx) {
  const N = { pre: L.pre.filter((x) => x !== b), A: L.A.filter((x) => x !== b), B: L.B.filter((x) => x !== b), post: L.post.filter((x) => x !== b) };
  N[zone].splice(Math.max(0, Math.min(idx, N[zone].length)), 0, b);
  if (!N.pre.includes(0) || N.A.length + N.B.length === 0) return null;
  return N;
}
// the SPLIT marker dragged so that k effects stand before it: effects it passes go into path A (to its left) or leave it (to its right), a column at a time
export function moveSplit(L, k, mask = 0) {
  const N = { pre: [...L.pre], A: [...L.A], B: [...L.B], post: [...L.post] };
  k = Math.max(k, N.pre.indexOf(0) + 1);
  if (k < N.pre.length) { const m = N.pre.splice(k); N.A = [...m.filter((b) => !(mask >> b & 1)), ...N.A]; N.B = [...m.filter((b) => mask >> b & 1), ...N.B]; }
  while (k > N.pre.length && N.A.length + N.B.length > 1) {
    const a = N.A.shift(), b = N.B.shift();
    if (a !== undefined) N.pre.push(a);
    if (b !== undefined) N.pre.push(b);
    if (N.A.length + N.B.length === 0) { N.pre.splice(N.pre.length - (a !== undefined && b !== undefined ? 2 : 1)); if (a !== undefined) N.A.push(a); if (b !== undefined) N.B.push(b); break; }
  }
  return N;
}
// the MERGE marker dragged so that k effects stand after it (the same, from the other end)
export function moveMerge(L, k, mask = 0) {
  const N = { pre: [...L.pre], A: [...L.A], B: [...L.B], post: [...L.post] };
  k = Math.max(0, k);
  if (k < N.post.length) { const m = N.post.splice(0, N.post.length - k); N.A = [...N.A, ...m.filter((b) => !(mask >> b & 1))]; N.B = [...N.B, ...m.filter((b) => mask >> b & 1)]; }
  while (k > N.post.length && N.A.length + N.B.length > 1) {
    const a = N.A.pop(), b = N.B.pop(), got = [a, b].filter((x) => x !== undefined);
    if (N.A.length + N.B.length === 0) { if (a !== undefined) N.A.push(a); if (b !== undefined) N.B.push(b); break; }
    N.post.unshift(...got);
  }
  return N;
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


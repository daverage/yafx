// SPDX-License-Identifier: GPL-3.0-only
// YAFX: the numbers of a frozen chain (AMP type FROZEN). A patch, and each of its scenes, names them by an id, the amp's fifth setting; the numbers are kept in the pedal
// (firmware/px_frozen.h), 184 bytes each: 36 floats the engine plays (engine/px_rig.h rc_frz) and the blocks they were made from, for Unfreeze.
// In a preset file the numbers travel with the patch, and its ids count them: 0, 1, 2.
import { otherSounds } from "./pxscene.js";
export const FROZEN = "FROZEN", ID_AT = 4, NO_ID = 100, NUMBERS = 36, ENTRY = 184;
const MADE = NUMBERS * 4;                              // from here: 1, the number of blocks, Valve on, drive, level, then block, type and settings of each

// numbers: [stages, the fitter's 35]; was: { blocks: [{ b, type, p }], valve: null or [drive, level] }
export function packEntry(numbers, was) {
  if (numbers.length !== NUMBERS || ![3, 4].includes(numbers[0]) || !numbers.every(Number.isFinite)) throw new Error("not a frozen amp");
  if (was.blocks.length > 4) throw new Error("too many blocks to freeze");
  const out = new Uint8Array(ENTRY), v = new DataView(out.buffer);
  numbers.forEach((x, i) => v.setFloat32(4 * i, x, true));
  out.set([1, was.blocks.length, was.valve ? 1 : 0, ...(was.valve || [0, 0]), ...was.blocks.flatMap((x) => [x.b, x.type, ...x.p])], MADE);
  return out;
}
// what an entry was made from, or null (nothing this editor reads)
export function madeFrom(entry) {
  const [v, n, valve, drive, level, ...rest] = entry.slice(MADE);
  if (v !== 1 || n < 1 || n > 4) return null;
  return { valve: valve ? [drive, level] : null, blocks: Array.from({ length: n }, (_, i) => { const [b, type, ...p] = rest.slice(7 * i, 7 * i + 7); return { b, type, p }; }) };
}

// where a preset names frozen amps: [{ id, set(id) }], its own sound and its other scenes'
const ampOf = (cat) => { const b = cat.blocks.findIndex((x) => x.label === "AMP"); return { b, t: b < 0 ? -1 : cat.blocks[b].types.findIndex((x) => x?.name === FROZEN) }; };
function places(q, cat) {
  const { b, t } = ampOf(cat), nb = q.p.length, np = q.p[0].length, d = q.sceneData, out = [];
  if (t < 0) return out;
  if (q.type[b] === t) out.push({ id: q.p[b][ID_AT], set(id) { q.p[b][ID_AT] = id; } });
  if (d?.[0]) for (const o of otherSounds(d, nb, np)) {
    const at = o.at + 2 + b * np + ID_AT, own = d[o.types + b] ?? 127;
    if ((own === 127 ? q.type[b] : own) === t) out.push({ id: d[at], set(id) { d[at] = id; } });
  }
  return out;
}
const copy = (q) => ({ ...q, p: q.p.map((r) => [...r]), ...(q.sceneData && { sceneData: [...q.sceneData] }) });
const text = (bytes) => btoa(String.fromCharCode(...bytes));
export const entryOf = (s) => { let b; try { b = Uint8Array.from(atob(s), (c) => c.charCodeAt(0)); } catch (_) { return null; } return b.length === ENTRY ? b : null; };

// a preset of the pedal's as a file has it -> { preset, frozen } (frozen: the numbers its ids now count, as text; none: undefined)
export async function withFrozen(ed, q, cat) {
  if (!ed.hasFrozen || !places(q, cat).length) return { preset: q };
  const preset = copy(q), frozen = [];
  for (const x of places(preset, cat)) {
    const e = x.id < NO_ID ? await ed.frozenGet(x.id) : null, s = e && text(e);
    if (s && !frozen.includes(s)) frozen.push(s);
    x.set(s ? frozen.indexOf(s) : NO_ID);
  }
  return { preset, ...(frozen.length && { frozen }) };
}
// and back: a preset from a file as this pedal has it, its numbers written to the pedal. Right before the preset itself: until one names them they are the first to go
export async function placeFrozen(ed, q, frozen = [], cat) {
  if (!ed.hasFrozen || !places(q, cat).length) return q;
  const preset = copy(q);
  for (const x of places(preset, cat)) { const e = frozen[x.id] && entryOf(frozen[x.id]); x.set(e ? await ed.frozenPut(e) : NO_ID); }
  return preset;
}
export const frozenOk = (f) => f === undefined || (Array.isArray(f) && f.length <= 4 && f.every((s) => typeof s === "string" && entryOf(s)));

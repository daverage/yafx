// SPDX-License-Identifier: GPL-3.0-only
// YAFX: the eight NAM models that were built in up to 0.27.0. They are files now (docs/nam: the same weights, to the bit; who made the captures they were
// trained on is in each file). `model` is the place in MODEL it had, `slot` the slot that has that place since (engine/px_rig.h px_nam_at): a capture put
// there plays in every preset that used the built-in one, at the level it had.
import { parseNam, packModel } from "./pxnam.js";
import { otherSounds } from "./pxscene.js";

export const OLD_MODELS = [
  { name: "SUPER 59", model: 2, slot: 11, file: "super-59.nam", level: 16.54 },
  { name: "SHIRL CL", model: 3, slot: 12, file: "shirl-cl.nam", level: -1.64 },
  { name: "SHIRLEY", model: 5, slot: 13, file: "shirley.nam", level: -7.97 },
  { name: "JCM2000", model: 6, slot: 14, file: "jcm2000.nam", level: -6.51 },
  { name: "JVM OD2", model: 8, slot: 15, file: "jvm-od2.nam", level: 0.15 },
  { name: "PRO MOD", model: 9, slot: 16, file: "pro-mod.nam", level: -3.39 },
  { name: "5150", model: 10, slot: 17, file: "5150.nam", level: 5.11 },
  { name: "6505 RED", model: 11, slot: 18, file: "6505-red.nam", level: 2.29 },
];
export const oldAt = (slot) => OLD_MODELS.find((m) => m.slot === slot);
const texts = new Map();
export async function oldText(m, get = async (f) => { const r = await fetch(`nam/${f}`); if (!r.ok) throw new Error(`${m.name} could not be loaded: check the internet connection`); return r.text(); }) {
  if (!texts.has(m.file)) texts.set(m.file, await get(m.file));
  return texts.get(m.file);
}
export const packOld = (m, text, name = m.name) => packModel(name, parseNam(text).weights, m.level, 0);

// ---- which of them sounds play ----
// where a sound's AMP block points: { b: the block, t: the type NAM } of a catalogue
export const namAt = (cat) => { const b = cat.blocks.findIndex((x) => x.label === "AMP"); return { b, t: b < 0 ? -1 : cat.blocks[b].types.findIndex((x) => x.name === "NAM") }; };
export const placeOf = (sound, { b, t }, n) => (t >= 0 && sound.type[b] === t ? Math.floor(sound.p[b][0] * n / 101) : -1);

// ---- the .nam files of the captures on the pedals, kept in this browser: { key, name, file, text } (undefined when it has no storage: the captures still load) ----
const idb = (req) => new Promise((res, rej) => { req.onsuccess = () => res(req.result); req.onerror = () => rej(req.error); });
let db;
export async function captureStore(mode, fn) {
  try {
    if (!db) { const req = indexedDB.open("yafx-captures", 1); req.onupgradeneeded = () => req.result.createObjectStore("files", { keyPath: "key" }); db = await idb(req); }
    return await idb(fn(db.transaction("files", mode).objectStore("files")));
  } catch (_) { return undefined; }
}
export const captureKey = (identity, slot) => `${identity.replace(/_.*$/, "")}:${slot}`;
const PATH = "nam/";                    // (a file the player picks has no "/" in its name)
export const oldOfFile = (file) => OLD_MODELS.find((m) => PATH + m.file === file);
// one of them into its slot (or another), and its file with the others
export async function putOld(ed, m, progress, get, slot = m.slot, name = m.name) {
  const text = await oldText(m, get);
  await ed.namPut(slot, packOld(m, text, name), progress);
  await captureStore("readwrite", (o) => o.put({ key: captureKey(ed.info.identity, slot), name, file: PATH + m.file, text }));
}

// ---- a model whose own slot the pedal keeps for something else goes into another one, and the presets follow ----
// an empty slot for it: not one that has the place of a model in `need`
export const otherSlot = (slots, need = []) => slots.find((s) => !s.used && !s.locked && !need.some((m) => m.slot === s.slot));
// the setting of MODEL that plays a slot: the middle of its span, as the pedal's knob
export function knobOf(models, slot) { const n = models.length, at = (m) => Math.ceil(m * 101 / n), m = models.indexOf(slot); return (at(m) + at(m + 1) - 1) >> 1; }
// a preset that plays slot `from` in any scene, made to play slot `to`; null: none of its scenes does
export function followSlot(q, at, models, from, to) {
  const out = { ...q, p: q.p.map((r) => [...r]), ...(q.sceneData && { sceneData: [...q.sceneData] }) }, { b, t } = at, knob = knobOf(models, to), nb = q.p.length, np = q.p[0].length, d = out.sceneData;
  const plays = (type, v) => type === t && models[Math.floor(v * models.length / 101)] === from;
  let n = 0;
  if (t < 0) return null;
  if (plays(q.type[b], q.p[b][0])) { out.p[b][0] = knob; n++; }
  if (d?.[0]) for (const o of otherSounds(d, nb, np)) {
    const k = o.at + 2 + b * np, own = d[o.types + b] ?? 127;
    if (plays(own === 127 ? q.type[b] : own, d[k])) { d[k] = knob; n++; }
  }
  return n ? out : null;
}

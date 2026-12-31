// SPDX-License-Identifier: GPL-3.0-only
// YAFX: the eight NAM models that were built in up to 0.27.0. They are files now (docs/nam: the same weights, to the bit; who made the captures they were
// trained on is in each file). `model` is the place in MODEL it had, `slot` the slot that has that place since (engine/px_rig.h px_nam_at): a capture put
// there plays in every preset that used the built-in one, at the level it had.
import { parseNam, packModel } from "./pxnam.js";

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
// one of them into its slot, and its file with the others
export async function putOld(ed, m, progress, get) {
  const text = await oldText(m, get);
  await ed.namPut(m.slot, packOld(m, text), progress);
  await captureStore("readwrite", (o) => o.put({ key: captureKey(ed.info.identity, m.slot), name: m.name, file: PATH + m.file, text }));
}

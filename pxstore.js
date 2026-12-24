// SPDX-License-Identifier: GPL-3.0-only
// F1b: around a firmware update the web app keeps the pedal's presets. Before the update it reads every saved slot and offers the player a backup file; after it,
// the slots whose controls changed meaning (convertStore, docs/pxedit.js) are written back and read again. The pedal itself converts nothing.
import { Editor, convertStore, storeStatus, cmpVer, CONVERTED_IN, filePresets, presetToJSON } from "./pxedit.js";

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

// does an update from a pedal at `from` to the firmware `target` need the presets turned? "convert" | "none" | "unsupported"
export function storePlan(from, target) {
  const s = storeStatus(from);
  if (s === "unsupported") return "unsupported";
  return s === "supported" && cmpVer(target, CONVERTED_IN) >= 0 ? "convert" : "none";
}

// connects the editor protocol, or null when the pedal does not speak it (the official firmware, the update loader)
export async function openEditor(access, tries = 1, wait = 1000) {
  for (let i = 0; i < tries; i++) {
    const ed = new Editor(access);
    let info = null;
    try { info = await ed.connect(); } catch (_) { }
    if (info) return ed;
    ed.close();
    if (i + 1 < tries) await sleep(wait);
  }
  return null;
}

// every saved slot as the pedal holds it. -> { version, identity, slots: [{ slot, saved, name, preset }], cat }
export async function readStore(ed, progress = () => {}) {
  const cat = await ed.catalog();
  const list = await ed.list(), slots = [];
  for (const e of list) {
    if (!e.saved) { slots.push({ slot: e.slot, saved: false, name: e.name, preset: null }); continue; }
    const g = await ed.slotGet(e.slot);
    slots.push({ slot: e.slot, saved: true, name: e.name, preset: g.preset });
    progress(slots.length / list.length);
  }
  // the pedal says "v0.18.1"; the conversion rules compare plain "X.Y.Z" (the identity, "BlackBox_0.18.1", is the fallback)
  const version = String(ed.info.version).replace(/^v/i, ""), fromId = /_(\d+\.\d+\.\d+)$/.exec(String(ed.info.identity));
  return { version: /^\d+\.\d+\.\d+$/.test(version) || !fromId ? version : fromId[1], identity: ed.info.identity, slots, cat };
}

// the backup file's text: the player's presets as the pedal held them, importable by the editor. For a store that will be converted the file says so (v 100), so that
// importing it later converts the old controls the same way
export function backupText(store, date = new Date()) {
  const old = storeStatus(store.version) === "supported";
  const presets = store.slots.filter((s) => s.saved).map((s) => ({ ...presetToJSON(s.preset, store.cat, s.slot), ...(old ? { v: 100 } : {}) }));
  return JSON.stringify({ ...filePresets(presets), firmware: store.version, saved: date.toISOString() }, null, 2);
}

const same = (a, b) => a.name === b.name && JSON.stringify(a.type) === JSON.stringify(b.type) && JSON.stringify(a.on) === JSON.stringify(b.on) &&
  JSON.stringify(a.p) === JSON.stringify(b.p) && JSON.stringify(a.order) === JSON.stringify(b.order) &&
  JSON.stringify((a.sceneData || []).slice(0, 143)) === JSON.stringify((b.sceneData || []).slice(0, 143));

// writes the converted slots to the (updated) pedal and reads each one back. store is what readStore returned before the update.
// -> { converted, written, failed: [slot numbers], changes: [text] }
export async function restoreStore(ed, store, progress = () => {}) {
  const cv = convertStore(store.slots, store.cat, store.version);
  const todo = cv.slots.filter((s) => s.changes.length);
  const out = { converted: todo.length, written: 0, failed: [], changes: [] };
  let n = 0;
  for (const s of todo) {
    let ok = false;
    try {
      ok = (await ed.slotPut(s.slot, s.preset, true)) === 0 && same((await ed.slotGet(s.slot)).preset, s.preset);
    } catch (_) { }
    if (ok) { out.written++; out.changes.push(`slot ${s.slot + 1} "${s.name}": ${s.changes.join("; ")}`); } else out.failed.push(s.slot + 1);
    progress(++n / todo.length);
  }
  return out;
}

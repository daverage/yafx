// SPDX-License-Identifier: GPL-3.0-only
// F1b: a firmware update keeps the player's pedal. Before it the web app reads every saved slot with its footswitches, and the pedal's own settings, into a
// backup file; after it, that file is turned into what the new firmware reads (presetFromJSON: retired effects, controls with a new meaning, new blocks) and
// whatever the pedal does not hold already is written back and read again. The pedal itself converts nothing.
import { sceneSizes, hasFourth, threeScenes } from "./pxscene.js";
import { Editor, storeStatus, layoutOf, releaseOf, filePresets, presetToJSON, presetFromJSON, levellerOn, sceneSounds, FX } from "./pxedit.js";
import { withFrozen, placeFrozen } from "./pxfrozen.js";
import { OLD_MODELS, namAt, placeOf, putOld, otherSlot, followSlot } from "./pxnamold.js";
import { applySlotChanges } from "./edslotwrite.js";
import { cmpVersion } from "./pxota.js";

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const eq = (a, b) => JSON.stringify(a) === JSON.stringify(b);

// what an update from a pedal at `from` to the firmware `target` does with the backup: "convert" (written back as the new layout), "keep" (written back where the
// new firmware does not hold it), "none" (a target with an older layout than the store, or below 0.19.0: its own store is left alone) or "unsupported" (only the file)
export function storePlan(from, target) {
  if (storeStatus(from) === "unsupported") return "unsupported";
  const a = layoutOf(from), b = layoutOf(target);
  return b < 101 || b < a ? "none" : a < b ? "convert" : "keep";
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

// the footswitches of the preset the pedal plays, and its mode (null: a firmware without them)
async function readSwitches(ed) {
  if (!ed.hasFootswitch) return null;
  const f = await ed.footswitch(), st = ed.hasScenes ? await ed.state() : null;
  return { left: f.left, right: f.right, mode: st?.scenes?.mode ? "scene" : f.stomp ? "stomp" : "patch",
    ...(f.gestures && { gestures: [...f.gestures] }), ...(f.switches && { switches: f.switches.map((s) => ({ ...s })) }) };
}
async function writeSwitches(ed, f) {
  const set = { left: f.left, right: f.right, stomp: f.mode === "stomp" };
  if (f.gestures) set.gestures = f.gestures;
  // a footswitch that controls a setting reads as 15 (nothing) in left / right; the others are set by those two
  if (f.switches && ed.hasFootswitchSettings) set.switches = f.switches.map((s, i) => ([f.left, f.right][i] === 15 && s.ctl !== FX.NONE ? s : null));
  await ed.footswitch(set);
  if (f.mode === "scene" && ed.hasScenes) await ed.scene(6, 1);
}
// (only what both firmwares know)
const sameSwitches = (a, b) => a.left === b.left && a.right === b.right && a.mode === b.mode && (!a.gestures || !b.gestures || eq(a.gestures, b.gestures)) &&
  (!a.switches || !b.switches || eq(a.switches, b.switches));

// every saved slot as the pedal holds it, with its footswitches, and the pedal's settings. The footswitches are read by selecting each saved slot: the sound being
// edited is dropped, as the update would. switches: false leaves them (and the sound) alone
// -> { version, identity, slots: [{ slot, saved, name, preset, footswitches }], cat, settings: { slot, global, usb } }
export async function readStore(ed, progress = () => {}, { switches = true } = {}) {
  const cat = await ed.catalog();
  const list = await ed.list(), slots = [], settings = {};
  for (const e of list) {
    if (!e.saved) { slots.push({ slot: e.slot, saved: false, name: e.name, preset: null }); continue; }
    const g = await ed.slotGet(e.slot);
    slots.push({ slot: e.slot, saved: true, name: e.name, ...(await withFrozen(ed, g.preset, cat)) });   // (as a file has it: a frozen amp's numbers beside it)
    progress(slots.length / list.length);
  }
  if (switches && list.length) {
    settings.slot = (await ed.state()).slot + 1;
    if (ed.hasGlobal) settings.global = await ed.global();
    if (ed.hasUsbAudio) { const u = await ed.usbAudio(); if (u.rc !== 1) settings.usb = { on: u.on, reampIn: u.reampIn, reampOut: u.reampOut }; }
    if (ed.hasFootswitch) {
      for (const s of slots) if (s.saved) { await ed.select(s.slot); s.footswitches = await readSwitches(ed); }
      await ed.select(settings.slot - 1);
    }
  }
  return { version: releaseOf(ed.info), identity: ed.info.identity, slots, cat, settings };
}

// the backup file: the player's presets as the pedal held them, importable by the editor, with their footswitches and the pedal's settings beside them. Each
// says the layout of the firmware it was read from (v), so that it is converted whenever it is read
export function backupFile(store, date = new Date()) {
  const presets = store.slots.filter((s) => s.saved).map((s) => ({ ...presetToJSON(s.preset, store.cat, s.slot), v: layoutOf(store.version), ...(s.frozen && { frozen: s.frozen }),
    ...(s.footswitches && { footswitches: s.footswitches }) }));
  return { ...filePresets(presets), firmware: store.version, saved: date.toISOString(), ...(Object.keys(store.settings || {}).length && { settings: store.settings }) };
}
// a backup with the presets of an earlier one that never got back to the pedal: they fill the slots with nothing saved in them now
export function withWaiting(file, earlier) {
  const have = new Set(file.presets.map((o) => o.slot)), more = (earlier?.presets || []).filter((o) => !have.has(o.slot));
  return more.length ? { ...file, presets: [...file.presets, ...more].sort((a, b) => a.slot - b.slot) } : file;
}
export const backupText = (store, date) => JSON.stringify(backupFile(store, date), null, 2);

const sound = (q) => [q.name, q.type, q.on.map((x) => (x ? 1 : 0)), q.p, q.order, q.patchVolume, !!q.valveOn, q.valveDrive, q.valveLevel, q.rtSplit ? [q.rtSplit, q.rtMerge, q.rtGa, q.rtGb, q.rtB] : 0];
const sceneLen = (q) => sceneSizes(q.p.length, q.p[0].length).bare;   // (without the scenes' types)
// four: the pedal keeps a fourth scene; on an older one a patch that has it is the same without it
function same(a, b, four) {
  const cut = (q) => (four || !hasFourth(q.sceneData, q.p.length, q.p[0].length) ? q.sceneData || [] : threeScenes(q.sceneData, q.p.length, q.p[0].length));
  const x = cut(a), y = cut(b), n = x.length === y.length ? x.length : Math.min(sceneLen(a), sceneLen(b));
  return eq(sound(a), sound(b)) && eq(x.slice(0, n), y.slice(0, n)) && (!four || hasFourth(x, a.p.length, a.p[0].length) === hasFourth(y, b.p.length, b.p[0].length));
}
// two entries of backup files: the same preset, whichever firmware each was read from
const bare = (o) => JSON.stringify([o.name, o.patchVolume, o.blocks, o.order, o.sceneData, o.valve, o.routing, o.frozen]);

// puts a backup file (backupFile, or its text read back) on the pedal: each entry as this firmware reads it; what the pedal holds already is not written again.
// found(file): called before anything is written when the pedal holds other presets in slots the backup fills (a store an earlier install left): a backup of them
// -> { presets, written, failed: [slot numbers], changes: [text], settings: [what was set], lost: [what could not be] }
export async function restoreStore(ed, file, progress = () => {}, found = () => {}) {
  const cat = await ed.catalog(), here = await readStore(ed, () => {}, { switches: false }), mine = new Map(backupFile(here).presets.map((o) => [o.slot, o]));
  const list = (file.presets || []).filter((o) => Number.isInteger(o.slot) && o.slot >= 1 && o.slot <= ed.info.nslot);
  const levelled = levellerOn(file.settings?.global || (ed.hasGlobal ? await ed.global() : null));   // (the backup's own setting comes back at the end)
  const out = { presets: list.length, written: 0, failed: [], changes: [], settings: [], lost: [] };
  if (list.some((o) => mine.has(o.slot) && bare(mine.get(o.slot)) !== bare(o))) {
    const todo = [];                                               // (another preset there, and not this one converted by an earlier try)
    for (const o of list) if (mine.has(o.slot)) {
      const { preset: q, frozen } = here.slots[o.slot - 1];
      if (bare(mine.get(o.slot)) !== bare(o) && !(eq(frozen || [], o.frozen || []) && same(presetFromJSON(o, cat, q, levelled).preset, q, ed.hasFourScenes))) todo.push(o.slot);
    }
    if (todo.length) await found(backupFile(here), todo);
  }
  const put = [];
  let n = 0;
  for (const o of list) {
    const k = o.slot - 1;
    try {
      const now = await ed.slotGet(k), { preset: read, warn } = presetFromJSON(o, cat, now.preset, levelled), preset = await placeFrozen(ed, read, o.frozen, cat);
      if (!now.saved || !same(now.preset, preset, ed.hasFourScenes)) {
        if (await ed.slotPut(k, preset, false)) throw new Error("refused");
        put.push({ k, preset });
      }
      if (warn.length) out.changes.push(`slot ${o.slot} "${preset.name}": ${warn.join("; ")}`);
    } catch (_) { out.failed.push(o.slot); }
    progress(++n / list.length * 0.6);
  }
  if (put.length && await ed.commit()) out.failed.push(...put.splice(0).map((x) => x.k + 1));
  for (const { k, preset } of put) {
    let good = false;
    try { const g = await ed.slotGet(k); good = g.saved && same(g.preset, preset, ed.hasFourScenes); } catch (_) { }
    if (good) out.written++; else out.failed.push(k + 1);
  }
  // the footswitches belong to a preset, and only its SAVE stores them: the slots whose are not the pedal's already
  n = 0;
  let saves = 0;
  if (ed.hasFootswitch) for (const o of list) {
    if (o.footswitches && !out.failed.includes(o.slot)) try {
      await ed.select(o.slot - 1);
      if (!sameSwitches(o.footswitches, await readSwitches(ed))) {
        await writeSwitches(ed, o.footswitches);
        if (await ed.save(o.slot - 1) || !sameSwitches(o.footswitches, await readSwitches(ed))) out.lost.push(`the footswitches of slot ${o.slot}`);
        saves++;
      }
    } catch (_) { out.lost.push(`the footswitches of slot ${o.slot}`); }
    progress(0.6 + ++n / list.length * 0.35);
  }
  await restoreSettings(ed, file.settings || {}, list, saves, out);
  progress(1);
  return out;
}
async function restoreSettings(ed, s, list, saves, out) {
  if (Number.isInteger(s.slot) && s.slot >= 1 && s.slot <= ed.info.nslot) try {
    await ed.select(s.slot - 1);
    if ((saves || out.written) && list.some((o) => o.slot === s.slot) && !out.failed.includes(s.slot)) await ed.save(s.slot - 1);   // the preset it starts on is the last one SAVEd
  } catch (_) { }
  if (s.global && ed.hasGlobal) try {
    const now = await ed.global(), { trained, normalPeak, loudPeak, baseline, ...want } = s.global;
    const train = trained && baseline && ed.info.proto >= 26 && now.buttons && !eq(now.baseline, baseline) ? baseline : undefined;
    // (a firmware that cannot take the training's measurement: what uses it stays off until the pedal is trained again)
    if ((want.lvlTrained || want.limTrained) && !now.trained && !train) { want.lvlTrained = want.limTrained = false; out.lost.push("the level training (run it again)"); }
    if (want.lvl >= 0 && !now.trained && !train && now.trained !== undefined) { want.lvl = -1; out.lost.push("the Leveller (it needs the level training now: run it, then switch it on)"); }   // (0.27: AUTO is gone)
    if (want.lvl >= 0 && now.trained !== undefined) want.lvlTrained = true;
    const send = { ...now, ...want }, keys = Object.keys(want).filter((k) => k in now);
    if (send.buttons && now.buttons) send.buttons = now.buttons.map((v, i) => want.buttons?.[i] ?? v);
    if (train || keys.some((k) => !eq(now[k], send[k]))) {
      const got = await ed.global(send, train);
      if (await ed.commit() || (train && !eq(got.baseline, train)) || keys.some((k) => !eq(got[k], send[k]))) out.lost.push("some global settings");
      else out.settings.push("global settings");
    }
  } catch (_) { out.lost.push("the global settings"); }
  // last: a change of USB AUDIO makes the pedal leave USB for a second, and this connection with it
  if (s.usb && ed.hasUsbAudio) try {
    const u = await ed.usbAudio();
    if (u.rc !== 1 && (u.on !== s.usb.on || u.reampIn !== s.usb.reampIn || u.reampOut !== s.usb.reampOut)) {
      if ((await ed.usbAudio(s.usb.on, s.usb)).rc) out.lost.push("USB AUDIO"); else out.settings.push("USB AUDIO");
    }
  } catch (_) { out.lost.push("USB AUDIO"); }
}

// Up to 0.27.0 twelve NAM models were built in; four are now. After an update from there: the others that the presets on the pedal play go into the slots that
// have their places (docs/pxnamold.js), so that every preset sounds as it did. A slot that holds a capture is left alone. A slot the pedal keeps for something
// else (locked): the model goes into a free one, and the presets that play it are set to that one.
// -> { put: [names], lost: [names of those that could not be], moved: [{ name, slot, presets: [slots] }] }
export async function restoreModels(ed, from, progress = () => {}, get) {
  const out = { put: [], lost: [], moved: [] };
  if (!(ed.info?.proto >= 31) || cmpVersion(String(from), "0.27.0") > 0) return out;
  const { slots, models } = await ed.namList(), at = namAt(await ed.catalog()), used = new Set(), saved = [];
  for (const e of await ed.list()) if (e.saved) {
    const { preset } = await ed.slotGet(e.slot);
    saved.push({ slot: e.slot, preset });
    for (const s of sceneSounds(preset) || [preset]) used.add(models[placeOf(s, at, models.length)]);
  }
  const todo = OLD_MODELS.filter((m) => used.has(m.slot) && !slots[m.slot]?.used);
  for (const [i, m] of todo.entries()) {
    const step = (x) => progress((i + x) / todo.length);
    try {
      if (!slots[m.slot]?.locked) await putOld(ed, m, step, get);
      else {
        const to = otherSlot(slots, todo);
        if (!to) throw new Error("no free slot");
        await putOld(ed, m, step, get, to.slot); to.used = true;
        const changes = saved.flatMap((e) => { const preset = followSlot(e.preset, at, models, m.slot, to.slot); return preset ? [{ slot: e.slot, preset }] : []; });
        const before = changes.map((c) => ({ slot: c.slot, saved: true, preset: saved.find((e) => e.slot === c.slot).preset })), st = await ed.state();
        await applySlotChanges(ed, changes, before, null);
        for (const c of changes) saved.find((e) => e.slot === c.slot).preset = c.preset;
        if (!st.dirty && changes.some((c) => c.slot === st.slot)) await ed.select(st.slot);   // (what plays now is the preset as it was)
        out.moved.push({ name: m.name, slot: to.slot, presets: changes.map((c) => c.slot) });
      }
      out.put.push(m.name);
    } catch (_) { out.lost.push(m.name); }
  }
  return out;
}

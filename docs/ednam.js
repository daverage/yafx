// SPDX-License-Identifier: GPL-3.0-only
// YAFX web editor: the user's NAM captures, under the AMP block's NAM type. A .nam file is read, fitted to the pedal's 44.1 kHz and levelled here
// (docs/pxnam.js) and written to one of the pedal's slots. The pedal does not send a capture back, so the file stays in this browser: it is needed
// to rename a capture or to play it unfitted.

import { app, $, h, fill, icon, on, emit, slotName, say, task, sleep, confirmDialog, promptDialog, plural, dropTarget, blockIndex, choices } from "./edcore.js";
import { parseNam, retime48, levelTrim, packModel, readDi } from "./pxnam.js";
import { sendParam, setOn } from "./edsound.js";
import { sceneSounds } from "./pxedit.js";
import { writeSlots } from "./edpresets.js";
import { OLD_MODELS, oldText, oldOfFile, putOld, otherSlot, followSlot, knobOf as knobIn, captureStore as store, captureKey, namAt, placeOf } from "./pxnamold.js";

let shown;                              // what the sound played when the panel was drawn
let list = null, di = null;             // the pedal's slots and what each place of MODEL is ({ slots, models }), the clip the level is measured on
const tag = (slot) => `U${slot + 1}`;
const cleanName = (s) => String(s || "").toUpperCase().replace(/[^ -~]/g, "?").trim().slice(0, 11).trim();

// ---- the files, kept in the browser (docs/pxnamold.js captureStore): { key: pedal and slot, name, file, text } ----
const key = (slot) => captureKey(app.info.identity, slot);
let files = new Map();                  // slot -> its file, while the slot still has the file's name (another computer may have replaced it)
async function readFiles() {
  files = new Map();
  for (const s of list.slots) if (s.used) { const f = await store("readonly", (o) => o.get(key(s.slot))); if (f && f.name === s.name) files.set(s.slot, f); }
}

// ---- which presets play a slot ----
const ampAt = () => namAt(app.cat);
const modelOf = (p) => list.models[placeOf(p, ampAt(), list.models.length)];   // a slot's number, a built-in model's name, undefined
export const knobOf = (slot) => knobIn(list.models, slot);
function play(slot) { const { b } = ampAt(); sendParam(b, 0, knobOf(slot)); emit("state", {}); if (!app.st.preset.on[b]) setOn(b, true); }
const usedBy = (slot) => app.bank.flatMap((e, i) => (e?.saved && e.preset && (sceneSounds(e.preset) || [e.preset]).some((s) => modelOf(s) === slot) ? [i] : []));

export async function reload() {
  list = await app.ed.namList();
  app.ed.namTexts(list);
  await readFiles();
  emit("state", {});                    // (MODEL's list shows the names)
}

// ---- for the freeze (docs/edfreeze.js): the list, a slot's file, the slot a sound plays (or, on a pedal up to 0.27.0, a model that was built in there and is not in the fitter's engine) ----
export const captures = () => list;
export const captureOf = (slot) => files.get(slot);
export const playing = (p) => { const m = list && modelOf(p), old = OLD_MODELS.find((o) => o.name === m); return (list && list.slots[m]) || (old ? { slot: -1, used: true, timing: 0, old } : null); };
// what the pedal plays of a file: { weights, timing, level }
export async function captureSound(file, text, timing) {
  const m = parseNam(text, file), weights = timing ? retime48(m.weights) : m.weights, old = oldOfFile(file);
  if (!old && !di) di = readDi(await (await fetch("nam_di.wav")).arrayBuffer());
  await sleep(30);                      // (the next step keeps the processor busy for a moment: the progress shows first)
  return { weights, timing, level: old ? old.level : levelTrim(weights, di, timing) };   // (one that was built in: the level it had)
}
export const oldSound = async (old) => captureSound(`nam/${old.file}`, await oldText(old), 0);

// ---- writing ----
async function send(slot, name, file, text, fitted, progress) {
  const m = parseNam(text, file), fit = fitted && m.sampleRate === 48000;
  const c = await captureSound(file, text, fit ? 1 : 0);
  await app.ed.namPut(slot, packModel(name, c.weights, c.level, c.timing), progress);
  await store("readwrite", (o) => o.put({ key: key(slot), name, file, text }));
  return m;
}
// two entries of one name would read as one in MODEL
export function freeName(want, slot = -1) {
  const names = new Set(choices(app.cat.blocks[ampAt().b].types[ampAt().t].params[0])?.map((c) => c.label));
  if (slot >= 0) names.delete(list.slots[slot].name);
  const base = cleanName(want) || "CAPTURE";
  for (let i = 1, name = base; ; name = `${base.slice(0, 10 - String(++i).length).trim()} ${i}`) if (!names.has(name)) return name;
}
// an empty slot: the ones that have a former built-in model's place in MODEL go last
const freeSlot = () => list.slots.find((s) => !s.used && !s.locked);
export function addCaptures(chosen) {
  return task(chosen.length === 1 ? `Adding ${chosen[0].name}` : `Adding ${chosen.length} captures`, async (progress) => {
    const done = [], failed = [];
    for (const [i, f] of chosen.entries()) {
      try {
        const text = await f.text(), m = parseNam(text, f.name), free = freeSlot();
        if (!free) throw new Error("all the slots are in use: remove a capture first");
        await send(free.slot, freeName(m.name), f.name, text, true, (x) => progress((i + x) / chosen.length));
        done.push(free.slot);
      } catch (e) { failed.push(`${f.name}: ${e.message}`); }
      await reload();
    }
    if (done.length === 1) play(done[0]);     // one file: it plays at once
    for (const t of failed) say(`${t}.`, "err");
    return done.length ? `${done.map((s) => list.slots[s].name).join(", ")} ${done.length === 1 ? "is" : "are"} on the pedal.` : "";
  });
}
async function rename(s) {
  const f = files.get(s.slot);
  const typed = await promptDialog({ title: `Rename ${s.name}`, label: "Name on the pedal (11 characters at most)", value: s.name, max: 11 });
  if (typed === null || !cleanName(typed) || cleanName(typed) === s.name) return;
  await task(`Renaming ${s.name}`, async (progress) => { const name = freeName(typed, s.slot); await send(s.slot, name, f.file, f.text, s.timing === 1, progress); await reload(); return `It is ${name} now.`; });
}
function setFitted(s, fitted) {
  const f = files.get(s.slot);
  return task(`Sending ${s.name}`, async (progress) => { await send(s.slot, s.name, f.file, f.text, fitted, progress); await reload(); return `${s.name} plays ${fitted ? "fitted to 44.1 kHz" : "as it was made"}.`; });
}
async function remove(s) {
  const u = usedBy(s.slot), read = app.bank.filter(Boolean).length >= app.slots.length;
  const body = `${u.length ? `${plural(u.length, "preset")} (${u.map((i) => `${slotName(i)} ${app.slots[i].name}`).join(", ")}) will play without an amp. ` : read ? "" : "The presets have not all been read yet, so one may still use it. "}To get it back you add its file again.`;
  if (!(await confirmDialog({ title: `Remove ${s.name} from the pedal?`, body, confirm: "Remove", danger: true }))) return;
  await task(`Removing ${s.name}`, async () => { await app.ed.namErase(s.slot); await store("readwrite", (o) => o.delete(key(s.slot))); await reload(); return `${s.name} is removed.`; });
}

// ---- the models that were built in up to 0.27.0 ----
// (one whose own slot the pedal keeps for something else goes into a free one: it is listed until it is on the pedal, and as long as a sound plays the place it had)
const elsewhere = (m) => (list.slots[m.slot].locked ? [...files].find(([, f]) => oldOfFile(f.file) === m)?.[0] : undefined);
const missing = (m) => usedBy(m.slot).length > 0 || modelOf(app.st.preset) === m.slot;
const gone = () => (app.info.proto >= 31 ? OLD_MODELS.filter((m) => !list.slots[m.slot].used && (elsewhere(m) === undefined || missing(m))) : []);
// it goes into a free slot and the presets are set to that one -> what to say
async function addElsewhere(m, progress, playIt) {
  let slot = elsewhere(m);
  if (slot === undefined) {
    slot = otherSlot(list.slots, OLD_MODELS.filter((o) => o !== m && missing(o)))?.slot;
    if (slot === undefined) throw new Error("all the slots are in use: remove a capture first");
    await putOld(app.ed, m, progress, undefined, slot, freeName(m.name));
    await reload();
  }
  const changes = [], here = modelOf(app.st.preset) === m.slot;
  for (const e of await app.ed.list()) if (e.saved) { const preset = followSlot((await app.ed.slotGet(e.slot)).preset, ampAt(), list.models, m.slot, slot); if (preset) changes.push({ slot: e.slot, preset }); }
  if (changes.length) await writeSlots(changes);
  if (playIt || (here && modelOf(app.st.preset) === m.slot)) play(slot);
  return `${m.name} is on the pedal, in ${tag(slot)}: its own slot is not free here.${changes.length ? ` ${plural(changes.length, "preset")} (${changes.map((c) => slotName(c.slot)).join(", ")}) set to it.` : ""}`;
}
function addOld(models, playIt) {
  return task(models.length === 1 ? `Adding ${models[0].name}` : `Adding ${models.length} models`, async (progress) => {
    const own = models.filter((m) => !list.slots[m.slot].locked), said = [], part = (i) => (x) => progress((i + x) / models.length);
    try { for (const [i, m] of own.entries()) await putOld(app.ed, m, part(i)); }
    finally { await reload(); }
    if (own.length) said.push(`${own.map((m) => m.name).join(", ")} ${own.length === 1 ? "is" : "are"} on the pedal.`);
    if (playIt && own.length) play(own[0].slot);
    for (const [i, m] of models.filter((o) => !own.includes(o)).entries()) said.push(await addElsewhere(m, part(own.length + i), playIt && !own.length));
    return said.join(" ");
  });
}
function oldRows() {
  const g = gone(), missed = g.filter(missing), away = missed.filter((m) => list.slots[m.slot].locked), n = new Set(missed.flatMap((m) => usedBy(m.slot))).size;
  if (!g.length) return [];
  return [missed.length > 0 && h("p", { class: "cap-note" }, `${n ? plural(n, "saved preset") : "This sound"} ${n > 1 ? "use" : "uses"} the place of ${missed.map((m) => m.name).join(", ")}, not built in any more. ${away.length ? `The slot of ${away.map((m) => m.name).join(", ")} is not free on this pedal: it goes into another, and your presets are set to that one. ` : ""}`,
    h("button", { type: "button", class: "btn small", id: "namback", text: missed.length === 1 ? "Put it back" : "Put them back", onclick: () => addOld(missed) })),
  h("details", { class: "cap-old" }, h("summary", { text: "Models that were built in before" }), h("p", { class: "dim", text: "Each takes one slot, its own when that is free, and sounds as it did." }),
    h("div", { class: "cap-olds" }, g.map((m) => h("button", { type: "button", class: "btn small", "data-old": m.slot, onclick: () => addOld([m], true) }, icon("plus"), ` ${m.name}`))))];
}

// ---- the panel ----
const meta = new Map();                 // a file's text -> what is said about it (parsing one takes a moment)
const about = (f) => { if (!meta.has(f.text)) { try { const m = parseNam(f.text, f.file); meta.set(f.text, { title: m.title, cab: m.hasCab, rate: m.sampleRate }); } catch (_) { meta.set(f.text, {}); } } return meta.get(f.text); };
function render() {
  const el = $("captures");
  const show = !!(app.ed?.hasNam && list && app.st && app.focus === ampAt().b && app.st.preset.type[app.focus] === ampAt().t);
  el.hidden = !show;
  if (!show) return;
  const used = list.slots.filter((s) => s.used), now = shown = modelOf(app.st.preset), cab = blockIndex("CAB"), here = files.get(now);
  const room = list.slots.filter((s) => !s.locked).length, sig = JSON.stringify([list, now, [...files.keys()], !!app.st.preset.on[cab], OLD_MODELS.map((m) => usedBy(m.slot).length)]);
  if (el.dataset.sig === sig) return;
  el.dataset.sig = sig;
  fill(el,
    h("div", { class: "cap-head" }, h("h3", { text: "Your captures" }), h("span", { class: "dim", text: `${used.length} of ${room} slots` }),
      h("button", { type: "button", class: "btn small", id: "namadd", disabled: used.length === room, onclick: () => { $("namfile").value = ""; $("namfile").click(); } }, icon("plus"), " Add .nam files")),
    !used.length && h("p", { class: "dim", text: "Add a NAM A2 capture from TONE3000 or your own, or drop the file here. It gets a place in Model. The sound is interrupted for a moment while it is written." }),
    here && about(here).cab && app.st.preset.on[cab] && h("p", { class: "cap-note" }, "This capture has a cabinet in it already. ",
      h("button", { type: "button", class: "btn small", id: "namcab", text: "Switch Cab off", onclick: () => setOn(cab, false) })),
    used.map((s) => {
      const f = files.get(s.slot), a = f ? about(f) : {}, playing = s.slot === now;
      return h("div", { class: `cap-row${playing ? " now" : ""}`, "data-slot": s.slot },
        h("button", { type: "button", class: "cap-pick", "aria-pressed": playing ? "true" : "false", onclick: () => play(s.slot) }, h("span", { class: "n", text: tag(s.slot) }), h("b", { text: s.name }),
          h("span", { class: "dim", text: f ? [a.title, a.cab && "with cabinet"].filter(Boolean).join(" · ") : "Its file is not in this browser" })),
        f && a.rate === 48000 && h("div", { class: "seg", role: "group", "aria-label": `${s.name}: how it is played` },
          [[1, "Fitted", "Fitted to the pedal's 44.1 kHz: closest to the capture"], [0, "As made", "Not fitted: its tone sits about 8 % lower. To compare by ear"]].map(([t, text, title]) =>
            h("button", { type: "button", "aria-pressed": s.timing === t ? "true" : "false", title, text, onclick: () => { if (s.timing !== t) setFitted(s, t === 1); } }))),
        h("button", { type: "button", class: "btn small", text: "Rename", disabled: !f, title: f ? null : "Its file is not in this browser", onclick: () => rename(s) }),
        h("button", { type: "button", class: "btn small", text: "Remove", onclick: () => remove(s) }));
    }), oldRows());
}

export function initNam() {
  const accept = (f) => /\.nam$/i.test(f.name);
  $("namfile").onchange = () => { const f = [...$("namfile").files]; if (f.length) addCaptures(f); };
  dropTarget($("captures"), accept, addCaptures);
  on("conn", async () => {
    if (app.conn !== "ready") return;
    list = null; delete $("captures").dataset.sig;
    if (!app.ed.hasNam) { render(); return; }
    try { await reload(); } catch (_) { list = null; render(); }
  });
  on("page", render);
  on("state", (o) => { if (o?.own && list && app.st && modelOf(app.st.preset) !== shown) render(); });   // (MODEL turned here: the page is not drawn again)
}

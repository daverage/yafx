// SPDX-License-Identifier: GPL-3.0-only
// YAFX web editor: the user's NAM captures, under the AMP block's NAM type. A .nam file is read, fitted to the pedal's 44.1 kHz and levelled here
// (docs/pxnam.js) and written to one of the pedal's slots. The pedal does not send a capture back, so the file stays in this browser: it is needed
// to rename a capture or to play it unfitted.

import { app, $, h, fill, icon, on, emit, slotName, say, task, sleep, confirmDialog, promptDialog, plural, dropTarget, blockIndex, choices } from "./edcore.js";
import { parseNam, retime48, levelTrim, packModel, packFrozen, readDi, FROZEN } from "./pxnam.js";
import { sendParam, setOn } from "./edsound.js";

let list = null, di = null;             // the pedal's slots ({ nfact, slots }), the clip the level is measured on
const tag = (slot) => `U${slot + 1}`;
const cleanName = (s) => String(s || "").toUpperCase().replace(/[^ -~]/g, "?").trim().slice(0, 11).trim();

// ---- the files, kept in the browser: { key: pedal and slot, name, file, text } (none when it has no storage: the captures still load) ----
const idb = (req) => new Promise((res, rej) => { req.onsuccess = () => res(req.result); req.onerror = () => rej(req.error); });
let db;
async function store(mode, fn) {
  try {
    if (!db) { const req = indexedDB.open("yafx-captures", 1); req.onupgradeneeded = () => req.result.createObjectStore("files", { keyPath: "key" }); db = await idb(req); }
    return await idb(fn(db.transaction("files", mode).objectStore("files")));
  } catch (_) { return undefined; }
}
const key = (slot) => `${app.info.identity.replace(/_.*$/, "")}:${slot}`;
let files = new Map();                  // slot -> its file, while the slot still has the file's name (another computer may have replaced it)
async function readFiles() {
  files = new Map();
  for (const s of list.slots) if (s.used) { const f = await store("readonly", (o) => o.get(key(s.slot))); if (f && f.name === s.name) files.set(s.slot, f); }
}

// ---- which presets play a slot ----
const ampAt = () => { const b = blockIndex("AMP"); return { b, t: b < 0 ? -1 : app.cat.blocks[b].types.findIndex((x) => x.name === "NAM") }; };
const modelOf = (p) => { const { b, t } = ampAt(); return t >= 0 && p.type[b] === t ? Math.floor(p.p[b][0] * (list.nfact + list.slots.length) / 101) - list.nfact : -1; };
export function knobOf(slot) { const n = list.nfact + list.slots.length, at = (m) => Math.ceil(m * 101 / n), m = list.nfact + slot; return (at(m) + at(m + 1) - 1) >> 1; }   // the middle of its span, as the pedal's knob
function play(slot) { const { b } = ampAt(); sendParam(b, 0, knobOf(slot)); emit("state", {}); if (!app.st.preset.on[b]) setOn(b, true); }
const usedBy = (slot) => app.bank.flatMap((e, i) => (e?.saved && e.preset && modelOf(e.preset) === slot ? [i] : []));

export async function reload() {
  list = await app.ed.namList();
  app.ed.namTexts(list);
  await readFiles();
  emit("state", {});                    // (MODEL's list shows the names)
}

// ---- for the freeze (docs/edfreeze.js): the list, a slot's file, the slot a sound plays, and a frozen amp kept beside the files ----
export const captures = () => list;
export const captureOf = (slot) => files.get(slot);
export const playing = (p) => (list && list.slots[modelOf(p)]) || null;
export const remember = (o) => store("readwrite", (s) => s.put({ ...o, key: key(o.slot), file: "", text: "" }));

// ---- writing ----
async function send(slot, name, file, text, fitted, progress) {
  const m = parseNam(text, file), fit = fitted && m.sampleRate === 48000;
  if (!di) di = readDi(await (await fetch("nam_di.wav")).arrayBuffer());
  await sleep(30);                      // (the next step keeps the processor busy for a moment: the progress shows first)
  const w = fit ? retime48(m.weights) : m.weights;
  await app.ed.namPut(slot, packModel(name, w, levelTrim(w, di, fit ? 1 : 0), fit ? 1 : 0), progress);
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
export function addCaptures(chosen) {
  return task(chosen.length === 1 ? `Adding ${chosen[0].name}` : `Adding ${chosen.length} captures`, async (progress) => {
    const done = [], failed = [];
    for (const [i, f] of chosen.entries()) {
      try {
        const text = await f.text(), m = parseNam(text, f.name), free = list.slots.find((s) => !s.used);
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
  await task(`Renaming ${s.name}`, async (progress) => { const name = freeName(typed, s.slot); if (f.frozen) { await app.ed.namPut(s.slot, packFrozen(name, f.frozen.slot[0], f.frozen.slot.slice(1)), progress); await remember({ slot: s.slot, name, frozen: f.frozen }); } else await send(s.slot, name, f.file, f.text, s.timing === 1, progress); await reload(); return `It is ${name} now.`; });
}
function setFitted(s, fitted) {
  const f = files.get(s.slot);
  return task(`Sending ${s.name}`, async (progress) => { await send(s.slot, s.name, f.file, f.text, fitted, progress); await reload(); return `${s.name} plays ${fitted ? "fitted to 44.1 kHz" : "as it was made"}.`; });
}
async function remove(s) {
  const u = usedBy(s.slot), read = app.bank.filter(Boolean).length >= app.slots.length;
  const body = `${u.length ? `${plural(u.length, "preset")} (${u.map((i) => `${slotName(i)} ${app.slots[i].name}`).join(", ")}) will play without an amp. ` : read ? "" : "The presets have not all been read yet, so one may still use it. "}${s.timing === FROZEN ? "To get it back you freeze the chain again." : "To get it back you add its file again."}`;
  if (!(await confirmDialog({ title: `Remove ${s.name} from the pedal?`, body, confirm: "Remove", danger: true }))) return;
  await task(`Removing ${s.name}`, async () => { await app.ed.namErase(s.slot); await store("readwrite", (o) => o.delete(key(s.slot))); await reload(); return `${s.name} is removed.`; });
}

// ---- the panel ----
const meta = new Map();                 // a file's text -> what is said about it (parsing one takes a moment)
const about = (f) => { if (!meta.has(f.text)) { try { const m = parseNam(f.text, f.file); meta.set(f.text, { title: m.title, cab: m.hasCab, rate: m.sampleRate }); } catch (_) { meta.set(f.text, {}); } } return meta.get(f.text); };
function render() {
  const el = $("captures");
  const show = !!(app.ed?.hasNam && list && app.st && app.focus === ampAt().b && app.st.preset.type[app.focus] === ampAt().t);
  el.hidden = !show;
  if (!show) return;
  const used = list.slots.filter((s) => s.used), now = modelOf(app.st.preset), cab = blockIndex("CAB"), here = files.get(now);
  const sig = JSON.stringify([list, now, [...files.keys()], !!app.st.preset.on[cab]]);
  if (el.dataset.sig === sig) return;
  el.dataset.sig = sig;
  fill(el,
    h("div", { class: "cap-head" }, h("h3", { text: "Your captures" }), h("span", { class: "dim", text: `${used.length} of ${list.slots.length} slots` }),
      h("button", { type: "button", class: "btn small", id: "namadd", disabled: used.length === list.slots.length, onclick: () => { $("namfile").value = ""; $("namfile").click(); } }, icon("plus"), " Add .nam files")),
    !used.length && h("p", { class: "dim", text: "Add a NAM A2 capture from TONE3000 or your own, or drop the file here. It gets a place in Model. The sound is interrupted for a moment while it is written." }),
    here && !here.frozen && about(here).cab && app.st.preset.on[cab] && h("p", { class: "cap-note" }, "This capture has a cabinet in it already. ",
      h("button", { type: "button", class: "btn small", id: "namcab", text: "Switch Cab off", onclick: () => setOn(cab, false) })),
    used.map((s) => {
      const f = files.get(s.slot), ice = s.timing === FROZEN, a = f && !ice ? about(f) : {}, playing = s.slot === now;
      return h("div", { class: `cap-row${playing ? " now" : ""}`, "data-slot": s.slot },
        h("button", { type: "button", class: "cap-pick", "aria-pressed": playing ? "true" : "false", onclick: () => play(s.slot) }, h("span", { class: "n", text: tag(s.slot) }), h("b", { text: s.name }),
          h("span", { class: "dim", text: ice ? ["Frozen", f?.frozen && f.frozen.was.names.join(" + ")].filter(Boolean).join(" · ") : f ? [a.title, a.cab && "with cabinet"].filter(Boolean).join(" · ") : "Its file is not in this browser" })),
        f && a.rate === 48000 && h("div", { class: "seg", role: "group", "aria-label": `${s.name}: how it is played` },
          [[1, "Fitted", "Fitted to the pedal's 44.1 kHz: closest to the capture"], [0, "As made", "Not fitted: its tone sits about 8 % lower. To compare by ear"]].map(([t, text, title]) =>
            h("button", { type: "button", "aria-pressed": s.timing === t ? "true" : "false", title, text, onclick: () => { if (s.timing !== t) setFitted(s, t === 1); } }))),
        h("button", { type: "button", class: "btn small", text: "Rename", disabled: !f, title: f ? null : "Its file is not in this browser", onclick: () => rename(s) }),
        h("button", { type: "button", class: "btn small", text: "Remove", onclick: () => remove(s) }));
    }));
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
}

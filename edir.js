// SPDX-License-Identifier: GPL-3.0-only
// YAFX web editor: the user's cabinet IRs, under the CAB block's USER IR type. A WAV file is prepared here (docs/pxir.js) and written to one of the
// pedal's slots. The pedal does not send an IR back, so what was sent stays in this browser too: it is needed to rename one.

import { app, $, h, fill, icon, on, emit, slotName, say, task, confirmDialog, promptDialog, plural, dropTarget, blockIndex } from "./edcore.js";
import { parseWav, prepareIr, packIr } from "./pxir.js";
import { sendParam, setOn } from "./edsound.js";
import { sceneSounds } from "./pxedit.js";

let shown;                              // the slot that played when the panel was drawn
let slots = null;                       // the pedal's: [{ slot, used, name }]
const cleanName = (s) => String(s || "").toUpperCase().replace(/[^ -~]/g, "?").trim().slice(0, 11).trim();

// ---- what was sent, kept in the browser: { key: pedal and slot, name, file, note, h } ----
const idb = (req) => new Promise((res, rej) => { req.onsuccess = () => res(req.result); req.onerror = () => rej(req.error); });
let db;
async function store(mode, fn) {
  try {
    if (!db) { const req = indexedDB.open("yafx-irs", 1); req.onupgradeneeded = () => req.result.createObjectStore("files", { keyPath: "key" }); db = await idb(req); }
    return await idb(fn(db.transaction("files", mode).objectStore("files")));
  } catch (_) { return undefined; }
}
const key = (slot) => `${app.info.identity.replace(/_.*$/, "")}:${slot}`;
let files = new Map();                  // slot -> its file, while the slot still has the file's name

const cabAt = () => { const b = blockIndex("CAB"); return { b, t: b < 0 ? -1 : app.cat.blocks[b].types.findIndex((x) => x.name === "USER IR") }; };
const slotOf = (p) => { const { b, t } = cabAt(); return t >= 0 && p.type[b] === t ? Math.floor(p.p[b][0] * slots.length / 101) : -1; };
export function irKnob(slot, n) { const at = (m) => Math.ceil(m * 101 / n); return (at(slot) + at(slot + 1) - 1) >> 1; }   // the middle of the slot's span
function play(slot) { const { b } = cabAt(); sendParam(b, 0, irKnob(slot, slots.length)); emit("state", {}); if (!app.st.preset.on[b]) setOn(b, true); }
const usedBy = (slot) => app.bank.flatMap((e, i) => (e?.saved && e.preset && (sceneSounds(e.preset) || [e.preset]).some((s) => slotOf(s) === slot) ? [i] : []));

async function reload() {
  slots = await app.ed.irList();
  app.ed.irTexts(slots);
  files = new Map();
  for (const s of slots) if (s.used) { const f = await store("readonly", (o) => o.get(key(s.slot))); if (f && f.name === s.name) files.set(s.slot, f); }
  emit("state", {});                    // (SLOT's list shows the names)
}
function freeName(want, slot = -1) {    // two of one name would read as one in SLOT
  const names = new Set(slots.filter((s) => s.used && s.slot !== slot).map((s) => s.name)), base = cleanName(want) || "CAB";
  for (let i = 1, name = base; ; name = `${base.slice(0, 10 - String(++i).length).trim()} ${i}`) if (!names.has(name)) return name;
}
async function send(slot, name, f, progress) {
  await app.ed.irPut(slot, packIr(name, f.h), progress);
  await store("readwrite", (o) => o.put({ ...f, key: key(slot), name }));
}
function addIrs(chosen) {
  return task(chosen.length === 1 ? `Adding ${chosen[0].name}` : `Adding ${chosen.length} cabinet IRs`, async (progress) => {
    const done = [], failed = [];
    for (const [i, f] of chosen.entries()) {
      try {
        const made = prepareIr(parseWav(await f.arrayBuffer())), free = slots.find((s) => !s.used);
        if (!free) throw new Error("all the slots are in use: remove an IR first");
        await send(free.slot, freeName(f.name.replace(/\.wav$/i, "").replace(/_/g, " ")), { file: f.name, ...made }, (x) => progress((i + x) / chosen.length));
        done.push(free.slot);
      } catch (e) { failed.push(`${f.name}: ${e.message}`); }
      await reload();
    }
    if (done.length === 1) play(done[0]);     // one file: it plays at once
    for (const t of failed) say(`${t}.`, "err");
    return done.length ? `${done.map((s) => slots[s].name).join(", ")} ${done.length === 1 ? "is" : "are"} on the pedal.` : "";
  });
}
async function rename(s) {
  const typed = await promptDialog({ title: `Rename ${s.name}`, label: "Name on the pedal (11 characters at most)", value: s.name, max: 11 });
  if (typed === null || !cleanName(typed) || cleanName(typed) === s.name) return;
  await task(`Renaming ${s.name}`, async (progress) => { const name = freeName(typed, s.slot); await send(s.slot, name, files.get(s.slot), progress); await reload(); return `It is ${name} now.`; });
}
async function remove(s) {
  const u = usedBy(s.slot), read = app.bank.filter(Boolean).length >= app.slots.length;
  const body = `${u.length ? `${plural(u.length, "preset")} (${u.map((i) => `${slotName(i)} ${app.slots[i].name}`).join(", ")}) will play without a cabinet. ` : read ? "" : "The presets have not all been read yet, so one may still use it. "}To have it again, add its file again.`;
  if (!(await confirmDialog({ title: `Remove ${s.name} from the pedal?`, body, confirm: "Remove", danger: true }))) return;
  await task(`Removing ${s.name}`, async () => { await app.ed.irErase(s.slot); await store("readwrite", (o) => o.delete(key(s.slot))); await reload(); return `${s.name} is removed.`; });
}

function render() {
  const el = $("irs"), { b, t } = app.cat ? cabAt() : { b: -1, t: -1 };
  const show = !!(app.ed?.hasIr && slots && app.st && t >= 0 && app.focus === b && app.st.preset.type[b] === t);
  el.hidden = !show;
  if (!show) return;
  const used = slots.filter((s) => s.used), now = shown = slotOf(app.st.preset), sig = JSON.stringify([slots, now, [...files.keys()]]);
  if (el.dataset.sig === sig) return;
  el.dataset.sig = sig;
  fill(el,
    h("div", { class: "cap-head" }, h("h3", { text: "Your cabinet IRs" }), h("span", { class: "dim", text: `${used.length} of ${slots.length} slots` }),
      h("button", { type: "button", class: "btn small", id: "iradd", disabled: used.length === slots.length, onclick: () => { $("irfile").value = ""; $("irfile").click(); } }, icon("plus"), " Add .wav files")),
    !used.length && h("p", { class: "dim", text: "Add a speaker cabinet's impulse response, or drop the file here. The pedal plays its first 11.6 ms and matches its level to the other cabinets. The sound is interrupted for a moment while it is written." }),
    used.map((s) => {
      const f = files.get(s.slot);
      return h("div", { class: `cap-row${s.slot === now ? " now" : ""}`, "data-slot": s.slot },
        h("button", { type: "button", class: "cap-pick", "aria-pressed": s.slot === now ? "true" : "false", onclick: () => play(s.slot) }, h("span", { class: "n", text: `U${s.slot + 1}` }), h("b", { text: s.name }),
          h("span", { class: "dim", text: f ? [f.file, f.note].filter(Boolean).join(" · ") : "Its file is not in this browser" })),
        h("button", { type: "button", class: "btn small", text: "Rename", disabled: !f, title: f ? null : "Its file is not in this browser", onclick: () => rename(s) }),
        h("button", { type: "button", class: "btn small", text: "Remove", onclick: () => remove(s) }));
    }));
}

export function initIr() {
  $("irfile").onchange = () => { const f = [...$("irfile").files]; if (f.length) addIrs(f); };
  dropTarget($("irs"), (f) => /\.wav$/i.test(f.name), addIrs);
  on("conn", async () => {
    if (app.conn !== "ready") return;
    slots = null; delete $("irs").dataset.sig;
    if (!app.ed.hasIr) { render(); return; }
    try { await reload(); } catch (_) { slots = null; render(); }
  });
  on("page", render);
  on("state", (o) => { if (o?.own && slots && app.st && slotOf(app.st.preset) !== shown) render(); });   // (SLOT turned here: the page is not drawn again)
}

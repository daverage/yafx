// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket web editor: undo and redo. It watches the sound, not the controls: every change of the current sound is a step, whether it was made in the
// page, on the pedal or by a MIDI controller. A step holds the settings that changed, before and after, and the scene they were changed in.
// It starts anew with another preset, a revert, a file, or when the scenes are switched on or off.
import { app, $, on, emit, act, blk, pretty } from "./edcore.js";
import { clonePreset, VALVE, PATCH } from "./pxedit.js";
import { comparing } from "./edpresets.js";
import { flushed, setFocus, valueText } from "./edsound.js";

// ---- what changed (no page, no pedal: tests/test_editor_logic.mjs) ----
const SINGLE = ["valveOn", "valveDrive", "valveLevel", "patchVolume", "name"];
const routingOf = (q) => [q.rtSplit, q.rtMerge, q.rtGa, q.rtGb, q.rtB];
// -> Map of "type/b", "p/b/k", "on/b", "order", "routing" (the parallel paths) and the single settings to [before, after]. A type brings its own settings along: the block's whole row
export function soundDiff(a, b) {
  const d = new Map();
  a.type.forEach((t, i) => {
    const typed = t !== b.type[i];
    if (typed) d.set(`type/${i}`, [t, b.type[i]]);
    a.p[i].forEach((v, k) => { if (typed || v !== b.p[i][k]) d.set(`p/${i}/${k}`, [v, b.p[i][k]]); });
    if (!a.on[i] !== !b.on[i]) d.set(`on/${i}`, [a.on[i] ? 1 : 0, b.on[i] ? 1 : 0]);
  });
  if (a.order.join() !== b.order.join()) d.set("order", [[...a.order], [...b.order]]);
  if (routingOf(a).join() !== routingOf(b).join()) d.set("routing", [routingOf(a), routingOf(b)]);
  for (const k of SINGLE) if (a[k] !== b[k]) d.set(k, [a[k], b[k]]);
  return d;
}
const same = (x, y) => String(x) === String(y);
const rowOf = (type) => `p/${type.slice(5)}/`;         // the settings that came with "type/b"
// a knob that is being turned, or types being stepped through, is one step: what is being turned, or "" for a switch, a move, a name (each its own step)
function turning(d) {
  const keys = [...d.keys()], types = keys.filter((k) => k.startsWith("type/"));
  if (!keys.every((k) => /^(p\/|type\/|valveDrive|valveLevel|patchVolume)/.test(k))) return "";
  return keys.filter((k) => !types.some((t) => k.startsWith(rowOf(t)))).join();
}
export class History {
  constructor(limit = 100, ms = 1000) { this.limit = limit; this.ms = ms; this.clear(); }
  clear() { this.undo = []; this.redo = []; this.open = false; }
  add(d, scene, now) {
    const top = this.undo[this.undo.length - 1], kind = turning(d);
    this.redo = [];
    if (this.open && top && kind && top.kind === kind && top.scene === scene && now - top.at < this.ms) {
      for (const [k, [a, b]] of d) top.d.set(k, [top.d.has(k) ? top.d.get(k)[0] : a, b]);
      top.at = now;
      if ([...top.d.values()].every(([a, b]) => same(a, b))) { this.undo.pop(); this.open = false; }      // turned back to where it was
      return;
    }
    this.undo.push({ d, scene, kind, at: now });
    if (this.undo.length > this.limit) this.undo.shift();
    this.open = true;
  }
  // the next step back (dir -1) or forward (1), moved to the other pile
  take(dir) {
    const from = dir < 0 ? this.undo : this.redo, e = from.pop();
    if (e) (dir < 0 ? this.redo : this.undo).push(e);
    this.open = false;
    return e;
  }
}
// the step in words. param(b, k, before, after): how a block's setting is said
export function describe(e, cat, param = (b, k, a, z) => `${cat.blocks[b].label} ${k} ${a} → ${z}`) {
  const keys = [...e.d.keys()], types = keys.filter((k) => k.startsWith("type/"));
  const B = (k) => cat.blocks[+k.split("/")[1]], T = (o) => o.title || o.name;      // (the page's names; the pedal's without them)
  if (types.length === 1 && keys.every((k) => k === types[0] || k.startsWith(rowOf(types[0])))) {
    const [a, b] = e.d.get(types[0]);
    return `${T(B(types[0]))} ${T(B(types[0]).types[a] || { name: "type" })} → ${T(B(types[0]).types[b] || { name: "type" })}`;
  }
  if (e.d.has("routing") && keys.every((k) => k === "routing" || k === "order")) return "parallel paths";
  if (keys.length > 1) return `${keys.length} settings`;
  const k = keys[0], [a, b] = e.d.get(k), at = k.split("/").slice(1).map(Number);
  if (k.startsWith("on/")) return `${T(B(k))} ${b ? "on" : "off"}`;
  if (k.startsWith("p/")) return param(at[0], at[1], a, b);
  if (k === "name") return `name ${pretty(a)} → ${pretty(b)}`;
  return { order: "block order", valveOn: `Valve ${b ? "on" : "off"}`, valveDrive: "Valve Drive", valveLevel: "Valve Level", patchVolume: "patch volume" }[k];
}

// ---- on the page ----
const hist = new History();
let last = null, applying = false;                     // last: { key, scene, preset } as last seen; applying: a step is on its way to the pedal
let queue = Promise.resolve();
const contextKey = () => `${app.st.slot}/${app.st.scenes?.start ? app.st.scenes.count : 0}`;
const shown = () => ({ blocks: app.cat.blocks.map((B) => ({ name: B.title, types: B.types.map((t) => ({ name: t.title })) })) });   // the names as the page shows them
const words = (e) => `${describe(e, shown(), (b, k, a, z) => {
  const t = app.st.preset.type[b], q = blk(b).types[t]?.params[k];
  return `${blk(b).title} ${q ? q.title.toLowerCase() : "setting"} ${valueText(b, t, k, a)} → ${valueText(b, t, k, z)}`;
})}${app.st.scenes?.start ? ` (scene ${"ABCD"[e.scene]})` : ""}`;

function render() {
  for (const [id, list, what, keys] of [["undo", hist.undo, "Undo", "Ctrl or ⌘ + Z"], ["redo", hist.redo, "Redo", "Ctrl or ⌘ + Shift + Z"]]) {
    const e = list[list.length - 1], el = $(id);
    el.disabled = !e || comparing() || app.conn !== "ready";
    el.title = e && app.st && app.cat ? `${what}: ${words(e)} (${keys})` : `Nothing to ${what.toLowerCase()}`;
  }
}
function look() { last = { key: contextKey(), scene: app.st.scenes?.active || 0, preset: clonePreset(app.st.preset) }; }
function seen(o = {}) {
  if (!app.st || applying || comparing()) return;
  const scene = app.st.scenes?.active || 0;
  if (!last || o.reset || contextKey() !== last.key) hist.clear();
  else if (scene === last.scene) {
    const d = soundDiff(last.preset, app.st.preset);
    if (d.size) hist.add(d, scene, Date.now());
  }
  look();
  render();
}
async function send(d, i) {
  const ed = app.ed, has = (p) => [...d].filter(([k]) => k.startsWith(p)).map(([k, v]) => [k.split("/").slice(1).map(Number), v[i]]);
  for (const [[b], v] of has("type/")) await ed.setType(b, v);             // first: it brings the type's own settings, which the row then replaces
  for (const [[b, k], v] of has("p/")) await ed.setParam(b, k, v);
  for (const [[b], v] of has("on/")) await ed.setOn(b, v);
  const one = (k) => d.get(k)[i];
  if (d.has("routing")) {                                // with the order, at once: the paths are places in it
    const q = (await ed.state()).preset, [rtSplit, rtMerge, rtGa, rtGb, rtB] = one("routing");
    if (await ed.put({ ...q, order: d.has("order") ? one("order") : q.order, rtSplit, rtMerge, rtGa, rtGb, rtB })) throw new Error("the pedal did not accept the paths");
  } else if (d.has("order")) await ed.order(one("order"));
  if (d.has("valveOn")) await ed.setOn(VALVE, one("valveOn"));
  if (d.has("valveDrive")) await ed.setParam(VALVE, 0, one("valveDrive"));
  if (d.has("valveLevel")) await ed.setParam(VALVE, 1, one("valveLevel"));
  if (d.has("patchVolume")) await ed.setParam(PATCH, 0, one("patchVolume"));
  if (d.has("name")) await ed.name(one("name"));
}
async function step(dir) {
  if (comparing() || !app.ed || !app.st) return;
  await flushed();                                     // an edit still on its way to the pedal is a step of its own first
  const e = hist.take(dir);
  if (!e) return;
  const said = `${dir < 0 ? "Undone" : "Redone"}: ${words(e)}`;
  applying = true;
  try {
    if (app.st.scenes?.start && e.scene !== app.st.scenes.active) await app.ed.scene(2, e.scene);
    await send(e.d, dir < 0 ? 0 : 1);
    app.st = await app.ed.state();
    look();
    emit("state", {});
  } finally { applying = false; }
  const keys = [...e.d.keys()], block = keys.map((k) => /^(?:type|p|on)\/(\d+)/.exec(k)).find(Boolean);
  if (block) { if (+block[1] !== app.focus) setFocus(+block[1]); }
  $("histsaid").textContent = said;
}
// one at a time, in the order they were asked for
export function stepHistory(dir) { queue = queue.then(() => act(() => step(dir))).then(render); return queue; }
export function initHistory() {
  on("state", seen);
  on("compare", render);
  on("conn", () => { if (app.conn !== "ready") { hist.clear(); last = null; } render(); });
  $("undo").onclick = () => stepHistory(-1);
  $("redo").onclick = () => stepHistory(1);
}

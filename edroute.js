// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket web editor: parallel routing (protocol 22, WP D5). The chain splits after one block and merges before another; between them each block runs on branch A
// or B, and the two outputs add at their levels. The rules are the pedal's (px_routing_ok): the gate comes before the split, split < merge <= 10.
import { app, $, h, on, emit, act, say } from "./edcore.js";
import { branchOf, routingProblem, routingOn, routingOff, routeCost, levelText, UNITY } from "./pxroute.js";
import { comparing } from "./edpresets.js";

async function apply(changes) {
  if (comparing()) return;
  await act(async () => {
    const q = { ...app.st.preset, ...changes };
    const bad = routingProblem(q);
    if (bad) { say(bad, "err"); return; }
    if (await app.ed.put(q) !== 0) { say("The pedal did not accept that routing.", "err"); }
    app.st = await app.ed.state();
    emit("state", {});
  });
}
const title = (b) => app.cat.blocks[b].title;

// the badges on the chain: which branch each tile is on, and where the split and the merge are
export { branchOf, routingProblem, routingOn, routingOff, routeCost, levelText };
export function badgeTiles() {
  const p = app.st?.preset, box = $("tiles");
  if (!p || !box) return;
  for (const t of box.children) {
    const w = p.rtSplit ? branchOf(p, +t.dataset.b) : null, pos = p.order.indexOf(+t.dataset.b);
    t.classList.toggle("rt-a", w === "A"); t.classList.toggle("rt-b", w === "B");
    t.classList.toggle("rt-split", !!p.rtSplit && pos === p.rtSplit - 1); t.classList.toggle("rt-merge", !!p.rtSplit && pos === p.rtMerge);
    t.querySelector(":scope > .rtb")?.remove();
    t.classList.toggle("rt-here", w === "A" || w === "B");
    if (w === "A" || w === "B") t.append(h("i", { class: "rtb", text: w, title: `On branch ${w}` }));
  }
}

// the layout of the last time routing was on, kept per slot: switching it on again brings it back
const KEY = () => `yafx.routing.${app.st?.slot}`;
const mem = new Map();
function remember(p) {
  const v = { rtSplit: p.rtSplit, rtMerge: p.rtMerge, rtB: p.rtB, rtGa: p.rtGa, rtGb: p.rtGb };
  mem.set(KEY(), v);
  try { localStorage.setItem(KEY(), JSON.stringify(v)); } catch (_) { /* private mode */ }
}
function recall(p) {
  let v = mem.get(KEY());
  if (!v) { try { v = JSON.parse(localStorage.getItem(KEY())); } catch (_) { v = null; } }
  if (!v || !(v.rtSplit > 0) || routingProblem({ ...p, ...v })) return null;
  return { rtSplit: v.rtSplit, rtMerge: v.rtMerge, rtB: v.rtB | 0, rtGa: v.rtGa, rtGb: v.rtGb };
}
const paint = (r) => r.style.setProperty("--p", `${+r.value}%`);

let lastSig = "";
export function renderRoute() {
  const box = $("routing");
  if (!box) return;
  const p = app.st?.preset;
  const can = !!(app.ed && app.ed.info.proto >= 22 && p && p.rtSplit !== undefined);
  box.hidden = !can;
  if (!can) return;
  // the pedal pushes its state often: rebuild only when something this panel shows has changed, and never under a slider being dragged
  const sig = JSON.stringify([p.rtSplit, p.rtMerge, p.rtGa, p.rtGb, p.rtB, p.order, p.on, p.type, comparing(), app.cat.blocks.length]);
  if (sig === lastSig && box.childElementCount) return;
  if (box.contains(document.activeElement) && document.activeElement.type === "range" && box.childElementCount) return;
  lastSig = sig;
  box.textContent = "";
  const on_ = !!p.rtSplit;
  if (on_) remember(p);
  const sw = h("button", { type: "button", class: "switch", role: "switch", "aria-checked": on_ ? "true" : "false", "aria-label": "Parallel routing", id: "rton", disabled: comparing(),
    onclick: () => {
      if (on_) return apply(routingOff());
      const r = recall(p) || routingOn(p);
      if (!r) say("Move the gate earlier in the chain first: the split goes after it.", "err"); else apply(r);
    } }, h("i"), h("span", { text: on_ ? "On" : "Off" }));
  box.append(h("div", { class: "pset-head" }, h("h3", { text: "Parallel routing" }), sw));
  if (!on_) { box.append(h("p", { class: "rt-note", text: "Two paths from the same guitar, mixed again. Switch it on, then drag effects between the paths in the chain." })); return; }

  const c = routeCost(p, app.cat.blocks);
  const lane = (name, key, costKey) => {
    const running = p.order.filter((b) => branchOf(p, b) === name && p.on[b]).length;
    const other = name === "A" ? "B" : "A", silent = running === 0 && p.order.some((x) => p.on[x] && branchOf(p, x) === other);
    const out = h("output", { for: `rtl${name}`, text: levelText(p[key]) });
    const r = h("input", { type: "range", id: `rtl${name}`, min: 0, max: 100, step: 1, value: p[key], "aria-label": `Path ${name} level`, disabled: comparing(),
      oninput: () => { out.textContent = levelText(+r.value); paint(r); }, onchange: () => apply({ [key]: +r.value }) });
    return h("div", { class: "valve-param rt-lane", "data-lane": name }, h("label", { for: `rtl${name}`, text: `Path ${name} · ${running === 0 ? (silent ? "silent" : "empty") : `${Math.round(c[costKey])}% DSP`}` }), out, r);
  };
  box.append(lane("A", "rtGa", "A"), lane("B", "rtGb", "B"));
  box.querySelectorAll('input[type="range"]').forEach(paint);
  const total = c.pre + c.A + c.B + c.post;
  box.append(h("p", { class: "rt-note", text: `Drag an effect between the paths; drag SPLIT and MERGE to change where they start and end. A path with nothing switched on is silent. Both run on the pedal: about ${Math.round(total)}% DSP in all.` }));
}

export function initRoute() {
  on("state", () => { if (app.st) { renderRoute(); badgeTiles(); } });
  on("compare", () => { renderRoute(); badgeTiles(); });
}

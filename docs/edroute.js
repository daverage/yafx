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
  const on_ = !!p.rtSplit, n = p.order.length, gate = p.order.indexOf(0);
  const sw = h("button", { type: "button", class: "switch", role: "switch", "aria-checked": on_ ? "true" : "false", "aria-label": "Parallel routing", id: "rton", disabled: comparing(),
    onclick: () => {
      if (on_) return apply(routingOff());
      const r = routingOn(p);
      if (!r) say("Move the gate earlier in the chain first: the split goes after it.", "err"); else apply(r);
    } }, h("i"), h("span", { text: on_ ? "On" : "Off" }));
  const head = h("div", { class: "rt-head" }, h("b", { text: "Parallel routing" }), sw);
  box.append(head);
  if (!on_) { head.append(h("span", { class: "rt-note", text: "Two paths from the same guitar, mixed again: put some effects on A and others on B." })); return; }

  const sel = (id, label, options, value, change) => {
    const s = h("select", { id, "aria-label": label, onchange: () => change(+s.value) }, options.map(([v, text]) => h("option", { value: v, text })));
    s.value = value;
    return h("label", { class: "rt-sel" }, label, s);
  };
  const splits = [], merges = [];
  for (let k = gate + 1; k < p.rtMerge; k++) splits.push([k, `after ${title(p.order[k - 1])}`]);
  for (let m = p.rtSplit + 1; m <= n; m++) merges.push([m, m < n ? `before ${title(p.order[m])}` : "end of the chain"]);
  head.append(sel("rtsplit", "Split", splits, p.rtSplit, (v) => apply({ rtSplit: v })), sel("rtmerge", "Merge", merges, p.rtMerge, (v) => apply({ rtMerge: v })));

  const c = routeCost(p, app.cat.blocks);
  const lane = (name, key, costKey) => {
    const blocks = p.order.filter((b) => branchOf(p, b) === name);
    const running = blocks.filter((b) => p.on[b]).length;
    const out = h("output", { for: `rtl${name}`, text: levelText(p[key]) });
    const r = h("input", { type: "range", id: `rtl${name}`, min: 0, max: 100, step: 1, value: p[key], "aria-label": `Branch ${name} level`, disabled: comparing(),
      oninput: () => { out.textContent = levelText(+r.value); }, onchange: () => apply({ [key]: +r.value }) });
    const chips = blocks.map((b) => h("button", { type: "button", class: `rt-chip${p.on[b] ? " on" : ""}`, "data-b": b, style: `--c:${app.cat.blocks[b].color}`, disabled: comparing(),
      title: `${title(b)}: click to move it to branch ${name === "A" ? "B" : "A"}`, "aria-label": `${title(b)}, ${p.on[b] ? "on" : "off"}, on branch ${name}: move to branch ${name === "A" ? "B" : "A"}`,
      onclick: () => apply({ rtB: name === "A" ? p.rtB | 1 << b : p.rtB & ~(1 << b) }) }, app.cat.blocks[b].label));
    const other = name === "A" ? "B" : "A", silent = running === 0 && p.order.some((x) => p.on[x] && branchOf(p, x) === other);
    return h("div", { class: "rt-lane", "data-lane": name },
      h("b", { class: "rt-name", text: name }),
      h("div", { class: "rt-chips" }, chips.length ? chips : h("span", { class: "rt-note", text: blocks.length === 0 ? "No effects here" : "" })),
      h("span", { class: "rt-state", text: running === 0 ? (silent ? "silent" : "") : `${Math.round(c[costKey])}% DSP` }),
      r, out);
  };
  box.append(lane("A", "rtGa", "A"), lane("B", "rtGb", "B"));
  const total = c.pre + c.A + c.B + c.post;
  box.append(h("p", { class: "rt-note", text: `A branch with no effect switched on is silent. Click an effect to move it between A and B. Both branches run on the pedal: about ${Math.round(total)}% DSP in all.` }));
}

export function initRoute() {
  on("state", () => { if (app.st) { renderRoute(); badgeTiles(); } });
  on("compare", () => { renderRoute(); badgeTiles(); });
}

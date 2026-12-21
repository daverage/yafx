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
    if (w === "A" || w === "B") t.append(h("i", { class: "rtb", text: w, title: `On branch ${w}` }));
  }
}

export function renderRoute() {
  const box = $("routing");
  if (!box) return;
  const p = app.st?.preset;
  const can = !!(app.ed && app.ed.info.proto >= 22 && p && p.rtSplit !== undefined);
  box.hidden = !can;
  if (!can) return;
  box.textContent = "";
  const on_ = !!p.rtSplit, n = p.order.length, gate = p.order.indexOf(0);
  const sw = h("button", { type: "button", class: "switch", role: "switch", "aria-checked": on_ ? "true" : "false", "aria-label": "Parallel routing", id: "rton", disabled: comparing(),
    onclick: () => {
      if (on_) return apply(routingOff());
      const r = routingOn(p);
      if (!r) say("Move the gate earlier in the chain first: the split goes after it.", "err"); else apply(r);
    } }, h("i"), h("span", { text: on_ ? "On" : "Off" }));
  const bar = h("div", { class: "rt-bar" }, h("span", { class: "scene-label", text: "Parallel routing" }), sw);
  box.append(bar);
  if (!on_) { box.append(h("p", { class: "rt-note", text: "Splits the chain in two: some effects on branch A, others on branch B, mixed again after. Keep a clean path next to a drive or a synth." })); return; }

  const sel = (id, label, options, value, change) => {
    const s = h("select", { id, "aria-label": label, onchange: () => change(+s.value) }, options.map(([v, text]) => h("option", { value: v, text })));
    s.value = value;
    return h("label", {}, label + " ", s);
  };
  const splits = [], merges = [];
  for (let s = gate + 1; s < p.rtMerge; s++) splits.push([s, `after ${title(p.order[s - 1])}`]);
  for (let m = p.rtSplit + 1; m <= n; m++) merges.push([m, m < n ? `before ${title(p.order[m])}` : "end of the chain"]);
  bar.append(sel("rtsplit", "Split", splits, p.rtSplit, (v) => apply({ rtSplit: v })), sel("rtmerge", "Merge", merges, p.rtMerge, (v) => apply({ rtMerge: v })));

  const b = app.focus, w = branchOf(p, b);
  const seg = h("div", { class: "seg", role: "group", "aria-label": "Branch of the selected effect" },
    ["A", "B"].map((x) => h("button", { type: "button", "aria-pressed": w === x ? "true" : "false", disabled: w !== "A" && w !== "B" || comparing(), text: x,
      onclick: () => apply({ rtB: x === "B" ? p.rtB | 1 << b : p.rtB & ~(1 << b) }) })));
  box.append(h("div", { class: "rt-row" }, h("span", { class: "scene-label", text: `${title(b)} is` }), seg,
    h("span", { class: "rt-note", text: w === "A" || w === "B" ? "Choose the branch it runs on." : w === "post" ? "after the merge: on the common path" : "before the split: on the common path" })));

  const level = (id, name, key) => {
    const out = h("output", { for: id, text: levelText(p[key]) });
    const r = h("input", { type: "range", id, min: 0, max: 100, step: 1, value: p[key], "aria-label": `Branch ${name} level`, disabled: comparing(),
      oninput: () => { out.textContent = levelText(+r.value); }, onchange: () => apply({ [key]: +r.value }) });
    return h("label", { class: "rt-level" }, `Level ${name}`, r, out);
  };
  box.append(h("div", { class: "rt-row" }, level("rtga", "A", "rtGa"), level("rtgb", "B", "rtGb")));

  const c = routeCost(p, app.cat.blocks), total = c.pre + Math.max(c.A, c.B) * 0 + c.A + c.B + c.post;
  box.append(h("div", { class: "rt-cost", role: "img", "aria-label": `DSP: before the split ${Math.round(c.pre)}%, branch A ${Math.round(c.A)}%, branch B ${Math.round(c.B)}%, after the merge ${Math.round(c.post)}%` },
    h("div", { class: "rt-meter" }, [["pre", "common"], ["A", "a"], ["B", "b"], ["post", "common"]].map(([k, cls]) => h("i", { class: cls, style: `flex:0 0 ${Math.min(100, c[k])}%`, title: `${k}: ${Math.round(c[k])}%` }))),
    h("small", { text: `Before the split ${Math.round(c.pre)}% · A ${Math.round(c.A)}% · B ${Math.round(c.B)}% · after the merge ${Math.round(c.post)}% · about ${Math.round(total)}% in all (both branches run on the pedal)` })));
}

export function initRoute() {
  on("state", () => { if (app.st) { renderRoute(); badgeTiles(); } });
  on("compare", () => { renderRoute(); badgeTiles(); });
}

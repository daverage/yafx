// SPDX-License-Identifier: GPL-3.0-only
// node tools/cost_check.mjs [--seconds N] [--csv FILE]: the editor's estimate (docs/pxcost.js: the idle load plus each switched-on block's table figure) against the load the pedal
// reports for every saved preset (RANKED-UPDATES 35). Each preset is selected (not saved), left to settle, read; the pedal's own slot is selected again at the end.
// Prints one line per preset and the largest errors; with --csv also writes them. Nothing is written to the pedal.
import { writeFileSync } from "node:fs";
globalThis.localStorage ??= { getItem: () => null, setItem: () => {} };
const { Editor } = await import("../docs/pxedit.js");
const { COST, costPct } = await import("../docs/pxcost.js");
const { nodeMidiAccess } = await import("./midi-node.mjs");
const arg = (n, d) => { const i = process.argv.indexOf(n); return i < 0 ? d : process.argv[i + 1]; };
const { COST_MEASURED } = await import("../docs/pxcost.js");
const seconds = Number(arg("--seconds", 4)), IDLE = Number(arg("--idle", COST_MEASURED.idle));
const ed = new Editor(nodeMidiAccess((await import("@julusian/midi")).default));
if (!(await ed.connect())) { console.error("no pedal (close the web editor)"); process.exit(2); }
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const cat = await ed.catalog(), list = await ed.list(), was = (await ed.state()).slot, rows = [];
try {
  for (const p of list) {
    await ed.select(p.slot); await sleep(1200);
    const s = await ed.state(), q = s.preset;
    let load = 0, n = 0, prof = null;
    const end = Date.now() + seconds * 1000;
    while (Date.now() < end) { const g = await ed.ping(); if (!g.shed) { load += g.load; n++; prof = g.prof; } await sleep(250); }
    if (!n) continue;
    load /= n;
    let est = IDLE; const parts = [];
    cat.blocks.forEach((B, b) => { if (q.on[b]) { const c = costPct(B.label, B.types[q.type[b]]?.name); est += c; parts.push(`${B.types[q.type[b]]?.name} ${c}`); } });
    rows.push({ slot: p.slot + 1, name: p.name, load: Math.round(load * 10) / 10, est: Math.round(est * 10) / 10, err: Math.round((est - load) * 10) / 10, parts: parts.join(", ") });
  }
} finally { await ed.select(was).catch(() => {}); }
for (const r of rows) console.log(String(r.slot).padStart(2), r.name.padEnd(14), "measured", String(r.load).padStart(5), "estimate", String(r.est).padStart(5), "error", String(r.err).padStart(5), " ", r.parts);
const bad = [...rows].sort((a, b) => Math.abs(b.err) - Math.abs(a.err)).slice(0, 5);
console.log("largest errors:", bad.map((r) => `#${r.slot} ${r.name} ${r.err > 0 ? "+" : ""}${r.err}`).join(", "));
if (arg("--csv")) writeFileSync(arg("--csv"), "slot,name,measured,estimate,error\n" + rows.map((r) => [r.slot, JSON.stringify(r.name), r.load, r.est, r.err].join(",")).join("\n") + "\n");
process.exit(0);

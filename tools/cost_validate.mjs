// SPDX-License-Identifier: GPL-3.0-only
// How true are the editor's estimates for mixed chains and extreme settings, with a guitar playing? (RANKED-UPDATES 27 / 35)
//   node tools/cost_validate.mjs [--n 60] [--seed 1] [--with AMP] [--out build/cost_validate.json] [--silent]
// A bed of the bundled guitar loops plays into the pedal over USB (reamp mode; --silent: nothing plays). Random presets (2..7 blocks, random types
// and settings, a quarter at 0 or 100) are put on the pedal one by one and the load it reports is compared with the editor's sum: the idle load
// plus each block's figure of docs/pxcost.js, less what the second core takes off (docs/edcost.js relief). Nothing is saved; the patch is put back. Close the web editor first.
import { writeFileSync } from "node:fs";
const arg = (n, d) => { const i = process.argv.indexOf(n); return i < 0 ? d : process.argv[i + 1]; };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const QUICK = process.argv.includes("--quick"), SETTLE = QUICK ? 1250 : 1700, GAP = QUICK ? 110 : 330;   // --quick: the load is the pedal's mean of the last second either way
const N = +arg("--n", 60); let seed = +arg("--seed", 1); const silent = process.argv.includes("--silent"), withB = arg("--with", "").split(",").filter(Boolean);   // --with AMP,CAB: these blocks in every chain
const rnd = () => { seed = (seed * 1664525 + 1013904223) >>> 0; return seed / 4294967296; };
globalThis.localStorage ??= { getItem: () => null, setItem: () => {} };
const { Editor, clonePreset } = await import("../docs/pxedit.js");
const { nodeMidiAccess } = await import("./midi-node.mjs");
const { costPct } = await import("../docs/pxcost.js"), { relief } = await import("../docs/edcost.js");
const ed = new Editor(nodeMidiAccess((await import("@julusian/midi")).default));
if (!await ed.connect()) { console.error("no pedal (close the web editor)"); process.exit(2); }
const cat = await ed.catalog(), was = await ed.state(), patch = was.dirty ? await ed.patchWithScenes() : null;
if (was.scenes?.start) { console.error("the pedal's preset has scenes on: choose one without them first"); process.exit(2); }
let stopBed = async () => {};
async function read() {
  await sleep(SETTLE);
  let load = 0, shed = false, prof = [];
  for (let i = 0; i < 6; i++) { await sleep(GAP); const p = await ed.ping(); if (p.fast) throw new Error("the table is at 360 MHz: set Global → Clock speed to 360 and restart the pedal"); load += p.load / 6; shed ||= p.shed; (p.prof || []).forEach((v, b) => { prof[b] = (prof[b] || 0) + v / 6; }); }
  return { load, shed, prof };
}
const rows = []; let code = 0;
try {
  if (!silent) stopBed = await (await import("./bed.mjs")).startBed(ed);
  const base = clonePreset(was.preset); base.on = base.on.map(() => 0); base.valveOn = false; base.patchVolume = 0; Object.assign(base, { rtSplit: 0, rtMerge: 0, rtB: 0 });   // (one path: NAM costs more beside parallel ones)
  if (await ed.put(base)) throw new Error("PUT refused");
  const idle = (await read()).load; console.log("idle", idle.toFixed(1));
  for (let n = 0; n < N; n++) {
    const p = clonePreset(base), nb = cat.blocks.length, k = 2 + Math.floor(rnd() * 6), pick = new Set();
    for (const l of withB) pick.add(cat.blocks.findIndex((B) => B.label === l));
    while (pick.size < k) pick.add(Math.floor(rnd() * nb));
    for (const b of pick) {
      const live = cat.blocks[b].types.map((t, i) => (t.name && t.name !== "FROZEN" ? i : -1)).filter((i) => i >= 0), t = live[Math.floor(rnd() * live.length)];
      p.on[b] = 1; p.type[b] = t;
      p.p[b] = p.p[b].map(() => (rnd() < 0.25 ? (rnd() < 0.5 ? 0 : 100) : Math.round(rnd() * 100)));
    }
    if (await ed.put(p)) { console.log("PUT refused, skipped"); continue; }
    const r = await read(), parts = [...pick].map((b) => ({ b, label: cat.blocks[b].label, type: cat.blocks[b].types[p.type[b]].name, table: costPct(cat.blocks[b].label, cat.blocks[b].types[p.type[b]].name), live: r.prof[b] || 0 }));
    const pred = idle + parts.reduce((s, x) => s + x.table, 0) - relief(cat.blocks, p, (b) => parts.find((x) => x.b === b)?.table || 0);   // (what the second core takes off: as the editor)
    rows.push({ pred, load: r.load, err: pred - r.load, shed: r.shed, order: p.order, parts });
    console.log(String(n + 1).padStart(3), "pred", pred.toFixed(0).padStart(3), "load", r.load.toFixed(0).padStart(3), "err", (pred - r.load).toFixed(0).padStart(4), r.shed ? "SHED" : "", parts.map((x) => x.label + ":" + x.type + " " + x.table).join(", "));
  }
  writeFileSync(arg("--out", "build/cost_validate.json"), JSON.stringify({ idle, silent, rows }, null, 1));
} catch (e) { console.error(e.message); code = 1; }
finally {
  await stopBed(); await ed.select(was.slot); if (patch) await ed.put(patch, true);
  console.log("pedal restored"); process.exit(code);
}

// SPDX-License-Identifier: GPL-3.0-only
// The cheapest and dearest setting of each effect type that costs 5 % or more, read over USB MIDI (close the web editor first).
//   node tools/cost_ranges.mjs --out build/cost_ranges.json
// Each type plays alone with every setting at its default, then one setting at a time at 0 and at 100. Nothing is saved; the patch is put back.
import { writeFileSync } from "node:fs";
const arg = (n) => { const i = process.argv.indexOf(n); return i < 0 ? null : process.argv[i + 1]; };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const QUICK = process.argv.includes("--quick"), SETTLE = QUICK ? 1250 : 1500, GAP = QUICK ? 110 : 330;   // --quick: the load is the pedal's mean of the last second either way
const out = arg("--out") || "build/cost_ranges.json", only = arg("--only")?.split(",");   // --only PIT:POLY,SYN:MONO: just the types whose "BLOCK:TYPE" contains one of these
globalThis.localStorage ??= { getItem: () => null, setItem: () => {} };
const { Editor, clonePreset } = await import("../docs/pxedit.js");
const { nodeMidiAccess } = await import("./midi-node.mjs");
const { COST } = await import("../docs/pxcost.js");
const ed = new Editor(nodeMidiAccess((await import("@julusian/midi")).default));
const info = await ed.connect();
if (!info) { console.error("no pedal (close the web editor)"); process.exit(2); }
const stopBed = process.argv.includes("--silent") ? async () => {} : await (await import("./bed.mjs")).startBed(ed);
const cat = await ed.catalog(), was = await ed.state(), patch = was.dirty ? await ed.patchWithScenes() : null;
if (was.scenes?.start) { console.error("the pedal's preset has scenes on: choose one without them first"); process.exit(2); }
let code = 0;
async function read(b) {
  await sleep(SETTLE);
  let load = 0, share = 0;
  for (let i = 0; i < 5; i++) { await sleep(GAP); const p = await ed.ping(); if (p.fast) throw new Error("the table is at 360 MHz: set Global → Clock speed to 360 and restart the pedal"); load += p.load / 5; share += ((p.prof || [])[b] || 0) / 5; }
  return { load, share };
}
try {
  const base = clonePreset(was.preset);
  base.on = base.on.map(() => 0); base.valveOn = false; base.patchVolume = 0; Object.assign(base, { rtSplit: 0, rtMerge: 0, rtB: 0 });   // (one path: NAM costs more beside parallel ones)
  if (await ed.put(base)) throw new Error("PUT refused");
  const idle = (await read(0)).load, types = [];
  for (let b = 0; b < cat.blocks.length; b++) {
    const B = cat.blocks[b];
    for (let t = 0; t < B.types.length; t++) {
      const T = B.types[t];
      if (T.name === "FROZEN") continue;                        // (without its numbers it is no amp)
      if (!T.name || (COST[B.label + ":" + T.name] || 0) < 5) continue;
      if (only && !only.some((s) => `${B.label}:${T.name}`.includes(s))) continue;
      await ed.setType(b, t); await ed.setOn(b, true);
      const dflt = await read(b), cost = (r) => Math.max(0, r.load - idle, r.share);
      let min = cost(dflt), max = min, lo = null, hi = null;
      for (let k = 0; k < T.params.length; k++) for (const v of [0, 100]) {
        await ed.set(b, 0, k, v);
        const c = cost(await read(b));
        if (c < min) { min = c; lo = T.params[k].name + "=" + v; }
        if (c > max) { max = c; hi = T.params[k].name + "=" + v; }
        await ed.setType(b, t);                           // back to the defaults
        await ed.setOn(b, true);
      }
      types.push({ block: B.label, type: T.name, dflt: cost(dflt), min, max, lo, hi });
      console.log((B.label + ":" + T.name).padEnd(28), cost(dflt).toFixed(1), "min", min.toFixed(1), lo || "", "max", max.toFixed(1), hi || "");
    }
    await ed.setOn(b, false);
  }
  writeFileSync(out, JSON.stringify({ date: new Date().toISOString().slice(0, 10), identity: info.identity, idle, types }, null, 1));
} catch (e) { console.error(e.message); code = 1; }
finally {
  await stopBed(); await ed.select(was.slot); if (patch) await ed.put(patch, true); console.log("pedal restored"); }
process.exit(code);

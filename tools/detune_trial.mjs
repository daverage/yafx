// SPDX-License-Identifier: GPL-3.0-only
// node tools/detune_trial.mjs: DSP block time (the timing histogram, tools/timing.mjs) of DETUNE alone and with an ENSEMBLE synth and the ACOUSTIC SIM, on the pedal
// (RANKED-UPDATES 28). The pedal's patch is put back at the end; nothing is saved.

globalThis.localStorage ??= { getItem: () => null, setItem: () => {} };
const { Editor, clonePreset } = await import("../docs/pxedit.js");
const { nodeMidiAccess } = await import("./midi-node.mjs");
const ed = new Editor(nodeMidiAccess((await import("@julusian/midi")).default));
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const info = await ed.connect(); if (!info) { console.error("no pedal"); process.exit(2); }
const cat = await ed.catalog(), was = await ed.state(), patch = was.dirty ? await ed.patchWithScenes() : null;
const bi = (l) => cat.blocks.findIndex((b) => b.label === l), ti = (b, n) => cat.blocks[b].types.findIndex((t) => t.name === n);
async function measure(tag, secs) {
  const a = await ed.ping(true); const end = Date.now() + secs * 1000;
  while (Date.now() < end) { await ed.ping(); await sleep(50); }
  const b = await ed.ping(true), t = b.timing;
  return tag + ": p50 " + t.p50 + " p99 " + t.p99 + " p99.9 " + t.p999 + " max " + t.max + " late " + ((b.xrun - a.xrun) & 0x3fff) + " load " + b.load + " cores " + (b.c1 ? 2 : 1) + " shed " + (b.shed ? 1 : 0);
}
const out = [];
try {
  const base = clonePreset(was.preset); base.on = base.on.map(() => 0); base.valveOn = false; base.patchVolume = 50;
  if (await ed.put(base)) throw new Error("PUT refused");
  const P = bi("PIT"), D = ti(P, "DETUNE"); await ed.setType(P, D); await ed.setOn(P, true); await sleep(1500);
  out.push(await measure("DETUNE alone", 12));
  const S = bi("SYN"), E = ti(S, "ENSEMBLE"); await ed.setType(S, E); await ed.setOn(S, true); await sleep(1500);
  out.push(await measure("DETUNE + ENSEMBLE", 12));
  const F = bi("SFX"), A = ti(F, "ACOUSTIC SIM"); await ed.setType(F, A); await ed.setOn(F, true); await sleep(1500);
  out.push(await measure("DETUNE + ENSEMBLE + ACOUSTIC SIM", 12));
} finally { if (patch) await ed.put(patch).catch(() => {}); else await ed.select(was.slot).catch(() => {}); }
console.log(out.join("\n")); process.exit(0);

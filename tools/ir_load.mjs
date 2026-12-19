// SPDX-License-Identifier: GPL-3.0-only
// node tools/ir_load.mjs [--seconds N]: the DSP load and block time with the PA cabinet IR off and on (the IR runs on the chip's FFT unit when it works, in C when not): a check
// that the unit still works after a change to the cache or the memory map. The global setting is put back.
globalThis.localStorage ??= { getItem: () => null, setItem: () => {} };
const { Editor } = await import("../docs/pxedit.js");
const { nodeMidiAccess } = await import("./midi-node.mjs");
const i = process.argv.indexOf("--seconds"), seconds = i < 0 ? 10 : Number(process.argv[i + 1]);
const ed = new Editor(nodeMidiAccess((await import("@julusian/midi")).default));
if (!(await ed.connect())) { console.error("no pedal"); process.exit(2); }
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const g0 = await ed.global();
async function run(ir) {
  await ed.global({ ...g0, ir }); await sleep(2500); await ed.ping(true);
  const end = Date.now() + seconds * 1000; while (Date.now() < end) { await ed.ping(); await sleep(100); }
  const p = await ed.ping(true);
  return `IR ${ir ? "on " : "off"}: load ${p.load} %, DSP block p50/p99.9/max ${p.timing.p50}/${p.timing.p999}/${p.timing.max} %, late ${p.xrun}`;
}
try { console.log(await run(false)); console.log(await run(true)); } finally { await ed.global(g0).catch(() => {}); }
process.exit(0);

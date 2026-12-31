// SPDX-License-Identifier: GPL-3.0-only
// The browser's freeze (docs/pxfreezerun.js) in Node, to time and judge it: web_freeze.mjs CHAINS.json OUT.json [workers] ([{ name, chain, rows, valve, stages }])
import { Worker, isMainThread, parentPort } from "node:worker_threads";
import { readFileSync, writeFileSync } from "node:fs";
const D = new URL("../../docs/", import.meta.url);
if (!isMainThread) { const { work } = await import(new URL("pxfreezeworker.js", D)); parentPort.on("message", async (m) => parentPort.postMessage(await work(m))); }
else {
  const { freeze } = await import(new URL("pxfreezerun.js", D)), { readDi } = await import(new URL("pxnam.js", D)), out = [];
  const makeWorker = () => { const w = new Worker(new URL(import.meta.url)), o = { post: (m) => w.postMessage(m), end: () => w.terminate() }; w.on("message", (m) => o.onmessage(m)); w.on("error", (e) => o.onfail(e)); return o; };
  const wasm = readFileSync(new URL("pxfreeze.wasm", D)), b = readFileSync(new URL("freeze_di.wav", D)), audio = readDi(b.buffer.slice(b.byteOffset, b.byteOffset + b.length));
  for (const c of JSON.parse(readFileSync(process.argv[2]))) {
    const t = performance.now(), r = await freeze({ chain: c, wasm, audio, makeWorker, workers: +process.argv[4] || 14 });
    console.log(`${c.name}: ${((performance.now() - t) / 1000).toFixed(0)} s; ` + r.tries.map((f) => `${f.part} EQ ${f.eq.toFixed(2)} loud ${f.loud.toFixed(2)} dyn ${f.dyn.toFixed(2)}`).join(" | "));
    out.push({ chain: c.chain, name: c.name, stages: r.stages, values: r.values }); writeFileSync(process.argv[3], JSON.stringify(out));
  }
}

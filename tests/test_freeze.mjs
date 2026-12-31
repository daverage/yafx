// SPDX-License-Identifier: GPL-3.0-only
// The editor's freeze without a page: its engine (docs/pxfreeze.wasm) is built from these sources, the solver closes in on a known amp, and the
// blocks that go in are the right ones. The whole of it, in a browser: tests/browser/test_freeze_page.mjs.
import { readFileSync, readdirSync } from "node:fs";
import { createHash } from "node:crypto";
import { freezeEngine } from "../docs/pxfreeze.js";
import { fit, Level, LEVELS } from "../docs/pxfreezefit.js";
import { PARTS } from "../docs/pxfreezerun.js";
import { readDi } from "../docs/pxnam.js";
let bad = 0; const ok = (c, t) => { console.log(`${t.padEnd(110)} ${c ? "ok" : "FAIL"}`); if (!c) bad++; };
const read = (p) => readFileSync(new URL("../" + p, import.meta.url)), hash = createHash("sha256");
for (const p of ["engine/px_freeze_wasm.c", "tests/fit/freezelib.c", "engine/px_dsp.c", "firmware/px_math.c", ...readdirSync(new URL("../engine", import.meta.url)).filter((f) => f.endsWith(".h")).sort().map((f) => "engine/" + f)]) hash.update(read(p));
ok(hash.digest("hex") === read("tools/freeze/pxfreeze.wasm.sources").toString().trim(), "the freeze's engine is built from these sources (else: node tools/op.mjs wasm)");
const b = read("docs/freeze_di.wav"), di = readDi(b.buffer.slice(b.byteOffset, b.byteOffset + b.length)), e = await freezeEngine(read("docs/pxfreeze.wasm"));
ok(Object.values(PARTS).reduce((a, p) => a + p[1], 0) === di.length, "the parts of its audio fill the file");
// the table's own amp through the chain and by its numbers: the same sound
const x = di.slice(0, 1.5 * 44100), rms = (y) => Math.sqrt(y.reduce((a, v) => a + v * v, 0) / y.length), amp = e.find("AMP", "JCM900 A"), row = e.row(amp[1]);
const c = e.chain([[...amp, 50, 50, 50, 50, 50]], -1, x), a = e.amp(row.values, -row.stages, x);
ok(20 * Math.log10(rms(a.map((v, i) => v - c[i])) / rms(c)) < -60, "an amp given by its numbers is the engine's amp");
// KLON into that amp, from the amp alone: the error falls well below where it began
const klon = e.find("DRV", "KLON"), rows = [[...klon, ...e.defaults(...klon)], [...amp, 50, 50, 50, 50, 50]];
const L = LEVELS.map((d) => new Level({ chain: (z) => e.chain(rows, -1, z), amp: e.amp }, x.map((v) => v * 10 ** (d / 20)))), ask = async (m, ...q) => L.map((l) => l[m](...q));
const f = await fit(ask, row, 4, { loud: true });
ok(f.loss < f.loss0 / 4 && f.values.every(Number.isFinite), `the solver closes in on a chain: ${f.loss0.toFixed(1)} -> ${f.loss.toFixed(1)}`);
// which blocks (docs/edfreeze.js reads the page's modules, so only its rule is taken)
const src = read("docs/edfreeze.js").toString(), rule = new Function(`const GOES_IN = ["BST", "DRV", "EQ"]; ${src.match(/export (function whatFreezes[\s\S]*?\n})/)[1]}; return whatFreezes;`)();
const cat = { blocks: ["GT", "BST", "DYN", "DRV", "EQ", "AMP", "CAB"].map((label) => ({ label, types: [{ name: "A" }, { name: "FUZZ FACE" }] })) }, P = (on, o = {}) => ({ on: [0, 1, 2, 3, 4, 5, 6].map((i) => +on.includes(i)), type: [0, 0, 0, 0, 0, 0, 0], order: [0, 1, 2, 3, 4, 5, 6], valveOn: true, ...o });
const is = (p, blocks, valve) => { const r = rule(p, cat); return r.blocks?.join() === blocks.join() && r.valve === valve; };
ok(is(P([0, 1, 3, 4, 5, 6]), [1, 3, 4, 5], true) && is(P([1, 2, 3, 5]), [3, 5], false) && is(P([1, 3, 5], { type: [0, 0, 0, 1, 0, 0, 0] }), [5], false) && is(P([3, 5], { order: [0, 1, 2, 5, 3, 4, 6] }), [5], true) &&
  rule(P([3]), cat).why && rule(P([5], { rtSplit: 2 }), cat).why, "what goes in: up to a live effect or a Fuzz Face, nothing after the amp, no parallel paths");
process.exit(bad ? 1 : 0);

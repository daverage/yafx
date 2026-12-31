// SPDX-License-Identifier: GPL-3.0-only
// The user's NAM captures: a .nam file read, checked and fitted to 44.1 kHz (docs/pxnam.js), and the pedal's network playing it (engine/px_nam.c,
// build/nam_rate_test). The built-in networks stand in for captures made at 48 kHz: what counts is how close the fitted one comes to the network at 48 kHz.
//   node tests/test_nam.mjs [FILE.nam]    a real capture as well (also in float only: nothing is written)
import { readFileSync, writeFileSync } from "node:fs";
import { execFileSync } from "node:child_process";
import { parseNam, retime48, a2Run, tapBack, levelTrim, lufs, readDi, packModel, pack7, crc16, KERNELS, DILATIONS, NW, FACTORY_MODELS, FACTORY_12 } from "../docs/pxnam.js";
import { OLD_MODELS, packOld } from "../docs/pxnamold.js";
let bad = 0; const ok = (c, t) => { console.log(`${t.padEnd(110)} ${c ? "ok" : "FAIL"}`); if (!c) bad++; };
const root = new URL("..", import.meta.url), src = readFileSync(new URL("engine/px_nam_factory.h", root), "utf8");
const names = [...src.match(/PXN_FNAME.*?\{(.*?)\}/s)[1].matchAll(/"([^"]+)"/g)].map((m) => m[1]), fq = src.match(/PXN_FQ\[.*?\{(.*?)\}/s)[1].split(",").map(Number);
const nets = [...src.split("PXN_FW3")[1].split("=")[1].matchAll(/\{([\d,\s]+)\}/g)].map((m, i) => { const b = m[1].split(",").filter((x) => x.trim()).map(Number); return Float32Array.from({ length: NW }, (_, k) => ((b[3 * k] << 8 | b[3 * k + 1] << 16 | b[3 * k + 2] << 24) >> 8) / 2 ** fq[i]); });
const file = (weights, rate, o = {}) => JSON.stringify({ architecture: "SlimmableContainer", metadata: { name: "My Test Amp & Cab", gear_type: o.gear || "amp" }, config: { submodels: [{ max_value: 1, model: { architecture: "WaveNet", sample_rate: rate, weights: [...weights],
  config: { head: null, layers: [{ input_size: 1, condition_size: 1, channels: 3, bottleneck: 3, kernel_sizes: KERNELS, dilations: DILATIONS, head: { out_channels: 1, kernel_size: 16, bias: true }, activation: KERNELS.map(() => ({ type: "LeakyReLU", negative_slope: 0.01 })), layer1x1: { active: true }, ...o.layer }] } } }] } });
const fails = (t, re) => { try { parseNam(t); return false; } catch (e) { return re.test(e.message); } };
ok(FACTORY_MODELS.join() === names.join(), "the built-in models' names are the engine's");
// the eight that were built in up to 0.27.0: files now, for the slots that have their places in MODEL (px_rig.h px_nam_at)
const AT = readFileSync(new URL("engine/px_rig.h", root), "utf8").match(/AT\[PX_NAM_N\] = \{(.*?)\}/)[1].split(",").map(Number), oldFile = (m) => readFileSync(new URL(`docs/nam/${m.file}`, root), "utf8"), old = (n) => parseNam(oldFile(OLD_MODELS.find((m) => m.name === n)));
ok(AT.length === 23 && new Set(AT).size === 23 && FACTORY_12.every((n, m) => (AT[m] >= 0 ? names[AT[m]] === n : OLD_MODELS.some((o) => o.name === n && o.model === m && o.slot === -1 - AT[m]))) && AT.slice(12).every((a, i) => a === -1 - i), "each place of MODEL holds what it held, or the slot of the model that was there; slots 0 to 10 where they were");
ok(OLD_MODELS.length === 8 && OLD_MODELS.every((m) => { const p = parseNam(oldFile(m), m.file), k = packOld(m, oldFile(m)); return p.name === m.name && p.sampleRate === 44100 && !p.hasCab && k.header[24] === 0 && new DataView(k.header.buffer).getInt16(20, true) === Math.round(m.level * 100); }), "the eight files: read, named, at the level they had, not fitted");
const p = parseNam(file(nets[0], 48000, { gear: "amp_cab" }));
ok(p.sampleRate === 48000 && p.hasCab && p.name === "MY TEST AMP" && p.title === "My Test Amp & Cab" && p.weights.length === NW, "a .nam file: the A2-Lite network, its rate, its name, and that it has a cabinet");
ok(!parseNam(file(nets[0], 44100)).hasCab, "one of an amp alone has none");
ok(fails("{", /not JSON/) && fails(file(nets[0], 96000), /96 kHz/) && fails(file(nets[0].slice(1), 48000), /1870 weights/) && fails(file(nets[0], 48000, { layer: { channels: 8, bottleneck: 8 } }), /no A2-Lite part/) &&
  fails(JSON.stringify({ architecture: "LSTM" }), /not an A2 model/), "a file the pedal cannot play is refused with the reason");
ok(tapBack(5, 239, 0) === 1195 && tapBack(5, 239, 1) === 1098 && tapBack(14, 1, 1) === 14, "tap positions: 147/160 of 48 kHz's, dilation 1 as it is");

// a plucked, band-limited signal, worked out at any rate; the 48 kHz output read at the pedal's sample times (a windowed sinc)
const SEC = 1.2, tone = (sr) => Float32Array.from({ length: Math.round(SEC * sr) }, (_, i) => { const t = i / sr; let v = 0; for (const [f, at] of [[110, 0], [164.8, 0.02], [220, 0.4], [82.4, 0.7]]) if (t >= at) for (let k = 1; k <= 12; k++) v += Math.exp(-(t - at) * (2 + k)) * Math.min(1, (t - at) * 400) * Math.sin(2 * Math.PI * f * k * (t - at)) / k; return 0.35 * v; });
const at441 = (y) => Float32Array.from({ length: Math.round(SEC * 44100) }, (_, n) => { const c = n * 160 / 147, i0 = Math.floor(c), fc = 0.9; let v = 0; for (let i = Math.max(0, i0 - 31); i <= Math.min(y.length - 1, i0 + 32); i++) { const d = c - i, w = 0.5 + 0.5 * Math.cos(Math.PI * d / 33); v += y[i] * w * (Math.abs(d) < 1e-9 ? fc : Math.sin(Math.PI * fc * d) / (Math.PI * d)); } return v; });
const lp = (x) => { const y = new Float32Array(x.length); for (let n = 0; n < x.length; n++) { let v = 0; for (let i = Math.max(0, n - 24); i <= Math.min(x.length - 1, n + 24); i++) { const d = n - i; v += x[i] * (0.5 + 0.5 * Math.cos(Math.PI * d / 25)) * (d ? Math.sin(Math.PI * 0.6 * d) / (Math.PI * d) : 0.6); } y[n] = v; } return y; };   // (both sides: up to 13 kHz)
const esr = (a, b) => { let e = 0, s = 0, ma = 0, mb = 0, n = 0; for (let i = 7000; i < a.length - 100; i++) { ma += a[i]; mb += b[i]; n++; } ma /= n; mb /= n; for (let i = 7000; i < a.length - 100; i++) { e += (a[i] - ma - b[i] + mb) ** 2; s += (a[i] - ma) ** 2; } return e / s; };
const x48 = tone(48000), x44 = tone(44100);
const real = process.argv[2] ? [["(file)", parseNam(readFileSync(process.argv[2], "utf8"), process.argv[2]).weights]] : [];
for (const [name, w] of [...["TWIN", "AC15", "MARK IV", "5150"].map((n) => [n, nets[names.indexOf(n)] || old(n).weights]), ...real]) {
  const want = lp(at441(a2Run(w, x48))), f = retime48(w), plain = esr(want, lp(a2Run(w, x44))), fit = esr(want, lp(a2Run(f, x44, 1)));
  ok(fit < 0.01 && fit < plain / 8, `made at 48 kHz, fitted to 44.1: ${name}: error ${(100 * fit).toFixed(3)} % (as it is: ${(100 * plain).toFixed(1)} %)`);
  // the pedal's integers against the float, both timings
  for (const [tm, ww] of [[0, w], [1, f]]) {
    writeFileSync("build/nam_w.f32", new Uint8Array(ww.buffer, ww.byteOffset, NW * 4)); writeFileSync("build/nam_x.f32", new Uint8Array(x44.buffer));
    let out = "", rc = 0; try { out = execFileSync("build/nam_rate_test", ["build/nam_w.f32", String(tm), "build/nam_x.f32", "build/nam_y.f32"], { encoding: "utf8" }); } catch (e) { rc = 1; out = e.stdout; }
    const yb = readFileSync("build/nam_y.f32"), y = new Float32Array(yb.buffer.slice(yb.byteOffset, yb.byteOffset + yb.length)), e = 10 * Math.log10(esr(a2Run(ww, x44, tm).subarray(0, y.length), y));
    ok(!rc && e < -70, `  the pedal's network, timing ${tm}: ${e.toFixed(0)} dB from the float one; ${out.trim()}`);
  }
}
const di = readDi(readFileSync(new URL("docs/nam_di.wav", root)).buffer.slice(0)), f0 = retime48(nets[0]), trim = levelTrim(f0, di, 1), y = a2Run(f0, di, 1).map((v) => v * 10 ** (trim / 20));
ok(Math.abs(lufs(y) + 20) < 0.05, `the level trim brings a capture to -20 LUFS (${trim.toFixed(1)} dB)`);
const { header, weights } = packModel("My amp é", f0, trim, 1), hv = new DataView(header.buffer);
ok(header.length === 28 && weights.length === NW * 4 && hv.getUint16(22, true) === crc16(weights) && header[24] === 1 && pack7([255, 1]).join() === "1,127,1", "packed for a slot: header, CRC, timing");
console.log(bad ? `${bad} FAILED` : "nam test passed"); process.exit(bad ? 1 : 0);

// SPDX-License-Identifier: GPL-3.0-only
// One of the freeze fitter's workers (docs/pxfreezerun.js hands out the jobs). It keeps the chain at each guitar volume it has been asked about.
import { freezeEngine } from "./pxfreeze.js";
import { Level, LEVELS, ltas, BANDS } from "./pxfreezefit.js";
import { SR } from "./pxfreeze.js";

let e, chain, audio, parts, cabRow; const kept = new Map(), held = new Map();
const gain = (x, db) => x.map((v) => v * 10 ** (db / 20));
const original = (x) => { e.valveLevel(chain.valveLevel ?? 24); return e.chain(chain.rows, chain.valve, x); };
const cab = (y) => gain(e.chain([cabRow], -1, gain(y, -40)), 40);           // (quiet, so the engine's limiter stays out of it)
const part = (k) => audio.subarray(parts[k][0], parts[k][0] + parts[k][1]);

function biquad([b0, b1, b2], [, a1, a2], x) {
  const y = new Float64Array(x.length); let p = 0, q = 0;
  for (let i = 0; i < x.length; i++) { const v = x[i], o = b0 * v + p; p = b1 * v - a1 * o + q; q = b2 * v - a2 * o; y[i] = o; }
  return y;
}
// as BS.1770: 0.4 s blocks, the quiet ones left out
export function loud(y) {
  const z = biquad([1, -2, 1], [1, -1.9891696736, 0.9891990357], biquad([1.53084123, -2.6509799952, 1.1690790799], [1, -1.6636551132, 0.7125954281], y)), q = [];
  for (let i = 0; i + 17640 <= z.length; i += 4410) { let s = 0; for (let k = 0; k < 17640; k++) s += z[i + k] ** 2; if (s / 17640 > 1e-9) q.push(s / 17640); }
  const mean = (a) => a.reduce((p, v) => p + v, 0) / a.length, m = mean(q); return 10 * Math.log10(mean(q.filter((v) => v > m * .1)));
}
function level(k, i) {
  const key = `${k}:${i}`;
  if (!kept.has(key)) kept.set(key, new Level({ chain: original, amp: e.amp }, gain(part(k), LEVELS[i])));
  return kept.get(key);
}
const OK = BANDS.slice(1).map((hi, i) => BANDS[i] >= 75 && hi <= 8500);
const jobs = {
  async init(o) { e = await freezeEngine(o.wasm); ({ chain, audio, parts } = o); if (chain.user) e.user(chain.user.weights, chain.user.level, chain.user.timing); cabRow = [...e.find("CAB", "4x12 V30"), 50, 50, 50, 50, 50]; return true; },
  loss: (k, i, tries, n) => level(k, i).loss(tries, n),
  slopes: (k, i, ...a) => level(k, i).slopes(...a),
  // how much louder the fit is than the chain, behind the cabinet
  louder(k, i, f) { const l = level(k, i); l.behind ??= loud(cab(l.ref)); return loud(cab(e.amp(f.values, f.stages, l.x))) - l.behind; },
  // the fits against the chain on playing none has heard: EQ, loudness and dynamics errors (tools/freeze/best.py)
  judge(k, db, fits) {
    const key = `${k}:${db}`;
    if (!held.has(key)) { const x = gain(part(k), db), y = cab(original(x)); held.set(key, { x, y, l: loud(y), L: ltas(y) }); }
    const h = held.get(key);
    return fits.map((f) => {
      const z = cab(e.amp(f.values, f.stages, h.x)), l = loud(z), L = ltas(z), g = 10 ** ((h.l - l) / 20); let s = 0, n = 0;
      OK.forEach((ok, i) => { if (ok) { s += (L[i] - l - h.L[i] + h.l) ** 2; n++; } });
      return { eq: Math.sqrt(s / n), loud: l - h.l, dyn: dynamics(h.y, z, g) };
    });
  },
  // both, to listen to: the same loudness
  listen(k, f) { const x = part(k), a = cab(original(x)), b = cab(e.amp(f.values, f.stages, x)); return { sr: SR, original: a, frozen: gain(b, loud(a) - loud(b)) }; },
  slot: (f) => e.slot(f.values, f.stages),
  row: (t) => e.row(t),
};
const K = Math.tan(Math.PI * 15 / SR), B = K / (1 + K), A = (1 - K) / (1 + K);
function envelope(y, g) { const o = []; let q = 0, was = 0; for (let i = 0; i < y.length; i++) { const v = (y[i] * g) ** 2; q = B * (v + was) + A * q; was = v; if (!(i & 255)) o.push(10 * Math.log10(Math.max(q, 1e-14))); } return o; }
function dynamics(y, z, g) { const a = envelope(y, 1), b = envelope(z, g), top = Math.max(...a) - 50; let s = 0; for (let i = 0; i < a.length; i++) s += (Math.max(a[i], top) - Math.max(b[i], top)) ** 2; return Math.sqrt(s / a.length); }

export async function work({ id, job, args }) {
  try { return { id, result: await jobs[job](...args) }; } catch (err) { return { id, error: err.message || String(err) }; }
}
if (typeof WorkerGlobalScope !== "undefined" && globalThis instanceof WorkerGlobalScope) globalThis.onmessage = async (m) => globalThis.postMessage(await work(m.data));

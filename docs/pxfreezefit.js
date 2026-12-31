// SPDX-License-Identifier: GPL-3.0-only
// The freeze fitter: one amp's 35 numbers moved until it answers like a whole chain, at every guitar volume at once. The same numbers, limits,
// score and steps as tools/freeze/ (fit_chain.py, fit_fast.py, refit.py); tests/test_freeze.mjs holds the two together.
// A Level is the chain at one guitar volume: it renders and scores, in a worker of its own, and hands back only small matrices. fit() is the solver.
import { SR } from "./pxfreeze.js";

export const LEVELS = [-24, -12, 0, 3], NORMAL = 2;         // dB: the guitar's volume; the third sets the loudness
const kinds = ["tight", "bright", "bright_db", "bass", "bass_db", "mid", "midq", "scoop", "treb", "treb_db", "pres", "pres_db", "res", "res_db", "vf", "vdb", "sag", "pw", "out_db"];
export const KIND = [...["g", "bias", "lp", "hp"].flatMap((k) => [k, k, k, k]), ...kinds];
export const LIM = { g: [.03, 60], bias: [-.6, .6], lp: [1000, 21000], hp: [5, 800], tight: [10, 600], bright: [400, 9000], bright_db: [-12, 24], bass: [50, 500], bass_db: [-15, 15],
  mid: [150, 2500], midq: [.2, 2.5], scoop: [-20, 15], treb: [700, 9000], treb_db: [-18, 18], pres: [1500, 12000], pres_db: [-15, 15], res: [40, 300], res_db: [-10, 12], vf: [300, 9000], vdb: [-18, 18],
  sag: [0, 200], pw: [.3, 8], out_db: [-60, 60] };
export const WIDE = { ...LIM, vf: [60, 9000], res_db: [-20, 20], bass: [50, 900], bass_db: [-20, 20], midq: [.2, 5] };
const LOG = new Set(["g", "lp", "hp", "tight", "bright", "bass", "mid", "midq", "treb", "pres", "res", "vf", "pw"]);
const STEP = 2e-3;

// ---- the score ----
const space = (a, b, n) => Array.from({ length: n }, (_, i) => a * (b / a) ** (i / (n - 1)));
export const BANDS = space(60, 14000, 45);
const LTAS_BINS = BANDS.slice(1).map((hi, i) => { const o = []; for (let k = 0; k <= 2048; k++) { const f = k * SR / 4096; if (f >= BANDS[i] && f < hi) o.push(k); } return o; });
const EDGES = (n) => [...new Set(space(3, 700, 60).map((v) => Math.max(1, Math.floor(v * n / 2048 + 1e-9))))];
const TONE = BANDS.slice(1).map((hi) => 2 * (hi <= 260 ? 2 : 1));       // the spectrum counts double, its lows double again

const plans = new Map();
function plan(n) {
  if (plans.has(n)) return plans.get(n);
  const w = new Float64Array(n), c = new Float64Array(n / 2), s = new Float64Array(n / 2), rev = new Uint16Array(n), bits = Math.log2(n);
  for (let i = 0; i < n; i++) { w[i] = .5 - .5 * Math.cos(2 * Math.PI * i / n); let r = 0; for (let b = 0; b < bits; b++) r |= ((i >> b) & 1) << (bits - 1 - b); rev[i] = r; }
  for (let i = 0; i < n / 2; i++) { c[i] = Math.cos(2 * Math.PI * i / n); s[i] = -Math.sin(2 * Math.PI * i / n); }
  const p = { w, c, s, rev, re: new Float64Array(n), im: new Float64Array(n), sum: w.reduce((a, b) => a + b), sq: w.reduce((a, b) => a + b * b, 0) };
  plans.set(n, p); return p;
}
// each half-overlapped frame's power, two frames to a transform: take(frame, power)
function frames(z, n, mean, take) {
  const { w, c, s, rev, re, im } = plan(n), h = n / 2, N = Math.floor((z.length - n) / h) + 1, A = new Float64Array(h + 1), B = new Float64Array(h + 1);
  for (let f = 0; f < N; f += 2) {
    const a = f * h, two = f + 1 < N, b = a + h;
    let ma = 0, mb = 0;
    if (mean) { for (let i = 0; i < n; i++) { ma += z[a + i]; if (two) mb += z[b + i]; } ma /= n; mb /= n; }
    for (let i = 0; i < n; i++) { const r = rev[i]; re[r] = (z[a + i] - ma) * w[i]; im[r] = two ? (z[b + i] - mb) * w[i] : 0; }
    for (let m = 1, st = h; m < n; m <<= 1, st >>= 1)
      for (let j = 0, t = 0; j < m; j++, t += st) {
        const cr = c[t], ci = s[t];
        for (let k = j; k < n; k += 2 * m) { const q = k + m, xr = re[q] * cr - im[q] * ci, xi = re[q] * ci + im[q] * cr; re[q] = re[k] - xr; im[q] = im[k] - xi; re[k] += xr; im[k] += xi; }
      }
    for (let k = 0; k <= h; k++) {
      const q = (n - k) & (n - 1), pr = re[k] + re[q], pi = im[k] - im[q], qr = im[k] + im[q], qi = re[q] - re[k];
      A[k] = (pr * pr + pi * pi) / 4; B[k] = (qr * qr + qi * qi) / 4;
    }
    take(f, A); if (two) take(f + 1, B);
  }
  return N;
}
export function ltas(z) {
  const P = new Float64Array(2049), N = frames(z, 4096, true, (_, p) => { for (let k = 0; k < 2049; k++) P[k] += p[k]; }), g = 2 / (N * SR * plan(4096).sq);
  return LTAS_BINS.map((b) => (b.length ? 10 * Math.log10(b.reduce((a, k) => a + P[k], 0) / b.length * g + 1e-16) : 0));
}
const K15 = Math.tan(Math.PI * 15 / SR), B15 = K15 / (1 + K15), A15 = (1 - K15) / (1 + K15);
function env(z, top) {                                      // the envelope, one value in 256 samples; without a top: the loudest it gets
  const o = new Float64Array(Math.ceil(z.length / 256)); let y = 0, was = 0, max = 1e-14;
  for (let i = 0; i < z.length; i++) { const q = z[i] * z[i]; y = B15 * (q + was) + A15 * y; was = q; if (y > max) max = y; if (!(i & 255)) o[i >> 8] = y; }
  top ??= 10 * Math.log10(max);
  for (let i = 0; i < o.length; i++) o[i] = Math.max(10 * Math.log10(Math.max(o[i], 1e-14)), top - 50);
  return { e: o, top };
}
function spec(z, n, floor) {
  const E = EDGES(n), b = E.length, N = Math.floor((z.length - n) / (n / 2)) + 1, o = new Float32Array(N * b), g = 1 / plan(n).sum ** 2;
  frames(z, n, false, (f, p) => { for (let j = 0, k = E[0]; j < b; j++) { const to = j + 1 < b ? E[j + 1] : n / 2 + 1; let q = 0; for (; k < to; k++) q += p[k]; o[f * b + j] = q * g; } });
  if (!floor) { floor = new Float64Array(b); for (let i = 0; i < o.length; i++) floor[i % b] += o[i] * 1e-4 / N; }
  for (let i = 0; i < o.length; i++) o[i] = Math.log10(o[i] + floor[i % b]);
  return { s: o, floor };
}
const power = (z) => { let q = 0; for (let i = 0; i < z.length; i++) q += z[i] * z[i]; return q; };

export class Level {
  // play: { chain(x), amp(values, stages, x) }; the chain at this volume is worked out once
  constructor(play, x) {
    this.play = play; this.x = x;
    const y = this.ref = play.chain(x), e = env(y);
    this.L = ltas(y); this.E = e.e; this.top = e.top; this.S = [2048, 256].map((n) => spec(y, n)); this.pow = power(y);
    this.size = this.L.length + this.E.length + this.S[0].s.length + this.S[1].s.length;
  }
  residual(v, stages) {
    const y = this.play.amp(v, stages, this.x), r = new Float32Array(this.size); let o = 0;
    const L = ltas(y), kl = 2 / 3 / Math.sqrt(L.length); for (let i = 0; i < L.length; i++) r[o++] = kl * TONE[i] * (L[i] - this.L[i]);
    const e = env(y, this.top).e, ke = 1.5 / 6 / Math.sqrt(e.length); for (let i = 0; i < e.length; i++) r[o++] = ke * (e[i] - this.E[i]);
    [2048, 256].forEach((n, j) => { const s = spec(y, n, this.S[j].floor).s, t = this.S[j].s, k = .7 / Math.sqrt(s.length); for (let i = 0; i < s.length; i++) r[o++] = k * (s[i] - t[i]); });
    for (let i = 0; i < r.length; i++) if (!Number.isFinite(r[i])) r[i] = Number.isNaN(r[i]) || r[i] > 0 ? 10 : -10;
    this.gain = power(y) / this.pow;
    return r;
  }
  // what the solver asks for: losses of some tries, or the normal equations around one
  loss(tries, stages) { return tries.map((v) => { const l = power(this.residual(v, stages)); return { loss: l, gain: this.gain }; }); }
  slopes(v, moved, h, stages) {
    const r = this.residual(v, stages), J = moved.map((m, i) => { const q = this.residual(m, stages); for (let k = 0; k < q.length; k++) q[k] = (q[k] - r[k]) / h[i]; return q; }), K = J.length;
    const A = Array.from({ length: K }, () => new Float64Array(K)), g = new Float64Array(K);
    for (let i = 0; i < K; i++) {
      const a = J[i]; let q = 0; for (let k = 0; k < r.length; k++) q += a[k] * r[k]; g[i] = q;
      for (let j = 0; j <= i; j++) { const b = J[j]; let s = 0; for (let k = 0; k < r.length; k++) s += a[k] * b[k]; A[i][j] = A[j][i] = s; }
    }
    return { A, g };
  }
}

// ---- the solver ----
export function solve(M, y) {                               // elimination with pivots; M and y are used up
  const n = y.length;
  for (let c = 0; c < n; c++) {
    let p = c; for (let r = c + 1; r < n; r++) if (Math.abs(M[r][c]) > Math.abs(M[p][c])) p = r;
    [M[c], M[p]] = [M[p], M[c]]; [y[c], y[p]] = [y[p], y[c]];
    for (let r = c + 1; r < n; r++) { const f = M[r][c] / M[c][c]; if (f) { for (let k = c; k < n; k++) M[r][k] -= f * M[c][k]; y[r] -= f * y[c]; } }
  }
  for (let c = n - 1; c >= 0; c--) { for (let k = c + 1; k < n; k++) y[c] -= M[c][k] * y[k]; y[c] /= M[c][c]; }
  return y;
}
const clip = (u) => Math.min(1 - STEP, Math.max(STEP, u));

// ask(method, ...args): every level's answer, in the order of LEVELS. from: { values, stages, lam? }; returns the same, with its loss
export async function fit(ask, from, steps, { lim = LIM, tol = 2e-3, loud = false, stop = () => false } = {}) {
  const n = from.stages, free = KIND.map((_, i) => i).filter((i) => i >= 16 || i % 4 < n), K = free.length;
  const enc = (k, z) => (LOG.has(k) ? Math.log(z) : z), lo = free.map((i) => enc(KIND[i], lim[KIND[i]][0])), un = free.map((i, j) => enc(KIND[i], lim[KIND[i]][1]) - lo[j]);
  const dec = (u) => { const v = [...from.values]; free.forEach((i, j) => { const z = lo[j] + u[j] * un[j]; v[i] = LOG.has(KIND[i]) ? Math.exp(z) : z; }); return v; };
  let u = free.map((i, j) => { const [a, b] = lim[KIND[i]]; return clip((enc(KIND[i], Math.min(b, Math.max(a, from.values[i]))) - lo[j]) / un[j]); }), lam = from.lam || 1e-2, done = 0, slow = 0;
  const losses = async (us) => { const q = await ask("loss", us.map(dec), n); return us.map((_, i) => ({ loss: q.reduce((a, l) => a + l[i].loss, 0), gain: q[NORMAL][i].gain })); };
  let [at] = await losses([u]);
  if (loud) { u[K - 1] = clip(u[K - 1] - 10 * Math.log10(at.gain + 1e-12) / un[K - 1]); [at] = await losses([u]); }      // start at the right loudness
  let loss = at.loss; const loss0 = loss;
  for (let s = 0; s < steps && slow < 2 && !stop(); s++) {
    const h = u.map((z) => (z > .5 ? -STEP : STEP));
    const q = await ask("slopes", dec(u), h.map((d, i) => dec(u.map((z, j) => (j === i ? z + d : z)))), h, n);
    const A = q[0].A.map((_, i) => Float64Array.from(q[0].A, (_, j) => q.reduce((a, l) => a + l.A[i][j], 0))), g = q[0].g.map((_, i) => q.reduce((a, l) => a + l.g[i], 0));
    const m = u.map((_, i) => i).filter((i) => !((u[i] <= STEP && g[i] > 0) || (u[i] >= 1 - STEP && g[i] < 0)));         // (the others are held by their limits)
    const big = Math.max(...A.map((r) => Math.max(...r)));
    const lams = [.03, .2, 1, 5, 30, 300].map((z) => z * lam), us = lams.map((l) => {
      const d = solve(m.map((i) => Float64Array.from(m, (j) => A[i][j] + (i === j ? l * (A[i][i] + 1e-6 * big) : 0))), m.map((i) => g[i])), w = [...u];
      m.forEach((i, j) => { w[i] = clip(w[i] - d[j]); }); return w;
    });
    const ls = (await losses(us)).map((z) => (Number.isFinite(z.loss) ? z.loss : Infinity)), b = ls.indexOf(Math.min(...ls)); done++;
    if (ls[b] >= loss) { lam = Math.min(lam * 100, 1e4); slow++; continue; }
    slow = 1 - ls[b] / loss < tol ? slow + 1 : 0;
    u = us[b]; loss = ls[b]; lam = Math.min(1e4, Math.max(1e-6, lams[b]));
  }
  return { values: dec(u), stages: n, loss, loss0, lam, steps: done };
}

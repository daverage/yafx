// SPDX-License-Identifier: GPL-3.0-only
// A freeze from start to finish: several attempts at one amp that answers like a chain, each fitted at four guitar volumes, and the one kept that is
// closest on playing none of them has heard. The recipe is a shorter tools/freeze/best.py. The work is done by docs/pxfreezeworker.js.
import { fit, LEVELS, LIM, WIDE } from "./pxfreezefit.js";

// docs/freeze_di.wav, in samples (tools/freeze/web_audio.py writes both)
export const PARTS = { loops: [0, 859950], own: [859950, 1179675], ownShort: [2039625, 264600], loopsShort: [2304225, 264600],
  pick1: [2568825, 220500], pick2: [2789325, 220500], pick3: [3009825, 220500], pick4: [3230325, 176400], pick5: [3406725, 176400] };
const AMPS = [0, 1, 2, 3, 4, 5, 6, 7], VOICE = 30;          // the table amps a fit can start from; where the voice peak is among the numbers
export const POOR = { eq: 1.6, loud: 1.5 };                  // dB: past either, the player is told

// makeWorker() -> { post(message), onmessage, end() }. chain: { rows, valve, valveLevel, stages, user? }. progress(0..1, text)
export async function freeze({ chain, wasm, audio, makeWorker, workers = 6, progress = () => {}, stop = () => false }) {
  const pool = Array.from({ length: workers }, makeWorker), idle = [...pool], queue = [], open = new Map(); let id = 0, dead = null;
  const next = () => { while (idle.length && queue.length) { const w = idle.pop(), q = queue.shift(); open.set(q.m.id, { ...q, w }); w.post(q.m); } };
  const fail = (e) => { dead = e; for (const o of [...open.values(), ...queue]) o.rej(e); open.clear(); queue.length = 0; };
  for (const w of pool) {
    w.onmessage = (m) => { const o = open.get(m.id); if (!o) return; open.delete(m.id); idle.push(o.w); if (m.error) o.rej(new Error(m.error)); else o.res(m.result); next(); };
    w.onfail = (e) => fail(e);
  }
  const run = (job, ...args) => new Promise((res, rej) => { if (dead) { rej(dead); return; } if (stop()) { rej(new Error("cancelled")); return; } queue.push({ m: { id: id++, job, args }, res, rej }); next(); });
  const on = (part) => (job, ...args) => Promise.all(LEVELS.map((_, i) => run(job, part, i, ...args)));
  let did = 0; const say = (share, text) => { did += share; progress(Math.min(1, did), text); };
  try {
    idle.length = 0;                                          // (each gets its own first job)
    await Promise.all(pool.map((w) => new Promise((res, rej) => { const m = { id: id++, job: "init", args: [{ wasm, audio, parts: PARTS, chain }] }; open.set(m.id, { w, res, rej }); w.post(m); })));
    const rows = await Promise.all(AMPS.map((t) => run("row", t))), starts = rows.filter((r) => r.stages === chain.stages);
    const tries = (await Promise.all(["loops", "own"].map(async (part) => {
      const short = await Promise.all(starts.map(async (r) => { const f = await fit(on(`${part}Short`), r, 7, { tol: 3e-3, loud: true, stop }); say(.2 / starts.length, "Trying starting points"); return f; }));
      short.sort((a, b) => a.loss - b.loss);
      const wide = (f) => { const v = [...f.values]; v[VOICE] = 115; v[VOICE + 1] = 2; return { from: { ...f, values: v }, lim: WIDE }; };
      let go = [{ from: short[0], lim: LIM }, ...short.slice(0, 2).map(wide)];
      go = await Promise.all(go.map(async (g) => { const f = await fit(on(part), g.from, 4, { lim: g.lim, stop }); say(.05, "Fitting"); return { from: f, lim: g.lim }; }));
      go.sort((a, b) => a.from.loss - b.from.loss);
      go[0].from = await fit(on(part), go[0].from, 8, { lim: go[0].lim, stop }); say(.1, "Fitting");
      return Promise.all(go.slice(0, 2).map(async ({ from: f }) => { const d = await on(part)("louder", f), v = [...f.values]; v[v.length - 1] -= d.reduce((a, b) => a + b, 0) / d.length; return { ...f, values: v, part }; }));
    }))).flat();
    const held = await Promise.all(["pick1", "pick2", "pick3", "pick4", "pick5"].flatMap((p) => [0, -9, -18].map((db) => run("judge", p, db, tries))));
    tries.forEach((f, i) => {
      const m = (k) => held.reduce((a, q) => a + Math.abs(q[i][k]), 0) / held.length;
      f.eq = m("eq"); f.loud = m("loud"); f.dyn = m("dyn"); f.score = f.eq + .3 * f.loud + .15 * f.dyn;
    });
    tries.sort((a, b) => (Number.isFinite(a.score) ? a.score : 1e9) - (Number.isFinite(b.score) ? b.score : 1e9));
    const best = tries[0], [slot, clip] = await Promise.all([run("slot", best), run("listen", "pick2", best)]);
    say(1, "Done");
    return { ...best, slot, clip, tries, poor: best.eq > POOR.eq || best.loud > POOR.loud };
  } finally { for (const w of pool) w.end(); }
}

export function browserWorker() {
  const w = new Worker(new URL("./pxfreezeworker.js", import.meta.url), { type: "module" }), o = { post: (m) => w.postMessage(m), end: () => w.terminate() };
  w.onmessage = (m) => o.onmessage(m.data); w.onerror = (e) => o.onfail(new Error(e.message || "a worker stopped"));
  return o;
}

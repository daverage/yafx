#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# The freeze fitter, fast: the same amp, clips and score as fit_chain.py (its functions are used as they are), another solver.
#   fit_fast.py CHAIN [--jobs N] [--tag _fast] [--low 3] [--quiet 2]        writes build/freeze/CHAIN<tag>.json, as fit_chain.py does
# Every render goes to one pool: a step's derivatives (one render a number) and then six step lengths at once. The normal equations (about 34 x 34)
# take the place of a decomposition of every residual. All starts get a few steps on short clips, the best go on, and one of each stage count is
# finished on the full clips.
import os
for k in ("VECLIB_MAXIMUM_THREADS", "OMP_NUM_THREADS", "OPENBLAS_NUM_THREADS"):
    os.environ.setdefault(k, "1")                       # (the pool is the parallel part)
import argparse, json, sys, time, warnings
from concurrent.futures import ThreadPoolExecutor
from contextlib import contextmanager
from multiprocessing import get_context, shared_memory
import numpy as np
warnings.filterwarnings("ignore", category=RuntimeWarning)
import fit_chain as f

STEP = 2e-3
W = {}
LOW = f.BANDS[1:] <= 260                                # the bands --low counts more (a residual starts with the spectrum's bands)


def init(name, lengths, low, quiet, levels):
    W["w"] = (low, quiet)
    f.LEVELS = levels; W["n"] = levels.index(0.0)       # the normal playing sets the loudness
    warnings.filterwarnings("ignore", category=RuntimeWarning)
    for s in lengths:
        x = f.at_levels(f.clip(f.FIT, s))
        W[s] = (x, [f.Target(f.chain(name, z)) for z in x])


def render(job):
    s, v, n = job
    x, tg = W[s]
    y = [f.amp(v, n, z) for z in x]
    parts = [g.residual(q) for g, q in zip(tg, y)]
    for p in parts:
        p[:len(LOW)][LOW] *= W["w"][0]
    parts[0] *= W["w"][1]
    r = np.nan_to_num(np.concatenate(parts), nan=10.0, posinf=10.0, neginf=-10.0)
    return r.astype(np.float32), float((y[W["n"]] ** 2).mean() / (tg[W["n"]].ref ** 2).mean())


@contextmanager
def shared(name, rows, size):                           # (the parent makes it and removes it)
    m = shared_memory.SharedMemory(name=name)
    try: yield np.ndarray((rows, size), np.float32, m.buf)
    finally: m.close()


def put(job):
    """a render whose residual stays in shared memory: a pipe to the parent was the bottleneck"""
    fn, q, name, slot, size = job
    r, gain = fn(q)
    with shared(name, slot + 1, size) as M: M[slot] = r; del M
    return float(r.astype(float) @ r), gain


def gram(job):
    """a stretch's part of J J' and J r, in double precision: in single J J' is 0.2 % off, enough to spoil a step"""
    name, rows, size, slot, h, a, b = job
    with shared(name, rows, size) as M: r = M[slot, a:b].copy(); J = (M[:len(h), a:b] - r).astype(float) / h[:, None]; del M
    return J @ J.T, J @ r.astype(float)


class Fit:
    def __init__(self, pool, t):
        self.pool, self.t, self.lam = pool, t, 1e-2
        self.v, n = f.row(t)
        self.n = max(2, n)
        self.free = [i for i, _ in enumerate(f.NAMES) if i >= 16 or i % 4 < self.n]
        self.F = [f.kind(f.NAMES[i]) for i in self.free]
        enc = lambda k, a: np.log(a) if k in f.LOG else a
        self.lo, hi = (np.array([enc(k, f.LIM[k][j]) for k in self.F]) for j in (0, 1))
        self.unit = hi - self.lo
        self.u = np.array([(enc(k, np.clip(self.v[i], *f.LIM[k])) - a) / b for i, k, a, b in zip(self.free, self.F, self.lo, self.unit)]).clip(STEP, 1 - STEP)
        self.r = None; self.steps = 0; self.loss0 = None

    def dec(self, u):
        v = self.v.copy()
        for i, k, a in zip(self.free, self.F, self.lo + u * self.unit):
            v[i] = np.exp(a) if k in f.LOG else a
        return v

    def many(self, s, us):
        return self.pool.map(render, [(s, self.dec(u), self.n) for u in us], chunksize=1)

    def run(self, s, steps, tol=3e-3):
        first = self.many(s, [self.u])[0]
        K, size = len(self.u), len(first[0]); rows = K + 7      # the K slopes, then the fit that stands and six tries
        mem = shared_memory.SharedMemory(create=True, size=rows * size * 4)
        try: return self.solve(s, steps, tol, first, mem.name, K, size, rows)
        finally: mem.close(); mem.unlink()

    def solve(self, s, steps, tol, first, name, K, size, rows):
        go = lambda us, slots: self.pool.map(put, [(render, (s, self.dec(u), self.n), name, k, size) for u, k in zip(us, slots)], chunksize=1)
        cuts = np.linspace(0, size, size // 100000 + 2, dtype=int)
        if self.r is None:                              # start at the right loudness
            i = self.F.index("out_db")
            self.u[i] = np.clip(self.u[i] - 10 * np.log10(first[1] + 1e-12) / self.unit[i], STEP, 1 - STEP)
        at0 = K; self.r = True
        self.loss = go([self.u], [at0])[0][0]
        self.loss0 = self.loss0 or self.loss
        slow = 0
        for _ in range(steps):
            d = np.where(self.u > 0.5, -STEP, STEP)
            go([self.u + h * e for h, e in zip(d, np.eye(K))], range(K))
            G = self.pool.map(gram, [(name, rows, size, at0, d, a, b) for a, b in zip(cuts[:-1], cuts[1:])], chunksize=1)
            A, g = sum(q[0] for q in G), sum(q[1] for q in G)
            at = ((self.u <= STEP) & (g > 0)) | ((self.u >= 1 - STEP) & (g < 0))      # held by its limit
            m = ~at
            dia = np.diag(A)[m] + 1e-6 * A.max()
            lams, us = self.lam * np.array([0.03, 0.2, 1.0, 5.0, 30.0, 300.0]), []
            for l in lams:
                w = self.u.copy()
                w[m] -= np.linalg.solve(A[np.ix_(m, m)] + np.diag(l * dia), g[m])
                us.append(w.clip(STEP, 1 - STEP))
            slots = [k for k in range(K, rows) if k != at0]
            ls = [q[0] for q in go(us, slots)]
            b = int(np.argmin(ls))
            self.steps += 1
            if ls[b] >= self.loss:
                self.lam = min(self.lam * 100, 1e4); slow += 1
                if slow > 1: break
                continue
            gain = 1 - ls[b] / self.loss
            self.u, at0, self.loss, self.lam = us[b], slots[b], ls[b], float(np.clip(lams[b], 1e-6, 1e4))
            slow = slow + 1 if gain < tol else 0
            if slow > 1: break
        return self


def held_out(job):
    name, r = job
    val = f.validate(name, r)
    for q, z in zip(val, f.at_levels(f.clip(f.VAL))):   # low: the bands to 260 Hz against the rest, rms and mean (dB)
        d = f.ltas(f.amp(r["values"], r["stages"], z)) - f.ltas(f.chain(name, z))
        d = d - d.mean()
        q["low"], q["low_mean"] = float(np.sqrt((d[LOW] ** 2).mean())), float(d[LOW].mean())
    return val


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("chain"); ap.add_argument("--jobs", type=int, default=max(2, os.cpu_count() - 4)); ap.add_argument("--tag", default="_fast")
    ap.add_argument("--low", type=float, default=1.0, help="weight of the bands to 260 Hz"); ap.add_argument("--quiet", type=float, default=1.0, help="weight of the quiet playing")
    ap.add_argument("--steps", type=int, nargs=3, default=(6, 12, 8), help="all starts, the best, the last one of each stage count on the full clips")
    ap.add_argument("--starts", default="", help="only these amps as starting points, by name, with commas (default: all of 3 and 4 stages)")
    ap.add_argument("--levels", type=lambda q: tuple(float(z) for z in q.split(",")), default=f.LEVELS, help="guitar volumes to fit, dB, quietest first, 0 among them: --levels=-24,-12,0,6")
    a = ap.parse_args(); f.LEVELS = a.levels
    t0 = time.time(); SHORT, FULL = 1.6, 5.0
    with get_context("spawn").Pool(a.jobs, init, (a.chain, (SHORT, FULL), a.low, a.quiet, a.levels)) as pool, ThreadPoolExecutor(8) as th:
        fits = [Fit(pool, t) for t in range(len(f.AMPS)) if f.row(t)[1] >= 3 and (not a.starts or f.AMPS[t] in a.starts.split(","))]
        say = lambda what: print(f"{time.time() - t0:5.0f} s  {what}: " + ", ".join(f"{f.AMPS[q.t]} {q.n} st {q.loss:.2f}" for q in sorted(fits, key=lambda q: q.loss)), flush=True)
        list(th.map(lambda q: q.run(SHORT, a.steps[0]), fits)); say("all starts")
        fits = [q for n in (3, 4) for q in sorted((q for q in fits if q.n == n), key=lambda q: q.loss)[:2]]
        list(th.map(lambda q: q.run(SHORT, a.steps[1]), fits)); say("the best")
        fits = [min((q for q in fits if q.n == n), key=lambda q: q.loss) for n in (3, 4) if any(q.n == n for q in fits)]
        list(th.map(lambda q: q.run(FULL, a.steps[2]), fits)); say("full clips")
        secs = time.time() - t0
        rs = []
        for q, val in zip(fits, pool.map(held_out, [(a.chain, {"values": q.dec(q.u).tolist(), "stages": q.n}) for q in fits])):
            rs.append({"start": f.AMPS[q.t], "stages": q.n, "loss0": q.loss0, "loss": q.loss, "nfev": q.steps, "values": q.dec(q.u).tolist(), "seconds": round(secs), "val": val})
    rs.sort(key=lambda r: r["loss"])
    for r in rs:
        print(f"{r['start']:8} {r['stages']} st  loss {r['loss']:.3f} ({r['nfev']} steps)  held out: " + "  ".join(f"[{q['db']:+.0f} dB: tone {q['tone']:.2f} level {q['level']:+.1f} dyn {q['dynamics']:.1f} low {q['low']:.2f} ({q['low_mean']:+.1f})]" for q in r["val"]))
    json.dump({"chain": a.chain, "names": f.NAMES, "levels": f.LEVELS, "fits": rs}, open(os.path.join(f.OUT, a.chain + a.tag + ".json"), "w"), indent=1)
    print(f"{a.chain}: fitted in {secs:.0f} s")


if __name__ == "__main__":
    main()

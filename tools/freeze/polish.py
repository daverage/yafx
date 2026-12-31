#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# The last stage of a freeze: a finished fit carried on over ALL the playing in NAM's own training file (T3K-sweep-v3.wav = v3_0_0.wav, seconds 70 to
# 190; the start is test signals), at every guitar volume, then the loudness trimmed on it.
#   polish.py FITS.json NAME OUT.json --wav T3K-sweep-v3.wav [--jobs 14] [--steps 6]
import argparse, json, os, time
for k in ("VECLIB_MAXIMUM_THREADS", "OMP_NUM_THREADS"): os.environ.setdefault(k, "1")
from multiprocessing import get_context
import numpy as np
from scipy import signal
import soundfile as sf
import fit_chain as f, fit_fast as ff, refit, freeze
from eq_compare import AT
from trial import cab
FROM, TO = 70, 190
W = ff.W


def init(name, low, wav, both=False):
    f.LEVELS = refit.LEVELS
    x, r = sf.read(wav, always_2d=True, start=0)
    x = x[:, 0] * AT if "yafx-train" in wav else signal.resample_poly(x[FROM * r:TO * r, 0], f.SR // 300, r // 300) * AT
    x = f.at_levels(x) + (f.at_levels(refit.material()) if both else [])     # (each its own target: the long file must not hide the other)
    W[0] = (x, [f.Target(f.chain(name, z)) for z in x]); W["n"] = 2
    W["t"] = 2.0 * np.where(ff.LOW, low, 1.0); W["ir"] = cab()


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("fits"); ap.add_argument("name"); ap.add_argument("out"); ap.add_argument("--wav", required=True)
    ap.add_argument("--jobs", type=int, default=14); ap.add_argument("--steps", type=int, default=6); ap.add_argument("--low", type=float, default=2.0); ap.add_argument("--both", action="store_true", help="refit.py's material too"); a = ap.parse_args(); t0 = time.time()
    r = next(q for q in json.load(open(a.fits)) if q["name"] == a.name)
    if len(f.NAMES) > len(r["values"]): r["values"] = r["values"] + f.NEUTRAL
    ff.render = refit.render
    if r.get("limits", "").startswith("wide"): f.LIM.update(freeze.WIDE)
    with get_context("spawn").Pool(a.jobs, init, (r["chain"], a.low, a.wav, a.both)) as pool:
        q = ff.Fit(pool, f.AMPS.index("JCM900 A" if r["stages"] == 3 else "5150")); q.v = np.array(r["values"], float)
        enc = lambda k, z: np.log(z) if k in f.LOG else z
        q.u = np.array([(enc(k, np.clip(q.v[i], *f.LIM[k])) - lo) / un for i, k, lo, un in zip(q.free, q.F, q.lo, q.unit)]).clip(ff.STEP, 1 - ff.STEP)
        q.run(0, a.steps, tol=2e-3); v = q.dec(q.u)
        d = pool.map(refit.louder, [(v, q.n, i) for i in range(8 if a.both else 4)])
    v[-1] -= float(np.mean(d))
    json.dump({**r, "values": v.tolist()}, open(a.out, "w"))
    print(f"{a.name}: loss {q.loss0:.3f} -> {q.loss:.3f}, {q.steps} steps, {time.time() - t0:.0f} s; loudness was " + " ".join(f"{z:+.1f}" for z in d), flush=True)


if __name__ == "__main__":
    main()

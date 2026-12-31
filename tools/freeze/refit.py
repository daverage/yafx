#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# A fit carried on from where it stands, on louder and lower playing: the loops at a real guitar's level and seconds 2 to 6 of two of the owner's
# tracks, the spectrum counted more, and the loudness (K-weighted, behind the cabinet) set last. eq_compare.py judges it on what this never heard.
#   refit.py FITS.json NAME OUT.json [--jobs 7] [--steps 10] [--tone 2] [--low 1.5]
import argparse, json, os, time
for k in ("VECLIB_MAXIMUM_THREADS", "OMP_NUM_THREADS"): os.environ.setdefault(k, "1")
from multiprocessing import get_context
import numpy as np
from scipy import signal
import fit_chain as f, fit_fast as ff
from eq_compare import MY, AT, loud
from trial import cab
LEVELS = (-24.0, -12.0, 0.0, 3.0)
SHORT = 3.0
W = ff.W


def material():
    a = [f.wav(q, SHORT, 0.3) for q in f.FIT] + [f.wav(MY + q, level=AT)[2 * f.SR:6 * f.SR] for q in ("Muting and Unmuting.wav", "Heavy fast riff.wav")]
    return np.concatenate([np.concatenate([z, f.gap]) for z in a])


def init(name, tone, low):
    f.LEVELS = LEVELS
    x = f.at_levels(material())
    W[0] = (x, [f.Target(f.chain(name, z)) for z in x]); W["n"] = 2
    W["t"] = tone * np.where(ff.LOW, low, 1.0); W["ir"] = cab()


def render(job):
    _, v, n = job
    x, tg = W[0]
    y = [f.amp(v, n, z) for z in x]
    parts = [g.residual(q) for g, q in zip(tg, y)]
    for p in parts: p[:len(W["t"])] *= W["t"]
    r = np.nan_to_num(np.concatenate(parts), nan=10.0, posinf=10.0, neginf=-10.0)
    return r.astype(np.float32), float((y[2] ** 2).mean() / (tg[2].ref ** 2).mean())


def louder(job):
    v, n, i = job
    x, tg = W[0]
    thru = lambda z: loud(signal.fftconvolve(z, W["ir"])[:len(z)])
    return thru(f.amp(v, n, x[i])) - thru(tg[i].ref)


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("fits"); ap.add_argument("name"); ap.add_argument("out")
    ap.add_argument("--jobs", type=int, default=7); ap.add_argument("--steps", type=int, default=10); ap.add_argument("--tone", type=float, default=2.0); ap.add_argument("--low", type=float, default=1.5)
    ap.add_argument("--wide", action="store_true", help="limits past the 0.22.902 firmware's (engine/px_rig.h FRZ_LIM must follow)"); ap.add_argument("--vf", type=float, help="start the voice peak here, at +2 dB")
    a = ap.parse_args(); t0 = time.time()
    r = next(q for q in json.load(open(a.fits)) if q["name"] == a.name)
    if a.wide: f.LIM.update(vf=(60, 9000), res_db=(-20, 20), bass=(50, 900), bass_db=(-20, 20), midq=(0.2, 5))
    if a.vf: r["values"][30:32] = [a.vf, 2.0]
    ff.render = render
    with get_context("spawn").Pool(a.jobs, init, (r["chain"], a.tone, a.low)) as pool:
        q = ff.Fit(pool, f.AMPS.index("JCM900 A" if r["stages"] == 3 else "5150"))
        assert q.n == r["stages"]
        q.v = np.array(r["values"], float)
        enc = lambda k, z: np.log(z) if k in f.LOG else z
        q.u = np.array([(enc(k, np.clip(q.v[i], *f.LIM[k])) - lo) / un for i, k, lo, un in zip(q.free, q.F, q.lo, q.unit)]).clip(ff.STEP, 1 - ff.STEP)
        q.run(0, a.steps, tol=2e-3)
        v = q.dec(q.u)
        d = pool.map(louder, [(v, q.n, i) for i in range(4)])
    v[-1] -= float(np.mean(d))                          # one gain for every level
    json.dump({**r, "values": v.tolist()}, open(a.out, "w"))
    print(f"{a.name}: loss {q.loss0:.3f} -> {q.loss:.3f}, {q.steps} steps, {time.time() - t0:.0f} s; loudness was " + " ".join(f"{z:+.1f}" for z in d) + " dB at " + " ".join(f"{z:+.0f}" for z in LEVELS), flush=True)


if __name__ == "__main__":
    main()

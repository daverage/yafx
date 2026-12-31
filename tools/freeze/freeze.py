#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# The freeze process, from nothing: every amp of the stage count as a start on short clips, the best two carried on over the full material
# (refit.py's: real levels, low strings, tone counted twice), each also with the wider limits and the voice peak started low; loudness trimmed; the
# winner is the one with the least EQ error on loops the fit never heard (not the owner's tracks: those judge it, eq_compare.py).
#   freeze.py CHAIN NAME STAGES OUT.json [--jobs 5]
import argparse, json, os, time
for k in ("VECLIB_MAXIMUM_THREADS", "OMP_NUM_THREADS"): os.environ.setdefault(k, "1")
from concurrent.futures import ThreadPoolExecutor
from multiprocessing import get_context
import numpy as np
from scipy import signal
import fit_chain as f, fit_fast as ff, refit
from eq_compare import MY, AT, loud
from trial import cab
WIDE = dict(vf=(60, 9000), res_db=(-20, 20), bass=(50, 900), bass_db=(-20, 20), midq=(0.2, 5))
PICK_VOL = (0, -9, -18)
W = ff.W


def passages(wav, short):
    """soft, hard, low and high playing out of NAM's training file"""
    import soundfile as sf
    x, r = sf.read(wav, always_2d=True)
    if "yafx-train" in wav:                             # our own: the quick one, whole; for the starts the middle of each part
        x = x[:, 0] * AT; n = (len(x) - 8 * r * ("siren" in wav)) // 5      # (the siren is not in the short clips)
        return np.concatenate([x[i * n + n // 3:][:int(1.2 * r)] for i in range(5)]) if short else x
    x = signal.resample_poly(x[:, 0], f.SR // 300, r // 300) * AT
    return np.concatenate([np.concatenate([x[int(t * f.SR):int((t + (1.0 if short else 3.5)) * f.SR)], f.gap[:f.SR // 4]]) for t in (86, 101, 121, 141, 166, 176)])


def init(name, low, wav=None):
    f.LEVELS = refit.LEVELS
    W["n"] = 2; W["t"] = 2.0 * np.where(ff.LOW, low, 1.0); W["ir"] = cab()
    short = np.concatenate([f.wav(q, 1.2, 0.3) for q in f.FIT] + [f.wav(MY + q, level=AT)[2 * f.SR:int(3.2 * f.SR)] for q in ("Muting and Unmuting.wav", "Heavy fast riff.wav")])
    for s, m in (("short", passages(wav, True) if wav else short), ("full", passages(wav, False) if wav else refit.material())):
        x = f.at_levels(m); W[s] = (x, [f.Target(f.chain(name, z)) for z in x])
    W[0] = W["full"]                                    # refit.louder's
    held = np.concatenate([f.wav(q, 4, 0.3) for q in f.VAL])
    W["pick"] = [(z, *curve(f.chain(name, z))) for z in (held * 10 ** (v / 20) for v in PICK_VOL)]


def curve(y):
    y = signal.fftconvolve(y, W["ir"])[:len(y)]; l = loud(y)
    return f.ltas(y) - l, l


def render(job):
    s, v, n = job
    W_0 = W[0]; W[0] = W[s]
    try: return refit.render(job)
    finally: W[0] = W_0


def pick(job):
    v, n, i = job
    z, c, l = W["pick"][i]; d, m = curve(f.amp(v, n, z))
    ok = (f.BANDS[:-1] >= 75) & (f.BANDS[1:] <= 8500)
    return float(np.sqrt(((d - c)[ok] ** 2).mean())), m - l


def moved(q, lim, vf=None):
    """a fit taken on under other limits"""
    f.LIM.update(lim); n = ff.Fit(q.pool, q.t); v = q.dec(q.u)
    if vf: v[30:32] = [vf, 2.0]
    n.v = v; n.r = None
    enc = lambda k, z: np.log(z) if k in f.LOG else z
    n.u = np.array([(enc(k, np.clip(v[i], *f.LIM[k])) - lo) / un for i, k, lo, un in zip(n.free, n.F, n.lo, n.unit)]).clip(ff.STEP, 1 - ff.STEP)
    return n


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("chain"); ap.add_argument("name"); ap.add_argument("stages", type=int); ap.add_argument("out")
    ap.add_argument("--jobs", type=int, default=5); ap.add_argument("--low", type=float, default=2.0); ap.add_argument("--wav", help="NAM's training file: fit on passages of it"); ap.add_argument("--halve", action="store_true", help="drop two of the four after 4 steps"); a = ap.parse_args(); t0 = time.time()
    ff.render = render
    base = {k: f.LIM[k] for k in WIDE}
    with get_context("spawn").Pool(a.jobs, init, (a.chain, a.low, a.wav)) as pool, ThreadPoolExecutor(4) as th:
        fits = [ff.Fit(pool, t) for t in range(len(f.AMPS)) if max(2, f.row(t)[1]) == a.stages]
        list(th.map(lambda q: q.run("short", 8), fits)); fits.sort(key=lambda q: q.loss)
        print(f"{a.name}: {time.time() - t0:.0f} s, starts " + ", ".join(f"{f.AMPS[q.t]} {q.loss:.2f}" for q in fits), flush=True)
        go = [("firmware's limits", moved(q, base)) for q in fits[:2]] + [("wide limits", moved(q, WIDE, 115.0)) for q in fits[:2]]
        if a.halve:                                     # a few steps for all four, then only the best two go on
            list(th.map(lambda q: q[1].run("full", 4, tol=2e-3), go)); go = sorted(go, key=lambda q: q[1].loss)[:2]
        list(th.map(lambda q: q[1].run("full", 10 if a.halve else 14, tol=2e-3), go))
        res = []
        for what, q in go:
            v = q.dec(q.u); v[-1] -= float(np.mean(pool.map(refit.louder, [(v, q.n, i) for i in range(4)])))
            p = pool.map(pick, [(v, q.n, i) for i in range(len(PICK_VOL))])
            res.append({"chain": a.chain, "name": a.name, "stages": q.n, "values": v.tolist(), "limits": what, "start": f.AMPS[q.t], "loss": q.loss, "pick": float(np.mean([z[0] for z in p]))})
            print(f"{a.name}: {res[-1]['start']}, {what}: loss {q.loss:.2f}, {q.steps} steps, EQ on held loops {res[-1]['pick']:.2f} dB", flush=True)
    res.sort(key=lambda r: r["pick"])
    json.dump(res, open(a.out, "w")); print(f"{a.name}: took {res[0]['start']}, {res[0]['limits']}; {time.time() - t0:.0f} s", flush=True)


if __name__ == "__main__":
    main()

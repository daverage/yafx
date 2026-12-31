#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Which chains freeze well: fit_fast.py on many chains of fit_chain.py, then each fit judged on the held-out clips behind the 4x12 V30.
#   trial.py [CHAIN ...] [--par 3] [--tag _trial] [--report]        writes build/freeze/CHAIN<tag>.json and .log, and trial<tag>.json
import argparse, json, os, subprocess, sys, time
from concurrent.futures import ProcessPoolExecutor, ThreadPoolExecutor
import numpy as np
from scipy.signal import fftconvolve
import fit_chain as f

HERE = os.path.dirname(os.path.abspath(__file__))
OLD = ("nam_6505", "rm_valve_nam59", "klon_jcm900")


def fit(job):
    c, tag, extra = job
    t0 = time.time()
    with open(os.path.join(f.OUT, c + tag + ".log"), "w") as o:
        rc = subprocess.run([sys.executable, os.path.join(HERE, "fit_fast.py"), c, "--tag", tag, *extra], stdout=o, stderr=subprocess.STDOUT).returncode
    print(f"{c}: {'done' if rc == 0 else 'FAILED'}, {time.time() - t0:.0f} s", flush=True)
    return rc


def cab():
    """the cabinet as an impulse response, from a small click: linear, so the engine's limiter stays out of it"""
    f.CHAINS["_cab"] = (None, [("CAB", "4x12 V30", [50] * 5)])
    x = np.zeros(16384); x[4096] = 0.01
    return (f.chain("_cab", x) - f.chain("_cab", 0 * x))[4096:] / 0.01


def judge(job):
    c, tag = job
    ir, rows = cab(), []
    thru = lambda z: fftconvolve(z, ir)[:len(z)]
    xs = f.at_levels(f.clip(f.VAL))
    tg = [f.Target(thru(f.chain(c, z))) for z in xs]
    for r in json.load(open(os.path.join(f.OUT, c + tag + ".json")))["fits"]:
        rows.append({"chain": c, "stages": r["stages"], "start": r["start"], "loss": r["loss"],
                     "val": [g.score(thru(f.amp(r["values"], r["stages"], z))) for g, z in zip(tg, xs)]})
    return sorted(rows, key=lambda r: r["stages"])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("chains", nargs="*"); ap.add_argument("--par", type=int, default=3); ap.add_argument("--tag", default="_trial")
    ap.add_argument("--report", action="store_true", help="judge the fits there are, fit nothing")
    ap.add_argument("--fit", default="--jobs 5 --starts JCM900@A,SHIRLEY,PRO@MOD --steps 4 8 4", help="fit_fast.py's options (@ for a space in a name)")
    a = ap.parse_args()
    cs = a.chains or [c for c in f.CHAINS if c not in OLD]
    if not a.report:
        with ThreadPoolExecutor(a.par) as th:
            bad = [c for c, rc in zip(cs, th.map(fit, [(c, a.tag, [w.replace("@", " ") for w in a.fit.split()]) for c in cs])) if rc]
        cs = [c for c in cs if c not in bad]
    with ProcessPoolExecutor(8) as ex:
        rs = [r for q in ex.map(judge, [(c, a.tag) for c in cs]) for r in q]
    print(f"{'chain':24} st   tone dB (quiet/normal/hard)   level           dynamics        worst band, normal")
    for r in rs:
        v = r["val"]; three = lambda k, s: " ".join(format(q[k], s) for q in v)
        print(f"{r['chain']:24} {r['stages']}    {three('tone', '5.2f')}              {three('level', '+5.1f')}   {three('dynamics', '4.1f')}   {v[1]['worst_band']:.1f}")
    json.dump(rs, open(os.path.join(f.OUT, "trial" + a.tag + ".json"), "w"), indent=1)


if __name__ == "__main__":
    main()

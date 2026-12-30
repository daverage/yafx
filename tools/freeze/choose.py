#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Of several fits of a chain, the one to keep: least EQ error on loops no fit has heard (fit_chain.py VAL), at three guitar volumes, with a little
# for loudness and dynamics.   choose.py OUT KEY ...   reads build/freeze/KEY.json, writes OUT.json
import json, os, sys
for k in ("VECLIB_MAXIMUM_THREADS", "OMP_NUM_THREADS"): os.environ.setdefault(k, "1")
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from scipy import signal
import fit_chain as f
from eq_compare import loud
from trial import cab
OK = (f.BANDS[:-1] >= 75) & (f.BANDS[1:] <= 8500)


def judge(job):
    rs, clip, v = job
    ir = cab(); thru = lambda z: signal.fftconvolve(z, ir)[:len(z)]
    x = f.wav(clip, 5, 0.3) * 10 ** (v / 20); a = thru(f.chain(rs[0]["chain"], x)); la = loud(a); A = f.ltas(a) - la; T = f.Target(a); o = []
    for r in rs:
        b = thru(f.amp(r["values"], r["stages"], x)); lb = loud(b); d = (f.ltas(b) - lb - A)[OK]
        o.append((np.sqrt((d * d).mean()), abs(lb - la), T.score(b * 10 ** ((la - lb) / 20))["dynamics"]))
    return o


if __name__ == "__main__":
    S = {k: {r["name"]: r for r in json.load(open(os.path.join(f.OUT, k + ".json")))} for k in sys.argv[2:]}
    N = list(next(iter(S.values()))); jobs = [([S[k][n] for k in S], c, v) for n in N for c in f.VAL for v in (0, -9, -18)]
    with ProcessPoolExecutor(12) as ex: R = np.array(list(ex.map(judge, jobs))).reshape(len(N), 9, len(S), 3).mean(1)
    out = []
    for n, q in zip(N, R):
        s = q @ [1, .3, .15]; b = list(S)[int(s.argmin())]; r = S[b][n]; out.append({**r, "from": b})
        past = [f.NAMES[i] for i, v in enumerate(r["values"]) if (i >= 16 or i % 4 < r["stages"]) and not f.LIM[f.kind(f.NAMES[i])][0] * .999 - 1e-6 <= v <= f.LIM[f.kind(f.NAMES[i])][1] * 1.001 or (f.kind(f.NAMES[i]).endswith("_db") and f.NAMES[i] != "out_db" and v < f.LIM[f.kind(f.NAMES[i])][0] - .02)]
        print(f"{n:8} takes {b:7}", " ".join(f"{k} {z:.2f}" for k, z in zip(S, s)), "| past the firmware's limits:", past or "no")
    json.dump(out, open(os.path.join(f.OUT, sys.argv[1] + ".json"), "w"))

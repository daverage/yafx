#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Listening clips of the guitar's volume knob: original and frozen chain at 0, -12 and -24 dB into the pedal, behind the 4x12 V30, on guitar the fit never heard.
# One gain a chain, so loudness differences stay audible. Writes WAVs and clips.json to build/freeze/listen/page (the page: index.html there).
import json, os
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from scipy.signal import fftconvolve
import fit_chain as f
from trial import cab
OUT = os.path.join(f.OUT, "listen", "page")
PICK = {"nam_6505": 4, "ts9_nam_jcm900": 4, "bst_klon_eq_nam_shirley": 4, "rm_valve_nam59": 4}
VOL = (0, -12, -24)


def make(job):
    c, n = job
    r = next(r for r in json.load(open(os.path.join(f.OUT, c + "_wide2.json")))["fits"] if r["stages"] == n)
    ir, x = cab(), f.clip(f.VAL, 3.5)
    thru = lambda z: fftconvolve(z, ir)[:len(z)]
    ys = {(v, w): thru(f.chain(c, x * 10 ** (v / 20)) if w == "original" else f.amp(r["values"], n, x * 10 ** (v / 20))) for v in VOL for w in ("original", "frozen")}
    k = 0.89 / max(np.abs(y).max() for y in ys.values())
    db = lambda y: float(20 * np.log10(np.sqrt((y * y).mean())))
    out = []
    for v in VOL:
        a, b = ys[v, "original"] * k, ys[v, "frozen"] * k
        e = f.ltas(b) - f.ltas(a)
        out.append({"db": v, "tone": round(float((e - e.mean()).std()), 2), "loud": round(db(b) - db(a), 1), "rms": round(db(a), 1),
                    "makeup": round(float(min(10 ** ((-20 - db(a)) / 20), 0.95 / max(np.abs(a).max(), np.abs(b).max()))), 3)})
        for w, y in (("original", a), ("frozen", b)):
            f.write(os.path.join(OUT, f"{c}_{-v}_{w}.wav"), y)
    return c, {"stages": n, "seconds": len(x) / f.SR, "vol": out}


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    with ProcessPoolExecutor(4) as ex:
        d = dict(ex.map(make, PICK.items()))
    json.dump(d, open(os.path.join(OUT, "clips.json"), "w"), indent=1)
    for c, q in d.items(): print(c, q)

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# The EQ comparison page: a graph a chain (original, frozen now, refitted) and loudness-matched clips on the owner's tracks. Local only: build/freeze/eqpage
import json, os
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from scipy import signal
import fit_chain as f
from eq_compare import TRACKS, AT, loud
from trial import cab
OUT = os.path.join(f.OUT, "eqpage")
START = {"Solo": 1, "Muting": 6, "Heavy riff": 6, "Knob down": 4}
KEY = os.environ.get("KEY", "best"); PRE = "eq_n_" if os.environ.get("NEW") else "eq_"


def clips(job):
    i, now, new, t = job
    ir = cab(); s = START.get(t, 1) * f.SR
    x = f.wav(TRACKS[t], level=AT)
    ys = [signal.fftconvolve(y, ir)[s:s + 9 * f.SR] for y in (f.chain(now["chain"], x), f.amp(now["values"], now["stages"], x), f.amp(new["values"], new["stages"], x))]
    ys = [y * 10 ** ((-23 - loud(y)) / 20) for y in ys]
    k = min(1, 0.95 / max(np.abs(y).max() for y in ys))
    for w, y in zip(("original", "now", "refit"), ys): f.write(os.path.join(OUT, f"{i}_{t.replace(' ', '_').replace(',', '')}_{w}.wav"), y * k)


if __name__ == "__main__":
    L = lambda k: json.load(open(os.path.join(f.OUT, k + ".json")))
    now, new = L("flashed"), L(KEY)
    with ProcessPoolExecutor(10) as ex: list(ex.map(clips, [(i, a, b, t) for i, (a, b) in enumerate(zip(now, new)) for t in TRACKS]))
    a, b = L(PRE + "flashed"), L(PRE + KEY)
    r = lambda v: [round(q, 2) for q in v]
    rows = [{"n": p["name"], "t": p["track"], "v": p["vol"], "o": r(p["orig"]), "a": r(p["frz"]), "b": r(q["frz"]), "la": round(p["loud"], 1), "lb": round(q["loud"], 1)} for p, q in zip(a["rows"], b["rows"])]
    h = open(os.path.join(f.ROOT, "tools/freeze/eq_page.html")).read()
    open(os.path.join(OUT, "index.html"), "w").write(h.replace("/*DATA*/", json.dumps({"hz": r(a["hz"]), "rows": rows})))

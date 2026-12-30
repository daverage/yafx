#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# table_new.py KEY ...: build/freeze/eq_KEY.json on the owner's test set: EQ error a track, then loudness turned down against up (the knob)
import json, os, sys, numpy as np, fit_chain as f
D = {k: json.load(open(os.path.join(f.OUT, f"eq_{k}.json")))["rows"] for k in sys.argv[1:]}
T = list(dict.fromkeys(r["track"] for r in next(iter(D.values())))); tot = {k: [] for k in D}
print("EQ rms dB: " + ", ".join(T) + " | mean, worst band, dynamics | loudness knob up, down")
for n in dict.fromkeys(r["name"] for r in next(iter(D.values()))):
    for k, q in D.items():
        r = {z["track"]: z for z in q if z["name"] == n}; e = [r[t]["rms"] for t in T]; tot[k].append(np.mean(e))
        print(f"{n:8} {k:11}", *(f"{z:.2f}" for z in e), f"| {np.mean(e):.2f} {max(abs(z['worst']) for z in r.values()):.1f} {np.mean([z['dyn'] for z in r.values()]):.2f} | {r['Knob up']['loud']:+.1f} {r['Knob down']['loud']:+.1f}")
print("mean of the five:", *(f"{k} {np.mean(v):.2f}" for k, v in tot.items()))

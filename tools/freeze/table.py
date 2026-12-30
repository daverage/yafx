#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# table.py KEY ...: build/freeze/eq_KEY.json side by side: EQ error (rms), worst band, largest loudness error, dynamics; Solo alone after the slash
import json, os, sys, numpy as np, fit_chain as f
D = {k: json.load(open(os.path.join(f.OUT, f"eq_{k}.json")))["rows"] for k in sys.argv[1:]}
print("rms all/Solo, worst, loudness, dynamics".ljust(10), *D)
for n in dict.fromkeys(r["name"] for r in D[sys.argv[1]]):
    o = n.ljust(9)
    for q in D.values():
        r = [z for z in q if z["name"] == n]; m = lambda k, s=r: np.mean([z[k] for z in s])
        o += f" | {m('rms'):.2f}/{m('rms', [z for z in r if z['track'] == 'Solo']):.2f} {max(abs(z['worst']) for z in r):.1f} {max(abs(z['loud']) for z in r):.1f} {m('dyn'):.2f}"
    print(o)

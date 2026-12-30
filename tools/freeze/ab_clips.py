#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Blind clips of a finished fit (fit_chain.py): the chain and its one-amp stand-in on guitar the fit never heard, the same cabinet after both.
#   ab_clips.py CHAIN [STAGES]      writes build/freeze/listen/CHAIN_{quiet,normal}_{1,2}.wav; the answers go to build/freeze/listen/CHAIN_KEY.json
import json, os, random, sys
import numpy as np
import fit_chain as f

name, stages = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 0
fits = json.load(open(os.path.join(f.OUT, name + ".json")))["fits"]
r = next(r for r in fits if not stages or r["stages"] == stages)
d = os.path.join(f.OUT, "listen")
os.makedirs(d, exist_ok=True)
f.CHAINS["_cab"] = (None, [("CAB", "4x12 V30", [50] * 5)])
kp = os.path.join(d, name + "_KEY.json")
key = {}
for label, db in (("quiet", -12.0), ("normal", 0.0)):
    x = f.clip(f.VAL) * 10 ** (db / 20)
    a, b = (f.chain("_cab", y) for y in (f.chain(name, x), f.amp(r["values"], r["stages"], x)))
    # each at the same rms, so loudness gives nothing away (the level error is in the fit's own figures)
    a, b = (0.1 * y / np.sqrt((y * y).mean()) for y in (a, b))
    k = min(1.0, 0.89 / max(np.abs(a).max(), np.abs(b).max()))
    pair = [("original", a), ("fitted", b)]
    random.SystemRandom().shuffle(pair)
    for i, (who, y) in enumerate(pair, 1):
        fn = f"{name}_{label}_{i}.wav"
        f.write(os.path.join(d, fn), y * k)
        key[fn] = who
json.dump(key, open(kp, "w"), indent=1)
print(f"{name}: {r['stages']} stages ({r['start']} start), 4 clips in {d}")

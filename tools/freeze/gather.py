#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# gather.py PREFIX OUT.json: the winners of freeze.py / polish.py files build/freeze/PREFIX_<name>.json as one list, for eq_compare.py
import json, sys, os, fit_chain as f
o = []
for n in ("KLON900", "6505", "SUPER59", "TS9 900", "KLNSHIR"):
    r = json.load(open(os.path.join(f.OUT, f"{sys.argv[1]}_{n}.json"))); o.append(r[0] if isinstance(r, list) else r)
json.dump(o, open(os.path.join(f.OUT, sys.argv[2]), "w"))

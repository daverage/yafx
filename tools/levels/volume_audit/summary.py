#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Per-model coverage and flags from build/volume_audit/detail.csv (run.sh), and what is passed, skipped or still pending a board.
#   python3 tools/levels/volume_audit/summary.py [detail.csv]
import csv, sys, collections
path = sys.argv[1] if len(sys.argv) > 1 else "build/volume_audit/detail.csv"
rows = [r for r in csv.DictReader(open(path)) if r["condition"] == "normal" and r["voice"] == "default"]
by = collections.defaultdict(list)
for r in rows: by[(r["family"], r["effect"])].append(float(r["delta"]))
srcs = sorted({r["source"] for r in rows}); dry = [s for s in srcs if s in ("Dry", "Dry 2", "untitled")]
print("%d models, %d sources (%s)" % (len(by), len(srcs), ", ".join(srcs)))
flag = 0
for (fam, name), v in sorted(by.items()):
    if fam in ("BASE", "GLOBAL", "PATCH"): continue
    m = sum(v) / len(v); f = ("M" if abs(m) > 1 else "") + ("R" if any(abs(x) > 3 for x in v) else "")
    flag += bool(f)
    print("%-5s %-22s n=%d mean %+6.2f range %+6.2f..%+6.2f %s" % (fam, name, len(v), m, min(v), max(v), f))
print("\nflagged (M: mean beyond 1 LU, R: a source beyond 3 LU): %d" % flag)
print("passed: every row rendered finite (the audit asserts it); not run here: %s, the board checks (both pedals, listening)" % ("the owner's dry recordings" if not dry else "none of the sources"))

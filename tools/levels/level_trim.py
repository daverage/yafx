#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Audits and calibrates engine/px_trim.h against the bundled guitar loops (tools/levels/level_audit.c): each type, its knobs at noon (the boosts'
# level controls at unity), should be as loud as the same loop with the block off (mean over the five loops, BS.1770), so switching a block on or
# changing a type keeps the loudness. Nothing in engine/ is rewritten except by --apply, and only from a proposal that passed the checks.
#
#   python3 tools/levels/level_trim.py --report                    read only: the table against a fresh measurement, one line per type
#   python3 tools/levels/level_trim.py --propose [FILE] [PASSES]   iterate in a temporary copy of engine/; write the proposed px_trim.h to FILE
#                                                                  (default build/px_trim.proposed.h). engine/px_trim.h is not touched.
#   python3 tools/levels/level_trim.py --apply FILE                check FILE (the same checks) and copy it over engine/px_trim.h
# Options: --defaults (measure at the settings a type starts with, not at noon), --dry (add the owner's three dry recordings when present).
# Only the numbers of a table change; its comments and the rest of the file are kept. Types the engine does not trim by this table, or that set
# their own level, are listed in EXEMPT / NOT_TRIMMED below and are never adjusted (they are still reported).
import csv, io, os, re, shutil, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TRIM = os.path.join(ROOT, "engine", "px_trim.h")
# block label (px_block_label) -> table in px_trim.h, as engine/px_dsp.c indexes them (the DB[] array in px_engine_set)
ARR = {"DYN": "CMP_DB", "PIT": "PIT_DB", "SYN": "SYN_DB", "SFX": "SFX_DB", "MOD": "MOD_DB", "DRV": "DRV_DB", "FLT": "FLT_DB", "AMP": "AMP_DB"}
# (CAB_DB is not here: it is measured behind the amps, where a cabinet is used, and this audit plays each block alone)
# blocks that px_dsp.c does not trim at all: the gate and the EQ do not change the level, the BST circuits set their own
NOT_TRIMMED = {"GT", "EQ", "BST"}
# types that set their own level (their table entry is part of the design): reported, never adjusted
EXEMPT = {("DRV", "FUZZ FACE"): "its circuit sets its level (v99)",
          ("FLT", "FIXED WAH"): "its own LEVEL knob (v99)",
          ("AMP", "NAM"): "the mean of the 12 models; the audit plays only the one at MODEL 50"}

def sh(cmd, **kw):
    return subprocess.run(cmd, cwd=ROOT, check=True, capture_output=True, text=True, **kw).stdout

def build_audit(engine_dir, exe):
    inc = os.path.relpath(engine_dir, ROOT)
    sh(["cc", "-O2", "-w", "-I" + inc, "tools/levels/level_audit.c", os.path.join(inc, "px_dsp.c"), "firmware/px_math.c", "-lm", "-o", exe])

def catalog(exe):
    rows = list(csv.DictReader(io.StringIO(sh([exe, "--catalog"]))))
    cat = {}
    for r in rows:
        cat.setdefault(r["block"], {"n": int(r["ntypes"]), "types": {}})["types"][int(r["type"])] = (r["name"], r["retired"] == "1")
    return cat

def read_tables(text, cat):
    d = {}
    for blk, name in ARR.items():
        m = re.search(r"static const float %s\[[A-Z_]+\] = \{([^}]*)\}" % name, text)
        if not m: sys.exit("level_trim: %s not found in px_trim.h (nothing was changed)" % name)
        v = [float(x) for x in re.findall(r"-?\d+\.?\d*(?=f)", m.group(1))]
        if len(v) != cat[blk]["n"]:
            sys.exit("level_trim: %s has %d entries, the engine has %d types in block %s (nothing was changed)" % (name, len(v), cat[blk]["n"], blk))
        d[name] = v
    return d

def write_tables(text, d):
    for name, v in d.items():
        text = re.sub(r"(static const float %s\[[A-Z_]+\] = \{)[^}]*(\})" % name, lambda m: m.group(1) + ", ".join("%.2ff" % x for x in v) + m.group(2), text, count=1)
    return text

def measure(exe, extra):
    return list(csv.DictReader(io.StringIO(sh([exe] + extra))))

def check_rows(rows, cat):
    seen = set()
    for r in rows:
        k = (r["block"], int(r["type"]))
        if k in seen: sys.exit("level_trim: the audit lists %s %d twice" % k)
        seen.add(k)
        if r["block"] not in cat or k[1] not in cat[k[0]]["types"]: sys.exit("level_trim: the audit has a type the catalogue does not: %s %d" % k)
    for b, c in cat.items():
        if b in NOT_TRIMMED or b not in ARR: continue
        for t, (name, retired) in c["types"].items():
            if not retired and name and (b, t) not in seen: sys.exit("level_trim: the audit has no row for %s %d %s" % (b, t, name))
    for k in EXEMPT:
        if not any(r["block"] == k[0] and r["name"] == k[1] for r in rows): sys.exit("level_trim: EXEMPT lists %s %s, which the engine no longer has" % k)

def report(rows, d, cat):
    print("%-4s %-3s %-22s %8s %8s  %s" % ("blk", "id", "type", "table dB", "mean LU", "note"))
    worst = 0.0
    for r in rows:
        b, t, m = r["block"], int(r["type"]), float(r["mean_db"])
        a = ARR.get(b); ex = EXEMPT.get((b, r["name"])); note = ""
        if b in NOT_TRIMMED: note = "not trimmed (the engine's circuits set the level)"
        elif ex: note = "exempt: " + ex
        else: worst = max(worst, abs(m))
        if not note and abs(m) > 1.0: note = "beyond +-1 LU"
        if b not in NOT_TRIMMED and (abs(float(r["worst_db"])) > 3.0 or abs(float(r["best_db"])) > 3.0): note = (note + "; " if note else "") + "a source beyond +-3 LU"
        print("%-4s %-3d %-22s %8s %8.2f  %s" % (b, t, r["name"], ("%.2f" % d[a][t]) if a else "-", m, note))
    print("largest mean error among the trimmed types: %.2f dB" % worst)

def main():
    args = sys.argv[1:]
    opt = [a for a in args if a in ("--defaults", "--dry")]; args = [a for a in args if a not in opt]
    mode = args[0] if args else "--report"; rest = args[1:]
    if mode not in ("--report", "--propose", "--apply"): sys.exit(__doc__ if False else "usage: level_trim.py --report | --propose [FILE] [PASSES] | --apply FILE [--defaults] [--dry]")
    os.makedirs(os.path.join(ROOT, "build"), exist_ok=True)
    exe = os.path.join(ROOT, "build", "level_audit")
    build_audit(os.path.join(ROOT, "engine"), exe)
    cat = catalog(exe); text = open(TRIM).read(); d = read_tables(text, cat)
    if mode == "--report":
        rows = measure(exe, opt); check_rows(rows, cat); report(rows, d, cat); return
    if mode == "--apply":
        if not rest: sys.exit("level_trim: --apply needs the proposal file")
        prop = open(rest[0]).read(); read_tables(prop, cat)
        if write_tables(text, read_tables(prop, cat)) != prop: sys.exit("level_trim: %s differs from px_trim.h in more than the table numbers; not applied" % rest[0])
        open(TRIM, "w").write(prop); print("applied %s to engine/px_trim.h" % rest[0]); return
    out = rest[0] if rest and not rest[0].isdigit() else os.path.join(ROOT, "build", "px_trim.proposed.h")
    passes = int([a for a in rest if a.isdigit()][0]) if any(a.isdigit() for a in rest) else 3
    with tempfile.TemporaryDirectory() as tmp:               # the engine measures its own px_trim.h: iterate on a copy
        eng = os.path.join(tmp, "engine"); shutil.copytree(os.path.join(ROOT, "engine"), eng)
        texe = os.path.join(tmp, "level_audit"); work = {k: list(v) for k, v in d.items()}
        for p in range(passes):
            open(os.path.join(eng, "px_trim.h"), "w").write(write_tables(text, work)); build_audit(eng, texe)
            rows = measure(texe, opt); check_rows(rows, cat); worst = 0.0
            for r in rows:
                a = ARR.get(r["block"])
                if not a or (r["block"], r["name"]) in EXEMPT: continue
                t, m = int(r["type"]), float(r["mean_db"]); worst = max(worst, abs(m))
                work[a][t] = max(-24.0, min(24.0, work[a][t] - m))
            print("pass %d: the largest mean error %.2f dB" % (p + 1, worst))
        open(os.path.join(eng, "px_trim.h"), "w").write(write_tables(text, work)); build_audit(eng, texe)
        rows = measure(texe, opt); check_rows(rows, cat)
        print("proposal: the largest mean error %.2f dB" % max(abs(float(r["mean_db"])) for r in rows if r["block"] in ARR and (r["block"], r["name"]) not in EXEMPT))
    open(out, "w").write(write_tables(text, work)); print("proposed table written to %s (engine/px_trim.h unchanged); --apply it only after listening" % os.path.relpath(out, ROOT))
main()

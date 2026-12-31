#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# A whole freeze in one command: freeze.py from nothing on three kinds of audio (the loops, YAFX's own quick file, that with the siren), two fits
# from each; the best polished on the long file with the knob; of all of them the one with the least EQ error on playing no fit has heard: the
# second halves of three of the owner's tracks and three loops, with the guitar's volume at 10, 6 and 4. (assets/New stays the test: not used here.)
#   best.py CHAIN NAME STAGES OUT.json [--jobs 15] [--polish 2] [--again]      --again: keep the attempts there are, only pick
# Needs make_training.py run once. The attempts stay in build/freeze/tries/.
import argparse, json, os, subprocess, sys, time, warnings
for k in ("VECLIB_MAXIMUM_THREADS", "OMP_NUM_THREADS"): os.environ.setdefault(k, "1")
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from scipy import signal
import fit_chain as f
from eq_compare import MY, AT, loud
from knob import turn
from trial import cab
warnings.filterwarnings("ignore", category=RuntimeWarning)      # (Accelerate's matmul raises false ones)
HERE = os.path.dirname(os.path.abspath(__file__)); TRIES = os.path.join(f.OUT, "tries")
HELD = [(MY + n + ".wav", a, a + 7, AT) for n, a in (("Solo", 9.5), ("Muting and Unmuting", 9.5), ("Heavy fast riff", 13.5))] + [(q, .3, 5.3, f.IN) for q in f.VAL]
KNOBS = (10, 6, 4)
OK = (f.BANDS[:-1] >= 75) & (f.BANDS[1:] <= 8500)
AUDIO = {"loops": None, "own": "yafx-train-quick.wav", "siren": "yafx-train-quick-siren.wav"}


def judge(job):
    """every candidate on one piece at one knob setting: EQ error, loudness error, dynamics error"""
    rs, (path, a, b, level), k = job
    ir = cab(); thru = lambda z: signal.fftconvolve(z, ir)[:len(z)]
    x = turn(f.wav(path, level=level)[int(a * f.SR):int(b * f.SR)], k)
    y = thru(f.chain(rs[0]["chain"], x)); la = loud(y); A = f.ltas(y) - la; T = f.Target(y); o = []
    for r in rs:
        z = thru(f.amp(r["values"], r["stages"], x)); lb = loud(z); d = (f.ltas(z) - lb - A)[OK]
        o.append((np.sqrt((d * d).mean()), abs(lb - la), T.score(z * 10 ** ((la - lb) / 20))["dynamics"]))
    return np.nan_to_num(np.array(o), nan=99.0, posinf=99.0)


def rank(ex, rs):
    """each candidate's means and its score, the least first"""
    q = np.mean(list(ex.map(judge, [(rs, h, k) for h in HELD for k in KNOBS])), 0)
    for r, z in zip(rs, q): r["eq"], r["loud"], r["dyn"] = map(float, z); r["score"] = float(z @ [1, .3, .15])
    return sorted(rs, key=lambda r: r["score"])


def together(cmds):
    ps = [subprocess.Popen([sys.executable, *map(str, c)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True) for c in cmds]
    for p, c in zip(ps, cmds):
        o = p.communicate()[0]
        if p.returncode: sys.exit(f"{' '.join(map(str, c))} failed:\n{o}")


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("chain"); ap.add_argument("name"); ap.add_argument("stages", type=int); ap.add_argument("out")
    ap.add_argument("--jobs", type=int, default=15); ap.add_argument("--polish", type=int, default=2); ap.add_argument("--again", action="store_true")
    a = ap.parse_args(); t0 = time.time(); os.makedirs(TRIES, exist_ok=True)
    at = lambda what: os.path.join(TRIES, f"{a.chain}_{a.stages}_{what}.json"); wav = lambda n: os.path.join(f.OUT, n)
    if not a.again:
        together([[os.path.join(HERE, "freeze.py"), a.chain, a.name, a.stages, at(k), "--halve", "--jobs", max(1, a.jobs // 3)] + (["--wav", wav(w)] if w else []) for k, w in AUDIO.items()])
    rs = [{**r, "from": k} for k in AUDIO for r in json.load(open(at(k)))]; t1 = time.time()
    with ProcessPoolExecutor(a.jobs) as ex:
        rs = rank(ex, rs); top = rs[:a.polish]; t2 = time.time()
        if not a.again:
            for i, r in enumerate(top): json.dump([r], open(at(f"in{i}"), "w"))
            together([[os.path.join(HERE, "polish.py"), at(f"in{i}"), a.name, at(f"polished{i}"), "--wav", wav("yafx-train-2.wav"), "--jobs", max(1, a.jobs // len(top))] for i in range(len(top))])
        rs = rank(ex, rs + [{**r, "from": r["from"] + ", polished"} for r in (json.load(open(at(f"polished{i}"))) for i in range(len(top)))])
    json.dump(rs, open(a.out, "w"))
    for r in rs[:4]: print(f"  {r['score']:.2f}  EQ {r['eq']:.2f}  loudness {r['loud']:.2f}  dynamics {r['dyn']:.2f}  {r['start']}, {r['limits']}, {r['from']}")
    print(f"{a.name}: {time.time() - t0:.0f} s (starts {t1 - t0:.0f}, picking {t2 - t1:.0f})", flush=True)


if __name__ == "__main__":
    main()

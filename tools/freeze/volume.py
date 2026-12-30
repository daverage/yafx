#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Does a frozen chain follow the guitar's volume knob like the original? Held-out clips and a sine from +6 to -30 dB, behind the 4x12 V30.
#   volume.py [--tag _trial] [CHAIN ...]
# tone: rms dB of the spectrum, level taken out; loud: how much louder the frozen one is; dirt: harmonics of a 196 Hz note against it, original > frozen (dB)
import argparse, glob, json, os, warnings
warnings.filterwarnings("ignore", category=RuntimeWarning)
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from scipy.signal import fftconvolve
import fit_chain as f
from trial import cab
DB = (6, 0, -6, -12, -18, -24, -30)
T = np.arange(f.SR) / f.SR


def dirt(y):
    s = np.abs(np.fft.rfft(y[-f.SR // 2:] * np.hanning(f.SR // 2))) ** 2          # 2 Hz a bin
    h = [s[98 * k - 3:98 * k + 4].sum() for k in range(1, 26)]
    return 10 * np.log10(sum(h[1:]) / h[0] + 1e-9)


def run(job):
    c, tag = job
    ir, x, out = cab(), f.clip(f.VAL, 3), []
    thru = lambda z: fftconvolve(z, ir)[:len(z)]
    fits = json.load(open(os.path.join(f.OUT, c + tag + ".json")))["fits"]
    for r in sorted(fits, key=lambda r: r["stages"]):
        rows = []
        for d in DB:
            g = 10 ** (d / 20)
            a, b = thru(f.chain(c, x * g)), thru(f.amp(r["values"], r["stages"], x * g))
            e = f.ltas(b) - f.ltas(a)
            s = 0.1 * g * np.sin(2 * np.pi * 196 * T)
            rows.append([float((e - e.mean()).std()), float(10 * np.log10((b * b).mean() / (a * a).mean())), dirt(f.chain(c, s)), dirt(f.amp(r["values"], r["stages"], s)),
                         float(10 * np.log10((a * a).mean()))])
        out.append((c, r["stages"], rows))
    return out


if __name__ == "__main__":
    ap = argparse.ArgumentParser(); ap.add_argument("chains", nargs="*"); ap.add_argument("--tag", default="_trial"); a = ap.parse_args()
    cs = a.chains or [c for c in f.CHAINS if os.path.exists(os.path.join(f.OUT, c + a.tag + ".json"))]
    with ProcessPoolExecutor(6) as ex:
        res = [q for z in ex.map(run, [(c, a.tag) for c in cs]) for q in z]
    json.dump({"db": DB, "rows": res}, open(os.path.join(f.OUT, "volume" + a.tag + ".json"), "w"))
    print(f"{'guitar volume, dB':31}" + "".join(f"{d:>9}" for d in DB))
    for c, n, r in res:
        print(f"{c:24} {n} tone" + "".join(f"{q[0]:9.2f}" for q in r)); print(f"{'':26} loud" + "".join(f"{q[1]:+9.1f}" for q in r))
        print(f"{'':26} dirt" + "".join(f"{q[2]:5.0f}>{q[3]:3.0f}" for q in r))

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Original against frozen, the EQ: 1/6-octave spectra behind the 4x12 V30 with the loudness (K-weighted) matched first, and that loudness apart.
#   eq_compare.py FITS.json OUT.json        FITS: [{"chain", "name", "stages", "values"}], values as the fitter's (not a slot's)
import json, os, sys
for k in ("VECLIB_MAXIMUM_THREADS", "OMP_NUM_THREADS"): os.environ.setdefault(k, "1")
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from scipy import signal
import fit_chain as f
from trial import cab
from knob import turn
MY = "assets/My Sounds/"
TRACKS = {"Solo": MY + "Solo.wav", "Muting": MY + "Muting and Unmuting.wav", "Heavy riff": MY + "Heavy fast riff.wav"}
AT = 0.5                                                # a file's level at the engine's input, as reamped (firmware/px_uaudio.h)
VOL = (0, -9, -18)
SKIP = {"Muting": 9.5, "Heavy riff": 13.5, "Solo": 9.5} if os.environ.get("SPLIT") else {"Muting": 6, "Heavy riff": 6}                 # refit.py hears seconds 2 to 6 of these
CUT = {}                                                # a track's pieces (s), run through whole and then cut: what came before counts
if os.environ.get("NEW"):                               # the owner's test set of 2026-12-30: never to be trained on
    N = "assets/New/"; KN = N + "Guitar Volume 100 then lowered then back.wav"
    TRACKS = {"Fast riff": N + "Fast Riff.wav", "Palm mutes": N + "Just Palm Mutes.wav", "Mute, open": N + "Mute and Open.wav", "Chords": N + "Open Chords.wav", "New solo": N + "Solo.wav", "Knob up": KN, "Knob down": KN}
    SKIP, VOL = {}, (0,); CUT = {"Knob up": ((1, 4), (13, 16)), "Knob down": ((4, 10), (16.5, 20), (22, 29))}
K = (([1.5308412300, -2.6509799952, 1.1690790799], [1, -1.6636551132, 0.7125954281]), ([1, -2, 1], [1, -1.9891696736, 0.9891990357]))


def loud(y):                                            # as BS.1770: 0.4 s blocks, the quiet ones left out
    for b, a in K: y = signal.lfilter(b, a, y)
    q = np.convolve(y * y, np.ones(17640) / 17640, "valid")[::4410]
    q = q[q > 1e-9]; q = q[q > q.mean() * .1]
    return float(10 * np.log10(q.mean()))


def one(job):
    r, t, v = job
    ir = cab()
    thru = lambda z: signal.fftconvolve(z, ir)[:len(z)]
    x = f.wav(TRACKS[t], level=AT)[int(SKIP.get(t, 0) * f.SR):]
    x = turn(x, {0: 10, -9: 6, -18: 4}[v]) if os.environ.get("KNOB") else x * 10 ** (v / 20)      # KNOB=1: the guitar's own volume at 10, 6 and 4
    a, b = thru(f.chain(r["chain"], x)), thru(f.amp(r["values"], r["stages"], x))
    if t in CUT: a, b = (np.concatenate([y[int(p * f.SR):int(q * f.SR)] for p, q in CUT[t]]) for y in (a, b))
    la, lb = loud(a), loud(b)
    A, B = f.ltas(a) - la, f.ltas(b) - lb
    m = (f.BANDS[:-1] >= 75) & (f.BANDS[1:] <= 8500)
    d = (B - A)[m]
    return {"name": r["name"], "track": t, "vol": v, "loud": lb - la, "dyn": f.Target(a).score(b * 10 ** ((la - lb) / 20))["dynamics"], "rms": float(np.sqrt((d * d).mean())), "worst": float(d[np.abs(d).argmax()]),
            "worst_hz": float(np.sqrt(f.BANDS[:-1] * f.BANDS[1:])[m][np.abs(d).argmax()]), "orig": A.tolist(), "frz": B.tolist()}


def main():
    fits = json.load(open(sys.argv[1]))
    with ProcessPoolExecutor(10) as ex:
        rs = list(ex.map(one, [(r, t, v) for r in fits for t in TRACKS for v in VOL]))
    json.dump({"hz": np.sqrt(f.BANDS[:-1] * f.BANDS[1:]).tolist(), "rows": rs}, open(sys.argv[2], "w"))
    for r in rs: print(f"{r['name']:9} {r['track']:11}{r['vol']:4} dB  EQ rms {r['rms']:.2f}  worst {r['worst']:+.1f} at {r['worst_hz']:5.0f} Hz  loudness {r['loud']:+.1f}")
    H = np.array(json.load(open(sys.argv[2]))["hz"])
    print("\nmean EQ error, all tracks, full volume (frozen - original, loudness matched)\n" + " " * 9 + "".join(f"{h:6.0f}" for h in H[1:-3:3]))
    for n in dict.fromkeys(r["name"] for r in rs):
        print(f"{n:9}" + "".join(f"{q:+6.1f}" for q in np.mean([np.subtract(r["frz"], r["orig"]) for r in rs if r["name"] == n and r["vol"] == 0], 0)[1:-3:3]))


if __name__ == "__main__":
    main()

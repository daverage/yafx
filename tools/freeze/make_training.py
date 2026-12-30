#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# YAFX's own training file for a freeze, from the owner's dry recordings (never committed): build/freeze/yafx-train.wav, 44.1 kHz, 24 bits.
# The second half of the three newest tracks is left out: it is the test (eq_compare.py with SPLIT=1).
import os, numpy as np, soundfile as sf
from scipy import signal
import fit_chain as f
from knob import turn
MY = os.path.join(f.ROOT, "assets/My Sounds/")
# file, from, to (s), peak it is brought to (None: as recorded), tilt: dB at the lows / the highs, as another guitar or pickup would
PARTS = [("Muting and Unmuting", 0, 9, None, 0, 0), ("Heavy fast riff", 0, 13, None, 0, 0), ("Solo", 1, 9, None, 0, 0),
         ("DI", 0, 15.4, .45, 0, 0), ("Dry", 0, 8.4, .40, 0, 0), ("Dry 2", 0, 4.5, .35, 0, 0),
         ("Heavy fast riff", 6, 12, None, 7, -3), ("DI", 2, 8, .45, 7, -3), ("Muting and Unmuting", 3, 7, None, -3, 5)]
QUICK = [("Muting and Unmuting", 2, 5), ("Heavy fast riff", 2, 6), ("Solo", 3, 6.5), ("DI", 3, 7), ("Dry", 1, 4)]


def piece(n, a, b, peak, lo, hi):
    x, r = sf.read(MY + n + ".wav", always_2d=True); x = x[:, 0]
    if peak: x = x * peak / np.abs(x).max()
    x = signal.resample_poly(x[int(a * r):int(b * r)], 147, 160) if r == 48000 else x[int(a * r):int(b * r)]
    on = np.flatnonzero(np.abs(x) > 2e-3); x = x[max(0, on[0] - 2000):on[-1] + 8000]
    if lo or hi:                                        # one-pole shelves at 200 Hz and 2 kHz
        L, H = signal.sosfilt(signal.butter(1, 200, fs=f.SR, output="sos"), x), signal.sosfilt(signal.butter(1, 2000, "high", fs=f.SR, output="sos"), x)
        x = x + (10 ** (lo / 20) - 1) * L + (10 ** (hi / 20) - 1) * H
        x *= min(1, .5 / np.abs(x).max())
    w = np.ones(len(x)); w[:220] = np.linspace(0, 1, 220); w[-2000:] = np.linspace(1, 0, 2000)
    return np.concatenate([x * w, np.zeros(f.SR // 4)])


# the knob, on playing: a phrase, and where the volume stands
KNOB = [("Muting and Unmuting", 3, 7, 8), ("Heavy fast riff", 7, 11, 6), ("DI", 3, 7, 6), ("Solo", 4, 8, 7), ("Heavy fast riff", 1, 4, 4), ("Muting and Unmuting", 5, 8, 4)]


def pluck(hz, s, hard, rng):
    """one string, plucked (Karplus and Strong, tuned between samples), seen by a pickup 1/7 along"""
    n, d = int(s * f.SR), f.SR / hz - .5; k = int(d); fr = d - k
    b = signal.lfilter([hard], [1, hard - 1], rng.uniform(-1, 1, k + 2)); e = np.zeros(n); e[:k + 2] = b - b.mean()
    g = 10 ** (-3 / (hz * (3.5 if hz < 300 else 2.0)))      # to -60 dB in so many seconds
    a = np.zeros(k + 3); a[0] = 1; a[k:k + 3] -= g * np.array([(1 - fr) * .5, .5, fr * .5])
    y = signal.lfilter([1], a, e); t = max(1, k // 7)
    return y - np.concatenate([np.zeros(t), y[:-t]])


def made():
    """what playing leaves thin: every register at three strengths, power chords low down, and a slow sweep stepped in level"""
    rng, o = np.random.default_rng(1), []
    E2 = 82.41; fade = lambda x: x * np.minimum(1, np.minimum(np.arange(len(x)) / 60, np.arange(len(x))[::-1] / 1500))
    for i, st in enumerate((0, 3, 7, 12, 15, 19, 24, 28, 31, 36, 40, 45)):      # E2 to C#6
        y = fade(pluck(E2 * 2 ** (st / 12), .55, (.25, .5, .9)[i % 3], rng)); o.append(y / np.abs(y).max() * (.12, .5, .25)[(i * 2) % 3])
    for st, pk in ((0, .5), (3, .15), (5, .5), (-2, .3)):
        y = sum(pluck(E2 * 2 ** ((st + q) / 12), .9, .6, rng) for q in (0, 7, 12)); y = fade(y); o.append(y / np.abs(y).max() * pk)
    t = np.arange(int(1.5 * f.SR)) / f.SR
    for pk in (.02, .08, .3): o.append(fade(pk * np.sin(2 * np.pi * 70 * 1.5 / np.log(100) * (100 ** (t / 1.5) - 1))))
    return np.concatenate(o)


def siren():
    """8 s: a tone going 70 Hz - 7 kHz - 70 Hz every 1.3 s while it swells from -30 dB to full and back; then two of them, a fifth apart"""
    t = np.arange(4 * f.SR) / f.SR
    up = 0.5 - 0.5 * np.cos(2 * np.pi * t / (4 / 3)); hz = 70 * 100 ** up          # three rounds in 4 s
    ph = 2 * np.pi * np.cumsum(hz) / f.SR; swell = 10 ** (-1.5 * np.abs(1 - t / 2))
    fade = np.minimum(1, np.minimum(np.arange(len(t)), np.arange(len(t))[::-1]) / 500)
    return np.concatenate([.45 * swell * fade * np.sin(ph), .225 * swell * fade * (np.sin(ph) + np.sin(1.5 * ph + 1))])


if __name__ == "__main__":
    pk = {p[0]: p[3] for p in PARTS}
    for out, ps in (("yafx-train.wav", PARTS), ("yafx-train-2.wav", PARTS), ("yafx-train-quick.wav", [(n, a, b, pk[n], 0, 0) for n, a, b in QUICK])):
        x = np.concatenate([piece(*p) for p in ps])
        if out == "yafx-train-2.wav": x = np.concatenate([x] + [turn(piece(n, a, b, pk[n], 0, 0), k) for n, a, b, k in KNOB] + [made()])
        sf.write(os.path.join(f.OUT, out), x, f.SR, "PCM_24")
        F, P = signal.welch(x, f.SR, nperseg=8192); t = P[F > 40].sum()
        print(f"{out}: {len(x) / f.SR:.0f} s, peak {np.abs(x).max():.2f}, 75-150 Hz {100 * P[(F >= 75) & (F < 150)].sum() / t:.0f} %, over 2 kHz {100 * P[F > 2000].sum() / t:.1f} %")
    q, r = sf.read(os.path.join(f.OUT, "yafx-train-quick.wav")); sf.write(os.path.join(f.OUT, "yafx-train-quick-siren.wav"), np.concatenate([q, siren()]), r, "PCM_24")

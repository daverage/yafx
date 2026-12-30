#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# A guitar's volume knob on a recording made at 10: humbucker (4.2 H, 8 k, 110 pF, its iron's losses as 250 k), 500 k tone and 500 k audio volume pot, 500 pF of cable, 1 M input. The recording
# already holds the circuit at 10, so it gets the ratio of the two. python3 knob.py prints it.
import numpy as np
SR = 44100


def circuit(f, knob):
    s = 2j * np.pi * f; P = 500e3; a = 1.0 if knob >= 10 else (10 ** (knob / 10 * 1.9) - 1) / (10 ** 1.9 - 1)   # an audio taper: about 11 % at 5
    par = lambda *z: 1 / sum(1 / q for q in z)
    low = par(max(a * P, 1.0), 1 / (s * 500e-12), 1e6); top = (1 - a) * P
    load = par(top + low, 1 / (s * 110e-12), 500e3 + 1 / (s * 22e-9))      # and the tone control, at 10
    return load / (load + 8e3 + par(s * 4.2, 250e3)) * low / (top + low)


def turn(x, knob):
    if knob >= 10: return x.copy()
    n = 1 << int(np.ceil(np.log2(len(x) + 8192))); f = np.maximum(np.fft.rfftfreq(n, 1 / SR), 1.0)
    return np.fft.irfft(np.fft.rfft(x, n) * circuit(f, knob) / circuit(f, 10), n)[:len(x)]


if __name__ == "__main__":
    F = np.array([100., 500, 1000, 2000, 3000, 5000, 8000]); print("knob", *F.astype(int))
    for k in (8, 7, 6, 5, 4, 3, 2): print(k, *(f"{20 * np.log10(abs(z)):+.1f}" for z in circuit(F, k) / circuit(F, 10)))

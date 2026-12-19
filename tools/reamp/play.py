#!/usr/bin/env python3
"""Play a WAV into the pedal's USB audio (reamp mode must be on, tools/listen.mjs does that); nothing is recorded to a file.
  python3 tools/reamp/play.py FILE.wav [--peak-db -6] [--tail 1.0]   (the pedal's output is what you hear)"""
import argparse, time
from math import gcd
import numpy as np, sounddevice as sd, soundfile as sf
RATE = 44100
ap = argparse.ArgumentParser(); ap.add_argument("source"); ap.add_argument("--peak-db", type=float, default=-6.0); ap.add_argument("--tail", type=float, default=1.0)
a = ap.parse_args()
devs = [(i, d) for i, d in enumerate(sd.query_devices()) if "yafx" in d["name"].lower() or "openpocket" in d["name"].lower()]
din = next((i for i, d in devs if d["max_input_channels"] >= 2), None); dout = next((i for i, d in devs if d["max_output_channels"] >= 2), None)
if din is None or dout is None: ap.exit(1, "no YAFX USB audio device (USB AUDIO on?)\n")
x, sr = sf.read(a.source, dtype="float32", always_2d=True); x = x[:, 0]
if sr != RATE:
    from scipy.signal import resample_poly
    g = gcd(RATE, sr); x = resample_poly(x, RATE // g, sr // g).astype(np.float32)
pk = float(np.max(np.abs(x)) or 1.0); x = x * np.float32(10 ** (a.peak_db / 20) / pk)
play = np.zeros((int(0.5 * RATE) + len(x) + int(a.tail * RATE), 2), np.float32); play[int(0.5 * RATE):int(0.5 * RATE) + len(x), 0] = x
pos = [0]
def ocb(o, n, t, st):
    k = pos[0]; m = max(0, min(n, len(play) - k)); o[:] = 0; o[:m] = play[k:k + m]; pos[0] += n
ins = sd.InputStream(device=din, channels=2, samplerate=RATE, blocksize=4096, latency="high", callback=lambda i, n, t, s: None, dtype="float32")
outs = sd.OutputStream(device=dout, channels=2, samplerate=RATE, blocksize=4096, latency="high", callback=ocb, dtype="float32")
ins.start(); outs.start()
while pos[0] < len(play) + 4096: time.sleep(0.05)
outs.stop(); ins.stop()

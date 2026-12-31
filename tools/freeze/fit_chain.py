#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Freeze, the experiment: a whole chain (boost, valve, drive, amp or NAM) replaced by ONE fitted amp of the engine's own kind.
# The chain is rendered by the engine at three playing levels; least squares moves the amp's numbers until it answers like the chain at all
# three with one gain (so cleaning up counts). Needs numpy, scipy and build/freeze/lib.so (its line is in tests/fit/freezelib.c).
#   fit_chain.py --selftest | --list | CHAIN [--nfev 8]        writes build/freeze/CHAIN.json (clips: ab_clips.py)
import argparse, ctypes, json, os, sys, time, wave
from multiprocessing import get_context
import numpy as np
from scipy import fft, signal
from scipy.optimize import least_squares

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "build", "freeze")
SR, IN = 44100, 0.15                                   # a loop's level at the pedal's input, as tools/demo_render.c
LEVELS = (-12.0, 0.0, 6.0)                             # dB: guitar volume down, normal, digging in
D = None                                               # a type's default settings
CHAINS = {   # name: (valve drive or None, [(block, type, settings or NAM model)])
    "nam_6505": (None, [("AMP", "NAM", 11)]),
    "rm_valve_nam59": (50, [("BST", "RANGE MASTER", D), ("AMP", "NAM", 2)]),
    "klon_jcm900": (None, [("DRV", "KLON", D), ("AMP", "JCM900 A", [50] * 5)]),
    # the trial of varied chains (trial.py), in the order played; a NAM is its model, or [model, gain, bass, mid, treble]
    "ep_twin": (None, [("BST", "EP BOOST", [40, 0, 50, 50, 50]), ("AMP", "TWIN", [60, 50, 50, 55, 50])]),
    "valve_twin": (60, [("AMP", "TWIN", [40, 50, 50, 50, 50])]),
    "eq_ac15": (None, [("EQ", "PARAMETRIC", [45, 55, 65, 50, 55]), ("AMP", "AC15 TB", [60, 50, 50, 50, 50])]),
    "rm_ac15": (None, [("BST", "RANGE MASTER", D), ("AMP", "AC15 TB", [55, 50, 50, 50, 50])]),
    "klon_eq_ac15": (None, [("DRV", "KLON", [35, 55, 60, 50, 50]), ("EQ", "GRAPHIC 5", [40, 50, 60, 60, 50]), ("AMP", "AC15 TB", [50] * 5)]),
    "sig_jcm2000": (None, [("BST", "SIGNATURE", D), ("AMP", "JCM2000", [55, 50, 50, 50, 50])]),
    "ts9_mark4": (None, [("DRV", "TS9", [35, 55, 65, 50, 50]), ("AMP", "MARK IV", [55, 45, 50, 55, 50])]),
    "ts9_5150": (None, [("DRV", "TS9", [10, 60, 80, 50, 50]), ("AMP", "5150", [60, 50, 45, 55, 55])]),
    "hm2_5150": (None, [("DRV", "SWEDE HM-2", [80, 80, 80, 50, 50]), ("AMP", "5150", [35, 50, 50, 50, 50])]),
    "fuzz_twin": (None, [("DRV", "FUZZ FACE", D), ("AMP", "TWIN", [35, 50, 50, 50, 50])]),
    "sifuzz_shirley": (None, [("DRV", "FUZZ FACE", [75, 45, 80, 50, 100]), ("AMP", "SHIRLEY", [45, 50, 50, 50, 50])]),
    "ts9_eq_bst_jcm900": (None, [("DRV", "TS9", [40, 50, 55, 50, 50]), ("EQ", "PARAMETRIC", [40, 50, 65, 50, 50]), ("BST", "EP BOOST", [30, 0, 50, 50, 50]), ("AMP", "JCM900 A", [50] * 5)]),
    "bst_m77_eq_promod": (None, [("BST", "BMBOOST", D), ("DRV", "M77 OD", [45, 50, 50, 50, 50]), ("EQ", "GRAPHIC 5", [45, 40, 55, 60, 50]), ("AMP", "PRO MOD", [50] * 5)]),
    "nam_twin": (None, [("AMP", "NAM", 0)]),
    "nam_ac15": (None, [("AMP", "NAM", 1)]),
    "nam_mark4_hot": (None, [("AMP", "NAM", [7, 75, 45, 60, 55])]),
    "ts9_nam_jcm900": (None, [("DRV", "TS9", [30, 50, 65, 50, 50]), ("AMP", "NAM", 4)]),
    "fuzz_nam_ac15": (None, [("DRV", "FUZZ FACE", D), ("AMP", "NAM", 1)]),
    "bst_klon_eq_nam_shirley": (None, [("BST", "EP BOOST", [25, 0, 50, 50, 50]), ("DRV", "KLON", D), ("EQ", "PARAMETRIC", [45, 50, 60, 50, 55]), ("AMP", "NAM", 5)]),
    "valve_max_klon_nam_jvm": (50, [("BST", "MAXIMIZER", D), ("DRV", "KLON", [30, 50, 55, 50, 50]), ("AMP", "NAM", 8)]),
    "nam_5150_eq": (None, [("AMP", "NAM", 10), ("EQ", "PARAMETRIC", [60, 45, 30, 50, 60])]),
}
AMPS = ["TWIN", "AC15 TB", "JCM900 A", "JCM2000", "MARK IV", "SHIRLEY", "PRO MOD", "5150"]
COST = {2: "about 20", 3: 24.0, 4: 27.8}               # % of a block at 360 MHz, docs/pxcost.js (2 stages: between TWIN's 1 and 3)
NAMES = ([f"{a}{i}" for a in ("g", "bias", "lp", "hp") for i in range(4)] + ["tight", "bright", "bright_db", "bass", "bass_db", "mid", "midq",
         "scoop", "treb", "treb_db", "pres", "pres_db", "res", "res_db", "vf", "vdb", "sag", "pw", "out_db"])
LIM = {"g": (0.03, 60), "bias": (-0.6, 0.6), "lp": (1000, 21000), "hp": (5, 800), "tight": (10, 600), "bright": (400, 9000), "bright_db": (-12, 24),
       "bass": (50, 500), "bass_db": (-15, 15), "mid": (150, 2500), "midq": (0.2, 2.5), "scoop": (-20, 15), "treb": (700, 9000), "treb_db": (-18, 18),
       "pres": (1500, 12000), "pres_db": (-15, 15), "res": (40, 300), "res_db": (-10, 12), "vf": (300, 9000), "vdb": (-18, 18),
       "sag": (0, 200), "pw": (0.3, 8), "out_db": (-60, 60)}
LOG = {"g", "lp", "hp", "tight", "bright", "bass", "mid", "midq", "treb", "pres", "res", "vf", "pw"}
# EXT=1, an experiment: a richer frozen amp, two more filters before its first stage and one after its last (the engine does not have them)
EXT = ["xls", "xls_db", "xpk", "xpkq", "xpk_db", "ypk", "ypkq", "ypk_db"]
NEUTRAL = [150.0, 0.0, 800.0, 0.7, 0.0, 900.0, 1.0, 0.0]
LIM.update(xls=(50, 900), xls_db=(-24, 12), xpk=(100, 5000), xpkq=(0.3, 3), xpk_db=(-15, 15), ypk=(100, 6000), ypkq=(0.4, 4), ypk_db=(-12, 12))
LOG |= {"xls", "xpk", "xpkq", "ypk", "ypkq"}
if os.environ.get("EXT"): NAMES = NAMES + EXT
kind = lambda n: n[:-1] if n[-1].isdigit() else n

lib = ctypes.CDLL(os.path.join(OUT, "lib.so"))
FP = ctypes.POINTER(ctypes.c_float)
f32 = lambda x: np.ascontiguousarray(x, dtype=np.float32)
ptr = lambda a: a.ctypes.data_as(FP)


LEAD = 11008                                           # samples of silence first, not returned: a NAM clicks as it starts


def chain(name, x):
    valve, blocks = CHAINS[name]
    rows = []
    for b, t, q in blocks:
        bi, ti = ctypes.c_int(), ctypes.c_int()
        if lib.fz_find(b.encode(), t.encode(), ctypes.byref(bi), ctypes.byref(ti)):
            sys.exit(f"no {b} {t}")
        if t == "NAM":
            q = [lib.fz_nam_knob(q), 50, 50, 50, 50] if isinstance(q, int) else [lib.fz_nam_knob(q[0]), *q[1:]]
        elif q is None:
            a = (ctypes.c_int * 5)()
            lib.fz_defaults(bi, ti, a)
            q = list(a)
        rows += [bi.value, ti.value, *q]
    x = f32(np.concatenate([np.zeros(LEAD), x])); y = np.zeros(len(x), np.float32)
    lib.fz_chain((ctypes.c_int * len(rows))(*rows), len(rows) // 7, -1 if valve is None else valve, ptr(x), ptr(y), len(x))
    return y[LEAD:].astype(float)


def rbj(shelf, hz, q, db):
    A, w = 10 ** (db / 40), 2 * np.pi * hz / SR; c, al = np.cos(w), np.sin(w) / 2 / q
    if not shelf: return np.array([1 + al * A, -2 * c, 1 - al * A]), np.array([1 + al / A, -2 * c, 1 - al / A])
    r = 2 * np.sqrt(A) * al
    return A * np.array([(A + 1) - (A - 1) * c + r, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - r]), np.array([(A + 1) + (A - 1) * c + r, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - r])


def amp(v, n, x):
    if len(v) > 35:
        e = [float(q) for q in v[35:]]; run = lambda c, z: signal.lfilter(c[0] / c[1][0], c[1] / c[1][0], z)
        return run(rbj(0, e[5], e[6], e[7]), amp(v[:35], n, run(rbj(0, e[2], e[3], e[4]), run(rbj(1, e[0], .7, e[1]), x))))
    v, x = f32(v), f32(np.concatenate([np.zeros(LEAD), x]))
    y = np.zeros(len(x), np.float32)
    lib.fz_amp(ptr(v), n, ptr(x), ptr(y), len(x))
    return y[LEAD:].astype(float)


def row(t):
    v = np.zeros(len(NAMES), np.float32)
    n = lib.fz_row(t, ptr(v))
    return v.astype(float), n


def wav(path, seconds=None, level=IN):
    w = wave.open(os.path.join(ROOT, path))
    b, s, c, r = w.readframes(w.getnframes()), w.getsampwidth(), w.getnchannels(), w.getframerate()
    if s != 2:
        sys.exit(f"{path}: 16 bits only")
    x = np.frombuffer(b, "<i2").reshape(-1, c)[:, 0] / 32768.0
    if r != SR:
        g = np.gcd(r, SR)
        x = signal.resample_poly(x, SR // g, r // g)
    return x[:int(seconds * SR)] * level if seconds else x * level


gap = np.zeros(SR // 2)
FIT = ("assets/loops/riff.wav", "assets/loops/chords.wav", "assets/loops/lead.wav")
VAL = ("assets/loops/chug.wav", "assets/loops/arpeggio.wav", "docs/nam_di.wav")     # never heard by the fit
clip = lambda files, s=5.0: np.concatenate([np.concatenate([wav(f, s), gap]) for f in files])
at_levels = lambda x: [x * 10 ** (d / 20) for d in LEVELS]

BANDS = np.geomspace(60, 14000, 45)
LP15 = signal.butter(1, 15, fs=SR, output="sos")


HANN = {n: signal.get_window("hann", n).astype(np.float32) for n in (4096, 2048, 256)}
BINS = [(np.arange(2049) * SR / 4096 >= a) & (np.arange(2049) * SR / 4096 < b) for a, b in zip(BANDS[:-1], BANDS[1:])]


def power(z, n, mean=False):
    """the power of each half-overlapped frame, a row a frame, in single precision (scipy's stft and welch, at half their time)"""
    s = np.lib.stride_tricks.sliding_window_view(z.astype(np.float32), n)[::n // 2]
    F = fft.rfft((s - s.mean(axis=1, keepdims=True) if mean else s) * HANN[n], axis=1)
    return F.real ** 2 + F.imag ** 2


def ltas(z):
    P = power(z, 4096, True).mean(axis=0, dtype=float) * 2 / (SR * (HANN[4096].astype(float) ** 2).sum())
    return np.array([10 * np.log10(P[m].mean() + 1e-16) if m.any() else 0.0 for m in BINS])


def env(z, top):
    e = 10 * np.log10(np.maximum(signal.sosfilt(LP15, z * z), 1e-14))[::256]
    return np.maximum(e, top - 50.0)


EDGES = {n: np.unique((np.geomspace(3, 700, 60) * n / 2048).astype(int).clip(1)) for n in (2048, 256)}


def spec(z, n, floor=None):
    p = np.add.reduceat(power(z, n) / HANN[n].sum() ** 2, EDGES[n], axis=1).T
    floor = p.mean(axis=1, keepdims=True) * 1e-4 if floor is None else floor         # 40 dB under each band's mean: its silence
    return np.log10(p + floor), floor


class Target:
    def __init__(self, ref):
        self.top = 10 * np.log10(np.maximum(signal.sosfilt(LP15, ref * ref), 1e-14)).max()
        self.L, self.E, self.S = ltas(ref), env(ref, self.top), {n: spec(ref, n) for n in (2048, 256)}
        self.ref = ref

    def residual(self, y):
        r = [2.0 * (ltas(y) - self.L) / 3.0 / np.sqrt(len(self.L)), 1.5 * (env(y, self.top) - self.E) / 6.0 / np.sqrt(len(self.E))]
        for n, (s, fl) in self.S.items():
            r.append(0.7 * ((spec(y, n, fl)[0] - s) / np.sqrt(s.size)).ravel())
        return np.concatenate(r)

    def score(self, y):
        """tone: rms of the 1/6-octave spectrum with the level taken out; level: that level; dynamics: rms of the envelope; esr: waveform"""
        d = ltas(y) - self.L
        lv = 10 * np.log10((y * y).mean() / (self.ref ** 2).mean())
        return {"tone": float((d - d.mean()).std()), "worst_band": float(np.abs(d - d.mean()).max()), "level": float(lv),
                "dynamics": float(np.sqrt(np.mean((env(y, self.top) - self.E) ** 2))), "esr": esr(y, self.ref)}


def esr(y, r):
    """after the best delay (to 1/4 sample, up to 3 ms) and the best gain"""
    n = 1 << int(np.ceil(np.log2(len(y) * 2)))
    c = np.fft.irfft(np.concatenate([np.fft.rfft(r, n) * np.conj(np.fft.rfft(y, n)), np.zeros(n * 3 // 2)])[:2 * n + 1], 4 * n)
    c = np.abs(np.concatenate([c[:530], c[-530:]])).max() * 4
    return float(1 - c * c / ((y @ y) * (r @ r)))


def fit_one(job):
    name, t, n, nfev, seconds, v0 = job
    t0 = time.time()
    x = at_levels(clip(FIT, seconds))
    tg = [Target(chain(name, z)) for z in x]
    v0 = row(t)[0] if v0 is None else np.array(v0)
    free = [i for i, f in enumerate(NAMES) if i >= 16 or i % 4 < n]
    F = [kind(NAMES[i]) for i in free]
    enc = lambda f, a: np.log(a) if f in LOG else a
    lo, hi = (np.array([enc(f, LIM[f][k]) for f in F]) for k in (0, 1))
    # each number moves in a unit of its range, so one step size suits all
    unit = hi - lo

    def dec(u):
        v = v0.copy()
        for i, f, a in zip(free, F, lo + u * unit):
            v[i] = np.exp(a) if f in LOG else a
        return v
    run = lambda u: [amp(dec(u), n, z) for z in x]
    res = lambda u: np.nan_to_num(np.concatenate([g.residual(y) for g, y in zip(tg, run(u))]), nan=10.0, posinf=10.0, neginf=-10.0)
    u0 = np.array([(enc(f, np.clip(v0[i], *LIM[f])) - a) / b for i, f, a, b in zip(free, F, lo, unit)]).clip(1e-3, 1 - 1e-3)
    y = run(u0)                                        # start at the right loudness
    i = F.index("out_db")
    u0[i] = np.clip(u0[i] + 10 * np.log10((tg[1].ref ** 2).mean() / (y[1] ** 2).mean()) / unit[i], 1e-3, 1 - 1e-3)
    r = least_squares(res, u0, bounds=(0, 1), diff_step=2e-3, max_nfev=nfev, ftol=1e-4, xtol=1e-6)
    return {"start": AMPS[t], "stages": n, "loss0": float((res(u0) ** 2).sum()), "loss": float(2 * r.cost), "nfev": int(r.nfev),
            "values": dec(r.x).tolist(), "seconds": round(time.time() - t0)}


def write(path, z):
    with wave.open(path, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((np.clip(z, -1, 1) * 32767).astype("<i2").tobytes())


def validate(name, r):
    out = []
    for d, z in zip(LEVELS, at_levels(clip(VAL))):
        out.append({"db": d, **Target(chain(name, z)).score(amp(r["values"], r["stages"], z))})
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("chain", nargs="?"); ap.add_argument("--nfev", type=int, default=8); ap.add_argument("--tag", default="", help="added to the result's file name"); ap.add_argument("--rough", type=int, default=12); ap.add_argument("--keep", type=int, default=2)
    ap.add_argument("--selftest", action="store_true"); ap.add_argument("--list", action="store_true"); ap.add_argument("--jobs", type=int, default=6)
    a = ap.parse_args()
    if a.list:
        return print("\n".join(CHAINS))
    if a.selftest:                                     # a table row through fz_amp against the engine's own amp at noon
        x = clip(VAL)
        for t, nm in enumerate(AMPS):
            CHAINS["_"] = (None, [("AMP", nm, [50] * 5)])
            v, n = row(t)
            y, r = amp(v, -n, x), chain("_", x)
            print(f"{nm:8} {n} stages, difference {10 * np.log10(((y - r) ** 2).mean() / (r * r).mean() + 1e-20):.0f} dB, peak {np.abs(r).max():.2f}")
        return
    t0 = time.time()
    say = lambda r: print(f"{r['start']:8} {r['stages']} st  loss {r['loss0']:.3f} -> {r['loss']:.3f}  ({r['nfev']} steps, {r['seconds']} s)  held out: " +
                          "  ".join(f"[{q['db']:+.0f} dB: tone {q['tone']:.2f} level {q['level']:+.1f} dyn {q['dynamics']:.1f} esr {q['esr']:.2f}]" for q in r["val"]), flush=True)
    # every start on short clips, then only the best of each stage count on the full ones
    with get_context("spawn").Pool(a.jobs) as pool:
        rough = sorted(pool.imap_unordered(fit_one, [(a.chain, t, max(2, row(t)[1]), a.rough, 1.6, None) for t in range(len(AMPS))]), key=lambda r: r["loss"])
        print(f"short pass, {time.time() - t0:.0f} s: " + ", ".join(f"{r['start']} {r['loss']:.2f}" for r in rough), flush=True)
        best = [r for n in (3, 4) for r in [q for q in rough if q["stages"] == n][:a.keep]]
        rs = []
        for r in pool.imap_unordered(fit_one, [(a.chain, AMPS.index(r["start"]), r["stages"], a.nfev, 5.0, r["values"]) for r in best]):
            r["val"] = validate(a.chain, r)
            rs.append(r)
            say(r)
    rs.sort(key=lambda r: r["loss"])
    json.dump({"chain": a.chain, "names": NAMES, "levels": LEVELS, "fits": rs}, open(os.path.join(OUT, a.chain + a.tag + ".json"), "w"), indent=1)
    print(f"{a.chain}: best {rs[0]['start']} start, {rs[0]['stages']} stages, {time.time() - t0:.0f} s in all")


if __name__ == "__main__":
    main()

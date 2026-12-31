#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# engine/px_muff_table.h: the clipping stage of the MUFF drive (engine/px_muff.h) solved ahead of time.   python3 tools/gen_muff.py > engine/px_muff_table.h
# The stage of BYOD's BigMuffClippingStage (Jatin Chowdhury, GPL-3.0) is, with v = its output less the bias:  a v + b sinh(v / Vt) = w,
#   a = 1 - A R20 (G17 + G),  b = -A R20 2 Is,  G = 2 (C12 + smoothing 200 pF) fs.   v is an odd function of w: kept over u = w / (w + C), 0 <= u <= 1 - 1 / N.
import math
A, R20, G17, C12, VT, IS2, SR = -10000.0 / 150.0, 100e3, 1.0 / 470e3, 470e-12, 25.85e-3, 2.0 * 2.52e-9, 44100.0
SMOOTH = [("TRIANGLE", 0.155), ("RAM'S HEAD", 0.455), ("RUSSIAN", -0.205)]   # its presets' "smoothing"
N, C = 256, 300.0

def solve(a, b, w):
    lo, hi = 0.0, 2.0
    for _ in range(80):
        m = 0.5 * (lo + hi)
        if a * m + b * math.sinh(m / VT) < w: lo = m
        else: hi = m
    return 0.5 * (lo + hi)

print("/* made by tools/gen_muff.py: do not edit. SPDX-License-Identifier: GPL-3.0-or-later */\n#pragma once")
print(f"#define MUFF_N {N}\n#define MUFF_C {C}f")
print(f"#define MUFF_REST {-solve(1 - A * R20 * G17, -A * R20 * IS2, 0.7):.9g}f   /* v with no signal */")
print(f"static const float MUFF_G[3][2] = {{" + ", ".join("{" + ", ".join(f"{2 * (C12 + s * 200e-12) * SR * o:.9g}f" for o in (2, 4)) + "}" for _, s in SMOOTH) + "};   /* the feedback capacitor, x2 and x4 */")
print(f"static const float MUFF_V[3][2][MUFF_N + 1] = {{")
for name, s in SMOOTH:
    print(f"  {{ /* {name} */")
    for o in (2, 4):
        a, b = 1 - A * R20 * (G17 + 2 * (C12 + s * 200e-12) * SR * o), -A * R20 * IS2
        t = [solve(a, b, C * min(k / N, 1 - 0.25 / N) / (1 - min(k / N, 1 - 0.25 / N))) for k in range(N + 1)]
        print("    {" + ",\n     ".join(", ".join(f"{v:.8g}f" for v in t[i:i + 10]) for i in range(0, N + 1, 10)) + "},")
    print("  },")
print("};")

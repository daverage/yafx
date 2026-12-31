#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# engine/px_omega.h's table: Wright's omega function, o + ln(o) = u: what a diode in a resistive network comes to, without iterating.
#   python3 tools/gen_omega.py > engine/px_omega_table.h
import math
LO, HI, STEPS = -10, 110, 4                            # u from LO to HI, STEPS points a unit
def omega(u):
    o = math.exp(u) if u < 0 else max(u - math.log(u + 1), 0.5)
    for _ in range(60): o -= (o + math.log(o) - u) / (1 + 1 / o)
    return o
v = [omega(LO + k / STEPS) for k in range((HI - LO) * STEPS + 1)]
print("/* made by tools/gen_omega.py: do not edit. SPDX-License-Identifier: GPL-3.0-only */\n#pragma once")
print(f"#define OMEGA_LO {float(-LO)}f\n#define OMEGA_STEPS {float(STEPS)}f\n#define OMEGA_N {len(v) - 1}")
print("static const float OMEGA[OMEGA_N + 1] = {\n    " + ",\n    ".join(", ".join(f"{x:.8g}f" if "." in f"{x:.8g}" or "e" in f"{x:.8g}" else f"{x:.8g}.0f" for x in v[i:i + 12]) for i in range(0, len(v), 12)) + "};")

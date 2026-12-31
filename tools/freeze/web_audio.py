#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# docs/freeze_di.wav: what the browser's freeze fitter plays (docs/pxfreezerun.js has the same list of parts, in samples). The owner's recordings are
# in it with their leave (2026-12-30). Levels are the engine's input. Needs make_training.py run once; prints the parts.
import os, numpy as np, soundfile as sf
import fit_chain as f, refit, freeze
from eq_compare import MY, AT
q = os.path.join(f.OUT, "yafx-train-quick.wav"); s = os.path.join(f.OUT, "yafx-train-quick-siren.wav")
held = lambda n, a, t, lv: np.concatenate([f.wav(n, level=lv)[int(a * f.SR):int((a + t) * f.SR)]])
P = {"loops": refit.material(), "own": freeze.passages(s, False), "ownShort": freeze.passages(q, True),      # own: with the siren behind it
     "loopsShort": np.concatenate([f.wav(z, 1.2, 0.3) for z in f.FIT] + [f.wav(MY + z, level=AT)[2 * f.SR:int(3.2 * f.SR)] for z in ("Muting and Unmuting.wav", "Heavy fast riff.wav")]),
     "pick1": held(MY + "Solo.wav", 9.5, 5, AT), "pick2": held(MY + "Muting and Unmuting.wav", 9.5, 5, AT), "pick3": held(MY + "Heavy fast riff.wav", 13.5, 5, AT), "pick4": held(f.VAL[0], .3, 4, f.IN), "pick5": held(f.VAL[1], .3, 4, f.IN)}
at, o = 0, {}
for k, x in P.items(): o[k] = [at, len(x)]; at += len(x)
x = np.concatenate(list(P.values())); assert np.abs(x).max() < 1
sf.write(os.path.join(f.ROOT, "docs/freeze_di.wav"), x, f.SR, "PCM_16"); print("export const PARTS = " + str(o).replace("'", "") + ";", f"// {len(x) / f.SR:.0f} s")

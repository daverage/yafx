// SPDX-License-Identifier: GPL-3.0-only
// A guitar bed for the cost measurements: the bundled loops (build/bed.wav, made on first use) play into the pedal over USB (reamp mode), in a loop,
// so the load read is the load with a guitar playing, not with silence (Fuzz Face, Mono Synth and others cost more then).
import { execFile, execFileSync } from "node:child_process";
import { existsSync } from "node:fs";
import { fileURLToPath } from "node:url";
const root = fileURLToPath(new URL("..", import.meta.url));
export async function startBed(ed) {
  if (!existsSync(root + "build/bed.wav")) execFileSync("python3", ["-c", `
import soundfile as sf, numpy as np
from math import gcd
from scipy.signal import resample_poly
out = []
for f in ['chords', 'lead', 'chug', 'arpeggio']:
    x, sr = sf.read('assets/loops/%s.wav' % f, dtype='float32', always_2d=True); x = x[:, 0]
    if sr != 44100:
        g = gcd(44100, sr); x = resample_poly(x, 44100 // g, sr // g).astype('float32')
    out.append(x / (abs(x).max() or 1))
sf.write('build/bed.wav', np.concatenate(out * 3), 44100)`], { cwd: root });
  const us = await ed.usbAudio(); if (!us.on) throw new Error("USB AUDIO is off in the pedal (needed for the guitar bed; --silent to skip)");
  await ed.usbAudio(true, { reamp: true });
  let going = true, player = null, failed = "";
  (async () => { while (going && !failed) await new Promise((r) => { player = execFile("python3", ["tools/reamp/play.py", "build/bed.wav", "--peak-db", "-6", "--tail", "0.2"], { cwd: root },
    (e, _out, err) => { if (e && going) { failed = String(err || e.message).trim().split("\n").pop(); console.error("the guitar bed stopped, what follows is measured with silence:", failed); } r(); }); }); })();
  await new Promise((r) => setTimeout(r, 2500));
  if (failed) { await ed.usbAudio(true).catch(() => {}); throw new Error("the guitar bed does not play"); }
  return async () => { going = false; player?.kill?.(); await new Promise((r) => setTimeout(r, 600)); await ed.usbAudio(true).catch(() => {}); };
}

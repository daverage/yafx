#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Renders demo clips for docs/sounds.html (docs/audio/*.mp3) through the engine on the host, from the bundled loops (assets/loops, Guitar-TECHS, CC BY 4.0).
# Needs a C compiler and lame. The older clips were made from other takes and are not in this list.
#   python3 tools/make_demos.py [NAME...]        (none: all)
import os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TWIN = "AMP|TWIN|35|50|50|55|50 + CAB|1x12 US OPEN|50|50|50|0|0"
CAB412 = "CAB|4x12 V30|50|50|50|0|0"
# name: (loop, tail in seconds, blocks); ' + ' between blocks, | between a block's fields
D = {
    "fuzz-face": ("riff", 0.8, "DRV|FUZZ FACE|65|50|50|50|0"),
    "ts9": ("lead", 0.8, "DRV|TS9|60|55|50|0|0 + " + TWIN), "klon": ("riff", 0.8, "DRV|KLON|50|50|50|0|0 + " + TWIN),
    "m77-od": ("chords", 0.8, "DRV|M77 OD|60|50|50|0|0 + " + TWIN), "swede-hm-2": ("chug", 0.8, "DRV|SWEDE HM-2|80|80|80|50|0 + " + TWIN),
    "amp-twin": ("arpeggio", 0.8, TWIN), "amp-ac15": ("chords", 0.8, "AMP|AC15 TB|50|50|50|60|50 + CAB|2x12 BLUE|50|50|50|0|0"),
    "amp-jcm900": ("riff", 0.8, "AMP|JCM900 A|60|50|55|55|50 + CAB|4x12 GREEN|50|50|50|0|0"), "amp-5150": ("chug", 0.8, "GT|TIGHT GATE|40|80|30|0|0 + AMP|5150|60|55|45|55|50 + " + CAB412),
    "nam-clean": ("arpeggio", 2.5, "preset|30"), "nam-lead": ("lead", 2.0, "preset|31"),
    "tape-echo": ("lead", 3.0, "DLY|TAPE EP-3|30|50|40|45|40"), "space-echo": ("riff", 3.0, "DLY|SPACE ECHO|20|50|40|100|30"),
    "memory-man": ("arpeggio", 3.0, "DLY|MEMORY MAN|30|45|45|40|50"), "reverse-delay": ("lead", 2.5, "DLY|REVERSE|40|30|65|0|0"),
    "shimmer": ("chords", 5.0, "REV|SHIMMER|65|50|50|60|0"), "spring": ("riff", 2.5, "REV|SPRING|55|55|45|60|0"),
    "cathedral": ("arpeggio", 5.0, "REV|CATHEDRAL|60|50|45|0|0"), "gated-reverb": ("chug", 1.5, "REV|GATED|45|55|60|0|0"),
    "preset-surf-twin": ("arpeggio", 2.5, "preset|4"), "preset-shimmer-swell": ("chords", 5.0, "preset|5"),
    "preset-80s-clean": ("chords", 2.5, "preset|12"), "preset-smart-thirds": ("lead", 2.0, "preset|18"), "preset-feedback-lead": ("lead", 3.0, "preset|26"),
}
def main():
    os.chdir(ROOT); os.makedirs("build/demos", exist_ok=True); exe = "build/demos/demo_render"
    subprocess.run(["cc", "-O2", "-w", "-Iengine", "-Itools", "tools/demo_render.c", "engine/px_dsp.c", "firmware/px_math.c", "-lm", "-o", exe], check=True)
    def one(n):
        loop, tail, spec = D[n]; w = "build/demos/%s.wav" % n
        args = [a for b in spec.split(" + ") for a in b.split("|")]
        r = subprocess.run([exe, "assets/loops/%s.wav" % loop, w, str(tail), "-24"] + args, check=True, capture_output=True, text=True)
        subprocess.run(["lame", "--quiet", "-m", "m", "-b", "128", w, "docs/audio/%s.mp3" % n], check=True)
        return r.stdout + r.stderr
    with ThreadPoolExecutor(6) as ex:
        for o in ex.map(one, sys.argv[1:] or D): print(o, end="")
if __name__ == "__main__": main()

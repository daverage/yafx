#!/bin/sh
# The repeatable effect-volume audit behind docs/RANKED-UPDATES.md (ticket 26A / 34): every canonical type at its defaults (and the
# synth voices, the factory presets, the output stages) on the five bundled loops, plus the owner's three dry recordings when present
# in assets/My Sounds (not in the repository). Needs cc, python3, numpy, scipy. Works in a scratch directory: build/volume_audit.
#   sh tools/levels/volume_audit/run.sh        ->  build/volume_audit/detail.csv, then python3 extra.py for extras.csv
set -e
SRC=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$SRC/../../.." && pwd); OUT="$ROOT/build/volume_audit"
mkdir -p "$OUT"; cp "$SRC"/probe.c "$SRC"/audit.py "$SRC"/extra.py "$SRC"/stats.py "$OUT"/
cd "$OUT"
case "$(uname)" in Darwin) LIBX=dylib; SH=-dynamiclib;; *) LIBX=so; SH="-shared -fPIC";; esac
sed -e "s#\.\./\.\./\.\./#$ROOT/#g" -e "s#\.\./level_audit.c#$ROOT/tools/levels/level_audit.c#g" -e "s#probe.dylib#probe.$LIBX#g" -i.bak probe.c audit.py extra.py stats.py
cc -O2 -ffp-contract=off -fno-builtin -I"$ROOT/engine" $SH probe.c "$ROOT/engine/px_dsp.c" "$ROOT/firmware/px_math.c" -lm -o probe.$LIBX
python3 audit.py

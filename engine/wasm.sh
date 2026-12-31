#!/bin/sh
# The engine as WebAssembly, for the simulated pedal's sound: tools/sim/px_engine.wasm and, next to it, the SHA-256 of the
# sources it was built from (tests/test_audio.mjs fails when they differ). In the container: tools/op.mjs wasm.
set -e
cd "$(dirname "$0")/.."
SRC="engine/px_wasm.c engine/px_dsp.c firmware/px_math.c"
O=build/wasm; mkdir -p "$O"
for f in $SRC; do
  clang --target=wasm32 -O2 -fno-builtin -ffp-contract=off -DPX_WP4_ERB=0 -nostdlibinc -Iengine -Ifirmware/inc -Wall -Wno-unused-function -c "$f" -o "$O/$(basename "$f" .c).o"
done
wasm-ld --no-entry --strip-all -z stack-size=65536 "$O"/*.o -o tools/sim/px_engine.wasm
# the freeze fitter's, for the web editor (its own file: the simulator does not need it)
FL="--target=wasm32 -O2 -fno-builtin -ffp-contract=off -DPX_WP4_ERB=0 -nostdlibinc -Iengine -Ifirmware/inc -w"
mkdir -p "$O/freeze"
clang $FL -c engine/px_freeze_wasm.c -o "$O/freeze/lib.o"
wasm-ld --no-entry --strip-all -z stack-size=65536 --export=__heap_base --export=fz_find --export=fz_nam_knob --export=fz_defaults --export=fz_chain \
  --export=fz_row --export=fz_slot --export=fz_amp --export=fz_user --export=fz_valve_level "$O/freeze/lib.o" "$O/px_math.o" -o docs/pxfreeze.wasm
chmod 644 docs/pxfreeze.wasm
cat engine/px_freeze_wasm.c tests/fit/freezelib.c engine/px_dsp.c firmware/px_math.c $(ls engine/*.h | LC_ALL=C sort) | sha256sum | cut -d' ' -f1 > tools/freeze/pxfreeze.wasm.sources   # (tests/test_freeze.mjs)
# the hash covers every engine header (px_dsp.c includes them)
cat $SRC $(ls engine/*.h | LC_ALL=C sort) | sha256sum | cut -d' ' -f1 > tools/sim/px_engine.wasm.sources
chmod 644 tools/sim/px_engine.wasm
ls -l tools/sim/px_engine.wasm

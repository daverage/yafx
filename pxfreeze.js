// SPDX-License-Identifier: GPL-3.0-only
// The freeze fitter's engine (docs/pxfreeze.wasm, engine/px_freeze_wasm.c): a chain as the pedal plays it, and one amp from a fitter's 35 numbers.
// Runs in a page, a worker and Node. tools/freeze/ is the same thing in Python; tests/test_freeze.mjs holds the two together.

export const SR = 44100;
const LEAD = 11008;                     // samples of silence first, not returned: a NAM clicks as it starts

export async function freezeEngine(bytes) {
  const { instance } = await WebAssembly.instantiate(bytes, {});
  const X = instance.exports, base = (X.__heap_base.value + 15) & ~15, AT = base + 1024;      // 1 KiB for the numbers, then the audio in, then out
  const room = (end) => { const need = end - X.memory.buffer.byteLength; if (need > 0) X.memory.grow(Math.ceil(need / 65536)); };
  const run = (x, play) => {
    const n = x.length + LEAD, out = AT + 4 * n;
    room(out + 4 * n);
    const a = new Float32Array(X.memory.buffer, AT, n);
    a.fill(0, 0, LEAD); a.set(x, LEAD);
    play(AT, out, n);
    return new Float32Array(X.memory.buffer, out, n).slice(LEAD);
  };
  const text = (at, s) => { const b = new Uint8Array(X.memory.buffer, at, s.length + 1); for (let i = 0; i < s.length; i++) b[i] = s.charCodeAt(i); b[s.length] = 0; };
  room(AT);
  return {
    find(block, type) {
      text(base, block); text(base + 64, type);
      if (X.fz_find(base, base + 64, base + 128, base + 132)) return null;
      return [...new Int32Array(X.memory.buffer, base + 128, 2)];
    },
    namKnob: (model) => X.fz_nam_knob(model),
    defaults(b, t) { X.fz_defaults(b, t, base); return [...new Int32Array(X.memory.buffer, base, 5)]; },
    // a player's own capture, for a chain whose MODEL is a user slot
    user(weights, level, timing) { const p = X.fz_user(level, timing); new Float32Array(X.memory.buffer, p, weights.length).set(weights); },
    valveLevel: (v) => X.fz_valve_level(v),
    // rows: [block, type, five settings] in the order played; valve: its drive, or -1 when off
    chain(rows, valve, x) {
      return run(x, (i, o, n) => { new Int32Array(X.memory.buffer, base, rows.length * 7).set(rows.flat()); X.fz_chain(base, rows.length, valve, i, o, n); });
    },
    // a table amp as the fitter's numbers
    row(t) { const n = X.fz_row(t, base); return { stages: n, values: [...new Float32Array(X.memory.buffer, base, 35)] }; },
    amp(values, stages, x) {
      return run(x, (i, o, n) => { new Float32Array(X.memory.buffer, base, 35).set(values); X.fz_amp(base, stages, i, o, n); });
    },
    // a fit as a slot of the pedal holds it
    slot(values, stages) {
      new Float32Array(X.memory.buffer, base, 35).set(values); X.fz_slot(base, stages, base + 256);
      return new Float32Array(X.memory.buffer, base + 256, 36).slice();
    },
  };
}

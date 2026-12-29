// SPDX-License-Identifier: GPL-3.0-only
// The pedal's engine as WebAssembly (engine/px_wasm.c, tools/sim/px_engine.wasm), on arrays of 128 samples at 44.1 kHz. One
// class for the AudioWorklet (tools/sim/pedal-worklet.js) and the tests. docs/SIMULATOR.md.
export const ENGINE_RATE = 44100;
export const BLOCK = 128;
// tools/calib_levels.py: a guitar at the pedal's level, which a full-scale DI recording reaches at this gain
export const GUITAR_LEVEL = 0.15;
const NAME = 14, NBLK = 14, NPAR = 5;                    // (v75: 10 blocks, v70: 9)

export const PRESET_BYTES = NAME + NBLK * (3 + NPAR) + 10;   // sizeof(px_preset_t)

// `preset` is the sound as `GET /api/state` reports it; the bytes are px_preset_t (engine/px_dsp.h)
// `switched` is what a footswitch is changing now, [control, value] pairs (firmware/px_fsx.h), as the state reports it
export function presetBytes(preset, whammyUnison = false, switched = []) {
  if (switched.length) {
    preset = { ...preset, on: [...preset.on], p: preset.p.map((v) => [...v]) };
    for (const [c, v] of switched) {
      if (c < 50) preset.p[Math.floor(c / NPAR)][c % NPAR] = v;
      else if (c >= 90) preset.on[c - 80] = v;
      else if (c >= 70) preset.p[Math.floor(c / NPAR) - 4][c % NPAR] = v;
      else if (c < 60) preset.on[c - 50] = v;
      else if (c < 64) preset[["valveDrive", "valveLevel", "valveOn", "patchVolume"][c - 60]] = v;
    }
  }
  if (preset.on.length === 9) {          // a nine-block preset (v70..v74): BST added, off, right after the gate in the order
    preset = { ...preset, on: [...preset.on, 0], type: [...preset.type, 0], p: [...preset.p, [50, 0, 0, 0, 0]],
      order: preset.order.flatMap((b) => (b === 0 ? [0, 9] : [b])) };
  }
  if (preset.on.length === 10) {                // a ten-block preset: AMP, CAB, DELAY and REVERB added, off, at the end
    const more = [10, 11, 12, 13];
    preset = { ...preset, on: [...preset.on, 0, 0, 0, 0], type: [...preset.type, 0, 0, 0, 0], p: [...preset.p, ...more.map(() => [50, 50, 50, 50, 50])], order: [...preset.order, ...more] };
  }
  const size = NAME + NBLK * 3 + NBLK * NPAR;           // PX_PRESET_BASE_SIZE
  const b = new Uint8Array(size + 10);
  b.set([...preset.name].slice(0, NAME - 1).map((c) => c.charCodeAt(0)));
  b.set(preset.on, NAME);
  b.set(preset.type, NAME + NBLK);
  b.set(preset.p.flat(), NAME + 2 * NBLK);
  if (whammyUnison) {                                   // the momentary footswitch not held: PITCH WHAMMY at unison, SFX FEEDBACK silent (0.19.3)
    if (preset.on[2] && preset.type[2] === 1) b[NAME + 2 * NBLK + 2 * NPAR] = 50;   // PITCH SHIFT
    if (preset.on[4] && preset.type[4] === 22) b[NAME + 2 * NBLK + 4 * NPAR] = 0;    // SFX FEEDBACK LEVEL
  }
  b.set(preset.order, NAME + 2 * NBLK + NBLK * NPAR);
  b[size] = preset.valveOn ? 1 : 0;
  b[size + 1] = preset.valveDrive ?? 71;
  b[size + 2] = preset.valveLevel ?? 24;
  b[size + 3] = preset.patchVolume ?? 50;
  b.set([preset.rtSplit | 0, preset.rtMerge | 0, preset.rtGa ?? (preset.rtSplit ? 80 : 0), preset.rtGb ?? (preset.rtSplit ? 80 : 0), (preset.rtB | 0) & 127, ((preset.rtB | 0) >> 7) & 127], size + 4);   // D3: parallel routing
  if (preset.type[1] === 4) {
    b[size] = preset.on[1] ? 1 : 0;
    b[size + 1] = preset.p[1][0];
    b[NAME + 1] = b[NAME + NBLK + 1] = 0;
    b.fill(50, NAME + NBLK * 2 + NPAR, NAME + NBLK * 2 + NPAR * 2);
  }
  return b;
}

export class PxEngine {
  constructor(module) {
    this.x = new WebAssembly.Instance(module).exports;
    const view = (ptr) => new Float32Array(this.x.memory.buffer, ptr, BLOCK);
    this.input = view(this.x.px_input());
    this.output = view(this.x.px_output());
    this.x.px_factory(0);
    this.x.px_reset();
  }
  factory(index) { this.x.px_factory(index); this.x.px_apply(); }
  preset(bytes) {
    if (bytes.length !== PRESET_BYTES) throw new Error(`Expected the current ${PRESET_BYTES}-byte preset format`);
    const view = new Uint8Array(this.x.memory.buffer, this.x.px_preset(), PRESET_BYTES);
    view.set(bytes);
    this.x.px_apply();
  }
  globals(g) { this.x.px_globals(g.hpf, ...g.eq, g.lim, g.lvl | 0, g.trn | 0, g.nl | 0, g.np | 0, g.lp | 0); }
  volume(master) { this.x.px_volume(master); }
  bypass(on) { this.x.px_bypass(on ? 1 : 0); }
  tunerMute(on) { this.x.px_tuner_mute(on ? 1 : 0); }
  process() { this.x.px_process(); }
}

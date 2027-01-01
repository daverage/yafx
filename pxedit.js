// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket — the web editor's protocol over WebMIDI (docs/EDITOR-PROTOCOL.md; the pedal side: firmware/px_editor.h).
// Request / reply, one at a time; STATE frames the pedal pushes while watched go to onState.

import { PORT_RE } from "./pxota.js";
import { pack7, unpack7, FACTORY_MODELS, FACTORY_12 } from "./pxnam.js";
import { ENTRY, frozenOk } from "./pxfrozen.js";
import { sceneCount, sceneDefault, sceneSizes, otherSounds, hasFourth, threeScenes, START_OK } from "./pxscene.js";

const H = [0x7D, 0x4F, 0x50];
export const C = { INFO: 1, CAT_BLOCK: 2, CAT_TYPE: 3, TEXTS: 4, STATE: 5, SET: 6, ORDER: 7, NAME: 8, PUT: 9, SELECT: 10,
  FOCUS: 11, LIST: 12, SLOT_GET: 13, SLOT_PUT: 14, COMMIT: 15, SAVE: 16, WATCH: 17, PING: 18,
  NAM_LIST: 19, NAM_WRITE: 20, NAM_COMMIT: 21, NAM_ERASE: 22, DIAG: 23, IR_LIST: 24, IR_WRITE: 25, IR_COMMIT: 26, IR_ERASE: 27, USB_AUDIO: 28, FOOTSWITCH: 29, SHED: 30, GLOBAL: 31, TUNER: 32, SCENE: 33, TRAIN: 35, LEVEL: 36, FROZEN: 37 };   // (19..22: retired in v70, back in protocol 27; 24..27, the IRs, back in protocol 31)
// px_preset_t: a 14-byte name, then on, type, 5 settings and the order for each block (14 blocks, 126 bytes; v75: 10, 94; v70: 9, 86)
export const presetSize = (nblk = 10, npar = 5, valveBytes = 0) => 14 + nblk * (3 + npar) + valveBytes;
// What a footswitch, a gesture and SET call a thing on the wire (firmware/px_dsp.h px_act_of): a block 0..9 its index, 10 Valve, 11 path A (in SET: the patch
// volume), 12 BYPASS ...; the blocks after the first ten (protocol 26: AMP, CAB, DELAY, REVERB) come at 32, so no older number changed its meaning.
export const NB0 = 10, ACT_NEW = 32;
export const actOf = (b) => (b < NB0 ? b : b - NB0 + ACT_NEW);
export const blockOfAct = (a, nblk) => (a < NB0 ? (a < nblk ? a : null) : a >= ACT_NEW && a - ACT_NEW + NB0 < nblk ? a - ACT_NEW + NB0 : null);
export const VALVE_ACTION = 10;
export const WHAMMY_ACTION = 13;
// beside the blocks, for set(): they share no number with a block
export const VALVE = 110, PATCH = 111;
// what a footswitch can control (firmware/px_fsx.h): setting k of block b is b * 5 + k; ON + b its on / off; SCENE + 0..2 a scene, SCENE_D the fourth (protocol 29);
// SET2: the settings of the blocks after the first ten, ON2: their on / off (protocol 26)
export const FX = { ON: 50, VDRIVE: 60, VLEVEL: 61, VON: 62, VOL: 63, PA: 64, PB: 65, BYP: 66, SCENE: 67, SET2: 70, ON2: 90, SCENE_D: 94, END: 95, NONE: 127 };
export const fxSetOf = (b, k) => (b < NB0 ? b * 5 + k : FX.SET2 + (b - NB0) * 5 + k);
export const fxOnOf = (b) => (b < NB0 ? FX.ON + b : FX.ON2 + b - NB0);
// the block a control belongs to and which of its settings it is (null: none)
export const fxBlock = (c) => (c < FX.ON ? Math.floor(c / 5) : c < FX.VDRIVE ? c - FX.ON : c < FX.SET2 || c >= FX.SCENE_D ? null : c < FX.ON2 ? NB0 + Math.floor((c - FX.SET2) / 5) : NB0 + c - FX.ON2);
export const fxParam = (c) => (c < FX.ON ? c % 5 : c >= FX.SET2 && c < FX.ON2 ? (c - FX.SET2) % 5 : null);
export const fxScene = (c) => (c >= FX.SCENE && c < FX.SET2 ? c - FX.SCENE : c === FX.SCENE_D ? 3 : null);
export const fxSceneCode = (s) => (s < 3 ? FX.SCENE + s : FX.SCENE_D);
export const VALVE_DEFAULT = 71;
export const VALVE_LEVEL_UNITY = 24;
export const VALVE_LEVEL_MAX = 48;
const valveValue = (v, max = 100) => Math.max(0, Math.min(max, Math.round(Number(v)) || 0));
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
function fail(code, msg) { const e = new Error(msg); e.code = code; return e; }

// a reply's arguments, read in order
class Reader {
  constructor(a) { this.a = a; this.i = 0; }
  b() { if (this.i >= this.a.length) throw fail("short", "reply too short"); return this.a[this.i++]; }
  s() { let t = ""; for (;;) { const c = this.b(); if (!c) return t; t += String.fromCharCode(c); } }
  get left() { return this.a.length - this.i; }
  bytes(n) { const r = this.a.slice(this.i, this.i + n); if (r.length < n) throw fail("short", "reply too short"); this.i += n; return r; }
}

// preset <-> the bytes of px_preset_t
export function decodePreset(b, nblk = 10, npar = 5) {
  let i = 0;
  const name = String.fromCharCode(...b.slice(0, 14)).replace(/\0.*$/s, "");
  i = 14;
  const on = [...b.slice(i, i + nblk)].map((x) => x ? 1 : 0); i += nblk;
  const type = [...b.slice(i, i + nblk)]; i += nblk;
  const p = []; for (let k = 0; k < nblk; k++) { p.push([...b.slice(i, i + npar)]); i += npar; }
  const order = [...b.slice(i, i + nblk)];
  i += nblk;
  const route = b.length >= i + 10 ? { rtSplit: b[i + 4], rtMerge: b[i + 5], rtGa: b[i + 6], rtGb: b[i + 7], rtB: b[i + 8] | b[i + 9] << 7 } : {};
  return { name, on, type, p, order, ...route, ...(b.length >= i + 2 && { valveOn: !!b[i], valveDrive: b[i + 1] }),
    ...(b.length >= i + 3 && { valveLevel: b[i + 2] }), ...(b.length >= i + 4 && { patchVolume: b[i + 3] }) };
}
export function encodePreset(q, nblk = 10, npar = 5, valveBytes = 0) {
  const out = [];
  const nm = cleanName(q.name);
  for (let i = 0; i < 14; i++) out.push(i < nm.length ? nm.charCodeAt(i) : 0);
  for (let k = 0; k < nblk; k++) out.push(q.on[k] ? 1 : 0);
  for (let k = 0; k < nblk; k++) out.push(q.type[k] & 0x7F);
  for (let k = 0; k < nblk; k++) for (let j = 0; j < npar; j++) out.push(Math.max(0, Math.min(100, q.p[k][j] | 0)));
  for (let k = 0; k < nblk; k++) out.push(q.order[k] & 0x7F);
  if (valveBytes >= 2) out.push(q.valveOn ? 1 : 0, valveValue(q.valveDrive ?? VALVE_DEFAULT));
  if (valveBytes >= 3) out.push(valveValue(q.valveLevel ?? VALVE_LEVEL_UNITY, VALVE_LEVEL_MAX));
  if (valveBytes >= 4) out.push(valveValue(q.patchVolume ?? 50));
  if (valveBytes >= 10) {            // protocol 22: parallel routing (split, merge, A level, B level, branch-B mask in two 7-bit bytes; split 0 = serial)
    const m = q.rtB | 0;
    out.push(q.rtSplit | 0, q.rtMerge | 0, Math.min(100, q.rtGa ?? 80), Math.min(100, q.rtGb ?? 80), m & 0x7F, m >> 7 & 0x7F);
  }
  return out;
}
export function cleanName(s, max = 13) {
  return String(s || "").replace(/[^\x20-\x7E]/g, "?").slice(0, max);
}
// the sound of each scene in use (A, B, C, D) from a patch with its scene record (patchWithScenes: the preset itself holds the default scene's sound, the
// record the others, in A to D order) -> [{ on, p, valveOn, valveDrive, valveLevel, patchVolume }], or null without scenes
export function sceneSounds(q) {
  const d = q.sceneData;
  if (!d || !d[0]) return null;
  const def = sceneDefault(d[0]) - 1, nblk = q.on.length, npar = q.p[0].length, others = otherSounds(d, nblk, npar), out = [];
  while (others.length || out.length === def) {
    if (out.length === def) { out.push(soundOf(q)); continue; }
    const { at, types: tAt } = others.shift(), mask = d[at] | d[at + 1] << 7, end = at + 2 + nblk * npar;
    const type = d.length > tAt && d[tAt] !== 0x7F ? q.type.map((_, b) => d[tAt + b]) : [...q.type];
    out.push({ type, on: q.on.map((_, b) => mask >> b & 1), p: q.p.map((_, b) => d.slice(at + 2 + b * npar, at + 2 + (b + 1) * npar)),
      valveOn: !!d[end], valveDrive: d[end + 1], valveLevel: d[end + 2], patchVolume: d[end + 3] });
  }
  return out.slice(0, sceneCount(d[0]));
}
// the part of a preset that each scene has for itself (the types and the order are the patch's)
export const soundOf = (q) => ({ type: [...q.type], on: q.on.map((x) => (x ? 1 : 0)), p: q.p.map((r) => [...r]), valveOn: !!q.valveOn, valveDrive: q.valveDrive, valveLevel: q.valveLevel, patchVolume: q.patchVolume });
export const clonePreset = (q) => ({ ...q, on: [...q.on], type: [...q.type], p: q.p.map((r) => [...r]), order: [...q.order] });

// how many of a request's arguments its reply starts with (the slot, the block and type ...): a late answer to an earlier request is told apart by them.
// (FROZEN: its read; a write answers with the id it chose. SET: the value may come back clamped)
const ECHOES = new Map([[C.LIST, 1], [C.SLOT_GET, 1], [C.SLOT_PUT, 1], [C.SELECT, 1], [C.SAVE, 1], [C.NAM_WRITE, 1], [C.NAM_COMMIT, 1], [C.NAM_ERASE, 1], [C.IR_WRITE, 1], [C.IR_COMMIT, 1], [C.IR_ERASE, 1],
  [C.CAT_BLOCK, 1], [C.CAT_TYPE, 2], [C.TEXTS, 3], [C.SET, 3], [C.FOCUS, 1]]);
const echoOf = (cmd, args) => (cmd === C.FROZEN ? args.slice(0, args[0] === 0 ? 2 : 1) : args.slice(0, ECHOES.get(cmd) || 0)).map((x) => x & 0x7F);
export class Editor {
  constructor(access, opts = {}) {
    this.access = access;
    this.timeout = opts.timeout || 1500;
    this.infoTimeout = opts.infoTimeout || 600;     // (a Bluetooth link is slower to the first answer: docs/pxble.js)
    this.onState = null;          // (state) => {}: pushed by the pedal
    this.onLost = null;           // () => {}: the pedal stopped answering
    this.onMidi = null;           // (bytes) => {}: a musical message the pedal sent (docs/MIDI.md), not SysEx
    this.link = null;
    this.queue = Promise.resolve();
    this.waiting = null;          // { cmd, echo, resolve, reject, timer }: echo, the bytes the reply must start with
    this.info = null;
    this.cat = null;
  }

  // ---- transport ----
  _onMessage(data) {
    const d = data instanceof Uint8Array ? data : Uint8Array.from(data);
    if (d.length && d[0] !== 0xF0) { if (this.onMidi) { try { this.onMidi(d); } catch (_) { } } return; }
    if (d.length < 6 || d[0] !== 0xF0 || d[1] !== H[0] || d[2] !== H[1] || d[3] !== H[2] || d[d.length - 1] !== 0xF7) return;
    const cmd = d[4], args = d.slice(5, d.length - 1);
    if (this.waiting && this.waiting.cmd === cmd) {
      // a reply that names another slot answers an earlier request (one that was sent again because its answer came late, or another program's)
      if (this.waiting.echo.some((v, i) => args[i] !== v)) return;
      const w = this.waiting; this.waiting = null; clearTimeout(w.timer); w.resolve(args);
      return;
    }
    if (cmd === C.STATE && this.onState) { try { this.onState(this._state(args)); } catch (_) { } }
  }
  _send(cmd, args) {
    if (!this.link) throw fail("closed", "not connected");
    this.link.output.send([0xF0, ...H, cmd, ...args.map((x) => x & 0x7F), 0xF7]);
  }
  _once(cmd, args, timeout, echo) {
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => { this.waiting = null; reject(fail("timeout", "the pedal did not answer")); }, timeout);
      this.waiting = { cmd, echo, resolve, reject, timer };
      try { this._send(cmd, args); } catch (e) { clearTimeout(timer); this.waiting = null; reject(e); }
    });
  }
  // one request at a time; one retry after a timeout
  request(cmd, args = [], timeout = this.timeout) {
    const echo = echoOf(cmd, args);
    const run = async () => {
      try { return await this._once(cmd, args, timeout, echo); }
      catch (e) {
        if (e.code !== "timeout") throw e;
        await sleep(50);
        try { return await this._once(cmd, args, timeout, echo); }
        catch (e2) { if (e2.code === "timeout" && this.onLost) this.onLost(); throw e2; }
      }
    };
    const p = this.queue.then(run, run);
    this.queue = p.catch(() => {});
    return p;
  }

  // the first OpenPocket port that answers INFO
  async connect() {
    const outs = [...this.access.outputs.values()];
    for (const input of this.access.inputs.values()) {
      if (input.state === "disconnected" || !PORT_RE.test(input.name || "")) continue;
      const output = outs.find((o) => o.name === input.name) || (outs.length === 1 ? outs[0] : null);
      if (!output) continue;
      try { await input.open(); await output.open(); } catch (_) { continue; }
      this.link = { input, output };
      input.onmidimessage = (ev) => this._onMessage(ev.data);
      try {
        const r = new Reader(await this.request(C.INFO, [], this.infoTimeout));
        const info = { proto: r.b(), version: r.s(), identity: r.s(), nblk: r.b(), npar: r.b(), nslot: r.b(), nameMax: r.b(), port: input.name };
        if (info.proto >= 1) { this.info = info; return info; }
      } catch (_) { }
      input.onmidimessage = null;
      this.link = null;
    }
    return null;
  }
  // the log channel: its text lines; a timeout when this firmware has none (only the Bluetooth test image answers)
  async diag() {
    const r = new Reader(await this.request(C.DIAG, [], 600));
    return Array.from({ length: r.b() }, () => r.s());
  }
  close() {
    if (this.link) { try { this.link.input.onmidimessage = null; } catch (_) { } }
    this.link = null;
  }

  // ---- the catalogue: blocks, types, parameter names and value texts (cached per firmware) ----
  async catalog(progress = () => {}) { const cat = await this._catalog(progress); cat.version = releaseOf(this.info); newNames(cat); return cat; }   // (version: what its preset volumes mean, LAYOUTS)
  async _catalog(progress) {
    const key = `openpocket-cat-${this.info.identity}-${this.info.version}-${this.info.proto}`;
    let cached;
    try { cached = JSON.parse(localStorage.getItem(key) || "null"); } catch (_) { }
    const blocks = [];
    for (let b = 0; b < this.info.nblk; b++) {
      const r = new Reader(await this.request(C.CAT_BLOCK, [b]));
      r.b();
      const label = r.s(), name = r.s(), ntypes = r.b();
      const c = r.b() | r.b() << 7 | r.b() << 14;
      const rgb = `#${(((c >> 11) & 31) * 255 / 31 | 0).toString(16).padStart(2, "0")}${(((c >> 5) & 63) * 255 / 63 | 0).toString(16).padStart(2, "0")}${((c & 31) * 255 / 31 | 0).toString(16).padStart(2, "0")}`;
      blocks.push({ label, name, color: rgb, types: new Array(ntypes) });
    }
    // Development builds can share an identity even when a block gains a type.
    if (cached?.blocks?.length === blocks.length && blocks.every((b, i) => {
      const old = cached.blocks[i];
      return old?.label === b.label && old.name === b.name && old.color === b.color && old.types?.length === b.types.length;
    })) {
      // v98: and a type can gain a parameter (POG OCTAVE HQ's OCT +2): check each type's name and parameters too
      let same = true;
      for (let b = 0; b < blocks.length && same; b++) { progress(b / blocks.length); for (let t = 0; t < blocks[b].types.length && same; t++) {
        const r = new Reader(await this.request(C.CAT_TYPE, [b, t]));
        r.b(); r.b();
        const name = r.s(), np = r.b(), mask = r.b();
        const old = cached.blocks[b].types[t];
        same = old?.name === name && old.params?.length === np && old.params.every((q, k) => q.name === r.s() && !!q.texts === !!(mask >> k & 1));
        // and a knob that picks by name can gain a choice (ENSEMBLE's VOICE): read those names again (the knobs with figures are many, and seldom change)
        for (let k = 0; k < np && same; k++) {
          const texts = old.params[k].texts;
          if (!texts || texts.some((x) => /\d/.test(x))) continue;
          const q = new Reader(await this.request(C.TEXTS, [b, t, k]));
          q.b(); q.b(); q.b();
          same = texts.every((x) => x === q.s());
        }
      }
      }
      if (same) { progress(1); this.cat = cached; return cached; }
    }
    const total = blocks.reduce((s, b) => s + b.types.length, 0);
    let done = 0;
    for (let b = 0; b < blocks.length; b++) {
      for (let t = 0; t < blocks[b].types.length; t++) {
        const r = new Reader(await this.request(C.CAT_TYPE, [b, t]));
        r.b(); r.b();
        const name = r.s(), np = r.b(), mask = r.b();
        const params = [];
        for (let k = 0; k < np; k++) params.push({ name: r.s(), texts: null });
        for (let k = 0; k < np; k++) {
          if (!(mask >> k & 1)) continue;
          const q = new Reader(await this.request(C.TEXTS, [b, t, k]));
          q.b(); q.b(); q.b();
          const texts = []; for (let v = 0; v <= 100; v++) texts.push(q.s());
          params[k].texts = texts;
        }
        blocks[b].types[t] = { name, params };
        progress(++done / total);
      }
    }
    this.cat = { blocks };
    try { localStorage.setItem(key, JSON.stringify(this.cat)); } catch (_) { }
    return this.cat;
  }
  // ---- the user's NAM captures (protocol 27; docs/pxnam.js makes them, firmware/px_models.h keeps them) ----
  get hasNam() { return this.info?.proto >= 27; }
  // -> { slots: [{ slot, used, locked, name, timing }], models: what each place of MODEL is, a built-in model's name or a slot's number }
  // timing 1: made at 48 kHz and fitted to 44.1; locked: the pedal keeps something else there, the slot cannot be used
  async namList() {
    const r = new Reader(await this.request(C.NAM_LIST)), nfact = r.b(), n = r.b();
    const slots = Array.from({ length: n }, (_, slot) => { const b = r.b(); return { slot, used: b === 1, locked: b === 2, name: r.s(), timing: r.b() }; });
    const models = Array.from({ length: nfact + n }, (_, m) => { if (this.info.proto < 31) return m < nfact ? FACTORY_12[m] || `MODEL ${m + 1}` : m - nfact; const b = r.b(); return b >= 64 ? b - 64 : FACTORY_MODELS[b] || `MODEL ${m + 1}`; });
    return { slots, models };
  }
  // a packed capture (packModel) into a slot, whatever it held; the header goes last, so an upload that is cut leaves the slot empty
  async namPut(slot, { header, weights }, progress = () => {}) {
    const CHUNK = 112, n = Math.ceil(weights.length / CHUNK), why = (rc) => (rc === 3 ? "that slot cannot be used on this pedal" : rc === 2 ? "the pedal could not write its memory" : "the pedal refused the capture");
    for (let i = 0; i < n; i++) {
      const [, rc] = await this.request(C.NAM_WRITE, [slot, i & 0x7F, i >> 7, ...pack7(weights.subarray(i * CHUNK, (i + 1) * CHUNK))], 4000);
      if (rc) throw fail("nam", why(rc));
      progress((i + 1) / (n + 1));
    }
    const [, rc] = await this.request(C.NAM_COMMIT, [slot, ...pack7(header)], 4000);
    if (rc) throw fail("nam", why(rc));
    progress(1);
  }
  async namErase(slot) { if ((await this.request(C.NAM_ERASE, [slot], 4000))[1]) throw fail("nam", "the pedal could not empty the slot"); }
  // ---- the user's cabinet IRs (protocol 31; docs/pxir.js makes them, firmware/px_irs.h keeps them) ----
  get hasIr() { return this.info?.proto >= 31; }
  async irList() {                      // -> [{ slot, used, name }]
    const r = new Reader(await this.request(C.IR_LIST)); r.b(); const n = r.b();
    return Array.from({ length: n }, (_, slot) => ({ slot, used: !!r.b(), name: r.s() }));
  }
  // as namPut: a packed IR (packIr) into a slot, whatever it held; the header last
  async irPut(slot, { header, data }, progress = () => {}) {
    const CHUNK = 112, n = Math.ceil(data.length / CHUNK), check = ([, rc]) => { if (rc) throw fail("ir", rc === 2 ? "the pedal could not write its memory" : "the pedal refused the IR"); };
    for (let i = 0; i < n; i++) { check(await this.request(C.IR_WRITE, [slot, i & 0x7F, i >> 7, ...pack7(data.subarray(i * CHUNK, (i + 1) * CHUNK))], 4000)); progress((i + 1) / (n + 1)); }
    check(await this.request(C.IR_COMMIT, [slot, ...pack7(header)], 4000));
    progress(1);
  }
  async irErase(slot) { if ((await this.request(C.IR_ERASE, [slot], 4000))[1]) throw fail("ir", "the pedal could not empty the slot"); }
  irTexts(slots) {                      // SLOT's names in the catalogue, in full
    const p = this.cat.blocks.find((x) => x.label === "CAB")?.types.find((x) => x.name === "USER IR")?.params[0];
    if (p) p.texts = Array.from({ length: 101 }, (_, v) => { const s = slots[Math.floor(v * slots.length / 101)]; return s.used ? s.name : `U${s.slot + 1} EMPTY`; });
  }
  // ---- the frozen amps' numbers (protocol 28; docs/pxfrozen.js, firmware/px_frozen.h) ----
  get hasFrozen() { return this.info?.proto >= 28; }
  // an entry's bytes, null when there is none. One never changes under its id but by frozenPut, so each is read once; frozenHere: one that has been
  frozenHere(id) { return this._frozen?.get(id); }
  async frozenGet(id) {
    this._frozen ||= new Map();
    if (!this._frozen.has(id)) { const r = await this.request(C.FROZEN, [0, id]); this._frozen.set(id, r[2] ? null : unpack7(r.slice(3)).slice(0, ENTRY)); }
    return this._frozen.get(id);
  }
  // -> its id: the one it has when the pedal holds the same bytes already
  async frozenPut(bytes) {
    const [, id, rc] = await this.request(C.FROZEN, [1, ...pack7(bytes)], 4000);
    if (rc) throw fail("frozen", rc === 3 ? "the pedal has no room for another frozen amp: 60 are in use" : rc === 2 ? "the pedal could not write its memory" : "the pedal refused the frozen amp");
    (this._frozen ||= new Map()).set(id, Uint8Array.from(bytes));
    return id;
  }
  // MODEL's names in the catalogue, in full (the pedal's own texts are cut to 7 letters), from what namList() said
  namTexts({ slots, models }) {
    const p = this.cat.blocks.find((x) => x.label === "AMP")?.types.find((x) => x.name === "NAM")?.params[0], n = models.length;
    if (!p) return;
    p.texts = Array.from({ length: 101 }, (_, v) => { const m = models[Math.floor(v * n / 101)], s = slots[m]; return !s ? m : s.used ? s.name : `U${s.slot + 1} EMPTY`; });
  }
  // ---- the current sound ----
  get hasSceneCount() { return this.info?.proto >= 16; }
  get hasFourScenes() { return this.info?.proto >= 29; }
  get hasScenes() { return this.info?.proto >= 13; }
  get hasValve() { return this.info?.proto >= 10; }
  get hasValveLevel() { return this.info?.proto >= 11; }
  get valveBytes() { return this.info?.proto >= 22 ? 10 : this.info?.proto >= 12 ? 4 : this.hasValveLevel ? 3 : this.hasValve ? 2 : 0; }
  _readPreset(r) {
    const { nblk, npar } = this.info;
    return decodePreset(r.bytes(presetSize(nblk, npar, this.valveBytes)), nblk, npar);
  }
  _state(args) {
    const r = new Reader(args);
    const slot = r.b(), flags = r.b(), focus = r.b();
    const state = { slot, dirty: !!(flags & 1), saved: !!(flags & 2), focus, preset: this._readPreset(r) };
    if (this.hasScenes) {
      const start = r.b(), active = r.b(), mode = !!r.b();
      const names = start ? [r.s(), r.s(), r.s()] : [];
      state.scenes = { start, active, mode, names, count: this.hasSceneCount ? r.b() : start ? 3 : 0 };
      if (start && this.hasFourScenes) names.push(r.s());
    }
    return state;
  }
  async state() { return this._state(await this.request(C.STATE)); }
  // block: its index, or VALVE / PATCH
  async set(block, what, k, v) { const r = await this.request(C.SET, [block === VALVE ? VALVE_ACTION : block === PATCH ? 11 : actOf(block), what, k, v]); return r[3]; }
  setParam(block, k, v) { return this.set(block, 0, k, v); }
  setOn(block, on) { return this.set(block, 1, 0, on ? 1 : 0); }
  setType(block, t) { return this.set(block, 2, 0, t); }
  async order(order) { return (await this.request(C.ORDER, order))[0]; }
  async name(s) { return new Reader(await this.request(C.NAME, [...cleanName(s, this.info.nameMax)].map((c) => c.charCodeAt(0)).concat([0]))).s(); }
  async put(q, replaceScenes = false) {
    const args = encodePreset(q, this.info.nblk, this.info.npar, this.valveBytes);
    if (this.hasScenes && replaceScenes) args.push(...this._sceneBytes(q));
    return (await this.request(C.PUT, args))[0];
  }
  _sceneBytes(q) {
    const { nblk, npar } = this.info, { bare: base } = sceneSizes(nblk, npar);
    let bytes = [...(q.sceneData || [0])];
    if (!this.hasFourScenes && hasFourth(bytes, nblk, npar)) bytes = threeScenes(bytes, nblk, npar);
    // protocol 23 adds the types of each other scene (0x7F: the patch's)
    if (this.info.proto >= 23 && bytes.length === base) bytes = [...bytes, ...new Array(2 * this.info.nblk).fill(0x7F)];
    if (this.info.proto < 23 && bytes.length > base) bytes = bytes.slice(0, base);
    if (!this.hasSceneCount) bytes[0] &= 3;
    return bytes;
  }
  async scene(op, ...args) { return (await this.request(C.SCENE, [op, ...args]))[0]; }
  async patchWithScenes() {
    const r = new Reader(await this.request(C.SCENE));
    r.b();
    return this._readPatchWithScenes(r);
  }
  _readPatchWithScenes(r) {
    const preset = this._readPreset(r);
    if (this.hasScenes) {
      const start = r.b();
      const { nblk, npar, proto } = this.info, { bare, three, four } = sceneSizes(nblk, npar);
      if (start) preset.sceneData = [start, ...r.bytes((proto < 23 ? bare : r.left >= four - 1 ? four : three) - 1)];   // (the record ends the reply; protocol 29: longer with a fourth scene)
    }
    return preset;
  }
  async select(slot) { return (await this.request(C.SELECT, [slot]))[1]; }
  async focus(block) { await this.request(C.FOCUS, [block]); }

  // ---- the slots ----
  async list() {
    const out = [];
    for (let s = 0; s < this.info.nslot; s += 26) {
      const r = new Reader(await this.request(C.LIST, [s, Math.min(26, this.info.nslot - s)]));
      r.b(); const n = r.b();
      for (let i = 0; i < n; i++) out.push({ slot: s + i, saved: !!r.b(), name: r.s() });
    }
    return out;
  }
  async slotGet(slot) {
    const r = new Reader(await this.request(C.SLOT_GET, [slot]));
    r.b(); const saved = !!r.b();
    return { slot, saved, preset: this._readPatchWithScenes(r) };
  }
  // q null: back to the factory preset. commit: write the flash now
  async slotPut(slot, q, commit) {
    const args = [slot, (q ? 1 : 0) | (commit ? 2 : 0)];
    if (q) {
      args.push(...encodePreset(q, this.info.nblk, this.info.npar, this.valveBytes));
      if (this.hasScenes && q.sceneData) args.push(...this._sceneBytes(q));
    }
    return (await this.request(C.SLOT_PUT, args, commit ? 4000 : this.timeout))[1];
  }
  async commit() { return (await this.request(C.COMMIT, [], 4000))[0]; }
  async save(slot) { return (await this.request(C.SAVE, [slot], 4000))[1]; }
  async watch(on) { return (await this.request(C.WATCH, [on ? 1 : 0]))[0]; }
  async ping(reset) {                                   // 0.18.0: ping(true) also starts the DSP block timing histogram afresh, after reading it
    const r = await this.request(C.PING, reset ? [1] : []), p = { load: r[0], bypass: !!(r[1] & 1), c1: !!(r[1] & 2), shed: !!(r[1] & 4), fast: !!(r[1] & 8) };   // (bit 2, v75: a block is switched off for the load; bit 3, protocol 27: the processor runs at 396 MHz, not 360)
    if (r.length >= 8) Object.assign(p, { peak: r[2], peakAll: r[3], xrun: r[4] | r[5] << 7, clip: r[6] | r[7] << 7 });   // v40.1
    if (r.length >= 12) Object.assign(p, { stackFree: (r[8] | r[9] << 7) * 4, irqStackFree: (r[10] | r[11] << 7) * 4 });
    // v40.2: then a count and that many 2-byte figures (the DSP profile, tools/dsp.mjs): the stack figures end before it
    const base = [12, 16].find((b) => r.length > b && r.length === b + 1 + 2 * r[b]);
    if ((base ?? r.length) >= 16) Object.assign(p, { bleHeapFree: (r[12] | r[13] << 7) * 4, bleTaskStackFree: (r[14] | r[15] << 7) * 4 });
    if (base) {                   // each block's share of an audio block's time (%), in the block order
      const f = [], n = this.info ? this.info.nblk : 10;
      for (let i = base + 1; i + 1 < r.length; i += 2) f.push(r[i] | r[i + 1] << 7);
      p.prof = f.slice(0, n);
      // 0.11.0: then, in tenths of a %, the output stage (leveller, PA cab and room, global EQ, limiter), the input stage, the
      // firmware's work around the engine, and a diagnostic build's extra figures
      if (f.length > n) p.profOut = f[n] / 10;
      if (f.length > n + 2) { p.profIn = f[n + 1] / 10; p.profIo = f[n + 2] / 10; }
      if (f.length > n + 3) p.profX = f.slice(n + 3).map((v) => v / 10);
      if (f.length === n + 14) p.cab = f.slice(n + 7, n + 14).map((v) => v / 10);   // a HWC_PROF build: the cabinet pipeline's stages in microseconds (convert, forward job, copy, multiply-accumulate, inverse job, convert back) and its longest block
      if (f.length === n + 7 || f.length === n + 14) p.timing = { p50: p.profX[0], p99: p.profX[1], p999: p.profX[2], max: p.profX[3] };   // 0.18.0: the DSP block's time per audio block (% of its interval) since the last ping(true)
    }
    return p;
  }
  // v42 (protocol 4): USB AUDIO, the pedal as a USB sound card (docs/USB-AUDIO.md). usbAudio() reads the setting and
  // the streams; usbAudio(true / false) sets it first: the pedal then leaves USB for a second and comes back as a
  // device with or without the audio streams, so this connection ends (connect again after about 3 s).
  // -> { on, rc (0 ok, 1 not in this firmware, 2 flash), recording, flowing, playing, sounding, counts: {...} }
  get hasUsbAudio() { return !!(this.info && this.info.proto >= 4); }
  // v102 prototype: usbAudio(true, { reamp: true }) also makes the computer's playback the pedal's input (not stored; the
  // record stream then has the effects' sound left and the dry input right). Reamp needs USB audio on.
  // v110 (protocol 18): usbAudio(on, { reamp, reampIn, reampOut }) also sets the reamp levels, 0..36 (1 dB steps from -24 dB, 24 = 0 dB;
  // stored). The reply has reampIn and reampOut (24 each on older firmware).
  async usbAudio(on, opt) {
    const args = on === undefined ? [] : [(on ? 1 : 0) | (opt && opt.reamp ? 0x20 : 0)];
    if (args.length && opt && opt.reampIn !== undefined && opt.reampOut !== undefined && this.info && this.info.proto >= 18)
      args.push(Math.max(0, Math.min(36, opt.reampIn | 0)), Math.max(0, Math.min(36, opt.reampOut | 0)));
    const r = await this.request(C.USB_AUDIO, args, 3000);
    const n = r[3] || 0, v = [];
    for (let i = 0; i < n && 4 + 4 * i + 3 < r.length; i++) { const k = 4 + 4 * i; v.push(r[k] | r[k + 1] << 7 | r[k + 2] << 14 | r[k + 3] << 21); }
    const names = ["recStarts", "recPackets", "recFrames", "recEmpty", "recFull", "recNoPacket", "recStalls", "recLonger", "recShorter",
      "recFillLow", "recFillHigh", "playStarts", "playPackets", "playFrames", "playEmpty", "playFull", "blockTicks", "recSkipped", "playSkipped", "blockSwaps"];
    const li = 4 + 4 * n;
    return { on: !!r[0], rc: r[1], reampIn: r[li] <= 36 ? r[li] : 24, reampOut: r[li + 1] <= 36 ? r[li + 1] : 24, recording: !!(r[2] & 1), flowing: !!(r[2] & 2), playing: !!(r[2] & 4), sounding: !!(r[2] & 8), reamp: !!(r[2] & 16),
      counts: Object.fromEntries(names.map((k, i) => [k, v[i] ?? 0])) };
  }
  // v48 (protocol 5): the current preset's footswitches in STOMP mode, and the mode. footswitch() reads; footswitch({ left,
  // right, stomp }) sets what is given first. A footswitch: a block (actOf), 10 Valve, 12 BYPASS, 13 Momentary Whammy, 15 nothing. The assignment
  // is part of the preset (it marks it edited; SAVE keeps it); STOMP goes to the flash with the next save.
  // -> { left, right, stomp, bypass }
  get hasFootswitch() { return !!(this.info && this.info.proto >= 5); }
  get hasPathActions() { return this.info?.proto >= 24; }      // protocol 24: footswitch actions 11 (path A), 14 (path B), and for the gestures 20 (swap the paths)
  get hasMomentaryWhammy() { return this.info?.proto >= 17; }
  // protocol 25: a footswitch controls any setting, latching or momentary: switches: [left, right], each { ctl, momentary, value } (ctl: FX below; undefined: leave
  // it). The answer has them for the older assignments too (FX.NONE: nothing, or the older momentary Whammy, 13 in left / right), and engaged: [left, right]
  get hasFootswitchSettings() { return this.info?.proto >= 25; }
  async footswitch(set) {
    const v = (x) => (x === undefined ? 127 : x);
    const args = set ? [v(set.left), v(set.right), set.stomp === undefined ? 127 : set.stomp ? 1 : 0] : [];
    if (set && set.gestures) args.push(...set.gestures.map(v));         // v75 (protocol 9): [left double tap, left hold, right double tap, right hold]; 15: nothing, undefined: leave it
    if (set && set.switches && this.hasFootswitchSettings) {
      if (!set.gestures) args.push(127, 127, 127, 127);
      for (const s of [set.switches[0], set.switches[1]]) args.push(...(s ? [s.ctl === FX.NONE ? 126 : s.ctl, s.momentary ? 1 : 0, s.value ?? 0] : [127, 0, 0]));
    }
    const r = await this.request(C.FOOTSWITCH, args);
    const o = { left: r[0], right: r[1], stomp: !!r[2], bypass: !!r[3] };
    if (r.length >= 8) o.gestures = [r[4], r[5], r[6], r[7]];             // each an action: a block on/off (actOf), 12 BYPASS, 16 the tuner, 17 next preset, 18 previous preset, 19 STOMP/PATCH, 15 nothing
    if (r.length >= 15) { o.switches = [8, 11].map((i) => ({ ctl: r[i], momentary: !!r[i + 1], value: r[i + 2] })); o.engaged = [!!(r[14] & 1), !!(r[14] & 2)]; }
    return o;
  }
  // v75 (protocol 8): the blocks the pedal's load safeguard switched off. shed() reads them; shed(true) brings them back (they fade in).
  // -> { mask, blocks: [block indices], count (times since power-on) }
  get hasShed() { return !!(this.info && this.info.proto >= 8); }
  // v75 (protocol 9): the global settings, outside the presets. global() reads them; global(v) sets them (in the pedal's memory: commit() writes them with the store).
  // { tuner: the reference A in Hz (415..466), hpf: input high-pass Hz (0 off, 20..140), eq: five bands in dB (-12..12, 0.5 steps), lim: the limiter's ceiling in dB
  //   (0 off, else -0.5..-12) (v99: TAILS removed with the delay and reverb; its byte is sent as 0),
//   lvl (v107): the leveller's target in dB over the guitar (0..12), -1 off (firmware before v107 reads -1)
//   lvlTrained, limTrained (protocol 19): the leveller measures each sound once and remembers it, the limiter's ceiling follows the player's normal level (lim is
//   then -0.5); trained: there is a baseline to do it with (read only, with normalPeak and loudPeak in dB)
//   tunerLights: how the button lights show the tuner (0 HOME blinks, 1 needle, 2 strobe), lightsOff: the lights are dark outside the tuner,
//   the PA output (absent from an older pedal; left out, it is not changed): ir, rv (booleans: the cabinet IR, the room reverb), rvMix, rvDecay, rvTone (0..100)
  //   fast (protocol 27; absent from an older pedal; left out, it is not changed): CLOCK SPEED, true 396 MHz, false 360; from the next start (PING's fast: as it runs now),
  //   hum (protocol 21; absent from an older pedal): the hum filter, 0 off, 1 50 Hz, 2 60 Hz, 3 auto,
  //   buttons (protocol 25; absent from an older pedal): the face button of each block 0..9, then of Valve, then (protocol 26) of the blocks after the first ten: 0 FX, 1 MOD, 2 AMP, 3 CAB, 4 DLY, 5 REV, 6 none }
  get hasPa() { return !!(this.info && this.info.proto >= 9 && this.info.proto < 26); }   // protocol 26: the PA output is not in this firmware (its bytes are still in GLOBAL)
  get hasGlobal() { return !!(this.info && this.info.proto >= 9); }
  // baseline (read: [normal loudness, normal peak, loud peak], raw): what the training measured. It is only sent when given as the second argument (protocol 26: an update
  // puts it back), so that an edit never replaces a newer training
  //   noise (protocol 30; absent from an older pedal; left out, it is not changed): SYNTH NOISE, the guitar's own noise as train({ noise: true }) learned it,
  //   half-dB steps under full scale (1..120), 0 off
  async global(v, baseline) {
    const args = v ? [v.tuner === 440 ? 0 : Math.max(1, Math.min(52, Math.round(v.tuner) - 414)), Math.round(v.hpf / 5), ...v.eq.map((d) => Math.max(0, Math.min(48, Math.round(d * 2) + 24))),
      Math.max(0, Math.min(24, Math.round(-v.lim * 2) || 0)), 0, v.lvl == null ? 0 : Math.max(0, Math.min(13, v.lvl < 0 ? 0 : Math.round(v.lvl) + 1)), (Math.max(0, Math.min(2, v.tunerLights | 0))) | (v.lightsOff ? 4 : 0) | (v.fast === undefined ? 0 : 16 | (v.fast ? 0 : 8)),
      ...(v.ir === undefined ? [] : [v.ir ? 1 : 0, v.rv ? 1 : 0, ...[v.rvMix, v.rvDecay, v.rvTone].map((x) => Math.max(0, Math.min(100, Math.round(x) || 0))),
        ...(v.trained === undefined ? [] : [(v.lvlTrained ? 1 : 0) | (v.limTrained ? 2 : 0),
          ...(v.hum === undefined ? [] : [Math.max(0, Math.min(3, v.hum | 0)), ...(v.buttons || []), ...(v.buttons && (baseline || this._noise(v)) ? baseline || [127, 127, 127] : []), ...(v.buttons && this._noise(v) ? [v.noise] : [])])])])] : [];
    const r = await this.request(C.GLOBAL, args);
    return { tuner: r[0] ? 414 + r[0] : 440, hpf: r[1] * 5, eq: Array.from(r.slice(2, 7), (c) => (c - 24) / 2), lim: r[7] ? -r[7] / 2 : 0, lvl: r[9] ? r[9] - 1 : -1, tunerLights: r[10] & 3, lightsOff: !!(r[10] & 4), ...(this.info.proto >= 27 ? { fast: !(r[10] & 8) } : {}),
      ...(r.length >= 16 ? { ir: !!r[11], rv: !!r[12], rvMix: r[13], rvDecay: r[14], rvTone: r[15] } : {}),
      ...(r.length >= 20 ? { lvlTrained: !!(r[16] & 1), limTrained: !!(r[16] & 2), trained: !!(r[17] && r[18] && r[19]), baseline: Array.from(r.slice(17, 20)), normalPeak: -r[18] / 2, loudPeak: -r[19] / 2 } : {}),
      ...(r.length >= 21 ? { hum: r[20] } : {}), ...(r.length >= 32 ? { buttons: Array.from(r.slice(21, 22 + this.info.nblk)) } : {}), ...(this.info.proto >= 30 && r.length > 22 + this.info.nblk ? { noise: r[22 + this.info.nblk] } : {}) };
  }
  // the level training (protocol 19): the pedal listens to the player, loud and then normal; the leveller and the limiter use what it heard.
  // train() reads where it is (ask at least every 5 s, or it stops); train({ lvl, lim }) starts it, and switches the trained leveller or limiter on when
  // it is done; train(false) stops it. -> { state: "off", "loud", "normal", "done", "alike" (loud was not louder), pct of this step, level 0..100 }
  _noise(v) { return this.info.proto >= 30 && Number.isInteger(v.noise) && v.noise >= 0 && v.noise <= 120; }
  // SYNTH NOISE (protocol 30): train({ noise: true }) listens to the muted strings: "quiet", then "learned" (global().noise has it) or "noisy" (something sounded)
  get hasNoise() { return this.info?.proto >= 30; }
  get hasTraining() { return !!(this.info && this.info.proto >= 19); }
  async train(what) {
    const r = await this.request(C.TRAIN, what === undefined ? [] : what ? what.noise ? [2] : [1, (what.lvl ? 1 : 0) | (what.lim ? 2 : 0)] : [0]);
    return { state: ["off", "loud", "normal", "done", "alike", "quiet", "learned", "noisy"][r[0]] || "off", pct: r[1], level: r[2] };
  }
  // protocol 20: what the gate hears: { on (a gate runs), level: the highest since the last question, as a THRESH setting 0..100, open: it lets the sound through }
  get hasLevel() { return !!(this.info && this.info.proto >= 20); }
  async level() {
    const r = await this.request(C.LEVEL);
    return { on: !!r[0], level: (r[1] | r[2] << 7) / 2, open: !!r[3] };
  }
  // what the pedal's tuner hears now: { hz (0 none), open (its tuner page is open), ref (the reference A) }
  // tuner(true) opens the pedal's tuner page (its output is muted, as when the player opens it), tuner(false) closes it
  async tuner(open) {
    const r = await this.request(C.TUNER, open === undefined ? [] : [open ? 1 : 0]);
    return { hz: (r[0] | r[1] << 7 | r[2] << 14) / 100, open: !!r[3], ref: r[4] ? 414 + r[4] : 440 };
  }
  async shed(restore) {
    const r = await this.request(C.SHED, restore ? [1] : []);
    const mask = r[0] | r[1] << 7, n = this.info ? this.info.nblk : 10;
    return { mask, blocks: Array.from({ length: n }, (_, b) => b).filter((b) => mask >> b & 1), count: r[2] | r[3] << 7 };
  }
}

// ---- preset files (JSON, blocks and types by name) ----
export function presetToJSON(q, cat, slot) {
  return {
    slot: slot === undefined ? undefined : slot + 1,
    v: layoutOf(cat.version),                                    // 103: LEVELs saved with the effects of LEVEL_FIX matched; 102: volumes saved with level-matched amps and cabs (LEVEL_CHANGE); 101: FUZZ FACE TONE and HAMMOND RELEASE replace PICKUP and PERC (PARAM_MIGRATIONS); 100: NOISE SUPPRESSOR without HUM; 99: the DRIVE / FILTER layout (82: patch-level volume; suppressor controls)
    name: q.name,
    patchVolume: q.patchVolume,
    ...(q.sceneData && { sceneData: [...q.sceneData] }),
    blocks: cat.blocks.map((b, i) => ({ block: b.label, on: !!q.on[i], type: b.types[q.type[i]] ? b.types[q.type[i]].name : q.type[i], params: [...q.p[i]] })),
    order: q.order.map((i) => cat.blocks[i] ? cat.blocks[i].label : i),
    ...(q.valveOn !== undefined && { valve: { on: q.valveOn, drive: q.valveDrive, level: q.valveLevel } }),
    ...(q.rtSplit && { routing: routingToJSON(q, cat) }),       // D5: parallel routing (absent: the serial chain)
  };
}
// parallel routing in a file: the split after chain position `split`, the merge before position `merge` (1 .. the number of blocks), the two levels and the blocks on branch B by label
export function routingToJSON(q, cat) {
  return { split: q.rtSplit, merge: q.rtMerge, levelA: q.rtGa, levelB: q.rtGb, branchB: cat.blocks.filter((_, i) => (q.rtB >> i) & 1).map((b) => b.label) };
}
export function routingFromJSON(r, q, byLabel) {
  const n = q.order.length, ok = r && Number.isInteger(r.split) && Number.isInteger(r.merge) && r.split >= 1 && r.split < r.merge && r.merge <= n && Array.isArray(r.branchB) &&
    [r.levelA, r.levelB].every((v) => Number.isInteger(v) && v >= 0 && v <= 100) && r.branchB.every((l) => byLabel.has(l)) && q.order.slice(0, r.split).includes(0);
  if (!ok) return false;
  q.rtSplit = r.split; q.rtMerge = r.merge; q.rtGa = r.levelA; q.rtGb = r.levelB; q.rtB = r.branchB.reduce((m, l) => m | 1 << byLabel.get(l), 0);
  return true;
}
// the scenes' record of a pedal with fewer blocks (`from`) as one with `like`'s blocks: the added ones off, with the settings of `like` (a preset of this pedal)
function growScenes(d, from, like) {
  const nb = like.on.length, np = like.p[0].length, rec = 6 + from * np, typeAt = 31 + 2 * rec;
  if (d.length < typeAt) return [...d];
  const out = d.slice(0, 31), more = like.p.slice(from).flat();
  for (let at = 31; at < typeAt; at += rec) out.push(...d.slice(at, at + 2 + from * np), ...more, ...d.slice(at + 2 + from * np, at + rec));
  for (let at = typeAt; at + from <= d.length; at += from) out.push(...d.slice(at, at + from), ...Array.from({ length: nb - from }, (_, i) => (d[at] === 0x7F ? 0x7F : like.type[from + i])));
  return out;
}
export function filePresets(presets) { return { format: "openpocket-presets", version: 1, app: "YAFX", presets }; }

// a preset from its JSON; problems (unknown block or type) are listed, the rest still comes through. F1: the pedal converts nothing and files older than 0.18.0 are not
// supported, so a type that no longer exists is "unknown" and its block is left as it is
// controls whose number was reused with a new meaning (WP A2). A file older than `since` holds the old meaning there; it is replaced by `value`, the
// setting that keeps the old sound as nearly as it can (Fuzz Face: the pickup is fixed at P90 and TONE 50 is the circuit unfiltered; Hammond: the old fall of about 15 ms).
export const PARAM_MIGRATIONS = [
  { block: "DRV", type: "FUZZ FACE", index: 2, since: 101, value: 50, was: "PICKUP", now: "TONE" },
  { block: "SYN", type: "HAMMOND", index: 1, since: 101, value: 5, was: "PERC", now: "RELEASE" },
];
// the layout number (`v` in a file) of the presets each firmware stores, newest first
export const LAYOUTS = [["0.26.0", 103], ["0.22.0", 102], ["0.19.0", 101], ["0", 100]];
const RELEASE = /^\d+\.\d+\.\d+$/;
export const layoutOf = (version) => (RELEASE.test(String(version)) ? LAYOUTS.find(([from]) => cmpVer(version, from) >= 0) : LAYOUTS[0])[1];
// the plain release of a pedal: it says "v0.18.1"; its identity ("BlackBox_0.18.1") is the fallback
export function releaseOf(info) {
  const version = String(info.version).replace(/^v/i, ""), fromId = /_(\d+\.\d+\.\d+)$/.exec(String(info.identity));
  return RELEASE.test(version) || !fromId ? version : fromId[1];
}
// 102: how much quieter (dB) each AMP and CAB type plays since 0.22.0, by type number (engine/px_trim.h: AMP_DB, and CAB_DB less its older values). A sound saved
// with one of them on gets that much patch volume (0.3 dB a step), so that it plays as loud as it did; a new file on an older pedal loses it
export const LEVEL_CHANGE = {
  AMP: [14.53, 13.39, 16.23, 13.29, 12.24, 11.14, 12.79, 12.25, 9.81, 0, 0],                    // (FROZEN and JCM900 B: there was none)
  CAB: [2.10, 2.20, 1.25, 1.66, 2.75, 1.92, 2.60, 0],
};
// 103: how much louder (dB) these effects play since 0.26.0 with the same settings, by type number (engine/px_trim.h, px_rig.h, px_banksyn.h). The block's own LEVEL (setting k)
// takes it back, so that a saved sound stays as it was, also where the block drives an amp. law: LEVEL to a gain, and back
const LINEAR = [(v) => v / 50, (g) => 50 * g], DB24 = [(v) => 10 ** ((v - 50) * 0.24 / 20), (g) => 50 + 20 * Math.log10(g) / 0.24];
const SYNTH = [(v) => (v < 50 ? 4 * (v / 100) ** 2 : 10 ** ((v - 50) * 0.12 / 20)), (g) => (g < 1 ? 50 * Math.sqrt(g) : 50 + 20 * Math.log10(g) / 0.12)];
const VOWEL_DB = [4.2, 3.2, 0.7, -0.4, 0, -1.3, -1.6, -2.2, -2.4];
const vowelDb = (p) => { const d = 8 * p[0] / 100, i = Math.min(7, Math.floor(d)); return VOWEL_DB[i] + (VOWEL_DB[i + 1] - VOWEL_DB[i]) * (d - i); };
export const LEVEL_FIX = {
  DRV: { 6: { name: "KLON", k: 2, law: LINEAR, db: () => -1.93 }, 7: { name: "M77 OD", k: 2, law: LINEAR, db: () => 1.74 },
    8: { name: "SWEDE HM-2", k: 3, law: LINEAR, db: () => 3.89 }, 10: { name: "MUFF", k: 2, law: LINEAR, db: () => -2.03 } },
  SFX: { 21: { name: "ACOUSTIC SIM", k: 4, law: DB24, db: () => -2.1 } },
  SYN: { 53: { name: "ENSEMBLE", k: 4, law: SYNTH, db: (p) => [0, -1.4, 0, 1.2, -6.1][Math.floor(p[0] * 5 / 101)] }, 54: { name: "CHOIR", k: 4, law: SYNTH, db: vowelDb } },
};
function matchOwnLevels(q, dir, has) {
  const nb = q.p.length, np = q.p[0].length, d = q.sceneData, out = [];
  const fix = (l, i, type, p, set) => {
    const f = LEVEL_FIX[l][type];
    if (!f) return;
    const was = p[f.k], g = f.law[0](was), want = g ? Math.round(f.law[1](g * 10 ** (-dir * f.db(p) / 20))) : 0, now = Math.max(0, Math.min(100, want));   // (g 0: silent, and stays so; ACOUSTIC SIM's LEVEL 0 is -12 dB)
    if (now !== was) set(f.k, now);
    if (now !== was || now !== want) { out.push(`${f.name} LEVEL ${was} ${now === was ? "stays" : "is now"} ${now}${now !== want ? " (as far as it goes: check its loudness)" : ""}`); }
  };
  for (const [l, i] of has) {
    fix(l, i, q.type[i], [...q.p[i]], (k, v) => { q.p[i][k] = v; });
    if (d && d[0]) for (const { at: m, types: t } of otherSounds(d, nb, np)) {   // (a hidden scene's too: it comes back when the scene count goes up)
      const at = m + 2 + i * np;
      fix(l, i, d[t] === undefined || d[t] === 0x7F ? q.type[i] : d[t + i], d.slice(at, at + np), (k, v) => { d[at + k] = v; });
    }
  }
  return out.length ? [`${[...new Set(out)].join(", ")} (matched levels since 0.26.0)`] : [];
}
function matchLevels(q, dir, has) {
  const nb = q.p.length, np = q.p[0].length, d = q.sceneData, out = [], short = [];
  const moved = (vol, on, type) => {
    const db = Object.entries(LEVEL_CHANGE).reduce((s, [l, t]) => s + (has.has(l) && on(has.get(l)) ? t[type(has.get(l))] || 0 : 0), 0);
    const want = vol + dir * Math.round(db / 0.3), now = valveValue(want);
    if (now !== vol || now !== want) out.push(`${vol} ${now === vol ? "stays" : "is now"} ${now}`);
    if (now !== want) short.push(now);
    return now;
  };
  q.patchVolume = moved(q.patchVolume, (i) => q.on[i], (i) => q.type[i]);
  if (d && d[0]) for (const { at: m, types: t } of otherSounds(d, nb, np)) {   // (a hidden scene's too)
    const vol = m + 5 + nb * np;
    d[vol] = moved(d[vol], (i) => (d[m] | d[m + 1] << 7) >> i & 1, (i) => (d[t] === undefined || d[t] === 0x7F ? q.type[i] : d[t + i]));
  }
  return out.length ? [`patch volume ${out.join(", ")} (amps and cabs changed level in 0.22.0)${short.length ? ", as far as it goes: check its loudness" : ""}`] : [];
}
// effects taken out of the firmware whose block has no equal: a file that has one is still good. The block comes in switched off, in the scenes too, and the preset says so
export const RETIRED_TYPES = [{ block: "DRV", type: "CONTINUUM", id: 3, use: "choose an AMP" }];
const retiredType = (label, type) => RETIRED_TYPES.find((r) => r.block === label && (r.type === type || r.id === type));
// types whose name changed: a file, or a pedal's older firmware, still has the old one. The catalogue gets the new one as it is read, so the rest of the editor knows only that
export const RENAMED_TYPES = [{ block: "AMP", was: "JCM900", now: "JCM900 A" }];   // (0.27.0: it got a second channel)
const nowNamed = (label, type) => RENAMED_TYPES.find((r) => r.block === label && r.was === type)?.now ?? type;
function newNames(cat) { for (const b of cat.blocks) for (const t of b.types) if (t) t.name = nowNamed(b.label, t.name); }
// levelled: the pedal's LEVELLER is on (levellerOn). It sets each sound's loudness itself and keeps the patch volume on top, so the volume stays as it was.
// The effects' own LEVELs (LEVEL_FIX) are matched all the same: they also set how hard the block drives what follows it, and the leveller then hears the sound it knew
export const levellerOn = (g) => g?.lvl >= 0 && g.trained !== false;   // (0.27: without the training it is off; AUTO is gone)
export function presetFromJSON(o, cat, base, levelled = false) {
  const q = clonePreset(base), warn = [];
  delete q.sceneData;
  // a file of a pedal with ten blocks (before protocol 26): the blocks it does not name are off, and its scenes grow by them
  const ten = Array.isArray(o.blocks) && o.blocks.length === NB0 && q.p.length > NB0 && cat.blocks.slice(0, NB0).every((b) => o.blocks.some((x) => x?.block === b.label));
  if (ten) for (let b = NB0; b < q.on.length; b++) q.on[b] = 0;
  const nIn = ten ? NB0 : q.p.length, sizes = sceneSizes(nIn, q.p[0].length);
  if (Array.isArray(o.sceneData) && [sizes.bare, sizes.three, ...(ten ? [] : [sizes.four])].includes(o.sceneData.length) &&
      o.sceneData.every((v) => Number.isInteger(v) && v >= 0 && v <= 127)) q.sceneData = ten ? growScenes(o.sceneData, NB0, base) : [...o.sceneData];
  else if (o.sceneData !== undefined) warn.push("scene data could not be read");
  q.name = cleanName(o.name || q.name);
  q.patchVolume = valveValue(o.patchVolume ?? 50);
  if (q.valveOn !== undefined) {
    q.valveOn = !!o.valve?.on;
    q.valveDrive = valveValue(o.valve?.drive ?? VALVE_DEFAULT);
  }
  if (q.valveLevel !== undefined) q.valveLevel = valveValue(o.valve?.level ?? VALVE_LEVEL_UNITY, VALVE_LEVEL_MAX);
  const byLabel = new Map(cat.blocks.map((b, i) => [b.label, i]));
  const blocksIn = Array.isArray(o.blocks) ? o.blocks : [];
  for (let ob of blocksIn) {
    const i = byLabel.get(ob.block);
    if (i === undefined) { warn.push(`unknown block ${ob.block}`); continue; }
    const gone = retiredType(ob.block, ob.type);
    if (gone && !cat.blocks[i].types[gone.id]?.name) {
      q.on[i] = 0; q.type[i] = 0;
      if (ob.on) warn.push(`${gone.type} is gone: ${ob.block} is off, ${gone.use}`);
      continue;
    }
    let t = typeof ob.type === "number" ? ob.type : cat.blocks[i].types.findIndex((x) => x.name === nowNamed(ob.block, ob.type));
    // an unknown type: the whole block is left as it is. Its settings mean something else on another type, so they are never applied (WP A1)
    if (t < 0 || t >= cat.blocks[i].types.length) { warn.push(`${ob.block}: unknown type ${ob.type}, block left unchanged`); continue; }
    q.on[i] = ob.on ? 1 : 0;
    q.type[i] = t;
    if (Array.isArray(ob.params)) for (let k = 0; k < q.p[i].length; k++) {
      const v = Number(ob.params[k]);
      if (Number.isFinite(v)) q.p[i][k] = Math.max(0, Math.min(100, Math.round(v)));
    }
  }
  if (q.sceneData) for (const g of RETIRED_TYPES) {
    const i = byLabel.get(g.block), nb = q.p.length, d = q.sceneData, own = blocksIn.some((ob) => ob.block === g.block && retiredType(ob.block, ob.type));
    if (i === undefined || cat.blocks[i].types[g.id]?.name) continue;
    for (const { at: m, types } of otherSounds(d, nb, q.p[0].length)) {   // (a scene without types of its own, 127, has the preset's)
      const t = types + i;
      if (d[t] === g.id || (own && (d[t] === undefined || d[t] === 0x7F))) { d[m + (i >= 7 ? 1 : 0)] &= ~(1 << (i >= 7 ? i - 7 : i)); if (d[t] === g.id) d[t] = 0; }
    }
  }
  // a file from before a control changed its meaning: the old value is replaced (the preset's and each scene's), and the preset says so
  const fileV = Number.isFinite(o.v) ? o.v : 0, nb = q.p.length, np = q.p[0].length;
  for (const m of PARAM_MIGRATIONS) {
    const i = byLabel.get(m.block);
    if (i === undefined || fileV >= m.since || !blocksIn.some((ob) => ob.block === m.block && ob.type === m.type) || cat.blocks[i].types[q.type[i]]?.name !== m.type) continue;
    const was = q.p[i][m.index];
    q.p[i][m.index] = m.value;
    if (q.sceneData) for (const { at } of otherSounds(q.sceneData, nb, np)) q.sceneData[at + 2 + i * np + m.index] = m.value;
    warn.push(`${m.type}: ${m.was} ${was} is now ${m.now} ${m.value} (the control changed meaning)`);
  }
  const known = (table) => new Map(Object.keys(table).map((l) => [l, byLabel.get(l)]).filter(([l, i]) => i !== undefined &&
    blocksIn.some((ob) => ob.block === l && (ob.type === q.type[i] || nowNamed(l, ob.type) === cat.blocks[i].types[q.type[i]]?.name || retiredType(l, ob.type)))));   // (a retired type is off here, but a scene may have another)
  const since = (v) => (layoutOf(cat.version) >= v) - (fileV >= v);   // 1: an older file on a newer pedal, -1: the other way
  if (since(102) && !levelled) warn.push(...matchLevels(q, since(102), known(LEVEL_CHANGE)));
  if (since(103)) warn.push(...matchOwnLevels(q, since(103), known(LEVEL_FIX)));
  if (Array.isArray(o.order)) {
    const ord = o.order.map((l) => typeof l === "number" ? l : byLabel.get(l));
    if (ord.length === q.order.length && new Set(ord).size === ord.length && ord.every((x) => x !== undefined && x >= 0 && x < q.order.length)) q.order = ord;
    else if (ord.length < q.order.length && new Set(ord).size === ord.length && ord.every((x) => x !== undefined && x >= 0 && x < q.order.length)) {
      // a file from before a block existed (v75: BST): the new blocks come in after GT (its place in the default order), else at the end
      for (let m = 0; m < q.order.length; m++) if (!ord.includes(m)) { const g = cat.blocks[m].label === "BST" ? ord.indexOf(byLabel.get("GT")) : -1; ord.splice(g >= 0 ? g + 1 : ord.length, 0, m); }
      q.order = ord;
    } else warn.push("block order not usable: default order kept");
  }
  if (q.rtSplit !== undefined) {                                  // (the base's routing is not the file's)
    Object.assign(q, { rtSplit: 0, rtMerge: 0, rtB: 0 });
    if (o.routing !== undefined && !routingFromJSON(o.routing, q, byLabel)) warn.push("routing could not be used: the serial chain kept");
  }
  return { preset: q, warn };
}
// F1: preset conversion is the web app's, not the pedal's. A store written by a firmware older than CONVERTED_IN has an older layout: below 0.19.0 the old
// meanings of the controls in PARAM_MIGRATIONS (PICKUP and PERC where TONE and RELEASE are now), below 0.22.0 the volumes from before LEVEL_CHANGE, below 0.26.0 the LEVELs from before LEVEL_FIX. Only stores from CONVERT_FROM up are supported.
export const CONVERT_FROM = "0.18.0", CONVERTED_IN = LAYOUTS[0][0];
export function cmpVer(a, b) {
  const x = String(a).split(".").map(Number), y = String(b).split(".").map(Number);
  for (let i = 0; i < 3; i++) if ((x[i] || 0) !== (y[i] || 0)) return (x[i] || 0) < (y[i] || 0) ? -1 : 1;
  return 0;
}
// "supported" (can be converted: 0.18.0 up), "current" (nothing to convert), or "unsupported" (older than 0.18.0, or not a version)
export function storeStatus(version) {
  if (!/^\d+\.\d+\.\d+$/.test(String(version))) return "unsupported";
  if (cmpVer(version, CONVERT_FROM) < 0) return "unsupported";
  return cmpVer(version, CONVERTED_IN) < 0 ? "supported" : "current";
}
// what importing a list of presets would do to a bank (WP A3): the entries that name a slot, which are the player's and which go back to factory, and every
// slot of the pedal's that holds a saved preset of the player's and would be replaced or reset
export function planImport(list, slots) {
  const seen = new Set();
  for (const [i, o] of list.entries()) {
    if (!Number.isInteger(o?.slot) || o.slot < 1 || o.slot > slots.length)
      throw fail("format", `Entry ${i + 1} needs a slot from 1 to ${slots.length}.`);
    if (seen.has(o.slot)) throw fail("format", `Slot ${o.slot} appears twice.`);
    seen.add(o.slot);
  }
  const mine = list.filter((o) => !o.factory), factory = list.filter((o) => o.factory);
  return { ok: list, mine, factory, lost: list.filter((o) => slots[o.slot - 1].saved) };
}

// Check every entry before the editor shows a replacement plan or touches the live sound.
export function parsePresetFile(text, cat) {
  const file = JSON.parse(text);
  const list = file?.format === "openpocket-presets" ? file.presets : Array.isArray(file?.blocks) ? [file] : null;
  if (!Array.isArray(list)) throw fail("format", "not a recognised preset file");
  if (file.format && file.version !== undefined && file.version !== 1) throw fail("format", "unsupported preset file version");
  const within = (v, max = 100) => Number.isInteger(v) && v >= 0 && v <= max;
  const types = new Map(cat?.blocks.map((b) => [b.label, b.types]));
  for (const [i, o] of list.entries()) {
    const bad = (why) => { throw fail("format", `Entry ${i + 1}: ${why}.`); };
    if (!o || typeof o !== "object" || Array.isArray(o)) bad("invalid preset");
    if (o.factory !== undefined && typeof o.factory !== "boolean") bad("invalid factory flag");
    if (list.length > 1 && o.factory) continue; // a reset needs only a destination
    if ((o.name !== undefined && typeof o.name !== "string") || (o.v !== undefined && !within(o.v, LAYOUTS[0][1])) ||
        (o.patchVolume !== undefined && !within(o.patchVolume))) bad("invalid preset settings or layout version");
    if (o.valve !== undefined && (typeof o.valve?.on !== "boolean" || !within(o.valve.drive) ||
        (o.valve.level !== undefined && !within(o.valve.level, VALVE_LEVEL_MAX)))) bad("invalid valve settings");
    if (!Array.isArray(o.blocks) || !o.blocks.length) bad("missing blocks");
    const labels = new Set();
    for (const b of o.blocks) {
      if (typeof b?.block !== "string" || labels.has(b.block)) bad("invalid or repeated block");
      labels.add(b.block);
      const choices = types.get(b.block);
      if (cat && !choices) bad("unknown block");
      if (!retiredType(b.block, b.type) && (typeof b.type === "string" ? !b.type || (choices && !choices.some((t) => t.name === nowNamed(b.block, b.type)))
          : !Number.isInteger(b.type) || b.type < 0 || (choices && !choices[b.type]))) bad("unknown effect type");
      if (typeof b.on !== "boolean" || !Array.isArray(b.params) || b.params.length !== 5 ||
          !b.params.every((v) => within(v))) bad("invalid block settings");
    }
    if (cat && labels.size !== types.size && !(labels.size === NB0 && cat.blocks.slice(0, NB0).every((b) => labels.has(b.label)))) bad("incomplete block list");
    if (o.order !== undefined && (!Array.isArray(o.order) || o.order.length !== labels.size ||
        new Set(o.order).size !== labels.size || !o.order.every((l) => labels.has(l)))) bad("invalid block order");
    if (o.routing !== undefined) {
      const byLabel = new Map((cat?.blocks.map((b) => b.label) ?? [...labels]).map((l, j) => [l, j]));
      const order = (o.order ?? [...labels]).map((l) => byLabel.get(l));
      if (!routingFromJSON(o.routing, { order }, byLabel)) bad("invalid parallel routing");
    }
    if (!frozenOk(o.frozen)) bad("invalid frozen amp");
    const d = o.sceneData, n = labels.size, { bare, three, four } = sceneSizes(n);
    if (d !== undefined) {
      if (!Array.isArray(d) || ![bare, three, ...(n > NB0 ? [four] : [])].includes(d.length) ||
          !d.every((v) => within(v, 127)) || !START_OK(d[0], d.length === four)) bad("invalid scene data");
      // Same scene bounds as ed_take_scene in firmware/px_editor.h.
      if ([...d.slice(1, 31), ...(d.length === four ? d.slice(three, three + 10) : [])].some((v, j) => j % 10 !== 9 && v > 0 && v < 32)) bad("invalid scene name");
      for (const { at, types } of otherSounds(d, n)) {
        const end = at + 2 + labels.size * 5;
        if (d[at + 1] >= 1 << labels.size - 7 || d.slice(at + 2, end).some((v) => v > 100) ||
            d[end] > 1 || d[end + 1] > 100 || d[end + 2] > VALVE_LEVEL_MAX || d[end + 3] > 100) bad("invalid scene settings");
        if (cat && d.length > types && !cat.blocks.slice(0, n).every((b, j) => d[types] === 127 ? types < three && d[types + j] === 127 : b.types[d[types + j]])) bad("invalid scene types");
      }
    }
  }
  return list;
}

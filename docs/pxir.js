// SPDX-License-Identifier: GPL-3.0-only
// YAFX web editor: a cabinet's impulse response for the pedal (CAB type USER IR). A WAV file (PCM 8 to 32 bits or float, any rate; of a stereo one the
// left side) is brought to 44.1 kHz, cut to its first IR_LEN samples from the onset, faded out, and packed for a slot (firmware/px_irs.h). The pedal
// sets the level by itself: every IR as loud as the modelled cabinets.

import { crc16 } from "./pxnam.js";

export const IR_LEN = 512, IR_SR = 44100, IR_FADE = 64;

export function parseWav(buf) {                         // -> { sampleRate, channels, x: Float32Array }
  const v = new DataView(buf), id = (p) => String.fromCharCode(v.getUint8(p), v.getUint8(p + 1), v.getUint8(p + 2), v.getUint8(p + 3));
  if (v.byteLength < 12 || id(0) !== "RIFF" || id(8) !== "WAVE") throw new Error("this is not a WAV file");
  let p = 12, fmt = -1, data = null;
  while (p + 8 <= v.byteLength && !data) {
    const n = v.getUint32(p + 4, true);
    if (id(p) === "fmt " && n >= 16 && p + 8 + n <= v.byteLength) fmt = p + 8;
    if (id(p) === "data") data = [p + 8, Math.min(n, v.byteLength - p - 8)];
    p += 8 + n + (n & 1);
  }
  if (fmt < 0 || !data) throw new Error("the WAV file has no format or no data");
  const ch = v.getUint16(fmt + 2, true), sr = v.getUint32(fmt + 4, true), bits = v.getUint16(fmt + 14, true);
  let tag = v.getUint16(fmt, true);
  if (tag === 0xFFFE && fmt + 26 <= v.byteLength) tag = v.getUint16(fmt + 24, true);   // WAVE_FORMAT_EXTENSIBLE: the sub-format's first 2 bytes
  const read = { "1:8": (o) => (v.getUint8(o) - 128) / 128, "1:16": (o) => v.getInt16(o, true) / 32768, "1:24": (o) => (v.getUint16(o, true) | v.getInt8(o + 2) << 16) / 8388608,
    "1:32": (o) => v.getInt32(o, true) / 2147483648, "3:32": (o) => v.getFloat32(o, true), "3:64": (o) => v.getFloat64(o, true) }[`${tag}:${bits}`];
  if (!read || ch < 1 || sr < 8000 || sr > 384000) throw new Error("this kind of WAV file is not supported: save it as 16-bit, 24-bit or float");
  const frame = ch * bits / 8, n = Math.min(Math.floor(data[1] / frame), sr * 10), x = new Float32Array(n);
  for (let i = 0; i < n; i++) x[i] = read(data[0] + i * frame);
  if (!n) throw new Error("the WAV file is empty");
  if (!x.every(Number.isFinite)) throw new Error("the WAV file holds values that are not numbers");
  return { sampleRate: sr, channels: ch, x };
}

// the first `count` samples of x (at sr) at 44.1 kHz: a windowed sinc (Kaiser), a low-pass at the lower Nyquist when the rate goes down
export function resample(x, sr, count = IR_LEN) {
  if (sr === IR_SR) return Float32Array.from({ length: count }, (_, i) => x[i] || 0);
  const r = IR_SR / sr, fc = Math.min(1, r), w = Math.ceil(24 / fc), out = new Float32Array(count);
  const i0 = (t) => { let s = 1, d = 1; for (let k = 1; k < 30; k++) { d *= (t / (2 * k)) ** 2; s += d; } return s; }, kn = i0(8.6);
  for (let i = 0; i < count; i++) {
    const t = i / r, c = Math.floor(t);
    let acc = 0;
    for (let k = Math.max(0, c - w + 1); k <= c + w && k < x.length; k++) {
      const d = (t - k) * fc, u = (t - k) / (w + 1);
      if (Math.abs(u) < 1) acc += x[k] * (d === 0 ? 1 : Math.sin(Math.PI * d) / (Math.PI * d)) * i0(8.6 * Math.sqrt(1 - u * u)) / kn;
    }
    out[i] = acc * fc;
  }
  return out;
}

// a read WAV -> { h: IR_LEN taps, note: what was done to it }
export function prepareIr({ x, sampleRate: sr, channels }) {
  const peak = x.reduce((m, v) => Math.max(m, Math.abs(v)), 0);
  if (!(peak > 1e-6)) throw new Error("the WAV file is silent");
  const on = Math.max(0, x.findIndex((v) => Math.abs(v) >= peak * 0.01) - Math.round(sr * 0.0001));   // the silence before the onset goes, but for 0.1 ms
  const src = x.subarray(on), h = resample(src, sr), longer = src.length * IR_SR / sr > IR_LEN;
  if (longer) for (let i = 0; i < IR_FADE; i++) h[IR_LEN - IR_FADE + i] *= 0.5 + 0.5 * Math.cos(Math.PI * (i + 1) / IR_FADE);
  const note = [longer && `first 11.6 ms of ${Math.round(src.length / sr * 1000)}`, sr !== IR_SR && `from ${sr / 1000} kHz`, channels > 1 && "left side"].filter(Boolean).join(", ");
  return { h, note };
}

// what a slot holds: the header's first 28 bytes and the samples, little endian
export function packIr(name, h) {
  const scale = h.reduce((m, v) => Math.max(m, Math.abs(v)), 0) || 1, data = new Uint8Array(IR_LEN * 2), d = new DataView(data.buffer), header = new Uint8Array(28), v = new DataView(header.buffer);
  for (let i = 0; i < IR_LEN; i++) d.setInt16(2 * i, Math.round(h[i] / scale * 32767), true);
  v.setUint32(0, 0x52494659, true);           // "YFIR"
  v.setUint16(4, 1, true);
  v.setUint16(6, IR_LEN, true);
  const nm = name.toUpperCase().replace(/[^ -~]/g, "?").slice(0, 11);
  for (let i = 0; i < nm.length; i++) header[8 + i] = nm.charCodeAt(i);
  v.setFloat32(20, scale, true);
  v.setUint16(24, crc16(data), true);
  return { header, data };
}

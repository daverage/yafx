// SPDX-License-Identifier: GPL-3.0-only
// YAFX — the editor's link over Bluetooth LE MIDI, for browsers that have Web Bluetooth (Chrome and Edge on a computer or an Android phone).
// Web MIDI cannot see a BLE-MIDI device on Windows or Android (Mac pairs it in Audio MIDI Setup and then does), so this talks to the
// standard BLE-MIDI service itself and presents it in the shape pxedit.js's Editor expects of Web MIDI: { inputs, outputs } of ports with
// name / state / open / onmidimessage / send. The frames are the editor's own SysEx (docs/EDITOR-PROTOCOL.md "Over Bluetooth").
// The packet format is "Specification for MIDI over Bluetooth Low Energy" 1.0: header 10hhhhhh, then per message a timestamp octet
// 1lllllll and the message; a SysEx goes on over packets (a continuation packet is a header and then data at once) and ends with a
// timestamp octet and F7. Web Bluetooth does not show the ATT MTU, so packets are 20 octets (the minimum every link carries).

export const MIDI_SERVICE = "03b80e5a-ede8-4b33-a751-6ce34ec4c700";
export const MIDI_CHARACTERISTIC = "7772e5db-3868-4112-a1a9-f2669d106bf3";
export const PAYLOAD = 20;

// one MIDI message (F0 ... F7 for SysEx, or a short message) -> notifications of at most "payload" octets
export function encode(msg, t = 0, payload = PAYLOAD) {
  const bytes = Array.from(msg), out = [];
  const hdr = () => 0x80 | ((t >> 7) & 0x3F), lo = () => 0x80 | (t & 0x7F);
  if (!bytes.length) return out;
  if (bytes[0] !== 0xF0) return [Uint8Array.from([hdr(), lo(), ...bytes])];
  let cur = [hdr(), lo()], first = true;
  const flush = () => { out.push(Uint8Array.from(cur)); cur = [hdr()]; first = false; };
  for (let i = 0; i < bytes.length; i++) {
    const b = bytes[i];
    if (b === 0xF7) {
      if (cur.length + 2 > payload) flush();
      cur.push(lo(), 0xF7);
    } else {
      if (cur.length >= payload) flush();
      cur.push(b);
    }
  }
  if (cur.length > 1 || first) out.push(Uint8Array.from(cur));
  return out;
}

// notifications -> messages (a SysEx whole, F0 ... F7; channel messages and system common as they are; real-time ignored)
export class Decoder {
  constructor(onMessage) { this.on = onMessage; this.reset(); }
  reset() { this.sx = null; this.msg = null; this.need = 0; this.rs = 0; this.afterTs = false; }
  push(p) {
    const d = p instanceof Uint8Array ? p : Uint8Array.from(p);
    if (!d.length || !(d[0] & 0x80)) return;
    this.afterTs = false;
    for (let i = 1; i < d.length; i++) {
      const b = d[i];
      if (this.sx) {
        if (!(b & 0x80)) { this.sx.push(b); this.afterTs = false; continue; }
        if (!this.afterTs) { this.afterTs = true; continue; }       // a timestamp octet inside the SysEx
        this.afterTs = false;
        if (b === 0xF7) { this.sx.push(0xF7); const m = Uint8Array.from(this.sx); this.sx = null; this.on(m); }
        continue;                                                   // (a real-time message: ignored)
      }
      if (b & 0x80) {
        if (!this.afterTs) { this.afterTs = true; continue; }       // the timestamp octet before a status
        this.afterTs = false;
        if (b === 0xF0) { this.sx = [0xF0]; this.msg = null; }
        else if (b >= 0xF8) { /* real-time */ }
        else if (b >= 0x80 && b < 0xF0) { this.rs = b; this.msg = [b]; this.need = (b & 0xF0) === 0xC0 || (b & 0xF0) === 0xD0 ? 1 : 2; }
        else this.msg = null;                                       // other system common: not used by the pedal
      } else if (this.msg) {
        this.afterTs = false;
        this.msg.push(b);
        if (this.msg.length > this.need) { this.on(Uint8Array.from(this.msg)); this.msg = [this.rs]; }
      }
    }
  }
}

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

// Ask the browser for the pedal (this must be the first thing a click handler does: Web Bluetooth wants the user's gesture),
// connect, and give back an object shaped like Web MIDI's access with the one port. Rejects if the user cancels the chooser.
// known: a device the page was allowed before (navigator.bluetooth.getDevices()): no chooser, so no click is needed (a reopened page)
export async function connectBle(nav = globalThis.navigator, now = () => Date.now(), known = null) {
  if (!nav || !nav.bluetooth) throw Object.assign(new Error("this browser has no Web Bluetooth"), { code: "unsupported" });
  const dev = known || await nav.bluetooth.requestDevice({
    filters: [{ services: [MIDI_SERVICE] }, { namePrefix: "YAFX" }],
    optionalServices: [MIDI_SERVICE],
  });
  const name = /yafx/i.test(dev.name || "") ? dev.name : `YAFX ${dev.name || "Bluetooth"}`;
  const input = { name, state: "connected", onmidimessage: null, open: async () => { } };
  const output = { name, state: "connected", open: async () => { }, send: null };
  const access = { inputs: new Map([[name, input]]), outputs: new Map([[name, output]]), onstatechange: null, device: dev, bluetooth: true };
  const dec = new Decoder((m) => { if (input.onmidimessage) input.onmidimessage({ data: m }); });
  const onValue = (ev) => dec.push(new Uint8Array(ev.target.value.buffer, ev.target.value.byteOffset, ev.target.value.byteLength));
  let ch = null, chain = Promise.resolve();
  const setState = (s) => { input.state = output.state = s; if (access.onstatechange) { try { access.onstatechange({ port: input }); } catch (_) { } } };
  dev.addEventListener("gattserverdisconnected", () => { dec.reset(); setState("disconnected"); });
  const open = async () => {
    const server = await dev.gatt.connect();
    const svc = await server.getPrimaryService(MIDI_SERVICE);
    ch = await svc.getCharacteristic(MIDI_CHARACTERISTIC);
    ch.addEventListener("characteristicvaluechanged", onValue);
    await ch.startNotifications();
    dec.reset();
    setState("connected");
  };
  await open();
  output.send = (bytes) => {
    const parts = encode(bytes, now() & 0x1FFF);
    chain = chain.then(async () => {
      for (const p of parts) {
        if (!ch || !dev.gatt.connected) return;
        if (ch.writeValueWithoutResponse) await ch.writeValueWithoutResponse(p); else await ch.writeValue(p);
        await sleep(0);
      }
    }).catch(() => { });
  };
  access.reopen = async () => { if (!dev.gatt.connected) await open(); };      // after a drop: the same device, no chooser
  access.close = () => { try { if (ch) ch.removeEventListener("characteristicvaluechanged", onValue); if (dev.gatt.connected) dev.gatt.disconnect(); } catch (_) { } };
  return access;
}

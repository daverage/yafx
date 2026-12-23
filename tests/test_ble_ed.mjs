// SPDX-License-Identifier: GPL-3.0-only
// YAFX — the web editor over Bluetooth LE MIDI: docs/pxble.js (encode / decode, 20-octet notifications as Web Bluetooth gives them) and
// docs/pxedit.js against tests/edsim.c, whose editor frames go through the pedal's px_ble_ed.h and the pinned stack's BLE-MIDI codec (ble_midi.c).
import { spawn } from "node:child_process";
import { fileURLToPath } from "node:url";
import { join } from "node:path";
import { encode, Decoder } from "../docs/pxble.js";
import { C, Editor } from "../docs/pxedit.js";

const ROOT = fileURLToPath(new URL("..", import.meta.url));
const SIM = process.env.EDSIM || join(ROOT, "build", "edsim");
globalThis.localStorage = { getItem: () => null, setItem: () => {} };
let failed = 0;
const ok = (c, what) => { console.log(`${what.padEnd(72)} ${c ? "ok" : "FAIL"}`); if (!c) failed++; };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const same = (a, b) => a.length === b.length && a.every((x, i) => x === b[i]);

// ---- the codec on its own ----
{
  const msg = [0xF0, 0x7D, 0x4F, 0x50, 0x01, ...Array.from({ length: 60 }, (_, i) => i & 0x7F), 0xF7];
  const parts = encode(msg, 0x1234);
  ok(parts.every((p) => p.length <= 20 && (p[0] & 0xC0) === 0x80), `encode: ${parts.length} notifications of at most 20 octets, each with a header`);
  ok(parts[0][1] === (0x80 | (0x1234 & 0x7F)) && parts[0][2] === 0xF0, "encode: header, timestamp, F0");
  ok(parts.slice(1).every((p) => p[1] < 0x80 || p === parts.at(-1)), "encode: continuation packets are a header and data at once");
  const got = []; const d = new Decoder((m) => got.push(Array.from(m)));
  parts.forEach((p) => d.push(p));
  ok(got.length === 1 && same(got[0], msg), "decode: the SysEx comes back whole across notifications");
  for (let n = 0; n < 40; n++) {                                // every length around the packet edges, the closing F7 included
    const m = [0xF0, ...Array.from({ length: n }, (_, i) => (i * 7 + 1) & 0x7F), 0xF7], g = [];
    const dd = new Decoder((x) => g.push(Array.from(x)));
    encode(m, 99).forEach((p) => dd.push(p));
    if (g.length !== 1 || !same(g[0], m)) { ok(false, `round trip of a SysEx with ${n} data octets`); break; }
    if (n === 39) ok(true, "round trip of SysEx with 0 to 39 data octets");
  }
  const cc = []; new Decoder((m) => cc.push(Array.from(m))).push(Uint8Array.from([0x80, 0x81, 0xB0, 7, 100, 0x82, 7, 101]));
  ok(cc.length === 2 && same(cc[0], [0xB0, 7, 100]) && same(cc[1], [0xB0, 7, 101]), "decode: a Control Change, and running status");
}

// ---- the editor through the simulated pedal, over BLE-MIDI ----
function sim(cap) {
  const child = spawn(SIM, ["--ble-cap", String(cap)], { stdio: ["pipe", "pipe", "inherit"] });
  const input = { name: "YAFX", state: "connected", onmidimessage: null, open: async () => {} };
  const dec = new Decoder((m) => { if (input.onmidimessage) input.onmidimessage({ data: m }); });
  const output = { name: "YAFX", state: "connected", open: async () => {}, send: (b) => { for (const p of encode(b, Date.now() & 0x1FFF)) child.stdin.write("ble " + Buffer.from(p).toString("hex") + "\n"); } };
  const access = { inputs: new Map([["YAFX", input]]), outputs: new Map([["YAFX", output]]) };
  let buf = "", usb = 0, readyFn; const ready = new Promise((r) => { readyFn = r; });
  child.stdout.on("data", (x) => {
    buf += x.toString(); let i;
    while ((i = buf.indexOf("\n")) >= 0) {
      const ln = buf.slice(0, i); buf = buf.slice(i + 1);
      if (ln.startsWith("#port")) readyFn();
      else if (ln.startsWith("ble ")) dec.push(Uint8Array.from(Buffer.from(ln.slice(4), "hex")));
      else if (ln && !ln.startsWith("#")) usb++;
    }
  });
  const done = new Promise((r) => child.on("exit", r));
  return { access, ready, usb: () => usb, end: () => { child.stdin.end(); return done; }, raw: (l) => child.stdin.write(l + "\n") };
}
for (const cap of [20, 244]) {
  const s = sim(cap); await s.ready;
  const ed = new Editor(s.access, { timeout: 5000, infoTimeout: 5000 });
  const info = await ed.connect();
  ok(info && info.proto >= 1 && info.nblk === 10, `cap ${cap}: INFO over Bluetooth (${info && info.version})`);
  const t0 = Date.now(), cat = await ed.catalog();
  ok(cat.blocks.length === 10 && cat.blocks.reduce((n, b) => n + b.types.length, 0) > 50, `cap ${cap}: the catalogue is read (${Date.now() - t0} ms)`);
  const st = await ed.state();
  await ed.setParam(9, 0, 33);
  ok((await ed.state()).preset.p[9][0] === 33, `cap ${cap}: a parameter set over Bluetooth shows in the state`);
  const list = await ed.list();
  ok(Array.isArray(list) && list.length === info.nslot, `cap ${cap}: the preset list (${list.length} slots)`);
  const pushed = []; ed.onState = (x) => pushed.push(x); await ed.watch(true);
  s.raw("#pedal set 9 1 61"); await sleep(1500);
  ok(pushed.length > 0 && pushed.at(-1).preset.p[9][1] === 61, `cap ${cap}: a change on the pedal is pushed back over Bluetooth`);
  ok(s.usb() === 0, `cap ${cap}: no reply went out the USB path`);
  await s.end();
}
process.exit(failed ? 1 : 0);

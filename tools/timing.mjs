// SPDX-License-Identifier: GPL-3.0-only
// node tools/timing.mjs [--seconds SEC] [--label TEXT] [--bed]: the DSP block's time per audio block on the pedal (RANKED-UPDATES 26), read over USB MIDI.
// Starts the pedal's timing histogram afresh, waits, reads it: p50, p99, p99.9 and the largest time, in % of an audio block's interval, with the
// late blocks (a_xrun) and clips counted over the wait. Nothing is written to the pedal. Run it while the case under test is going (USB audio,
// the editor, a redraw, Bluetooth MIDI): one line per run, appended to build/timing.csv.  --editor polls PING every 50 ms meanwhile;
// --all runs every saved preset in turn (selected, not saved). --bed plays a guitar into the pedal meanwhile (tools/bed.mjs); without it the case
// is whatever is playing, and the line says so.
import { appendFileSync, mkdirSync } from "node:fs";
globalThis.localStorage ??= { getItem: () => null, setItem: () => {} };
const { Editor } = await import("../docs/pxedit.js");
const { nodeMidiAccess } = await import("./midi-node.mjs");
const arg = (n, d) => { const i = process.argv.indexOf(n); return i < 0 ? d : process.argv[i + 1]; };
const seconds = Number(arg("--seconds", 30)), label = String(arg("--label", ""));
const ed = new Editor(nodeMidiAccess((await import("@julusian/midi")).default));
const info = await ed.connect();
if (!info) { console.error("no pedal (close the web editor)"); process.exit(2); }
const busy = process.argv.includes("--editor");        // editor activity: a PING every 50 ms during the wait
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const bed = process.argv.includes("--bed"); let stopBed = async () => {}, code = 0;
async function measure(tag) {
  const a = await ed.ping(true);
  const end = Date.now() + seconds * 1000;
  while (Date.now() < end) { if (busy) await ed.ping(); else await sleep(500); await sleep(busy ? 50 : 0); }
  const b = await ed.ping(true);
  if (!b.timing) { console.error("this firmware does not report the timing histogram (0.18.0 and later do)"); throw new Error("no timing"); }
  const late = (b.xrun - a.xrun) & 0x3fff, clip = (b.clip - a.clip) & 0x3fff;
  const t = b.timing, line = `${info.name || "pedal"},${tag},${seconds} s,p50 ${t.p50},p99 ${t.p99},p99.9 ${t.p999},max ${t.max},late ${late},clips ${clip},load ${b.load},cores ${b.c1 ? 2 : 1},shed ${b.shed ? 1 : 0},${bed ? "bed" : "no bed"}`;
  console.log(line);
  mkdirSync("build", { recursive: true }); appendFileSync("build/timing.csv", line + "\n");
}
try {
if (bed) stopBed = await (await import("./bed.mjs")).startBed(ed);
if (process.argv.includes("--all")) {                  // every saved preset in turn (selected, not saved; the first one is selected again at the end)
  const list = await ed.list(), was = (await ed.state()).slot;
  try { for (const p of list) { await ed.select(p.slot); await sleep(1500); await measure(`${label} #${p.slot + 1} ${p.name}`.trim()); } }
  finally { await ed.select(was).catch(() => {}); }
} else await measure(label);
} catch (e) { console.error(e.message); code = 2; }
finally { await stopBed(); }
process.exit(code);

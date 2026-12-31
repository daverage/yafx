// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket — the web editor's own logic, without a browser or a pedal: the Control Change map and the learned
// controls (docs/pxmidi.js) against docs/MIDI.md. Run by tests/run_tests.sh.
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { ccParam, ccOn, ccToggle, ccType, ccTarget, toCc, fromCc, typeToCc, typeFromCc, decode, learn, resolve, action, cleanMappings, NBLK_CC, NPAR, PATCH } from "../docs/pxmidi.js";
import { parseValue } from "../docs/edcore.js";
import { Editor, sceneSounds, soundOf, clonePreset, planImport, parsePresetFile } from "../docs/pxedit.js";
import { sceneSizes, sceneCount, sceneDefault, hasFourth, threeScenes, otherSounds, START_OK } from "../docs/pxscene.js";
import { reading, othersLoad, loadWith, relief, pct, WARN_AT } from "../docs/edcost.js";
import { COST_MEASURED, costFit } from "../docs/pxcost.js";
import { soundDiff, History, describe } from "../docs/edhistory.js";
import { createGlobalSync } from "../docs/edglobalsync.js";
import { createTunerPoll } from "../docs/edtunerpoll.js";
import { applySlotChanges } from "../docs/edslotwrite.js";

const ROOT = fileURLToPath(new URL("..", import.meta.url));
const check = async (what, fn) => { await fn(); console.log(`${what.padEnd(76)} ok`); };

// ---- MIDI ----
await check("the Control Change map is the one docs/MIDI.md prints", () => {
  const md = readFileSync(`${ROOT}docs/MIDI.md`, "utf8");
  const rows = [...md.matchAll(/^\| (GATE|DYNAMICS|PITCH|SYNTH|SFX|EQ|MOD|DRIVE|FILTER|BST \(BOOST \/ PREAMP\)|AMP|CAB) \| (\d+) \| (\d+) \| (\d+) \| (\d+) \| (\d+) \| (\d+) \| (\d+) \|$/gm)];
  assert.equal(rows.length, NBLK_CC);
  rows.forEach((r, b) => {
    assert.equal(ccOn(b), +r[2]); assert.equal(ccType(b), +r[3]);
    for (let k = 0; k < NPAR; k++) assert.equal(ccParam(b, k), +r[4 + k]);
  });
  assert.equal(ccToggle(5), 13);
});
await check("every number of the map is unique, and ccTarget is its inverse", () => {
  const seen = new Set([7]);
  for (let b = 0; b < NBLK_CC; b++) {
    for (const [cc, t] of [[ccOn(b), { kind: "on", b }], [ccToggle(b), { kind: "toggle", b }], [ccType(b), { kind: "type", b }],
      ...Array.from({ length: NPAR }, (_, k) => [ccParam(b, k), { kind: "param", b, k }])]) {
      assert.ok(!seen.has(cc), `CC ${cc} twice`); seen.add(cc);
      assert.deepEqual(ccTarget(cc), t);
    }
  }
  assert.deepEqual(ccTarget(7), { kind: "master" });
  assert.deepEqual(ccTarget(3), { kind: "param", b: PATCH, k: 0 });
  for (let k = 0; k < 4; k++) assert.deepEqual(ccTarget(116 + k), { kind: "scene", k });
  for (const free of [0, 6, 32, 38, 64, 98, 101, 120, 127]) assert.equal(ccTarget(free), null);
});
await check("values scale as the pedal's: 0..100 to 0..127 and back exactly", () => {
  for (let v = 0; v <= 100; v++) assert.equal(fromCc(toCc(v)), v);
  assert.equal(toCc(100), 127); assert.equal(fromCc(64), 50);
  for (const n of [1, 4, 9, 11]) for (let t = 0; t < n; t++) assert.equal(typeFromCc(typeToCc(t, n), n), t);
  assert.equal(typeFromCc(127, 9), 8);
});
await check("messages are decoded; SysEx and data bytes are not musical", () => {
  assert.deepEqual(decode([0xB2, 11, 99]), { type: "cc", ch: 3, cc: 11, value: 99 });
  assert.deepEqual(decode([0xC0, 51]), { type: "pc", ch: 1, program: 51 });
  assert.equal(decode([0xF8]).type, "clock");
  assert.equal(decode([0xF0, 0x7D, 0xF7]), null);
  assert.equal(decode([0x40, 0x10]), null);
  assert.equal(decode([]), null);
});
await check("a learned control: one control per target and one target per control, in its scope", () => {
  let m = learn([], { ch: 1, cc: 11 }, { kind: "param", b: 5, k: 1 }, null, "a");
  m = learn(m, { ch: 1, cc: 12 }, { kind: "param", b: 5, k: 1 }, null, "b");           // the target taught again
  assert.deepEqual(m.map((x) => x.id), ["b"]);
  m = learn(m, { ch: 1, cc: 12 }, { kind: "on", b: 9, mode: "toggle" }, null, "c");      // the control taught again
  assert.deepEqual(m.map((x) => x.id), ["c"]);
  m = learn(m, { ch: 1, cc: 12 }, { kind: "param", b: 10, k: 2 }, 4, "d");               // the same control, for preset 05 only
  assert.deepEqual(m.map((x) => x.id), ["c", "d"]);
  assert.deepEqual(resolve(m, { ch: 1, cc: 12 }, 4).map((x) => x.id), ["d"], "the preset's own wins in that preset");
  assert.deepEqual(resolve(m, { ch: 1, cc: 12 }, 3).map((x) => x.id), ["c"]);
  assert.deepEqual(resolve(m, { ch: 2, cc: 12 }, 3), [], "another channel is another control");
});
await check("momentary switch follows press and release after reload", () => {
  const src = { ch: 1, cc: 27 };
  const maps = learn([], src, { kind: "on", b: 7, mode: "follow" }, null, "drive");
  const [map] = resolve(cleanMappings(JSON.parse(JSON.stringify(maps)), 2), src, 0);
  assert.deepEqual([127, 0, 64, 63].map(v => action(map, v, {}).v), [1, 0, 1, 0]);
});
await check("what a learned control does: settings, switches (flip or follow), types, preset steps", () => {
  const ctx = { on: (b) => b === 9, ntypes: () => 8 };
  assert.deepEqual(action({ tgt: { kind: "param", b: 5, k: 1 } }, 127, ctx), { do: "param", b: 5, k: 1, v: 100 });
  assert.deepEqual(action({ tgt: { kind: "on", b: 9, mode: "toggle" } }, 127, ctx), { do: "on", b: 9, v: 0 });
  assert.equal(action({ tgt: { kind: "on", b: 9, mode: "toggle" } }, 0, ctx), null, "the release of a footswitch does nothing");
  assert.deepEqual(action({ tgt: { kind: "on", b: 9, mode: "follow" } }, 0, ctx), { do: "on", b: 9, v: 0 });
  assert.deepEqual(action({ tgt: { kind: "on", b: 2, mode: "follow" } }, 64, ctx), { do: "on", b: 2, v: 1 });
  assert.deepEqual(action({ tgt: { kind: "type", b: 9 } }, 127, ctx), { do: "type", b: 9, t: 7 });
  const live = { on: () => 0, ntypes: () => 30, live: () => [16, 28, 29] };     // Synth2: the retired types are not counted
  assert.deepEqual(action({ tgt: { kind: "type", b: 3 } }, 0, live), { do: "type", b: 3, t: 16 });
  assert.deepEqual(action({ tgt: { kind: "type", b: 3 } }, 127, live), { do: "type", b: 3, t: 29 });
  assert.deepEqual(action({ tgt: { kind: "preset", step: -1 } }, 100, ctx), { do: "preset", step: -1 });
  assert.equal(action({ tgt: { kind: "preset", step: 1 } }, 10, ctx), null);
});
await check("stored controls that are not well formed are dropped", () => {
  const good = { id: "a", src: { ch: 1, cc: 11 }, tgt: { kind: "param", b: 5, k: 1 }, slot: null };
  const list = [good, { src: { ch: 0, cc: 11 }, tgt: good.tgt, slot: null }, { src: good.src, tgt: { kind: "param", b: 14, k: 0 }, slot: null },
    { src: good.src, tgt: { kind: "on", b: 1 }, slot: null }, { src: good.src, tgt: { kind: "preset", step: 2 }, slot: null }, null, "x"];
  assert.deepEqual(cleanMappings(list), [good]);
  assert.deepEqual(cleanMappings("nonsense"), []);
});

// ---- a value typed by hand ----
const row = (fn) => Array.from({ length: 101 }, (_, v) => fn(v));
await check("a typed value: the pedal's own text, or the nearest number in its unit", () => {
  const ms = row((v) => (v < 50 ? `${v * 20} ms` : `${(v / 50).toFixed(2)} s`));      // 0 ms .. 980 ms, 1.00 s .. 2.00 s
  assert.equal(parseValue(ms, "400 ms", 3), 20);
  assert.equal(parseValue(ms, "407ms", 3), 20, "the nearest");
  assert.equal(parseValue(ms, "0.4 s", 3), 20, "seconds where the pedal shows milliseconds");
  assert.equal(parseValue(ms, "1500 ms", 3), 75);
  assert.equal(parseValue(ms, "400", 3), 20, "no unit: the one shown now (ms)");
  assert.equal(parseValue(ms, "1.5", 60), 75, "no unit: the one shown now (s)");
  assert.equal(parseValue(ms, "1,5 s", 60), 75, "a decimal comma");
  assert.equal(parseValue(ms, "9 s", 3), 100, "past the end: the end");
  assert.equal(parseValue(ms, "3 dB", 3), null, "another kind of unit");
  const hz = row((v) => (v < 50 ? `${100 + v * 18} Hz` : `${(v / 50).toFixed(2)} kHz`));
  assert.equal(parseValue(hz, "1.5k", 0), 75); assert.equal(parseValue(hz, "1500 Hz", 0), 75); assert.equal(parseValue(hz, "0.19 kHz", 99), 5);
  const bare = row((v) => String(100 + v * 10));                                      // a frequency as a bare number
  assert.equal(parseValue(bare, "500 Hz", 0), 40); assert.equal(parseValue(bare, "0.5 kHz", 0), 40); assert.equal(parseValue(bare, "5 ms", 0), null);
  const db = row((v) => `${v > 50 ? "+" : ""}${(v - 50) / 2} dB`);
  assert.equal(parseValue(db, "-6", 50), 38); assert.equal(parseValue(db, "−6 dB", 50), 38); assert.equal(parseValue(db, "+6db", 50), 62); assert.equal(parseValue(db, "6", 50), 62);
});
await check("a typed value: no texts, names, equal texts, nonsense", () => {
  assert.equal(parseValue(null, "42", 0), 42); assert.equal(parseValue(null, "42 %", 0), 42); assert.equal(parseValue(null, "41.6", 0), 42);
  assert.equal(parseValue(null, "250", 0), 100); assert.equal(parseValue(null, "-3", 9), 0);
  for (const bad of ["", "  ", "loud", "4 2 x", "1.2.3", "42 ms"]) assert.equal(parseValue(null, bad, 7), null, bad);
  const named = row((v) => (v < 50 ? "SLOW" : "FAST"));
  assert.equal(parseValue(named, "slow", 99), 49, "of equal texts, the one nearest to the value now");
  assert.equal(parseValue(named, "fast", 10), 50);
  assert.equal(parseValue(named, "30", 10), null, "a setting of names takes no number");
  const mixed = row((v) => (v === 0 ? "OFF" : `${v} %`));
  assert.equal(parseValue(mixed, "off", 40), 0); assert.equal(parseValue(mixed, "12", 0), 12, "the value now is a name: the others' unit");
});

// ---- scenes, cost, undo: a sound of ten blocks ----
const sound = (o = {}) => ({ name: "A", on: Array(10).fill(0), type: Array(10).fill(0), p: Array.from({ length: 10 }, (_, b) => Array.from({ length: 5 }, (_, k) => b * 5 + k)),
  order: [...Array(10).keys()], valveOn: false, valveDrive: 10, valveLevel: 24, patchVolume: 50, ...o });
await check("the scenes' sounds from a patch: the default scene is the preset, the others in order", () => {
  const rec = (mask, v) => [mask & 127, mask >> 7, ...Array(50).fill(v), 1, v + 1, v + 2, v + 3];
  const data = (head) => [head, ...Array(30).fill(0), ...rec(0b1000000001, 20), ...rec(0b10, 60)];
  const q = { ...sound({ patchVolume: 47 }), sceneData: data(2) };                     // B is the default, three scenes
  const s = sceneSounds(q);
  assert.equal(s.length, 3);
  assert.deepEqual(s[1], soundOf(q));
  assert.deepEqual(s[0].on, [1, 0, 0, 0, 0, 0, 0, 0, 0, 1]); assert.deepEqual(s[0].p[9], [20, 20, 20, 20, 20]);
  assert.deepEqual([s[0].valveOn, s[0].valveDrive, s[0].valveLevel, s[0].patchVolume], [true, 21, 22, 23]);
  assert.deepEqual(s[2].on, [0, 1, 0, 0, 0, 0, 0, 0, 0, 0]); assert.equal(s[2].patchVolume, 63);
  assert.equal(sceneSounds({ ...q, sceneData: data(2 | 4) }).length, 2, "two scenes: C is left out");
  assert.equal(sceneSounds(sound()), null); assert.equal(sceneSounds({ ...q, sceneData: data(0) }), null);
});
await check("four scenes: the record's start byte, its lengths, and three of the four for an older pedal", () => {
  const nb = 14, { sound: n, three, four } = sceneSizes(nb);
  assert.deepEqual([three, four], [211, 311]);
  assert.deepEqual([1, 3, 5, 6, 9, 12].map((s) => [sceneCount(s), sceneDefault(s)]), [[3, 1], [3, 3], [2, 1], [2, 2], [4, 1], [4, 4]]);
  for (const s of [9, 12]) assert.ok(START_OK(s, true) && !START_OK(s, false));
  for (const s of [0, 4, 7, 8, 13]) assert.ok(!START_OK(s, true));
  const d = Array.from({ length: four }, (_, i) => i % 100), at = otherSounds(d, nb);
  d[0] = 9;
  assert.ok(hasFourth(d, nb)); assert.equal(at.length, 3); assert.equal(at[2].at, three + 10); assert.equal(at[2].types, three + 10 + n);
  assert.deepEqual(threeScenes(d, nb), [1, ...d.slice(1, three)]); d[0] = 12; assert.equal(threeScenes(d, nb)[0], 3);
});
await check("a MIDI button per scene: a press selects it, letting go does nothing", () => {
  const press = (value) => action({ tgt: { kind: "scene", k: 3 } }, value, { on: () => false, ntypes: () => 1 });
  assert.deepEqual([press(127), press(64), press(63), press(0)], [{ do: "scene", s: 3 }, { do: "scene", s: 3 }, null, null]);
});
const cat = { blocks: Array.from({ length: 10 }, (_, b) => ({ label: `B${b}`, name: `BLOCK ${b}`, types: [{ name: "ONE" }, { name: "TWO" }] })) };
cat.blocks[2] = { label: "PIT", name: "PITCH", types: [{ name: "DETUNE" }, { name: "POLY OCTAVE" }] };
cat.blocks[3] = { label: "SYN", name: "SYNTH", types: [{ name: "MONO SYNTH" }, { name: "ENSEMBLE" }] };
await check("the load of the other blocks: the reading, less the block, plus what changed since", () => {
  const now = sound(); now.on[2] = 1; now.type[2] = 1;
  const prof = [0, 0, 44, 0, 0, 0, 0, 0, 0, 0], r = reading({ load: 60, prof }, now);
  assert.equal(othersLoad(r, cat.blocks, now, 2), 16, "its own measured share comes off");
  assert.equal(othersLoad(r, cat.blocks, now, 3), 60, "a block that is off takes nothing");
  const later = clonePreset(now); later.on[3] = 1; later.type[3] = 1;
  assert.equal(othersLoad(r, cat.blocks, later, 2), 16 + costFit("SYN", "ENSEMBLE"), "a block switched on since counts at the table's cost");
  const off = clonePreset(now); off.on[2] = 0;
  assert.equal(othersLoad(r, cat.blocks, off, 3), 16, "and one switched off since is gone");
  assert.equal(othersLoad(reading({ load: 60 }, now), cat.blocks, now, 2), 60 - costFit("PIT", "POLY OCTAVE"), "no shares from the pedal: the table");
  assert.equal(othersLoad(reading({ load: 16, prof: Array(10).fill(0) }, now, [2]), cat.blocks, now, 3), 16 + costFit("PIT", "POLY OCTAVE"), "a block shed for the load comes back with its cost");
  assert.ok(costFit("SYN", "ENSEMBLE") > 0 && costFit("PIT", "POLY OCTAVE") > 0);
  assert.equal(pct(0.4), "under 1%"); assert.equal(pct(12.6), "13%"); assert.equal(pct(0), "0%");
});
await check("the load estimate knows what the second core takes over (measured on a pedal)", () => {
  const L = ["GT", "PIT", "SYN", "AMP", "CAB", "DLY", "REV"], T = { PIT: ["POLY OCTAVE", "WHAMMY"], SYN: ["ENSEMBLE"], AMP: ["5150", "NAM"], CAB: ["4x12 V30"], DLY: ["DIGITAL"], REV: ["HALL"] };
  const blocks = L.map((label) => ({ label, types: (T[label] || ["X"]).map((name) => ({ name })) })), fit = (b, t) => costFit(L[b], blocks[b].types[t].name);
  const q = (...o) => { const p = { on: L.map(() => 0), type: L.map(() => 0), order: L.map((_, i) => i), rtSplit: 0 }; for (const [l, t = 0] of o) { p.on[L.indexOf(l)] = 1; p.type[L.indexOf(l)] = t; } return p; };
  assert.equal(relief(blocks, q(["AMP"], ["CAB"])), 0, "no octave or synth: nothing is shared");
  assert.equal(relief(blocks, q(["PIT", 1], ["AMP"])), 0, "nor behind an octave that runs on one core");
  const near = (a, b, m) => assert.ok(Math.abs(a - b) < 1e-9, `${m}: ${a}, not ${b}`), idle = COST_MEASURED.idle;
  // behind a bank both cores share: half of all that is not the bank (the firmware's own work too), and 0.87 of the bank
  near(relief(blocks, { ...q(["PIT"], ["AMP"]), rtSplit: 1, rtMerge: 3 }), (idle + fit(3, 0)) / 2 + 0.13 * fit(1, 0), "behind an octave the amp after the merge is shared");
  near(relief(blocks, { ...q(["PIT"], ["AMP"]), rtSplit: 1, rtMerge: 7 }), relief(blocks, q(["PIT"], ["AMP"])), "paths on and nothing on B: as without them");
  near(relief(blocks, { ...q(["PIT"], ["AMP"]), rtSplit: 1, rtMerge: 7, rtB: 1 << 1 }), relief(blocks, q(["PIT"], ["AMP"])), "the octave on the other path");
  assert.equal(relief(blocks, { ...q(["PIT"], ["AMP"]), order: [0, 3, 1, 2, 4, 5, 6], rtSplit: 1, rtMerge: 3 }), 0, "an effect behind the amp on its own path keeps it");
  near(relief(blocks, { ...q(["PIT"], ["AMP"]), order: [0, 3, 1, 2, 4, 5, 6], rtSplit: 1, rtMerge: 3, rtB: 1 << 1 }), relief(blocks, q(["PIT"], ["AMP"])), "on the other path it does not");
  assert.equal(relief(blocks, { ...q(["PIT"], ["AMP"]), order: [0, 3, 1, 2, 4, 5, 6], rtSplit: 2, rtMerge: 4 }), 0, "an amp before the split is not the end");
  near(relief(blocks, q(["PIT"], ["AMP"], ["CAB"])), (idle + fit(3, 0) + fit(4, 0)) / 2 + 0.13 * fit(1, 0), "half of the chain's end");
  near(relief(blocks, q(["PIT"], ["CAB"])), fit(4, 0), "never more than the end itself");
  // a heavy chain with no bank (px_tail.h tail_heavy): the larger of the front with the firmware's work, and the end
  const h = q(["PIT", 1], ["AMP"], ["CAB"], ["DLY"], ["REV"]);          // 10 + 44 + 145 + 30 + 17 + 51: 297 of the 280 it takes
  near(relief(blocks, h), idle + fit(1, 1), "a heavy chain is shared without an octave or a synth");
  near(relief(blocks, { ...h, on: h.on.map((v, i) => (L[i] === "DLY" ? 0 : v)), valveOn: false }), idle + fit(1, 1), "280 is enough");
  assert.equal(relief(blocks, q(["PIT", 1], ["AMP"], ["CAB"], ["DLY"])), 0, "246 is not");
  assert.ok(relief(blocks, { ...q(["AMP"], ["CAB"], ["REV"], ["DLY"]), valveOn: true }) > 0, "the valve counts");
  assert.equal(relief(blocks, { ...q(["PIT"], ["AMP"]), order: [0, 3, 1, 2, 4, 5, 6] }), 0, "an amp before the octave is not its end");
  // POLY OCTAVE + NAM + CAB was measured at 82 with 7 idle: switching the CAB on from POLY OCTAVE + NAM (79)
  const r = reading({ load: 79, c1: true }, q(["PIT"], ["AMP", 1])), w = loadWith(r, blocks, q(["PIT"], ["AMP", 1]), 4, 0, fit(4, 0));
  assert.ok(Math.abs(w - 82) <= 3, `POLY OCTAVE + NAM + CAB: ${w}`);
  // and NAM chosen beside a POLY OCTAVE alone (7 idle + 34): 79 measured
  const o = loadWith(reading({ load: 41, c1: true }, q(["PIT"])), blocks, q(["PIT"]), 3, 1, fit(3, 1)); assert.ok(Math.abs(o - 79) <= 6, `POLY OCTAVE + NAM: ${o}`);
  assert.equal(loadWith(reading({ load: 41, c1: false }, q(["PIT"])), blocks, q(["PIT"]), 3, 1, fit(3, 1)), 41 + fit(3, 1), "one core: nothing is taken over");
  // at 396 MHz (CLOCK SPEED) the table's figures come to 360/396 of themselves
  const f = loadWith(reading({ load: 41, c1: false, fast: true }, q(["PIT"])), blocks, q(["PIT"], ["CAB"]), 3, 1, 10), g = 41 + 10 + fit(4, 0) * 360 / 396; assert.ok(Math.abs(f - g) < 1e-9, `396 MHz: ${f}, not ${g}`);
});
const changed = (from, fn) => { const q = clonePreset(from); fn(q); return q; };
await check("undo: what differs between two sounds", () => {
  const a = sound();
  assert.equal(soundDiff(a, clonePreset(a)).size, 0);
  assert.deepEqual([...soundDiff(a, changed(a, (q) => { q.p[4][1] = 99; }))], [["p/4/1", [21, 99]]]);
  assert.deepEqual([...soundDiff(a, changed(a, (q) => { q.type[4] = 1; q.p[4][0] = 7; })).keys()], ["type/4", "p/4/0", "p/4/1", "p/4/2", "p/4/3", "p/4/4"], "a type takes its whole row along");
  assert.deepEqual([...soundDiff(a, changed(a, (q) => { q.on[4] = true; q.order.reverse(); q.patchVolume = 1; q.name = "B"; })).keys()], ["on/4", "order", "patchVolume", "name"]);
  const r = { ...a, rtSplit: 1, rtMerge: 3, rtGa: 80, rtGb: 80, rtB: 0 }, moved = changed(r, (q) => { q.order.reverse(); q.rtB = 2; });
  assert.deepEqual([...soundDiff(r, moved)].map(([k, v]) => [k, ...v]).slice(1), [["routing", [1, 3, 80, 80, 0], [1, 3, 80, 80, 2]]], "the parallel paths are part of the sound");
  assert.equal(describe({ d: soundDiff(r, moved) }, cat), "parallel paths");
});
await check("undo: a knob being turned is one step; a pause, another knob or a scene starts the next", () => {
  const h = new History(), d = (k, a, b) => new Map([[k, [a, b]]]);
  h.add(d("p/4/1", 10, 11), 0, 0); h.add(d("p/4/1", 11, 12), 0, 500); h.add(d("p/4/1", 12, 15), 0, 1400);
  assert.equal(h.undo.length, 1); assert.deepEqual(h.undo[0].d.get("p/4/1"), [10, 15]);
  h.add(d("p/4/1", 15, 16), 0, 2500); assert.equal(h.undo.length, 2, "a second later");
  h.add(d("p/4/2", 1, 2), 0, 2600); assert.equal(h.undo.length, 3, "another knob");
  h.add(d("p/4/2", 2, 3), 1, 2700); assert.equal(h.undo.length, 4, "another scene");
  h.add(d("on/4", 0, 1), 1, 2800); h.add(d("on/4", 1, 0), 1, 2900); assert.equal(h.undo.length, 6, "each press of a switch");
  h.add(d("p/5/0", 5, 9), 0, 9000); h.add(d("p/5/0", 9, 5), 0, 9100); assert.equal(h.undo.length, 6, "turned back: no step");
  h.add(d("p/5/0", 5, 8), 0, 9200); assert.equal(h.undo.length, 7);
});
await check("undo: back and forth; a new change drops what could be redone; the oldest go", () => {
  const h = new History(3), d = (a, b) => new Map([["on/1", [a, b]]]);
  assert.equal(h.take(-1), undefined);
  for (let i = 0; i < 5; i++) h.add(d(i, i + 1), 0, i * 5000);
  assert.equal(h.undo.length, 3);
  const e = h.take(-1); assert.deepEqual(e.d.get("on/1"), [4, 5]); assert.equal(h.redo.length, 1);
  assert.equal(h.take(1), e); assert.equal(h.redo.length, 0); h.take(-1);
  h.add(d(8, 9), 0, 99000); assert.equal(h.redo.length, 0);
  const t = new History(), p = (a, b) => new Map([["p/1/1", [a, b]]]);
  t.add(p(1, 2), 0, 0); t.take(-1); t.take(1); t.add(p(2, 3), 0, 100);
  assert.equal(t.undo.length, 2, "a step undone and redone is closed");
});
await check("undo: a step in words", () => {
  const a = sound(), say = (fn) => describe({ d: soundDiff(a, changed(a, fn)) }, cat);
  assert.equal(say((q) => { q.type[2] = 1; }), "PITCH DETUNE → POLY OCTAVE");
  assert.equal(say((q) => { q.on[3] = 1; }), "SYNTH on"); assert.equal(say((q) => { q.order.reverse(); }), "block order");
  assert.equal(say((q) => { q.p[4][1] = 99; }), "B4 1 21 → 99"); assert.equal(say((q) => { q.valveOn = true; }), "Valve on");
  assert.equal(say((q) => { q.p[4][1] = 99; q.on[4] = 1; }), "2 settings"); assert.equal(say((q) => { q.name = "B"; }), "name A → B");
});


// ---- the global settings' transport (RANKED-UPDATES 13, 14) ----
function fakeClock() {
  let now = 0, id = 0; const q = new Map();
  return { setT: (f, ms) => { q.set(++id, { f, at: now + ms }); return id; }, clearT: (i) => q.delete(i),
    async advance(ms) { const end = now + ms; for (;;) { const n = [...q].filter(([, t]) => t.at <= end).sort((a, b) => a[1].at - b[1].at)[0]; if (!n) break; q.delete(n[0]); now = n[1].at; n[1].f(); for (let k = 0; k < 8; k++) await Promise.resolve(); } now = end; } };
}
const gate = () => { let r; const p = new Promise((x) => { r = x; }); return { p, r }; };
function rig(over = {}) {
  const clk = fakeClock(), sent = [], commits = [], ed = { hasGlobal: true, ...over };
  const sync = createGlobalSync({ getEd: () => ed, onError: (w) => sync.errs.push(w), setT: clk.setT, clearT: clk.clearT });
  sync.errs = [];
  return { clk, sent, commits, ed, sync };
}
await check("global: an old reply does not undo a newer edit (HPF 20, then 80)", async () => {
  const { clk, sent, ed, sync } = rig(); const g1 = gate();
  ed.global = async (x) => { if (!x) return { hpf: 0 }; sent.push(x.hpf); if (sent.length === 1) await g1.p; return { ...x }; };
  ed.commit = async () => 0;
  await sync.load();
  sync.change({ hpf: 20 }); await clk.advance(120);           // 20 is on its way, the reply is pending
  sync.change({ hpf: 80 });                                    // edited meanwhile
  g1.r(); await clk.advance(0);                                // the reply to 20 arrives before the next debounce
  assert.equal(sync.v.hpf, 80);
  await clk.advance(120); assert.deepEqual(sent, [20, 80]);
  await clk.advance(1500); assert.equal(sync.v.hpf, 80); assert.ok(sync.saved);
});
await check("global: saved only after the pedal confirms the commit; status 2 stays unsaved and retries", async () => {
  const { clk, ed, sync } = rig(); let st = 2, n = 0;
  ed.global = async (x) => ({ ...(x || { hpf: 0 }) }); ed.commit = async () => { n++; return st; };
  await sync.load(); sync.change({ hpf: 40 });
  await clk.advance(120); assert.ok(!sync.saved);
  await clk.advance(1500); assert.equal(n, 1); assert.ok(!sync.saved && sync.failed); assert.deepEqual(sync.errs, ["save"]);
  st = 0; await sync.retry(); assert.ok(sync.saved && !sync.failed);
});
await check("global: a commit that times out, and a send that fails, are shown and can be retried", async () => {
  const { clk, ed, sync } = rig(); let boom = true;
  ed.global = async (x) => { if (x && boom) throw new Error("timeout"); return { ...(x || { hpf: 0 }) }; };
  ed.commit = async () => { if (boom) throw new Error("timeout"); return 0; };
  await sync.load(); sync.change({ hpf: 40 }); await clk.advance(120);
  assert.deepEqual(sync.errs, ["send"]); assert.ok(!sync.saved);
  boom = false; sync.change({ hpf: 55 }); await clk.advance(120 + 1500); assert.ok(sync.saved);
  boom = true; sync.change({ hpf: 70 }); boom = false; await clk.advance(120); boom = true; await clk.advance(1500);
  assert.deepEqual(sync.errs, ["send", "save"]); assert.ok(!sync.saved); boom = false; await sync.retry(); assert.ok(sync.saved);
});
await check("global: a commit of an older revision does not show a newer edit as saved", async () => {
  const { clk, ed, sync } = rig(); const g = gate(); let n = 0;
  ed.global = async (x) => ({ ...(x || { hpf: 0 }) }); ed.commit = async () => { if (++n === 1) await g.p; return 0; };
  await sync.load(); sync.change({ hpf: 40 }); await clk.advance(120 + 1500);   // commit #1 in flight
  sync.change({ hpf: 80 }); g.r(); await clk.advance(0);
  assert.ok(!sync.saved);
  await clk.advance(120 + 1500); assert.ok(sync.saved); assert.equal(n, 2);
});
await check("global: a disconnect cancels waiting sends and saves, and late replies do nothing", async () => {
  const { clk, ed, sync } = rig(); const g = gate(); let globals = 0, commits = 0;
  ed.global = async (x) => { if (x) { globals++; await g.p; } return { ...(x || { hpf: 0 }) }; }; ed.commit = async () => { commits++; return 0; };
  await sync.load(); sync.change({ hpf: 40 });
  sync.reset(); await clk.advance(5000); assert.equal(globals, 0); assert.equal(commits, 0);
  sync.set({ hpf: 0 }); sync.change({ hpf: 20 }); await clk.advance(120);        // a send in flight when the device goes
  sync.reset(); g.r(); await clk.advance(5000); assert.equal(commits, 0); assert.equal(sync.v, null);
});

// ---- the Stage tuner's polling (RANKED-UPDATES 31) ----
function tunerRig(over = {}) {
  const ints = new Map(); let id = 0; const reads = [], calls = [], gates = [];
  const ed = { async tuner(open) { calls.push(open); if (open !== undefined) return { open: !!open }; const g = gate(); gates.push(g); reads.push(1); await g.p; return { hz: 110, ref: 440, open: true }; }, ...over };
  const got = [];
  const t = createTunerPoll({ getEd: () => ed, onReading: (x) => got.push(x), setI: (f) => { ints.set(++id, f); return id; }, clearI: (i) => ints.delete(i) });
  return { t, ints, reads, calls, gates, got, fire: async () => { for (const f of [...ints.values()]) await f(); } };
}
await check("stage tuner: one read in flight; slow replies do not queue old reads", async () => {
  const r = tunerRig(); await r.t.start(); assert.equal(r.ints.size, 1);
  r.fire(); r.fire(); r.fire(); await Promise.resolve();
  assert.equal(r.reads.length, 1, "three ticks while the first read is pending start no more");
  r.gates[0].r(); for (let i = 0; i < 5; i++) await Promise.resolve();
  assert.equal(r.got.length, 1); r.fire(); await Promise.resolve(); assert.equal(r.reads.length, 2);
});
await check("stage tuner: a reply after close is dropped and does not reopen anything", async () => {
  const r = tunerRig(); await r.t.start(); r.fire(); await Promise.resolve();
  const closing = r.t.stop(); r.gates[0].r(); await closing; for (let i = 0; i < 5; i++) await Promise.resolve();
  assert.equal(r.got.length, 0); assert.equal(r.ints.size, 0); assert.deepEqual(r.calls.filter((c) => c !== undefined), [true, false]); assert.ok(!r.t.inFlight);
  await r.fire(); assert.equal(r.reads.length, 1, "no polling after close");
});
await check("stage tuner: closed while still opening, repeated open/close, disconnect", async () => {
  const gO = gate(); let n = 0;
  const r = tunerRig({ async tuner(open) { if (open === true && ++n === 1) await gO.p; return { open: !!open, hz: 0, ref: 440 }; } });
  const opening = r.t.start(); await r.t.stop(); gO.r(); await opening;
  assert.ok(!r.t.tuning && r.ints.size === 0, "an open that was closed meanwhile starts no timer");
  await r.t.start(); await r.t.stop(); await r.t.start(); assert.equal(r.ints.size, 1);
  r.t.drop(); assert.ok(!r.t.tuning && r.ints.size === 0);
});

// ---- writing slots: a reply that never came back after the pedal applied it ----
function pedal(opt = {}) {
  const p = { ram: ["a", "b", "c"].map((n) => ({ saved: true, preset: n })), flash: null, puts: 0, commits: 0 };
  p.flash = JSON.parse(JSON.stringify(p.ram));
  p.ed = {
    async slotPut(slot, q) { const k = ++p.puts; if (opt.refuse === k) return 2;
      p.ram[slot] = q === null ? { saved: false, preset: "factory" } : { saved: true, preset: q };
      if (opt.lose === k) throw new Error("timeout"); return 0; },
    async commit() { const k = ++p.commits;
      if (opt.failCommit === k) return 2;
      p.flash = JSON.parse(JSON.stringify(p.ram));
      if (opt.loseCommit === k) throw new Error("timeout"); return 0; },
  };
  return p;
}
const before3 = [0, 1, 2].map((s) => ({ slot: s, saved: true, preset: ["a", "b", "c"][s] }));
const ch3 = [0, 1, 2].map((s) => ({ slot: s, preset: "new" + s }));
const same3 = (p) => JSON.stringify(p.ram) === JSON.stringify(p.flash) && p.ram.every((r, i) => r.preset === ["a", "b", "c"][i]);
await check("slot write: a good write commits once", async () => {
  const p = pedal(); await applySlotChanges(p.ed, ch3, before3); assert.equal(p.commits, 1); assert.deepEqual(p.flash.map((r) => r.preset), ["new0", "new1", "new2"]);
});
await check("slot write: a dropped reply to a slot that the pedal applied is rolled back with it", async () => {
  const p = pedal({ lose: 2 });
  await assert.rejects(applySlotChanges(p.ed, ch3, before3), (e) => e.uncertain && e.restored);
  assert.ok(same3(p), "RAM and flash hold the old bank: " + JSON.stringify(p.ram));
});
await check("slot write: a refused slot restores the earlier ones and not the refused one twice", async () => {
  const p = pedal({ refuse: 2 });
  await assert.rejects(applySlotChanges(p.ed, ch3, before3), (e) => e.refusedSlot === 1 && e.restored);
  assert.ok(same3(p));
});
await check("slot write: the commit's reply lost after the flash was written: the old bank is written back", async () => {
  const p = pedal({ loseCommit: 1 });
  await assert.rejects(applySlotChanges(p.ed, ch3, before3), (e) => e.uncertain && e.restored);
  assert.ok(same3(p), "flash was " + JSON.stringify(p.flash)); assert.equal(p.commits, 2);
});
await check("slot write: a commit that fails is restored, and an unconfirmed restore is said", async () => {
  const p = pedal({ failCommit: 1 });
  await assert.rejects(applySlotChanges(p.ed, ch3, before3), (e) => e.commitFailed && e.restored);
  assert.ok(same3(p));
  const q = pedal({ failCommit: 1 }); const fail = q.ed.commit; let n = 0; q.ed.commit = async () => { if (++n > 0) throw new Error("gone"); return fail(); };
  await assert.rejects(applySlotChanges(q.ed, ch3, before3), (e) => e.restored === false && /could not be confirmed/.test(e.message));
});

// WP A3: a backup with factory entries over customised slots counts them as losses
await check("bank import: every customised slot that is replaced or reset is counted", () => {
  const slots = [{ saved: true }, { saved: true }, { saved: false }, { saved: true }];
  const list = [{ slot: 1, name: "MINE" }, { slot: 2, factory: true }, { slot: 3, name: "NEW" }];
  const p = planImport(list, slots);
  assert.deepEqual(p.ok.map((o) => o.slot), [1, 2, 3]);
  assert.deepEqual(p.lost.map((o) => o.slot), [1, 2], "slot 1 replaced and slot 2 reset to factory; slot 3 held no saved preset");
  assert.equal(p.mine.length, 2); assert.equal(p.factory.length, 1);
  for (const extra of [null, {}, { slot: 0 }, { slot: 5 }, { slot: 3, factory: true }])
    assert.throws(() => planImport([...list, extra], slots), { code: "format" });
});

await check("preset file: validate every entry including legacy exports before import", () => {
  const cat = { blocks: [{ label: "GT", types: [{ name: "GATE" }] }] };
  const b = { block: "GT", type: "GATE", on: true, params: [0, 1, 2, 3, 100] };
  const good = { slot: 1, blocks: [b] };
  const parse = (o) => parsePresetFile(JSON.stringify({ format: "openpocket-presets", presets: [good, o] }), cat);
  assert.deepEqual(parse({ slot: 2, factory: true })[0], good);
  assert.deepEqual(parsePresetFile(JSON.stringify(good), cat), [good]);
  for (const bad of [null, { factory: "false" }, { blocks: [null] }, { blocks: [b, b] },
      { blocks: [{ ...b, params: [1] }] }, { blocks: [{ ...b, type: "OTHER" }] },
      { patchVolume: 101 }, { valve: null }, { sceneData: [1] }, { sceneData: [1, ...Array(30).fill(0), 0, 0, 101, ...Array(19).fill(0)] }, { order: ["BAD"] }, { routing: {} }])
    assert.throws(() => parse(bad && { ...good, slot: 2, ...bad }), /Entry 2/);
});

// WP B1: the editor's warning (the table's costFit summed with the idle load, less what the second core takes off, warned from WARN_AT) against 232 chains measured on a pedal with a guitar playing
await check("the may-not-fit warning covers every measured chain that the pedal shed", () => {
  const { chains } = JSON.parse(readFileSync(`${ROOT}tests/data/cost_chains.json`, "utf8"));
  const est = (c) => {
    const L = c.order.split(" "), of = (l) => c.blocks.find((b) => b.startsWith(`${l}:`))?.slice(l.length + 1);   // (the blocks in the chain's order)
    const p = { on: L.map((l) => (of(l) ? 1 : 0)), type: L.map(() => 0), order: L.map((_, i) => i), rtSplit: 0 };
    return c.idle + L.reduce((s, l) => s + (of(l) ? costFit(l, of(l)) : 0), 0) - relief(L.map((label) => ({ label, types: [{ name: of(label) }] })), p);
  };
  const shed = chains.filter((c) => c.shed), warned = chains.filter((c) => est(c) >= WARN_AT);
  const missed = shed.filter((c) => est(c) < WARN_AT), alarms = warned.filter((c) => !c.shed);
  console.log(`   ${chains.length} chains, ${shed.length} shed: ${shed.length - missed.length} warned, ${missed.length} missed; ${alarms.length} false alarms (warning from ${WARN_AT}%)`);
  assert.equal(chains.length, 232); assert.ok(shed.length >= 8);
  assert.deepEqual(missed.map((c) => [Math.round(est(c)), c.blocks.join(" ")]), [], "a chain the pedal shed is not warned");
  assert.ok(alarms.length <= 0.06 * (chains.length - shed.length), `too many false alarms: ${alarms.length}`);
});

// the pedal answers in order, and a flash write holds an answer back: the request goes out again and both answers come. The second one must not be taken as
// the answer about the next slot (each preset then stood under another's number in the list)
await check("a late answer about one slot is never taken for the next one's", async () => {
  let free = 0, slow = true;
  const input = {}, str = (t) => [...[...t].map((c) => c.charCodeAt(0)), 0];
  const send = (b) => {
    const cmd = b[4], from = b[5], now = performance.now(), names = [];
    for (let k = from; k < from + b[6]; k++) names.push(0, ...str(`S${k}`));
    const reply = cmd === 12 ? [from, b[6], ...names] : [from, 1, from];
    free = Math.max(now, free) + (slow ? 170 : 2); slow = false;
    setTimeout(() => input.onmidimessage({ data: Uint8Array.from([0xF0, 0x7D, 0x4F, 0x50, cmd, ...reply, 0xF7]) }), free - now);
  };
  const ed = new Editor({ inputs: new Map(), outputs: new Map() }, { timeout: 100 });
  ed.link = { input, output: { send } }; ed.info = { nslot: 52 }; ed._readPatchWithScenes = (r) => r.b();
  input.onmidimessage = (e) => ed._onMessage(e.data);
  assert.deepEqual((await ed.list()).map((s) => s.name), Array.from({ length: 52 }, (_, k) => `S${k}`));
  slow = true;
  for (let k = 0; k < 52; k++) assert.equal((await ed.slotGet(k)).preset, k);
});

console.log("editor logic test passed");

// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket — end-to-end test of the web editor's protocol (docs/pxedit.js) against a simulated pedal (tests/edsim.c)
// that runs the pedal's real editor code (firmware/px_editor.h), preset store (px_store.h) and engine catalogue.
//   cc -O1 -o build/edsim tests/edsim.c engine/px_dsp.c -lm && node tests/test_editor.mjs
import { spawn } from "node:child_process";
import { mkdtempSync, readFileSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { packModel, pack7, NW } from "../docs/pxnam.js";
import { parseWav, prepareIr, packIr, resample, IR_LEN } from "../docs/pxir.js";
import { branchOf, routingOn, routingOff, routingProblem, routeCost, levelText } from "../docs/pxroute.js";
import { storePlan, readStore, backupFile, backupText, withWaiting, restoreStore } from "../docs/pxstore.js";
import { VALVE, PATCH, C, Editor, encodePreset, presetToJSON, presetFromJSON, filePresets, parsePresetFile, clonePreset, storeStatus, layoutOf, releaseOf, sceneSounds, LEVEL_CHANGE, LEVEL_FIX, FX } from "../docs/pxedit.js";

const ROOT = fileURLToPath(new URL("..", import.meta.url));
const SIM = process.env.EDSIM || join(ROOT, "build", "edsim");
const TMP = mkdtempSync(join(tmpdir(), "opedit-"));
globalThis.localStorage = { getItem: () => null, setItem: () => {} };
let failed = 0;
const ok = (c, what) => { console.log(`${what.padEnd(72)} ${c ? "ok" : "FAIL"}`); if (!c) failed++; };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

function sim(args) {
  const child = spawn(SIM, args, { stdio: ["pipe", "pipe", "inherit"] });
  const access = { inputs: new Map(), outputs: new Map() };
  const lines = [];
  let port = null, buf = "", readyFn;
  const ready = new Promise((r) => { readyFn = r; });
  child.stdout.on("data", (d) => {
    buf += d.toString();
    let i;
    while ((i = buf.indexOf("\n")) >= 0) {
      const ln = buf.slice(0, i); buf = buf.slice(i + 1);
      if (ln.startsWith("#port ")) {
        const name = ln.slice(6);
        const input = { name, state: "connected", onmidimessage: null, open: async () => {} };
        const output = { name, state: "connected", open: async () => {}, send: (b) => child.stdin.write(Buffer.from(b).toString("hex") + "\n") };
        port = { input, output };
        access.inputs.set(name, input); access.outputs.set(name, output);
        readyFn();
      } else if (ln.startsWith("#")) lines.push(ln);
      else if (port && port.input.onmidimessage && ln) port.input.onmidimessage({ data: Uint8Array.from(Buffer.from(ln, "hex")) });
    }
  });
  const done = new Promise((r) => child.on("exit", r));
  return {
    access, ready, lines,
    pedal: (l) => child.stdin.write(`#pedal ${l}\n`),
    ask: async (l) => { lines.length = 0; child.stdin.write(`${l}\n`); for (let i = 0; i < 100 && !lines.length; i++) await sleep(10); return lines[0] || ""; },   // a control line with an answer line
    raw: (l) => child.stdin.write(`${l}\n`),                    // a simulator control line, e.g. "#dsp shed 520"
    dump: async () => { lines.length = 0; child.stdin.write("#dump\n"); for (let i = 0; i < 50 && !lines.length; i++) await sleep(10); return lines[0] || ""; },
    end: () => { child.stdin.end(); return done; },
  };
}

// ---- 1. connect, catalogue, current sound ----
const flash1 = join(TMP, "flash1.bin");
let s = sim(["--dump", flash1]);
await s.ready;
let ed = new Editor(s.access);
const info = await ed.connect();
ok(info && info.proto === 31 && info.version === "v39" && info.identity === "PocketX_939", `INFO: ${info && `${info.version} ${info.identity}`}`);
ok(info && info.nblk === 14 && info.npar === 5 && info.nslot === 52 && info.nameMax === 13, "INFO: 14 blocks, 5 parameters, 52 slots, names of 13");
const t0 = Date.now();
const cat = await ed.catalog();
const cached = { blocks: cat.blocks.map((block, i) => i === 1 ? { ...block, types: block.types.slice(0, -1) } : block) };
globalThis.localStorage.getItem = () => JSON.stringify(cached);
const refreshed = await ed.catalog();
{ // a build that keeps its version but gives ENSEMBLE's VOICE more choices: the names are read again; an unchanged catalogue is still taken from the cache
  const stale = JSON.parse(JSON.stringify(cat)), syn = stale.blocks.find((b) => b.label === "SYN"), old = syn.types.find((t) => t.name === "ENSEMBLE").params[0];
  old.texts = old.texts.map((x, v) => v >= 67 ? "PIPE" : v >= 34 ? "BRASS" : "STRINGS");
  globalThis.localStorage.getItem = () => JSON.stringify(stale);
  const voice = (await ed.catalog()).blocks.find((b) => b.label === "SYN").types.find((t) => t.name === "ENSEMBLE").params[0].texts;
  ok(voice[70] === "MIXTURE" && voice[90] === "BAGPIPE", "catalogue refreshes a cached build whose knob has gained choices");
  globalThis.localStorage.getItem = () => JSON.stringify({ ...cat, kept: 1 });
  ok((await ed.catalog()).kept === 1, "catalogue: unchanged, taken from the cache");
}
globalThis.localStorage.getItem = () => null;
ok(refreshed.blocks[1].types.length === 5 && refreshed.blocks[1].types.at(-1).name === "", "catalogue refreshes a cached build with fewer compressor types");
const ntypes = cat.blocks.reduce((n, b) => n + b.types.length, 0);
ok(cat.blocks.length === 14 && cat.blocks.map((b) => b.label).join() === "GT,DYN,PIT,SYN,SFX,EQ,MOD,DRV,FLT,BST,AMP,CAB,DLY,REV", `catalogue: 14 blocks, ${ntypes} types (${Date.now() - t0} ms)`);
ok(cat.blocks[3].name === "SYNTH" && cat.blocks[3].color === "#ff7920", `catalogue: the SYNTH block and its tile colour (${cat.blocks[3].color})`);
ok(cat.blocks[2].types.some((t) => t.name === "PITCH SHIFT") && cat.blocks[2].types.some((t) => t.name === "BASS SIM" && t.params.length === 5) &&
   !cat.blocks[2].types.some((t) => ["POLY SHIFTER", "DOWN TUNE", "DROP TUNE"].includes(t.name)), "Catalogue: Pitch Shift available, Poly Shifter and Down Tune retired");
{
  const syn = cat.blocks[3].types.map((t) => t.name).filter(Boolean);
  ok(syn.join() === "ARCADE,ENSEMBLE,CHOIR,HAMMOND,MONO SYNTH", `Catalogue: the SYNTH types (${syn.join(", ")})`);
}
{
  const fb = cat.blocks[4].types.find((t) => t.name === "FEEDBACK");
  ok(fb && fb.params.map((p) => p.name).join() === "LEVEL,BLOOM,HARMONIC,TOLERANCE,RELEASE" && [...new Set(fb.params[2].texts)].join() === "AUTO,ROOT,2ND,3RD,4TH", "Catalogue: SFX FEEDBACK controls and harmonic choices");
}
const withTexts = cat.blocks.flatMap((b) => b.types.flatMap((t) => t.params.filter((p) => p.texts))).length;
ok(withTexts > 0 && cat.blocks.some((b) => b.types.some((t) => t.params.some((p) => p.texts && p.texts.some((x) => /ms|\d/.test(x))))), `catalogue: value texts for ${withTexts} parameters (a time, a frequency...)`);
let st = await ed.state();
ok(st.slot === 0 && !st.dirty && st.preset.name.length > 0, `STATE: slot 1 "${st.preset.name}", not changed`);

{
  const signature = cat.blocks[9].types[7];
  ok(signature?.name === "SIGNATURE" && signature.params.map((p) => p.name).join() === "BODY,FOCUS,RICHNESS,PUNCH,LEVEL" &&
    signature.params[4].texts[50] === "0", "SIGNATURE: catalogue and LEVEL at unity");
  await ed.set(9, 2, 0, 7);
  const selected = (await ed.state()).preset;
  ok(selected.type[9] === 7 && selected.p[9].join() === "60,55,25,30,50", "SIGNATURE: selecting the model loads its voicing");
  await ed.select(st.slot);
}

{
  const bmboost = cat.blocks[9].types[9];
  ok(bmboost?.name === "BMBOOST" && bmboost.params.map((p) => p.name).join() === "VOLUME,GAIN",
    "BMBOOST: catalogue exposes BOOST type 9 with Volume and Gain");
  await ed.set(9, 2, 0, 9);
  const selected = (await ed.state()).preset;
  ok(selected.type[9] === 9 && selected.p[9][0] === 50 && selected.p[9][1] === 50,
    "BMBOOST: selecting the model sets both controls to 50");
  await ed.setParam(9, 0, 24);
  await ed.setParam(9, 1, 71);
  const edited = (await ed.state()).preset;
  const restored = presetFromJSON(presetToJSON(edited, cat), cat, st.preset);
  ok(!restored.warn.length && restored.preset.type[9] === 9 &&
    restored.preset.p[9][0] === 24 && restored.preset.p[9][1] === 71,
    "BMBOOST: edited controls round-trip through the preset file");
  // F1: names and ids that no longer exist are not converted (the web app supports files from 0.18.0 up): the block is left as it is, with a message
  for (const [block, type] of [["BST", "SIXPENCE"], ["PIT", "POLY OCTAVE 2"], ["SYN", "STRINGS"], ["SYN", "SQ BRASS"], ["BST", "RANGEMASTER"]]) {
    const r = presetFromJSON({ v: 99, blocks: [{ block, on: true, type, params: [50, 40, 50, 20, 50] }] }, cat, st.preset);
    ok(r.warn.length === 1 && JSON.stringify([r.preset.type, r.preset.on, r.preset.p]) === JSON.stringify([st.preset.type, st.preset.on, st.preset.p]), `${block} ${type}: no longer converted, the block is left unchanged`);
  }
  await ed.select(st.slot);
}

// Three scenes use the same chain, recall unsaved edits and travel with a saved slot.
{
  const slot = 51, drive = 7, filter = 8;   // (blocks 7 and 8 are DRIVE and FILTER since v99)
  const original = (await ed.state()).preset;
  await ed.scene(1, 1);
  await ed.set(drive, 1, 0, 1);
  await ed.set(filter, 1, 0, 1);
  await ed.setParam(drive, 0, 33);
  await ed.scene(5, 0, ...Buffer.from("Clean"));
  await ed.scene(4, 1);
  await ed.scene(2, 1);
  let current = await ed.state();
  ok(current.scenes.active === 1 && current.preset.p[drive][0] === 33, "Scenes: copy and recall the active sound");
  await ed.set(drive, 1, 0, 0);
  await ed.set(filter, 1, 0, 0);
  await ed.setParam(drive, 0, 77);
  await ed.scene(6, 1);
  s.raw("#down fs_dn");
  current = await ed.state();
  ok(current.scenes.active === 0 && current.scenes.names[0] === "Clean" &&
     current.preset.on[drive] && current.preset.on[filter] && current.preset.p[drive][0] === 33,
     "Scenes: left switch recalls A with both wet blocks enabled");
  await sleep(740);
  ok((await ed.state()).scenes.active === 0, "Scenes: holding the switch does not trigger a gesture");
  s.raw("#up fs_dn");
  s.raw("#down fs_dn");
  s.raw("#up fs_dn");
  ok((await ed.state()).scenes.active === 2, "Scenes: left switch wraps from A to C");
  s.raw("#press fs_up");
  ok((await ed.state()).scenes.active === 0, "Scenes: right switch wraps from C to A");
  await ed.scene(3, 1);
  ok(await ed.save(slot) === 0, "Scenes: save the patch and the default scene");
  await ed.select(0);
  ok(!(await ed.state()).scenes.start && !(await ed.state()).scenes.mode, "Scenes: a legacy patch has scenes disabled, so PATCH mode");
  await ed.select(slot);
  current = await ed.state();
  ok(current.scenes.mode === true, "Scenes: a patch saved in SCENE mode comes back in SCENE mode (v100)");
  await ed.scene(6, 0);
  await ed.select(0);
  await ed.select(slot);
  ok((await ed.state()).scenes.mode === true, "Scenes: an unsaved mode change is dropped on reload (v100)");
  current = await ed.state();
  ok(current.scenes.start === 2 && current.scenes.active === 1 && !current.dirty &&
     !current.preset.on[drive] && !current.preset.on[filter] && current.preset.p[drive][0] === 77,
     "Scenes: loading recalls B with its independently saved state");
  await ed.scene(2, 0);
  current = await ed.state();
  ok(!current.dirty && JSON.stringify(current.preset.type) === JSON.stringify(original.type) &&
     JSON.stringify(current.preset.order) === JSON.stringify(original.order),
     "Scenes: recall keeps shared models and routing, and leaves the patch clean");
  const saved = (await ed.slotGet(slot)).preset;
  const transfer = presetFromJSON(presetToJSON(saved, cat, slot), cat, original).preset;
  ok(saved.sceneData?.length === 31 + 2 * (6 + info.nblk * info.npar) + 2 * info.nblk && JSON.stringify(saved.sceneData) === JSON.stringify(transfer.sceneData),
     "Scenes: editor preset files retain all three scenes");
  ok(await ed.slotPut(slot - 1, transfer, true) === 0, "Scenes: restore all scenes from an editor preset file");
  await ed.select(slot - 1);
  ok((await ed.state()).scenes.active === 1, "Scenes: restored slot opens on the stored default");
  await ed.scene(2, 2);
  await ed.setParam(drive, 0, 91);
  await ed.scene(3, 2);
  await ed.scene(7, 2);
  current = await ed.state();
  ok(current.scenes.count === 2 && current.scenes.active === 0 && current.scenes.start === 1,
     "Two scenes: hiding C moves the active and default scenes to A");
  ok(await ed.scene(2, 2) === 1 && await ed.scene(3, 2) === 1, "Two scenes: hidden C cannot be recalled or made default");
  await ed.scene(6, 1);
  s.raw("#press fs_dn");
  ok((await ed.state()).scenes.active === 1, "Two scenes: left switch toggles A to B");
  s.raw("#press fs_up");
  ok((await ed.state()).scenes.active === 0, "Two scenes: right switch toggles B to A");
  ok(await ed.save(slot - 1) === 0, "Two scenes: save the scene count");
  await ed.select(0);
  await ed.select(slot - 1);
  ok((await ed.state()).scenes.count === 2 && (await ed.slotGet(slot - 1)).preset.sceneData[0] === 5,
     "Two scenes: count survives a patch reload and travels in exports");
  await ed.scene(7, 3);
  await ed.scene(2, 2);
  ok((await ed.state()).preset.p[drive][0] === 91, "Two scenes: turning C back on restores its settings");
  // the fourth scene (protocol 29)
  await ed.scene(7, 4);
  current = await ed.state();
  ok(current.scenes.count === 4 && current.scenes.names.length === 4 && current.preset.p[drive][0] === 91, "Four scenes: D is there, the sound that plays stays");
  await ed.scene(2, 3);
  ok((await ed.state()).preset.p[drive][0] === 91, "Four scenes: a new D is a copy of the sound that played");
  await ed.setParam(drive, 0, 12);
  await ed.scene(5, 3, ...Buffer.from("Solo"));
  await ed.scene(3, 3);
  await ed.scene(6, 1);
  s.raw("#press fs_up");
  ok((await ed.state()).scenes.active === 0, "Four scenes: right switch wraps from D to A");
  s.raw("#press fs_dn");
  current = await ed.state();
  ok(current.scenes.active === 3 && current.scenes.names[3] === "Solo" && current.preset.p[drive][0] === 12, "Four scenes: left switch wraps from A to D, its name and sound kept");
  ok(await ed.save(slot - 1) === 0, "Four scenes: saved");
  await ed.select(0); await ed.select(slot - 1);
  current = await ed.state();
  ok(current.scenes.active === 3 && current.scenes.start === 4 && !current.dirty && current.preset.p[drive][0] === 12, "Four scenes: D as the default comes back with the patch");
  const four = (await ed.slotGet(slot - 1)).preset, len3 = 31 + 2 * (6 + info.nblk * info.npar) + 2 * info.nblk;
  ok(four.sceneData.length === len3 + 10 + 6 + info.nblk * info.npar + info.nblk && four.sceneData[0] === 12, "Four scenes: the record is longer by D's name, sound and types");
  const sounds4 = sceneSounds(four);
  ok(sounds4.length === 4 && sounds4[3].p[drive][0] === 12 && sounds4[2].p[drive][0] === 91, "Four scenes: each scene's sound is read from the record");
  const again4 = presetFromJSON(presetToJSON(four, cat, slot - 1), cat, original);
  ok(JSON.stringify(again4.preset.sceneData) === JSON.stringify(four.sceneData) && !again4.warn.length, "Four scenes: a preset file keeps all four");
  parsePresetFile(JSON.stringify({ format: "openpocket-presets", version: 1, presets: [presetToJSON(four, cat, slot - 1)] }), cat);
  ok(await ed.slotPut(slot, again4.preset, true) === 0 && JSON.stringify((await ed.slotGet(slot)).preset.sceneData) === JSON.stringify(four.sceneData), "Four scenes: written to another slot and read back the same");
  {   // a pedal with older firmware (protocol 28) is sent three scenes; the sound of a default D goes on as C
    const was = ed.info; ed.info = { ...was, proto: 28 };
    const rc = await ed.slotPut(slot, four, true);
    ed.info = was;
    const got = (await ed.slotGet(slot)).preset;
    ok(rc === 0 && got.sceneData.length === len3 && got.sceneData[0] === 3 && got.p[drive][0] === 12 && sceneSounds(got).length === 3, "Four scenes: protocol 28 gets three, D's sound as the default C");
  }
  await ed.slotPut(slot - 1, null, false);
  await ed.slotPut(slot, null, true);
  await ed.select(0);
}

// F1b: backup, conversion and restore around an update (docs/pxstore.js)
{
  const slot = 50;
  const fz = cat.blocks.findIndex((b) => b.label === "DRV"), fzT = cat.blocks[fz].types.findIndex((t) => t.name === "FUZZ FACE");
  ok(storePlan("0.18.1", "0.19.0") === "convert" && storePlan("0.19.0", "0.19.1") === "keep" && storePlan("0.19.15", "0.19.15") === "keep" && storePlan("0.18.1", "0.18.2") === "none" &&
    storePlan("0.19.15", "0.18.1") === "none" && storePlan("0.17.9", "0.19.0") === "unsupported", "Store plan: converts 0.18.x, keeps 0.19 and up, leaves older targets alone; nothing below 0.18.0 is converted");
  {   // the pedal reports "v0.18.1" (the simulator's own reports bare): the store's version must still be the plain release the conversion rules compare
    const stub = (v, id) => ({ info: { version: v, identity: id }, catalog: async () => ({}), list: async () => [] });
    const a = await readStore(stub("v0.18.1", "BlackBox_0.18.1")), b = await readStore(stub("0.18.1", "BlackBox_0.18.1")), c = await readStore(stub("unknown", "BlackBox_0.18.1"));
    ok(a.version === "0.18.1" && b.version === "0.18.1" && c.version === "0.18.1" && storePlan(a.version, "0.19.12") === "convert", "Store: a real pedal's \"v0.18.1\" is read as release 0.18.1, and plans a conversion");
  }
  await ed.select(slot);
  const p = clonePreset((await ed.slotGet(slot)).preset);
  p.name = "OLD FUZZ"; p.type[fz] = fzT; p.on[fz] = 1; p.p[fz] = [65, 50, 40, 50, 0];
  ok(await ed.slotPut(slot, p, true) === 0, "Store: a preset with Fuzz Face and an old PICKUP value of 40 is saved");
  const store = await readStore(ed);
  ok(store.slots.length === 52 && store.slots[slot].saved && store.slots[slot].preset.p[fz][2] === 40, "Store: every slot is read, the saved ones with their presets");
  const file = JSON.parse(backupText({ ...store, version: "0.18.1" }));
  ok(file.format === "openpocket-presets" && file.presets.some((x) => x.name === "OLD FUZZ" && x.v === 100), "Store: the backup file lists the saved presets and marks them as an old store");
  const back = await restoreStore(ed, file);
  const now = (await ed.slotGet(slot)).preset;
  ok(back.written >= 1 && back.failed.length === 0 && back.changes.length === 1 && now.p[fz][2] === 50 && now.p[fz][1] === 50 && now.name === "OLD FUZZ", "Store: the Fuzz Face slot is written back with TONE 50 and read again");
  const again = await restoreStore(ed, file), kept = await restoreStore(ed, backupFile(await readStore(ed)));
  ok(again.written === 0 && kept.written === 0 && !kept.changes.length && !kept.settings.length && !kept.lost.length && !kept.failed.length, "Store: what the pedal holds already is not written again");
  const late = withWaiting({ presets: [{ slot: 2, name: "NEW" }] }, { presets: [{ slot: 2, name: "OLD" }, { slot: 1, name: "LOST" }] });
  ok(late.presets.map((o) => o.name).join() === "LOST,NEW" && withWaiting(file, null) === file, "Store: presets an earlier update could not put back fill the empty slots of the new backup only");
  await ed.slotPut(slot, null, true);
  await ed.select(0);
}

// G1 (protocol 23): a scene holds its own effect types
{
  const slot = 50, drive = 7, nb = 14, np = 5;
  await ed.select(slot);
  const base = (await ed.slotGet(slot)).preset;
  const q = { ...base, sceneData: [5, ...new Array(30 + 2 * (6 + nb * np) + 2 * nb).fill(0)] };
  q.sceneData = q.sceneData.slice();
  const typesAt = 31 + 2 * (6 + nb * np);
  for (let i = 0; i < 2 * nb; i++) q.sceneData[typesAt + i] = 0x7F;
  const bType = (base.type[drive] + 1) % 6;
  for (let i = 0; i < nb; i++) q.sceneData[typesAt + i] = base.type[i];
  q.sceneData[typesAt + drive] = bType;                      // scene B: all the types, DRIVE another one
  ok(await ed.slotPut(slot, q, true) === 0, "Scene types: a patch whose scene B has its own DRIVE type is accepted");
  const got = (await ed.slotGet(slot)).preset;
  ok(got.sceneData.length === 31 + 2 * (6 + nb * np) + 2 * nb && got.sceneData[typesAt + drive] === bType && got.sceneData[typesAt + nb + drive] === 0x7F,
     "Scene types: the type reads back for B and stays the patch's for C");
  await ed.select(0);
  await ed.select(slot);
  await ed.scene(2, 1);
  ok((await ed.state()).preset.type[drive] === bType, "Scene types: selecting B changes the block's type");
  await ed.scene(2, 0);
  ok((await ed.state()).preset.type[drive] === base.type[drive], "Scene types: selecting A restores the patch's type");
  const mixed =  /* all the types or all 0x7F */ { ...q, sceneData: q.sceneData.slice() };
  for (let i = 0; i < nb; i++) mixed.sceneData[typesAt + i] = i === 0 ? 0x7F : 0;
  ok(await ed.slotPut(slot, mixed, true) !== 0, "Scene types: a record mixing the patch's type with set ones is refused");
  await ed.slotPut(slot, null, false);
  await ed.select(0);
}

// v48 (protocol 5): FOOTSWITCH, the current preset's footswitches in STOMP mode
{
  const f0 = await ed.footswitch();
  ok(ed.hasFootswitch && f0.left === 15 && f0.right === 15 && !f0.stomp && !f0.bypass, "FOOTSWITCH: nothing assigned, PATCH mode");
  ok(f0.gestures.join() === "17,15,17,15", "fresh slots report Next Patch on both double taps");
  const f1 = await ed.footswitch({ left: 4, right: 12, stomp: true });
  ok(f1.left === 4 && f1.right === 12 && f1.stomp && (await ed.state()).dirty, "FOOTSWITCH set: left SFX, right BYPASS, STOMP mode; the preset is edited");
  const f2 = await ed.footswitch({ left: 99, stomp: false });
  ok(f2.left === 15 && f2.right === 12 && !f2.stomp, "an out-of-range block is nothing; a field left out stays; PATCH again");
  const fb = await ed.footswitch({ left: 9, right: 10 });
  ok(fb.left === 9 && fb.right === 10, "BST and Valve can each be assigned");
  const gz = await ed.footswitch({ gestures: [17, 16, 5, 19] });
  ok(gz.gestures && gz.gestures.join() === "17,16,5,19" && (await ed.state()).dirty, "gestures: left double tap = next preset, left hold = the tuner, right double tap = block 5, right hold = STOMP/PATCH; the preset is edited");
  const gz2 = await ed.footswitch({ gestures: [undefined, 99, undefined, 15] });
  ok(gz2.gestures.join() === "17,15,5,15", "gestures: one left alone, an unknown action is nothing, 15 clears one");
  const disabled = await ed.footswitch({ gestures: [15, 15, 15, 15] });
  ok(disabled.gestures.join() === "15,15,15,15", "explicit Off overrides the default");
  const pa = await ed.footswitch({ left: 11, right: 14, gestures: [20, 11, 14, 15] });
  ok(ed.hasPathActions && pa.left === 11 && pa.right === 14 && pa.gestures.join() === "20,11,14,15", "FOOTSWITCH: Path A and Path B as stomp assignments; Swap paths, Path A and Path B as gestures");
  {   // protocol 25: any setting, latching or momentary
    const sw = (f) => f.switches.map((s) => `${s.ctl}${s.momentary ? "m" : ""}:${s.value}`).join();
    ok(ed.hasFootswitchSettings && sw(pa) === "64:0,65:0" && pa.engaged.join() === "false,false", "FOOTSWITCH 25: the older assignments read the same way");
    const a = await ed.footswitch({ switches: [{ ctl: 35, momentary: false, value: 80 }, { ctl: FX.ON + 6, momentary: true }] });
    ok(sw(a) === "35:80,56m:0" && a.left === 15 && a.right === 15 && a.gestures.join() === "20,11,14,15", "FOOTSWITCH 25: a Drive setting to 80, Mod while held; the first two bytes read nothing, the gestures stay");
    const b = await ed.footswitch({ switches: [undefined, { ctl: FX.ON + 6, momentary: false }] });
    ok(sw(b) === "35:80,56:0" && b.left === 15 && b.right === 6, "FOOTSWITCH 25: one left alone; a latching on / off is the older assignment");
    const c = await ed.footswitch({ switches: [{ ctl: FX.VLEVEL, momentary: true, value: 100 }, { ctl: FX.END, value: 1 }] });
    ok(sw(c) === "61m:48,56:0", "FOOTSWITCH 25: a value past the end stops there; an unknown control changes nothing");
    const st = await ed.state();
    ok(!(await ed.save(st.slot)), "saved");
    await ed.select(st.slot + 1); await ed.select(st.slot);
    ok(sw(await ed.footswitch()) === "61m:48,56:0" && !(await ed.state()).dirty, "FOOTSWITCH 25: kept with the preset");
    ok(sw(await ed.footswitch({ left: 13 })) === "127:0,56:0" && sw(await ed.footswitch({ switches: [{ ctl: FX.NONE }, { ctl: FX.NONE }] })) === "127:0,127:0", "FOOTSWITCH 25: the older momentary Whammy, and nothing");
    await ed.slotPut(st.slot, null, true); await ed.select(st.slot);
  }
  await ed.select((await ed.state()).slot);
  const f3 = await ed.footswitch();
  ok(f3.right === 15 && f3.gestures.join() === "17,15,17,15" && !(await ed.state()).dirty, "reloading an unmodified slot returns to the factory gestures");
}
// v100: each saved preset keeps its own footswitch mode; a preset saved before v100 keeps the mode the pedal is in
{
  await ed.select(48);
  await ed.footswitch({ stomp: true });
  ok(await ed.save(48) === 0, "mode per preset: slot 49 saved in STOMP");
  await ed.select(49);
  ok((await ed.footswitch()).stomp, "mode per preset: a preset saved before v100 keeps STOMP");
  await ed.footswitch({ stomp: false });
  ok(await ed.save(49) === 0, "mode per preset: slot 50 saved in PATCH");
  await ed.select(48);
  ok((await ed.footswitch()).stomp, "mode per preset: slot 49 comes back in STOMP");
  await ed.select(49);
  ok(!(await ed.footswitch()).stomp, "mode per preset: slot 50 comes back in PATCH");
  await ed.slotPut(48, null, false);
  await ed.slotPut(49, null, true);
  await ed.select(0);
}

// v75: docs/pxcost.js, the estimate behind the editor's "may not fit" warning, has every live type of every block but the gate
{
  const { COST, costPct } = await import("../docs/pxcost.js");
  const missing = [];
  for (const B of cat.blocks) if (B.label !== "GT") for (const t of B.types) if (t.name && !(`${B.label}:${t.name}` in COST)) missing.push(`${B.label}:${t.name}`);
  ok(missing.length === 0, `pxcost.js covers every live type (missing: ${missing.join(", ") || "none"})`);
  const { COST_MEASURED } = await import("../docs/pxcost.js");
  const live = new Set(); for (const B of cat.blocks) for (const t of B.types) if (t.name) live.add(`${B.label}:${t.name}`);
  const stale = Object.keys(COST).filter((k) => !live.has(k));
  ok(stale.length === 0, `pxcost.js lists no retired type (stale: ${stale.join(", ") || "none"})`);
  const { engineHash } = await import("../tools/cost_sources.mjs");
  ok(COST_MEASURED.sources === engineHash(), `pxcost.js was measured on the engine as it is (stamp ${COST_MEASURED.sources}, engine ${engineHash()}): measure again with tools/cost_table.mjs --out, tools/cost_ranges.mjs and tools/cost_validate.mjs, then --write; or, when the validation shows it still holds, --restamp`);
  ok(/^\d{4}-\d\d-\d\d$/.test(COST_MEASURED.date) && /^BlackBox_\d+\.\d+\.\d+$/.test(COST_MEASURED.identity), "pxcost.js carries the date and firmware of its measurement");
  const { COST_MAX, costFit } = await import("../docs/pxcost.js");
  {                                                      // docs/edcost.js knows when the pedal shares a heavy chain by the firmware's own table (engine/px_tail.h TAIL_COST)
    const { HEAVY, HEAVY_BASE, HEAVY_VALVE, HEAVY_FROM, HEAVY_WORTH } = await import("../docs/edcost.js"), h = readFileSync(new URL("../engine/px_tail.h", import.meta.url), "utf8");
    const def = (n) => +h.match(new RegExp(`#define ${n} (\\d+)`))[1], id = ["GATE", "COMP", "PITCH", "SYN", "SFX", "EQ", "MOD", "DRIVE", "FILTER", "BST", "AMP", "CAB", "DELAY", "REVERB"], fw = {};
    for (const m of h.matchAll(/^ {4}\[PX_B_(\w+)\] = \{(.*)\},$/gm)) { const B = cat.blocks[id.indexOf(m[1])]; fw[B.label] = Object.fromEntries([...m[2].matchAll(/\[(\d+)\] = (\d+)/g)].map((x) => [B.types[+x[1]].name, +x[2]])); }
    const flat = (t) => Object.entries(t).flatMap(([b, x]) => Object.entries(x).map(([n, c]) => `${b}:${n}=${c}`)).sort().join();
    ok(Object.keys(fw).length === 13 && flat(fw) === flat(HEAVY) && HEAVY_BASE === def("TAIL_BASE") && HEAVY_VALVE === def("TAIL_VALVE") && HEAVY_FROM === def("TAIL_HEAVY") && HEAVY_WORTH === def("TAIL_WORTH"),
      "edcost.js: the heavy chain's table is the firmware's");
  }
  ok(costFit("PIT", "WHAMMY") > costPct("PIT", "WHAMMY") && costFit("PIT", "WHAMMY") < COST_MAX["PIT:WHAMMY"] && costFit("MOD", "CE CHORUS") === costPct("MOD", "CE CHORUS"), "pxcost.js: the fit check counts halfway to the dearest setting, and a type with no range at its default");
  ok(Object.keys(COST_MAX).every((k) => k in COST && COST_MAX[k] >= COST[k] - 3), "pxcost.js: every dearest-setting figure belongs to a listed type and is not below its default");
  ok(costPct("DRV", "POLY OCT FUZZ") > costPct("MOD", "CE CHORUS") * 3 && costPct("PIT", "POLY OCTAVE") > 30 && costPct("GT", "NOISE GATE") < 2, "pxcost.js: POLY OCTAVE is heavy, POLY OCT FUZZ well over a chorus, the gate next to nothing");
}
// RANKED-UPDATES 41: the firmware check on launch: newer, same, older (ahead), unreadable, official; offered once per release; silent when the manifest cannot be read
{
  const { firmwareStatus, checkFirmware } = await import("../docs/edfwcheck.js");
  ok(firmwareStatus("BlackBox_0.17.0", "0.18.0") === "newer" && firmwareStatus("PocketX_0.9.9", "0.10.0") === "newer", "firmware check: an older pedal is behind (0.9.9 against 0.10.0 too)");
  ok(firmwareStatus("BlackBox_0.18.0", "0.18.0") === "current" && firmwareStatus("BlackBox_0.19.0", "0.18.0") === "ahead", "firmware check: the same release is current, a later one is ahead");
  ok(firmwareStatus("PocketX_1015", "0.18.0") === "newer" && firmwareStatus("PocketX_016", "0.18.0") === "official", "firmware check: a legacy YAFX identity is behind; the official firmware (a number under 900) is left alone");
  ok(firmwareStatus("", "0.18.0") === "unknown" && firmwareStatus("BlackBox_0.18.0", "garbage") === "unknown" && firmwareStatus("BlackBox_0.18.0", undefined) === "unknown", "firmware check: an unreadable identity or manifest is unknown");
  const kv = new Map(), store = { get: (k) => kv.get(k) ?? null, set: (k, v) => kv.set(k, v) }, offered = [];
  const badged = [], run = (identity, fetchJson) => checkFirmware(identity, { fetchJson, store, offer: (v) => offered.push(v), badge: (v) => badged.push(v) });
  ok(await run("BlackBox_0.17.0", async () => ({ version: "0.18.0" })) === "offered" && offered.join() === "0.18.0", "firmware check: a newer release is offered");
  ok(await run("BlackBox_0.17.0", async () => ({ version: "0.18.0" })) === "seen" && offered.length === 1, "firmware check: the same release is not offered twice");
  ok(badged.join() === "0.18.0,0.18.0", "firmware check: the header badge is set on every connect, not once per release");
  ok(await run("BlackBox_0.17.0", async () => ({ version: "0.18.1" })) === "offered" && offered.length === 2, "firmware check: the next release is offered again");
  ok(await run("BlackBox_0.18.1", async () => ({ version: "0.18.1" })) === "none" && await run("PocketX_016", async () => ({ version: "9.0.0" })) === "none", "firmware check: current and official firmware get no message");
  ok(await run("BlackBox_0.1.0", async () => { throw new Error("offline"); }) === "none" && await run("BlackBox_0.1.0", async () => ({ nope: 1 })) === "none" && offered.length === 2, "firmware check: offline or an unreadable manifest is silent");
}
// the "?" beside every setting: docs/edhelp.js explains every setting of every live type, and nothing that is not there
{
  const { HELP, helpFor } = await import("../docs/edhelp.js");
  const missing = [], known = new Set(["VALVE:DRIVE", "VALVE:LEVEL", "PATCH:VOLUME"]);
  for (const B of cat.blocks) for (const t of B.types) if (t.name) for (const q of t.params) {
    known.add(`${B.label}:${t.name}:${q.name}`);
    if (helpFor(B.label, t.name, q.name).length < 12) missing.push(`${B.label}:${t.name}:${q.name}`);
  }
  const extra = Object.entries(HELP).flatMap(([t, o]) => Object.keys(o).map((k) => `${t}:${k}`)).filter((k) => !known.has(k));
  const long = Object.entries(HELP).flatMap(([t, o]) => Object.entries(o).filter(([, x]) => x.length > 150).map(([k]) => `${t}:${k}`));
  ok(missing.length === 0 && extra.length === 0, `edhelp.js explains every setting (missing: ${missing.join(", ") || "none"}; unknown: ${extra.join(", ") || "none"})`);
  const { ABOUT } = await import("../docs/edabout.js");
  const live = cat.blocks.flatMap((B) => B.types.filter((t) => t.name).map((t) => `${B.label}:${t.name}`));
  const noAbout = live.filter((t) => !ABOUT[t]), oldAbout = Object.keys(ABOUT).filter((t) => !live.includes(t));
  const longAbout = Object.keys(ABOUT).filter((t) => ABOUT[t].length > 120);
  ok(noAbout.length === 0 && oldAbout.length === 0 && longAbout.length === 0, `edabout.js describes each of the ${live.length} effects, briefly (missing: ${noAbout.join(", ") || "none"}; unknown: ${oldAbout.join(", ") || "none"}; over 120 characters: ${longAbout.join(", ") || "none"})`);
  ok(long.length === 0, `edhelp.js: short texts (over 150 characters: ${long.join(", ") || "none"})`);
}
// v75: the factory bank through the editor: 52 presets, none with a block the pedal could not carry (the estimated processor share of what is on, docs/pxcost.js, under 80 %)
{
  const { COST } = await import("../docs/pxcost.js");
  let worst = 0, worstName = "", bad = [];
  const names = new Set();
  for (let i = 0; i < 52; i++) {
    const g = await ed.slotGet(i), pr = g.preset;
    names.add(pr.name);
    let share = 0;
    pr.on.forEach((on, b) => { if (on && cat.blocks[b].label !== "GT") share += COST[`${cat.blocks[b].label}:${cat.blocks[b].types[pr.type[b]].name}`] || 0; });
    if (share > worst) { worst = share; worstName = pr.name; }
    if (share >= 80) bad.push(`${pr.name} ${share.toFixed(0)}`);
  }
  ok(names.size === 52 && bad.length === 0, `factory bank: 52 different names, every preset under 80 % of the processor (worst ${worstName} ${worst.toFixed(0)} %${bad.length ? "; over: " + bad.join(", ") : ""})`);
}
// v75 (protocol 8): SHED, the blocks the pedal's load safeguard switched off (PING flag bit 2, then SHED says which)
{
  const p0 = await ed.ping();
  ok(ed.hasShed && !p0.shed, "SHED: nothing switched off, PING's flag clear");
  const r0 = await ed.shed();
  ok(r0.mask === 0 && r0.blocks.length === 0 && r0.count === 0, "SHED: no blocks, none since power-on");
  s.raw("#dsp shed 520"); await sleep(80);                  // blocks 3 (SYN) and 9 (BST)
  const p1 = await ed.ping();
  ok(p1.shed && !p1.bypass, "SHED: the safeguard acted: PING's flag bit 2 set, not the bypass");
  const r1 = await ed.shed();
  ok(r1.mask === 520 && r1.blocks.join() === "3,9" && r1.count === 1, `SHED: the blocks are SYN and BST (mask ${r1.mask}, blocks ${r1.blocks})`);
  const r2 = await ed.shed(true);
  ok(r2.mask === 0 && !(await ed.ping()).shed, "SHED(restore): the blocks come back, the flag clears");
}

// ---- 2. live editing ----
const amp = 3;                                  // (v70: the SYNTH block)
const comp = 1, valve = VALVE;
ok(ed.hasValve && ed.hasValveLevel && !st.preset.valveOn && st.preset.valveDrive === 71 && st.preset.valveLevel === 24,
  "Valve defaults to off with +12 dB Drive and 0 dB Level");
const v1 = await ed.setParam(amp, 0, 77);
st = await ed.state();
ok(v1 === 77 && st.preset.p[amp][0] === 77 && st.dirty, "SET: SYNTH's 1st knob = 77, the sound is now changed (*)");
ok(await ed.setParam(amp, 1, 120) === 100, "SET: a value above 100 is clamped to 100");
ok(await ed.setType(amp, 99) === cat.blocks[amp].types.length - 1, "SET: a type out of range is clamped to the last one");
await ed.setOn(7, 1);
ok((await ed.state()).preset.on[7] === 1, "SET: the DRIVE block switched on");
ok(await ed.name("my toneé longer than thirteen") === "my tone? long", "NAME: 13 characters at most, other characters become ?");
const ord = [...st.preset.order]; [ord[0], ord[8]] = [ord[8], ord[0]];
ok(await ed.order(ord) === 0 && (await ed.state()).preset.order.join() === ord.join(), "ORDER: the block order changed");
ok(await ed.order([0, 0, ...Array.from({ length: info.nblk - 2 }, (_, i) => i + 1)]) === 1, "ORDER: not a permutation -> refused");
const bad = clonePreset(st.preset); bad.p[0][0] = 100; bad.on[3] = 1; bad.type[4] = 60;
ok(await ed.put(bad) === 1, "PUT: a type that does not exist -> refused");
await ed.focus(7);
ok((await ed.state()).focus === 7, "FOCUS: the pedal shows the DRIVE page");

// ---- 3. pushes: a change on the pedal reaches the editor, the editor's own does not come back ----
const pushes = [];
ed.onState = (x) => pushes.push(x);
await ed.watch(true);
s.pedal(`set ${amp} 2 33`);
for (let i = 0; i < 40 && !pushes.length; i++) await sleep(10);
ok(pushes.length === 1 && pushes[0].preset.p[amp][2] === 33, "WATCH: a knob turned on the pedal is pushed to the editor");
pushes.length = 0;
await ed.setParam(amp, 3, 12);
await sleep(150);
ok(pushes.length === 0, "WATCH: the editor's own change is not echoed back");
s.pedal("preset 7");
for (let i = 0; i < 40 && !pushes.length; i++) await sleep(10);
ok(pushes.length >= 1 && pushes.at(-1).slot === 7, "WATCH: a footswitch (slot 8) is pushed");

// RANKED-UPDATES 19: a read inside the 40 ms push interval (the tuner, the level, the catalogue) must not swallow a knob turned on the pedal
for (const [what, read] of [["the tuner", () => ed.tuner()], ["the level", () => ed.level()], ["a ping", () => ed.ping()]]) {
  await sleep(120); pushes.length = 0;
  const v0 = 21 + 7 * (["the tuner", "the level", "a ping"].indexOf(what));   // distinct each round: an equal value is no change, so nothing to push
  s.pedal(`set ${amp} 2 ${v0}`);
  for (let i = 0; i < 40 && !pushes.length; i++) await sleep(5);
  ok(pushes.length >= 1 && pushes.at(-1).preset.p[amp][2] === v0, `WATCH: the first knob value is pushed (${what})`);
  s.pedal(`set ${amp} 2 ${v0 + 15}`);
  await read();                                                 // inside the 40 ms after that push
  await sleep(200);
  ok(pushes.at(-1).preset.p[amp][2] === v0 + 15, `WATCH: a second knob value is pushed after ${what} was read`);
}
// ---- 4. saving, slots ----
await ed.select(2);
await ed.setParam(amp, 0, 11);
await ed.name("SAVED THREE");
ok(await ed.save(4) === 0, "SAVE: the current sound into slot 5");
st = await ed.state();
let list = await ed.list();
ok(st.slot === 4 && !st.dirty && list[4].saved && list[4].name === "SAVED THREE", "SAVE: slot 5 is current, saved, named");
ok(list.length === 52 && list.filter((x) => x.saved).length === 1, "LIST: 52 slots, 1 saved");
const g = await ed.slotGet(10);
ok(!g.saved && g.preset.name === list[10].name, `SLOT_GET: slot 11, factory "${g.preset.name}"`);
const a = clonePreset(g.preset); a.name = "STAGED A";
await ed.setType(comp, 1);
await ed.setOn(comp, 1);
await ed.setOn(valve, 1);
await ed.setParam(valve, 0, 75);
ok(await ed.setParam(valve, 1, 90) === 48, "SET: Valve Level clamps at +12 dB");
await ed.setParam(valve, 1, 33);
const valvePreset = (await ed.state()).preset;
ok(valvePreset.valveOn && valvePreset.valveDrive === 75 && valvePreset.valveLevel === 33 && valvePreset.type[comp] === 1 && valvePreset.on[comp] === 1,
  "Valve and Studio compression run independently in the same preset");
a.valveOn = valvePreset.valveOn; a.valveDrive = valvePreset.valveDrive; a.valveLevel = valvePreset.valveLevel;
a.type[comp] = valvePreset.type[comp]; a.on[comp] = valvePreset.on[comp]; a.p[comp] = valvePreset.p[comp];
const oldWire = encodePreset(valvePreset, info.nblk, info.npar, 2);
ok((await ed.request(C.PUT, oldWire))[0] === 1 && (await ed.state()).preset.valveLevel === 33,
  "PUT: historical wire layouts are rejected without altering the sound");
// D3 (protocol 22): the parallel routing travels with the preset; an unusable one is refused and changes nothing
{
  const gi = valvePreset.order.indexOf(0);              // the GATE
  const r = clonePreset(valvePreset);
  Object.assign(r, { rtSplit: gi + 1, rtMerge: 9, rtGa: 77, rtGb: 100, rtB: 0x2A5 });
  ok((await ed.request(C.PUT, encodePreset(r, info.nblk, info.npar, ed.valveBytes)))[0] === 0, "PUT: a preset with a parallel routing is taken");
  const back = (await ed.state()).preset;
  ok(back.rtSplit === gi + 1 && back.rtMerge === 9 && back.rtGa === 77 && back.rtGb === 100 && back.rtB === 0x2A5, "the routing reads back as set");
  const bad = { ...r, rtMerge: gi + 1 };
  ok((await ed.request(C.PUT, encodePreset(bad, info.nblk, info.npar, ed.valveBytes)))[0] === 1 && (await ed.state()).preset.rtMerge === 9, "PUT: split >= merge is refused");
  const none = { ...r, rtSplit: 0, rtMerge: 0, rtB: 0 };
  ok((await ed.request(C.PUT, encodePreset(none, info.nblk, info.npar, ed.valveBytes)))[0] === 0 && (await ed.state()).preset.rtSplit === 0, "PUT: no routing is the serial chain again");
}
{ // D5: the editor's routing rules, their cost, and the file round trip
  const gi = valvePreset.order.indexOf(0), p = clonePreset(valvePreset);
  ok(branchOf(p, 0) === null && routingProblem(p) === "", "Routing: none means no branches");
  Object.assign(p, routingOn(p));
  ok(p.rtSplit === gi + 1 && p.rtMerge === 14 && p.rtGa === 80 && p.rtGb === 80 && p.rtB === 0 && routingProblem(p) === "", "Routing: switching it on splits after the gate, merges at the end, 0 dB each");
  const order = p.order, mid = order[gi + 1], last = order[13];
  p.rtB = 1 << mid;
  ok(branchOf(p, 0) === "pre" && branchOf(p, mid) === "B" && branchOf(p, order[gi + 2]) === "A", "Routing: a block's branch follows the split, the merge and the mask");
  p.rtMerge = 9;
  ok(branchOf(p, last) === "post" && routingProblem(p) === "", "Routing: after the merge is the common path");
  ok(routingProblem({ ...p, rtMerge: p.rtSplit }) !== "" && routingProblem({ ...p, order: [...order.filter((x) => x), 0], rtSplit: 1, rtMerge: 9 }) !== "", "Routing: split >= merge and a split before the gate are refused");
  const bb = cat.blocks.map((x) => x.label), on = new Array(14).fill(0), c = routeCost({ ...p, on: on.map(() => 1) }, cat.blocks);
  ok(c.pre >= 0 && c.A + c.B > 0 && Math.abs(c.pre + c.A + c.B + c.post - routeCost({ ...routingOff(), order: p.order, on: on.map(() => 1), type: p.type }, cat.blocks).pre) < 1e-9, "Routing: the cost is split between the parts and adds up to the serial chain's");
  ok(levelText(80) === "0.0 dB" && levelText(100) === "6.0 dB" && levelText(0) === "Off", "Routing: level texts, 80 is 0 dB and 100 is +6 dB");
  const file = presetToJSON(p, cat, 3), back2 = presetFromJSON(JSON.parse(JSON.stringify(file)), cat, clonePreset(valvePreset)).preset;
  ok(file.routing.branchB.length === 1 && back2.rtSplit === p.rtSplit && back2.rtMerge === 9 && back2.rtB === p.rtB && back2.rtGa === 80, "Routing: a preset file keeps the routing and reads it back");
  const noRoute = presetFromJSON({ ...JSON.parse(JSON.stringify(file)), routing: undefined }, cat, p);
  ok(noRoute.preset.rtSplit === 0 && noRoute.warn.length === 0, "Routing: a file without it is the serial chain, whatever the base was");
  const badFile = presetFromJSON({ ...JSON.parse(JSON.stringify(file)), routing: { ...file.routing, split: 0 } }, cat, valvePreset);
  ok(badFile.preset.rtSplit === 0 && badFile.warn.some((w) => /routing/.test(w)), "Routing: an unusable one in a file is dropped with a note");
}
const b = clonePreset(g.preset); b.name = "STAGED B"; b.p[amp][0] = 99;
ok(await ed.slotPut(20, a, false) === 0 && await ed.slotPut(21, b, false) === 0, "SLOT_PUT: two slots staged in memory");
ok(await ed.commit() === 0, "COMMIT: one flash write");
ok(await ed.slotPut(4, null, true) === 0 && !(await ed.list())[4].saved, "SLOT_PUT: slot 5 back to its factory preset, written at once");
const dumpLine = await s.dump();
ok(dumpLine.split("|")[2] === "1", "the flash was written only inside the preset store");

// ---- 5. files ----
const q = (await ed.slotGet(20)).preset;
const file = JSON.stringify(filePresets([presetToJSON(q, cat, 20)]));
const back = parsePresetFile(file);
const r = presetFromJSON(back[0], cat, (await ed.slotGet(0)).preset);
ok(r.warn.length === 0 && JSON.stringify(r.preset) === JSON.stringify(q), "file: a preset survives export -> import exactly");
{
  const bst = cat.blocks.findIndex((b) => b.label === "BST");
  const rangeMaster = cat.blocks[bst].types.findIndex((t) => t.name === "RANGE MASTER");
  ok(rangeMaster === 8 && cat.blocks[bst].types[0].name === ""
    && cat.blocks[bst].types[rangeMaster].params[3].name === "GAIN", "Range Master replaces the old type and exposes Gain");
}
{ // F1: a store from a 0.18.x pedal is converted by the web app (backupFile, presetFromJSON): Fuzz Face PICKUP becomes TONE 50 and Hammond PERC becomes RELEASE 5, in the preset and both scenes
  const fz = cat.blocks.findIndex((b) => b.label === "DRV"), sy = cat.blocks.findIndex((b) => b.label === "SYN");
  const fzT = cat.blocks[fz].types.findIndex((t) => t.name === "FUZZ FACE"), hmT = cat.blocks[sy].types.findIndex((t) => t.name === "HAMMOND");
  const base = clonePreset(q); base.type[fz] = fzT; base.p[fz] = [65, 50, 40, 50, 0]; base.type[sy] = hmT; base.p[sy] = [30, 60, 35, 30, 50];
  const n = info.nblk * info.npar, at = 31, rec = new Array(31 + 2 * (6 + n)).fill(0); rec[0] = 1;
  for (let s = 0; s < 2; s++) base.p.flat().forEach((v, k) => { rec[at + s * (6 + n) + 2 + k] = v; });
  base.sceneData = rec;
  const store = (version) => backupFile({ version, cat, slots: [{ slot: 0, saved: true, preset: base }, { slot: 1, saved: false, preset: null }] });
  const cv = presetFromJSON(store("0.18.1").presets[0], cat, q), sc = (p, s, b, k) => p.sceneData[at + s * (6 + n) + 2 + b * info.npar + k];
  ok(store("0.18.1").presets.length === 1 && cv.preset.p[fz][2] === 50 && cv.preset.p[fz][1] === 50 && cv.preset.p[sy][1] === 5 && cv.preset.p[sy][2] === 35 && cv.warn.length === 2,
    "a 0.18.1 pedal's Fuzz Face and Hammond values are converted and listed, the rest kept");
  ok([0, 1].every((s) => sc(cv.preset, s, fz, 2) === 50 && sc(cv.preset, s, sy, 1) === 5 && sc(cv.preset, s, fz, 1) === 50), "and in both scenes");
  ok(base.p[fz][2] === 40 && sc(base, 0, fz, 2) === 40, "the backup's own preset is not changed");
  const cur = presetFromJSON(store("0.19.0").presets[0], cat, q);
  ok(!cur.warn.length && cur.preset.p[fz][2] === 40, "a pedal at 0.19.0 or later: nothing to convert");
  ok(storeStatus("0.18.0") === "supported" && storeStatus("0.17.1") === "unsupported" && storeStatus("v39") === "unsupported", "storeStatus: 0.18.0 is the first supported version; a non-version is unsupported");
}
{ // an update that starts with an empty store (the firmware keeps it in another place): presets, footswitches, mode and settings come back from the backup file
  const from = sim([]), to = sim([]);
  await from.ready; await to.ready;
  const a = new Editor(from.access), b = new Editor(to.access);
  await a.connect(); await b.connect(); await a.catalog(); await b.catalog();
  const P = async (k, name) => { const x = clonePreset((await a.slotGet(k)).preset); x.name = name; await a.slotPut(k, x, true); await a.select(k); };
  await P(3, "PLAIN"); await P(7, "SWITCHES");
  await a.footswitch({ left: 5, right: 12, stomp: true, gestures: [16, 15, 18, 2], switches: [null, { ctl: 5 * 2 + 1, momentary: true, value: 77 }] });
  await a.save(7);
  await P(9, "SCENES"); await a.scene(1, 1); await a.scene(6, 1); await a.save(9);
  const g = await a.global(); await a.global({ ...g, tuner: 432, hpf: 80, eq: [1, 0, -2, 0, 3], hum: 1, noise: 108, lightsOff: true, lim: -0.5, limTrained: true, buttons: g.buttons.map((v, i) => (i === 1 ? 5 : v)) }, [60, 38, 24]);
  await a.usbAudio(true, { reampIn: 20, reampOut: 30 });
  await a.select(7);
  const file = JSON.parse(backupText(await readStore(a)));
  ok(file.settings.slot === 8 && (await a.state()).slot === 7 && file.presets.length === 3 && file.presets[1].footswitches.mode === "stomp" && file.presets[2].footswitches.mode === "scene" && file.settings.global.limTrained,
    "Backup: the presets with their footswitches and modes, the settings and the slot played, which is left as it was");
  ok(parsePresetFile(JSON.stringify(file), cat).length === 3, "Backup: the editor imports the same file");
  const r = await restoreStore(b, file), again = JSON.parse(backupText(await readStore(b)));
  ok(r.written === 3 && !r.failed.length && !r.lost.length && r.settings.length === 2, `Restore: three presets and the settings written ${JSON.stringify([r.failed, r.lost, r.settings])}`);
  ok(JSON.stringify({ ...again, saved: 0 }) === JSON.stringify({ ...file, saved: 0 }), "Restore: the other pedal then gives the same backup, byte for byte");
  // a pedal that holds other presets in those slots: they are handed over before they are replaced; slots the backup does not name stay
  const c = clonePreset((await b.slotGet(3)).preset); c.name = "OTHER"; await b.slotPut(3, c, false); await b.slotPut(20, { ...c, name: "MINE" }, true);
  let other = null;
  const r2 = await restoreStore(b, file, () => {}, (f, slots) => { other = { f, slots }; });
  ok(r2.written === 1 && other.slots.join() === "4" && other.f.presets.some((x) => x.name === "OTHER") && (await b.slotGet(3)).preset.name === "PLAIN" && (await b.slotGet(20)).preset.name === "MINE",
    "Restore: other presets found on the pedal are handed over first, and slots the backup does not name are left");
  await from.end(); await to.end();
}
{ // protocol 26: a file of a pedal with ten blocks: its blocks as they are, the four it does not know off and at the end, in both scenes as well
  const n = info.nblk * info.npar, ten = JSON.parse(JSON.stringify(presetToJSON(q, cat, 0)));
  ten.blocks = ten.blocks.slice(0, 10); ten.order = ten.order.filter((l) => cat.blocks.findIndex((b) => b.label === l) < 10);
  const rec = 6 + 50; ten.sceneData = new Array(31 + 2 * rec + 20).fill(0); ten.sceneData[0] = 1;
  for (let s = 0; s < 2; s++) for (let k = 0; k < 50; k++) ten.sceneData[31 + s * rec + 2 + k] = 10 * s + k;
  for (let s = 0; s < 2; s++) for (let k = 0; k < 4; k++) ten.sceneData[31 + s * rec + 52 + k] = 100 + 10 * s + k;
  const like = clonePreset(q); like.on = like.on.map(() => 1);
  const m = presetFromJSON(ten, cat, like), d = m.preset.sceneData;
  ok(m.warn.length === 0 && m.preset.on.length === 14 && m.preset.on.slice(10).join() === "0,0,0,0" && m.preset.order.slice(10).join() === "10,11,12,13"
    && JSON.stringify(m.preset.p.slice(0, 10)) === JSON.stringify(q.p.slice(0, 10)) && m.preset.on.slice(0, 10).join() === q.on.slice(0, 10).join(), `file: ten blocks grow to fourteen, the new ones off (${m.warn.join("; ")})`);
  ok(d.length === 31 + 2 * (6 + n) + 28 && [0, 1].every((s) => d[31 + s * (6 + n) + 2 + 49] === 10 * s + 49 && d[31 + s * (6 + n) + 2 + 50] === like.p[10][0] && d[31 + s * (6 + n) + 2 + n + 3] === 103 + 10 * s),
    "file: and its scenes' settings and tails stay in their places");
}
const odd = presetFromJSON({ name: "X", blocks: [{ block: "SYN", on: true, type: "NO SUCH SYNTH", params: [1, 2, 3] }, { block: "AMP" }] }, cat, q);
ok(odd.warn.length === 2 && odd.preset.p[amp].join() === q.p[amp].join() && odd.preset.name === "X", "file: unknown type and block are reported, the rest comes through");
{ // CONTINUUM is gone: a file that has it imports, its drive off in the preset and in the scene that had it on
  const drv = cat.blocks.findIndex((b) => b.label === "DRV"), f = JSON.parse(JSON.stringify(presetToJSON(q, cat, 2))), nb = cat.blocks.length, rec = 6 + nb * 5;
  Object.assign(f.blocks[drv], { on: true, type: "CONTINUUM", params: [55, 80, 68, 48, 50] });
  f.sceneData = [1, ...Array(30).fill(0), ...Array(2 * rec).fill(0), ...Array(2 * nb).fill(0)];
  for (let s = 0; s < 2; s++) { f.sceneData[31 + s * rec + 1] = 1 << drv - 7 | 2; f.sceneData[31 + 2 * rec + s * nb + drv] = 3; }
  const list = parsePresetFile(JSON.stringify(filePresets([f])).replace('"type":3', '"type":"CONTINUUM"'), null), r = presetFromJSON(list[0], cat, q), d = r.preset.sceneData;
  ok(drv === 7 && r.preset.on[drv] === 0 && r.preset.type[drv] === 0 && r.warn.length === 1 && /CONTINUUM is gone/.test(r.warn[0]), "file: a preset with CONTINUUM imports, its drive off, and says so");
  ok([0, 1].every((s) => d[31 + s * rec + 1] === 2 && d[31 + 2 * rec + s * nb + drv] === 0), "file: and off in its scenes, the other blocks as they were");
  let refused = ""; try { parsePresetFile(JSON.stringify(filePresets([{ ...f, sceneData: undefined }])), cat); } catch (e) { refused = e.message; }
  ok(!refused, "file: the check before an import takes it" + refused);
}
{ // WP A1: an unknown type leaves the block untouched, on any preset; its settings are never applied to the type already there
  const bad = { name: "X", blocks: [{ block: "SYN", on: true, type: "NO SUCH SYNTH", params: [91, 92, 93, 94, 95] }] };
  const syn = cat.blocks.findIndex((b) => b.label === "SYN");
  const other = (await ed.slotGet(0)).preset;
  for (const base of [q, other]) {
    const r2 = presetFromJSON(bad, cat, base);
    ok(r2.warn.length === 1 && r2.preset.type[syn] === base.type[syn] && r2.preset.on[syn] === base.on[syn] && r2.preset.p[syn].join() === base.p[syn].join(),
      "file (A1): an unknown type leaves the block as it was, with a message");
  }
  ok(filePresets([]).app === "YAFX", "file (A1): exports carry the YAFX marker");
}
{ // WP A2: a file from before 101 holds PICKUP / PERC where TONE / RELEASE are now; the old value is replaced in the preset and in both scenes
  const drv = cat.blocks.findIndex((b) => b.label === "DRV"), syn = cat.blocks.findIndex((b) => b.label === "SYN"), n = info.nblk * info.npar;
  const rec = new Array(31 + 2 * (6 + n)).fill(0); rec[0] = 1;
  for (let s = 0; s < 2; s++) { rec[31 + s * (6 + n) + 2 + drv * info.npar + 2] = 40; rec[31 + s * (6 + n) + 2 + syn * info.npar + 1] = 60; }
  const mk = (v) => ({ ...(v === undefined ? {} : { v }), name: "OLD", sceneData: rec.slice(), blocks: [
    { block: "DRV", on: true, type: "FUZZ FACE", params: [70, 50, 40, 50, 0] }, { block: "SYN", on: true, type: "HAMMOND", params: [10, 60, 30, 50, 50] }] });
  for (const v of [undefined, 100]) {
    const m = presetFromJSON(mk(v), cat, q), sd = m.preset.sceneData;
    ok(m.warn.length === 2 && m.preset.p[drv][2] === 50 && m.preset.p[syn][1] === 5 && m.preset.p[drv][1] === 50 && m.preset.p[syn][2] === 30
      && [0, 1].every((s) => sd[31 + s * (6 + n) + 2 + drv * info.npar + 2] === 50 && sd[31 + s * (6 + n) + 2 + syn * info.npar + 1] === 5),
      `file (A2): v ${v} Fuzz Face PICKUP 40 and Hammond PERC 60 become TONE 50 and RELEASE 5, scenes too, and both are listed`);
  }
  const cur = presetFromJSON(mk(101), cat, q);
  ok(!cur.warn.length && cur.preset.p[drv][2] === 40 && cur.preset.p[syn][1] === 60, "file (A2): a current file keeps its TONE and RELEASE");
  ok(presetToJSON(q, cat, 0).v === layoutOf(releaseOf(info)) && cat.version === releaseOf(info), "file (A2): exports are marked with the layout of the pedal's firmware");
}
{ // 0.27.0: JCM900 is called JCM900 A now that it has a second channel; a file with the old name is the same amp, in the check before an import too
  const a = cat.blocks.findIndex((b) => b.label === "AMP"), o = presetToJSON({ ...clonePreset(q), type: q.type.map((t, i) => (i === a ? 2 : t)), on: q.on.map((v, i) => (i === a ? 1 : v)) }, cat, 0), blk = o.blocks[a];
  ok(blk.type === "JCM900 A" && cat.blocks[a].types[10].name === "JCM900 B", "file: JCM900 A and JCM900 B by name");
  blk.type = "JCM900";
  const m = presetFromJSON(o, cat, q);
  ok(m.preset.type[a] === 2 && m.preset.on[a] === 1 && !m.warn.length && parsePresetFile(JSON.stringify(o), cat).length === 1, `file: an old file's JCM900 is JCM900 A, without a word (${m.warn})`);
}
{ // 0.22.0: amps and cabs are level-matched; a sound saved with one on gets the volume it lost, in the preset and in each scene, and only on a pedal that has the new levels
  const b = (l) => cat.blocks.findIndex((x) => x.label === l), a = b("AMP"), c = b("CAB"), n = info.nblk * info.npar, rec = 6 + n;
  const at = (version) => ({ ...cat, version }), old = at("0.21.0"), now = at("0.22.0"), twin = Math.round((14.53 + 2.75) / 0.3), v30 = cat.blocks[c].types.findIndex((t) => t.name === "4x12 V30");
  ok(LEVEL_CHANGE.AMP.length === cat.blocks[a].types.length && v30 === 4 && layoutOf("0.18.1") === 100 && layoutOf("0.21.0") === 101 && layoutOf("0.22.0") === 102 && layoutOf("0.25.0") === 102 && layoutOf("0.26.0") === 103 && layoutOf(undefined) === 103,
    "levels: every amp has its change, and each firmware its layout");
  const p = clonePreset(q); delete p.sceneData; p.on = p.on.map(() => 0); p.type[a] = 0; p.type[c] = v30; p.patchVolume = 4;
  const go = (x, from = old, to = now) => presetFromJSON(presetToJSON(x, from, 0), to, q);
  ok(go(p).preset.patchVolume === 4 && !go(p).warn.length, "levels: amp and cab off, the volume stays");
  p.on[a] = p.on[c] = 1;
  const m = go(p);
  ok(m.preset.patchVolume === 4 + twin && m.warn.length === 1 && /4 is now 62/.test(m.warn[0]), `levels: TWIN + V30 at VOLUME 4 becomes ${4 + twin} and says so (${m.warn})`);
  ok(go(p, now, now).preset.patchVolume === 4 && go(p, old, old).preset.patchVolume === 4 && go(m.preset, now, old).preset.patchVolume === 4, "levels: the same firmware changes nothing, and a new file on an older pedal goes back");
  const lev = presetFromJSON(presetToJSON(p, old, 0), now, q, true);
  ok(lev.preset.patchVolume === 4 && !lev.warn.length, "levels: with the leveller on the volume stays: it sits on top of the leveller's target");
  p.patchVolume = 60;
  ok(go(p).preset.patchVolume === 100 && /check its loudness/.test(go(p).warn[0]), "levels: the volume stops at 100 and the note says so");
  p.patchVolume = 10; p.on[a] = p.on[c] = 0;                      // A plays no amp; B has TWIN alone, C the NAM of its own types
  const d = new Array(31 + 2 * rec + 2 * info.nblk).fill(0); d[0] = 1;
  for (let s = 0; s < 2; s++) { d[31 + s * rec + 1] = 1 << a - 7; d[31 + (s + 1) * rec - 1] = 10; }
  for (let k = 0; k < info.nblk; k++) d[31 + 2 * rec + k] = 0x7F;
  d[31 + 2 * rec + info.nblk + a] = 8;
  p.sceneData = d;
  ok(sceneSounds(go(p).preset).map((x) => x.patchVolume).join() === `10,${10 + 48},${10 + 33}` && d[31 + rec - 1] === 10, "levels: each scene by its own blocks and types");
  d[0] = 5;
  ok(go(p).preset.sceneData[31 + 2 * rec - 1] === 10 + 33, "levels: a hidden third scene is matched too (G23): it comes back when the count goes up");
  const top = clonePreset(p); delete top.sceneData; top.on[a] = 1; top.patchVolume = 100;
  ok(go(top).preset.patchVolume === 100 && /100 stays 100.*check its loudness/.test(go(top).warn[0]), "levels: a volume already at 100 says so too (G26)");
  const f = (version) => backupFile({ version, cat, slots: [{ slot: 0, saved: true, preset: p }] }).presets[0].v;
  ok(f("0.18.1") === 100 && f("0.21.0") === 101 && f("0.22.0") === 102 && storePlan("0.21.0", "0.22.0") === "convert" && storePlan("0.18.1", "0.22.0") === "convert" && storePlan("0.22.0", "0.22.1") === "keep"
    && storePlan("0.22.0", "0.21.0") === "none", "levels: a backup carries its firmware's layout, and an update from 0.21.0 converts");
}
{ // 0.26.0: seven effects are level-matched; a saved sound keeps its loudness by the block's own LEVEL, in each scene, and goes back on an older pedal
  const b = (l) => cat.blocks.findIndex((x) => x.label === l), n = info.nblk * info.npar, rec = 6 + n, at = (version) => ({ ...cat, version }), old = at("0.25.0"), now = at("0.26.0");
  ok(Object.entries(LEVEL_FIX).every(([l, t]) => Object.entries(t).every(([id, f]) => cat.blocks[b(l)].types[id]?.name === f.name && cat.blocks[b(l)].types[id].params[f.k]?.name === "LEVEL")),
    "own levels: every entry names its type and that type's LEVEL");
  const mk = (l, type, set) => { const p = clonePreset(q); delete p.sceneData; p.on = p.on.map(() => 0); p.on[b(l)] = 1; p.type[b(l)] = type; p.p[b(l)] = [...set]; return p; };
  const go = (x, from = old, to = now, lev = false) => presetFromJSON(presetToJSON(x, from, 0), to, q, lev);
  for (const [l, type, set, k, want] of [["DRV", 6, [50, 50, 50, 0, 0], 2, 62], ["DRV", 7, [50, 50, 50, 0, 0], 2, 41], ["DRV", 8, [50, 50, 50, 50, 0], 3, 32], ["DRV", 10, [50, 50, 50, 50, 50], 2, 63],
    ["SFX", 21, [100, 0, 50, 50, 50], 4, 59], ["SYN", 53, [90, 35, 35, 50, 30], 4, 43], ["SYN", 53, [10, 35, 35, 50, 50], 4, 50], ["SYN", 54, [0, 25, 40, 50, 50], 4, 39], ["SYN", 54, [50, 25, 40, 50, 50], 4, 50], ["DRV", 5, [50, 50, 50, 0, 0], 2, 50]]) {
    const p = mk(l, type, set), m = go(p), back = go(m.preset, now, old).preset.p[b(l)][k];
    ok(m.preset.p[b(l)][k] === want && m.preset.patchVolume === p.patchVolume && m.warn.length === (want === set[k] ? 0 : 1) && Math.abs(back - set[k]) <= 1 && go(p, now, now).preset.p[b(l)][k] === set[k] && go(p, old, now, true).preset.p[b(l)][k] === want,
      `own levels: ${l} ${cat.blocks[b(l)].types[type].name} LEVEL ${set[k]} becomes ${m.preset.p[b(l)][k]}, back ${back}, the same with the leveller on`);
  }
  ok(go(mk("SYN", 53, [90, 35, 35, 50, 80])).preset.p[b("SYN")][4] === 100 && /check its loudness/.test(go(mk("SYN", 53, [90, 35, 35, 50, 80])).warn[0]), "own levels: LEVEL stops at 100 and the note says so");
  ok(go(mk("DRV", 6, [50, 50, 0, 0, 0])).preset.p[b("DRV")][2] === 0, "own levels: LEVEL 0 stays silent");
  ok([0, 1, 50].map((v) => go(mk("SFX", 21, [100, 0, 50, 50, v])).preset.p[b("SFX")][4]).join() === "9,10,59", "own levels: ACOUSTIC SIM's LEVEL 0 is -12 dB, not silence, and moves too (G24)");
  ok([["DRV", 6, [50, 50, 100, 0, 0]], ["SFX", 21, [100, 0, 50, 50, 100]]].every((x) => { const m = go(mk(...x)); return m.warn.length === 1 && /LEVEL 100 stays 100 \(as far as it goes: check its loudness\)/.test(m.warn[0]); }), "own levels: a LEVEL already at 100 says so too (G25)");
  const p = mk("DRV", 6, [50, 50, 50, 0, 0]), d = new Array(31 + 2 * rec + 2 * info.nblk).fill(0), pv = 2 + b("DRV") * info.npar; d[0] = 1;
  for (let s = 0; s < 2; s++) { d[31 + s * rec + pv + 2] = d[31 + s * rec + pv + 3] = 50; d[31 + (s + 1) * rec - 1] = 50; }
  for (let k = 0; k < info.nblk; k++) d[31 + 2 * rec + k] = 0x7F;
  d[31 + 2 * rec + info.nblk + b("DRV")] = 8;
  p.sceneData = d;
  const s = go(p).preset.sceneData;
  ok(s[31 + pv + 2] === 62 && s[31 + rec + pv + 3] === 32 && s[31 + rec + pv + 2] === 50, "own levels: each scene by its own type");
  d[0] = 5;
  ok(go(p).preset.sceneData[31 + rec + pv + 3] === 32, "own levels: a hidden third scene too (G23)");
  d[0] = 1;
  // the preset's own drive is retired (CONTINUUM): the scenes' own types are matched all the same
  const f = presetToJSON(p, old, 0); f.blocks[b("DRV")].type = "CONTINUUM"; const g = presetFromJSON(f, now, q), gs = g.preset.sceneData;
  ok(gs[31 + rec + pv + 3] === 32 && gs[31 + pv + 2] === 50 && g.warn.some((w) => /SWEDE HM-2 LEVEL 50 is now 32/.test(w)), "own levels: and behind a retired drive");
}
// Patch volume is independent of the gate and is carried by wire and JSON.
const volumeBefore = clonePreset((await ed.state()).preset);
await ed.setParam(PATCH, 0, 68);
const volumeAfter = (await ed.state()).preset;
ok(volumeAfter.patchVolume === 68 && JSON.stringify({ ...volumeAfter, patchVolume: 0 }) === JSON.stringify({ ...volumeBefore, patchVolume: 0 }), "Patch volume SET leaves every other preset field unchanged");
const volumeJSON = presetToJSON(volumeAfter, cat);
ok(presetFromJSON(volumeJSON, cat, volumeBefore).preset.patchVolume === 68, "Patch volume JSON round trip");
await ed.setParam(PATCH, 0, volumeBefore.patchVolume);
// v75 (protocol 9): GLOBAL (the settings outside the presets) and TUNER
{
  const g0 = await ed.global();
  ok(ed.hasGlobal && g0.tuner === 440 && g0.hpf === 0 && g0.eq.every((d) => d === 0) && g0.lim === 0  && g0.tunerLights === 1 && g0.lightsOff === false && g0.hum === 0, "GLOBAL: the defaults (flat, no limiter, the tuner's needle (v76), lights on)");
  const g1 = await ed.global({ tuner: 432, hpf: 80, eq: [3, -1.5, 0, 6, -12], lim: -3, hush: 40, tunerLights: 2, lightsOff: true });
  ok(g1.tuner === 432 && g1.hpf === 80 && g1.eq.join() === "3,-1.5,0,6,-12" && g1.lim === -3  && g1.tunerLights === 2 && g1.lightsOff === true, `GLOBAL set: read back as set (${JSON.stringify(g1)})`);
  const g2 = await ed.global({ tuner: 440, hpf: 0, eq: [50, -50, 0, 0, 0], lim: -99, hush: 500 });
  ok(g2.tuner === 440 && g2.eq[0] === 12 && g2.eq[1] === -12 && g2.lim === -12, "GLOBAL set: out-of-range values are clamped");
  ok(g2.ir === false && g2.rv === false && g2.rvMix === 25 && g2.rvDecay === 35 && g2.rvTone === 50, `GLOBAL: the PA output read, off by default (${JSON.stringify(g2)})`);
  const g3 = await ed.global({ ...g2, ir: true, rv: true, rvMix: 40, rvDecay: 150, rvTone: 10 });
  ok(g3.ir && g3.rv && g3.rvMix === 40 && g3.rvDecay === 100 && g3.rvTone === 10, `GLOBAL: the PA output set, DECAY past 100 clamped (${JSON.stringify(g3)})`);
  const { ir, rv, rvMix, rvDecay, rvTone, ...older } = g3;   // an older page: 11 values, the PA output untouched
  const g4 = await ed.global(older);
  ok(g4.ir && g4.rv && g4.rvMix === 40, "GLOBAL: an older page's 11 values leave the PA output as it was");
  const gh = await ed.global({ ...g4, hum: 3 });
  ok(gh.hum === 3 && (await ed.global(older)).hum === 3 && (await ed.global({ ...gh, hum: 9 })).hum === 3, "GLOBAL: HUM FILTER set, kept by an older page, clamped (protocol 21)");
  const db = [0, 0, 3, 2, 0, 0, 1, 4, 5, 0, 0, 2, 3, 4, 5];
  ok(gh.buttons.join() === db.join(), `GLOBAL: the face buttons' blocks as before by default (${gh.buttons})`);
  const gb = await ed.global({ ...gh, buttons: [6, 0, 3, 5, 0, 0, 1, 4, 5, 0, 5, 1, 6, 0, 2] });
  ok(gb.buttons.join() === "6,0,3,5,0,0,1,4,5,0,5,1,6,0,2" && gb.hum === 3, "GLOBAL: the face buttons set");
  ok((await ed.global(older)).buttons.join() === gb.buttons.join() && (await ed.global({ ...gb, buttons: [9, 0, 3, 5, 0, 0, 1, 4, 5, 0, 5, 1, 6, 0, 2] })).buttons[0] === 6, "GLOBAL: kept by an older page; a button that does not exist changes nothing");
  await ed.global({ ...gb, buttons: db });
  // CLOCK SPEED (protocol 27)
  ok(g0.fast === true, "GLOBAL: 396 MHz as delivered");
  const gc = await ed.global({ ...gb, buttons: db, fast: false }), { fast, ...noClock } = gc;
  ok(gc.fast === false && gc.tunerLights === gb.tunerLights && gc.lightsOff === gb.lightsOff, "GLOBAL: the clock set to 360, the lights as they were");
  const kept = await ed.global({ ...noClock, lightsOff: true });
  ok(kept.fast === false && kept.lightsOff === true && (await ed.global({ ...kept, lightsOff: gb.lightsOff })).fast === false, "GLOBAL: an older page keeps the clock");
  ok((await ed.global({ ...gc, fast: true })).fast === true, "GLOBAL: 396 again");
  // the level training (protocol 19)
  ok(ed.hasTraining && g4.trained === false && !g4.lvlTrained, "TRAIN: no baseline at first");
  const g5 = await ed.global({ ...g4, hum: 3, lvl: 3, lim: -0.5, lvlTrained: true, limTrained: true });
  ok(g5.lvl === -1 && !g5.lvlTrained && !g5.limTrained && g5.lim === -0.5, "GLOBAL: without a baseline the leveller stays off, the limiter gets a fixed ceiling");
  await ed.global({ ...g5, lvl: -1, lim: 0 });
  const runTraining = async (want) => { let t = await ed.train(want); const seen = new Set(); for (let i = 0; i < 400 && (t.state === "loud" || t.state === "normal"); i++) { seen.add(t.state); await sleep(25); t = await ed.train(); } return { ...t, seen: [...seen].join() }; };
  const stopped = (await ed.train({ lvl: true }), await ed.train(false), await ed.train());
  ok(stopped.state === "off" && (await ed.global()).lvl === -1, "TRAIN: stopped, and nothing switched on");
  s.raw("#guitar 30 30");
  const al = await runTraining({ lvl: true });
  ok(al.state === "alike" && al.seen === "loud,normal" && !(await ed.global()).trained, `TRAIN: loud as normal is refused (${JSON.stringify(al)})`);
  s.raw("#guitar 60 20");
  const dn = await runTraining({ lvl: true, lim: true }), g6 = await ed.global();
  ok(dn.state === "done" && g6.trained && g6.lvlTrained && g6.limTrained && g6.lvl === 0 && g6.lim === -0.5, `TRAIN: done, the leveller and the limiter on (${JSON.stringify(g6)})`);
  ok(Math.abs(g6.loudPeak - g6.normalPeak - 9.5) <= 1, `TRAIN: the baseline, loud ${g6.loudPeak} dB, normal ${g6.normalPeak} dB`);
  const g7 = await ed.global({ ...g6, lvl: 6 }); ok(g7.lvl === 6 && g7.lvlTrained, "GLOBAL: another target stays TRAINED");
  const { lvlTrained, limTrained, trained, ...page18 } = g7, g8 = await ed.global({ ...page18, lim: -3 });
  ok(g8.lvlTrained && g8.lim === -3 && !g8.limTrained, "GLOBAL: a page of protocol 18: a fixed ceiling switches the trained one off, the leveller stays as it was");
  // SYNTH NOISE (protocol 30)
  const learn = async () => { let t = await ed.train({ noise: true }); for (let i = 0; i < 400 && t.state === "quiet"; i++) { await sleep(25); t = await ed.train(); } return t; };
  ok(ed.hasNoise && g8.noise === 0, "NOISE: not learned at first");
  s.raw("#hum 500"); ok((await learn()).state === "noisy" && (await ed.global()).noise === 0, "NOISE: too loud is refused");
  s.raw("#hum 20"); const nl = await learn(), g9 = await ed.global();
  ok(nl.state === "learned" && g9.noise > 100 && g9.noise <= 120 && g9.loudPeak === g8.loudPeak, `NOISE: learned, the training kept (${g9.noise})`);
  const { noise, ...page29 } = g9;
  ok((await ed.global(page29)).noise === noise, "NOISE: a page of protocol 29 keeps it");
  const off = await ed.global({ ...g9, noise: 0 }); ok(off.noise === 0 && off.loudPeak === g9.loudPeak && off.trained, "NOISE: off, the training kept");
  await ed.global({ ...g8, ir: g4.ir, lvl: -1, lim: 0 });
  await ed.global({ tuner: 466, hpf: 25, eq: [0, 0, 1, 0, 0], lim: 0, hush: 25, tunerLights: 1, lightsOff: false });
  const tu = await ed.tuner();
  ok(tu.hz === 0 && tu.open === false && tu.ref === 466, `TUNER: no note, the page closed, the reference A (${JSON.stringify(tu)})`);
  s.raw("#hz 110.25"); await sleep(80);
  const tu2 = await ed.tuner();
  ok(Math.abs(tu2.hz - 110.25) < 0.011, `TUNER: the frequency in 0.01 Hz (${tu2.hz})`);
  s.raw("#hz 0");
  const to = await ed.tuner(true);
  ok(to.open === true && (await ed.tuner()).open === true, "TUNER(true): the pedal's tuner page opens");
  const tc = await ed.tuner(false);
  ok(tc.open === false && (await ed.tuner()).open === false, "TUNER(false): and closes");
  ok(await ed.commit() === 0, "GLOBAL: written with the store");
}
// protocol 20: LEVEL (what the gate hears), polled while the pedal goes on pushing its knobs
{
  const gate = cat.blocks.findIndex((b) => b.label === "GT"), was = (await ed.state()).preset;
  await ed.setOn(gate, 1);
  s.raw("#gate 121 1"); await sleep(60);
  let m = await ed.level();
  ok(ed.hasLevel && m.on && m.level === 60.5 && m.open, `LEVEL: half steps of THRESH, the gate open (${JSON.stringify(m)})`);
  s.raw("#gate 200 0"); await sleep(60);
  m = await ed.level();
  ok(m.on && m.level === 100 && !m.open, "LEVEL: past 127 in two bytes, the gate closed");
  await ed.setOn(gate, 0);
  ok((await ed.level()).on === false, "LEVEL: no gate runs while it is off");
  await ed.watch(true);
  const seen = [], old = ed.onState, to = was.p[gate][0] === 33 ? 34 : 33;
  ed.onState = (x) => seen.push(x.preset.p[gate][0]);
  let polling = true;
  const poll = (async () => { while (polling) await ed.level(); })();
  await sleep(150);
  s.pedal(`set ${gate} 0 ${to}`);
  for (let i = 0; i < 100 && !seen.includes(to); i++) await sleep(10);
  polling = false; await poll;
  ok(seen.includes(to), "LEVEL polled without a pause: a knob turned on the pedal is still pushed");
  ed.onState = old;
  await ed.setParam(gate, 0, was.p[gate][0]); await ed.setOn(gate, was.on[gate]);
}
// ---- v42: USB AUDIO (protocol 4): off until asked for; kept in the store ----
{
  const u0 = await ed.usbAudio();
  const u1 = await ed.usbAudio(true);
  ok(ed.hasUsbAudio && !u0.on && u0.rc === 0 && u1.on && u1.rc === 0, "USB audio: off by default; switched on");
}
await s.end();

// ---- 6. after a power cycle: the store is read back from the flash ----
s = sim([flash1]);
await s.ready;
ed = new Editor(s.access);
await ed.connect();
list = await ed.list();
{
  let u = await ed.usbAudio();
  ok(u.on && u.rc === 0, "USB audio: still on after a power cycle");
  const gp = await ed.global();
  ok(gp.tuner === 466 && gp.hpf === 25 && gp.eq[2] === 1  && gp.tunerLights === 1 && gp.ir && gp.rvMix === 40 && gp.hum === 3, `GLOBAL: still set after a power cycle (${JSON.stringify(gp)})`);
  ok(!u.recording && !u.playing && Object.keys(u.counts).length === 20, "USB audio: the streams' state and 20 counts");
  ok(!u.reamp, "USB audio: reamp is off by default");
  u = await ed.usbAudio(true, { reamp: true });
  ok(u.on && u.rc === 0 && u.reamp && (await ed.usbAudio()).reamp, "USB audio: reamp on (bit 5), USB audio stays on, no flash write");
  u = await ed.usbAudio(true);
  ok(u.on && !u.reamp, "USB audio: reamp off again, USB audio still on");
  // v110 (protocol 18): the reamp levels, 1 dB steps from -24 dB, 24 = 0 dB, stored
  ok(u.reampIn === 24 && u.reampOut === 24, "USB audio: the reamp levels start at 0 dB");
  u = await ed.usbAudio(true, { reampIn: 30, reampOut: 12 });
  ok(u.on && u.rc === 0 && u.reampIn === 30 && u.reampOut === 12, "USB audio: REAMP IN +6 dB and REAMP OUT -12 dB set");
  u = await ed.usbAudio();
  ok(u.reampIn === 30 && u.reampOut === 12 && !u.reamp, "USB audio: the levels read back, reamp itself not changed");
  u = await ed.usbAudio(true, { reamp: true, reampIn: 99, reampOut: -5 });
  ok(u.reamp && u.reampIn === 36 && u.reampOut === 0, "USB audio: the editor clamps the levels to -24..+12 dB");
  u = await ed.usbAudio(true, { reampIn: 24, reampOut: 24 });
  ok(u.reampIn === 24 && u.reampOut === 24 && !u.reamp, "USB audio: back to 0 dB");
  u = await ed.usbAudio(false);
  ok(!u.on && u.rc === 0 && !(await ed.usbAudio()).on, "USB audio: switched off again");
  // RANKED-UPDATES 09 and 18: one flash write for a request that changes the USB setting and the levels; a failed write is not forgotten
  const erases = async () => +(await s.ask("#erases")).split(" ")[1];
  let e0 = await erases();
  await ed.usbAudio(false, { reampIn: 20, reampOut: 20 });
  const one = (await erases()) - e0;
  e0 = await erases();
  u = await ed.usbAudio(true, { reampIn: 28, reampOut: 28 });
  ok(u.on && u.rc === 0 && u.reampIn === 28 && (await erases()) - e0 === one && one > 0, `USB audio: USB and levels changed together are one flash write (${one} erases, as for one change)`);
  e0 = await erases();
  u = await ed.usbAudio(true, { reampIn: 28, reampOut: 28 });
  ok(u.rc === 0 && (await erases()) === e0, "USB audio: the same settings again write nothing");
  await s.ask("#failflash 1");
  u = await ed.usbAudio(true, { reampIn: 31, reampOut: 31 });
  ok(u.rc === 2 && u.reampIn === 31, "USB audio: a failed flash write answers rc 2 (the setting is live)");
  u = await ed.usbAudio(true, { reampIn: 31, reampOut: 31 });
  ok(u.rc === 0 && u.reampIn === 31, "USB audio: the identical retry writes again and now succeeds");
  e0 = await erases();
  u = await ed.usbAudio(true, { reampIn: 31, reampOut: 31 });
  ok(u.rc === 0 && (await erases()) === e0, "USB audio: and once saved, the same request writes nothing");
  await ed.usbAudio(true, { reampIn: 24, reampOut: 24 });
}

ok(list[20].name === "STAGED A" && list[21].name === "STAGED B" && list[20].saved && !list[4].saved, "power cycle: the saved slots are still there");
const savedValve = (await ed.slotGet(20)).preset;
ok(savedValve.valveOn && savedValve.valveDrive === 75 && savedValve.valveLevel === 33 && savedValve.on[comp] && savedValve.type[comp] === 1,
  "Valve and COMP survive a power cycle");
st = await ed.state();
ok(st.slot === 4, "power cycle: the pedal starts on the last slot SAVEd (imports do not move it)");
await s.end();

{ // protocol 31: the user's cabinet IRs: a WAV file made ready, and the pedal's slots
  const wav = (sr, ch, bits, f, n) => { const fl = bits === 32, b = new DataView(new ArrayBuffer(44 + n * ch * bits / 8)), t = (o, s) => [...s].forEach((c, i) => b.setUint8(o + i, c.charCodeAt(0)));
    t(0, "RIFF"); b.setUint32(4, b.byteLength - 8, true); t(8, "WAVEfmt "); b.setUint32(16, 16, true); b.setUint16(20, fl ? 3 : 1, true); b.setUint16(22, ch, true); b.setUint32(24, sr, true); b.setUint32(28, sr * ch * bits / 8, true);
    b.setUint16(32, ch * bits / 8, true); b.setUint16(34, bits, true); t(36, "data"); b.setUint32(40, n * ch * bits / 8, true);
    for (let i = 0; i < n; i++) for (let c = 0; c < ch; c++) { const o = 44 + (i * ch + c) * bits / 8, v = c ? 0 : f(i / sr); if (fl) b.setFloat32(o, v, true); else if (bits === 16) b.setInt16(o, Math.round(v * 32767), true); else { const q = Math.round(v * 8388607); b.setUint16(o, q & 0xFFFF, true); b.setInt8(o + 2, q >> 16); } }
    return b.buffer; };
  const tone = (t) => (t < 0.002 ? 0 : 0.8 * Math.exp(-(t - 0.002) * 400) * Math.cos(2 * Math.PI * 900 * (t - 0.002)));   // 2 ms of silence, then the sound
  const made = [[44100, 1, 16], [48000, 2, 24], [96000, 1, 32]].map(([sr, ch, bits]) => prepareIr(parseWav(wav(sr, ch, bits, tone, sr / 10))));
  const apart = (a, b) => { let e = 0, m = 0; for (let i = 0; i < 400; i++) { e += (a[i] - b[i]) ** 2; m += b[i] ** 2; } return 10 * Math.log10(e / m); };
  const sine = (sr) => Float32Array.from({ length: sr / 10 }, (_, i) => Math.sin(2 * Math.PI * 1000 * i / sr)), mid = (h) => h.slice(100, 500), rs = apart(mid(resample(sine(96000), 96000)), mid(resample(sine(44100), 44100)));
  ok(made.every((m) => m.h.length === IR_LEN && Math.abs(m.h[5]) > 0.5 && Math.abs(m.h[IR_LEN - 1]) < 1e-3) && apart(made[1].h, made[0].h) < -10 && rs < -60, `IR: WAV files of three kinds give the same cabinet, from the onset (48 kHz, its onset between two samples, ${apart(made[1].h, made[0].h).toFixed(0)} dB, resampler ${rs.toFixed(0)} dB)`);
  ok(/first 11.6 ms of 98, from 48 kHz, left side/.test(made[1].note), `IR: it says what was done (${made[1].note})`);
  const no = (buf) => { try { prepareIr(parseWav(buf)); return ""; } catch (e) { return e.message; } };
  ok(/not a WAV/.test(no(new ArrayBuffer(60))) && /silent/.test(no(wav(44100, 1, 16, () => 0, 100))) && /no data|empty/.test(no(wav(44100, 1, 16, tone, 0))), "IR: what is no WAV file, silent or empty is refused with the reason");
  const file = join(TMP, "ir.bin"); let p = sim(["--dump", file]); await p.ready;
  let e = new Editor(p.access); await e.connect(); e.cat = JSON.parse(JSON.stringify(cat));
  const refused = async (fn, re) => { try { await fn(); return false; } catch (x) { return re.test(x.message); } };
  const b = e.cat.blocks.findIndex((x) => x.label === "CAB"), t = e.cat.blocks[b].types.findIndex((x) => x.name === "USER IR"), names = () => e.cat.blocks[b].types[t].params[0].texts, good = packIr("MY 4x12", made[0].h);
  e.irTexts(await e.irList());
  ok(e.hasIr && t === 7 && names()[0] === "U1 EMPTY" && names()[100] === "U21 EMPTY" && names().includes("U10 EMPTY") && e.cat.blocks[b].types[t].params.map((x) => x.name).join() === "SLOT,LOW CUT,HIGH CUT,LEVEL", "IR: 21 empty slots, four settings");
  for (const s of [0, 2, 3, 6]) await e.irPut(s, packIr(`CAB ${s}`, made[0].h));
  await e.irPut(2, good); const l1 = await e.irList(); e.irTexts(l1);
  ok(l1.length === 21 && l1.slice(0, 7).map((x) => x.name).join() === "CAB 0,,MY 4X12,CAB 3,,,CAB 6" && names().includes("MY 4X12"), "IR: written to the slots, a second upload in the place of the first");
  ok(await refused(() => e.irPut(1, { header: good.header, data: good.data.map((x, i) => (i === 700 ? x ^ 1 : x)) }), /refused/) && !(await e.irList())[1].used, "IR: samples that do not match their check are refused, the slot stays empty");
  ok((await e.request(C.IR_WRITE, [2, 1, 0, ...pack7(good.data.subarray(112, 224))]))[1] === 1 && (await e.request(C.IR_ERASE, [21]))[1] === 1 && (await e.irList())[2].used, "IR: nothing is written over one that is there, or past the last slot");
  await e.irErase(3); for (let i = 0; i < 4; i++) await e.request(C.IR_WRITE, [4, i, 0, ...pack7(good.data.subarray(i * 112, (i + 1) * 112))]);   // the cable pulled here
  await p.end();
  const nor = readFileSync(file), at = (c) => (c < 3 ? 0xE5000 + c * 0x1000 : 0xEC000 + (c - 3) * 0x1000);
  ok([0, 1, 2, 3, 4, 5, 6].every((s) => nor.subarray(at(s) + 0xF00, at(s) + 0x1000).every((x) => x === 0xFF)), "IR: the end of each sector stays erased (an update looks there for its records)");
  p = sim(["--flash", file]); await p.ready; e = new Editor(p.access); await e.connect();
  ok((await e.irList()).slice(0, 7).map((x) => x.name).join() === "CAB 0,,MY 4X12,,,,CAB 6", "IR: there after a power cycle; the emptied slot and the cut upload are not");
  await p.end();
}

{ // protocol 27: the user's NAM captures, straight into the pedal's slots
  const file = join(TMP, "nam.bin"), nam = { b: cat.blocks.findIndex((b) => b.label === "AMP") };
  nam.t = cat.blocks[nam.b].types.findIndex((t) => t.name === "NAM");
  let p = sim(["--dump", file]); await p.ready;
  let e = new Editor(p.access); await e.connect(); e.cat = JSON.parse(JSON.stringify(cat));
  const refused = async (fn, re) => { try { await fn(); return false; } catch (x) { return re.test(x.message); } };
  const weights = Float32Array.from({ length: NW }, (_, i) => Math.sin(i) / 8), good = packModel("TEST AMP", weights, -3.5, 1), names = () => e.cat.blocks[nam.b].types[nam.t].params[0].texts;
  const l0 = await e.namList(); e.namTexts(l0);
  ok(e.hasNam && l0.models.length === 23 && l0.models.filter((x) => typeof x === "string").join() === "TWIN,AC15,JCM900,MARK IV" && l0.slots.length === 19 && l0.slots.every((x) => !x.used && !x.locked) && names()[2] === "TWIN" && names()[33] === "MARK IV" && names()[13] === "U12 EMPTY" && names()[100] === "U11 EMPTY" && names()[54] === "U1 EMPTY",
    "NAM: 4 models built in, where they were in MODEL; 19 empty slots");
  let last = 0; await e.namPut(2, good, (f) => { last = f; });
  const l1 = await e.namList(); e.namTexts(l1);
  ok(last === 1 && l1.slots.filter((x) => x.used).length === 1 && l1.slots[2].used && l1.slots[2].name === "TEST AMP" && l1.slots[2].timing === 1, "NAM: a capture sent, listed with its name and timing");
  ok(names().includes("TEST AMP") && !names().includes("U3 EMPTY") && names().includes("U4 EMPTY"), "NAM: MODEL shows its name");
  const badCrc = packModel("BAD", weights, 0, 1); badCrc.weights[100] ^= 1;
  ok(await refused(() => e.namPut(3, badCrc), /refused/) && !(await e.namList()).slots[3].used, "NAM: weights that do not match their check are refused, the slot stays empty");
  const nan = weights.slice(); nan[7] = NaN;
  ok(await refused(() => e.namPut(3, packModel("NAN", nan, 0, 1)), /refused/) && !(await e.namList()).slots[3].used, "NAM: a weight that is not a number is refused");
  ok(await refused(() => e.namPut(19, good), /refused/), "NAM: a slot that does not exist is refused");
  ok((await e.request(C.NAM_WRITE, [2, 1, 0, ...pack7(good.weights.subarray(112, 224))]))[1] === 1 && (await e.namList()).slots[2].used, "NAM: nothing is written over a capture that is there");
  await e.namPut(2, packModel("SECOND", weights, 0, 0));
  ok((await e.namList()).slots[2].name === "SECOND", "NAM: a new upload takes the place of the old one");
  await e.namPut(4, good); await e.namErase(4);
  ok(!(await e.namList()).slots[4].used, "NAM: a slot emptied");
  for (let i = 0; i < 20; i++) await e.request(C.NAM_WRITE, [5, i, 0, ...pack7(good.weights.subarray(i * 112, (i + 1) * 112))]);   // the cable pulled here
  ok((await p.dump()).split("|")[2] === "1", "NAM: only the pedal's own range was written");
  await p.end();
  p = sim([file]); await p.ready;
  e = new Editor(p.access); await e.connect();
  const l2 = await e.namList();
  ok(l2.slots[2].used && l2.slots[2].name === "SECOND" && l2.slots.filter((x) => x.used).length === 1, "NAM: power cycle: the capture is there, a cut upload left its slot empty");
  await p.end();

  // slots 12 to 19 lie where the official firmware keeps settings: one that holds something not ours is never touched
  const nor = readFileSync(file), foreign = (o, v) => { nor[o] = v; }; foreign(0xAA000 + 5000, 0x12); foreign(0xAC000 + 0x1FFF, 0x7F); writeFileSync(file, nor);
  p = sim(["--flash", file, "--dump", file]); await p.ready; e = new Editor(p.access); await e.connect(); e.cat = JSON.parse(JSON.stringify(cat));
  const l3 = await e.namList();
  ok(l3.slots.filter((x) => x.locked).map((x) => x.slot).join() === "11,12" && await refused(() => e.namPut(11, good), /cannot be used/) && await refused(() => e.namErase(12), /could not/), "NAM: a slot with something else in it is not available: not written, not erased");
  ok((await e.request(C.NAM_WRITE, [14, 1, 0, ...pack7(good.weights.subarray(112, 224))]))[1] === 1, "NAM: nor is a piece written where the first one has not been");
  await e.namPut(13, good); await e.namPut(14, good); await e.namErase(14); for (let i = 0; i < 20; i++) await e.request(C.NAM_WRITE, [15, i, 0, ...pack7(good.weights.subarray(i * 112, (i + 1) * 112))]);
  // an update from 0.27.0: the presets that played models built in then get them back
  const { OLD_MODELS } = await import("../docs/pxnamold.js"), { restoreModels } = await import("../docs/pxstore.js"), get = (f) => readFileSync(join(ROOT, "docs/nam", f), "utf8");
  const knob = (m) => Math.ceil((m + 0.5) * 101 / 23) - 1, st0 = await e.state();
  for (const [k, m] of [[20, 10], [21, 8], [22, 2], [23, 0]]) { const q = structuredClone(st0.preset); q.name = `NAM ${m}`; q.on[nam.b] = 1; q.type[nam.b] = nam.t; q.p[nam.b][0] = knob(m); ok(!(await e.slotPut(k, q, false)), `a preset on model ${m}`); }
  await e.commit();
  ok(JSON.stringify(await restoreModels(e, "0.28.0", undefined, get)) === '{"put":[],"lost":[],"moved":[]}', "NAM: an update from a version with four built in adds nothing");
  await e.select(22);                                 // (the pedal plays the one whose model's slot is locked)
  const others = JSON.stringify(await Promise.all([20, 21, 23].map((k) => e.slotGet(k))));
  const back = await restoreModels(e, "0.27.0", undefined, get), l4 = await e.namList();
  ok(back.put.join() === "SUPER 59,JVM OD2,5150" && !back.lost.length && l4.slots[0].name === "SUPER 59" && l4.slots[17].name === "5150" && l4.slots[15].name === "JVM OD2" && l4.slots[13].name === "TEST AMP" && l4.slots.filter((x) => x.used).length === 5, `NAM: an update from 0.27.0: the models the presets play go into the slots of their places (${JSON.stringify(back)})`);
  const s22 = (await e.slotGet(22)).preset, now = await e.state();
  ok(JSON.stringify(back.moved) === '[{"name":"SUPER 59","slot":0,"presets":[22]}]' && l4.models[Math.floor(s22.p[nam.b][0] * 23 / 101)] === 0 && s22.name === "NAM 2" && now.slot === 22 && now.preset.p[nam.b][0] === s22.p[nam.b][0]
    && JSON.stringify(await Promise.all([20, 21, 23].map((k) => e.slotGet(k)))) === others, "NAM: a model whose own slot is locked goes into a free one; its preset is set to that, also as it plays now; the others are untouched");
  const { followSlot, knobOf } = await import("../docs/pxnamold.js"), { sceneSizes, otherSounds } = await import("../docs/pxscene.js"), nb = st0.preset.p.length, np = st0.preset.p[0].length;
  {
    const q = structuredClone(st0.preset), d = new Array(sceneSizes(nb, np).four).fill(0), o = otherSounds(d, nb, np), at = { b: nam.b, t: nam.t }, set = (i, t, v) => { d[o[i].types + nam.b] = t; d[o[i].at + 2 + nam.b * np] = v; };
    d[0] = 9; q.type[nam.b] = nam.t; q.p[nam.b][0] = knob(0); set(0, 127, knob(2)); set(1, 0, knob(2)); set(2, nam.t, knob(2)); q.sceneData = d;
    const got = followSlot(q, at, l4.models, 11, 0), v = (x, i) => x.sceneData[o[i].at + 2 + nam.b * np], k0 = knobOf(l4.models, 0);
    ok(got.p[nam.b][0] === knob(0) && v(got, 0) === k0 && v(got, 1) === knob(2) && v(got, 2) === k0 && v(q, 0) === knob(2) && l4.models[Math.floor(k0 * 23 / 101)] === 0, "NAM: in other scenes too, but not in one that plays another amp type");
    ok(followSlot(got, at, l4.models, 11, 0) === null, "NAM: and a preset that does not play the slot is left alone");
  }
  ok((await restoreModels(e, "0.27.0", undefined, get)).put.length === 0 && OLD_MODELS.length === 8, "NAM: once");
  ok((await p.dump()).split("|")[2] === "1", "NAM: only the pedal's own ranges were written");
  await p.end();
  const after = readFileSync(file);
  ok(nor.subarray(0xAA000, 0xAE000).equals(after.subarray(0xAA000, 0xAE000)), "NAM: what was there is there still, to the byte");
  p = sim(["--flash", file]); await p.ready; e = new Editor(p.access); await e.connect();
  const l5 = await e.namList();
  ok(l5.slots.filter((x) => x.locked).map((x) => x.slot).join() === "11,12" && l5.slots.filter((x) => x.used).map((x) => x.slot).join() === "0,2,13,15,17", "NAM: after a power cycle the emptied slot and the others are still ours");
  await p.end();
}

{ // protocol 28: a frozen amp's numbers: on the pedal, in a preset file, in a backup, on another pedal
  const { packEntry, madeFrom, withFrozen, placeFrozen, entryOf } = await import("../docs/pxfrozen.js"), { restoreStore } = await import("../docs/pxstore.js");
  const amp = cat.blocks.findIndex((b) => b.label === "AMP"), FZ = cat.blocks[amp].types.findIndex((t) => t.name === "FROZEN"), drv = cat.blocks.findIndex((b) => b.label === "DRV");
  const refused = async (fn, re) => { try { await fn(); return false; } catch (x) { return re.test(x.message); } };
  const made = { valve: [70, 24], blocks: [{ b: drv, type: 6, p: [10, 20, 30, 40, 50] }, { b: amp, type: 8, p: [33, 50, 50, 50, 50] }] };
  const entry = (n) => packEntry([3 + n % 2, ...Array.from({ length: 35 }, (_, i) => n + i / 8)], made), eqb = (a, b) => !!a && !!b && a.length === b.length && a.every((v, i) => v === b[i]);
  const connect = async (args = []) => { const p = sim(args); await p.ready; const e = new Editor(p.access); await e.connect(); e.cat = await e.catalog(); return { p, e }; };
  const file = join(TMP, "frozen.bin"), A = await connect(["--dump", file]), e = A.e;
  ok(e.hasFrozen && FZ === 9 && cat.blocks[amp].types[FZ].params.length === 4 && JSON.stringify(madeFrom(entry(1))) === JSON.stringify(made), "FROZEN: the tenth amp, four settings; an entry says what it was made from");
  const x = await e.frozenPut(entry(1)), y = await e.frozenPut(entry(2)), again = await e.frozenPut(entry(1));
  e._frozen.clear();                                    // (read from the pedal again)
  ok(x !== y && again === x && eqb(await e.frozenGet(x), entry(1)) && eqb(await e.frozenGet(y), entry(2)) && await e.frozenGet(59) === null, "FROZEN: numbers written, read back, the same ones kept once");
  const nan = entry(3); nan.set([0, 0, 0xC0, 0x7F], 8);
  ok(await refused(() => e.frozenPut(nan), /refused/), "FROZEN: a number that is none is refused");
  // a preset with scenes: A plays one, B the other, C another amp
  await e.setType(amp, FZ);
  ok((await e.state()).preset.p[amp][4] === 100, "FROZEN: chosen without numbers, it has none");
  await e.setParam(amp, 4, x); await e.setOn(amp, 1); await e.name("ICE"); await e.scene(1, 1);
  await e.scene(2, 1); await e.setParam(amp, 4, y); await e.scene(2, 2); await e.setType(amp, 3); await e.scene(2, 0);
  await e.save(7);
  const g = await e.slotGet(7), f = await withFrozen(e, g.preset, cat);
  ok(f.frozen?.length === 2 && eqb(entryOf(f.frozen[0]), entry(1)) && eqb(entryOf(f.frozen[1]), entry(2)) && f.preset.p[amp][4] === 0 && g.preset.p[amp][4] === x && sceneSounds(f.preset)[1].p[amp][4] === 1 &&
    sceneSounds(f.preset)[2].type[amp] === 3, "FROZEN: a file has the numbers of the patch and its scenes, and counts them");
  const back = await placeFrozen(e, f.preset, f.frozen, cat);
  ok(JSON.stringify(back.p) === JSON.stringify(g.preset.p) && JSON.stringify(back.sceneData) === JSON.stringify(g.preset.sceneData), "FROZEN: read back on the same pedal: the same ids");
  ok((await placeFrozen(e, f.preset, [], cat)).p[amp][4] === 100, "FROZEN: a file without the numbers: none, not another patch's");
  const backup = JSON.parse(JSON.stringify(backupFile(await readStore(e))));
  ok(parsePresetFile(JSON.stringify(backup), cat).length === 1 && await refused(async () => parsePresetFile(JSON.stringify({ ...backup, presets: [{ ...backup.presets[0], frozen: ["AAAA"] }] }), cat), /frozen/), "FROZEN: a backup with them is a good file; a damaged one is not");
  ok((await A.p.dump()).split("|")[2] === "1", "FROZEN: only the pedal's own range was written");
  await A.p.end();
  // another pedal, which has other frozen amps under these ids
  const B = await connect(), o = B.e;
  await o.frozenPut(entry(9)); await o.frozenPut(entry(10)); await o.frozenPut(entry(11));
  const r = await restoreStore(o, backup), h = (await o.slotGet(7)).preset, s2 = sceneSounds(h);
  ok(r.written === 1 && !r.failed.length && eqb(await o.frozenGet(h.p[amp][4]), entry(1)) && eqb(await o.frozenGet(s2[1].p[amp][4]), entry(2)) && h.p[amp][4] !== x, "FROZEN: the backup on another pedal: its patch and its scene play their own numbers");
  let found = 0; const r2 = await restoreStore(o, backup, () => {}, () => { found++; });
  ok(r2.written === 0 && !r2.failed.length && !found, "FROZEN: restored again: nothing to write");
  await B.p.end();
  const c = await connect([file]), k = (await c.e.slotGet(7)).preset;
  ok(eqb(await c.e.frozenGet(k.p[amp][4]), entry(1)), "FROZEN: power cycle: the patch has its numbers");
  await c.p.end();
}

// G13: an answer that comes after the request was sent again must not be taken for the next one's (every name after it was one off, and the editor remembered them)
{
  const str = (t) => [...t].map((c) => c.charCodeAt(0)).concat(0), run = async (slowCmd, slow) => {
    let n = 0, value = 0;
    const input = { name: "OpenPocket", state: "connected", open: async () => { }, onmidimessage: null }, output = { name: "OpenPocket", open: async () => { }, send(m) {
      const c = m[4], a = m.slice(5, -1);
      const r = c === C.INFO ? [31, ...str("0.27.0"), ...str("BlackBox_0.27.0"), 2, 5, 52, 13] : c === C.CAT_BLOCK ? [a[0], ...str("B" + a[0]), ...str("N" + a[0]), 4, 0, 0, 0] :
        c === C.CAT_TYPE ? [a[0], a[1], ...str(`T${a[0]}${a[1]}`), 1, 1, ...str("K")] : c === C.TEXTS ? [...a, ...Array.from({ length: 101 }, () => str(`V${a[0]}${a[1]}`)).flat()] : c === C.SET ? [...a] : null;
      if (r) setTimeout(() => input.onmidimessage?.({ data: Uint8Array.from([0xF0, 0x7D, 0x4F, 0x50, c, ...r, 0xF7]) }), c === slowCmd && ++n === 2 ? slow : 40);
    } };
    const e = new Editor({ inputs: new Map([[1, input]]), outputs: new Map([[1, output]]) }, { timeout: 200, infoTimeout: 200 });
    await e.connect();
    if (slowCmd === C.SET) { for (let k = 0; k < 4; k++) value += (await e.setParam(0, k, 10 + k)) === 10 + k; return value === 4; }
    e.info.identity += `-${slowCmd}-${slow}`;             // (a catalogue of its own in the cache)
    return (await e.catalog()).blocks.every((b, i) => b.types.every((t, j) => t.name === `T${i}${j}` && t.params[0].texts[0] === `V${i}${j}`)) && (await e.catalog()).blocks[1].types[3].name === "T13";
  };
  const all = await Promise.all([C.CAT_TYPE, C.TEXTS, C.SET].flatMap((c) => [265, 275, 285].map((d) => run(c, d))));
  ok(all.every(Boolean), "a late answer is not taken for the next request's (names, texts, SET)");
}
// G16: after an update the installer links the editor and the notes, also for a version X.Y.Z
{
  const lines = readFileSync(new URL("../docs/install.html", import.meta.url), "utf8").match(/const build = !resultMessage[\s\S]*?const v = [^;]*;/)[0], v = new Function("res", "resultMessage", `${lines} return v;`);
  ok(v("BlackBox_0.27.0") === "0.27.0" && v("PocketX_1015") === 115 && v("BlackBox_021") === null && v("PocketX_0.27.0", "x") === null, "installer: the version a finished update names");
}

console.log(failed ? `\n${failed} FAILED` : "\nall editor tests passed");
process.exit(failed ? 1 : 0);

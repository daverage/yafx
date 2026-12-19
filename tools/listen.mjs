// SPDX-License-Identifier: GPL-3.0-only
// A listening session for RANKED-UPDATES 26A, on the pedal: each case plays a clip through the pedal with the effect OFF, then ON, and the Mac says
// the case's name first. Your ears are the measurement: write down the ones that sound louder, quieter or jumpy.
//   node tools/listen.mjs [--list] [--only TEXT] [--clip chords|chug|lead|arpeggio|dry] [--pause SEC]
// Needs USB AUDIO on in the pedal and the web editor closed. The pedal's patch is put back at the end (nothing is saved).
import { execFile, spawnSync } from "node:child_process";
import { promisify } from "node:util";
import { writeFileSync, mkdirSync } from "node:fs";
import { fileURLToPath } from "node:url";
const run = promisify(execFile);
const arg = (n, d) => { const i = process.argv.indexOf(n); return i < 0 ? d : process.argv[i + 1]; };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
globalThis.localStorage ??= { getItem: () => null, setItem: () => {} };
const { Editor, clonePreset } = await import("../docs/pxedit.js");
const { nodeMidiAccess } = await import("./midi-node.mjs");
const ed = new Editor(nodeMidiAccess((await import("@julusian/midi")).default));
if (!await ed.connect()) { console.error("no pedal (close the web editor)"); process.exit(2); }
const cat = await ed.catalog();
const find = (label, name) => { for (const [b, B] of cat.blocks.entries()) if (B.label === label) for (const [t, T] of B.types.entries()) if (T.name === name) return { b, t, T }; throw new Error("no " + label + ":" + name); };
const clips = { chords: "assets/loops/chords.wav", chug: "assets/loops/chug.wav", lead: "assets/loops/lead.wav", arpeggio: "assets/loops/arpeggio.wav", dry: "assets/My Sounds/Dry.wav" };
// the cases: [title, block label, type, setting k (or null), text of the value to choose, clip]
const cases = [];
const add = (title, label, type, clip, k = null, text = null, extra = {}) => cases.push({ title, label, type, clip, k, text, ...extra });   // extra: sets [[k, value]...] (settings 0..100), peak (dB: the clip's level, default -6)
add("Slow Swell", "DYN", "SLOW SWELL", "chords");
add("Slow Swell on lead", "DYN", "SLOW SWELL", "lead");
{ const { T } = find("SYN", "ENSEMBLE"); const seen = new Set(); for (let v = 0; v <= 100; v++) { const s = T.params[0].texts[v]; if (!seen.has(s)) { seen.add(s); add("Ensemble " + s, "SYN", "ENSEMBLE", "chords", 0, s); } } }
{ const { T } = find("SYN", "CHOIR"); const seen = new Set(); for (let v = 0; v <= 100; v++) { const s = T.params[0].texts[v]; if (!seen.has(s) && !s.includes("-")) { seen.add(s); add("Choir " + s, "SYN", "CHOIR", "chords", 0, s); } } }
add("Smart Harmony", "PIT", "SMART HARMONY", "lead");
add("Poly Octave", "PIT", "POLY OCTAVE", "lead");
add("Smart Harmony on chords", "PIT", "SMART HARMONY", "chords");
add("Poly Octave on chords", "PIT", "POLY OCTAVE", "chords");
add("Lowest Octave on chug", "PIT", "LOWEST OCTAVE HQ", "chug");
add("Lowest Octave on your dry file", "PIT", "LOWEST OCTAVE HQ", "dry");
add("Acoustic Sim", "SFX", "ACOUSTIC SIM", "chords");
add("Hammond", "SYN", "HAMMOND", "chords");
add("Maximizer", "BST", "MAXIMIZER", "chords");
add("Signature", "BST", "SIGNATURE", "chords");
// 0.19 (tickets 36 to 40)
for (const [i, n] of ["Jimmy", "Blues", "Rock", "Gospel"].entries()) add("Hammond " + n + " (its own percussion)", "SYN", "HAMMOND", "chords", null, null, { sets: [[0, i * 25 + 12]] });
add("Hammond with RELEASE long", "SYN", "HAMMOND", "chords", null, null, { sets: [[1, 60]] });
add("Flute at TONE 100: the breath", "SYN", "MONO SYNTH", "lead", null, null, { sets: [[0, 90], [1, 100]] });
add("Flute at TONE 50", "SYN", "MONO SYNTH", "lead", null, null, { sets: [[0, 90], [1, 50]] });
add("Fuzz Face TONE 100", "DRV", "FUZZ FACE", "chords", null, null, { sets: [[0, 100], [2, 100]] });
add("Fuzz Face TONE 40", "DRV", "FUZZ FACE", "chords", null, null, { sets: [[0, 100], [2, 40]] });
add("Fuzz Face, guitar volume at 40 percent (-8 dB)", "DRV", "FUZZ FACE", "chords", null, null, { sets: [[0, 100], [2, 100]], peak: -14 });
add("Fuzz Face, guitar volume at 10 percent (-20 dB)", "DRV", "FUZZ FACE", "chords", null, null, { sets: [[0, 100], [2, 100]], peak: -26 });
add("Poly Oct Fuzz TONE 100", "DRV", "POLY OCT FUZZ", "lead", null, null, { sets: [[2, 80], [3, 100]] });
add("Poly Oct Fuzz TONE 30", "DRV", "POLY OCT FUZZ", "lead", null, null, { sets: [[2, 80], [3, 30]] });
add("Poly Oct Fuzz, guitar volume at 20 percent (-14 dB)", "DRV", "POLY OCT FUZZ", "lead", null, null, { sets: [[2, 80], [3, 100]], peak: -20 });
add("Poly Oct Fuzz, guitar volume at 10 percent (-20 dB)", "DRV", "POLY OCT FUZZ", "lead", null, null, { sets: [[2, 80], [3, 100]], peak: -26 });
const only = arg("--only", "").toLowerCase(), force = arg("--clip", null), pause = Number(arg("--pause", 1.2)) * 1000;
const list = cases.filter((c) => c.title.toLowerCase().includes(only));
if (process.argv.includes("--list")) { list.forEach((c, i) => console.log(String(i + 1).padStart(2), c.title.padEnd(34), force || c.clip)); process.exit(0); }
const was = await ed.state(), patch = was.dirty ? await ed.patchWithScenes() : null;
if (was.scenes?.start) { console.error("the pedal's preset has scenes on: choose one without them first"); process.exit(2); }
const us = await ed.usbAudio(); if (!us.on) { console.error("USB AUDIO is off in the pedal"); process.exit(2); }
const play = (file, peak = -6) => run("python3", [fileURLToPath(new URL("./reamp/play.py", import.meta.url)), file, "--peak-db", String(peak)], { cwd: fileURLToPath(new URL("..", import.meta.url)) });
const say = (t) => { spawnSync("say", ["-r", "190", t]); };
const guide = [];
try {
  await ed.usbAudio(true, { reamp: true });
  const base = clonePreset(was.preset); base.on = base.on.map(() => 0); base.valveOn = false;
  if (await ed.put(base)) throw new Error("PUT refused");
  for (const [n, c] of list.entries()) {
    const { b, t, T } = find(c.label, c.type), file = clips[force || c.clip];
    await ed.setType(b, t); await ed.setOn(b, false);
    if (c.k !== null) { const v = T.params[c.k].texts.findIndex((s) => s === c.text); await ed.set(b, 0, c.k, v); }
    console.log(`${n + 1}/${list.length} ${c.title}: off, then on`); guide.push(`${n + 1}. ${c.title} (${force || c.clip})`);
    say(`${n + 1}. ${c.title}`); await sleep(400);
    for (const [k, v] of c.sets || []) await ed.set(b, 0, k, v);
    say("off"); await play(file, c.peak); await sleep(300);
    await ed.setOn(b, true); await sleep(600);
    say("on"); await play(file, c.peak); await ed.setOn(b, false); await sleep(pause);
  }
} catch (e) { console.error(e.stderr || e.message); process.exitCode = 1; }
finally {
  await ed.usbAudio(true).catch(() => {});
  await ed.select(was.slot); if (patch) await ed.put(patch, true);
  mkdirSync("build", { recursive: true }); writeFileSync("build/listen-guide.txt", guide.join("\n") + "\n");
  console.log("the pedal is back on slot " + (was.slot + 1));
  process.exit(process.exitCode ?? 0);
}

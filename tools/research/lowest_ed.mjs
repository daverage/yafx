// Research helper: set the pedal live to LOWEST OCTAVE HQ for reamp tests (info | set SHAPE | restore SLOT). Nothing is saved.

import { Editor, C } from "../../docs/pxedit.js";
import { nodeMidiAccess } from "../midi-node.mjs";
const midi = await import("@julusian/midi").then((m) => m.default || m);
const ed = new Editor(nodeMidiAccess(midi));
const info = await ed.connect(); if (!info) throw new Error("no pedal");
const mode = process.argv[2];
const cat = await ed.catalog();
const PIT = cat.blocks.findIndex((b) => b.label === "PIT" || b.name === "PIT");
if (mode === "info") { const st = await ed.state(); console.log(JSON.stringify({ info, usb: await ed.usbAudio(), slot: st.slot, pit: PIT, types: cat.blocks[PIT].types.map((t) => t.name), on: st.preset.on, type: st.preset.type })); }
if (mode === "set") {
  const s = Number(process.argv[3]);
  const st = await ed.state(); const nb = st.preset.on.length;
  const lt = cat.blocks[PIT].types.findIndex((t) => t.name === "LOWEST OCTAVE HQ");
  for (let b = 0; b < nb; b++) if (b !== PIT) await ed.setOn(b, false);
  await ed.setType(PIT, lt); await ed.setOn(PIT, true);
  const v = [0, 100, 0, 100, s]; for (let k = 0; k < 5; k++) await ed.setParam(PIT, k, v[k]);
  console.log("set LOWEST OCTAVE HQ", v.join(","));
}
if (mode === "restore") { const slot = Number(process.argv[3]); await ed.select(slot); console.log("selected slot", slot); }
process.exit(0);

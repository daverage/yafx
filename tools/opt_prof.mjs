// SPDX-License-Identifier: GPL-3.0-only
// Where the two-core bank spends its time (OPT work): needs a firmware built with -DOPT_PROF (a define at the top of firmware/openpocket.c; not in releases).
//   node tools/opt_prof.mjs "PIT:POLY OCTAVE" "SYN:HAMMOND"
// Prints, for each type playing alone with the guitar bed: the master core's and the helper's time in the two passes (B1: the bands' filters; B2: the voices), the wait at the join, in microseconds per call of 16 bank steps.
globalThis.localStorage ??= { getItem: () => null, setItem: () => {} };
import { Editor } from "../docs/pxedit.js";
import { nodeMidiAccess } from "./midi-node.mjs";
const midi = await import("@julusian/midi").then((m)=>m.default||m);
const ed = new Editor(nodeMidiAccess(midi)); await ed.connect();
const { startBed } = await import("./bed.mjs");
const sleep=(s)=>new Promise(r=>setTimeout(r,s*1000));
const cat=await ed.catalog(), was=await ed.state();
const stop=await startBed(ed);
const base=JSON.parse(JSON.stringify(was.preset)); base.on=base.on.map(()=>0); base.valveOn=false; base.patchVolume=0;
const names=process.argv.slice(2);
for (const nm of names){ const [bl,ty]=nm.split(":"); const b=cat.blocks.findIndex(x=>x.label===bl); const t=cat.blocks[b].types.findIndex(x=>x.name===ty);
  await ed.put(base); await ed.setType(b,t); await ed.setOn(b,true); await sleep(4);
  let acc=null,n=0; for(let i=0;i<10;i++){ await sleep(0.5); const p=await ed.ping(); if(!acc) acc=(p.profX||[]).map(()=>0); (p.profX||[]).forEach((v,k)=>acc[k]+=v); n++; var last=p; }
  console.log(nm.padEnd(22),"load",last.load,"prof",last.prof[b],"timing p50",last.timing&&last.timing.p50,"p99",last.timing&&last.timing.p99);
  console.log("   us: B1 master",(acc[3]/n).toFixed(1),"wait",(acc[4]/n).toFixed(1),"helper",(acc[5]/n).toFixed(1)," | B2 master",(acc[6]/n).toFixed(1),"wait",(acc[7]/n).toFixed(1),"helper",(acc[8]/n).toFixed(1),"| pass0start->end",(acc[9]/n).toFixed(1),"between",(acc[10]/n).toFixed(1),"m",acc[11]/n*10,"steps",acc[12]/n*10, "raw", (last.profX||[]).join(","));
}
await stop(); await ed.select(was.slot); process.exit(0);
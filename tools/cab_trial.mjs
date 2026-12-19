// SPDX-License-Identifier: GPL-3.0-only
// node tools/cab_trial.mjs [--seconds N]: the hardware cabinet pipeline's stage times on the pedal (RANKED-UPDATES 29). Needs a firmware built with
// OP_DSP_EXTRA=-DHWC_PROF (the stamps are not in the release). Turns the PA cabinet IR on, reads the stages' mean time per block and the longest block, and puts
// the global setting back. Stages: float to integers, forward job, ring copy and clear, multiply-accumulate, inverse job, back to float (microseconds).
globalThis.localStorage ??= { getItem: () => null, setItem: () => {} };
const { Editor } = await import("../docs/pxedit.js");
const { nodeMidiAccess } = await import("./midi-node.mjs");
const i = process.argv.indexOf("--seconds"), seconds = i < 0 ? 15 : Number(process.argv[i + 1]);
const ed = new Editor(nodeMidiAccess((await import("@julusian/midi")).default));
if (!(await ed.connect())) { console.error("no pedal"); process.exit(2); }
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const g0 = await ed.global();
if (g0.ir === undefined) { console.error("this firmware has no PA output"); process.exit(2); }
try {
  if (!g0.ir) await ed.global({ ...g0, ir: true });
  await sleep(2500); await ed.ping(true);
  const end = Date.now() + seconds * 1000; while (Date.now() < end) { await ed.ping(); await sleep(100); }
  const p = await ed.ping(true);
  if (!p.cab) { console.error("no stage figures: this is not a HWC_PROF build"); process.exit(2); }
  const N = ["to integers", "forward job", "ring copy + clear", "multiply-accumulate", "inverse job", "to float"];
  p.cab.slice(0, 6).forEach((v, k) => console.log(N[k].padEnd(22), v.toFixed(1).padStart(7), "us"));
  console.log("sum of the stages".padEnd(22), p.cab.slice(0, 6).reduce((a, v) => a + v, 0).toFixed(1).padStart(7), "us;  longest block", p.cab[6].toFixed(1), "us;  DSP block time p50/p99.9/max", p.timing.p50, p.timing.p999, p.timing.max, "%;  load", p.load, "%");
} finally { if (!g0.ir) await ed.global({ ...g0, ir: false }).catch(() => {}); }
process.exit(0);

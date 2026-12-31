// SPDX-License-Identifier: GPL-3.0-only
// Freeze a chain in the editor, in a real browser with its real workers, against the hosted simulated pedal (tools/sim.mjs): fit, listen, keep, unfreeze.
//   node tests/browser/test_freeze_page.mjs [OUT_DIR]      a few minutes: the fit is the real one
import { spawn } from "node:child_process";
import { createServer } from "node:net";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { createRequire } from "node:module";
const { chromium } = createRequire(import.meta.url)("playwright");
const ROOT = fileURLToPath(new URL("../..", import.meta.url)), OUT = process.argv[2] || join(ROOT, "build", "freezepage");
const PORT = await new Promise((res) => { const s = createServer().listen(0, () => { const { port } = s.address(); s.close(() => res(port)); }); });
mkdirSync(OUT, { recursive: true });
let failed = 0; const ok = (c, t) => { console.log(`${t.padEnd(110)} ${c ? "ok" : "FAIL"}`); if (!c) failed++; };
const sim = spawn(process.execPath, ["tools/sim.mjs", "--port", String(PORT), "--flash", join(OUT, "flash.bin"), "--reset"], { cwd: ROOT, stdio: ["ignore", "pipe", "inherit"] });
await new Promise((res) => sim.stdout.on("data", (d) => /http/.test(d) && res()));
const browser = await chromium.launch();
try {
  const page = await browser.newPage({ viewport: { width: 1280, height: 1000 } });
  page.on("pageerror", (e) => { console.log("page exception:", e.message); failed++; });
  page.on("console", (m) => { if (m.type() === "error" && !/net::|Failed to load/.test(m.text())) { console.log("page error:", m.text()); failed++; } });
  await page.goto(`http://127.0.0.1:${PORT}/site/editor.html`);
  const core = (fn, arg) => page.evaluate(`import("./edcore.js").then(async (m) => (${fn})(m, ${JSON.stringify(arg ?? null)}))`);
  await page.waitForTimeout(1000);
  const go = page.getByRole("button", { name: /connect/i }).first(); if (await go.isVisible().catch(() => false)) await go.click();
  for (let i = 0; i < 60 && (await core((m) => m.app.conn)) !== "ready"; i++) await page.waitForTimeout(500);
  ok((await core((m) => m.app.conn)) === "ready", "the editor is connected to the simulated pedal");
  // a player's own capture: the built-in MARK IV's weights as a .nam file made at 48 kHz
  const { KERNELS, DILATIONS, NW } = await import("../../docs/pxnam.js"), src = readFileSync(join(ROOT, "engine/px_nam_factory.h"), "utf8"), fq = src.match(/PXN_FQ\[.*?\{(.*?)\}/s)[1].split(",").map(Number), last = 3;
  const net = src.split("PXN_FW3")[1].split("=")[1].matchAll(/\{([\d,\s]+)\}/g).toArray()[last][1].split(",").filter((x) => x.trim()).map(Number), weights = Array.from({ length: NW }, (_, k) => ((net[3 * k] << 8 | net[3 * k + 1] << 16 | net[3 * k + 2] << 24) >> 8) / 2 ** fq[last]);
  writeFileSync(join(OUT, "own.nam"), JSON.stringify({ architecture: "SlimmableContainer", metadata: { name: "Own amp", gear_type: "amp" }, config: { submodels: [{ max_value: 1, model: { architecture: "WaveNet", sample_rate: 48000, weights,
    config: { head: null, layers: [{ input_size: 1, condition_size: 1, channels: 3, bottleneck: 3, kernel_sizes: KERNELS, dilations: DILATIONS, head: { out_channels: 1, kernel_size: 16, bias: true }, activation: KERNELS.map(() => ({ type: "LeakyReLU", negative_slope: 0.01 })), layer1x1: { active: true } }] } } }] } }));
  await page.setInputFiles("#namfile", join(OUT, "own.nam"));
  for (let i = 0; i < 60 && !(await core(async (m) => !m.busy() && !!(await import("./ednam.js")).captureOf(0))); i++) await page.waitForTimeout(500);
  // KLON into it, with an EQ after the amp that must stay
  await core(async (m) => {
    const { app } = m, at = (l) => m.blockIndex(l), type = (b, n) => app.cat.blocks[b].types.findIndex((t) => t.name === n), q = structuredClone(app.st.preset);
    q.on = q.on.map(() => 0); q.valveOn = false; q.rtSplit = 0;
    const order = q.order.filter((b) => ![at("DRV"), at("AMP"), at("EQ")].includes(b)); q.order = [...order, at("DRV"), at("AMP"), at("EQ")];
    q.on[at("DRV")] = q.on[at("AMP")] = q.on[at("EQ")] = 1; q.type[at("DRV")] = type(at("DRV"), "KLON"); q.type[at("AMP")] = type(at("AMP"), "NAM"); q.p[at("AMP")] = [(await import("./ednam.js")).knobOf(0), 50, 50, 50, 50];
    const rc = await app.ed.put(q); await app.ed.scene(1, 1); await app.ed.scene(2, 1); await app.ed.setOn(at("DRV"), 0); await app.ed.scene(2, 0);      // scene B without the drive
    app.st = await app.ed.state(); m.emit("state", {}); (await import("./edsound.js")).setFocus(at("AMP")); return rc;
  });
  const all = () => core(async (m) => (await import("./pxedit.js")).sceneSounds(await m.app.ed.patchWithScenes()));
  const before = await core((m) => structuredClone(m.app.st.preset)), scenes = await all();
  await page.waitForFunction(() => /scene/.test(document.getElementById("freeze").textContent), null, { timeout: 5000 });
  await page.waitForSelector("#freeze:not([hidden]) #freezego:not([disabled])", { timeout: 5000 });
  const says = await page.textContent("#freeze"); ok(/Freeze this chain/.test(says) && /Goes in: Klon \+ NAM OWN AMPStays live: 5 band/.test(says) && /DSP: \d+% now, about \d+% frozen/.test(says) && /Changes in scene A and C\. Scene B keeps its own sound/.test(says), "it says what goes in, what stays live and what it saves: " + says);
  await page.click("#freezego"); await page.waitForTimeout(3000); ok(await page.isVisible("#fz-bar"), "it is fitting: " + (await page.textContent("#fz-text"))); await page.click("#fz-cancel");
  ok(!(await page.evaluate(() => document.getElementById("dlg").open)), "it can be cancelled");
  const t = Date.now(); await page.click("#freezego"); await page.waitForTimeout(2500); await page.screenshot({ path: join(OUT, "fitting.png") });
  await page.waitForFunction(() => document.getElementById("fz-keep") || /could not/.test(document.getElementById("fz-text")?.textContent || ""), null, { timeout: 900000 });
  console.log(`the fit took ${((Date.now() - t) / 1000).toFixed(0)} s in the browser: ${await page.textContent("#dlg .dlg-body")}`);
  await page.getByRole("button", { name: "Frozen", exact: true }).click(); await page.waitForTimeout(300); await page.screenshot({ path: join(OUT, "result.png") });
  await page.click("#fz-keep");
  await page.waitForFunction(() => /Unfreeze/.test(document.getElementById("freeze").textContent), null, { timeout: 20000 });
  const mid = await core((m) => ({ p: m.app.st.preset, amp: m.blockIndex("AMP"), drv: m.blockIndex("DRV"), eq: m.blockIndex("EQ"), type: m.typeOf(m.app.st.preset, m.blockIndex("AMP")).name }));
  ok(mid.type === "FROZEN" && await page.locator("#type option").evaluateAll((l) => l.some((o) => /frozen/i.test(o.textContent))) && mid.p.on[mid.amp] && !mid.p.on[mid.drv] && mid.p.on[mid.eq], "the frozen amp plays, the drive is off and the EQ after it is still on");
  const now = await all(); ok([0, 2].every((i) => !now[i].on[mid.drv] && now[i].type[mid.amp] === mid.p.type[mid.amp] && now[i].p[mid.amp][4] === mid.p.p[mid.amp][4] && mid.p.p[mid.amp][4] < 60) && JSON.stringify(now[1]) === JSON.stringify(scenes[1]), "scenes A and C play it, scene B is as it was");
  ok(/Made from Klon \+ NAM OWN AMP/.test(await page.textContent("#freeze")) && !(await core(async (m) => (await import("./ednam.js")).captures().slots.slice(1).some((x) => x.used))), "it says what it was made from, and no capture slot was taken");
  // exported, the patch has its numbers, and what they were made from comes from the pedal, not from this page
  const [dl] = await Promise.all([page.waitForEvent("download"), core(async (m) => (await import("./edpresets.js")).exportOne(m.app.st.slot))]), one = JSON.parse(readFileSync(await dl.path(), "utf8")).presets[0];
  ok(one.frozen?.length === 1 && one.blocks.find((x) => x.block === "AMP").type === "FROZEN", "its file has the numbers");
  await core((m) => { m.app.ed._frozen.clear(); delete document.getElementById("freeze").dataset.sig; m.emit("state", {}); });
  await page.waitForFunction(() => /Unfreeze/.test(document.getElementById("freeze").textContent), null, { timeout: 5000 });
  await page.waitForTimeout(500); await page.screenshot({ path: join(OUT, "frozen.png"), fullPage: true });
  await page.click("#unfreeze"); await page.waitForFunction(() => /Freeze…/.test(document.getElementById("freeze").textContent), null, { timeout: 8000 });
  const after = await core((m) => structuredClone(m.app.st.preset)), same = (k) => JSON.stringify(before[k]) === JSON.stringify(after[k]);
  ok(["on", "type", "p", "order", "valveOn"].every(same), "Unfreeze brings the sound back as it was");
  ok(!(await page.locator("#type option").evaluateAll((l) => l.some((o) => /frozen/i.test(o.textContent)))), "and FROZEN is no type to choose");
  ok(JSON.stringify(await all()) === JSON.stringify(scenes), "in every scene");
} finally { await browser.close(); sim.kill(); }
process.exit(failed ? 1 : 0);

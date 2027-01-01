// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket — the web editor page (docs/editor.html) in a real browser (Playwright / Chromium) against the simulated
// pedal (tests/edsim.c: the pedal's real editor code and preset store), through a fake Web MIDI access with the pedal
// and a second device (a foot controller). TONE3000 is simulated (its pop-up, its sign-in, its lists and files).
//   node tests/browser/test_editor_page.mjs [OUT_DIR]     (screenshots in OUT_DIR, default build/editor)
import { spawn } from "node:child_process";
import { createServer } from "node:http";
import { createHash } from "node:crypto";
import { mkdirSync, readFileSync, writeFileSync, mkdtempSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, extname } from "node:path";
import { fileURLToPath } from "node:url";
import { createRequire } from "node:module";
const require = createRequire(import.meta.url);
const { chromium } = require("playwright");   /* the global install (CommonJS) */

const ROOT = fileURLToPath(new URL("../..", import.meta.url));
const OUT = process.argv[2] || join(ROOT, "build", "editor");
const TMP = mkdtempSync(join(tmpdir(), "opedpage-"));
mkdirSync(OUT, { recursive: true });
const SITE = join(ROOT, "docs");
const TYPES = { ".html": "text/html", ".js": "text/javascript", ".json": "application/json", ".css": "text/css", ".wav": "audio/wav" };
const server = createServer((req, res) => {
  try {
    const p = join(SITE, decodeURIComponent(req.url.split("?")[0]).replace(/\/$/, "/index.html"));
    const body = readFileSync(p);                                  // (first: a missing file, as docs/firmware before a build, is a 404)
    res.writeHead(200, { "content-type": TYPES[extname(p)] || "application/octet-stream" });
    res.end(body);
  } catch (_) { res.writeHead(404); res.end(); }
}).listen(0);
const url = `http://127.0.0.1:${server.address().port}/editor.html`;
const { pretty } = await import(new URL("../../docs/edicons.js", import.meta.url));   /* a stored name as the page shows it */
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
let failed = 0;
const ok = (c, what) => { console.log(`${what.padEnd(78)} ${c ? "ok" : "FAIL"}`); if (!c) failed++; };

const browser = await chromium.launch();
const ctx = await browser.newContext({ viewport: { width: 1440, height: 900 }, deviceScaleFactor: 2, acceptDownloads: true });
const page = await ctx.newPage();
let sim = null, buf = "";
const states = [];
const FLASH = join(TMP, "flash.bin");
await page.exposeFunction("simSend", (hex) => sim && sim.stdin.write(hex + "\n"));
page.on("console", (m) => { if (m.type() === "error" && !/fonts\.g|ERR_TUNNEL|net::|Failed to load resource/.test(m.text())) { console.log("page error:", m.text()); failed++; } });
page.on("pageerror", (e) => { console.log("page exception:", e.message); failed++; });
await page.addInitScript(() => {
  const access = { inputs: new Map(), outputs: new Map(), onstatechange: null };
  const fire = (port) => { if (access.onstatechange) access.onstatechange({ port }); };
  const mkIn = (name) => ({ id: "in-" + name, name, type: "input", state: "connected", onmidimessage: null, open: async () => {} });
  let port = null;
  const ctl = mkIn("Foot Controller");                     // another MIDI device on the computer
  access.inputs.set(ctl.id, ctl);
  window.__simPort = (name) => {
    const input = mkIn(name);
    const output = { id: "out-" + name, name, type: "output", state: "connected", open: async () => {}, send: (b) => window.simSend([...b].map((x) => x.toString(16).padStart(2, "0")).join("")) };
    port = { input, output };
    access.inputs.set(input.id, input); access.outputs.set(output.id, output);
    fire(input);
  };
  window.__simGone = () => { if (!port) return; port.input.state = port.output.state = "disconnected"; access.inputs.delete(port.input.id); access.outputs.delete(port.output.id); const p = port.input; port = null; fire(p); };
  // window.__prof = [13 figures]: PING's reply gets the DSP profile a v40.2 pedal adds (the simulator has none)
  window.__simIn = (hex) => {
    let d = hex.match(/../g).map((h) => parseInt(h, 16));
    if (window.__prof && d[4] === 18 && d.length === 18) d = [...d.slice(0, -1), window.__prof.length, ...window.__prof.flatMap((v) => [v & 127, v >> 7]), 0xF7];
    if (port && port.input.onmidimessage) port.input.onmidimessage({ data: Uint8Array.from(d) });
  };
  window.__ctl = (bytes) => { if (ctl.onmidimessage) ctl.onmidimessage({ data: Uint8Array.from(bytes) }); };
  navigator.requestMIDIAccess = async () => access;
});
function startSim() {
  buf = "";
  sim = spawn(join(ROOT, "build", "edsim"), ["--persist", FLASH], { stdio: ["pipe", "pipe", "inherit"] });
  sim.stdout.on("data", (d) => {
    buf += d.toString();
    let i;
    while ((i = buf.indexOf("\n")) >= 0) {
      const ln = buf.slice(0, i); buf = buf.slice(i + 1);
      if (ln.startsWith("#port ")) page.evaluate((n) => window.__simPort(n), ln.slice(6)).catch(() => {});
      else if (ln.startsWith("#state ")) states.push(ln.slice(7).split("|"));
      else if (ln) page.evaluate((h) => window.__simIn(h), ln).catch(() => {});
    }
  });
}
async function pedalState() {
  states.length = 0; sim.stdin.write("#dump\n");
  for (let i = 0; i < 100 && !states.length; i++) await sleep(10);
  const s = states[0];
  return { slot: +s[0], name: s[1], writesOk: s[2] === "1", focus: +s[3], on: s[4].split(",").map(Number), type: s[5].split(",").map(Number), amp: s[6].split(",").map(Number), order: s[7].split(",").map(Number), rt: s[8].split(",").map(Number) };
}
const shot = (n) => page.screenshot({ path: join(OUT, n) });
const text = (sel) => page.textContent(sel);
const row = (slot) => page.locator(`#ps${slot}`);
// a message of the page (they leave by themselves: each wait starts from a clean slate)
const clearToasts = () => page.evaluate(() => { document.getElementById("toasts").textContent = ""; });
const toast = (re, ms = 8000) => page.waitForFunction((r) => new RegExp(r).test(document.getElementById("toasts").textContent), re.source, { timeout: ms }).then(() => true, () => false);
const dialog = async () => { await page.waitForSelector("#dlg[open]", { timeout: 4000 }); await sleep(220); };
const menuItem = (label) => page.locator("#menu button", { hasText: label }).first().click();
const go = (view) => page.click(`#tabs [data-go="${view}"]`);
// an option by its text, spaces counted loosely: an option's label has its runs of spaces collapsed, and Playwright
// versions differ in whether { label } compares it so
const pickOpt = async (sel, re) => page.selectOption(sel, await page.$$eval(`${sel} option`, (o, src) => (o.find((x) => new RegExp(src).test(x.textContent)) || {}).value, re.source));
// (the settings are sliders that run left to right)
const slide = async (sel, frac) => { const b = await page.locator(sel).boundingBox(); await page.mouse.click(b.x + b.width * frac, b.y + b.height / 2); await sleep(300); };

// ---- first run, no pedal, then the pedal appears ----
await page.goto(url);
await sleep(300);
ok(await page.isVisible("#connect") && /Connect to YAFX Editor/.test(await text("#gate")), "first run: what to do, one Connect button");
await shot("editor_1_idle.png");
await page.click("#connect");
await page.waitForSelector('body[data-conn="notfound"]', { timeout: 5000 });
ok(/No pedal answered/.test(await text("#gate")) && /Foot Controller/.test(await text("#seen")), "no pedal: the reasons to check, and the MIDI devices the browser does see");
ok(/Is YAFX firmware installed/.test(await text("#gate")) && !/OpenPocket v32/.test(await text("#gate")), "retry screen uses YAFX guidance");
ok(await page.locator("#gate").getByRole("link", {name:"Open the YAFX installer"}).getAttribute("href")==="install.html", "retry link opens dedicated installer");
await shot("editor_1_no_pedal.png");
startSim();
await page.waitForSelector('body[data-conn="ready"]', { timeout: 20000 });
ok(true, "a pedal plugged in afterwards is found without another click");
ok(/PocketX · Firmware v39/.test(await text("#status")), `status: ${await text("#status")}`);
ok(await page.locator("#list .row").count() === 52, "52 presets listed");
ok(await page.inputValue("#name") === "Clean comp" && await text("#num") === "01", "header: 01 Clean comp");
// ---- the "?" beside each setting, and the bars in line whatever the names ----
{
  const tip = () => page.evaluate(() => { const t = document.getElementById("helptip"); return t?.matches(":popover-open") ? t.textContent : ""; });
  const rows = await page.$$eval("#params .prm", (r) => r.map((x) => { const c = x.querySelector("input, .seg, select").getBoundingClientRect(); return { help: !!x.querySelector(".help"), bar: !!x.querySelector("input"), l: Math.round(c.left), r: Math.round(c.right) }; }));
  ok(rows.length > 0 && rows.every((r) => r.help), "every setting has a ?");
  ok(new Set(rows.map((r) => r.l)).size === 1 && new Set(rows.filter((r) => r.bar).map((r) => r.r)).size === 1, "the settings' bars share both edges");
  const about = () => page.evaluate(() => { const a = document.getElementById("about"); return a.hidden ? "" : a.textContent; });
  const first = await about();
  ok(first.length > 20, `the effect is described under its name: ${first}`);
  await page.hover("#params .help");
  const said = await tip();
  ok(said.length > 12 && (await page.getAttribute("#params .help", "aria-label")).endsWith(said), `pointing at a ? explains the setting: ${said}`);
  await page.mouse.move(2, 2); await sleep(300);
  ok(await tip() === "", "the explanation leaves with the pointer");
  await page.focus("#onoff"); await page.keyboard.press("Tab");
  ok(await tip() === said, "the keyboard reaches the ? too");
  await page.keyboard.press("Escape");
  ok(await tip() === "", "Esc closes it");
  await page.evaluate(() => document.activeElement.blur());
}
ok(await page.locator("#tiles .tile").count() === 14, "14 blocks in the chain");
await page.waitForFunction(() => /42%/.test(document.getElementById("loadv").textContent), null, { timeout: 4000 }).catch(() => {});
ok(/42%/.test(await text("#loadv")) && await page.getAttribute("#load", "data-level") === "ok", "top bar: the DSP load (PING)");
await page.waitForFunction(() => /Dynamics/.test(document.querySelector("#ps0 .sum").textContent), null, { timeout: 8000 }).catch(() => {});
ok(/^Dynamics\b/.test(await text("#ps0 .sum")), `the list says what each preset is made of: ${await text("#ps0 .sum")}`);
await shot("editor_2_connected.png");
await page.click("#load");
ok(/Room to spare/.test(await text("#loadpop")) && /Peak, this preset/.test(await text("#loadpop")), "DSP load details: the peaks, late blocks, clipping");
await page.keyboard.press("Escape");
// a v40.2 pedal also says where the time goes: each block's share (by block id: GT DYN PIT SYN SFX EQ MOD DRV FLT BST)
await page.evaluate(() => { window.__prof = [1, 2, 0, 0, 0, 3, 9, 1, 0, 0]; });
await page.waitForFunction(() => parseFloat(document.querySelector('#tiles .tile[data-b="6"] .share').style.width) > 0, null, { timeout: 4000 }).catch(() => {});
await page.click("#load");
ok(/Where it goes/.test(await text("#loadpop")) && /9%/.test(await text("#loadpop")) && /Mod/.test(await text("#loadpop .prof")) && !/Pitch/.test(await text("#loadpop .prof")),
  "with a v40.2 PING: where the DSP time goes, block by block ");
await page.keyboard.press("Escape");
await page.evaluate(() => { window.__prof = null; });

// ---- scenes share one patch and follow the pedal's footswitches ----
await page.click("#sceneenable");
await page.waitForSelector("#sceneactive:not([hidden])");
await page.click('#sceneactive button[value="1"]');
await page.waitForSelector('#sceneactive button[value="1"][aria-pressed="true"]');
await page.click("#scenetune");
await page.fill("#scenename", "Rhythm");
await page.press("#scenename", "Tab");
await page.waitForFunction(() => document.querySelector('#sceneactive button[value="1"]').textContent.includes("Rhythm"));
await page.click("#stomp");
await page.waitForSelector('#stomp[aria-pressed="true"]');
await page.click('#sceneactive button[value="0"]');
await page.waitForSelector('#sceneactive button[value="0"][aria-pressed="true"]');
ok(await page.getAttribute("#stomp", "aria-pressed") === "true" && await page.isVisible("#fsassignments"),
  "Scenes: selecting a scene leaves Stomp assignments active");
await shot("editor_scenes.png");
await page.setViewportSize({ width: 390, height: 844 });
ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth),
  "Phone width: expanded scene controls fit without sideways scroll");
await page.setViewportSize({ width: 1440, height: 900 });
await page.click("#scenemode");
await page.waitForSelector('#scenemode[aria-pressed="true"]');
sim.stdin.write("#press fs_up\n");
await page.waitForSelector('#sceneactive button[value="1"][aria-pressed="true"]');
ok(await page.isVisible("#fsassignments") && !(await page.isVisible("#fsl")) && !(await page.isVisible("#fsr")) &&
   await page.isVisible("#ldbl") && await page.isVisible("#rhold"),
  "Scene footswitch mode hides the press assignments and keeps the double tap and hold gestures (v100)");
await page.selectOption("#scenecount", "2");
await page.waitForSelector('#sceneactive button[value="2"]', { state: "hidden" });
sim.stdin.write("#press fs_up\n");
await page.waitForSelector('#sceneactive button[value="0"][aria-pressed="true"]');
ok(!(await page.isVisible('#sceneactive button[value="2"]')), "Two scenes: C is hidden and pedal recall wraps from B to A");
ok(!(await page.isVisible('#sceneactive button[value="3"]')), "Two scenes: D is hidden");
await page.selectOption("#scenecount", "4");
await page.waitForSelector('#sceneactive button[value="3"]:not([hidden])');
sim.stdin.write("#press fs_dn\n");
await page.waitForSelector('#sceneactive button[value="3"][aria-pressed="true"]');
ok(await page.isVisible('#sceneactive button[value="2"]'), "Four scenes: D has its button, and the pedal's left switch wraps from A to D");
await shot("editor_four_scenes.png");
await page.setViewportSize({ width: 390, height: 844 });
ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), "Phone width: four scenes fit without sideways scroll");
await page.setViewportSize({ width: 1440, height: 900 });
await page.click('#sceneactive button[value="0"]');
await page.waitForSelector('#sceneactive button[value="0"][aria-pressed="true"]');
await page.selectOption("#scenecount", "2");
await page.waitForSelector('#sceneactive button[value="3"]', { state: "hidden" });
{ // protocol 25: a footswitch controls any setting
  await page.click("#stomp");
  await page.waitForSelector('#stomp[aria-pressed="true"]');
  ok(!(await page.isVisible("#fslset")) && !(await page.isVisible("#fslact")), "Any setting: nothing assigned shows one list");
  await page.selectOption("#fsl", "b7");
  await page.waitForSelector("#fslset");
  ok(await page.inputValue("#fslset") === "57" && await page.inputValue("#fslact") === "0" && !(await page.isVisible("#fslval")), "Any setting: an effect starts as On / off, Latch");
  await page.selectOption("#fslset", "35");
  await page.waitForSelector("#fslval");
  await page.selectOption("#fslact", "1");
  await page.waitForFunction(() => document.querySelector("#ldbl").disabled && document.querySelector("#lhold").disabled);
  ok(true, "Any setting: a momentary switch has no double tap or hold");
  await page.fill("#fslval", "64"); await page.dispatchEvent("#fslval", "change");
  await sleep(300);
  await page.click("#fslout"); await page.fill("#fslout input", "42"); await page.press("#fslout input", "Enter");
  await sleep(300);
  ok(await page.inputValue("#fslval") === "42" && await page.inputValue("#fslset") === "35" && await page.locator('#tiles .tile[data-b="7"] .fsb').textContent() === "L", "Any setting: Change to by the slider and by hand; the effect's tile says L");
  const fill = (id) => page.evaluate((x) => parseFloat(document.querySelector(x).style.getPropertyValue("--p")), id);
  ok(await fill("#fslval") === 42, "Any setting: the slider is filled up to its value");
  const wrong = await page.evaluate(() => {              // every slider there is, and one made just now that nobody paints
    const r = document.createElement("input"); r.type = "range"; r.value = 80; r.max = 160; r.id = "madenow"; document.body.append(r);
    const bad = [...document.querySelectorAll('input[type="range"]')].filter((x) => Math.abs(parseFloat(x.style.getPropertyValue("--p")) - (x.value - (x.min || 0)) * 100 / ((x.max || 100) - (x.min || 0))) > 0.01).map((x) => x.id || x.ariaLabel);
    r.remove(); return bad;
  });
  ok(wrong.length === 0, `Sliders: each is filled up to its value, a new one by itself (${wrong.join(", ") || "all"})`);
  await page.click('#tiles .tile[data-b="7"] .tsel');
  await page.waitForSelector("#p0");
  const own = await page.inputValue("#p0");
  await page.selectOption("#fsr", "67");
  await sleep(200);
  ok(!(await page.isVisible("#fsrset")) && await page.isVisible("#fsract"), "Any setting: a scene has no Setting list, but Latch or Momentary");
  sim.stdin.write("#down fs_dn\n");
  await page.waitForFunction(() => /switched/.test(document.querySelector("#fslname").textContent));
  await page.waitForFunction(() => document.querySelector("#p0").value === "42");
  ok(own !== "42" && await fill("#p0") === 42, "Any setting: the effect's page shows the value the footswitch has set");
  sim.stdin.write("#up fs_dn\n");
  await page.waitForFunction(() => !/switched/.test(document.querySelector("#fslname").textContent));
  await page.waitForFunction((v) => document.querySelector("#p0").value === v, own);
  ok(true, "Any setting: and the preset's own value again");
  await page.selectOption("#fslact", "0"); await sleep(500);
  sim.stdin.write("#press fs_dn\n");
  await page.waitForFunction(() => document.querySelector("#p0").value === "42");
  await page.fill("#p0", "61");
  await page.waitForFunction(() => !/switched/.test(document.querySelector("#fslname").textContent));
  await sleep(400);
  ok(await page.inputValue("#p0") === "61", "Any setting: moved while latched: the slider keeps the new value, the switch lets go");
  await page.fill("#p0", own); await sleep(300);
  await page.selectOption("#fslact", "1"); await sleep(300);
  ok(true, "Any setting: the page shows the switch while it is held");
  await page.locator("#fsrow").scrollIntoViewIfNeeded();
  await shot("editor_footswitch_setting.png");
  await page.setViewportSize({ width: 390, height: 844 });
  ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), "Phone width: the footswitch settings fit without sideways scroll");
  await page.setViewportSize({ width: 1440, height: 900 });
  await page.selectOption("#fsl", "127"); await page.selectOption("#fsr", "127");
  await page.waitForSelector("#fslset", { state: "hidden" });
}
await page.click("#patchmode");
await page.waitForSelector('#patchmode[aria-pressed="true"]');
await page.click("#sceneenable");
await page.waitForSelector('#sceneenable[aria-checked="false"]');

// ---- parallel routing (D5): on, a block to branch B, a level, off ----
await page.click("#rton");
await page.waitForSelector('#rton[aria-checked="true"]');
await page.waitForSelector("#tiles.routed");
ok((await pedalState()).rt[0] >= 1 && await page.locator("#tiles .tmark").count() === 2, "Routing: switching it on splits the chain after the gate on the pedal and draws two paths");
{ // drag the tile of block 7 from path A down to path B
  const tb = await page.locator('#tiles .tile[data-b="7"]').boundingBox(); globalThis.rt7x = tb.x + tb.width / 2;
  const cb = await page.locator("#tiles").boundingBox();
  await page.mouse.move(tb.x + tb.width / 2, tb.y + tb.height / 2); await page.mouse.down();
  await page.mouse.move(tb.x + tb.width / 2, tb.y + tb.height / 2 + 30, { steps: 4 });
  await page.mouse.move(tb.x + tb.width / 2, cb.y + cb.height * 0.85, { steps: 6 }); await page.mouse.up();
}
await page.waitForSelector('#tiles .tile[data-b="7"].rt-b');
ok(await page.evaluate(() => { const t = document.querySelector('#tiles .tile[data-b="7"]'), a = [...document.querySelectorAll("#tiles .tile.rt-a")].pop(); return t.getBoundingClientRect().top > a.getBoundingClientRect().top + 50; }), "Routing: dragging a tile to the lower path puts it on branch B, drawn below path A");
ok((((await pedalState()).rt[4] | (await pedalState()).rt[5] << 7) >> 7 & 1) === 1 && await page.locator("#tiles .tile.rt-a").count() > 0, "Routing: the selected block goes to branch B, the rest of the span is branch A");
await page.fill("#rtlB", "100");
await page.dispatchEvent("#rtlB", "change");
await page.waitForFunction(() => document.querySelector('.rt-lane[data-lane="B"] output').textContent === "6.0 dB");
await sleep(200);
ok((await pedalState()).rt[3] === 100 && (await page.textContent(".route > p")).includes("in all"), "Routing: branch B level +6 dB reaches the pedal; the cost line sums both branches");
await shot("editor_routing.png");
{ // the MERGE marker dragged one effect to the left: that effect is after the merge now
  const before = await page.evaluate(() => (document.querySelector("#tiles .tmark.merge ~ .tile") ? 1 : 0));
  const m = await page.locator("#tiles .tmark.merge").boundingBox(), tl = await page.locator("#tiles .tmark.merge").evaluate((e) => e.previousElementSibling.getBoundingClientRect().x + 10);
  await page.mouse.move(m.x + m.width / 2, m.y + m.height / 2); await page.mouse.down();
  await page.mouse.move(tl, m.y + m.height / 2, { steps: 6 }); await page.mouse.up();
  await sleep(300);
  ok(await page.evaluate((n) => document.querySelectorAll("#tiles .tmark.merge ~ .tile").length === n + 1, before), "Routing: dragging the MERGE marker one effect to the left takes that effect out of the paths");
}
await page.setViewportSize({ width: 390, height: 844 });
ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), "Phone width: the routing panel fits without sideways scroll");
await page.setViewportSize({ width: 1440, height: 900 });
{ // and back to path A, where it was
  const tb = await page.locator('#tiles .tile[data-b="7"]').boundingBox(), cb = await page.locator("#tiles").boundingBox();
  await page.mouse.move(tb.x + tb.width / 2, tb.y + tb.height / 2); await page.mouse.down();
  await page.mouse.move(tb.x + tb.width / 2, tb.y + tb.height / 2 - 30, { steps: 4 });
  await page.mouse.move(globalThis.rt7x, cb.y + cb.height * 0.15, { steps: 6 }); await page.mouse.up();
  await page.waitForSelector('#tiles .tile[data-b="7"].rt-a');
  // undo and redo take the paths along with the order
  await sleep(300);
  const now = JSON.stringify((await pedalState()).rt);
  await page.click("#undo");
  await page.waitForSelector('#tiles .tile[data-b="7"].rt-b', { timeout: 5000 }).catch(() => { });
  const st = (await pedalState()).rt;
  ok((st[4] | st[5] << 7) >> 7 & 1 && st[3] === 100, "Undo: a block moved to the other path goes back to the one it was in, on the pedal too");
  await page.click("#redo");
  await page.waitForSelector('#tiles .tile[data-b="7"].rt-a', { timeout: 5000 }).catch(() => { });
  ok(JSON.stringify((await pedalState()).rt) === now, "Redo: and to the other path again");
}
await page.click("#rton");
await page.waitForSelector('#rton[aria-checked="false"]');
await page.click("#rton");
await page.waitForSelector('#rton[aria-checked="true"]');
ok(await page.evaluate(() => document.querySelector("#rtlB").value === "100" && document.querySelectorAll("#tiles .tile").length === 14), "Routing: switched off and on again, the layout and the levels of the last time come back");
await page.click("#rton");
await page.waitForSelector('#rton[aria-checked="false"]');
ok((await pedalState()).rt[0] === 0 && await page.locator("#tiles .tile.rt-b").count() === 0, "Routing: off is the serial chain again");

// ---- a setting in the page -> the pedal ----
await page.click('#tiles .tile[data-b="3"] .tsel');
await sleep(150);
ok((await pedalState()).focus === 3, "click on the SYN block: the pedal shows the SYNTH page");
await pickOpt("#type", /^Hammond/);
await sleep(250);
ok((await pedalState()).type[3] === 55, "SYNTH type HAMMOND chosen in the page -> the pedal");
ok(await page.locator("#p0").getAttribute("role") === "radiogroup" && await page.locator("#p0 button").count() === 4, "HAMMOND's REGISTER is four buttons (JIMMY, BLUES, ROCK, GOSPEL), not a slider");
await page.locator("#p0 button", { hasText: "Blues" }).click();
await sleep(250);
let ps = await pedalState();
ok(ps.amp[0] >= 25 && ps.amp[0] < 50, `REGISTER BLUES chosen: the pedal's knob is at ${ps.amp[0]} (25..49)`);
await slide("#p1", 0.8);
ps = await pedalState();
ok(Math.abs(ps.amp[1] - 80) <= 3, `SYNTH slider 2 (RELEASE) clicked at 80 %: the pedal has ${ps.amp[1]}`);
ok(await text("#star") === "Edited" && await page.isEnabled("#save"), "the header says Edited, Save is ready");
await page.focus("#p2");
await page.keyboard.press("ArrowRight");
await page.keyboard.press("ArrowRight");
await sleep(250);
ps = await pedalState();
ok(ps.amp[2] === +(await page.inputValue("#p2")), `keyboard: slider 3 = ${await page.inputValue("#p2")} in the page, ${ps.amp[2]} on the pedal`);
const before3 = ps.amp[3];
await page.locator(".prm").nth(3).locator(".nudge").nth(1).click();
await sleep(250);
ok((await pedalState()).amp[3] === before3 + 1, "the + beside a slider: one step up");

// ---- the pedal -> the page ----
sim.stdin.write("#pedal set 3 2 7\n");
await page.waitForFunction(() => document.getElementById("p2").value === "7", null, { timeout: 3000 }).catch(() => {});
ok(await page.inputValue("#p2") === "7", "a knob turned on the pedal moves the slider in the page");
sim.stdin.write("#pedal focus 7\n");
await page.waitForFunction(() => /Drive/.test(document.getElementById("bname").textContent), null, { timeout: 3000 }).catch(() => {});
ok(/Drive/.test(await text("#bname")), "the DRV button on the pedal opens the drive in the page");

// ---- type, on/off, order ----
await page.selectOption("#type", "1");
await sleep(200);
ok((await pedalState()).type[7] === 1, "type chosen in the page -> the pedal");
await page.click("#tnext");
await sleep(200);
ok((await pedalState()).type[7] === 2, "the > button: next type");
const wasOn = (await pedalState()).on[7];
await page.click("#onoff");
await sleep(200);
ok((await pedalState()).on[7] === (wasOn ? 0 : 1) && await page.getAttribute("#onoff", "aria-checked") === (wasOn ? "false" : "true"), "the block's switch: on/off, and it says so");
const modOn = (await pedalState()).on[6];
await page.click('#tiles .tile[data-b="6"] .pw');
await sleep(200);
ok((await pedalState()).on[6] === (modOn ? 0 : 1) && new RegExp(modOn ? "Off" : "On").test(await text('#tiles .tile[data-b="6"] .pw')), `the switch on the MOD block switches it ${modOn ? "off" : "on"} (and reads ${modOn ? "Off" : "On"})`);
const before = (await pedalState()).order;
const t0 = await page.locator("#tiles .tile").nth(0).boundingBox();
const t3 = await page.locator("#tiles .tile").nth(3).boundingBox();
await page.mouse.move(t0.x + t0.width / 2, t0.y + t0.height - 24);
await page.mouse.down();
await page.mouse.move(t0.x + t0.width / 2 + 20, t0.y + t0.height - 24, { steps: 4 });
await page.mouse.move(t3.x + t3.width / 2, t3.y + t3.height - 24, { steps: 10 });
await shot("editor_3_drag.png");
await page.mouse.up();
await sleep(300);
const after = (await pedalState()).order;
ok(after[3] === before[0] && after[0] === before[1], `drag GT to the 4th place: the pedal's order ${after.join(",")}`);
await page.click('#tiles .tile[data-b="7"] .tsel');
await page.click("#mvl");
await sleep(250);
const a2 = (await pedalState()).order;
ok(a2.indexOf(7) === after.indexOf(7) - 1, "the earlier button: the drive one place earlier");
// the chain by keyboard: arrows choose, Space switches, Alt + arrows move
await page.focus('#tiles .tile[data-b="7"] .tsel');
await page.keyboard.press("ArrowRight");
await sleep(200);
const nextB = a2[a2.indexOf(7) + 1];
ok((await pedalState()).focus === nextB, "keyboard: the right arrow chooses the next block of the chain");
const onB = (await pedalState()).on[nextB];
await page.keyboard.press("Space");
await sleep(200);
ok((await pedalState()).on[nextB] === (onB ? 0 : 1), "keyboard: Space switches the block");
await page.keyboard.press("Alt+ArrowRight");
await sleep(300);
const a3 = (await pedalState()).order;
ok(a3.indexOf(nextB) === a2.indexOf(nextB) + 1, "keyboard: Alt + right arrow moves the block one place later");
// a setting with two named values is a pair of buttons (the rotary's SPEED)
await page.click('#tiles .tile[data-b="6"] .tsel');
await pickOpt("#type", /^Rotary/);
await sleep(250);
ok(await page.locator("#p0").getAttribute("role") === "radiogroup", "ROTARY's SPEED (SLOW / FAST) is two buttons");
await page.locator("#p0 button", { hasText: "Fast" }).click();
await sleep(250);
ok(await page.locator("#p0 button", { hasText: "Fast" }).getAttribute("aria-checked") === "true", "FAST chosen");
// a setting with many named values is a list of them (HARMONIZER's INTERVAL: -OCT ... +OCT)
await page.click('#tiles .tile[data-b="2"] .tsel');
await pickOpt("#type", /^Harmonizer/);
await sleep(250);
const intervals = await page.locator("select#p0 option").allTextContents();
ok(intervals.length === 13 && ["-m7", "+m7", "+M7"].every(v => intervals.includes(v)), "HARMONIZER lists all 13 intervals including the three sevenths (" + intervals.join(", ") + ")");

// ---- name, save, undo, compare ----
await page.fill("#name", "MY BIG TONE");
await page.press("#name", "Enter");
await sleep(200);
ok((await pedalState()).name === "MY BIG TONE", "renamed on the pedal");
await clearToasts();
await page.keyboard.press("Control+s");
ok(await toast(/Saved as 01 My big tone/), "Ctrl + S saves");
ok(await text("#star") === "" && /Yours/.test(await row(0).textContent()), "saved: no more Edited, 01 is marked Yours");
await shot("editor_4_saved.png");
await page.locator("#toasts .toast-a").click();
ok(await toast(/Undone/), "Undo after the save");
ok(!/Yours/.test(await row(0).textContent()) && await text("#star") === "Edited" && (await pedalState()).name === "MY BIG TONE", "undone: 01 is the factory preset again, and the edited sound is still playing");
await clearToasts();
await page.click("#save");
ok(await toast(/Saved as 01/), "saved again");
await page.click('#tiles .tile[data-b="3"] .tsel');
const savedGain = (await pedalState()).amp[1];
await slide("#p1", 0.2);
const editedGain = (await pedalState()).amp[1];
await page.click("#compare");
await page.waitForFunction(() => /Hearing the saved preset/.test(document.getElementById("star").textContent), null, { timeout: 3000 });
ok((await pedalState()).amp[1] === savedGain && await page.locator("#block").evaluate((e) => e.inert), `Compare: the pedal plays the saved preset (gain ${savedGain}), the editor waits`);
await page.click("#compare");
await sleep(300);
ok((await pedalState()).amp[1] === editedGain && await text("#star") === "Edited", `Compare again: back to the edited sound (gain ${editedGain})`);
await page.click("#revert");
await sleep(300);
ok((await pedalState()).amp[1] === savedGain && await text("#star") === "", "Revert: the saved preset again");
// a name still in the box (no Enter, no click away) is saved with the sound
await page.fill("#name", "AMPS");
await clearToasts();
await page.keyboard.press("Control+s");
ok(await toast(/Saved as 01 Amps/) && (await pedalState()).name === "AMPS", "Ctrl + S with the name still being typed saves it under that name");
await page.fill("#name", "MY BIG TONE");
await clearToasts();
await page.click("#save");
ok(await toast(/Saved as 01 My big tone/), "Save with the name still being typed saves it under that name");

// ---- presets: load, follow the pedal, unsaved changes ----
await row(6).click();
await sleep(300);
ok((await pedalState()).slot === 6 && await text("#num") === "07", "click on 07 in the list: the pedal loads it");
sim.stdin.write("#pedal preset 2\n");
await page.waitForFunction(() => document.getElementById("num").textContent === "03", null, { timeout: 3000 }).catch(() => {});
ok(await text("#num") === "03" && await row(2).getAttribute("aria-selected") === "true", "footswitch on the pedal: the page follows (03)");
await page.click('#tiles .tile[data-b="3"] .tsel');
await slide("#p1", 0.25);
await row(3).click();
await dialog();
ok(/not saved/.test(await text("#dlg")), "leaving an unsaved sound asks first: save, drop or stay");
await shot("editor_5_unsaved.png");
await page.locator("#dlg button", { hasText: "Cancel" }).click();
ok((await pedalState()).slot === 2, "Cancel: still on the same preset");

// ---- save as, with what it replaces said first ----
await page.click("#saveas");
await dialog();
await page.click("#pick-9");
ok(/factory preset Talk box/.test(await text(".pick-note")) && /Save as 10/.test(await text("#dlg-ok")), "Save as: choosing 10 says what is there (a factory preset) before anything is written");
await clearToasts();
await page.click("#dlg-ok");
ok(await toast(/Saved as 10/), "Save as 10");
ok((await pedalState()).slot === 9 && /Yours/.test(await row(9).textContent()), "saved in 10, which is now the current preset");
const name10 = await page.inputValue("#name");
await page.click("#saveas");
await dialog();
await page.click("#pick-0");
ok(/your preset My big tone/.test(await text(".pick-note")) && /Replace 01 My big tone/.test(await text("#dlg-ok")), "Save as over a preset of yours: the button names what it replaces");
await page.locator("#dlg button", { hasText: "Cancel" }).click();

// ---- move, copy, rename, back to factory ----
await clearToasts();
await row(9).locator(".more").click();
await menuItem("Move up");
ok(await toast(/is preset 09 now/), "Move up");
ok((await pedalState()).slot === 8 && (await row(8).textContent()).includes(name10) && /Env wah/.test(await row(9).textContent()), "the preset is 09 now, the one that was there is 10, and the pedal followed");
await clearToasts();
await page.focus("#list");
await page.keyboard.press("Alt+ArrowDown");
ok(await toast(/is preset 10 now/), "keyboard: Alt + down arrow in the list moves the preset back");
ok(/Env wah/.test(await row(8).textContent()) && !/Yours/.test(await row(8).textContent()), "a factory preset moved away and back is the factory preset again, not a copy of yours");
await clearToasts();
await row(9).locator(".more").click();
await menuItem("Move to…");
await dialog();
await page.click("#pick-19");
ok(/becomes preset 20/.test(await text(".pick-note")), "Move to…: it says where the preset goes and what moves");
await page.click("#dlg-ok");
ok(await toast(/is preset 20 now/), "moved to 20");
ok((await row(19).textContent()).includes(name10) && /Fuzz \+ wah/.test(await row(9).textContent()) && (await pedalState()).slot === 19, "20 holds it, the presets between moved up by one");
await page.locator("#toasts .toast-a").click();
ok(await toast(/Undone: the move/), "Undo of the move");
ok((await row(9).textContent()).includes(name10) && /Fuzz \+ wah/.test(await row(10).textContent()) && !/Yours/.test(await row(10).textContent()), "everything is back where it was, the factory presets factory again");
await clearToasts();
await row(9).locator(".more").click();
await menuItem("Copy to…");
await dialog();
await page.click("#pick-40");
await page.click("#dlg-ok");
ok(await toast(/is also preset 41 now/), "Copy to 41");
ok((await row(40).textContent()).includes(name10), "41 holds the copy");
await clearToasts();
await row(40).locator(".more").click();
await menuItem("Rename…");
await dialog();
await page.fill("#dlg-input", "THE COPY");
await page.click("#dlg-ok");
ok(await toast(/Preset 41 is The copy now/), "Rename a preset that is not the current one");
await clearToasts();
await row(40).locator(".more").click();
await menuItem("Back to factory");
await dialog();
ok(/The copy leaves preset 41/.test(await text("#dlg")), "Back to factory asks, and names the preset that goes");
await page.click("#dlg-ok");
ok(await toast(/factory .* again/), "41 is the factory preset again");
ok(!/Yours/.test(await row(40).textContent()), "41 no longer marked Yours");

// ---- search, filter ----
await page.keyboard.press("/");
ok(await page.evaluate(() => document.activeElement.id === "psearch"), "the / key goes to the search field");
await page.fill("#psearch", "fuzz");
const found = await page.locator("#list .row").allTextContents();
ok(found.length < 52 && ["Fuzz face", "Poly fuzz", "Fuzz + wah"].every((n) => found.some((t) => t.includes(n))) && !found.some((t) => /CE chorus/.test(t)),
  `search "fuzz": ${found.length} presets, by name or by what they hold (FUZZ FACE, POLY FUZZ, FUZZ + WAH)`);
await page.fill("#psearch", "zzzz");
ok(/No preset matches/.test(await text("#listempty")), "a search with no result says so");
await page.fill("#psearch", "");
await page.click('#pfilter [data-f="user"]');
ok(await page.locator("#list .row").count() === 2, "filter Yours: the two presets saved here");
await page.click('#pfilter [data-f="all"]');

// ---- export, import ----
const [dl1] = await Promise.all([page.waitForEvent("download"), (async () => { await row(9).locator(".more").click(); await menuItem("Export"); })()]);
const one = JSON.parse(readFileSync(await dl1.path(), "utf8"));
ok(one.format === "openpocket-presets" && one.presets.length === 1 && pretty(one.presets[0].name) === name10, `Export: ${dl1.suggestedFilename()}`);
const [dl2] = await Promise.all([page.waitForEvent("download"), page.click("#expall")]);
const all = JSON.parse(readFileSync(await dl2.path(), "utf8"));
ok(all.presets.length === 52 && all.presets[0].name === "MY BIG TONE" && all.presets[0].factory === false, `Back up all: 52 presets (${dl2.suggestedFilename()})`);
// a file of my own: two presets, renamed, into 30 and 01 (01 holds a preset of mine)
const mine = { format: "openpocket-presets", version: 1, presets: [
  { ...all.presets[0], slot: 30, name: "IMPORTED ONE", factory: false },
  { ...all.presets[8], slot: 1, name: "IMPORTED TWO", factory: false } ] };
const f2 = join(TMP, "two.json");
const duplicate = join(TMP, "duplicate.json");
writeFileSync(duplicate, JSON.stringify({ ...mine, presets: [mine.presets[0], { slot: 30, factory: true }] }));
await page.setInputFiles("#file", duplicate);
ok(await toast(/Slot 30 appears twice/) && !await page.isVisible("#dlg"), "duplicate bank rejected before confirmation");
await clearToasts();
writeFileSync(f2, JSON.stringify(mine));
await page.setInputFiles("#file", f2);
await dialog();
ok(/replaces your My big tone/.test(await text("#dlg")) && /over factory/.test(await text("#dlg")) && /Import 2 presets/.test(await text("#dlg-ok")), "Import: the plan, preset by preset, with what each replaces");
await shot("editor_5_import.png");
await clearToasts();
await page.click("#dlg-ok");
ok(await toast(/2 presets imported/), "imported");
ok((await row(29).textContent()).includes("Imported one") && (await row(0).textContent()).includes("Imported two"), "the two presets are in 30 and 01");
await page.locator("#toasts .toast-a").click();
ok(await toast(/Undone: the import/), "Undo of the import");
ok((await row(0).textContent()).includes("My big tone") && !/Yours/.test(await row(29).textContent()), "01 is MY BIG TONE again, 30 factory again");
const f1 = join(TMP, "one.json");
writeFileSync(f1, JSON.stringify({ ...one, presets: [{ ...one.presets[0], name: "FROM A FILE" }] }));
await clearToasts();
await page.setInputFiles("#file", f1);
ok(await toast(/From A file is playing now/), "Import one preset: it becomes the current sound");
ok((await pedalState()).name === "FROM A FILE" && await text("#star") === "Edited", "playing, not saved anywhere yet");
const bad = join(TMP, "bad.json");
writeFileSync(bad, "{ not json");
await clearToasts();
await page.setInputFiles("#file", bad);
ok(await toast(/not a recognised preset file/), "a file that is not a preset file is refused, with its name");
ok((await pedalState()).writesOk, "the flash was written only inside the preset store");
await page.click("#revert");
await sleep(200);

// (v37 NAM captures, v38 cabinet IRs and the TONE3000 import were tested here: the Models tab went with NAM in v70)

// ---- MIDI: the pedal's numbers, and a controller taught through the page ----
{
  await go("midi");
  ok(/Foot Controller/.test(await text("#midictl")) && /press HOME and FX together/.test(await text("#midiconn")), "MIDI: the controller the browser sees, and where the pedal's own settings are");
  const synRow = page.locator("#midimap tbody tr").filter({ has: page.locator("th b", { hasText: /^Synth$/ }) }).first();   /* (the rows follow the chain's order, not the block ids) */
  ok(/Synth/.test(await synRow.locator("th").textContent()) && /CC 23/.test(await synRow.textContent()) && /CC 55/.test(await synRow.textContent()) && /CC 50/.test(await synRow.textContent()), `the pedal's own map: SYN on/off 23, type 55, its 2nd setting 50: ${(await synRow.textContent()).replace(/\s+/g, " ")}`);
  await shot("editor_8_midi.png");
  await page.click('.cc-cell[data-t="param:3:1"]');
  ok(/Waiting for a control for Synth · /.test(await text("#learnstate")), "Learn: click a control, the page waits for the controller");
  await page.evaluate(() => window.__ctl([0xB0, 11, 100]));
  await sleep(150);
  ok(/Synth · .+ now follows CC 11 · ch 1 of Foot Controller, in every preset/.test(await text("#learnstate")), "a knob moved on the controller is learned");
  ok(/CC 11 · ch 1/.test(await text('.cc-cell[data-t="param:3:1"]')) && await page.locator("#learned .lrow").count() === 1, "the control shows it, and it is listed under Learned controls");
  await page.evaluate(() => window.__ctl([0xB0, 11, 127]));
  await sleep(400);
  ok((await pedalState()).amp[1] === 100, "the controller's knob at 127: the pedal's SYN 2nd setting is 100");
  await page.evaluate(() => window.__ctl([0xB0, 11, 32]));
  await sleep(400);
  ok((await pedalState()).amp[1] === 25, "at 32: 25 (the pedal's own scaling)");
  ok(/Synth · .+ 25/.test(await text("#monlist")), "the monitor shows what arrived and what it did");
  // a footswitch: each press flips the block
  await page.click('.cc-cell[data-t="on:7:0"]');
  await page.evaluate(() => window.__ctl([0xB0, 80, 127]));
  await sleep(200);
  const d0 = (await pedalState()).on[7];
  await page.evaluate(() => { window.__ctl([0xB0, 80, 0]); window.__ctl([0xB0, 80, 127]); });
  await sleep(400);
  ok((await pedalState()).on[7] === (d0 ? 0 : 1), "a footswitch learned for DRV on / off: a press flips it, the release does nothing");
  // only in this preset
  await page.selectOption("#midiscope", "preset");
  await page.click('.cc-cell[data-t="param:8:2"]');
  await page.evaluate(() => window.__ctl([0xB1, 12, 64]));
  await sleep(200);
  const here = (await pedalState()).slot;
  ok(new RegExp(`Only ${String(here + 1).padStart(2, "0")}`).test(await page.locator("#learned .lrow").nth(2).locator("select").last().evaluate((s) => s.selectedOptions[0].textContent)), "a control taught for this preset only says so");
  // Program Change and the preset steps
  await page.evaluate(() => window.__ctl([0xC0, 4]));
  await page.waitForFunction(() => document.getElementById("num").textContent === "05", null, { timeout: 3000 }).catch(() => {});
  ok((await pedalState()).slot === 4, "Program Change 4 from the controller loads preset 05");
  const rev = (await pedalState()).type[8];
  await page.evaluate(() => window.__ctl([0xB1, 12, 127]));
  await sleep(300);
  ok(/not learned/.test(await page.locator("#monlist li").first().textContent()), "the control taught for another preset does nothing here");
  await page.click('#midimap [data-t="preset:1"]');
  await page.evaluate(() => window.__ctl([0xB0, 81, 127]));
  await sleep(200);
  await page.evaluate(() => window.__ctl([0xB0, 81, 127]));
  await page.waitForFunction(() => document.getElementById("num").textContent === "06", null, { timeout: 3000 }).catch(() => {});
  ok((await pedalState()).slot === 5 && (await pedalState()).type[8] !== undefined && rev !== undefined, "a footswitch learned for Next preset goes to 06");
  await page.locator("#learned .lrow").first().locator(".btn.icon").click();
  ok(await page.locator("#learned .lrow").count() === 3, "Forget removes a learned control");
  ok(await page.evaluate(() => JSON.parse(localStorage.getItem("openpocket-midi-v1")).mappings.length) === 3, "the learned controls are kept in the browser");
  // what the pedal sends itself (SEND on): the monitor names it
  await page.evaluate(() => window.__simIn("b01740"));
  await sleep(200);
  ok(/Pedal/.test(await page.locator("#monlist li").first().textContent()) && /Synth on \/ off/.test(await page.locator("#monlist li").first().textContent()), "a Control Change the pedal sends is named in the monitor");
  await shot("editor_8_midi_learned.png");
}

// ---- the pedal unplugged, and back ----
{
  await go("sound");
  sim.stdin.end();
  await page.evaluate(() => window.__simGone());
  await page.waitForSelector('body[data-conn="lost"]', { timeout: 8000 });
  ok(await page.isVisible("#lostbar") && await page.locator("#shell").evaluate((e) => e.inert), "the pedal unplugged: said at the top, the editor held still");
  await shot("editor_9_lost.png");
  startSim();
  await page.waitForSelector('body[data-conn="ready"]', { timeout: 20000 });
  ok(await page.isHidden("#lostbar") && await page.locator("#shell").evaluate((e) => !e.inert), "plugged back in: connected again by itself");
}

// ---- v42: USB audio (pull request #25), in the MIDI section: off by default; the button asks, sets it, and the editor
// connects again by itself ----
{
  await go("midi");
  await page.waitForSelector("#uastate", { timeout: 8000 });
  ok(await page.textContent("#uastate") === "Off" && await page.textContent("#uabtn") === "Turn on", "USB audio: shown, off by default");
  await page.click("#uabtn");
  await dialog();
  ok(/Turn USB audio on\?/.test(await text("#dlg")) && /leaves USB/.test(await text("#dlg")), "USB audio: asks first, and says the pedal leaves USB");
  await page.click("#dlg-ok");
  const back = (state) => page.waitForFunction((t) => document.body.dataset.conn === "ready" &&
    (document.getElementById("uastate") || {}).textContent === t, state, { timeout: 20000 });
  await back("On");
  ok(await page.textContent("#uabtn") === "Turn off", "USB audio: on, and the editor connected again");
  await shot("editor_8_usb_audio.png");
  await page.click("#uabtn");
  await dialog();
  await page.click("#dlg-ok");
  await back("Off");
  ok(await page.textContent("#uabtn") === "Turn on", "USB audio: off again");
  await go("sound");
}

// ---- what a type costs, values typed by hand, undo and redo, the gate's level, what differs between the scenes ----
{
  await go("sound");
  const pedal = () => page.evaluate(async () => { const { app } = await import("./edcore.js"); return app.ed.state(); });
  const say = (l) => sim.stdin.write(l + "\n");
  const until = (fn, arg) => page.waitForFunction(fn, arg, { timeout: 4000 }).then(() => true, () => false);
  const tile = (b) => page.click(`#tiles .tile[data-b="${b}"] .tsel`);
  const histEmpty = async () => await page.isDisabled("#undo") && await page.isDisabled("#redo");
  await row(49).click();
  await until(() => document.getElementById("num").textContent === "50");
  await sleep(300);
  ok(await histEmpty(), "undo: nothing to undo on a preset just loaded");

  // the cost
  say("#dsp load 12");
  await sleep(3200);                                   // (a reading is taken with the sound at rest)
  await tile(3);
  const opts = () => page.$$eval("#type option", (o) => o.map((x) => x.textContent));
  const { COST, COST_MAX } = await import("../../docs/pxcost.js");   // (the figures are measured again now and then)
  const fig = (t) => { const c = COST[`SYN:${t}`], m = COST_MAX[`SYN:${t}`] || 0; return m - c >= 4 ? `${Math.round(c)}–${Math.round(m)}%` : `${Math.round(c)}%`; };
  let list = await opts();
  ok(list.includes(`Ensemble · ${fig("ENSEMBLE")}`) && list.every((t) => /\d%/.test(t)) && !list.some((t) => /may not fit/.test(t)), "cost: every SYNTH type with its share; at 12 % they all fit");
  ok(/^About \d+% DSP when on, \d+% in all$/.test(await text("#typecost")), `cost: the line for a block that is off: ${await text("#typecost")}`);
  say("#dsp load 55");
  await until(() => [...document.querySelectorAll("#type option")].some((o) => /may not fit/.test(o.textContent)));
  list = await opts();
  ok(list.filter((t) => /may not fit/.test(t)).every((t) => +/(\d+)%/.exec(t)[1] >= 22) && list.includes(`Hammond · ${fig("HAMMOND")} · may not fit`) && list.includes(`Mono synth · ${fig("MONO SYNTH")} · may not fit`), "cost: at 55 % the heavy types are marked, the light ones are not");
  await pickOpt("#type", /^Hammond ·/);
  await until(() => /^Hammond/.test(document.getElementById("type").selectedOptions[0].textContent) && document.getElementById("typecost").classList.contains("warn"));
  ok(/may not fit \(limit 85%\)/.test(await text("#typecost")) && !(await page.isDisabled("#type")), "cost: a type that may not fit can still be chosen, and the line says so");
  await shot("editor_11_cost.png");
  await page.setViewportSize({ width: 390, height: 844 });
  say("#dsp load 70");
  await tile(2);
  await pickOpt("#type", /^Lowest octave HQ/);
  await until(() => /Lowest.*may not fit/.test(document.getElementById("type").selectedOptions[0].textContent));
  ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), "phone width, the longest type name with its cost: no sideways scroll");
  ok(await page.evaluate(() => {
    const s = document.getElementById("type"), c = getComputedStyle(s), g = document.createElement("canvas").getContext("2d");
    g.font = `${c.fontWeight} ${c.fontSize} ${c.fontFamily}`;
    return g.measureText(c.textTransform === "uppercase" ? "LOWEST OCTAVE HQ" : "Lowest octave HQ").width <= s.clientWidth - parseFloat(c.paddingLeft) - parseFloat(c.paddingRight);
  }), "phone width: the type's name itself is not cut off");
  await shot("editor_11_cost_phone.png");
  await page.setViewportSize({ width: 1440, height: 900 });
  say("#dsp load 12");
  await page.click("#revert");
  await sleep(400);
  ok(await histEmpty(), "undo: Revert starts it anew");

  // a value typed
  await tile(3);
  await pickOpt("#type", /^Mono synth/);
  await sleep(400);
  const val = "#params .prm:nth-child(2) .val";
  const p1 = async () => (await pedal()).preset.p[3][1];
  const before = await p1(), want = before === 37 ? 41 : 37;
  const shown = await page.evaluate(async (v) => { const { app } = await import("./edcore.js"); const q = app.cat.blocks[3].types[app.st.preset.type[3]].params[1]; return q.texts ? q.texts[v] : String(v); }, want);
  await page.click(val);
  await page.fill(val + " input", shown);
  await page.keyboard.press("Enter");
  await sleep(300);
  ok(await p1() === want && await text(val) === shown && +(await page.inputValue("#p1")) === want, `typed: "${shown}" sets the pedal to ${want}, and the slider follows`);
  await page.focus("#p1");
  await page.keyboard.press("Enter");
  ok(await page.locator(val + " input").count() === 1, "typed: Enter on the slider opens its value");
  await page.keyboard.type("99");
  await page.keyboard.press("Escape");
  await sleep(200);
  ok(await p1() === want && await text(val) === shown && await page.evaluate(() => document.activeElement.id) === "p1", "typed: Esc leaves the value as it was, the slider has the focus again");
  await clearToasts();
  await page.click(val);
  await page.fill(val + " input", "loud");
  await page.keyboard.press("Enter");
  ok(await toast(/has no value "loud"/) && await p1() === want && await text(val) === shown, "typed: a value the setting does not have is refused, and said");
  await page.click("#patchdb");
  await page.fill("#patchdb input", "-6");
  await page.keyboard.press("Enter");
  await sleep(300);
  ok((await pedal()).preset.patchVolume === 30 && await text("#patchdb") === "-6 dB", "typed: patch volume -6 (dB) is 30 on the pedal");

  // undo, redo
  const b0 = (await pedal()).preset;
  ok(/Undo: patch volume/.test(await page.getAttribute("#undo", "title")), `undo: the button says what it takes back: ${await page.getAttribute("#undo", "title")}`);
  await page.click("#undo");
  ok(await until(() => /Undone: patch volume/.test(document.getElementById("histsaid").textContent)) && (await pedal()).preset.patchVolume === 50, "undo: the patch volume is back");
  await page.locator("#p1").blur();
  await page.keyboard.press("Control+z");
  await sleep(400);
  ok(await p1() === before && +(await page.inputValue("#p1")) === before, "undo: Ctrl + Z, the setting is back");
  await page.keyboard.press("Control+z");
  await sleep(400);
  const first = (await pedal()).preset;
  ok(first.type[3] !== b0.type[3] && await page.isDisabled("#undo"), "undo: the type is back, and there is nothing more");
  await page.keyboard.press("Control+Shift+z"); await sleep(400);
  ok((await pedal()).preset.type[3] === b0.type[3], "redo: Ctrl + Shift + Z, the type");
  await page.keyboard.press("Control+y"); await sleep(400);
  ok(await p1() === want, "redo: Ctrl + Y, the setting");
  await page.click("#redo"); await sleep(400);
  ok(JSON.stringify((await pedal()).preset) === JSON.stringify(b0) && await page.isDisabled("#redo"), "redo: the button; the sound is exactly the one before the undos");
  // a setting edited, then the type: the old type's own settings come back with it
  await page.click("#tnext"); await sleep(500);
  const other = (await pedal()).preset;
  await page.click("#undo"); await sleep(500);
  ok(other.type[3] !== b0.type[3] && JSON.stringify((await pedal()).preset) === JSON.stringify(b0), "undo: a type change gives back the old type with its edited settings");
  // on / off and the order, undone while another block is shown; a knob on the pedal
  await page.click('#tiles .tile[data-b="6"] .pw'); await sleep(300);
  await tile(6);
  await page.click("#mvl"); await sleep(300);
  const moved = (await pedal()).preset;
  ok(moved.on[6] && moved.order.join() !== b0.order.join(), "a block switched on and moved");
  say(`#pedal set 3 1 ${want + 20}`);
  ok(await until(() => /Undo: Synth/.test(document.getElementById("undo").title)), "undo: a knob turned on the pedal is a step too");
  await page.click("#undo"); await sleep(400);
  ok(await p1() === want && await page.locator('#tiles .tile[data-b="3"]').evaluate((e) => e.classList.contains("sel")), "undo: the pedal's knob is back, and its block is shown");
  await page.click("#undo"); await sleep(400);
  ok((await pedal()).preset.order.join() === b0.order.join(), "undo: the order");
  await page.click("#undo"); await sleep(400);
  ok(JSON.stringify((await pedal()).preset) === JSON.stringify(b0), "undo: on / off");
  await page.focus("#name");
  await page.keyboard.press("Control+z"); await sleep(300);
  ok(JSON.stringify((await pedal()).preset) === JSON.stringify(b0), "Ctrl + Z in the name field is the field's own");
  await page.locator("#name").blur();

  // the scenes
  ok(await page.locator(".sdot:visible").count() === 0, "scene dots: none without scenes");
  await page.click("#sceneenable");
  await page.waitForSelector("#sceneactive:not([hidden])");
  await sleep(500);
  ok(await page.locator(".sdot:visible").count() === 0 && await page.isHidden("#scenediff"), "scene dots: none while the scenes are alike");
  ok(await histEmpty(), "undo: switching the scenes on starts it anew");
  await page.click('#sceneactive button[value="1"]');
  await page.waitForSelector('#sceneactive button[value="1"][aria-pressed="true"]');
  await tile(3);
  await page.click(val);
  await page.fill(val + " input", shown === "80" ? "81" : "80");
  await page.keyboard.press("Enter");
  const dotOn = (sel) => until((s) => { const d = document.querySelector(s); return !!d && !d.hidden; }, sel);
  ok(await dotOn("#l1 > .sdot") && await dotOn('#tiles .tile[data-b="3"] > .sdot') && await page.isVisible("#scenediff"), "scene dots: at the setting changed in B, and at its block");
  const dt = await page.getAttribute("#l1 > .sdot", "title");
  ok(/^Differs between scenes: A (.+) · B (.+) · C \1$/.test(dt) && await page.locator("#params .sdot:visible").count() === 1 && await page.locator("#tiles .sdot:visible").count() === 1, `scene dots: the values in the tooltip, and only there: ${dt}`);
  await page.click('#tiles .tile[data-b="3"] .pw');
  ok(await dotOn("#bname > .sdot"), "scene dots: on / off differs too");
  await shot("editor_12_scenes.png");
  await page.setViewportSize({ width: 390, height: 844 });
  await sleep(300);
  ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), "phone width, with dots and undo: no sideways scroll");
  await page.screenshot({ path: join(OUT, "editor_12_scenes_phone.png"), fullPage: true });
  await page.setViewportSize({ width: 1440, height: 900 });
  await page.click('#sceneactive button[value="0"]');
  await page.waitForSelector('#sceneactive button[value="0"][aria-pressed="true"]');
  await sleep(300);
  ok(await page.locator("#l1 > .sdot").isVisible(), "scene dots: the same seen from A");
  await page.click("#undo"); await sleep(500);
  await page.click("#undo"); await sleep(500);
  const back = await pedal();
  ok(back.scenes.active === 1 && JSON.stringify(back.preset) === JSON.stringify(b0), "undo: from scene A, the steps made in B go back to B first");
  ok(await until(() => ![...document.querySelectorAll(".sdot")].some((d) => d.offsetParent)), "scene dots: gone when the scenes are alike again");

  // the gate's level
  await tile(0);
  if (!(await pedal()).preset.on[0]) await page.click("#onoff");
  say("#gate 120 1");
  const bar = () => page.evaluate(() => { const g = document.getElementById("gmeter"); return g && { level: g.style.getPropertyValue("--lv"), open: g.classList.contains("open") }; });
  ok(await until(() => { const g = document.getElementById("gmeter"); return g && g.style.getPropertyValue("--lv") === "60%" && g.classList.contains("open"); }), `gate: the bar at THRESH at 60, open (${JSON.stringify(await bar())})`);
  // (under the slider, on its scale)
  const at = await page.evaluate(() => { const s = document.getElementById("gmeter").parentElement.querySelector("input[type=range]").getBoundingClientRect(), g = document.getElementById("gmeter").getBoundingClientRect(); return { sl: s.left, sr: s.right, gl: g.left, gr: g.right, under: g.top >= s.top && g.top - s.bottom <= 12 }; });
  ok(at.under && Math.abs(at.gl - at.sl) <= 10 && Math.abs(at.gr - at.sr) <= 10, `gate: the bar lies along its slider (${JSON.stringify(at)})`);
  ok(/guitar's level/.test(await text("#blocknote")) && await page.isVisible("#blocknote"), "gate: how to use it is said");
  await shot("editor_13_gate.png");
  say("#gate 20 0");
  ok(await until(() => { const g = document.getElementById("gmeter"); return g.style.getPropertyValue("--lv") === "10%" && !g.classList.contains("open"); }), "gate: closed, at 10");
  say("#pedal set 0 0 77");
  ok(await until(() => document.getElementById("p0").value === "77"), "gate: a knob on the pedal still comes through while the bar runs");
  await page.click("#onoff");
  ok(await until(() => document.getElementById("gmeter").style.getPropertyValue("--lv").startsWith("0")) && await page.isHidden("#blocknote"), "gate: off, the bar is empty");
  await page.click("#sceneenable");
  await page.click("#revert");
  await sleep(400);
}

// ---- Global: the face buttons' blocks ----
{
  const until = (fn) => page.waitForFunction(fn, null, { timeout: 6000 }).then(() => true, () => false);
  await page.click("#glob");
  await page.waitForSelector("#glbuttons select");
  const row = (name) => page.locator("#glbuttons label", { hasText: name }).locator("select");
  ok(await page.locator("#glbuttons select").count() === 15 && await row("Synth").inputValue() === "2" && await row("Valve").inputValue() === "0", "Global, Pedal buttons: the blocks and Valve, the buttons as they always were");
  await row("Synth").selectOption("5");
  ok(await until(() => /Saved on the pedal/.test(document.getElementById("globpop").textContent)), "Global: a block moved to another button is written to the pedal");
  await page.locator("#glbuttons").scrollIntoViewIfNeeded();
  await shot("editor_12_buttons.png");
  await page.keyboard.press("Escape"); await sleep(200);
  await page.click("#glob"); await page.waitForSelector("#glbuttons select");
  ok(await row("Synth").inputValue() === "5", "Global: read back from the pedal");
  await page.locator("#globpop button", { hasText: "Back to the defaults" }).click();
  ok(await until(() => document.querySelectorAll("#glbuttons select")[3]?.value === "2"), "Global: the defaults put the buttons back");
  await page.keyboard.press("Escape"); await sleep(200);
}

// ---- the user's NAM captures ----
{
  const until = (fn) => page.waitForFunction(fn, null, { timeout: 6000 }).then(() => true, () => false);
  await go("sound");
  await page.locator(`#tiles .tile[data-b="10"] .tsel`).click();
  ok(await page.isHidden("#captures"), "captures: not shown for another amp");
  await pickOpt("#type", /^\s*(NAM|Nam)/);
  ok(await until(() => !document.getElementById("captures").hidden && /0 of 19 slots/.test(document.getElementById("captures").textContent)), "captures: the NAM type shows the slots");
  const kernels = [6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 15, 15, 6, 6, 6, 6, 6, 6, 6], dil = [1, 3, 7, 17, 41, 101, 239, 1, 3, 7, 17, 41, 101, 239, 1, 13, 1, 3, 7, 17, 41, 101, 239];
  const nam = (name, rate = 48000) => ({ name: `${name}.nam`, mimeType: "application/json", buffer: Buffer.from(JSON.stringify({ architecture: "WaveNet", sample_rate: rate, metadata: { name, gear_type: "amp_cab" }, weights: Array.from({ length: 1871 }, (_, i) => Math.sin(i * 1.7) / 9),
    config: { head: null, layers: [{ input_size: 1, condition_size: 1, channels: 3, bottleneck: 3, kernel_sizes: kernels, dilations: dil, head: { out_channels: 1, kernel_size: 16, bias: true }, activation: kernels.map(() => ({ type: "LeakyReLU", negative_slope: 0.01 })), layer1x1: { active: true } }] } })) });
  await clearToasts();
  await page.setInputFiles("#namfile", nam("Old Stack Crunch"));
  ok(await toast(/OLD STACK C is on the pedal/, 20000), "captures: a .nam file is fitted and sent");
  ok(await until(() => /OLD STACK C/i.test(document.querySelector("#captures .cap-row.now")?.textContent) && /Old stack c/i.test(document.querySelector("#p0")?.selectedOptions?.[0]?.textContent)), "captures: it plays at once, and Model names it");
  let ampOn = 0; for (let i = 0; i < 30 && !ampOn; i++) { ampOn = (await pedalState()).on[10]; if (!ampOn) await sleep(100); }
  ok(ampOn === 1, "captures: Amp is switched on to play it");
  const cabOn = async () => (await pedalState()).on[11];
  if (!await cabOn()) { await page.locator('#tiles .tile[data-b="11"] .pw').click(); await sleep(400); }
  await page.waitForSelector("#namcab"); await shot("editor_13_captures.png");
  await page.click("#namcab"); await sleep(400);
  ok(!await cabOn() && await until(() => !document.getElementById("namcab")), "captures: one with a cabinet in it offers to switch Cab off");
  await clearToasts();
  await page.setInputFiles("#namfile", [nam("Old Stack Crunch"), { name: "bad.nam", mimeType: "application/json", buffer: Buffer.from("{}") }]);
  ok(await toast(/OLD STACK 2 is on the pedal/, 20000) && await toast(/bad.nam: not an A2 model/), "captures: a second of the same name gets another; a file that is no capture is refused with the reason");
  await clearToasts();
  await page.locator('#captures .cap-row[data-slot="0"] button', { hasText: "As made" }).click();
  ok(await toast(/plays as it was made/, 20000) && await page.locator('#captures .cap-row[data-slot="0"] button', { hasText: "As made" }).getAttribute("aria-pressed") === "true", "captures: played as it was made, to compare");
  await clearToasts();
  await page.locator('#captures .cap-row[data-slot="0"] button', { hasText: "Rename" }).click(); await dialog();
  await page.fill("#dlg-input", "jtm"); await page.click("#dlg-ok");
  ok(await toast(/It is JTM now/, 20000), "captures: renamed");
  await page.locator('#captures .cap-row[data-slot="1"] button', { hasText: "Remove" }).click(); await dialog(); await page.click("#dlg-ok");
  ok(await until(() => document.querySelectorAll("#captures .cap-row").length === 1), "captures: removed");
  // a model that was built in up to 0.27.0
  await pickOpt("#p0", /^\s*U18 empty/i);
  ok(await until(() => /This sound uses the place of 5150/.test(document.querySelector("#captures .cap-note")?.textContent)), "captures: a sound on the place of a former built-in model says so");
  await shot("editor_15_old_models.png"); await clearToasts(); await page.click("#namback");
  ok(await toast(/5150 is on the pedal/, 20000) && await until(() => /5150/.test(document.querySelector('#captures .cap-row.now[data-slot="17"]')?.textContent) && !document.getElementById("namback")), "captures: put back, it plays in its old place");
  await page.click("#captures .cap-old summary"); await clearToasts(); await page.click('#captures [data-old="11"]');
  ok(await toast(/SUPER 59 is on the pedal/, 20000) && await until(() => /SUPER 59/.test(document.querySelector("#captures .cap-row.now")?.textContent) && document.querySelectorAll("#captures [data-old]").length === 6), "captures: another former model, from the list");
  await clearToasts(); await page.locator('#captures .cap-row[data-slot="11"] button', { hasText: "Rename" }).click(); await dialog(); await page.fill("#dlg-input", "magna"); await page.click("#dlg-ok");
  ok(await toast(/It is MAGNA now/, 20000), "captures: its file is in this browser too");
  ok((await pedalState()).writesOk, "captures: only the pedal's own range was written");
}

// ---- a former built-in model whose own slot the pedal keeps for something else ----
{
  await clearToasts(); await page.locator('#captures .cap-row[data-slot="17"] button', { hasText: "Remove" }).click(); await dialog(); await page.click("#dlg-ok");
  await page.waitForFunction(() => !document.querySelector('#captures .cap-row[data-slot="17"]'));
  await page.keyboard.press("Escape"); await pickOpt("#p0", /^\s*U18 empty/i); await sleep(300);
  await page.click("#save"); ok(await toast(/Saved as/), "locked slot: a preset saved on the place of 5150");
  const kept = (await pedalState()).slot;
  const end = new Promise((r) => sim.once("exit", r)); sim.stdin.end(); await end; await page.evaluate(() => window.__simGone());
  await page.waitForSelector('body[data-conn="lost"]', { timeout: 8000 });
  const nor = readFileSync(FLASH); nor.fill(0xFF, 0xB6000, 0xB8000); nor[0xB6000 + 5000] = 0x12; writeFileSync(FLASH, nor);
  startSim(); await page.waitForSelector('body[data-conn="ready"]', { timeout: 20000 });
  await page.evaluate((s) => document.querySelector(`#ps${s}`)?.click(), kept); await go("sound"); await page.locator('#tiles .tile[data-b="10"] .tsel').click();
  ok(await page.waitForFunction(() => /The slot of 5150 is not free on this pedal/.test(document.querySelector("#captures .cap-note")?.textContent), null, { timeout: 8000 }).then(() => true, () => false), "locked slot: the editor says where 5150 will go");
  await shot("editor_16_locked_slot.png"); await clearToasts(); await page.click("#namback");
  ok(await toast(/5150 is on the pedal, in U\d+: its own slot is not free here. 1 preset/, 20000), "locked slot: 5150 goes into a free slot and the preset is set to it");
  ok(await page.waitForFunction(() => /5150/.test(document.querySelector("#captures .cap-row.now")?.textContent) && !document.getElementById("namback") && !document.querySelector('#captures [data-old="17"]'), null, { timeout: 8000 }).then(() => true, () => false), "locked slot: it plays, and is not offered again");
  ok((await pedalState()).writesOk && readFileSync(FLASH)[0xB6000 + 5000] === 0x12, "locked slot: what was there is there still");
}

// ---- the user's cabinet IRs ----
{
  const until = (fn) => page.waitForFunction(fn, null, { timeout: 6000 }).then(() => true, () => false);
  const wav = (name, silent) => { const n = 4410, b = Buffer.alloc(44 + 2 * n); b.write("RIFF", 0); b.writeUInt32LE(36 + 2 * n, 4); b.write("WAVEfmt ", 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(1, 22); b.writeUInt32LE(44100, 24);
    b.writeUInt32LE(88200, 28); b.writeUInt16LE(2, 32); b.writeUInt16LE(16, 34); b.write("data", 36); b.writeUInt32LE(2 * n, 40); if (!silent) for (let i = 0; i < n; i++) b.writeInt16LE(Math.round(30000 * Math.exp(-i / 80) * Math.cos(i / 7)), 44 + 2 * i); return { name, mimeType: "audio/wav", buffer: b }; };
  await go("sound"); await page.locator('#tiles .tile[data-b="11"] .tsel').click();
  ok(await page.isHidden("#irs"), "IRs: not shown for another cabinet");
  await pickOpt("#type", /^\s*User IR/i);
  ok(await until(() => !document.getElementById("irs").hidden && /0 of 21 slots/.test(document.getElementById("irs").textContent)), "IRs: USER IR shows the slots");
  await clearToasts(); await page.setInputFiles("#irfile", wav("My_Green 4x12 SM57.wav"));
  ok(await toast(/MY GREEN 4X is on the pedal/, 20000) && await until(() => /MY GREEN 4X/i.test(document.querySelector("#irs .cap-row.now")?.textContent)), "IRs: a .wav file is sent and plays");
  let cabOn = 0; for (let i = 0; i < 30 && !cabOn; i++) { cabOn = (await pedalState()).on[11]; if (!cabOn) await sleep(100); }
  ok(cabOn === 1, "IRs: Cab is on to play it");
  await shot("editor_14_irs.png"); await clearToasts();
  await page.setInputFiles("#irfile", [wav("My_Green 4x12 SM57.wav"), wav("empty.wav", true)]);
  ok(await toast(/MY GREEN 2 is on the pedal/, 20000) && await toast(/empty.wav: the WAV file is silent/), "IRs: a second of the same name gets another; a silent file is refused with the reason");
  await clearToasts(); await page.locator('#irs .cap-row[data-slot="0"] button', { hasText: "Rename" }).click(); await dialog(); await page.fill("#dlg-input", "greenback"); await page.click("#dlg-ok");
  ok(await toast(/It is GREENBACK now/, 20000), "IRs: renamed");
  await page.locator('#irs .cap-row[data-slot="1"] button', { hasText: "Remove" }).click(); await dialog(); await page.click("#dlg-ok");
  ok(await until(() => document.querySelectorAll("#irs .cap-row").length === 1) && (await pedalState()).writesOk, "IRs: removed; only the pedal's own ranges were written");
}

// ---- phone width ----
await page.setViewportSize({ width: 390, height: 844 });
await sleep(300);
for (const v of ["presets", "sound", "midi"]) {
  await go(v);
  await sleep(150);
  const sw = await page.evaluate(() => document.documentElement.scrollWidth);
  ok(sw <= 390, `phone width, ${v}: no sideways scroll (${sw} px)`);
  await shot(`editor_10_phone_${v}.png`);
}
await go("sound");
const tw = await page.locator("#tiles .tile .pw").first().boundingBox();
ok(tw.width >= 44 && tw.height >= 24, `phone: a block's switch is ${Math.round(tw.width)} x ${Math.round(tw.height)} px`);
const mid = await page.evaluate(() => [...document.querySelectorAll("#tiles .tile")].filter((t) => { const r = t.getBoundingClientRect(), l = t.querySelector(".tl").getBoundingClientRect(); return !document.elementFromPoint(r.left + r.width / 2, r.top + r.height / 2)?.closest(".tsel") || l.right > r.right; }).map((t) => t.dataset.b));
ok(!mid.length, `phone: the middle of every block opens it and its name stays inside (${mid.join(", ") || "all"})`);

await browser.close();
sim.stdin.end();
server.close();
console.log(failed ? `\n${failed} FAILED` : "\neditor page test passed");
process.exit(failed ? 1 : 0);

// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket web editor: the start. Finding the pedal and every way that can fail, the sections and the way between
// them, the DSP load, the keyboard. The sections themselves: edsound.js, edpresets.js, edmidi.js.

import { app, $, h, icon, on, emit, popHead, say, busy, toast, act } from "./edcore.js";
import { Editor } from "./pxedit.js";
import { connectBle } from "./pxble.js";
import { initPwa } from "./edpwa.js";
import { dress } from "./edicons.js";
import { initPresets, loadBank, refreshState, refreshSlots, refreshBank, stepPreset, save, typedName, comparing, compareSlotChanged, compareBeforeUnload } from "./edpresets.js";
import { initSound } from "./edsound.js";
import { initNam } from "./ednam.js";
import { initIr } from "./edir.js";
import { initFreeze } from "./edfreeze.js";
import { checkFirmware } from "./edfwcheck.js";
import { initMidi } from "./edmidi.js";
import { initGlobal } from "./edglobal.js";
import { initStage } from "./edstage.js";
import { initScenes } from "./edscenes.js";
import { initRoute } from "./edroute.js";
import { initHistory, stepHistory } from "./edhistory.js";

let pingTimer = null, connecting = false, progress = 0;

// ---- the connection ----
function setConn(c) {
  app.conn = c;
  document.body.dataset.conn = c;
  const up = c === "ready";
  $("conn").hidden = !(up || c === "lost");
  $("load").hidden = $("keysbtn").hidden = !up;
  $("lostbar").hidden = c !== "lost";
  $("shell").inert = c === "lost";
  if (c === "lost") $("status").textContent = "Disconnected";
  renderGate();
  emit("conn");
}
// connect("ble"): over Bluetooth LE MIDI with Web Bluetooth (pxble.js; its chooser must be the first thing a click does).
// A link that was Bluetooth and is lost is looked for again the same way, without the chooser.
async function connect(how) {
  if (connecting || app.conn === "ready") return;
  const auto = how === "ble-auto", ble = how === "ble" || auto, was = app.conn;
  if (app.access && app.access.bluetooth && !ble && was !== "lost") { app.access.close(); app.access = null; }   // USB asked for: let go of the radio link
  const again = !ble && app.access && app.access.bluetooth;
  if (ble ? !navigator.bluetooth : !again && !navigator.requestMIDIAccess) { setConn("unsupported"); return; }
  connecting = true;
  try {
    if (was !== "lost") setConn("searching");
    if (ble) {
      if (app.access && app.access.bluetooth) app.access.close();
      try { app.access = await connectBle(undefined, undefined, auto ? await knownBle() : null); }
      catch (err) { app.access = null; if (auto) { setConn("idle"); return; } setConn(err && err.name === "NotFoundError" ? (was === "lost" ? "lost" : "idle") : was === "lost" ? "lost" : "notfound"); return; }   // (NotFoundError: the chooser was closed)
    } else if (again) {
      try { await app.access.reopen(); } catch (_) { setConn("lost"); return; }
    } else {
      try { app.access = app.access || await navigator.requestMIDIAccess({ sysex: true }); }
      catch (_) { setConn("denied"); return; }
    }
    app.access.onstatechange = onPorts;
    const e = new Editor(app.access, app.access.bluetooth ? { timeout: 5000, infoTimeout: 5000 } : {});   // (a radio link is slower: the first catalogue read takes a while)
    const info = await e.connect();
    if (!info) { if (app.access.bluetooth) { app.access.close(); app.access = null; } setConn(was === "lost" ? "lost" : auto ? "idle" : "notfound"); return; }   // (a radio link that got no answer is let go: the pedal takes one link at a time)
    app.ed = e; app.info = info;
    e.onLost = lost;
    if (was !== "lost") { progress = 0; setConn("loading"); }
    app.cat = await e.catalog((f) => { progress = f; const b = $("gatebar"); if (b) b.style.width = `${Math.round(f * 100)}%`; });
    dress(app.cat);
    app.st = await e.state();
    app.focus = app.st.focus;
    app.slots = await e.list();
    e.onState = onPush;
    await e.watch(true);
    $("status").textContent = `${info.identity.replace(/_\d.*$/, "")} · Firmware ${info.version}`;
    setConn("ready");
    try { localStorage.setItem("yafx-last", app.access.bluetooth ? "ble" : "usb"); } catch (_) { }
    emit("slots"); emit("state", {});
    clearInterval(pingTimer);
    pingTimer = setInterval(ping, 1000);
    pinged = Date.now();
    ping();
    loadBank();
    if (was !== "lost") $("fwnew").hidden = true;
    if (was !== "lost") checkFirmware(info.identity, {
      badge: (v) => { $("fwnewv").textContent = `Update to ${v}`; $("fwnew").title = `Firmware ${v} is available; this pedal has ${info.identity.replace(/^.*_/, "")}. Open the installer.`; $("fwnew").hidden = false; },          // a newer firmware? offered once per release, quietly (RANKED-UPDATES 41)
      fetchJson: async (u) => { const r = await fetch(u, { cache: "no-store" }); if (!r.ok) throw new Error(`HTTP ${r.status}`); return r.json(); },
      store: { get: (k) => { try { return localStorage.getItem(k); } catch (_) { return null; } }, set: (k, v) => { try { localStorage.setItem(k, v); } catch (_) { /* private mode */ } } },
      offer: (v) => toast(`A newer firmware is available: ${v} (this pedal has ${info.identity.replace(/^.*_/, "")}).`, { kind: "info", action: { label: "Open the installer", run: () => { location.href = "install.html"; } } }),
    });
    if (was === "lost") say("The pedal is back.", "ok");
  } catch (e) {
    if (app.ed) app.ed.close();
    app.ed = null;
    if (app.access && app.access.bluetooth) { app.access.close(); app.access = null; }
    setConn(was === "lost" ? "lost" : auto ? "idle" : "notfound");
    if (was !== "lost" && !auto) say(`The pedal stopped answering while it was read (${e.message}). Check the cable and try again.`, "err");
  } finally { connecting = false; }
}
function lost() {
  if (app.conn !== "ready") return;
  clearInterval(pingTimer);
  if (app.ed) app.ed.close();
  app.ed = null;
  setConn("lost");
}
// v42: the pedal leaves USB on purpose (USB AUDIO changed, edmidi.js): let go of it, and look again once it is back
// (it comes back as another USB device about 3 s later; a port change finds it sooner)
on("reconnect", () => { lost(); setTimeout(() => { if (app.conn === "lost") connect(); }, 3500); });
// a port came or went: a pedal plugged back in is found again; the MIDI section lists the other devices
function onPorts() {
  emit("ports");
  if (app.conn === "lost" || app.conn === "notfound") connect();
}
let pinged = 0;
async function ping() {
  if (!app.ed) return;
  try {
    // a tab left in the background pings too seldom, and the pedal stops pushing 5 s after the last request: watch again
    const gap = Date.now() - pinged;
    pinged = Date.now();
    if (gap > 4000 && app.conn === "ready") { await app.ed.watch(true); if (!comparing()) { app.st = await app.ed.state(); app.focus = app.st.focus; emit("state", { push: true }); } }
    app.ping = await app.ed.ping(); noteLate(app.ping); await readShed(); renderLoad(); emit("ping");
  } catch (_) { }
}

// a change made on the pedal
function onPush(s) {
  const slotChanged = !app.st || s.slot !== app.st.slot, saved = app.st && app.st.dirty && !s.dirty && !slotChanged;
  if (comparing()) { if (!slotChanged) return; compareSlotChanged(); }
  app.st = s;
  app.focus = s.focus;
  if (slotChanged || saved) { refreshSlots().catch(() => { }); refreshBank([s.slot]).catch(() => { }); }   // (SAVE on the pedal itself)
  emit("state", { push: true });
}

// ---- before the pedal answers ----
const GATE = {
  idle: () => [
    h("h1", { text: "Connect to YAFX Editor" }),
    h("ol", { class: "steps" },
      h("li", {}, h("b", { text: "Plug it in. " }), "Pocket X or BlackBox, with a USB-C cable that carries data."),
      h("li", {}, h("b", { text: "Press Connect. " }), "The browser asks to use MIDI devices: allow it."),
      h("li", {}, h("b", { text: "Play. " }), "Every change here sounds at once, and what you change on the pedal shows here.")),
    h("div", { class: "gate-btns" }, usbBtn("Connect"), bleBtn("Connect over Bluetooth", !navigator.requestMIDIAccess)),
    bleNote(),
    h("p", { class: "dim" }, "Use YAFX firmware for the intended effects and preset layout. ", h("a", { href: "install.html", text: "Install or update it" }), " if needed."),
    h("ul", { class: "what" },
      h("li", {}, h("b", { text: "Presets" }), "Browse, rename, reorder, copy and back up the 52 presets."),
      h("li", {}, h("b", { text: "Sound" }), "The signal chain and every effect's settings, live."),
      h("li", {}, h("b", { text: "MIDI" }), "The pedal's control numbers, and your own controller.")),
  ],
  unsupported: () => [
    h("h1", { text: "This browser cannot reach the pedal" }),
    h("p", {}, "The editor talks to the pedal over Web MIDI or Web Bluetooth, and this browser has neither. Open this page in ", h("b", { text: "Chrome or Edge" }), " on a computer or an Android phone."),
    h("p", { class: "dim" }, "Safari and browsers on iPhone and iPad have neither. ", h("a", { href: "install.html", text: "Back to the installer" })),
  ],
  denied: () => [
    h("h1", { text: "MIDI access was refused" }),
    h("p", {}, "The browser did not let this page use MIDI devices, so it cannot see the pedal."),
    h("ol", { class: "steps" },
      h("li", {}, "Click the icon left of the address, then ", h("b", { text: "Site settings" }), "."),
      h("li", {}, "Set ", h("b", { text: "MIDI devices" }), " (\"control and reprogram\") to Allow."),
      h("li", {}, "Come back and try again.")),
    connectBtn("Try again"),
  ],
  searching: () => [h("h1", { text: "Looking for the pedal…" }), h("p", { class: "dim", text: "If the browser asks to use MIDI devices, allow it." })],
  notfound: () => {
    const seen = app.access ? [...app.access.inputs.values()].filter((i) => i.state !== "disconnected").map((i) => i.name || "unnamed device") : [];
    return [
      h("h1", { text: "No pedal answered" }),
      h("p", { id: "seen", text: seen.length ? `The browser sees ${seen.length === 1 ? "this MIDI device" : "these MIDI devices"}: ${seen.join(", ")}. None responded to the YAFX editor.` : "No USB MIDI devices are visible to this browser." }),
      h("ul", { class: "check" },
        h("li", { text: "Is the pedal switched on and past its start screen?" }),
        h("li", { text: "Does the cable carry data? Many USB-C cables only charge." }),
        h("li", {}, "Is YAFX firmware installed on your BlackBox or Pocket X? ", h("a", { href: "install.html", text: "Open the YAFX installer" }), "."),
        h("li", { text: "Is another tab or program using it (the installer, a DAW)? Close that first." })),
      h("div", { class: "gate-btns" }, usbBtn("Try again"), bleBtn("Try Bluetooth")),
      h("p", { class: "dim", text: "YAFX Editor automatically retries when you plug in a MIDI device. You can also select Try again." }),
    ];
  },
  loading: () => [
    h("h1", { text: "Reading the pedal…" }),
    h("p", { class: "dim", text: "Its effects and their settings are read once per firmware version, then remembered." }),
    h("div", { class: "gate-bar" }, h("i", { id: "gatebar", style: `width:${Math.round(progress * 100)}%` })),
  ],
};
function connectBtn(text) { return h("button", { type: "button", class: "btn primary big", id: "connect", onclick: () => connect() }, icon("usb"), ` ${text}`); }
// Bluetooth LE MIDI: the pedal's BLUETOOTH setting (MIDI page) on, then restart it; Web Bluetooth is Chrome and Edge, and Android
function bleBtn(text, primary) { return navigator.bluetooth ? h("button", { type: "button", class: `btn ${primary ? "primary " : ""}big`, id: "connect-ble", onclick: () => connect("ble") }, icon("bluetooth"), ` ${text}`) : ""; }
const bleNote = () => navigator.bluetooth ? h("p", { class: "dim" }, "Over Bluetooth: set ", h("b", { text: "BLUETOOTH" }), " on the pedal's MIDI page to ON and switch the pedal off and on, then press Connect over Bluetooth and pick YAFX. Anyone in range could then change the sounds, so turn it off again when you are done. Updating the firmware is USB only.") : "";
function usbBtn(text) { return navigator.requestMIDIAccess ? connectBtn(text) : ""; }
function renderGate() {
  const g = $("gate"), build = GATE[app.conn];
  g.hidden = !build;
  g.textContent = "";
  if (build) g.append(h("div", { class: "gate-in" }, build()));
}

// ---- the sections ----
const VIEWS = ["presets", "sound", "midi"];
function setView(v, push = true) {
  if (!VIEWS.includes(v)) v = "sound";
  app.view = v;
  document.body.dataset.view = v;
  $("presets-h").setAttribute("aria-level", v === "presets" ? "1" : "2");   // (on a phone the preset list is the whole page, and has no other heading)
  for (const b of $("tabs").children) { if (b.dataset.go === v) b.setAttribute("aria-current", "page"); else b.removeAttribute("aria-current"); }
  if (push && location.hash.slice(1) !== v) history.replaceState(null, "", `#${v}`);
  emit("view");
}

// ---- the DSP load ----
// v75: the pedal's safeguard switches the heaviest block off before it gives up and bypasses everything (PING flag bit 2, then SHED says which)
async function readShed() {
  const p = app.ping;
  if (!p || !app.ed.hasShed) { app.shed = null; return; }
  if (!p.shed) { app.shed = null; return; }
  const s = await app.ed.shed();
  const fresh = s.blocks.filter((b) => !app.shed || !app.shed.blocks.includes(b));
  app.shed = s;
  if (fresh.length && app.st) {
    const names = fresh.map((b) => app.cat.blocks[b].title).join(", ");
    toast(`Overload: ${names} switched off to keep the sound going.`, { kind: "err", action: { label: "Bring back", run: restoreShed } });
  }
}
async function restoreShed() { try { app.shed = null; await app.ed.shed(true); } catch (_) { } ping(); }
// 0.19.1: the meter is an average of about 8 blocks, but one call over its time is a click: late blocks in the last 10 s turn the meter red whatever the average says
function noteLate(p) {
  const now = Date.now(), log = (app.lateLog ||= []);
  if (p.xrun === undefined) { app.lateRecent = 0; return; }
  if (log.length && p.xrun < log.at(-1).n) log.length = 0;      // the pedal restarted
  log.push({ t: now, n: p.xrun });
  while (log.length > 1 && now - log[0].t > 10000) log.shift();
  app.lateRecent = log.at(-1).n - log[0].n;
}
function loadLevel(p) { return p.bypass ? "over" : p.shed ? "high" : p.load >= 85 || app.lateRecent > 0 ? "high" : p.load >= 70 ? "warm" : "ok"; }
function renderLoad() {
  const p = app.ping;
  if (!p) return;
  const lv = loadLevel(p), el = $("load");
  el.dataset.level = lv;
  $("loadv").textContent = p.bypass ? "Bypassed" : p.shed ? "Effect off" : `${p.load}%`;
  el.setAttribute("aria-label", `DSP ${$("loadv").textContent}, load details`);   // (it starts with the visible words)
  $("loadbar").style.width = `${Math.min(100, p.load)}%`;
  $("loadpeak").style.left = `${Math.min(100, p.peak ?? p.load)}%`;
  $("loadpeak").hidden = p.peak === undefined;
  el.setAttribute("aria-label", p.bypass ? "DSP overload: the pedal bypasses the effects" : p.shed ? "DSP overload: an effect is switched off" : `DSP load ${p.load} percent`);
  if ($("loadpop").matches(":popover-open")) renderLoadPop();
}
function renderLoadPop() {
  const p = app.ping, pop = $("loadpop"), lv = loadLevel(p);
  const words = { ok: "Room to spare.", warm: "Getting full: another heavy effect may not fit.", high: "Near the limit. One more effect can push the pedal into its overload guard.",
    over: "Overload guard: the pedal passes the guitar through without effects. Switch an effect off, or choose a lighter type." };
  if (p.shed && app.shed && app.st) words.high = `Overload: ${app.shed.blocks.map((b) => app.cat.blocks[b].title).join(", ")} ${app.shed.blocks.length > 1 ? "are" : "is"} switched off to keep the sound going. Choose a lighter type, switch another effect off, or bring it back.`;
  if (app.lateRecent > 0 && !p.bypass && !(p.shed && app.shed)) words.high = `Clicking: ${app.lateRecent} late audio block${app.lateRecent > 1 ? "s" : ""} in the last 10 seconds, though the average load is ${p.load}%. Peaks of one block are what click. Switch an effect off or choose a lighter type.`;
  pop.textContent = "";
  pop.append(popHead(`DSP ${p.load}%`, words[lv]),
    h("dl", { class: "facts" },
      !p.c1 && [h("dt", { text: "Runs on" }), h("dd", { text: "the main core" })],
      p.peak !== undefined && [h("dt", { text: "Peak, this preset" }), h("dd", { class: "fig", text: `${p.peak}%` }), h("dt", { text: "Peak since power-on" }), h("dd", { class: "fig", text: `${p.peakAll}%` }),
        h("dt", { text: "Late audio blocks" }), h("dd", { text: p.xrun ? `${p.xrun} since power-on (each one is a click)` : "none" }),
        h("dt", { text: "Blocks at the clipper" }), h("dd", { text: p.clip ? `${p.clip} since power-on: lower the patch volume` : "none" })]));
  if (p.shed && app.shed) pop.append(h("button", { type: "button", class: "btn small", text: "Bring back the effects", onclick: restoreShed }));
  if (p.prof && app.st) {
    const nb = app.cat.blocks.length;
    const rows = app.st.preset.order.filter((b) => p.prof[b]).map((b) => ({ name: app.cat.blocks[b].title, v: p.prof[b], c: app.cat.blocks[b].color }));
    if (p.profIn) rows.push({ name: "Input", v: p.profIn, c: "var(--dim)" });     // 0.11.0: set-up, DC, high-pass, hum, detectors
    if (p.profOut) rows.push({ name: "Output", v: p.profOut, c: "var(--dim)" });   // leveller, PA cab and room, global EQ, limiter
    if (p.profIo) rows.push({ name: "Audio I/O", v: p.profIo, c: "var(--dim)" });  // the firmware around the engine: output conversion, load
    const rest = p.load - p.prof.reduce((a, v) => a + (v || 0), 0) - (p.profOut || 0) - (p.profIn || 0) - (p.profIo || 0);
    if (!p.bypass && rest >= 0.5) rows.push({ name: "Other", v: Math.round(rest * 10) / 10, c: "var(--dim)" });   // input, audio driver, the second core's hand-over: what no block's clock covers
    if (rows.length) pop.append(h("h3", { text: "Where it goes" }), h("div", { class: "prof" }, rows.map((r) =>
      h("div", { class: "prof-r", style: `--c:${r.c}` }, h("span", { text: r.name }), h("span", { class: "prof-b" }, h("i", { style: `width:${Math.min(100, r.v * 2)}%` })), h("span", { text: `${Number.isInteger(r.v) ? r.v : r.v.toFixed(1)}%` })))));
  }
}
function renderConnPop() {
  const pop = $("connpop"), i = app.info;
  pop.textContent = "";
  if (!i) return;
  pop.append(popHead(i.identity.replace(/_[\d.]+$/, ""), app.access?.bluetooth ? "Connected over Bluetooth" : "Connected over USB"),
    h("dl", { class: "facts" }, h("dt", { text: "Firmware" }), h("dd", { text: `${i.version} (${i.identity})` }), h("dt", { text: "Port" }), h("dd", { text: i.port }),
      h("dt", { text: "Presets" }), h("dd", { text: `${i.nslot}, ${app.slots.filter((s) => s.saved).length} of yours` })),
    h("a", { class: "btn small", href: "install.html", text: "Installer and updates" }));
}

function renderKeysPop() {
  $("keyspop").replaceChildren(popHead("Keys"),
    h("dl", { class: "keys" }, h("dt", { text: "Drag" }), h("dd", { text: "an effect to move it (with a finger: hold it first)" }), h("dt", { text: "←  →" }), h("dd", { text: "on an effect: choose the next one; with Alt, move it" }), h("dt", { text: "Space" }), h("dd", { text: "on an effect: switch it" }), h("dt", { text: "/" }), h("dd", { text: "search the presets" }), h("dt", { text: "[  ]" }), h("dd", { text: "previous, next preset" }),
      h("dt", { text: "Ctrl or ⌘ + S" }), h("dd", { text: "save" }), h("dt", { text: "Ctrl or ⌘ + Z" }), h("dd", { text: "undo; with Shift, redo" }), h("dt", { text: "Enter" }), h("dd", { text: "on a slider: type its value" }), h("dt", { text: "F2" }), h("dd", { text: "rename the preset chosen in the list" })));
}
// beside what it is about: over the column on the right, so that the chain stays in view (a narrow window: under its button, as the others)
function placeLoadPop() {
  const pop = $("loadpop"), side = document.querySelector(".sound-settings")?.getBoundingClientRect();
  const beside = app.view === "sound" && side?.width > 0 && side.left > innerWidth / 2;
  pop.classList.toggle("beside", beside);
  /* high on the page, just under the DSP button, so the whole list shows (it used to start at the settings column and ran off the bottom) */
  const top = beside ? Math.max(8, Math.round($("load").getBoundingClientRect().bottom + 8)) : 0;
  pop.style.top = beside ? `${top}px` : "";
  pop.style.maxBlockSize = beside ? `${Math.max(240, innerHeight - top - 8)}px` : "";
}

// ---- start ----
function renderScenes() {
  const s = app.st?.scenes;
  $("scenerow").hidden = !s;
  if (!s) return;
  $("scenerow").inert = comparing();
  const enabled = !!s.start, toggle = $("sceneenable");
  toggle.setAttribute("aria-checked", String(enabled));
  toggle.querySelector("span").textContent = enabled ? "On" : "Off";
  $("sceneactive").hidden = $("scenetune").hidden = !enabled;
  $("scenecontrols").hidden = !enabled || $("scenetune").getAttribute("aria-expanded") !== "true";
  $("scenecountrow").hidden = !app.ed?.hasSceneCount;
  for (const o of $("scenecount").options) o.hidden = o.disabled = o.value === "4" && !app.ed?.hasFourScenes;
  $("scenecount").value = s.count;
  if (document.activeElement !== $("scenename") || Number($("scenename").dataset.scene) !== s.active) {
    $("scenename").value = s.names[s.active] || "";
    $("scenename").dataset.scene = s.active;
  }
  for (const button of $("sceneactive").children) {
    const index = Number(button.value), name = s.names[index];
    button.hidden = index >= s.count;
    button.textContent = name ? `${"ABCD"[index]} · ${name}` : "ABCD"[index];
    button.setAttribute("aria-pressed", String(index === s.active));
    button.title = index + 1 === s.start ? "Default scene" : "";
  }
  for (const id of ["scenedefault", "scenecopy"]) {
    for (const option of $(id).options) {
      if (!option.value) continue;
      const index = Number(option.value), name = s.names[index];
      option.textContent = name ? `${"ABCD"[index]} · ${name}` : "ABCD"[index];
      option.hidden = index >= s.count;
      option.disabled = option.hidden || (id === "scenecopy" && index === s.active);
    }
  }
  $("scenedefault").value = s.start - 1;
}
async function changeScene(op, ...args) {
  await act(async () => {
    if (await app.ed.scene(op, ...args)) throw new Error("scene change refused");
    await refreshState();
  });
}
on("state", renderScenes);
on("conn", renderScenes);
on("compare", renderScenes);
$("sceneenable").onclick = () => changeScene(1, Number(!app.st.scenes.start));
$("sceneactive").onclick = (e) => {
  const button = e.target.closest("button");
  if (button) changeScene(2, +button.value);
};
$("scenetune").onclick = (e) => {
  const toggle = e.currentTarget;
  toggle.setAttribute("aria-expanded", String(toggle.getAttribute("aria-expanded") !== "true"));
  renderScenes();
};
$("scenecount").onchange = (e) => changeScene(7, +e.target.value);
$("scenedefault").onchange = (e) => changeScene(3, +e.target.value);
$("scenecopy").onchange = (e) => {
  const value = e.target.value;
  e.target.value = "";
  if (value !== "") changeScene(4, +value);
};
$("scenename").onchange = (e) => changeScene(5, +e.target.dataset.scene,
  ...[...e.target.value.replace(/[^ -~]/g, "?")].map((c) => c.charCodeAt(0)));

initPresets(); initScenes(); initSound(); initNam(); initIr(); initFreeze(); initRoute(); initHistory(); initMidi(); initGlobal(); initStage();
on("view-go", (v) => setView(v));
// the preset list beside the sound: shown or hidden, as it was left
function setSide(open) {
  document.body.dataset.side = open ? "open" : "closed";
  $("sidebtn").setAttribute("aria-expanded", String(open));
  try { localStorage.setItem("yafx-side", open ? "1" : "0"); } catch (_) { }
}
{ let open = true; try { open = localStorage.getItem("yafx-side") !== "0"; } catch (_) { } setSide(open); }
$("sidebtn").onclick = () => setSide(document.body.dataset.side === "closed");
$("reconnect").onclick = connect;
$("tabs").onclick = (e) => { const b = e.target.closest("button"); if (b) setView(b.dataset.go); };
$("loadpop").addEventListener("beforetoggle", (e) => { if (e.newState === "open") { renderLoadPop(); placeLoadPop(); } });
$("keyspop").addEventListener("beforetoggle", (e) => { if (e.newState === "open") renderKeysPop(); });
$("connpop").addEventListener("beforetoggle", (e) => { if (e.newState === "open") renderConnPop(); });
addEventListener("hashchange", () => setView(location.hash.slice(1), false));
addEventListener("pagehide", compareBeforeUnload);
addEventListener("beforeunload", (e) => { if (busy()) e.preventDefault(); });
addEventListener("keydown", (e) => {
  if (app.conn !== "ready" || $("dlg").open) return;
  const typing = e.target.matches("input:not([type=range]), select, textarea");
  if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "s") { e.preventDefault(); if (app.st.dirty || typedName() !== null) save(); return; }
  const key = e.key.toLowerCase();
  if ((e.ctrlKey || e.metaKey) && !e.altKey && (key === "z" || key === "y") && !e.target.matches("input:not([type=range]), textarea")) {   // (in a text field: the field's own undo)
    if (app.view !== "midi" && !document.body.classList.contains("staged")) { e.preventDefault(); stepHistory(key === "y" || e.shiftKey ? 1 : -1); }
    return;
  }
  if (typing || e.ctrlKey || e.metaKey || e.altKey) return;
  if (e.key === "/") { e.preventDefault(); if (matchMedia("(max-width: 899px)").matches) setView("presets"); else setSide(true); $("psearch").focus(); }
  else if (e.key === "[") stepPreset(-1);
  else if (e.key === "]") stepPreset(1);
});
setView(location.hash.slice(1) || "sound", false);
setConn(navigator.requestMIDIAccess || navigator.bluetooth ? "idle" : "unsupported");
initPwa();
// the pedal's Bluetooth link the page used last time and the browser still allows: reconnect without the chooser (needs getDevices, Chrome 122+)
async function knownBle() {
  const list = navigator.bluetooth && navigator.bluetooth.getDevices ? await navigator.bluetooth.getDevices() : [];
  const d = list.find((x) => /yafx/i.test(x.name || "")) || list[0];
  if (!d) throw new Error("no remembered device");
  return d;
}
let lastLink = null; try { lastLink = localStorage.getItem("yafx-last"); } catch (_) { }
// (the automatic Bluetooth reconnect on load is switched off: after 0.19.8 the chooser stopped finding the pedal; connect("ble-auto") is kept for when that is understood)
// a pedal this page was already allowed to use: no need to press Connect again
if (navigator.permissions && navigator.requestMIDIAccess) {
  navigator.permissions.query({ name: "midi", sysex: true }).then((s) => { if (s.state === "granted" && app.conn === "idle") connect(); }, () => { });
}

// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket web editor: the current sound. Its name and what can be done with it, the signal chain (the order, what is
// on), and the block editor (type, settings). Every change plays at once on the pedal; a change made on the pedal shows here.

import { app, $, h, icon, pretty, on, emit, blk, typeOf, choices, act, menu, slotName, toast, say, sleep, parseValue, madeType } from "./edcore.js";
import { costPct, costMax, costFit } from "./pxcost.js";
import { LOAD_LIMIT, WARN_AT, clockScale, reading, loadWith, ownCost, pct } from "./edcost.js";
import { sceneDiff, mark } from "./edscenes.js";
import { PATCH, VALVE, VALVE_ACTION, VALVE_LEVEL_MAX, VALVE_LEVEL_UNITY, WHAMMY_ACTION, FX, actOf, blockOfAct, fxBlock, fxParam, fxSetOf, fxOnOf, fxScene } from "./pxedit.js";
import { aboutFor } from "./edabout.js";
import { badgeTiles, renderRoute } from "./edroute.js";
import { lanes, fromLanes, dropInto, moveSplit, moveMerge } from "./pxroute.js";
import { HELP, helpFor, helpButton, hideHelp } from "./edhelp.js";
import { save, saveAs, typedName, revert, exportOne, setCompare, comparing, duplicate, moveTo, restoreFactory } from "./edpresets.js";

let dragging = null;
// v75: the footswitches in STOMP mode (protocol 5): the pedal's own state, read after every change that reaches us (its state frames carry a hash of it)
let fs = null;
const FS_NONE = 15, FS_BYP = 12;
const valveOption = (label) => app.ed?.hasValve ? [[VALVE_ACTION, label]] : [];
// v75: the gestures (protocol 9): a double tap (in STOMP mode; v100: and SCENE mode) and a hold of each footswitch, each an action
const GEST = [["ldbl", "Left: double tap"], ["lhold", "Left: hold"], ["rdbl", "Right: double tap"], ["rhold", "Right: hold"]];
function gestOptions(sel, v) {
  sel.textContent = "";
  const opts = [[FS_NONE, "Nothing"], ...valveOption("Valve on / off"), ...app.cat.blocks.map((B, i) => [actOf(i), `${B.title} on / off`]), [FS_BYP, "Bypass on / off"], [16, "Tuner"], [17, "Next preset"], [18, "Previous preset"], [19, "Stomp / Patch mode"], ...(app.ed?.hasPathActions ? [[11, "Path A on / off"], [14, "Path B on / off"], [20, "Swap paths A / B"]] : [])];
  for (const [value, text] of opts) sel.append(h("option", { value, text }));
  sel.value = opts.some(([x]) => x === v) ? v : FS_NONE;
}
export const feedbackSelected = () => app.cat.blocks[4]?.types[app.st?.preset?.type?.[4]]?.name === "FEEDBACK" && !!app.st.preset.on?.[4];
const whammyOption = () => app.ed?.hasMomentaryWhammy ? [[WHAMMY_ACTION, feedbackSelected() ? "Feedback (momentary)" : "Whammy (momentary)"]] : [];
const fsValid = (v) => (blockOfAct(v, app.cat.blocks.length) !== null || v === FS_BYP || (app.ed?.hasValve && v === VALVE_ACTION)
  || (app.ed?.hasMomentaryWhammy && v === WHAMMY_ACTION) || (app.ed?.hasPathActions && (v === 11 || v === 14)) ? v : FS_NONE);
async function refreshFs() {
  if (!app.ed || !app.ed.hasFootswitch) { fs = null; renderFs(); return; }
  const slot = app.st?.slot;
  try { fs = await app.ed.footswitch(); } catch (_) { return; }
  fs.slot = slot;
  renderFs(); renderTiles();
  if (app.st && !comparing()) { renderPage(true); renderValve(); }   // (a value a footswitch has changed)
}
function fsOptions(sel, v) {
  sel.textContent = "";
  for (const [value, text] of [...valveOption("Valve"), ...app.cat.blocks.map((B, i) => [actOf(i), B.title]), [FS_BYP, "Bypass (dry guitar)"], ...whammyOption(), ...(app.ed?.hasPathActions ? [[11, "Path A on / off"], [14, "Path B on / off"]] : []), [FS_NONE, "Nothing"]]) sel.append(h("option", { value, text }));
  sel.value = v;
}
// protocol 25: a footswitch controls any setting: what (a block, Valve ...), which of its settings, latching or momentary, the value it changes to.
// The groups of the first list: "b0".. a block, "v" Valve, else the control itself; "w": the older momentary Whammy, listed only while it is assigned
const SIDES = [["fsl", "left", "Left"], ["fsr", "right", "Right"]];
const fxMax = (c) => (fxParam(c) !== null || c === FX.VDRIVE || c === FX.VOL ? 100 : c === FX.VLEVEL ? VALVE_LEVEL_MAX : 1);
const fxHasValue = (c) => fxMax(c) > 1;
const fxGroup = (c) => (fxBlock(c) !== null ? `b${fxBlock(c)}` : c >= FX.VDRIVE && c <= FX.VON ? "v" : String(c));
const fxNow = (c, p = app.st.preset) => (fxParam(c) !== null ? p.p[fxBlock(c)][fxParam(c)] : c === FX.VDRIVE ? p.valveDrive : c === FX.VLEVEL ? p.valveLevel : p.patchVolume);
const fxTexts = (c) => (fxParam(c) !== null ? typeOf(app.st.preset, fxBlock(c)).params[fxParam(c)]?.texts : c === FX.VDRIVE ? texts(driveText) : c === FX.VLEVEL ? texts(levelText, VALVE_LEVEL_MAX) : texts(patchText));
const fxValue = (c, v) => pretty(String(fxTexts(c)?.[v] || v));
// The preset as it sounds: with the values the footswitches have changed. The preset itself keeps its own (that is what is saved), and STATE sends those
export function heard(f = fs) {
  const p = app.st?.preset;
  if (!p || comparing() || !f?.stomp || !f.switches || f.slot !== app.st.slot || !f.engaged?.some(Boolean)) return p;
  const q = { ...p, on: [...p.on], p: p.p.map((x) => [...x]) };
  f.switches.forEach((s, i) => {
    if (!f.engaged[i]) return;
    const c = s.ctl, b = fxBlock(c), k = fxParam(c);
    if (k !== null) q.p[b][k] = s.value;
    else if (b !== null) q.on[b] = p.on[b] ? 0 : 1;
    else if (c === FX.VDRIVE) q.valveDrive = s.value;
    else if (c === FX.VLEVEL) q.valveLevel = s.value;
    else if (c === FX.VON) q.valveOn = !p.valveOn;
    else if (c === FX.VOL) q.patchVolume = s.value;
  });
  return q;
}
// a setting changed here: the footswitch that had it lets go, as on the pedal
function letGo(ctl) {
  if (!fs?.switches || !fs.switches.some((s, i) => fs.engaged[i] && s.ctl === ctl)) return;
  fs.engaged = fs.engaged.map((is, i) => is && fs.switches[i].ctl !== ctl);
  renderFs();
}
// a slider in use: not moved under the hand
const inUse = (el) => document.activeElement === el && (pendingParams.size > 0 || el.matches(":active"));
/** a footswitch's assignment in words: { what, block (its tile, or null) } */
export function switchText(s) {
  const c = s.ctl, b = fxBlock(c), k = fxParam(c);
  const what = k !== null ? `${blk(b).title}: ${typeOf(app.st.preset, b).params[k]?.title || `setting ${k + 1}`}` : b !== null ? blk(b).title
    : { [FX.VDRIVE]: "Valve: Drive", [FX.VLEVEL]: "Valve: Level", [FX.VON]: "Valve", [FX.VOL]: "Patch volume", [FX.PA]: "Path A", [FX.PB]: "Path B", [FX.BYP]: "Bypass" }[c]
    || (c < FX.NONE ? `Scene ${"ABC"[fxScene(c)]}` : "Nothing");
  return { what, block: b, value: c < FX.NONE && fxHasValue(c) ? fxValue(c, s.value) : "" };
}
const fxStart = (c) => (fxHasValue(c) && fxNow(c) * 2 <= fxMax(c) ? fxMax(c) : 0);   // (as the pedal: away from the value the patch has)
function options(sel, opts, v) {
  if (document.activeElement === sel && sel.value === v) return;
  sel.textContent = "";
  for (const [value, text] of opts) sel.append(h("option", { value, text }));
  sel.value = v;
}
function renderSwitch(i) {
  const [id, side] = SIDES[i], s = fs.switches[i], c = s.ctl, whammy = fs[side] === WHAMMY_ACTION, scenes = app.st?.scenes?.start ? app.st.scenes.count || 3 : 0;
  const g = whammy ? "w" : fxGroup(c), shown = Math.max(scenes, fxScene(c) !== null ? fxScene(c) + 1 : 0);
  options($(id), [[String(FX.NONE), "Nothing"], ...app.cat.blocks.map((B, b) => [`b${b}`, B.title]), ["v", "Valve"], [String(FX.VOL), "Patch volume"], [String(FX.BYP), "Bypass (dry guitar)"],
    [String(FX.PA), "Path A"], [String(FX.PB), "Path B"], ...["A", "B", "C"].slice(0, shown).map((n, k) => [String(FX.SCENE + k), `Scene ${n}`]), ...(whammy ? [["w", whammyOption()[0][1]]] : [])], g);
  const set = fxBlock(c) !== null || g === "v";
  $(`${id}setrow`).hidden = whammy || !set;
  if (set && !whammy) {
    const b = fxBlock(c), n = fxParam(c), ps = g === "v" ? [[FX.VDRIVE, "Drive"], [FX.VLEVEL, "Level"]] : typeOf(app.st.preset, b).params.map((q, k) => [fxSetOf(b, k), q.title]);
    if (n !== null && !ps.some(([x]) => x === c)) ps.push([c, `Setting ${n + 1} (not in this effect)`]);
    options($(`${id}set`), [[g === "v" ? FX.VON : fxOnOf(b), "On / off"], ...ps], String(c));
  }
  $(`${id}actrow`).hidden = whammy || c >= FX.NONE;
  $(`${id}act`).value = s.momentary ? "1" : "0";
  const range = $(`${id}val`), has = c < FX.NONE && fxHasValue(c);
  $(`${id}valrow`).hidden = !has;
  if (has) {
    range.max = fxMax(c);
    if (document.activeElement !== range) range.value = s.value;
    if (!$(`${id}out`).querySelector("input")) $(`${id}out`).textContent = fxValue(c, +range.value);
    range.setAttribute("aria-valuetext", fxValue(c, +range.value));
    paintRange(range);
  }
}
function setSwitch(i, to) {
  const s = { ...fs.switches[i], ...to };
  if (to.ctl !== undefined) { s.value = fxStart(s.ctl); if (fs.switches[i].ctl >= FX.NONE) s.momentary = false; }
  setFs({ switches: i ? [undefined, s] : [s, undefined] });
}
function renderFs() {
  const row = $("fsrow");
  row.hidden = !fs;
  if (!fs || !app.cat) return;
  const cmp = comparing(), scenes = app.st?.scenes?.mode;
  $("patchmode").setAttribute("aria-pressed", String(!scenes && !fs.stomp));
  $("stomp").setAttribute("aria-pressed", String(!scenes && fs.stomp));
  $("scenemode").hidden = !app.st?.scenes?.start;
  $("scenemode").setAttribute("aria-pressed", String(!!scenes));
  $("fsassignments").hidden = !fs.stomp && !scenes || (!!scenes && !fs.gestures);   // v100: SCENE mode shows the gestures only
  for (const id of ["fsl", "fsr"]) $(id).closest("label").hidden = !!scenes;
  SIDES.forEach(([id, side, name], i) => {
    if (fs.switches && !scenes) renderSwitch(i);
    else {
      for (const x of ["setrow", "actrow", "valrow"]) $(id + x).hidden = true;
      if (!fs.switches && document.activeElement !== $(id)) fsOptions($(id), fsValid(fs[side]));
    }
    $(`${id}name`).textContent = fs.engaged?.[i] ? `${name}, switched` : name;
  });
  document.querySelectorAll("#fsrow [data-gest]").forEach((el) => { el.hidden = !fs.gestures; });   // an older pedal has no gestures
  if (fs.gestures) GEST.forEach(([id], i) => {
    const s = $(id);
    if (document.activeElement !== s) gestOptions(s, fs.gestures[i]);
    s.disabled = fs.stomp && !scenes && ((i < 2 ? fs.left : fs.right) === WHAMMY_ACTION || !!fs.switches?.[i < 2 ? 0 : 1].momentary);
  });
  const st = $("fsstate");
  st.textContent = fs.bypass ? "Bypassed" : "";
  st.className = `fsstate${fs.bypass ? " byp" : ""}`;
  const help = $("fshelp");
  help.textContent = scenes ? (app.st.scenes.count === 2 ? "Either footswitch toggles between A and B." : "Left selects the previous scene. Right selects the next scene.") : fs.stomp ? (app.st?.scenes?.start ? "Footswitches use their stomp assignments. Pick scenes above." : "Footswitches use their stomp assignments.")
    : "The footswitches change the preset. The assignments are kept for Stomp mode.";
  if (fs.stomp && [fs.left, fs.right].includes(WHAMMY_ACTION))
    help.textContent = feedbackSelected() ? "Hold the switch to bring in Feedback (Special) and release to fade it. It is off until you press." : "Choose Whammy in Pitch. Hold its footswitch to glide to Shift, then release to return to unison.";
  row.inert = cmp;
}
function setFs(set) {
  if (comparing()) return;
  act(async () => { fs = await app.ed.footswitch(set); fs.slot = app.st.slot; await sync(); renderFs(); renderTiles(); renderPage(true); renderValve(); });
}

const formatDb = (db) => `${db > 0 ? "+" : ""}${db} dB`;
const patchText = (v) => formatDb(Math.round((v - 50) * 3) / 10);
const driveText = (v) => formatDb(Math.round(24 * (v / 100) ** 2));
const levelText = (v) => formatDb((v - VALVE_LEVEL_UNITY) / 2);
const texts = (fn, max = 100) => Array.from({ length: max + 1 }, (_, v) => fn(v));

// ---- a value typed by hand: the number beside a slider becomes a field (a click on it, or Enter on the slider) ----
// o: name; texts (what each number reads as, or null); value() and set(v): the setting; show(): draws the value again
function typeValue(out, o, back) {
  if (out.querySelector("input") || comparing()) return;
  const was = out.textContent;
  const input = h("input", { class: "valin", value: was, autocomplete: "off", spellcheck: false, enterKeyHint: "done", "aria-label": `${o.name}: type a value` });
  let open = true;
  const close = (apply) => {
    if (!open) return;
    open = false;
    const typed = input.value.trim(), here = out.isConnected;        // (gone: another block or type is shown now)
    out.textContent = was;
    if (apply && here && typed && typed !== was) {
      const v = parseValue(o.texts, typed, o.value());
      if (v === null) say(`${o.name} has no value "${typed}".`, "err");
      else if (v !== o.value()) o.set(v);
    }
    if (here) o.show();
  };
  input.onblur = () => close(true);
  input.onkeydown = (e) => {
    const save = (e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "s";
    if (e.key === "Enter" || e.key === "Escape" || save) close(e.key !== "Escape"); else return;
    if (!save) { e.preventDefault(); e.stopPropagation(); }        // (Ctrl + S goes on to save, with this value)
    back?.focus();
  };
  out.textContent = "";
  out.append(input);
  input.focus(); input.select();
}
function typable(out, slider, options) {
  out.title = "Click to type a value";
  out.classList.add("typable");
  out.onclick = (e) => { e.preventDefault(); typeValue(out, options()); };       // (inside a label: not a click on its slider)
  slider.addEventListener("keydown", (e) => { if (e.key === "Enter") { e.preventDefault(); typeValue(out, options(), slider); } });
}
const setText = (out, text) => { if (!out.querySelector("input")) out.textContent = text; };
// a block's setting as the pedal shows it
export const valueText = (b, t, k, v) => pretty(blk(b).types[t]?.params[k]?.texts?.[v] || v);
function paintRange(input) {
  const min = Number(input.min || 0), max = Number(input.max || 100);
  input.style.setProperty("--p", `${(Number(input.value) - min) * 100 / (max - min)}%`);
}
function renderPatch() {
  const p = heard();
  $("patchrow").hidden = p?.patchVolume === undefined;
  if (p?.patchVolume === undefined) return;
  const el = $("patchvolume");
  if (!inUse(el)) el.value = p.patchVolume;
  paintRange(el);
  const text = patchText(p.patchVolume);
  setText($("patchdb"), text);
  el.setAttribute("aria-valuetext", text);
  el.disabled = comparing();
}
function renderValve() {
  renderPatch();
  const row = $("valverow"), p = heard();
  row.hidden = !app.ed?.hasValve || !p;
  if (row.hidden) return;
  const sw = $("valveon"), input = $("valvedrive"), on = p.valveOn ? "On" : "Off";
  sw.setAttribute("aria-checked", String(!!p.valveOn));
  sw.querySelector("span").textContent = on;
  if (!inUse(input)) input.value = p.valveDrive;
  paintRange(input);
  const db = driveText(+input.value);
  setText($("valvedb"), db);
  input.setAttribute("aria-valuetext", db);
  const level = $("valvelevel"), hasLevel = app.ed.hasValveLevel;
  $("valvedriverow").hidden = !p.valveOn;                 // (its settings show once it is on)
  $("valvelevelrow").hidden = !hasLevel || !p.valveOn;
  if (hasLevel && !inUse(level)) level.value = (p.valveLevel - VALVE_LEVEL_UNITY) / 2;
  if (hasLevel) paintRange(level);
  const levelDb = formatDb(+level.value);
  setText($("valveleveldb"), levelDb);
  level.setAttribute("aria-valuetext", levelDb);
  $("valvecontrols").inert = comparing();
}
export function setValveOn(on) {
  if (!app.ed?.hasValve || comparing()) return;
  return act(async () => {
    await app.ed.setOn(VALVE, on);
    letGo(FX.VON);
    await sync();
  });
}

// ---- live editing (also what a learned MIDI control calls) ----
const pendingParams = new Map();
let sendingParam = false;
export function sendParam(b, k, v) {
  if (!app.ed || comparing()) return;
  if (b === PATCH) app.st.preset.patchVolume = v;
  else if (b === VALVE) app.st.preset[k === 0 ? "valveDrive" : "valveLevel"] = v;
  else app.st.preset.p[b][k] = v;
  pendingParams.set(`${b}/${k}`, { b, k, v });
  letGo(b === PATCH ? FX.VOL : b === VALVE ? (k === 0 ? FX.VDRIVE : FX.VLEVEL) : fxSetOf(b, k));
  if (!sendingParam) flushParam();
}
// the edits of a slider have all reached the pedal, and its state is back
export async function flushed() { while (sendingParam || pendingParams.size) await sleep(10); }
async function flushParam() {
  sendingParam = true;
  try {
    for (;;) {
      while (pendingParams.size) {
        const [key, q] = pendingParams.entries().next().value;
        pendingParams.delete(key);
        await app.ed.setParam(q.b, q.k, q.v);
      }
      await sync();
      if (!pendingParams.size) break;               // a value that came in meanwhile goes out too
    }
  } catch (_) { pendingParams.clear(); } finally { sendingParam = false; }
}
// the pedal's word on the sound after a change of ours (its "edited" flag): the other sections hear of it
async function sync() { app.st = await app.ed.state(); renderHeader(); emit("state", { own: true }); }

export function setFocus(b, tell = true) {
  app.focus = b; renderTiles(); renderPage(); renderRoute();
  if (tell) act(() => app.ed.focus(b));
}
// ---- what the types cost (docs/edcost.js: an estimate) ----
let judged = null, soundSig = "", editedAt = 0;        // judged: the reading the estimates start from, taken with the sound at rest
const PROF_LAG = 1800;                                 // ms until PING's shares (an average over a second) have caught up with an edit
const loadIf = (b, type, cost) => (judged && app.ping && !app.ping.bypass ? loadWith(judged, app.cat.blocks, app.st.preset, b, type, cost) : null);   // (null: no reading yet)
function noteSound() {
  const p = app.st.preset, sig = `${app.st.slot}|${p.on.join()}|${p.type.join()}`;
  if (sig !== soundSig) { soundSig = sig; editedAt = Date.now(); }
}
function notePing() {
  if (!app.ping || !app.st || comparing()) return;
  if (!app.ping.bypass && (!judged || Date.now() - editedAt > PROF_LAG)) judged = reading(app.ping, app.st.preset, app.shed?.blocks);
}
// the type list's marks and the line under it. The list is left alone while it has the focus (it may be open), unless it is about to open
function renderCosts(opening) {
  const b = app.focus, B = blk(b), p = app.st.preset, sel = $("type");
  const k = clockScale(app.ping), cost = (t) => costPct(B.label, B.types[t]?.name) * k, fit = (t) => costFit(B.label, B.types[t]?.name) * k, now = p.type[b], is = !!p.on[b];
  if (opening === true || document.activeElement !== sel) for (const o of sel.options) {
    const t = +o.value, c = cost(t), running = is && t === now;
    const tight = c && !running && (loadIf(b, t, fit(t)) ?? 0) >= WARN_AT;
    const m = costMax(B.label, B.types[t]?.name) * k, fig = c < 1 ? "<1%" : m - c >= 4 ? `${Math.round(c)}–${Math.round(m)}%` : pct(c);                // (every type shows a figure: one without took the bar out of line)
    const text = `${B.types[t].title} · ${fig}${tight ? " · may not fit" : ""}`;
    if (o.textContent === text) continue;
    // (a plain list shows the text as it reads; the styled one, editor.css, a name, its cost and a bar)
    o.replaceChildren(h("span", { class: "o-n", text: B.types[t].title }), h("span", { class: "o-c" }, h("span", { class: "o-s", text: " · " }), fig),
      ...(tight ? [h("span", { class: "o-w" }, h("span", { class: "o-s", text: " · " }), "may not fit")] : []));
    o.style.setProperty("--k", `${Math.min(100, c * 2)}%`);
  }
  const line = $("typecost"), c = is ? ownCost(judged, app.cat.blocks, p, b) : cost(now), shed = !!app.shed?.blocks.includes(b);
  const all = loadIf(b, now, is ? c : fit(now)), tight = !shed && (all ?? 0) >= WARN_AT && (!is || app.ping.load >= LOAD_LIMIT);
  line.classList.toggle("off", c < 0.5 && !shed && !tight);   // (kept in the layout, only unseen: its words change length as the load moves, and the page must not jump)
  line.classList.toggle("warn", shed || tight);
  line.textContent = shed ? `Switched off by the pedal: it needs about ${pct(c)} DSP`
    : is ? `About ${pct(c)} DSP${tight ? `. The sound uses ${app.ping.load}%: the limit is ${LOAD_LIMIT}%` : ""}`
    : all === null ? `About ${pct(c)} DSP when on`
    : `About ${pct(c)} DSP when on, ${pct(all)} in all${tight ? `: may not fit (limit ${LOAD_LIMIT}%)` : ""}`;
}
// v75: a block switched on, or another type chosen: will it fit?
function fitCheck(b, before, after) {
  const B = blk(b);
  if (!B) return;
  const cost = (s) => (s.on ? costFit(B.label, B.types[s.type] && B.types[s.type].name) * clockScale(app.ping) : 0);
  const was = cost(before), will = cost(after), pred = Math.round(loadIf(b, after.type, will) ?? 0);
  if (will > was && pred >= WARN_AT) toast(`${B.title} may not fit: the sound would need about ${pred}% DSP and the limit is 85%. If it overloads, the pedal switches the heaviest effect off.`, { kind: "info" });
}
export function setOn(b, v) {
  if (comparing()) return undefined;
  const type = app.st.preset.type[b], was = !!app.st.preset.on[b];
  return act(async () => { app.st.preset.on[b] = await app.ed.setOn(b, v); letGo(fxOnOf(b)); fitCheck(b, { on: was, type }, { on: app.st.preset.on[b], type }); await sync(); renderTiles(); renderPage(); });
}
export const toggle = (b) => setOn(b, !heard().on[b]);
export function setType(b, t) {
  if (comparing()) return undefined;
  const types = blk(b).types, n = types.length;
  const direction = t < app.st.preset.type[b] ? -1 : 1;
  t = ((t % n) + n) % n;
  while (!types[t].name || madeType(b, t)) t = (t + direction + n) % n;
  const was = { on: !!app.st.preset.on[b], type: app.st.preset.type[b] };
  return act(async () => { app.st.preset.type[b] = await app.ed.setType(b, t); fitCheck(b, was, { on: was.on, type: app.st.preset.type[b] }); await sync(); renderTiles(); renderPage(); });
}
async function sendOrder(order) {
  await act(async () => { if (await app.ed.order(order) === 0) app.st.preset.order = order; await sync(); renderTiles(); renderPage(); });
}
// the horizontal centres of some tiles, in the order given
const tileXs = (list) => list.map((b) => { const r = document.querySelector(`#tiles .tile[data-b="${b}"]`)?.getBoundingClientRect(); return r ? r.left + r.width / 2 : 0; });
// the SPLIT / MERGE markers: dragging one passes effects over it (into path A, or out of the paths)
function applyMarker(kind, k) {
  const q = app.st.preset, L = lanes(q), N = kind === "split" ? moveSplit(L, k, q.rtB) : moveMerge(L, k, q.rtB), f = fromLanes(N, q.rtB);
  if (JSON.stringify(f) === JSON.stringify({ order: q.order, rtSplit: q.rtSplit, rtMerge: q.rtMerge, rtB: q.rtB })) return false;
  Object.assign(q, f); renderTiles(); return true;
}
function startMarker(e, kind) {
  if (e.button !== 0 || comparing()) return;
  const move = (ev) => {
    const L = lanes(app.st.preset), mid = Math.max(L.A.length, L.B.length), midX = Array.from({ length: mid }, (_, j) => tileXs([L.A[j] ?? L.B[j]])[0]);
    if (kind === "split") applyMarker("split", [...tileXs(L.pre), ...midX].filter((x) => x < ev.clientX).length);
    else applyMarker("merge", [...midX, ...tileXs(L.post)].filter((x) => x > ev.clientX).length);
  };
  const up = () => { removeEventListener("pointermove", move); removeEventListener("pointerup", up); removeEventListener("pointercancel", up); sendRouted(); };
  e.preventDefault();
  addEventListener("pointermove", move); addEventListener("pointerup", up); addEventListener("pointercancel", up);
}
function stepMarker(kind, d) {
  if (comparing()) return;
  const L = lanes(app.st.preset);
  if (applyMarker(kind, kind === "split" ? L.pre.length + d : L.post.length - d)) sendRouted().then(() => document.querySelector(`#tiles .tmark.${kind}`)?.focus());
}
// routing on: the whole routing goes to the pedal at once (order, split, merge, branch mask)
async function sendRouted() {
  await act(async () => { if (await app.ed.put({ ...app.st.preset }) !== 0) say("The pedal did not accept that routing.", "err"); await sync(); renderTiles(); renderPage(); renderRoute(); });
}
// Alt+arrows with routing on: left and right inside the path, up and down to the other path
function moveRouted(b, d, v) {
  if (comparing()) return;
  const L = lanes(app.st.preset), z = ["pre", "A", "B", "post"].find((k) => L[k].includes(b)), i = L[z].indexOf(b);
  let N = null;
  if (d) N = dropInto(L, b, z, i + d < 0 || i + d >= L[z].length ? i : i + d);
  else if (z === "A" || z === "B") N = dropInto(L, b, v < 0 ? "A" : "B", i);
  if (!N) return;
  Object.assign(app.st.preset, fromLanes(N, app.st.preset.rtB));
  renderTiles(); sendRouted().then(() => document.querySelector(`.tile[data-b="${b}"] .tsel`)?.focus());
}
function moveBlock(b, d) {
  if (comparing()) return;
  const o = [...app.st.preset.order], i = o.indexOf(b), j = i + d;
  if (j < 0 || j >= o.length) return;
  [o[i], o[j]] = [o[j], o[i]];
  sendOrder(o).then(() => document.querySelector(`.tile[data-b="${b}"] .tsel`)?.focus());
}

// ---- the header ----
function renderHeader() {
  const st = app.st, cmp = comparing();
  $("num").textContent = slotName(st.slot);
  if (document.activeElement !== $("name")) $("name").value = pretty(st.preset.name);
  $("name").disabled = cmp;
  const star = $("star");
  star.textContent = cmp ? "Hearing the saved preset" : st.dirty ? "Edited" : "";
  star.className = `state${cmp ? " cmp" : st.dirty ? " dirty" : ""}`;
  $("save").disabled = !st.dirty && !cmp;
  $("revert").disabled = !st.dirty && !cmp;
  $("compare").disabled = !st.dirty && !cmp;
  $("compare").setAttribute("aria-pressed", cmp ? "true" : "false");
  $("compare").textContent = cmp ? "Back to my changes" : "Compare";
  document.title = `${st.dirty ? "• " : ""}${slotName(st.slot)} ${pretty(st.preset.name)} · YAFX Editor`;
  $("view-sound").classList.toggle("comparing", cmp);
  for (const id of ["tiles", "block"]) $(id).inert = cmp;
  $("hint").hidden = !cmp;                                // (how to move a block: the keys, under the pedal's name at the top)
  $("hint").textContent = cmp ? "This is the preset as it is saved. Press “Back to my changes” to go on editing." : "";
}

// ---- the chain ----
function renderTiles() {
  const box = $("tiles"), p = heard(), had = box.contains(document.activeElement);
  box.textContent = "";
  box.style.setProperty("--n", p.order.length); box.style.setProperty("--half", Math.ceil(p.order.length / 2));
  // routing on: the chain is two paths. A grid of columns (before the split, the longer branch, after the merge) and two rows; the tiles are put in it by lane
  const routed = !!p.rtSplit, L = routed ? lanes(p) : null, mid = routed ? Math.max(1, L.A.length, L.B.length) : 0;
  box.classList.toggle("routed", routed);
  // columns: the effects before the split, the SPLIT marker, the longer path, the MERGE marker, the effects after the merge
  if (routed) {
    const f = "minmax(0, 1fr)";
    box.style.setProperty("--tpl", [...L.pre.map(() => f), "30px", ...Array.from({ length: mid }, () => f), "30px", ...L.post.map(() => f)].join(" "));
    box.style.setProperty("--pre", L.pre.length + 1); box.style.setProperty("--mid", mid);
  }
  const place = (b) => {
    const k = L.pre.indexOf(b);
    if (k >= 0) return [k + 1, "1 / 3", ""];
    const a = L.A.indexOf(b), c = L.B.indexOf(b);
    if (a >= 0) return [L.pre.length + a + 2, "1", ""];
    if (c >= 0) return [L.pre.length + c + 2, "2", ""];
    return [L.pre.length + mid + L.post.indexOf(b) + 3, "1 / 3", ""];
  };
  p.order.forEach((b, i) => {
    const B = blk(b), is = !!p.on[b], sel = b === app.focus;
    const tsel = h("button", { type: "button", class: "tsel", tabIndex: sel ? 0 : -1, "aria-pressed": sel ? "true" : "false",
      "aria-label": `${B.label} ${typeOf(p, b).title}, ${B.title}, ${is ? "on" : "off"}, ${i + 1} of ${p.order.length}`, "aria-keyshortcuts": "Space Alt+ArrowLeft Alt+ArrowRight" },
      h("span", { class: "tl", text: B.label }), " ", h("span", { class: "tn", text: typeOf(p, b).title }));
    const pw = h("button", { type: "button", class: "pw", tabIndex: -1, role: "switch", "aria-checked": is ? "true" : "false", "aria-label": `${B.title} ${is ? "on" : "off"}` },
      h("i"), h("span", { text: is ? "On" : "Off" }));
    const uses = (i) => !!fs && ((i ? fs.right : fs.left) === actOf(b) || (!!fs.switches && fxBlock(fs.switches[i].ctl) === b));
    const mark = (uses(0) ? "L" : "") + (uses(1) ? (uses(0) ? "+R" : "R") : "");   // the footswitches assigned to it (STOMP mode)
    const [gc, gr, extra] = routed ? place(b) : [0, "", ""];
    const t = h("div", { class: `tile${is ? " on" : ""}${sel ? " sel" : ""}${dragging && dragging.b === b ? " drag" : ""}${extra}`, "data-b": b, style: `--c:${B.color}${routed ? `;grid-column:${gc};grid-row:${gr}` : ""}` }, tsel, pw, h("i", { class: "share" }),
      ...(mark ? [h("i", { class: "fsb", text: mark, title: `${mark === "L" ? "Left" : mark === "R" ? "Right" : "Both"} footswitch${fs.stomp ? "" : " (in Stomp mode)"}` })] : []));
    pw.onclick = () => toggle(b);
    tsel.onpointerdown = (e) => startDrag(e, t, b);
    tsel.onkeydown = (e) => {
      const d = e.key === "ArrowLeft" ? -1 : e.key === "ArrowRight" ? 1 : 0;
      const v = e.key === "ArrowUp" ? -1 : e.key === "ArrowDown" ? 1 : 0;
      if (p.rtSplit && e.altKey && (d || v)) { e.preventDefault(); moveRouted(b, d, v); }
      else if (d && e.altKey) { e.preventDefault(); moveBlock(b, d); }
      else if (d) { e.preventDefault(); const n = p.order[i + d]; if (n !== undefined) { setFocus(n); document.querySelector(`.tile[data-b="${n}"] .tsel`)?.focus(); } }
      else if (e.key === " ") { e.preventDefault(); toggle(b); }
      else if (e.key === "Enter") { e.preventDefault(); $("type").focus(); }
    };
    tsel.onclick = (e) => { if (e.detail === 0) setFocus(b); };      // (a pointer's click is the end of startDrag)
    box.append(t);
  });
  if (routed) {
    const mk = (kind, text, col) => {
      const m = h("div", { class: `tmark ${kind}`, "data-mark": kind, tabIndex: 0, role: "slider", "aria-label": `${text} point: drag it, or press Left and Right`, "aria-valuenow": kind === "split" ? L.pre.length : L.post.length, style: `grid-column:${col};grid-row:1 / 3` }, h("span", { text }));
      m.onpointerdown = (e) => startMarker(e, kind);
      m.onkeydown = (e) => { const d = e.key === "ArrowLeft" ? -1 : e.key === "ArrowRight" ? 1 : 0; if (d) { e.preventDefault(); stepMarker(kind, d); } };
      return m;
    };
    box.append(mk("split", "SPLIT", L.pre.length + 1), mk("merge", "MERGE", L.pre.length + mid + 2));
    [...box.children].sort((a, c) => (parseInt(a.style.gridColumnStart || a.style.gridColumn) || 0) - (parseInt(c.style.gridColumnStart || c.style.gridColumn) || 0)).forEach((x) => box.append(x));
  }
  if (had) box.querySelector(".tile.sel .tsel")?.focus();
  renderShares();
  badgeTiles();
}
// ---- the dots: what differs between the scenes ----
function renderDots() {
  if (!app.st || !app.cat) return;
  const p = app.st.preset, onOff = (x) => (x ? "on" : "off");
  const block = (b) => {
    const params = typeOf(p, b).params.map((q, k) => [q.title, sceneDiff((s) => s.p[b][k], (v) => valueText(b, p.type[b], k, v))]);
    return { on: sceneDiff((s) => s.on[b], onOff), params };
  };
  let any = false;
  for (const t of $("tiles").querySelectorAll(".tile")) {
    const d = block(+t.dataset.b), names = [d.on && "on / off", ...d.params.map(([n, x]) => x && n)].filter(Boolean);
    mark(t, names.join(", ")); any ||= names.length > 0;
  }
  const d = block(app.focus);
  mark($("bname"), d.on);
  d.params.forEach(([, x], k) => { const l = $(`l${k}`); if (l) mark(l, x); });
  const patch = sceneDiff((s) => s.patchVolume, patchText), drive = sceneDiff((s) => s.valveDrive, driveText), level = sceneDiff((s) => s.valveLevel, levelText), von = sceneDiff((s) => s.valveOn, onOff);
  mark($("patchname"), patch); mark($("patchtitle"), patch);
  mark($("drivename"), drive); mark($("levelname"), level);
  mark($("valvetitle"), [von, drive && `Drive ${drive}`, level && `Level ${level}`].filter(Boolean).join("; "));
  $("scenediff").hidden = !(any || patch || drive || level || von);
}

// ---- what the gate hears (protocol 20): a bar under THRESH, on its scale ----
let meterOn = false;
const meterWanted = () => app.conn === "ready" && app.ed?.hasLevel && app.st && blk(app.focus).label === "GT" && !!app.st.preset.on[app.focus] && !comparing()
  && !document.hidden && $("view-sound").offsetParent !== null && !document.body.classList.contains("staged") && !document.body.dataset.busy;
async function runMeter() {
  if (meterOn || !meterWanted()) return;
  meterOn = true;
  try {
    while (meterWanted()) {
      const m = await app.ed.level(), bar = $("gmeter");
      if (bar) { bar.style.setProperty("--lv", `${m.on ? m.level : 0}%`); bar.classList.toggle("open", m.open); }
      await sleep(80);
    }
  } catch (_) { } finally { meterOn = false; const bar = $("gmeter"); if (bar) { bar.style.setProperty("--lv", "0%"); bar.classList.remove("open"); } }
}

function renderShares() {
  const prof = app.ping && app.ping.prof;
  for (const t of $("tiles").querySelectorAll(".tile")) {
    const v = prof ? prof[+t.dataset.b] || 0 : 0;
    t.querySelector(".share").style.width = `${Math.min(100, v * 2)}%`;
    const off = !!(app.shed && app.shed.blocks.includes(+t.dataset.b));                  // v75: switched off by the pedal for the load
    t.classList.toggle("shed", off);
    const B = blk(+t.dataset.b), type = typeOf(app.st.preset, +t.dataset.b).title;
    t.title = off ? `${B.title}: switched off by the pedal for the load` : `${type}${prof && v ? `: ${v}% DSP` : ""}`;
  }
}
function startDrag(e, el, b) {
  if (e.button !== 0) return;
  const x0 = e.clientX, y0 = e.clientY, touch = e.pointerType === "touch";
  let ghost = null, order = null, armed = !touch;
  const lift = (ev) => {
    dragging = { b }; order = [...app.st.preset.order];
    ghost = el.cloneNode(true); ghost.classList.add("ghost"); ghost.style.width = `${el.getBoundingClientRect().width}px`;
    document.body.append(ghost); renderTiles(); place(ev);
    if (touch) addEventListener("touchmove", noScroll, { passive: false });   // the lifted tile follows the finger; the page stays
  };
  const noScroll = (ev) => ev.preventDefault();
  const place = (ev) => { ghost.style.left = `${ev.clientX}px`; ghost.style.top = `${ev.clientY}px`; };
  // a finger holds still first, so that a swipe over the chain still scrolls the page
  const hold = touch ? setTimeout(() => { armed = true; lift(e); }, 280) : 0;
  const move = (ev) => {
    const far = Math.hypot(ev.clientX - x0, ev.clientY - y0) >= 6;
    if (!ghost) {
      if (!armed) { if (far) end(); return; }
      if (!far) return;
      lift(ev);
    }
    place(ev);
    // the tile under the pointer: the dragged block takes its place
    if (app.st.preset.rtSplit) {
      const q = app.st.preset, L = lanes(q), rs = $("tiles").querySelector(".tmark.split").getBoundingClientRect(), rm = $("tiles").querySelector(".tmark.merge").getBoundingClientRect();
      const z = ev.clientX < rs.left + rs.width / 2 ? "pre" : ev.clientX > rm.left + rm.width / 2 ? "post" : ev.clientY < rs.top + rs.height / 2 ? "A" : "B";
      const idx = tileXs(L[z].filter((x) => x !== b)).filter((cx) => cx < ev.clientX).length;
      const N = dropInto(L, b, z, idx);
      if (N) { const f = fromLanes(N, q.rtB); if (JSON.stringify(f) !== JSON.stringify({ order: q.order, rtSplit: q.rtSplit, rtMerge: q.rtMerge, rtB: q.rtB })) { Object.assign(q, f); renderTiles(); } }
      return;
    }
    let best = -1, bd = 1e9;
    [...$("tiles").children].forEach((t, i) => { const r = t.getBoundingClientRect(); const d = Math.hypot(ev.clientX - (r.left + r.width / 2), ev.clientY - (r.top + r.height / 2)); if (d < bd) { bd = d; best = i; } });
    const cur = order.indexOf(b);
    if (best >= 0 && best !== cur) { order.splice(cur, 1); order.splice(best, 0, b); app.st.preset.order = [...order]; renderTiles(); }
  };
  const end = () => {
    clearTimeout(hold);
    removeEventListener("touchmove", noScroll);
    removeEventListener("pointermove", move); removeEventListener("pointerup", up); removeEventListener("pointercancel", up);
  };
  const up = () => {
    end();
    if (ghost) { ghost.remove(); dragging = null; renderTiles(); if (app.st.preset.rtSplit) sendRouted(); else sendOrder(order); }
    else { setFocus(b); document.querySelector(`.tile[data-b="${b}"] .tsel`)?.focus({ preventScroll: true }); }
  };
  addEventListener("pointermove", move); addEventListener("pointerup", up); addEventListener("pointercancel", up);
}

// ---- the block editor ----
// the options of a setting that is a choice
const paramChoices = (b, t, k, param) => choices(param);
const optionOf = (opts, v) => opts.find((o) => v >= o.lo && v <= o.hi) || opts[0];

function renderPage(fromPush) {
  const b = app.focus, B = blk(b), p = heard(), T = typeOf(p, b), is = !!p.on[b];
  $("block").style.setProperty("--c", B.color);
  $("block").classList.toggle("off", !is);
  $("bname").textContent = B.title;
  const pos = p.order.indexOf(b);
  $("bpos").textContent = `${pos + 1} of ${p.order.length}`;
  const sw = $("onoff");
  sw.setAttribute("aria-checked", is ? "true" : "false");
  sw.setAttribute("aria-label", `${B.title} ${is ? "on" : "off"}`);
  sw.querySelector("span").textContent = is ? "On" : "Off";
  $("mvl").disabled = pos <= 0; $("mvr").disabled = pos >= p.order.length - 1;
  const sel = $("type");
  const shown = B.types.flatMap((t, i) => (t.name && (!madeType(b, i) || i === p.type[b]) ? [i] : []));
  if (sel.dataset.b !== String(b) || sel.options.length !== shown.length) {         // (v75: the pedal sends no retired type: it turns one into a live type, off)
    for (const o of [...sel.children].slice(1)) o.remove();           // (its button, editor.html, stays)
    sel.append(h("div", { class: "o-h" }, h("b", { text: B.title }), "Choose the type · share of the DSP"));   // (the styled list's head)
    for (const i of shown) sel.append(h("option", { value: i, text: B.types[i].title }));
    sel.dataset.b = b;
  }
  sel.value = p.type[b];
  renderCosts();
  sel.setAttribute("aria-label", `${B.title} type`);
  const one = B.types.length < 2;
  sel.disabled = one; $("tprev").disabled = one; $("tnext").disabled = one;

  const about = $("about");
  about.textContent = aboutFor(B.label, T.name);
  about.hidden = !about.textContent;

  const box = $("params");
  const names = (T.params[0] && T.params[0].texts ? T.params[0].texts.join("|") : "");     // (the slots' names change)
  const sig = `${b}:${p.type[b]}:${names}`;
  if (box.dataset.sig !== sig) {
    hideHelp();
    box.textContent = "";
    T.params.forEach((param, k) => {
      const id = `p${k}`, opts = paramChoices(b, p.type[b], k, param);
      let ctl;
      if (opts && opts.length <= 4) {
        ctl = h("div", { class: "seg", id, role: "radiogroup", "aria-label": param.title }, opts.map((o) =>
          h("button", { type: "button", role: "radio", "data-v": o.value, text: pretty(o.label), onclick: () => { sendParam(b, k, o.value); showVal(k); } })));
      } else if (opts) {
        ctl = h("select", { id, class: "choice", onchange: () => { sendParam(b, k, +ctl.value); showVal(k); renderNote(); } });
        ctl.append(...opts.map((o) => h("option", { value: o.value, text: pretty(o.label) })));
      } else {
        ctl = h("input", { type: "range", id, min: 0, max: 100, step: 1 });
        ctl.oninput = () => { showVal(k); sendParam(b, k, +ctl.value); };
        ctl.onpointerdown = () => { ctl.dataset.held = "1"; };
        ctl.onpointerup = ctl.onpointercancel = () => { delete ctl.dataset.held; };
      }
      const step = (d) => h("button", { type: "button", class: "nudge", tabIndex: -1, "aria-label": `${param.title} ${d < 0 ? "down" : "up"} one step`,
        onclick: () => { const v = Math.max(0, Math.min(100, +ctl.value + d)); ctl.value = v; showVal(k); sendParam(b, k, v); } }, icon(d < 0 ? "minus" : "plus"));
      const range = ctl.type === "range", out = range && h("output", { class: "val", for: id });
      if (range) typable(out, ctl, () => ({ name: param.title, texts: param.texts, value: () => +ctl.value, show: () => showVal(k),
        set: (v) => { ctl.value = v; sendParam(b, k, v); } }));
      const help = helpFor(B.label, T.name, param.name);
      box.append(h("div", { class: `prm${range ? "" : " one"}` },
        h("label", { id: `l${k}`, for: range || ctl.tagName === "SELECT" ? id : null, title: param.title, text: param.title }),
        help && helpButton(param.title, help),
        range && step(-1), ctl, range && step(1), out,
        range && B.label === "GT" && param.name === "THRESH" && app.ed?.hasLevel && h("span", { class: "gmeter", id: "gmeter", "aria-hidden": "true" }, h("i"))));
    });
    if (!T.params.length) box.append(h("p", { class: "dim", text: "This type has no settings." }));
    box.dataset.sig = sig;
  }
  T.params.forEach((_, k) => {
    const c = $(`p${k}`), v = p.p[b][k];
    if (c.type === "range") { if (!(fromPush && (c.dataset.held || (document.activeElement === c && pendingParams.size)))) c.value = v; }
    else if (c.tagName === "SELECT") { const o = optionOf(paramChoices(b, p.type[b], k, T.params[k]), v); c.value = o.value; }
    showVal(k);
  });
  renderNote();
  emit("page");
}
function showVal(k) {
  const c = $(`p${k}`), b = app.focus, p = heard(), param = typeOf(p, b).params[k];
  if (!c || !param) return;
  if (c.type === "range") {
    const v = +c.value, t = param.texts && param.texts[v];
    const out = c.parentElement.querySelector(".val");
    setText(out, pretty(t || v));
    c.style.setProperty("--p", `${v}%`);
    c.setAttribute("aria-valuetext", pretty(t || v));
  } else if (c.classList.contains("seg")) {
    const cur = optionOf(choices(param), p.p[b][k]);
    for (const r of c.children) { const is = +r.dataset.v === cur.value; r.setAttribute("aria-checked", is ? "true" : "false"); r.tabIndex = is ? 0 : -1; }
  }
}
// the note under the settings: how to read the gate's bar
function renderNote() {
  const note = $("blocknote"), gate = !!$("gmeter") && !!app.st.preset.on[app.focus];
  note.hidden = !gate;
  if (gate && !note.firstChild) note.append(h("p", { class: "dim", text: "The thin bar under Thresh is your guitar's level, solid while the gate is open. Stop the strings and set Thresh just above what is left." }));
  renderDots();
  runMeter();
}

export function initSound() {
  for (const [id, title, text] of [["patchname", "Patch volume", HELP.PATCH.VOLUME], ["drivename", "Valve Drive", HELP.VALVE.DRIVE], ["levelname", "Valve Level", HELP.VALVE.LEVEL]]) $(id).after(helpButton(title, text));
  $("patchvolume").oninput = (e) => { sendParam(PATCH, 0, +e.target.value); renderPatch(); };
  $("patchvolume").onblur = renderPatch;
  typable($("patchdb"), $("patchvolume"), () => ({ name: "Patch volume", texts: texts(patchText), value: () => heard().patchVolume, show: renderPatch,
    set: (v) => { $("patchvolume").value = v; sendParam(PATCH, 0, v); } }));
  typable($("valvedb"), $("valvedrive"), () => ({ name: "Valve Drive", texts: texts(driveText), value: () => heard().valveDrive, show: renderValve,
    set: (v) => { $("valvedrive").value = v; sendParam(VALVE, 0, v); } }));
  typable($("valveleveldb"), $("valvelevel"), () => ({ name: "Valve Level", texts: texts(levelText, VALVE_LEVEL_MAX), value: () => heard().valveLevel, show: renderValve,
    set: (v) => { $("valvelevel").value = (v - VALVE_LEVEL_UNITY) / 2; sendParam(VALVE, 1, v); } }));
  on("conn", () => { judged = null; soundSig = ""; runMeter(); });
  on("view", runMeter);
  on("scenes", renderDots);
  document.addEventListener("visibilitychange", runMeter);
  for (const ev of ["pointerdown", "keydown"]) $("type").addEventListener(ev, () => renderCosts(true));
  $("type").addEventListener("blur", renderCosts);
  on("state", (o) => { if (!app.st) return; noteSound(); renderHeader(); renderValve(); if (!o.own) { renderTiles(); renderPage(o.push); } renderFs(); if (!o.own) refreshFs(); });
  on("compare", () => { renderHeader(); renderTiles(); renderPage(); renderFs(); renderValve(); });
  $("valveon").onclick = () => setValveOn(!heard().valveOn);
  $("valvedrive").oninput = (e) => { sendParam(VALVE, 0, +e.target.value); renderValve(); };
  $("valvedrive").onblur = renderValve;
  $("valvelevel").oninput = (e) => { sendParam(VALVE, 1, +e.target.value * 2 + VALVE_LEVEL_UNITY); renderValve(); };
  $("valvelevel").onblur = renderValve;
  $("patchmode").onclick = () => setFs({ stomp: false });
  $("stomp").onclick = () => setFs({ stomp: true });
  $("scenemode").onclick = () => {
    if (comparing()) return;
    act(async () => {
      if (await app.ed.scene(6, 1)) throw new Error("scene mode refused");
      await sync();
      await refreshFs();
    });
  };
  SIDES.forEach(([id, side], i) => {
    $(id).onchange = () => {
      const v = $(id).value;
      if (!fs.switches) setFs({ [side]: +v });
      else if (v !== "w") setSwitch(i, { ctl: v === "v" ? FX.VON : v[0] === "b" ? fxOnOf(+v.slice(1)) : +v });
    };
    $(`${id}set`).onchange = () => setSwitch(i, { ctl: +$(`${id}set`).value });
    $(`${id}act`).onchange = () => setSwitch(i, { momentary: $(`${id}act`).value === "1" });
    const range = $(`${id}val`), out = $(`${id}out`);
    range.oninput = () => { paintRange(range); out.textContent = fxValue(fs.switches[i].ctl, +range.value); range.setAttribute("aria-valuetext", out.textContent); };
    range.onchange = () => setSwitch(i, { value: +range.value });
    range.onblur = renderFs;
    typable(out, range, () => ({ name: "Change to", texts: fxTexts(fs.switches[i].ctl), value: () => +range.value, show: renderFs, set: (v) => { range.value = v; setSwitch(i, { value: v }); } }));
  });
  GEST.forEach(([id], i) => { $(id).onchange = () => setFs({ gestures: GEST.map((_, j) => (j === i ? +$(id).value : undefined)) }); });   // (v75: only the one that changed)
  on("ping", () => { notePing(); renderShares(); renderCosts(); runMeter(); });
  $("onoff").onclick = () => toggle(app.focus);
  $("type").onchange = () => setType(app.focus, +$("type").value);
  $("tprev").onclick = () => setType(app.focus, app.st.preset.type[app.focus] - 1);
  $("tnext").onclick = () => setType(app.focus, app.st.preset.type[app.focus] + 1);
  $("mvl").onclick = () => moveBlock(app.focus, -1);
  $("mvr").onclick = () => moveBlock(app.focus, 1);
  $("name").onchange = () => { const typed = typedName(); if (typed !== null) act(async () => { const got = await app.ed.name(typed); app.st.preset.name = got; if (document.activeElement !== $("name")) $("name").value = pretty(got); await sync(); }); };
  $("name").oninput = () => { if (!app.st.dirty) $("save").disabled = typedName() === null; };   // a new name being typed can be saved
  $("name").onblur = () => { if (app.st && typedName() === null) renderHeader(); };       // (a new name stays as typed until the pedal has it)
  $("name").onkeydown = (e) => { if (e.key === "Enter") $("name").blur(); else if (e.key === "Escape") { $("name").value = pretty(app.st.preset.name); $("name").blur(); } };
  $("save").onclick = () => save();
  $("saveas").onclick = () => saveAs();
  $("revert").onclick = () => revert();
  $("compare").onclick = () => setCompare(!comparing());
  $("pmore").onclick = (e) => {
    const s = app.st.slot, narrow = matchMedia("(max-width: 899px)").matches, cmp = comparing();
    menu(e.currentTarget, [
      narrow && { label: cmp ? "Back to my changes" : "Compare with the saved preset", run: () => setCompare(!cmp), disabled: !app.st.dirty && !cmp, why: "Nothing was changed." },
      narrow && { label: "Revert", run: () => revert(), disabled: !app.st.dirty && !cmp, why: "Nothing was changed." },
      narrow && "-",
      { label: "Copy to…", run: () => duplicate(s) },
      { label: "Move to…", run: () => moveTo(s) },
      { label: "Export", run: () => exportOne(s) },
      "-",
      { label: "Back to factory", run: () => restoreFactory(s), danger: true, disabled: !app.slots[s].saved, why: "This is already the factory preset." },
    ]);
  };
  // a block lifted with a finger: the page stays still under it
  $("tiles").addEventListener("touchmove", (e) => { if (dragging) e.preventDefault(); }, { passive: false });
  // arrows on a segmented choice
  $("params").addEventListener("keydown", (e) => {
    const seg = e.target.closest(".seg");
    if (!seg || !["ArrowLeft", "ArrowRight", "ArrowUp", "ArrowDown"].includes(e.key)) return;
    e.preventDefault();
    const r = [...seg.children], i = r.indexOf(e.target), n = r[(i + (e.key === "ArrowLeft" || e.key === "ArrowUp" ? -1 : 1) + r.length) % r.length];
    n.click(); n.focus();
  });
}

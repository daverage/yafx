// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket editor: the global settings (v75, protocol 9): what is set once for the pedal and the room, outside the presets.
// A popover from the header: the tuner's reference A, the input high-pass, the output EQ, the limiter, the PA output, the lights.
// Changes go to the pedal at once (it plays them), and are written to its flash a moment after the last one (COMMIT: the presets are written with them).
import { app, $, h, icon, on, popHead, toast, toggle } from "./edcore.js";
import { createGlobalSync } from "./edglobalsync.js";

const HPF = [0, 20, 25, 30, 40, 55, 70, 80, 100, 120, 140];
const LIM = [0, -0.5, -1, -2, -3, -4, -6, -9, -12];
const LVL = [-1, 0, 3, 6, 9, 12];   // v107: the leveller's target over the guitar, dB (-1 off)
const HUM = [0, 1, 2, 3], HUM_NAME = ["Off", "50 Hz", "60 Hz", "Auto"];
const BANDS = ["80 Hz", "250 Hz", "1 kHz", "3.5 kHz", "9 kHz"];
const DEFAULTS = { tuner: 440, hpf: 0, eq: [0, 0, 0, 0, 0], lim: 0, lvl: -1, tunerLights: 1, lightsOff: false };
const PA_DEFAULTS = { ir: false, rv: false, rvMix: 25, rvDecay: 35, rvTone: 50 };   // the PA output (engine/px_pa.h; px_dsp.h PX_PA_*_DEFAULT)
const BUTTONS = ["FX", "MOD", "AMP", "CAB", "DLY", "REV", "None"], BUTTON_DEFAULTS = [0, 0, 3, 2, 0, 0, 1, 4, 5, 0, 0, 2, 3, 4, 5];   // the face button of each block 0..9, Valve, then the blocks after those (px_store.h, st_cfg.btn)
const buttonNames = () => { const t = app.cat.blocks.map((B) => B.title); t.splice(10, 0, "Valve"); return t; };
const TLIGHTS = [0, 1, 2], TL_NAME = ["Blink", "Needle", "Strobe"];
let train = null, trainTimer = 0;   // the level training while it runs: { state, pct, level, want, then }
let v = null;   // the settings on screen: sync.v (kept in step in sync()); a sent edit and its commit are the sync's (edglobalsync.js)
const sync = createGlobalSync({ getEd: () => app.ed, onState: () => { v = sync.v; render(); },
  onError: (what) => toast(what === "save" ? "The pedal could not write the settings. They are not saved." : "The pedal did not take the setting.", { kind: "err" }) });
const load = async () => { await sync.load(); v = sync.v; };
const send = () => sync.send();
const change = (patch) => { sync.change(patch); v = sync.v; };
// ---- the level training (protocol 19): the pedal listens, this page says what to play ----
const RUNNING = new Set(["loud", "normal", "quiet"]);
const STEP = {
  loud: ["Step 1 of 2", "Play as loud as you can", "Dig in the way you do at your loudest. It counts while you play."],
  normal: ["Step 2 of 2", "Now play as you normally do", "Your usual touch: chords, riffs, single notes."],
  alike: ["", "The loud part was not louder", "Step 1 has to be at least 3 dB over step 2. Try again, and play harder in step 1."],
  done: ["", "Trained", "The pedal knows how you play. Retrain after changing guitar or pickups."],
  quiet: ["", "Mute all the strings", "Volume up, both hands on the strings. It listens for about 3 seconds."],
  noisy: ["", "Not quiet enough", "A string sounded, or the noise is too loud to tell from playing. Mute all the strings and try again."],
  off: ["", "The training stopped", "The pedal is no longer listening."] };
async function trainStart(want, then) {                 // then: the settings to send when it is done (nothing is changed before)
  sync.cancelSend();
  train = { state: want.noise ? "quiet" : "loud", pct: 0, level: 0, want, then };
  render();
  try { Object.assign(train, await app.ed.train(want)); } catch (_) { train = null; toast("The pedal did not answer.", { kind: "err" }); render(); return; }
  clearTimeout(trainTimer); trainTimer = setTimeout(trainPoll, 120);
}
async function trainPoll() {
  if (!train || !app.ed) return;
  const was = train.state;
  let t;
  try { t = await app.ed.train(); } catch (_) { train = null; render(); return; }
  if (!train) return;                                    // (cancelled meanwhile)
  Object.assign(train, t);
  if (train.state === "learned") { train = null; toast("Learned your guitar’s noise."); await load(); await send(); render(); return; }
  if (train.state === "done") {
    const then = train.then;
    await load();
    if (v && then) sync.set({ ...v, ...then });
    v = sync.v;
    train = null;
    toast("Trained to how you play.");
    await send();
    return;
  }
  if (train.state !== was) render(); else trainPaint();
  if (RUNNING.has(train.state)) trainTimer = setTimeout(trainPoll, 120);
}
async function trainStop() {
  clearTimeout(trainTimer); train = null;
  try { await app.ed.train(false); } catch (_) { /* it stops by itself after 5 s */ }
  await load(); render();
}
function trainPaint() {
  const p = $("gltrainp"), l = $("gltrainl");
  if (p) p.value = train.pct;
  if (l) l.value = train.level;
}
function trainView() {
  const [step, title, text] = STEP[train.state], running = RUNNING.has(train.state);
  return [popHead(train.want.noise ? "Synth noise" : "Level training", step), h("h3", { text: title, role: "status" }), h("p", { text }),
    ...(running ? [h("label", { class: "gl-row" }, h("span", { class: "gl-l", text: "Progress" }), h("progress", { id: "gltrainp", max: 100, value: train.pct, "aria-label": "Progress" })),
      h("label", { class: "gl-row" }, h("span", { class: "gl-l", text: "Guitar" }), h("meter", { id: "gltrainl", min: 0, max: 100, value: train.level, "aria-label": "Guitar level" }))] : []),
    h("div", { class: "gl-foot" }, running ? "" : h("button", { type: "button", class: "btn small", text: "Try again", onclick: () => trainStart(train.want, train.then) }),
      h("button", { type: "button", class: "btn small", text: "Cancel", onclick: trainStop }))];
}
// a trained setting chosen: with a baseline it is sent, without one the training comes first
const trained = (patch, want) => (v.trained ? change(patch) : trainStart(want, patch));
// a slider with its value written beside it
function slider(min, max, step, val, label, fmt, set) {
  const out = h("output", { text: fmt(val) });
  const inp = h("input", { type: "range", min, max, step, value: val, "aria-label": label });
  inp.addEventListener("input", () => { out.textContent = fmt(+inp.value); set(+inp.value); });
  return h("div", { class: "gl-range" }, inp, out);
}
const check = (label, cur, set, help) => h("label", { class: "gl-row" }, h("span", { class: "gl-l", text: label }),
  toggle(cur, set, label), help ? h("small", { class: "dim", text: help }) : "");
const pct = (label, cur, set) => h("label", { class: "gl-band" }, h("span", { text: label }), slider(0, 100, 5, cur, label, (x) => `${x}`, set));
const sel = (label, opts, cur, fmt, set, help) => h("label", { class: "gl-row" }, h("span", { class: "gl-l", text: label }),
  h("select", { onchange: (e) => set(opts[+e.target.value]) }, opts.map((o, i) => h("option", { value: i, text: fmt(o), selected: o === cur }))),
  help ? h("small", { class: "dim", text: help }) : "");
function render() {
  const pop = $("globpop");
  if (!pop) return;
  pop.textContent = "";
  if (!v) { pop.append(popHead("Global"), h("p", { class: "dim", text: app.ed && !app.ed.hasGlobal ? "This firmware has no global settings. Update to current YAFX firmware." : "Connect the pedal first." })); return; }
  if (train) { pop.append(...trainView()); return; }
  const tr = v.trained !== undefined;                    // (protocol 19)
  const refs = Array.from({ length: 52 }, (_, i) => 415 + i);
  pop.append(
    popHead("Global", "For every preset. Saved as you change it.", h("button", { type: "button", class: "btn ghost icon", "aria-label": "Close", onclick: () => pop.hidePopover() }, icon("x"))),
    ...(app.ed?.hasValve ? [h("p", { class: "dim", text: "On the pedal, hold HOME for the tuner, release it, then hold HOME again for Global." })] : []),
    h("h3", { text: "Input" }),
    sel("High-pass", HPF, v.hpf, (x) => (x ? `${x} Hz` : "Off"), (x) => change({ hpf: x }), "Cuts a steady low rumble before every effect. 25 Hz and below for bass; 80 Hz for a guitar on a loud stage."),
    ...(v.hum === undefined ? [] : [sel("Hum filter", HUM, v.hum, (x) => HUM_NAME[x], (x) => change({ hum: x }), "Takes out mains hum before every effect, in every preset. 50 Hz in Europe, 60 Hz in North America; Auto listens for which.")]),
    h("h3", { text: "Output EQ" }),
    h("div", { class: "gl-eq" }, BANDS.map((b, i) => h("label", { class: "gl-band" }, h("span", { text: b }),
      slider(-12, 12, 0.5, v.eq[i], `${b} gain`, (x) => `${x > 0 ? "+" : ""}${x} dB`, (x) => { const eq = [...v.eq]; eq[i] = x; change({ eq }); })))),
    h("h3", { text: "Levels" }),
    sel("Limiter", tr ? [0, "t", ...LIM.slice(1)] : LIM, v.limTrained ? "t" : v.lim, (x) => (x === "t" ? "Trained" : x ? `${x} dB` : "Off"),
      (x) => (x === "t" ? trained({ lim: -0.5, limTrained: true }, { lim: true }) : change({ lim: x, ...(tr ? { limTrained: false } : {}) })),
      tr ? "Trained: your normal playing passes, your loudest is held a few dB over it, in every sound. A dB value is a fixed ceiling on the output." : "A ceiling on the output: a loud signal stays under it."),
    ...(v.lvl === undefined ? [] : [sel("Leveller", LVL, v.lvl, (x) => (x < 0 ? "Off" : x ? `+${x} dB` : "0 dB (as the guitar)"),
      (x) => (tr && v.lvl < 0 && x >= 0 ? trained({ lvl: x, lvlTrained: true }, { lvl: true }) : change({ lvl: x, ...(tr && x < 0 ? { lvlTrained: false } : {}) })),
      tr ? "Evens out the presets and scenes. Level, Volume, a boost's Gain, Valve level and the patch volume stay yours. The setting is how loud everything lands over your guitar alone." : "Evens out the presets and scenes: a few seconds after a change it measures what the effects do to the loudness and corrects it, then holds. Level, Volume, a boost's Gain, Valve level and the patch volume stay yours. The setting is how loud everything lands over your guitar alone."),
      ...(tr && v.lvl >= 0 ? [sel("Leveller mode", [true, false], v.lvlTrained, (x) => (x ? "Trained" : "Auto"), (x) => (x ? trained({ lvlTrained: true }, { lvl: true }) : change({ lvlTrained: false })),
        "Trained: each sound is measured once, while you play normally, and remembered. Auto: measured again after every preset, scene and change.")] : [])]),
    ...(tr ? [h("div", { class: "gl-row" }, h("span", { class: "gl-l", text: "Training" }),
      h("button", { type: "button", class: "btn small", text: v.trained ? "Retrain" : "Train", onclick: () => trainStart({}, null) }),
      h("small", { class: "dim", text: v.trained ? `Your loud playing is ${Math.round(v.loudPeak - v.normalPeak)} dB over your normal. Retrain after changing guitar or pickups.` : "The pedal listens to you play loud, then normally. About 15 seconds." }))] : []),
    ...(v.noise === undefined ? [] : [h("div", { class: "gl-row" }, h("span", { class: "gl-l", text: "Synth noise" }),
      h("button", { type: "button", class: "btn small", id: "glnoise", text: v.noise ? "Learn again" : "Learn", onclick: () => trainStart({ noise: true }, null) }),
      v.noise ? h("button", { type: "button", class: "btn small", text: "Off", "aria-label": "Synth noise off", onclick: () => change({ noise: 0 }) }) : "",
      h("small", { class: "dim", text: v.noise ? `Learned: ${-v.noise / 2} dB. Mono Synth ignores hum and hiss at that level. Learn again after changing guitar, pickups or room.` : "For Mono Synth: mute the strings and the pedal learns your guitar’s hum and hiss, so they no longer play or hold a note." }))]),

    ...(v.ir === undefined || !app.ed?.hasPa ? [] : [
      h("h3", { text: "PA output" }),
      h("p", { class: "dim", text: "For playing straight into a PA or a desk: after every preset, before the output EQ and limiter." }),
      check("Cab IR", v.ir, (x) => change({ ir: x }), "A 4x12 cabinet impulse response (adds 1.5 ms of delay)."),
      check("Room reverb", v.rv, (x) => change({ rv: x }), "A small room added on top of the dry sound."),
      h("div", { class: "gl-eq" }, pct("Reverb mix", v.rvMix, (x) => change({ rvMix: x })), pct("Reverb decay", v.rvDecay, (x) => change({ rvDecay: x })),
        pct("Reverb tone", v.rvTone, (x) => change({ rvTone: x })))]),

    ...(v.buttons ? [
      h("h3", { text: "Pedal buttons" }),
      h("p", { class: "dim", text: "Which button selects each block. Press it to select the block, press again for the next one on the same button, hold it to edit." }),
      h("div", { id: "glbuttons" }, buttonNames().map((name, i) => sel(name, BUTTONS.map((_, k) => k), v.buttons[i], (x) => BUTTONS[x],
        (x) => change({ buttons: v.buttons.map((b, k) => (k === i ? x : b)) })))),
      h("p", { class: "dim", text: "A block on no button is still there: turn PARA to select it. Valve has no place on that row, so keep it on a button to edit it on the pedal." })] : []),

    h("h3", { text: "Tuner" }),
    sel("Reference A", refs, v.tuner, (x) => `${x} Hz`, (x) => change({ tuner: x }), "Turn PARA on the pedal’s tuner page to adjust this on the pedal."),
    sel("Tuner lights", TLIGHTS, v.tunerLights, (x) => TL_NAME[x], (x) => change({ tunerLights: x }), "Blink: HOME blinks. Needle: one light moves along the row with the cents. Strobe: one light chases toward the side the note is out to; the middle three are steady when in tune."),
    h("label", { class: "gl-row" }, h("span", { class: "gl-l", text: "Lights off" }), toggle(v.lightsOff, (x) => change({ lightsOff: x }), "Lights off"),
      h("small", { class: "dim", text: "The button lights stay dark while you play (the tuner still shows)." })),
    ...(v.fast === undefined ? [] : [
      h("h3", { text: "Processor" }),
      sel("Clock speed", [true, false], v.fast, (x) => (x ? "396 MHz" : "360 MHz"), (x) => change({ fast: x }), `396 MHz leaves about a tenth more room for effects. It changes when you switch the pedal off and on; it runs at ${app.ping?.fast ? 396 : 360} MHz now. If the pedal crashes at 396, it goes back to 360 by itself.${/^PocketX/.test(app.ed.info.identity) ? " A Pocket X comes set to 360: 396 has not been tested on one yet." : ""}`)]),
    h("div", { class: "gl-foot" }, h("button", { type: "button", class: "btn small", text: "Back to the defaults", onclick: () => { v = { ...DEFAULTS, eq: [...DEFAULTS.eq], ...(v.ir === undefined ? {} : PA_DEFAULTS), ...(tr ? { trained: v.trained, lvlTrained: false, limTrained: false } : {}), ...(v.hum === undefined ? {} : { hum: 0 }), ...(v.noise === undefined ? {} : { noise: 0 }), ...(v.fast === undefined ? {} : { fast: !/^PocketX/.test(app.ed.info.identity) }), ...(v.buttons ? { buttons: BUTTON_DEFAULTS.slice(0, v.buttons.length) } : {}) }; sync.replace(v); render(); } }),
      sync.failed ? h("span", { class: "dim" }, "Not saved on the pedal. ", h("button", { type: "button", class: "btn small", text: "Retry", onclick: () => sync.retry() }))
        : h("span", { class: "dim", text: sync.saved ? "Saved on the pedal" : "Writing…" })));
}
export function initGlobal() {
  const pop = $("globpop");
  if (!pop) return;
  pop.addEventListener("beforetoggle", async (e) => { if (e.newState === "open") { await load(); render(); } else if (train) trainStop(); });
  on("conn", () => { sync.reset(); v = null; train = null; clearTimeout(trainTimer); $("glob").hidden = !(app.conn === "ready" && app.ed && app.ed.hasGlobal); });
}

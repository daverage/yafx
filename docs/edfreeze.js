// SPDX-License-Identifier: GPL-3.0-only
// YAFX web editor: freeze a chain. The Valve, boost, drive and EQ in front of the amp, and the amp itself, become ONE fitted amp in one of the pedal's
// capture slots, for less load. The fitting runs here (docs/pxfreezerun.js, in workers); the pedal is not involved until the player keeps the result.
// What was there is remembered in this browser with the slot, so Unfreeze can put it back.
import { app, $, h, fill, on, emit, say, task, blockIndex, typeOf, blk, openDialog, dlgHead, dlgFoot } from "./edcore.js";
import { FROZEN, packFrozen, parseNam, retime48, levelTrim, readDi } from "./pxnam.js";
import { captures, captureOf, playing, freeName, knobOf, reload, remember } from "./ednam.js";
import { comparing } from "./edpresets.js";
import { allScenes } from "./edscenes.js";
import { sceneSounds } from "./pxedit.js";
import { frozenLoad, reading, pct } from "./edcost.js";
import { flushed } from "./edsound.js";

const GOES_IN = ["BST", "DRV", "EQ"], NEEDS = [0, 22, 903];
const THREE = ["JCM900", "JCM2000"];                    // (the rest of the table amps and the captures want four stages)
const newer = () => { const v = (app.info?.identity || "").match(/_(\d+)\.(\d+)\.(\d+)/); if (!v) return false; for (let i = 0; i < 3; i++) if (+v[i + 1] !== NEEDS[i]) return +v[i + 1] > NEEDS[i]; return true; };

// -> { blocks (in the order played, the amp last), valve } or { why }
export function whatFreezes(p, cat) {
  const at = (l) => cat.blocks.findIndex((b) => b.label === l), amp = at("AMP"), name = (b) => cat.blocks[b].types[p.type[b]]?.name;
  if (amp < 0 || !p.on[amp]) return { why: "Switch an amp on first." };
  if (p.rtSplit) return { why: "Parallel paths cannot be frozen." };
  const blocks = [amp]; let valve = !!p.valveOn;
  for (let i = p.order.indexOf(amp) - 1; i >= 0; i--) {
    const b = p.order[i], l = cat.blocks[b].label;
    if (!p.on[b] || l === "GT") continue;               // (the gate listens to the guitar: it stays live, in front)
    if (!GOES_IN.includes(l) || name(b) === "FUZZ FACE") { valve = false; break; }
    blocks.unshift(b);
  }
  return { blocks, valve };
}

const stagesOf = (p, w) => (THREE.includes(typeOf(p, w.blocks.at(-1)).name) ? 3 : 4);
const called = (p, b) => (typeOf(p, b).name === "NAM" ? `NAM ${typeOf(p, b).params[0].texts?.[p.p[b][0]] || ""}`.trim() : typeOf(p, b).title);
const inside = (p, w) => [...(w.valve ? ["Valve"] : []), ...w.blocks.map((b) => called(p, b))];
const outside = (p, w) => [...(p.valveOn && !w.valve ? ["Valve"] : []), ...p.order.filter((b) => p.on[b] && !w.blocks.includes(b)).map((b) => typeOf(p, b).title)];
// what it would save: the pedal's own reading now, and an estimate after. "" without a reading (bypassed, or none yet)
function saving(p, w) {
  if (!app.ping || app.ping.bypass || !app.ping.load) return "";
  const now = app.ping.load, then = frozenLoad(reading(app.ping, p, app.shed?.blocks), app.cat.blocks, p, w.blocks, w.valve, stagesOf(p, w));
  return then > now - 2 ? `DSP: ${pct(now)} now, about ${pct(then)} frozen, so there is little or nothing to save.` : `DSP: ${pct(now)} now, about ${pct(then)} frozen.`;
}
const facts = (p, w) => { const out = outside(p, w), s = saving(p, w), sc = sceneNote(p); return [h("p", {}, h("b", { text: "Goes in: " }), inside(p, w).join(" + ")), h("p", {}, h("b", { text: "Stays live: " }), out.length ? out.join(", ") : "nothing else is on"), sc && h("p", { text: sc }), s && h("p", { class: "fz-save", text: s })]; };

// the other scenes that play the very same chain: they change with this one, the rest keep their own sound
const chainSig = (p) => { const w = whatFreezes(p, app.cat); return w.why ? "" : JSON.stringify([w.valve && [p.valveDrive, p.valveLevel], w.blocks.map((b) => [b, p.type[b], p.p[b]])]); };
const alike = (sounds, p, active) => sounds.flatMap((s, i) => (i !== active && chainSig({ ...p, ...s }) === chainSig(p) ? [i] : []));
function sceneNote(p) {
  const all = app.st.scenes?.start && allScenes(), at = app.st.scenes?.active;
  if (!all) return "";
  const same = alike(all, p, at), name = (l) => l.map((i) => "ABC"[i]).join(" and "), mine = [at, ...same].sort(), rest = all.map((_, i) => i).filter((i) => !mine.includes(i));
  return rest.length ? `Changes in scene ${name(mine)}. Scene ${name(rest)} ${rest.length > 1 ? "keep their" : "keeps its"} own sound.` : "Changes in every scene: they all play this chain.";
}
// change(sound) in the scene that plays and in the others named; the scene that played plays again at the end
async function inScenes(others, change) {
  const active = app.st.scenes?.active;
  const one = async () => { const q = structuredClone(app.st.preset); change(q); const rc = await app.ed.put(q); if (rc) throw new Error("the pedal did not accept the sound"); };
  await one();
  try { for (const i of others) { if (await app.ed.scene(2, i)) throw new Error("the pedal did not change scene"); app.st = await app.ed.state(); await one(); } }
  finally { if (others.length) await app.ed.scene(2, active); app.st = await app.ed.state(); emit("state", {}); }
}

async function chainFor(p, w) {
  const amp = w.blocks.at(-1), user = playing(p), chain = { rows: w.blocks.map((b) => [b, p.type[b], ...p.p[b]]), valve: w.valve ? p.valveDrive : -1, valveLevel: p.valveLevel ?? 24, stages: stagesOf(p, w) };
  if (typeOf(p, amp).name === "NAM" && user) {
    if (user.timing === FROZEN) throw new Error("this amp is frozen already");
    const f = user.used && captureOf(user.slot);
    if (!f?.text) throw new Error(user.used ? "the file of this capture is not in this browser: add it again" : "the capture slot is empty");
    const m = parseNam(f.text, f.file), fit = user.timing === 1, weights = fit ? retime48(m.weights) : m.weights;
    chain.user = { weights, timing: user.timing, level: levelTrim(weights, readDi(await (await fetch("nam_di.wav")).arrayBuffer()), user.timing) };
  }
  return chain;
}

// ---- listening: the two in step, one of them heard ----
function listener(clip) {
  let ctx, gains, src; const names = ["original", "frozen"];
  const start = () => {
    ctx = new AudioContext(); gains = names.map(() => { const g = ctx.createGain(); g.gain.value = 0; g.connect(ctx.destination); return g; });
    const peak = Math.max(...names.map((n) => clip[n].reduce((a, v) => Math.max(a, Math.abs(v)), 0)));
    src = names.map((n, i) => { const b = ctx.createBuffer(1, clip[n].length, clip.sr); b.copyToChannel(Float32Array.from(clip[n], (v) => v * .5 / peak), 0); const s = ctx.createBufferSource(); s.buffer = b; s.loop = true; s.connect(gains[i]); return s; });
    const t = ctx.currentTime + .05; for (const s of src) s.start(t);
  };
  return { play(which) { if (!ctx) start(); gains.forEach((g, i) => g.gain.setTargetAtTime(i === which ? 1 : 0, ctx.currentTime, .01)); }, end() { ctx?.close(); ctx = null; } };
}

async function freezeDialog(p, w) {
  let stopped = false, sound = null;
  const answer = await openDialog((done) => {
    const bar = h("progress", { max: 1, value: 0, id: "fz-bar", "aria-label": "Freezing" }), text = h("p", { id: "fz-text", role: "status", text: "Starting" }), body = h("div", { class: "dlg-body" }, ...facts(p, w), h("p", { text: "They become one amp, worked out on this computer. It takes a few minutes; the pedal keeps playing." }), bar, text);
    const foot = dlgFoot(h("button", { type: "button", class: "btn", id: "fz-cancel", text: "Cancel", onclick: () => done(null) }));
    (async () => {
      try {
        const [{ freeze, browserWorker }, wasm, wav, chain] = await Promise.all([import("./pxfreezerun.js"), ...["pxfreeze.wasm", "freeze_di.wav"].map(async (u) => { const r = await fetch(u); if (!r.ok) throw new Error(`${u} did not load`); return r.arrayBuffer(); }), chainFor(p, w)]);
        const r = await freeze({ chain, wasm, audio: readDi(wav), makeWorker: browserWorker, workers: Math.max(2, (navigator.hardwareConcurrency || 4) - 2), stop: () => stopped, progress: (x, t) => { bar.value = x; text.textContent = `${t}: ${Math.round(100 * x)}%`; } });
        if (stopped) return;
        sound = listener(r.clip);
        const free = captures().slots.filter((s) => !s.used), name = h("input", { id: "fz-name", maxLength: 11, spellcheck: false, autocomplete: "off", value: freeName(`FZ ${called(p, w.blocks.at(-1)).replace(/^NAM /, "")}`) });
        const ab = ["Original", "Frozen"].map((t, i) => h("button", { type: "button", "aria-pressed": "false", text: t, onclick: () => { sound.play(i); ab.forEach((b, j) => b.setAttribute("aria-pressed", j === i ? "true" : "false")); } }));
        fill(body, h("p", { id: "fz-match", text: `${r.poor ? "A poor match" : r.eq < 0.8 ? "A close match" : "A fair match"}: its tone is ${r.eq.toFixed(1)} dB off on average and its loudness ${r.loud.toFixed(1)} dB, over three settings of the guitar's volume.` }),
          r.poor && h("p", { text: "This chain does not freeze well. Compare the two before you keep it." }),
          h("p", {}, "Listen, at the same loudness: "), h("div", { class: "seg", role: "group", "aria-label": "Compare" }, ...ab),
          free.length ? h("label", { class: "field" }, h("span", { text: "Name on the pedal (11 characters at most)" }), name) : h("p", { text: "Every capture slot is in use. Remove a capture first, then freeze again." }));
        fill(foot, h("button", { type: "button", class: "btn", text: "Discard", onclick: () => done(null) }),
          free.length > 0 && h("button", { type: "button", class: "btn primary", id: "fz-keep", text: `Keep it in U${free[0].slot + 1}`, onclick: () => done({ slot: free[0].slot, name: name.value, fit: r }) }));
      } catch (e) { if (!stopped) { text.textContent = `It could not be frozen: ${e.message}.`; bar.hidden = true; } }
    })();
    return [dlgHead("Freeze this chain"), body, foot];
  });
  stopped = true; sound?.end();
  return answer;
}

const pick = (p, blocks) => blocks.map((b) => ({ b, on: p.on[b] ? 1 : 0, type: p.type[b], p: [...p.p[b]] }));

async function start() {
  if (comparing()) { say("Finish comparing first.", "err"); return; }
  await flushed();
  const slot = app.st.slot, scene = app.st.scenes?.active, p = structuredClone(app.st.preset), w = whatFreezes(p, app.cat);
  if (w.why) { say(w.why, "err"); return; }
  const r = await freezeDialog(p, w);
  if (!r) return;
  await task("Writing the frozen amp", async (progress) => {
    const name = freeName(r.name), amp = w.blocks.at(-1), was = { blocks: pick(p, w.blocks), valve: w.valve, names: inside(p, w) };
    await app.ed.namPut(r.slot, packFrozen(name, r.fit.slot[0], [...r.fit.slot].slice(1)), progress);
    await remember({ slot: r.slot, name, frozen: { slot: [...r.fit.slot], was } });
    await reload();
    if (!captures().slots[r.slot].used || captures().slots[r.slot].timing !== FROZEN) throw new Error("this firmware does not play frozen amps");
    if (app.st.slot !== slot || app.st.scenes?.active !== scene || chainSig(app.st.preset) !== chainSig(p)) return `${name} is in U${r.slot + 1}. The sound has changed since, so it was left as it is.`;
    const others = app.st.scenes?.start ? alike(sceneSounds(await app.ed.patchWithScenes()) || [], app.st.preset, scene) : [];
    await inScenes(others, (q) => {
      for (const b of w.blocks) if (b !== amp) q.on[b] = 0;
      if (w.valve) q.valveOn = false;
      q.on[amp] = 1; q.type[amp] = blk(amp).types.findIndex((t) => t.name === "NAM"); q.p[amp] = [knobOf(r.slot), 50, 50, 50, 50];
    });
    return `${name} plays now. Save the preset to keep it.`;
  });
}
async function unfreeze(was) {
  await flushed();
  await task("Unfreezing", async () => {
    const amp = blockIndex("AMP"), mine = (s) => s.on[amp] && s.type[amp] === app.st.preset.type[amp] && playing({ ...app.st.preset, ...s })?.slot === playing(app.st.preset).slot;
    const others = app.st.scenes?.start ? (sceneSounds(await app.ed.patchWithScenes()) || []).flatMap((s, i) => (i !== app.st.scenes.active && mine(s) ? [i] : [])) : [];
    await inScenes(others, (q) => {
      for (const x of was.blocks) { q.on[x.b] = x.on; q.type[x.b] = x.type; q.p[x.b] = [...x.p]; }
      if (was.valve) q.valveOn = true;
    });
    return `${was.names.join(" + ")} ${was.names.length === 1 ? "is" : "are"} back. The frozen amp stays in its slot. Save the preset to keep the change.`;
  });
}

function render() {
  const el = $("freeze"), amp = app.cat && blockIndex("AMP");
  const show = !!(app.ed?.hasNam && captures() && app.st && app.focus === amp && app.st.preset.on[amp]);
  el.hidden = !show;
  if (!show) return;
  const p = app.st.preset, now = playing(p), frozen = now?.timing === FROZEN, was = frozen && captureOf(now.slot)?.frozen?.was, w = whatFreezes(p, app.cat);
  const sig = JSON.stringify([frozen, now?.slot, !!was, w.why, w.why ? 0 : [inside(p, w), outside(p, w), saving(p, w), sceneNote(p)], newer()]);
  if (el.dataset.sig === sig) return;
  el.dataset.sig = sig;
  fill(el, h("div", { class: "cap-head" }, h("h3", { text: frozen ? "Frozen chain" : "Freeze this chain" }),
    frozen ? was && h("button", { type: "button", class: "btn small", id: "unfreeze", text: "Unfreeze", onclick: () => unfreeze(was) })
      : h("button", { type: "button", class: "btn small", id: "freezego", text: "Freeze…", disabled: !newer() || !!w.why, onclick: start })),
  !frozen && newer() && !w.why ? facts(p, w) : h("p", { class: "dim", text: frozen ? (was ? `Made from ${was.names.join(" + ")}.` : "What it was made from is not in this browser.")
    : !newer() ? "Freezing needs newer firmware on the pedal."
    : w.why }));
}
export function initFreeze() {
  for (const e of ["conn", "state", "page", "ping", "scenes"]) on(e, render);
}

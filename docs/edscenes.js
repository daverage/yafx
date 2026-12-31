// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket web editor: what differs between the scenes of a patch. A dot beside each setting that is not the same in every scene, and its values in the
// tooltip. The pedal tells all the scenes' sounds at once (SCENE without arguments); the active one is the sound the page shows anyway.
import { app, h, on, emit } from "./edcore.js";
import { sceneSounds, soundOf } from "./pxedit.js";
import { comparing } from "./edpresets.js";

let sounds = null, at = "", timer = 0, asked = 0;      // sounds: of each scene; at: the patch they belong to
const patchKey = () => { const s = app.st?.scenes; return app.ed && s?.start ? `${app.st.slot}/${s.count}` : ""; };

async function read() {
  const key = patchKey(), n = ++asked;
  if (!key || comparing()) return;
  try {
    const q = await app.ed.patchWithScenes();
    if (n !== asked || key !== patchKey()) return;             // (another question went out, or another patch came)
    sounds = sceneSounds(q); at = key;
  } catch (_) { return; }
  emit("scenes");
}
// get(sound) in every scene: null when they agree, else "A 40 · B 65"
export function sceneDiff(get, text = String) {
  if (!sounds || at !== patchKey()) return null;
  const v = sounds.map(get);
  if (v.every((x) => x === v[0])) return null;
  return v.map((x, i) => `${"ABCD"[i]} ${text(x)}`).join(" · ");
}
// every scene's sound, or null: no scenes, or not read yet
export const allScenes = () => (sounds && at === patchKey() ? sounds : null);
// the dot in an element: shown with what differs, or hidden
export function mark(el, diff) {
  let dot = el.querySelector(":scope > .sdot");
  if (!dot) { if (!diff) return; dot = h("i", { class: "sdot", role: "img" }); el.append(dot); }
  dot.hidden = !diff;
  if (diff) { dot.title = `Differs between scenes: ${diff}`; dot.setAttribute("aria-label", dot.title); }
}
export function initScenes() {
  on("state", (o = {}) => {
    const key = patchKey();
    if (!key || key !== at) { sounds = null; at = ""; }
    if (!key || comparing()) { emit("scenes"); return; }
    const i = app.st.scenes.active;
    if (sounds?.[i]) sounds[i] = soundOf(app.st.preset);
    emit("scenes");
    if (o.own && sounds) return;                               // (an edit here changes the active scene only)
    clearTimeout(timer);
    timer = setTimeout(read, 120);
  });
  on("conn", () => { if (app.conn !== "ready") { clearTimeout(timer); asked++; sounds = null; at = ""; } });
}

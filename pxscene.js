// SPDX-License-Identifier: GPL-3.0-only
// YAFX: the scene record of a patch (sceneData: docs/EDITOR-PROTOCOL.md, firmware/px_scene.h), read in one place. No DOM, no port.
//   start, three names of 10, the two sounds that are not the default's, their types;
//   protocol 29, when the patch has a fourth scene, in use or hidden: D's name, the third other sound, its types.
export const LETTERS = "ABCD", NAME = 10;
// the first byte: the default scene plus one (0: no scenes), with 4 for two scenes in use, 8 for four
export const sceneCount = (start) => (start & 8 ? 4 : start & 4 ? 2 : 3);
export const sceneDefault = (start) => (start & 8 ? start & 7 : start & 3);
export const START_OK = (start, fourth) => [1, 2, 3, 5, 6].includes(start) || (fourth && start >= 9 && start <= 12);
// how long a record is: without types (before protocol 23), with them, with the fourth scene
export function sceneSizes(nblk, npar = 5) {
  const sound = 6 + nblk * npar, bare = 1 + 3 * NAME + 2 * sound, three = bare + 2 * nblk;
  return { sound, bare, three, four: three + NAME + sound + nblk };
}
export const hasFourth = (d, nblk, npar) => !!d && d.length === sceneSizes(nblk, npar).four;
// where the sounds that are not the default's are, in scene order: [{ at, types }] (types past the end: an old record without them)
export function otherSounds(d, nblk, npar) {
  const { sound, bare, three } = sceneSizes(nblk, npar), at = 1 + 3 * NAME;
  return [{ at, types: bare }, { at: at + sound, types: bare + nblk }, ...(hasFourth(d, nblk, npar) ? [{ at: three + NAME, types: three + NAME + sound }] : [])];
}
// the record as a pedal with three scenes takes it: D is left out. When D was the default, the preset's own sound is D's: it becomes C
export function threeScenes(d, nblk, npar) {
  const out = d.slice(0, sceneSizes(nblk, npar).three);
  if (out[0] & 8) out[0] = Math.min(3, sceneDefault(out[0]));
  return out;
}

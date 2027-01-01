// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket web editor: is the firmware on the pedal the newest one? (RANKED-UPDATES 41). No page code here, so a test can run it.
// The pedal says its release in its identity ("BlackBox_0.18.0"); the newest is the "version" of firmware/manifest.json, the file the installer reads.
import { cmpVersion, SEMVER_RE } from "./pxota.js";

// "newer": a newer release exists; "current": the same; "ahead": the pedal is past the published one; "official": not YAFX firmware (a number under 900);
// "unknown": the identity or the manifest could not be read. A legacy YAFX identity (PocketX_1015: 900 + the release) is older than any X.Y.Z.
export function firmwareStatus(identity, published) {
  const m = /_(\d+)(?:\.(\d+)\.(\d+))?$/.exec(String(identity || ""));
  if (!m || !SEMVER_RE.test(String(published))) return "unknown";
  if (m[2] === undefined) return +m[1] >= 900 ? "newer" : "official";
  const c = cmpVersion(`${m[1]}.${m[2]}.${m[3]}`, published);
  return c < 0 ? "newer" : c > 0 ? "ahead" : "current";
}

// Reads the manifest and, when a newer release exists, calls badge(version) (every time: a lasting mark in the header) and, if it has not been offered before, offer(version) (a toast). Never throws and says nothing when it cannot tell
// (offline, no manifest, official firmware). store: { get(k), set(k, v) }, the version last offered is kept so that the same release is offered once.
export async function checkFirmware(identity, { fetchJson, store, offer, badge }) {
  try {
    const m = await fetchJson("firmware/manifest.json");
    if (firmwareStatus(identity, m && m.version) !== "newer") return "none";
    if (badge) badge(m.version);                                // every time, not once: the header keeps saying so until the pedal is updated
    if (store.get("yafx-fw-offered") === m.version) return "seen";
    store.set("yafx-fw-offered", m.version);
    offer(m.version);
    return "offered";
  } catch (_) { return "none"; }
}

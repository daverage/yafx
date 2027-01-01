// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket editor: how the global settings reach the pedal (RANKED-UPDATES 13 and 14), apart from the page that draws them.
// An edit is sent a moment after it is made (the pedal plays it at once), then written to the pedal's flash a moment after the
// last one. Three things are kept straight:
//  - a reply to an older request never replaces a newer edit (the edit's own send is already waiting);
//  - "saved" means a commit the pedal confirmed (status 0) for the current revision, and nothing else;
//  - a disconnect or a different device drops every waiting request, so nothing is written across it.
export function createGlobalSync({ getEd, onState, onError, setT = setTimeout, clearT = clearTimeout, sendDelay = 120, saveDelay = 1500 }) {
  let v = null, rev = 0, savedRev = 0, gen = 0, sendTimer = 0, saveTimer = 0, failed = false;
  const note = () => { if (onState) onState(); };
  const fail = (what) => { failed = true; if (onError) onError(what); note(); };
  const s = {
    get v() { return v; },
    get saved() { return savedRev === rev && !failed; },
    get failed() { return failed; },
    get pending() { return !!sendTimer || !!saveTimer; },
    set(next) { v = next; },                                  // a settings object from outside (a load or the training): not an edit
    change(patch) { v = { ...v, ...patch }; rev++; failed = false; clearT(sendTimer); sendTimer = setT(s.send, sendDelay); note(); },
    replace(next) { v = next; rev++; failed = false; clearT(sendTimer); sendTimer = 0; return s.send(); },   // all at once (back to the defaults)
    cancelSend() { clearT(sendTimer); sendTimer = 0; },
    async load() {
      const ed = getEd(), g = gen;
      if (!ed || !ed.hasGlobal) { v = null; return; }
      try { const r = await ed.global(); if (g === gen) { v = r; savedRev = rev; failed = false; } } catch (_) { if (g === gen) v = null; }
    },
    async send() {
      sendTimer = 0;
      const ed = getEd();
      if (!v || !ed) return;
      const g = gen, r = rev;
      let reply;
      try { reply = await ed.global(v); } catch (_) { if (g === gen) fail("send"); return; }
      if (g !== gen) return;                                  // the connection ended meanwhile
      if (r === rev) v = reply;                               // otherwise a newer edit is waiting to be sent: keep it
      s.scheduleSave();
      note();
    },
    scheduleSave(delay = saveDelay) { clearT(saveTimer); saveTimer = setT(s.save, delay); },
    async save() {
      saveTimer = 0;
      const ed = getEd();
      if (!ed) return;
      const g = gen, r = rev;
      let st;
      try { st = await ed.commit(); } catch (_) { if (g === gen) fail("save"); return; }
      if (g !== gen) return;
      if (st) { fail("save"); return; }                       // the pedal answered that it could not write
      failed = false;
      savedRev = Math.max(savedRev, r);                       // saved only up to the revision that was written
      note();
    },
    retry() { failed = false; note(); return s.save(); },
    reset() { gen++; v = null; clearT(sendTimer); clearT(saveTimer); sendTimer = saveTimer = 0; failed = false; savedRev = rev; },   // disconnect, or another device
  };
  return s;
}

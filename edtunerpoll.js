// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket editor: the Stage tuner's polling (RANKED-UPDATES 31), apart from the page that draws it.
// One read in flight at a time (the transport serialises and retries requests, so a slow pedal would otherwise queue old readings);
// a reading that arrives after the tuner was closed, or after another open, is dropped and cannot repaint or reopen anything;
// closing or a disconnect stops the timer at once.
export function createTunerPoll({ getEd, onReading, onChange, setI = setInterval, clearI = clearInterval, every = 160 }) {
  let tuning = false, busy = false, gen = 0, tick = 0;
  const s = {
    get tuning() { return tuning; },
    get inFlight() { return busy; },
    async poll() {
      const ed = getEd();
      if (!tuning || !ed || busy) return;
      const g = gen;
      busy = true;
      try {
        const t = await ed.tuner();
        if (tuning && g === gen) onReading(t);
      } catch (_) { /* a missed reading: the next one comes */ } finally { busy = false; }
    },
    async start() {
      const ed = getEd(), g = ++gen;
      if (!ed) return;
      tuning = true;
      try { await ed.tuner(true); } catch (_) { /* the pedal did not answer: the readings will say */ }
      if (g !== gen) return;                                 // closed, or opened again, while it was opening
      if (onChange) onChange();
      clearI(tick); tick = setI(s.poll, every);
    },
    async stop() {
      const ed = getEd();
      gen++; tuning = false; clearI(tick); tick = 0;
      try { if (ed) await ed.tuner(false); } catch (_) { /* the pedal leaves the tuner itself when the editor goes quiet */ }
      if (onChange) onChange();
    },
    drop() { gen++; tuning = false; clearI(tick); tick = 0; },   // the connection ended: nothing to tell the pedal
  };
  return s;
}

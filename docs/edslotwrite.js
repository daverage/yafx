// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket web editor: writing several slots in one flash write, and what happens when it goes wrong.
// The pedal's reply can be lost after it applied the operation (a dropped slot or COMMIT answer), so a failure is either
// "refused" (the pedal said no: nothing of that step happened) or "uncertain" (no answer: it may have happened). Either way every
// slot that may have been touched goes back to what it held, and a commit that was sent is repeated on the restored bank, so the
// pedal's memory ends up as one known state; if that cannot be confirmed the error says so.
// (c.frozen: the frozen amps a preset from a file brings, docs/pxfrozen.js: written right before it)
import { placeFrozen } from "./pxfrozen.js";
export async function applySlotChanges(ed, changes, before, cat) {
  let attempted = 0, committed = false;
  try {
    for (const c of changes) {
      const q = c.frozen ? await placeFrozen(ed, c.preset, c.frozen, cat) : c.preset;
      attempted++;                                    // counted before the call: a lost reply may follow an applied put
      let r;
      try { r = await ed.slotPut(c.slot, q, false); } catch (e) { e.uncertain = true; throw e; }
      if (r) { attempted--; const e = new Error(`refused:${c.slot}`); e.refusedSlot = c.slot; throw e; }
    }
    committed = true;
    let r;
    try { r = await ed.commit(); } catch (e) { e.uncertain = true; throw e; }
    if (r) { const e = new Error("the pedal could not write its memory"); e.commitFailed = true; throw e; }
  } catch (e) {
    let unconfirmed = false;
    for (const b of before.slice(0, attempted)) {
      try { if (await ed.slotPut(b.slot, b.saved ? b.preset : null, false)) unconfirmed = true; } catch (_) { unconfirmed = true; }
    }
    if (committed) {                                  // the commit went out: the flash may hold the new bank. Write the restored one.
      try { if (await ed.commit()) unconfirmed = true; } catch (_) { unconfirmed = true; }
    }
    e.restored = !unconfirmed;
    if (unconfirmed) e.message += " The pedal's memory could not be confirmed; read the presets again before relying on them.";
    throw e;
  }
}

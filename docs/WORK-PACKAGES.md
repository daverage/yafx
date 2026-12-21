# YAFX work packages

Design spec and progress record for the next stretch of work after 0.18.1 (`0b481b0`). Derived from the review in [REVIEWS.md](REVIEWS.md), checked against the source, [RANKED-UPDATES.md](RANKED-UPDATES.md) (tickets 1 to 41) and the hardware findings recorded so far.

**How to use this file.** Take one WP at a time. Set its status when work starts and when it ends, and add a line to the [progress log](#progress-log) with the date, commit and evidence (test name, board result, listening note). A WP is only Done when its "Done when" line is met. Host results and board results are recorded separately; a host pass never closes a board item.

**Status values:** Open · In progress · Done (host) · Done (board) · Dropped (with reason).

## Summary

| WP | Title | Needs pedal | Depends on | Status |
|---|---|---|---|---|
| A1 | Preset import validation | No | none | Done (host), partial: see log |
| A2 | Parameter migration across versions | No | A1 | Done (host), files below v100 only; pedal store not migrated, by decision |
| A3 | Bank-import confirmation | No | none | Done (host) |
| A4 | Documentation cleanup | No | none | In progress (first item only) |
| B1 | Cost-prediction check against measured chains | No | none | Done (host) |
| B2 | Worst-case effect costs | Yes | none | Open |
| B3 | Full audio-deadline timing (ticket 26) | Yes | none | Open |
| C1 | Idle skipping in the other banks | Yes (validate) | B1 | Open |
| C2 | Playing-cost profiling of the top effects | Yes | B2 | Open |
| C3 | Shared pitch tracking | Yes | C2 | Open, optional |
| D1 | Parallel routing: design note | No | none | Open |
| D2 | Parallel routing: phase and latency check | Host first | D1 | Open |
| D3 | Parallel routing: engine and preset format | Yes (validate) | D2 | Open |
| D4 | Parallel routing: cost and shedding | Yes | B1, D3 | Open |
| D5 | Parallel routing: editor UI and factory presets | No | D3 | Open |
| E1 | Hold or sustain for the synth voices | Yes | D3 optional | Open, undesigned |
| E2 | Freeze | Yes | C2 | Open, undesigned |
| E3 | Feedback simulator | Yes | none | Open, undesigned |

Order: A1, A2 → B1 → A3, A4 → C1, C2 (B2 alongside) → D1, D2 → D3 to D5 → E.

## Guiding decisions

- **Lowering the cost of effects is the lever, not making the chip faster.** Gains so far came from per-effect algorithm changes (Detune 45 to 20 %, Harmonizer 22.5 to 10.8 %, Poly Octave 45 to 38 %, Fuzz Face 15 to 10 %) and from the cabinet on the FFT unit (about 14 to 3 to 4 %). Float multiply-accumulate in the filter banks, a higher clock and vector-unit tricks have not paid.
- **Headroom buys combinations, not better sound by itself.** The pedal sheds the heaviest block at 85 % load. Parallel routing makes the budget tighter, so B and C come before D3.
- **Pitch quality is not traded for CPU.** The owner judged YAFX pitch far better than UltraRig's. Any cheaper or alternative pitch path is optional and must not replace the current one without a listening win.
- **Every efficiency change** passes `tests/equiv.sh` (or has its differences explained), keeps both PX_RUNS modes working, and is listened to. Engine changes need `make wasm`.
- **Never write to a pedal without the owner's instruction.** Dry-run first (see the openpocket-flash skill).

## Dropped or not pursued

| Idea | Reason |
|---|---|
| Macros, scene morphing | Owner not interested |
| Setlists, reusable per-effect presets | Owner not interested |
| Higher clock (372 MHz and up) | Crashed twice on the owner's BlackBox on Acoustic; stay at 360 |
| Float multiply-accumulate in the bank loops | Bit-identical, no gain, measured on the pedal |
| Vector unit for ERB banks or pitch correlation | Recursive filters do not batch along time; the earlier test had a timing spike and changed 49 of 512 alignment decisions. Do not retry without new evidence |
| FFT-based autocorrelation for tuner, Mono Synth, Smart Harmony | Trackers are already downsampled and spread; large rewrite, uncertain gain |
| Spectral (UltraRig-style) pitch shifter | Large build; only ever as an optional mode |
| Cabinet IR precalculation | Saves activation time only (cabinet block is 45 µs, 3.1 % of a block) |
| Short delay, MIDI clock, tap tempo | The delay was deliberately removed; revisit only if a tempo-based effect is added |
| Multiband noise reducers | Rejected on real noise |

---

## A. Bug fixes

### A1 · Preset import validation

**Problem (confirmed in source).** `docs/pxedit.js` `parsePresetFile` accepts any `format: "openpocket-presets"` file. In the block loop an unknown type only pushes a warning and keeps the slot's current type (`t = q.type[i]`); the file's five parameters are then still applied to it. The same file gives different sounds depending on the preset it lands on.

**Design.**
- Validate the whole file first (blocks, types, parameter counts, scene data). Apply nothing if validation fails, or apply only after the user accepts a listed conversion.
- Add a YAFX format marker with a catalogue or firmware version. Keep reading the existing `openpocket-presets` files and the known historical layouts the importer already converts (RETIRED_SYN, POLY OCTAVE 2, SIXPENCE, MOVED blocks).
- An unknown type must skip that block's parameters, never reuse the existing model.
- Exports write the new marker.

**Done when.** A test imports a file with an unknown drive type onto two different presets and leaves both unchanged, with a clear message. Old valid exports still import identically. `node tests/test_editor_logic.mjs` and `tests/test_editor.mjs` pass.

**Files.** `docs/pxedit.js`, `docs/edpresets.js`, tests.

### A2 · Parameter migration across versions

**Problem.** 0.18.1 reuses numbers for controls with new meanings: Fuzz Face PICKUP became TONE (tickets 36 and 37), Hammond PERC became RELEASE (ticket 38).

**Design.** A per-type migration table keyed by firmware or catalogue version, applied on import and (where the pedal converts its own store) on first boot. Each replaced control gets a sensible default. After an update, the editor lists the presets whose meaning changed.

**Done when.** Tests cover old values for each changed control and the resulting new values. The affected-presets list appears after a version change.

**Open question.** Whether the pedal's own store needs a migration too, or only imported files.

### A3 · Bank-import confirmation

**Claim to verify first.** The review says a backup containing factory slots can reset a customised slot without that slot being counted in the confirmation (`docs/edpresets.js`). I did not verify this. Reproduce it with the editor's real import function and a mocked pedal state before changing anything.

**Done when.** Either the claim is disproved and recorded here, or the dialogue names every customised slot that will be overwritten or reset, with a test.

### A4 · Documentation cleanup

- Remove outdated status lines in `RANKED-UPDATES.md` (the "All items start open" and working-tree notes against later results).
- README: the amp statement versus Continuum.
- OpenPocket headings in the user guides; keep attribution and technical identifiers where compatibility needs them.
- Separate historical research, current behaviour, experimental features and release-qualified results.
- Detune: record whether final-release board validation and listening are done.

**Done when.** Review only.

---

## B. Measurement

### B1 · Cost-prediction check

**Problem.** Ticket 27 and the notes say 14 of 130 random chains caused load shedding and some were below the editor's 85 % warning, yet another note says no case was missed. `tools/cost_validate.mjs` uses the plain sum; the editor uses `costFit` in `docs/edcost.js`. The evidence does not say how well the real editor warning predicts shedding.

**Design.** Run the editor's actual `costFit` over every measured chain. Report correct warnings, false alarms and misses, with the worst offenders. If it misses overloads, adjust the estimate (for example for two-core fallbacks or shared costs) and re-check. Then consider a suggestion line ("switching X to Y saves about N %").

**Done when.** A table in this file lists the three counts, and a test fails if a measured shedding chain is not warned.

**Result (2026-12-21).** The editor's real estimate (`costFit` summed with the idle load) over the 130 chains measured on 2026-12-19 (kept in `tests/data/cost_chains.json`; 14 were shed):

| Warn from | Warned correctly | Missed | False alarms |
|---|---|---|---|
| 85 (the old warning) | 10 | 4 | 1 |
| 80 | 13 | 1 | 2 |
| 78 | 14 | 0 | 4 |
| **75 (now `WARN_AT`)** | 14 | 0 | 6 |

The earlier note ("no chain the pedal sheds is missed") was wrong for the warning: the missed chains had estimates of 79, 81, 81 and 83 (Hammond and Poly Octave at the table's mid-range figure, which was over the real load in the chain, and the load shown is after shedding). The estimate runs up to a few points off, so the warning now starts at 75 while the pedal still sheds at 85 (`LOAD_LIMIT`). A new test in `tests/test_editor_logic.mjs` fails if a measured shed chain is not warned. Not done: a "switching X to Y saves about N %" suggestion line; the data is from a single pedal and 130 chains, so remeasure after engine cost changes.

### B2 · Worst-case effect costs (board)

Measure the top effects (POG, Poly Octave, Lowest Octave HQ, Smart Harmony, Hammond, Mono Synth, Ensemble) at extreme settings, with hard attacks and in mixed chains. Ticket 27 only covers default settings. Record the readings here.

### B3 · Full audio-deadline timing (board, ticket 26)

`dsp_block` covers only part of a service interval (about 1.45 ms at 64 frames). Measure the full path with USB audio, Bluetooth MIDI, rapid preset changes, editor activity, screen redraws and the one-core fallback. `tools/timing.mjs` and the PING histogram already exist. The 2026-12-19 sweep (52 presets, no late block) is the baseline; the RAM-code window had 928 B free.

---

## C. Efficiency

Rules for all: the old and new engines compare with `tests/equiv.sh`; board cost is read with `tools/cost_table.mjs`; record before and after in the progress log.

### C1 · Idle skipping in the other banks

Mono Synth skips synthesis at rest (ticket 03 partly done). Hammond, Poly Octave, Ensemble, Choir and the other bank synths do not. Keep onset detection, release tails and first-note timing. Savings only appear when the effect is quiet, so this helps playing cost less.

**Done when.** Idle block cost is lower on the host benchmark (`tests/engine/bench_idle.c` style), first-note timing is within 3 samples of the old code, and the board sweep shows no change when playing.

### C2 · Playing-cost profiling

Start with POG Octave HQ (40.2 %), Poly Octave (37.3 %), Smart Harmony (31.3 %), Hammond (30.8 %) and Mono Synth (28.3 %). Find work repeated across bands or voices, the pattern behind the Detune and Harmonizer savings. Output: a table of cost per stage per effect and a ranked list of candidates, before any code change.

### C3 · Shared pitch tracking (optional)

Mono Synth, Smart Harmony and the tuner each track pitch. Test whether a shared tracker gives identical results. Only attempt after C2 shows the tracker is a meaningful share, and only if `equiv.sh` shows identical output or the difference is listened to and accepted.

---

## D. Parallel routing

Goal: let a preset split the chain into two paths and merge them, using the existing effect catalogue. Examples: guitar plus bass; a synth pad under clean guitar; clean attack plus parallel fuzz.

### D1 · Design note

Questions to settle in writing before any code:
- One split and one merge only. Where do they sit relative to the per-preset `order[]`? Each block carries an A or B assignment.
- Per-branch level and a blend control; are they per scene?
- What happens with the first block after the merge, and with blocks that exist once (for example Valve, cabinet, limiter)?
- Preset and scene storage: bytes per preset, migration of existing presets (all on A, no split).
- MIDI: no new CCs in the first version.
- Effects that exist once and cannot run twice: how the editor prevents the same block being on both branches.

### D2 · Phase and latency check

Mixing a pitch-shifted branch against a dry branch can cause timing and tone problems. Measure the added delay of each pitch effect on the host and decide: compensate on the dry branch, or document per effect. Include Poly Octave, POG, Lowest Octave HQ, Harmonizer, Detune, Pitch Shift. Output: a latency table and a compensation rule.

### D3 · Engine and preset format

Add the routing to `px_dsp.h` and `px_dsp.c`, the preset model and the editor protocol (`docs/EDITOR-PROTOCOL.md`), with migration. Preserve sound for every existing preset: `tests/equiv.sh` must show all current presets bit-identical when no split is set. Run `make wasm`.

### D4 · Cost and shedding

`docs/edcost.js` must sum the cost of both branches. The shed order must handle both (heaviest block first, across branches). Check the one-core fallback. Depends on B1 so the estimate is trustworthy.

### D5 · Editor UI and factory presets

Branch view in the editor, assignment per block, branch levels and a cost bar. Three factory presets from the examples above. `tests/test_editor.mjs` and the page tests cover the new UI.

---

## E. New effects

None is designed. Choose one, write a short spec here (controls, cost target, memory), then build. Ordered by fit with the existing engine:

1. **E1 Hold or sustain for the synth voices.** Hold the voice's internal state while still accepting guitar. Waveform-following voices may need resynthesis.
2. **E2 Freeze.** Capture and sustain a chord. Needs spectral work and a resource test next to the cabinet's FFT use; do C2 first.
3. **E3 Feedback simulator.** Controlled harmonic feedback using the existing pitch detection.

Other ideas from the review (auto-double, reverse swell, envelope-controlled pitch, shimmer, resonator) are parked.

---

## Progress log

Add the newest entry at the top.

| Date | WP | Result | Commit | Evidence |
|---|---|---|---|---|
| 2026-12-21 | A4 | Only the RANKED-UPDATES status line fixed. Left for the owner to judge: README amp statement vs Continuum (the README says no amp or cabinet blocks; Continuum is a drive type, so I found no contradiction to fix), OpenPocket headings in the guides, and the Detune validation note. | see git log | review only |
| 2026-12-21 | A3 | Claim confirmed from source: in `importFile`, `lost` was built from the player's entries only, so a factory entry over a customised slot reset it without being counted or listed. New pure `planImport` in `docs/pxedit.js` counts every saved slot that is replaced or reset; the dialogue lists factory entries too. Reproduced as a unit test of the plan, not through the DOM dialogue. | see git log | `tests/test_editor_logic.mjs` (bank import) |
| 2026-12-21 | A2 (correction) | The first A2 commit was wrong for released data: v0.18.1 already has TONE and RELEASE and still writes `v: 100`, so a v100 file or a store saved on 0.18.1 holds the new meanings, and migrating it would overwrite the player's own values. File migration now applies only below v100 (0.18.0 files, which also say v100, are left as they are, as 0.18.1 already did); exports stay v100. A pedal-store migration was written (a mark in header pad[1] bit 2, migrated once at boot, tested in `test_store.c`) and not applied, for the same reason: the store has no firmware version, so 0.18.0 and 0.18.1 stores cannot be told apart. The patch is in the git-ignored `.agent-state/a2-store-migration.patch`. Decision for the owner: leave it, or apply it knowing it resets TONE and RELEASE on presets saved with 0.18.1. | see git log | `tests/test_editor.mjs` A2 cases |
| 2026-12-21 | B1 | Warning moved from 85 to 75 (`WARN_AT` in `docs/edcost.js`, used in `edsound.js`): 14 of 14 shed chains warned, 6 false alarms, against 10 of 14 and 1 before. Measured chains stored in `tests/data/cost_chains.json`. | see git log | `tests/test_editor_logic.mjs` |
| 2026-12-21 | A2 | `PARAM_MIGRATIONS` in `docs/pxedit.js`: files older than v101 get Fuzz Face TONE 100 (was PICKUP) and Hammond RELEASE 5 (was PERC), in the preset and both scenes; each is listed in the import notes; exports are v101. Not done: the pedal's own store has no per-preset version, so saved presets still read old PICKUP/PERC as TONE/RELEASE. Fixing that needs a store version and a firmware migration (board-validated, owner's decision). | see git log | `tests/test_editor.mjs` A2 cases pass |
| 2026-12-21 | A1 | An unknown type now leaves the whole block unchanged (type, on/off and settings) with a message; exports carry `app: "YAFX"`. Not done: validate-the-whole-file-first and the catalogue/firmware version marker (would let a conversion list be offered; fold into A2). | not committed | `tests/test_editor.mjs` (new A1 cases on two presets), `test_editor_logic.mjs` pass; page test not run (Playwright missing) |
| 2026-12-21 | none | Document created from the review | not committed | none |

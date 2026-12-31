# YAFX work packages

**0.19.14 maintenance freeze.** New features and speculative optimisations are parked, except the [DSP optimisation sprint](research/DSP-OPTIMISATION-SPRINT.md) the owner opened on 2026-12-28. The summary supersedes the original plans and dated trial notes below. The browser editor over Bluetooth shipped in 0.19.7 as an alpha. USB remains the reference. Phone reliability, listening checks, nonlinear effect reamp accuracy and Pocket X hardware verification remain open.

Design spec and progress record for the next stretch of work after 0.18.1 (`0b481b0`). Derived from the review in [REVIEWS.md](research/REVIEWS.md), checked against the source, [RANKED-UPDATES.md](RANKED-UPDATES.md) (tickets 1 to 41) and the hardware findings recorded so far.

**How to use this file.** Take one WP at a time. Set its status when work starts and when it ends, and add a line to the [progress log](#progress-log) with the date, commit and evidence (test name, board result, listening note). A WP is only Done when its "Done when" line is met. Host results and board results are recorded separately; a host pass never closes a board item.

**Status values:** Open · In progress · Done (host) · Done (board) · Dropped (with reason).

## Summary

| WP | Title | Needs pedal | Depends on | Status |
|---|---|---|---|---|
| A1 | Preset import validation | No | none | File and destination validation in 0.19.14. Exports carry firmware and layout versions. |
| A2 | Parameter migration across versions | No | A1 | Host tests and BlackBox conversion round trip complete (F1). |
| A3 | Bank-import confirmation | No | none | Done (host) |
| A4 | Documentation cleanup | No | none | Current guides and status reconciled in 0.19.14. |
| B1 | Cost-prediction check against measured chains | No | none | Done (host) |
| B2 | Worst-case effect costs | Yes | none | Measured on BlackBox. See 0.19.10–12 and [cost data](pxcost.js). |
| B3 | Full audio-deadline timing (ticket 26) | Yes | none | Partial. DSP timing is measured separately from the full interrupt deadline. |
| C1 | Idle skipping in the other banks | Yes (validate) | B1 | Parked. Idle skipping declined. |
| C2 | Playing-cost profiling of the top effects | Yes | B2 | Measured on BlackBox. See the December 24 optimisation log. |
| C3 | Shared pitch tracking | Yes | C2 | Parked. Shared algorithm, independent tracking per signal path. |
| D1 | Parallel routing: design note | No | none | Implemented through D3–D5. |
| D2 | Parallel routing: phase and latency check | Host first | D1 | Done (host) |
| D3 | Parallel routing: engine and preset format | Yes (validate) | D2 | Done in the engine, store and protocol 22; flashed and tried by the owner (see the 2026-12-21 D5 log entry) |
| D4 | Parallel routing: cost and shedding | Yes | B1, D3 | Automatic recovery verified on BlackBox. Audible crackling near 85% remains unconfirmed. |
| D5 | Parallel routing: editor UI and factory presets | No | D3 | Done: editor UI, and factory slots 27-29 (PAD + CLEAN, PARALLEL FUZZ, GUITAR + OCT; 5f82773). The owner's pedal keeps its own presets in those slots |
| G1 | Per-scene effect types (owner rule 2026-12-21) | No | none | Done (host), protocol 23; running on the BlackBox at 0.19.11 (protocol 24), stored scene data read back; a type change per scene not judged by ear |
| F1 | Preset conversion moves to the web app (owner rule 2026-12-21) | Partly | A2, D3 | Done (host): firmware, `convertStore`, installer backup and restore (F1b); run on the BlackBox on 2026-12-24 (see log): 0.18.1 flashed, bank read, 0.19.12 flashed, 2 of 2 converted presets written back, bank identical; found and fixed the "v0.18.1" version bug (0.19.13) |
| E1 | Hold or sustain for the synth voices | Yes | D3 optional | Parked, outside the freeze. |
| E2 | Freeze | Yes | C2 | Parked, outside the freeze. |
| E3 | Feedback simulator | Yes | none | Shipped as FEEDBACK in 0.19.3. |
| E4 | Drive: Rat | Yes (cost, ear) | freeze work settled | Open (owner, 2026-12-30) |
| E5 | Drive: Big Muff | Yes (cost, ear) | E4 | Open (owner, 2026-12-30) |
| E6 | Drive: a crunch pedal (Guv'nor) | Yes (cost, ear) | E4 | Open: a proposal, the owner to confirm the pedal |

Original order: A1, A2 → B1 → A3, A4 → C1, C2 (B2 alongside) → D1, D2 → D3 to D5 → E.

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
| Higher clock (above 396 MHz) | 396 MHz is a setting, on by default (branch full-pedal, 2026-12-29), with recovery to 360 after a crash, a hang or a lost second core. Not higher, and no higher voltage. One BlackBox at room temperature; a Pocket X, a warm pedal and long Bluetooth use at 396 are untested |
| The second core started again while playing (v107) | Removed 2026-12-29: failed 9 of 9 on a BlackBox (no answer, or a crash in the engine), also with every interrupt off. It stays off until the pedal is switched off and on |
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

**Status: written 2026-12-21, for the owner's review before D2.** Checked against `px_engine_part` (`engine/px_dsp.c`), `px_store.h` and `px_scene.h`.

**How the engine runs today.** One mono buffer `xb` goes through the blocks named by `order[]` (skipping those switched off), each working in place over the 64-frame block. The input stage (DC block, global high-pass, hum, Valve) comes first. The output stage (master, global EQ, limiter, leveller, cabinet and room) comes after. Neither is a block, so each exists once whatever the routing.

**Model: one split, one merge, over the existing blocks.**
- The preset gets `split` and `merge`, two positions in `order[]` with `split < merge`. `split = 0` means no routing. Blocks before `split` and from `merge` on are on the common path.
- Each block between them is on A or B (default A). A blocks run in `order[]` order on `xb`; B blocks run in order on a copy `xb2` taken at the split. At the merge the engine writes `xb = gA * xb + gB * xb2`.
- Every block still exists once with one type, so the same effect can never run on both branches. The editor needs no rule for it. Two instances of one effect (two pitch shifters) is not possible and is not a goal; the 10 blocks are the limit.
- **GATE stays common and before the split.** It carries the anti-denormal offset and its detectors read the input; the editor puts it before `split` and refuses to move it behind. BST, DRIVE and the others may go either side.
- **Levels:** `gA` and `gB`, each 0..100, 80 = unity, 100 = +6 dB, 0 = silent, patch level (scenes share them). A scene can still silence a branch by switching its blocks off, which scenes already do. Summing two correlated branches can reach +6 dB, so the defaults and any trim at the merge are chosen by ear in D3, not here.
- No routing means the engine takes exactly today's path: `tests/equiv.sh` must stay bit-identical for every existing preset (D3's gate).

**Storage.** The preset slot is full (112 bytes: 94 preset, mark, gestures, valve, volume, mode, learn, footswitches), and growing it moves the sector plan (sector 0 holds 34 slots under the loader's record area at 0xF00). So: pack the routing into spare bits of bytes that already exist, behind `px_routing_pack/unpack`, and add no bytes.
- Branch B flag: bit 1 of each `on[b]` byte (the engine only tests it for zero, so `on` is masked on load and saved as 0/1 + flag).
- `split`, `merge`: the high nibbles of two `order[]` bytes (block ids use 4 bits); `gA`, `gB`: bit 7 of the `type[]` bytes is free (types are below 128) but 14 bits are not enough in 10 bytes. Cheaper: store `gA`, `gB` as 4-bit steps (16 levels, unity at 12) in order[] high nibbles and keep `split`/`merge` in 3 bits each of type[] bit 7. D3 decides the final layout and checks it with a store test.
- Downgrade: an older firmware reads `on[b]` as non-zero and runs the chain in series. Nothing breaks; the sound differs.
- Scenes: types and order are the patch's, so routing is the patch's. The scene record is unchanged.
- Migration: a preset with the bits zero is "no routing". No store migration is needed.

**Editor protocol.** A capability bit in INFO; PUT, SLOT_PUT and GET append a 4-byte routing record after the preset, the way the scene record follows. A pedal without the bit never receives it; the editor hides the routing view.

**MIDI.** No new Control Change in the first version. Presets switch routing by being selected.

**Open questions for D2 to D5.**
- Whether pitch effects need delay compensation on the dry branch (D2 measures it).
- The unity and headroom at the merge (D3, by ear).
- Whether a block's own wet/dry mix (many pitch effects have MIX) already gives what the player wants without routing. Parallel routing matters most for DRIVE or BST on one branch with a clean path on the other, which MIX cannot do.
- RAM: `xb2` is one 64-float buffer (256 bytes of data). The RAM-code window (928 bytes free on the last sweep) is code, not data; D3 checks the data section against the linker map.

### D2 · Phase and latency check

**Done (host) 2026-12-21.** The probe is `tests/engine/latency_probe.c` (`cc -O2 -Iengine tests/engine/latency_probe.c firmware/px_math.c -lm -o build/latency_probe && build/latency_probe [rate]`). A plucked note (110 and 220 Hz, 0.4 s decay) goes through the PITCH block on its own at 44.1 kHz, the pedal's rate. It prints how long after the input's onset the output passes 10 % and 50 % of its peak. Each effect was measured wet only and with its dry path only. This is the onset of the sound, not a steady-state group delay.

| Effect (voice) | Onset to 10 % (ms) | Onset to 50 % (ms) |
|---|---|---|
| Dry path of every pitch type, and any type at MIX 0 | 0.0 | 0.0 |
| Pitch Shift +12 / Whammy +12 | 0.5 | 0.5 |
| Harmonizer, Detune, Smart Harmony (wet) | 0 to 0.1 | 0.3 to 1.0 (Smart Harmony 110 Hz: 7.2) |
| Pitch Shift −12, Bass Sim | 2.2 | 2.3 to 2.5 |
| Octaver −1 / −2 | 1.8 to 2.3 | 6.2 to 11.6 |
| Lowest Octave HQ −1 / +1 | 3.0 to 7.3 | 4.7 to 18.8 |
| POG −1 / +1 / +2 | 8.0 to 17.1 | 14.3 to 31.2 |
| Poly Octave −1 / +1 / −2 | 9.7 to 18.6 | 14.9 to 28.9 |

The HQ banks vary with the note and the rate (Poly Octave −1 at 110 Hz reads 21 ms at 44.1 kHz and 46 ms at 48 kHz, in the 50 % column), so read these as "10 to 30 ms, longer on low notes".

**Finding.** The dry path through every pitch block is not delayed: with the voices off the output is the input, sample for sample, and a voice that is switched off adds nothing. Only the pitched voices are late, and they are late by the same amount in series today. So splitting into A and B adds **no new delay between the branches**: branch A carries the guitar at once, and branch B carries its own dry signal at once and its pitched voices late, exactly as they sound inside the block.

**Rule.** No delay compensation on the dry branch. The editor documents "the octave voices come in 10 to 30 ms after the note" once, where it already explains the HQ pitch types. Compensating would delay the player's own attack, which is the thing parallel routing is meant to keep. Open for D3: any non-pitch block that delays its dry path (the chain's other blocks were not measured here); if one exists, it needs the same check before it can sit alone on a branch.

### D3 · Engine and preset format

Add the routing to `px_dsp.h` and `px_dsp.c`, the preset model and the editor protocol (`docs/EDITOR-PROTOCOL.md`), with migration. Preserve sound for every existing preset: `tests/equiv.sh` must show all current presets bit-identical when no split is set. Run `make wasm`.

### D4 · Cost and shedding

`docs/edcost.js` must sum the cost of both branches. The shed order must handle both (heaviest block first, across branches). Check the one-core fallback. Depends on B1 so the estimate is trustworthy.

### F1 · Conversion in the web app, none on the pedal

**Rule (owner, 2026-12-21):** converting presets is the web app's job, at firmware update time or in the editor. The installer backs up the pedal's presets, checks them, converts those that need it, flashes, and writes them back. Only stores from 0.18.0 and up are supported. The pedal keeps no conversion code and does not bypass retired types.

**What this removes from the firmware:** `px_preset_canonical`, `px_block_canonical`, `syn_canonical`, `px_scene_canonical`, `st_migrate_params` with `ST_MIG`, and the retired-type handling (`px_type_retired`, tombstone bypass in `px_engine_part`, `px_type_canonical` calls in the engine). Together about 1.3 KB of flash plus a few RAM-code bytes; it does not free the RAM-code window by itself, but it removes dead paths and the need to keep tombstone enum entries working.

**What 0.18.0 and up needs from the app:** the types retired before 0.18.0 are out of scope. The conversions left are the ones since 0.18.0: the Fuzz Face PICKUP to TONE and Hammond PERC to RELEASE meanings (`PARAM_MIGRATIONS`, A2) and the new routing bytes (protocol 22; a missing routing means serial). Everything else a 0.18.x store holds is already current.

**Steps.** (1) In `docs/pxedit.js`: a pure `convertStore(slots, fromVersion)` that returns the converted presets and a list of changes, tested against stores saved by 0.18.0 and 0.18.1. (2) In the installer: read the pedal version first; refuse to convert below 0.18.0 and say so; back up to a JSON file the user keeps; flash; write the converted presets back with `SLOT_PUT`; verify by reading them back. (3) Firmware: `ed_take_preset` and `st_get` refuse a type that is out of range instead of converting it; delete the conversion code and its tests; `make wasm`; `equiv.sh`. (4) Open question for the owner: a store with an out-of-range type must not crash the pedal if the app was bypassed (flashed by the CLI, or an old store). The smallest safe rule is a bounds check that turns an invalid block off, not a conversion. Confirm this is acceptable.

### D5 · Editor UI and factory presets

Branch view in the editor, assignment per block, branch levels and a cost bar. Three factory presets from the examples above. `tests/test_editor.mjs` and the page tests cover the new UI.

---

## E. New effects

None is designed. Choose one, write a short spec here (controls, cost target, memory), then build. Ordered by fit with the existing engine:

1. **E1 Hold or sustain for the synth voices.** Hold the voice's internal state while still accepting guitar. Waveform-following voices may need resynthesis.
2. **E2 Freeze.** Capture and sustain a chord. Needs spectral work and a resource test next to the cabinet's FFT use; do C2 first.
3. **E3 Feedback simulator.** Controlled harmonic feedback using the existing pitch detection.

### E4 to E6 · Rat, Big Muff, crunch

Three more drives, one at a time. Cost target: near TS9 and KLON (9 to 11 % at 360 MHz, `docs/pxcost.js`); the Muff may need more. Names on the pedal are descriptive, not trademarks. New types go last in the DRV list, so saved presets keep theirs.

Method: write our own float C from the circuit; use the open-source models as references on the host (same DI, same settings), and for component values. Their C++ needs libraries and double precision the pedal cannot afford. Any code taken over keeps its author and licence in the file and in the notices.

| Source | Licence | Holds | Missing |
|---|---|---|---|
| [BYOD](https://github.com/Chowdhury-DSP/BYOD) `drive/mouse_drive` | GPL-3.0 | Rat clipping stage as a wave digital filter, all its component values | FILTER knob, output stage, the LM308's slew rate |
| BYOD `drive/big_muff`, `tone/BigMuffTone` | GPL-3.0 | Muff clipping stage (1 to 4 in a row, Newton, 4 or 8 rounds a sample) and the tone control; presets for Triangle, Ram's Head, Russian | |
| [mod-distortion](https://github.com/mod-audio/mod-distortion) | GPL-3.0 | Big Muff and DS-1 as plain C++, clipping oversampled | |
| [GxGuvnor](https://github.com/brummer10/GxGuvnor.lv2) | GPL-3.0 | Marshall Guv'nor: filters worked out by machine, one clipping table | readable circuit |
| BYOD `flapjack`, `king_of_tone`, `mxr_distortion` | GPL-3.0 | Hot Cake, King of Tone, MXR Distortion+ | |
| [chowdsp_wdf](https://github.com/Chowdhury-DSP/chowdsp_wdf) | BSD-3-Clause | the wave digital filter library | |
| [Rotten](https://github.com/KamikazeVildsvin/Rotten) | GPL-3.0 | a Rat's circuit files (KiCad) | no DSP |

- **E4 Rat.** DIST, FILTER, LEVEL. One gain stage whose bandwidth falls as the gain rises, hard diodes to ground, a one-pole FILTER. Add the LM308's slew limit and check by ear if it matters.
- **E5 Big Muff.** SUSTAIN, TONE, LEVEL. Two clipping stages, each with a filter in its feedback; the tone control mixes a low and a high path, which makes the mid scoop. Try a table in place of Newton's method.
- **E6 Crunch.** Guv'nor: DRIVE, BASS, MID, TREBLE, LEVEL: Marshall crunch in a box.

Done when: matches its reference on the host, measured on a pedal, judged by the owner's ear, level-matched, manuals and editor texts written.

Other ideas from the review (auto-double, reverse swell, envelope-controlled pitch, shimmer, resonator) are parked.

---

## Progress log

Add the newest entry at the top.

| Date | WP | Result | Commit | Evidence |
|---|---|---|---|---|
| 2026-12-30 | Level-matched amps and cabs (for 0.22.0) | The amps came back in 0.20.0 without an entry in the trim table: +11 to +16 dB over the guitar, NAM +8 to +12. New `AMP_DB`, `CAB_DB` measured behind the amps (`engine/px_trim.h`); SURF TWIN, FEEDBACK LEAD, NAM CLEAN and NAM LEAD levelled again. Saved presets: layout 102, `LEVEL_CHANGE` in `docs/pxedit.js` moves the patch volume of the preset and of each scene when a file or a backup from before 0.22.0 goes to a pedal at 0.22.0 or later (and back). `level_trim.py` audits AMP. Every other effect is bit-identical. Found on the BlackBox: the trained LEVELLER kept the corrections it had learned for the loud amps, and a raised volume adds to its target; so `lm_key` (`engine/px_train.h`) is new for sounds with AMP or CAB, and volumes are not converted with the leveller on. Load: 28 random chains with an amp, native amps within 7 points of the estimate. **Open:** listening. | not committed | `tests/test_editor.mjs` levels cases; `protected.sh --golden` (two hashes of a chain on SURF TWIN's volume renewed) |
| 2026-12-30 | YAFX 0.21.0 | Seven factory presets, the fitted FUZZ FACE, heavy amp chains on two cores, a shed effect leaves its level, new engine compiler, editor estimate (232 chains). The same engine and firmware, with 0.20.0 as its version, ran on a BlackBox: new presets 13 to 39 % load at 360 MHz, no late blocks. Open: loads at 396 MHz on this build, and a Pocket X | this commit | [plan log](research/OPTIMISATION-PLAN.md#log), `tests/data/cost_chains.json` |
| 2026-12-29 | full-pedal: the user's own NAM captures | Owner: people load other people's NAMs. 11 slots at 0xCA000, protocol 27, Your captures in the editor's NAM panel; 48 kHz captures fitted to 44.1 kHz in the browser (two real captures: 0.026 and 0.046 % error, 6 and 16 % unfitted). Two factory presets with NAM (30, 31). | branch `full-pedal`, uncommitted |
| 2026-12-29 | Trial: costs, vector unit and FFT cabinet measured on a BlackBox (branch full-pedal) | All 92 types measured again, on one path (NAM 45 %, 55 beside parallel paths). The editor's estimate now knows what the second core takes over (`docs/edcost.js` `relief`): error 11.5 -> 4.2 points rms over 80 chains, 4.3 on 25 new ones. The vector unit makes NAM slower in every mode: dropped. An FFT cabinet saves about 2 points for 13.5 KB of RAM: not built. With the safeguard held off, POLY OCTAVE + NAM + CAB + DLY runs at 83 % (peak 88) and with HALL at 89 (peak 97), no block late |
| 2026-12-29 | Study: captures made at 48 kHz (branch full-pedal) | On a computer, five built-in networks taken as 48 kHz ones: played as they are the error is 0.9 to 18 % (ESR); with the tap positions scaled to 44.1 kHz and the weights refitted, 0.3 % or less and within 0.4 dB in every octave from 80 Hz. Not tried on a real capture or on the pedal. Nothing built; the owner decides |
| 2026-12-29 | Trial: the vector unit for NAM, measured before building (branch full-pedal) | It can be made bit-identical and hardly slows the CPU (HARDWARE-HANDBOOK section 6). Estimate from those figures: 1 to 3 points per core when a layer's frames are only shared with the unit, 3 to 5 with a pipeline that keeps it busy across layers; not the 10 hoped for. Nothing built; the owner decides |
| 2026-12-29 | F1: the installer backs up, converts and puts back everything (owner's request, branch full-pedal) | `docs/pxstore.js`: `backupFile` (presets, footswitches, modes, global settings, training baseline, USB AUDIO, slot) and `restoreStore` (every entry through `presetFromJSON`; writes only what differs, reads it back; hands over other presets it finds first). `docs/install.html` keeps the file in the browser until it is back, so a resumed update restores too. `convertStore` and `convertPreset` are gone: one path converts. Firmware: `GLOBAL` takes the training's baseline (32 B). On the BlackBox: 0.19.15 to the 14-block trial, 9 of 9 presets, footswitches, settings and training back; a second run writes nothing. The MIDI channel cannot be read by the protocol. `tools/flash.mjs` does not do it |
| 2026-12-29 | Trial: CONTINUUM removed (owner's yes, branch full-pedal) | Its type number stays reserved; the pedal bypasses a stored one, the web app turns the drive off and says so. Frees flash and RAM code for the restored blocks. Every other effect bit-identical (its 8 stored hashes dropped from `tests/engine/protected_golden_blocks.txt`) |
| 2026-12-29 | Trial: the end of the chain on the second core (branch full-pedal) | `engine/px_tail.h`: AMP (not NAM), CAB, DLY, REV, MOD and EQ after an octave or a synth, one block late (1.45 ms). Loads on a BlackBox (guitar, settings 50, 6 s each): POLY+5150+CAB+DLY+HALL 56 (it shed a block before), PLATE 55, POG 56, TWIN 48 (was 72), chorus and SHIMMER 59, MONO 52, ENSEMBLE 65. POLY+NAM+CAB+DLY still sheds. 361 stress readings (knobs, blocks and octave on and off, 5150 / NAM, routing, saves while playing, preset changes): no late block, shed or lost core. Flash 580,896 of 581,564 B, 1,308 B RAM and 1,240 B RAM code free. Existing effects bit-identical (528 runs). Ideas to measure next: the cabinets as impulse responses on the FFT unit (3.1 % measured for the PA cabinet, against 5 % for CAB; 13.5 KB RAM), the vendor's hardware EQ (`JL_EQ`, 0x1E000, 20 float sections, driver `eq.c` in the SDK's `cpu.a`) | not committed | `tests/engine/tail_test.c` |
| 2026-12-29 | Trial: NAM split over two cores by layers (branch full-pedal) | `nam_pipe` plays the network one block late (1.45 ms); CPU1 runs layers between interrupts and still takes the banks' shares. Loads on a BlackBox, guitar, settings 50, short readings, mean (peak): NAM+CAB 49 (56); with NAM+CAB, MONO 61 (75), ENSEMBLE 69 (66), POLY OCT 78 (83), POG HQ 78 (80); POLY OCT+NAM+CAB+DLY+REV 80 (100). Longer readings of gate, octave, amp, cab, delay, reverb shed a block with POLY+NAM+HALL or PLATE, POG+NAM+HALL and POLY+5150+HALL or PLATE; POLY+TWIN+HALL fits, 72 (80). 336 stress readings: no late block, shed, bypass or lost core. Flash 578,740 of 581,564 B, 1,684 B RAM and 1,256 B RAM code free. Cost: the longest delay with NAM is 0.31 s. Open: a preset save while CPU1's worker runs, `docs/pxcost.js` | not committed | `tests/engine/nam_pipe_test.c` |
| 2026-12-29 | Trial: the original's amps, NAM, cabs, delays, reverbs and drives back (owner's request, branch full-pedal) | 14 blocks. Firmware 580,220 of 581,564 B, 1,444 B RAM and 2,936 B RAM code free. Existing effects bit-identical (528 runs). Found and fixed: AMP and CAB filters, and the amps' GAIN, jumped when a footswitch moved them end to end; they glide now. Open: the load on a pedal (NAM with a pitch or synth effect above all), `docs/pxcost.js` measured again, listening | not committed | `tests/run_tests.sh`, `tests/engine/fsx_click.c` |
| 2026-12-29 | DSP sprint, T4 and T5 | Bit-identical: the pitch shifters' splice search has a loop for each stride (Bass Sim's highest block 51 to 45 %, Pitch Shift's 42 to 37 %), the synth bank runs each band in two passes (0 to 0.8 points). After 0.19.15, not released | branch `dsp-synth-bank` | `equiv.sh HEAD`, `bs_par_test`, the suite |
| 2026-12-28 | DSP sprint, T1 and T2 kept | Owner: both on by default. On the BlackBox, measured separately: the tracker 1.5 to 2.8 points less for Mono Synth and Smart Harmony, FLUTE's stepped sines about 5 points less. Released in 0.19.15 |
| 2026-12-28 | DSP sprint, T2 and T3 | Mono Synth: one call for a sine and cosine (bit-identical); its slow sines and FLUTE's scoop stepped, behind `PX_MO_PHASOR` (default 0, within 0.0003 cent). Octave bank: a band's history side by side and the refresh out of the step loop, bit-identical, 11 to 14 % fewer instructions a step. BlackBox: POLY OCTAVE 3.2 and POG OCTAVE HQ 3.6 points lower; FLUTE 5 lower with `PX_MO_PHASOR`. T1's `PX_MO_BITS` lowers the mean 2 to 3 points but raises p99 by 5 to 10: rework. | not committed | `equiv.sh HEAD`, `wp4_erb_test`, `mono_test` |
| 2026-12-28 | DSP sprint, T1 | Owner opened a bounded optimisation sprint: plan, tasks and results in [DSP-OPTIMISATION-SPRINT.md](research/DSP-OPTIMISATION-SPRINT.md). First trial: the Mono Synth, Smart Harmony and Feedback tracker computes only the lags a one-bit correlation picks (`PX_MO_BITS`, default 0, off is bit-identical). On the host 20 to 42 of 178 lags, same pitch on five of six recordings (chords differ). One 48 kHz two-string case fails. Not measured on the pedal. | not committed | `equiv.sh HEAD`, `mono_bits_test`, `mono_overlap` |
| 2026-12-26 | USB comparison | The earlier host comparison omitted the BlackBox global cabinet IR and room reverb. With both captured and rendered, a fresh effects-off control measured −48.1 dB RMS error relative to wet (previously +2.1 dB). Re-rendering FUZZ FACE with those settings improved +2.8 to −10.7 dB. That residual needs investigation before claiming waveform equivalence for nonlinear effects. | 0.19.14 | 44.1 kHz, 30 seconds of leading silence, REAMP IN −5 dB and OUT 0 dB |
| 2026-12-29 | Buttons: press selects, hold edits; the blocks of each button (owner's design) | FX MOD AMP CAB DLY REV select and rotate their blocks, a hold opens the page; settings through HOME (HOME + FX MIDI, HOME + CAB footswitch mode, HOME, then FX Patch settings), HOME + PUSH BYPASS. Which block is on which button is a global setting, editor only (GLOBAL, protocol 25; flash 0x1EE0). | branch `footswitch-any-setting`, not committed | `uisim.c` face_buttons, `lightsim.c`, `test_store.c`, `test_editor.mjs`, `test_sim.mjs`, page tests; not on a pedal |
| 2026-12-30 | Freeze a chain: the editor's fits on the pedal (branch `freeze`) | 21 chains reamped on a BlackBox (0.22.903): mean load 45.9 -> 36.1 %, tone 0.64 dB off at full and 0.71 at -18 dB, loudness within 0.5 dB, as the host predicted. Light clean chains (TWIN, EQ > AC15) get dearer; NAM AC15 stays the weakest. The editor's load estimate now knows whether the Leveller is on (2 points). 2026-12-31: all 92 types measured again, 0.6 points from `docs/pxcost.js` on average and 2 at most, so the table was restamped. The page itself froze, kept and unfroze a chain on the real pedal. |
| 2026-12-30 | Freeze a chain, in the editor (branch `freeze`, not released) | The Valve, boost, drive, EQ and amp become one fitted amp in a capture slot, worked out in the browser in 96 to 155 s on an M5 Pro. EQ error on the owner's test recordings 0.74 dB, mean of five chains. Checked in Chromium against the simulated pedal, scenes and an own capture included; an editor-made freeze has not been on a pedal yet. [Design and results](research/FREEZE-CHAIN-DESIGN.md). |
| 2026-12-29 | Any setting on a footswitch (owner's exception to the freeze) | Each footswitch's press controls any setting, on / off, Valve, patch volume, path, BYPASS or scene, LATCH or MOMENTARY, on the pedal and in the editor (`firmware/px_fsx.h`, protocol 25). Stored in the scene sectors' spare bytes, so 0.19.15 still reads the store. Five levels that jumped now glide. | branch `footswitch-any-setting`, not committed | `test_store.c`, `uisim.c`, `test_editor.mjs`, `test_sim.mjs`, `fsx_click.c`, editor page test; not on a pedal |
| 2026-12-26 | Maintenance freeze | BlackBox 0.19.13 (0.19.14 changes only the firmware version string on the board). All 52 slots, three seconds each with editor polling every 50 ms after settling, peak DSP 84%, no late blocks, clips or shedding. All 52 patches passed the new parser. Twenty temporary A/B changes recalled the expected drive types. USB guitar playback through parallel HAMMOND, POLY OCTAVE and FUZZ FACE peaked at 92%. One block shed, then returned automatically after reducing load. No late blocks or clips in those checks. The saved bank was identical afterwards. These are telemetry and state checks, not listening tests. | 0.19.14 | USB MIDI and USB audio on BlackBox |
| 2026-12-21 | A4 | Only the RANKED-UPDATES status line fixed. Left for the owner to judge: README amp statement vs Continuum (the README says no amp or cabinet blocks; Continuum is a drive type, so I found no contradiction to fix), OpenPocket headings in the guides, and the Detune validation note. | see git log | review only |
| 2026-12-21 | A3 | Claim confirmed from source: in `importFile`, `lost` was built from the player's entries only, so a factory entry over a customised slot reset it without being counted or listed. New pure `planImport` in `docs/pxedit.js` counts every saved slot that is replaced or reset; the dialogue lists factory entries too. Reproduced as a unit test of the plan, not through the DOM dialogue. | see git log | `tests/test_editor_logic.mjs` (bank import) |
| 2026-12-21 | B1 | Warning moved from 85 to 75 (`WARN_AT` in `docs/edcost.js`, used in `edsound.js`): 14 of 14 shed chains warned, 6 false alarms, against 10 of 14 and 1 before. Measured chains stored in `tests/data/cost_chains.json`. | see git log | `tests/test_editor_logic.mjs` |
| 2026-12-21 | OPT 4 (no modulo in `erb_l_b2_t`) | The refresh index `at = (at + 6) % ERB_L_NB` ran per band and step; it is now an add and a conditional subtract (`pk_i` is always below the band count). Bit-identical (`equiv.sh` 520, `wp4_erb_test`, protected golden 936 + 400). **Pedal:** POLY OCTAVE 37.8 to 36.5, POG OCTAVE HQ 40.2 to 39.2 (about 1.3 and 1.0 points, 3 %); HAMMOND unchanged (29.7). The chip has no divide, so a modulo costs more than it looks. Next: look for other `%` and `/` in the per-sample loops. | kept | `cost_table.mjs --only` |
| 2026-12-21 | OPT 3 (split `erb_l_b2_t` into two loops) | Pass 1 the upper terms (t1, t2, POG voices), pass 2 the octave-down voices and phase state. Bit-identical (`equiv.sh` 520, `wp4_erb_test`, `bs_par_test`, protected golden 936 + 400). **Pedal: no gain, slightly worse:** POLY OCTAVE 37.8 to 38.3, POG OCTAVE HQ 40.2 to 40.8 (HAMMOND does not use this path). Reverted. The extra pass reloads `real`, `inv` and `power`, which costs about what the fewer spills save. Next: register accumulation (k outer, i inner) and the refresh test out of the loop. | reverted | `cost_table.mjs --only` |
| 2026-12-21 | OPT 2 (where POLY OCTAVE spends it) | New opt-in firmware flag `OPT_PROF` (`px_audio.h` `wp4_after`, `openpocket.c` `ed_prof`) and `tools/opt_prof.mjs`: moving averages of the master and helper times per pass, read through PING. **Poly Octave on the pedal, per 64-sample call (16 bank steps = 1451 µs), µs:** pass 1 (B1, the bands' filters and level followers) master 113.6, helper 120.7, wait at the join 11; pass 2 (B2, the voices) master 272.5, helper 287.5, wait 17; whole bank 487.6 (33.6 % of the block). So the two cores are balanced (waits are 6 % of the bank) and the split (m = 17 of 36) is right. B2 costs 1.0 µs (about 360 cycles) per band and step, B1 0.42 µs: B2 is the target. POG and the synths show the same pass times. **Disassembly of `erb_l_b2` (1466 bytes, `objdump` in the build image):** the loop keeps about 30 values on the stack (every other instruction loads or stores `[sp+n]`): the core has 16 registers and the floats share them, so the cost is spills, not arithmetic. Ideas to try next, each bit-identical: split B2 into two loops with fewer live values (the +1 terms; the -1 voice), take the refresh test (`at`, the six bands per step) out of the loop by stepping to the band's own refresh steps, accumulate over bands in registers (k outer, i inner) instead of read-modify-write of `acc` in memory. | see git log | `tools/opt_prof.mjs`, `objdump` of `erb_l_b2` |
| 2026-12-21 | OPT 1 (synth bank) | `restrict` on the pointers of `bs_band_run` (`px_banksyn.h`): the band loop stores through float pointers, so every sample reloaded the filter and polynomial coefficients. Bit-identical (`equiv.sh` 520 runs, protected golden 936, host suite). **Pedal, cost in % of a block, before to after (two runs, noise about 0.5):** ARCADE 27.3 to 26.2, HAMMOND 30.8 to 29.8, MONO SYNTH 29.5 to 28 (27.7 to 29.0 in two runs), ENSEMBLE 28.7 to 28.2, CHOIR 29.0 to 28.6: about 1 point, 2 to 4 %. **No effect, not kept:** `restrict` on `erb_bank_t`, and hoisting the band coefficients and `dsq` in `erb_l_b1` / `erb_l_b2_t` (`px_erb_par.h`): POLY OCTAVE 37.8, 38.0 and 38.2 (machine code size unchanged for the first). So POLY OCTAVE and POG are not limited by reloads; the next look is the master core's serial parts (input and output half-bands, the sums, the join wait) and the helper split, which needs timings from the pedal (`px_wp4_stat`, `px_bs_m`). | see git log | `equiv.sh HEAD`, `bs_par_test`, `wp4_erb_test`, `cost_table.mjs --only` |
| 2026-12-24 | DSP estimates re-measured; reamp attempted | `tools/cost_table.mjs` (all 57 types, default settings, guitar bed) and `tools/cost_ranges.mjs` on the 0.19.10 firmware, written with `cost_table.mjs --write build/cost.json --ranges build/cost_ranges.json` (`pxcost.js` COST_MEASURED: BlackBox_0.19.10, 2026-12-24, idle 17). Moved: SMART HARMONY 31.3 -> 26.7, FEEDBACK 25.0 -> 19.2, MONO SYNTH 30.3 -> 25.0, ENSEMBLE 29.0 -> 27.7, CHOIR 29.0 -> 28.3, LOWEST 21.2, PITCH SHIFT 20.3 -> 23.7 (not touched by this work: to look at), FUZZ FACE 14.0 -> 15.5. **Reamp (USB audio, `usb_reamp.mjs` + `compare_render.py`):** audio capture works from this session now (a 48 kHz DI must be resampled to 44.1 kHz first, `--gain-db 12`), but `compare_render.py` reports 2 to 4 dB error against the wet signal for every effect tried, including untouched FUZZ FACE, HAMMOND and PITCH SHIFT and the owner's own preset, against -66 dB in its docstring: the rig as run here does not validate, so it says nothing about the new splits; two captures of the same build differ by about the signal's size at sample level (clock drift, unaligned). The bit-identity evidence stays the host tests. Needs the owner's own run on a known-good set-up, or the cause found (candidates: the 12 dB playback gain, the DI not having 30 s of silence first, a change in what the dry channel carries). Page tests: Playwright installed, `sh tests/run_tests.sh` run natively, all pass after correcting three stale expectations in `tests/browser/test_editor_page.mjs`. | see git log | `cost_table.mjs`, `cost_ranges.mjs`, `usb_reamp.mjs` |
| 2026-12-24 | OPT: range passes, worst-case costs, time-domain engine looked at | **Range items:** `px_par_pass` takes a range function (`PX_PAR_RANGE(name, item)`): the loop over a pass's bands or lags is in one function and the per-item indirect call is gone. BlackBox, same firmware base otherwise: OCT FUZZ 24.9 -> 24.3 %, SMART HARMONY 27.6 -> 26.6, MONO SYNTH 25.3 -> 25.0, LOWEST 21.0 -> 21.0; RAM code +272 B (8264 B free). Bit for bit (`bs_par_test`, TSan, `equiv.sh` identical). **Worst case (B2, partly):** `tools/cost_ranges.mjs` on 0.19.9: dearest setting SMART HARMONY 38.6 % (INTERVAL=100; was 44.4), MONO SYNTH 33.0 (LEVEL=100; was 38.0), FEEDBACK 23.8 (was 25.0), LOWEST 21.2, POLY OCT FUZZ 24.8; `pxcost.js` COST_MAX updated for these five. OCT FUZZ's block peak stays 90 % against a 41 % mean (the host shows no spike: it is on the pedal, cause not found; the shed threshold is 85 %). **Time-domain engine (PITCH SHIFT, HARMONIZER, WHAMMY, BASS SIM), looked at in source, not split:** its alignment search (`td_corr`) carries the candidate window's energy from one candidate to the next (`td_en_t`), its cost sets the credit schedule (`jb->credit`) and each stage (coarse, fine, parabolic refine) needs the last one's winner, so the candidates are not independent items and a bit-identical split would need a redesign of the search; the voice itself (`td_sample`) is serial per sample. Not pursued without a measured share of the search in the pedal's cost. | see git log | `bs_par_test`, `cost_ranges.mjs` |
| 2026-12-24 | OPT: SMART HARMONY and FEEDBACK trackers on two cores | `mo_run_par` split into `mo_par_begin` (the plan and the lags of a block) and `mo_par_judge` (what the sample loop does where `mo_track` ran); `sh_run` uses them in blocks of 16 or more samples (`sh_note`, `sh_env` split from `sh_track`), `fbk_run` in blocks where its tracker gate (`ok || since < 22050`) is open at every kept sample (`since + n + 1 < 22050`, else the single-core loop). Bit for bit (`bs_par_test`: 3 SMART HARMONY and 2 FEEDBACK cases for every split, two threads, helper death, also under TSan; `equiv.sh HEAD` identical). **BlackBox, same firmware base, two runs each: SMART HARMONY 32.3 / 31.8 -> 27.5 / 27.8 %, FEEDBACK 23.5 / 24.7 -> 20.0 / 20.2 %; MONO SYNTH 25.2 after the refactor.** Not pursued: PITCH SHIFT / HARMONIZER / WHAMMY / BASS SIM (time-domain engine, voice is serial, no lag search to share), the bank synths, POLY OCTAVE and POG (already on two cores). | see git log | `bs_par_test`, `cost_table --only` |
| 2026-12-24 | OPT: MONO SYNTH tracker on two cores | The McLeod tracker's lag correlations run as `px_par_pass` items (`mo_run_par`, `mo_item`, `mo_run_t` in `engine/px_mono.h`). Per block the master runs the filters, ring and credit schedule (a plan, dry run first; single-core fallback if more than one sweep ends in a block or over 128 lags); the lags are split on the old snapshot or on the new sweep's snapshot (kept in `px_wp4_job.bst`), then the sample loop judges at the plan's judge point. The voice stays serial. `px_engine_wp4_wants` yes for SYN MONO. Bit for bit (`bs_par_test` MONO cases for every split, two threads, helper death, also under TSan; `equiv.sh HEAD` identical, 528 runs). RAM code +3 symbols, window 8488 B free. **Measured on the owner's BlackBox, same firmware base, two runs each: 30.2 / 29.8 % (peak 54) before, 25.3 / 25.3 % (peak 52 / 51) after: about 5 points less.** Sound not captured on the pedal (audio input blocked); bit-identity is the host test's. Next: SMART HARMONY, FEEDBACK (same tracker). | see git log | `bs_par_test`, `cost_table --only` |
| 2026-12-24 | OPT: shared two-core split | `engine/px_par.h`: `px_par_pass` runs one item function over bands [0, m) on the master and [m, nb) on the second core, with the helper-death fallback, the helper flag for private byte state and the split adaptation (`px_par_adapt`). An effect supplies the item function, its serial steps and the order of its sums. OCT FUZZ (`eo_*`) and LOWEST OCTAVE HQ (`lw_*`) now run on it; the bank synths and POLY / POG keep their own passes (stats, `wp4_after`). Bit for bit as before (`bs_par_test`, `equiv.sh HEAD` identical); RAM code 90,048 -> 89,620 B (428 B back). **On the BlackBox, same firmware base, HEAD vs this tree:** OCT FUZZ 24.0 / 24.2 % -> 24.8 / 25.0 % (peak 95 -> 91, already high before), LOWEST 20.8 -> 21.0 / 21.3 %: the per-item indirect call costs 0.3 to 0.8 points. Next: a candidate survey with the primitive (McLeod tracker lags for MONO SYNTH, SMART HARMONY, FEEDBACK; the time-domain engine). | see git log | `bs_par_test`, `cost_table --only` |
| 2026-12-23 | OPT: LOWEST OCTAVE HQ | The lowest-note selection no longer keeps the bank on one core. `lw_octaves_par` (`engine/px_erb_par.h`): pass 1 (bands split) filters and stores each band's level and +1 term, a short serial step on the master computes the selection gains g(i,k) in the single-core order, pass 2 (bands split) does phase and the -1 term, the master sums in band order. `px_engine_wp4_wants` now says yes for LOWEST OCTAVE HQ. Bit for bit the single-core bank for every split, two threads and helper death (`tests/engine/bs_par_test.c`, new LOWEST cases, also under TSan); `tests/equiv.sh HEAD` identical; `make wasm` run. **Measured on the owner's BlackBox (flashed 0.19.8 with this change, `cost_table.mjs --only`, two runs): 20.7 % and 21.0 % (peak 39 %), against 30.0 % / 30.2 % (peak 51 %) for the same tree without the change (HEAD fb80f4c built and flashed to the same BlackBox, two runs): about 9 points less, peak 12 less. Sound not captured on the pedal (macOS blocked audio input for the session); the bit-identity is the host test's. `pxcost.js` not yet restamped.** Next: tune `PX_LW_M` (13 at start; the firmware adapts it). | not committed | `bs_par_test`, `equiv.sh` |
| 2026-12-21 | OPT (start) | Owner decision: cut the load effect by effect, heaviest first, quality never reduced (bit-identical, or proven not worse by the existing quality tests; no fewer bands, lower rates or cheaper modes). **Rejected, with figures:** idle skipping (no gain while playing; a guitar is never digital silence) and per-band skipping on POLY OCTAVE HQ (bands above -30 / -50 dB of the loudest: 8 to 21 / 21 to 26 of 26 on the five loops). **Baseline on a BlackBox (0.18.1, tools/cost_table.mjs --only, guitar bed, 2 cores, cost in % of an audio block):** POG OCTAVE HQ 40.2, POLY OCTAVE 37.8, SMART HARMONY 30.0, HAMMOND 30.8, MONO SYNTH 29.5, CHOIR 29.0, LOWEST OCTAVE HQ 29.0, ENSEMBLE 28.7, ARCADE 27.3, POLY OCT FUZZ 23.7, PITCH SHIFT 19.0, ACOUSTIC SIM 15.0 (`build/cost_base.json`). The five synths share one bank (`bs_bank`, `px_banksyn.h`), so a gain there counts five times; POLY OCTAVE and POG share `erb_bank_t` (`px_erb.h`). Both are already tuned (Chebyshev polynomial per band, two-core split, hardware-repeat half-band), so the next steps are measured experiments, one at a time: build, equiv.sh, flash, `cost_table --only`. `tools/cost_table.mjs` gained `--only`. | see git log | `cost_table.mjs --only` |
| 2026-12-21 | D4 (shed, partial) | Pedal test (BlackBox, synth on A, octave on B): 77 % without effects added, 79 % with chorus, clean (no xrun or clip, no click found in a USB reamp recording); at about 85 % the pedal shed the octave, the whole of branch B, and the load fell to about 50 %. Corrected earlier reading: a shed block never came back by itself (latched until Bring back or a new preset), so there was no flapping. **Changes:** `px_engine_heaviest` passes over a block that is the only running one on its branch for the heaviest block that leaves both branches sounding, unless that saves under half as much (then BYPASS would follow); new `px_engine_unshed1`; `px_shed.h` brings a shed block back by itself after about 2 s in which the load plus its remembered cost stays at 70 % or less (cheapest first), and a block shed again within about 10 s of coming back stays off until the preset changes or Bring back (no flapping); `SHED_BACK_*` constants. Golden identical. **Not found:** the cracking near 85 % (not reproduced, no click at a shed mid-play); the automatic restore is judged on the host only, not tried on the pedal. | see git log | `shedsim` (back, lock, cost, routing), `routing_test`, `protected.sh --golden` |
| 2026-12-21 | D5 (follow-ups) | **Editor:** two paths drawn when routing is on, with draggable SPLIT and MERGE markers (keyboard too); tiles drag between A and B (click still opens the editor); the lane panel moved under Patch volume; an empty path keeps equal height; the layout is remembered per slot (localStorage) when routing goes off then on. **Engine:** `px_engine.rt_mute` (bit0 A, bit1 B) silences a path at the merge; the path still runs its DSP; protected golden identical (936 runs). **Footswitch (protocol 24):** actions Path A (11) and Path B (14) in stomp assignments and gestures, gesture Swap (20); muting is runtime only, not saved. **Unit:** big tiles with an A (teal) / B (yellow) top bar, ticks at split and merge, muted tiles dark, info line "A:6 B:3  B muted"; new PATHS page (4th row of PATCH: routing, A and B level, split, merge); PATH row on an effect's own page (PUSH flips A/B). A compact fork drawing was tried and removed (cramped). **Not done:** factory routing presets (owner to name 3 slots), cracking near the shed point (D4, needs the pedal). Not flashed. | see git log | `routing_test`, `test_editor`, `test_editor_page`, `uisim` |
| 2026-12-21 | D5 (after the first flash) | Owner tried routing on the BlackBox and reported: dry signal leaks (everything on A must sound as routing off), cracking near the shed point, a messy editor, level sliders that did not move, and no way to see the routing on the unit. **Engine:** a branch with no running block is now silent (it was the dry signal); both empty plays the dry signal once; the levels move by a 4 ms one-pole instead of a one-block ramp (no step when a branch comes or goes). `tests/engine/routing_test.c` now checks, for every block id, that A is A and B is B (the mask's two bytes), that levels count only for the branch's own sound, swapped assignments, and everything-on-A = routing off. The routing code itself was right (A and B were not swapped); the leak was the empty-branch rule plus a pitch block's own dry path. **Editor:** the panel is two lanes (A, B) with a chip per effect (click to move it), a level slider and dB per lane, and a DSP figure; it no longer rebuilds while a slider is held or when nothing it shows has changed (the real pedal pushes state often, which reset the slider). **Pedal screen:** each tile between the split and the merge shows A or B. **Not found yet:** the cracking near the shed point (needs the pedal: D4); not flashed again. | see git log | `routing_test`, `test_editor`, `test_editor_page` (lanes), `uisim` |
| 2026-12-21 | D5 (editor) | Routing panel under the chain (`docs/edroute.js`, rules and cost in `docs/pxroute.js`): a switch (on = split after the gate, merge at the end, both levels 0 dB), Split and Merge selectors named by block, an A / B choice for the selected block, two level sliders (80 = 0 dB, 100 = +6 dB), and a cost meter by part (before the split, A, B, after the merge; both branches count in the total, as both run). Tiles show their branch (badge A or B, B lowered) and dashed marks at the split and merge. Edits go out as a PUT of the whole sound; a refused one says so. Preset files carry the routing (`routing`: split, merge, levels, branch-B blocks by label); a file without one is the serial chain, a bad one is dropped with a note. Hidden below protocol 22. Not done: the three factory presets (the bank has 52 fixed slots, so three must be replaced; owner to choose which), shedding across branches (D4, needs the pedal). | see git log | `test_editor` (rules, cost, file round trip), `test_editor_page` (on, branch B, level, off; phone width), screenshot `build/editor/editor_routing.png` |
| 2026-12-21 | F1b | `docs/pxstore.js`: `storePlan` (convert only 0.18.x to a target of 0.19.0 or later, so installing 0.18.1 over 0.18.1 does not reset a TONE twice; nothing below 0.18.0), `readStore`, `backupText` (importable file, marked as an old store so a later import converts too), `restoreStore` (writes only the changed slots with SLOT_PUT and commit, reads each back). `docs/install.html`: the Install button reads the presets and downloads the backup before flashing, and after the pedal answers again writes the converted ones back; no editor connection (official firmware, the loader) means a note in the result and a plain install. Not covered: the page test's simulated pedal has no editor protocol, so the glue's backup and restore path runs only against a real pedal or the hosted simulator by hand. | see git log | `test_editor` (plan, read, backup file, restore and read back, current store untouched), `test_page` (installer still works without an editor) |
| 2026-12-21 | G1 | A scene may now change the effect type within a block (Fuzz Face in A, Poly Oct Fuzz in B). Scene types ride in spare bits of the stored scene record (flash plan has no room for more: 26 records x 143 B must stay under 0xF00); old scenes without the flag play the patch's types. Wire (protocol 23): scene record 163 bytes, all ten types or all 0x7F per scene. Selecting a scene goes through the normal apply, which fades at a type change. Editor: `sceneSounds` returns the type per scene; 143-byte data is padded. Engine unchanged. | see git log | `test_store` (types survive a power cycle, unflagged scene plays the patch's), `test_editor` (B's DRIVE type applies and A restores; mixed record refused) |
| 2026-12-21 | F1 | **Firmware:** removed `px_preset_canonical`, `px_block_canonical`, `syn_canonical`, `px_type_canonical` (and its engine calls), `px_sfx_to_bst`, `px_scene_canonical`, `st_migrate_params`; `ST_MIG` is no longer written. New `px_preset_sanitize` (store load, editor PUT): a block with a retired or out-of-range type is switched off with the first live type, settings kept. Flash 430,860 to 428,868 B. The engine's own tombstone bypasses stay as the last line of defence (they cost nothing). `tests/equiv.sh HEAD` identical for live types (520 runs; the harness now skips retired types). **App:** `convertStore`, `convertPreset`, `storeStatus` in `docs/pxedit.js` (0.18.0 first supported, 0.19.0 current): Fuzz Face PICKUP to TONE 100 and Hammond PERC to RELEASE 5, in the preset and both scenes; preset-file import no longer converts old names or retired types (they are "unknown", the block is left alone). Tests for the retired-type conversions were removed or turned into sanitize tests. **Not done (F1b):** the installer does not yet back up, convert and restore around an update; until it does, a 0.18.x store is not turned and Fuzz Face and Hammond values keep their old numbers. | see git log | `test_store`, `test_editor`, `equiv.sh` |
| 2026-12-21 | D (budget) 2 | RAM-code window grown downward 16 KB (`firmware/app.ld`: RAMTEXT origin 0x01C5B000, length 0x19000; POOL length 0x3B000): 336 B free became 16,720 B. The pool had 106 KB free before the RAM code and keeps 90 KB. Cost: flash may grow only about 30 KB more before the call-range assert in `app.ld` fails (flash code ends 0x02053B4D, limit 0x0205B000). Code is unchanged, only its addresses. | see git log | `make build`, `make test` |
| 2026-12-21 | D3 | Engine: `px_preset_t` grows by 6 bytes (`rt_split`, `rt_merge`, `rt_ga`, `rt_gb`, branch-B mask in `rt_b0`/`rt_b1`); `px_engine_part` builds the block list in four passes (before the split, branch A, branch B, after the merge) with split, swap and merge markers; branch A empty is the dry signal; merge gains ramp over the block (80 = unity, 100 = +6 dB). Unusable routing (`px_routing_ok`: 1 <= split < merge <= 10, levels <= 100, GATE before the split) plays the serial chain. Store: no new bytes, the routing rides in the spare bits (`on[b]` bit 1 = branch B; `order[0..5]` high nibbles). Protocol 22: preset record +6 bytes (old wire layouts are refused, as before). `tests/equiv.sh HEAD` bit-identical (1168 runs) with no routing; new `tests/engine/routing_test.c`, store and editor tests. RAM-code window 872 to 336 B free. `docs/pxcost.js` restamped (no routing = same path; the cost of a split chain is D4). Also: pitch_qa baselines' `engine_bytes` +20. | see git log | `routing_test`, `test_store`, `test_editor`, `equiv.sh` |
| 2026-12-21 | D2 | Latency measured for every live pitch type (table in D2). Dry paths are 0 ms; pitched voices 0.5 to 30 ms. Rule: no compensation. | see git log | `tests/engine/latency_probe.c` |
| 2026-12-21 | D (budget) | What the parallel path is short of: the RAM-code window (`.ram_text`, 86,016 B). On this tree it held 85,648 B with **360 B free** (the 928 B of the last sweep is gone since). Flash has 151 KB free (430,596 of 581,564 B) and data RAM 15,640 B, so neither limits D3. Removing the square-synth branch of `fx_tick` / `fx_run`, which only retired SFX types reached and the engine bypasses, gives **872 B free** (512 B back); output is bit-identical (`tests/equiv.sh HEAD`: 1168 runs). The largest RAM-code functions, for the next cuts: `px_engine_part` 14.7 KB, `mod_run` 5.2, `pxp_ff_block` 4.2, `drive_buffer` 3.7, `sfx_run` 3.3, `td_sample` 3.2, `bs_band` 2.7. The split, copy and merge of D3 should be small (about 300 to 500 B); expect to need a further cut. | see git log | `make build` ram-report, `tests/equiv.sh` |
| 2026-12-21 | D1 | Design note written from the engine, store and protocol source (one split and merge over the existing blocks, GATE common, routing packed into spare bits of existing slot bytes because the slot is full, 4-byte routing record on the wire). No code. | see git log | read of `px_engine_part`, `px_store.h` |
| 2026-12-21 | A2 (pedal store) | Owner decided the saved presets are arbitrary, so the store is migrated too: header pad[1] bit 2 (`ST_MIG`) marks a store that holds TONE and RELEASE; a store without it gets Fuzz Face TONE 100 and Hammond RELEASE 5 in every saved slot and its scenes once at boot, and every write sets the bit. Note that 0.18.1 already had the new meanings, so presets saved on 0.18.1 are reset too (files at v100 likewise). | see git log | `tests/test_store.c` (A2 cases), `tests/test_editor.mjs` |
| 2026-12-21 | A2 | `PARAM_MIGRATIONS` in `docs/pxedit.js`: files older than v101 get Fuzz Face TONE 100 (was PICKUP) and Hammond RELEASE 5 (was PERC), in the preset and both scenes; each is listed in the import notes; exports are v101. The pedal store is migrated in the next entry up. | see git log | `tests/test_editor.mjs` A2 cases pass |
| 2026-12-21 | A1 | An unknown type now leaves the whole block unchanged (type, on/off and settings) with a message; exports carry `app: "YAFX"`. Not done: validate-the-whole-file-first and the catalogue/firmware version marker (would let a conversion list be offered; fold into A2). | not committed | `tests/test_editor.mjs` (new A1 cases on two presets), `test_editor_logic.mjs` pass; page test not run (Playwright missing) |
| 2026-12-21 | none | Document created from the review | not committed | none |
| 2026-12-24 | Peak of 90 % ("OCT FUZZ"), PITCH SHIFT cost, items D3 / G1 / F1 on the pedal | **The 90 % peak is not OCT FUZZ's.** A probe on the BlackBox (0.19.11, guitar bed) turning POLY OCT FUZZ on, off and through preset puts, with the histogram reset before each step, never read above 44 %. The peak in the cost table was a stale value: PING's peak is cleared only when a preset is selected, and the owner's slot 34 (Fuzz Bass: NOISE SUPPRESSOR, BASS SIM, POLY OCT FUZZ, TALK BOX) runs p50 65 %, p99 90 % by itself. Stacking its blocks: BASS SIM alone p50 35 / p99 55 (a periodic heavy block, +20), POLY OCT FUZZ alone p50 45 / p99 45, together 60 / 80 / 85, with TALK BOX 65 / 85 / 90. So the spike is BASS SIM's periodic block landing on top of the OCT FUZZ's steady cost: no late block (late 0), 10 points of headroom. The fix would be smoothing the time-domain engine's schedule (see the 2026-12-24 note on `td_corr`). **PITCH SHIFT +3 points, DETUNE +1: no effect regression; the load of every preset was +4.** Builds flashed and measured on the BlackBox (guitar bed, `cost_table --only`): idle (all blocks off) 12 % on 0.18.0, 13 % on 0.18.1, 0.19.0 and 0.19.2, 17 % on 0.19.3, 0.19.6, 0.19.8 and 0.19.11; PITCH SHIFT's own cost was 23.2 to 24.3 in every one of them (FUZZ FACE 15.3 to 15.5 on 0.18.0), so the table's older, lower figures came from another measurement. The idle jump is the 0.19.3 change that moved the FFT unit's convolution buffers (`hwc_x`, `hwc_h`, 13 KB, `px_hwfft.h`) into the cache-way RAM (`.cram`): 0.19.3 with only that hunk reverted measures 13 %, and so does 0.19.11 with it reverted. Why a buffer in the cache RAM costs every block 4 points is not known (nothing runs through it with the preset empty). Reverted in 0.19.12 (main RAM free 9.5 KB). **On the pedal, read-only:** protocol 24; 52 slots, none with a retired or out-of-range type, 2 with routing, 3 with scene data, every one re-encodes to itself; `convertStore` from 0.19.11 changes nothing, from 0.18.1 it would change the two FUZZ FACE presets (slots 27 and 32: PICKUP to TONE), as designed. |
| 2026-12-24 | F1b on a real pedal | The installer's round trip, run with the pedal's own modules (`readStore`, `storePlan`, `backupText`, `restoreStore`) and the CLI flasher: a full backup of the 52 slots, 0.18.1 flashed (it read the 0.19.12 bank unchanged), `readStore` on it, 0.19.12 flashed, `restoreStore`. **Bug found:** the pedal reports `v0.18.1`; `storeStatus` wants `0.18.1`, so the real installer judged every store unsupported and did nothing (the simulator and the tests used bare numbers). Fixed in `readStore` (0.19.13) with a test. After the fix: `storePlan` says convert, 2 of 2 slots written back (slot 27 and 32: FUZZ FACE PICKUP 50 to TONE 50), the bank read again is identical to its state before in every slot. The browser installer itself (WebMIDI in Chrome) was not driven on the pedal. G1 (a type change per scene) is still not judged by ear. |

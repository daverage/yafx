# YAFX ranked engineering updates

Baseline [OpenPocket 0.18.0 · 9be6942](https://github.com/daverage/yafx/tree/9be6942f2c03c406b44dbeef13062905e3cdcb90) for Donner Pocket X and M-VAVE BlackBox. Each ticket records its own result under "Done"; tickets without one are open. The numbers are stable issue IDs in priority order, with waste first, errors second and improvements third. They do not imply a release commitment.

| Priority | Scope | Starting point |
|---|---|---|
| 01–12 | Reduce wasted processing, memory and writes | [Waste](#waste) |
| 13–25 | Fix incorrect behaviour and reliability risks | [Errors](#errors) |
| 26–35, including 26A | Improve hardware use, loudness matching, observability and quality | [Improvements](#improvements) |
| 26A results | All 56 models, synth voices, output stages and factory patches | [Effect volume audit](#effect-volume-audit) |
| All changes | Model-specific regressions to check | [Effect checklist](#effect-checklist) |

## How to take an item

1. Pick an ID and check the current source against the named functions. Capture a failing test for a fix or a baseline for an optimisation. Keep unrelated changes separate. For board work, collect the measurements described in **26** before changing the implementation.
2. Preserve sound, controls, preset IDs, migrations, scene recall and bypass behaviour. Do not change polyphonic processing as a side effect of a mono or infrastructure task. Keep the 64-frame audio path free of allocations, blocking I/O and unbounded waits.
3. Run the named checks and the [project test suite](../tests/run_tests.sh) via `make test`. For firmware work run `make doctor` and `make package` per [BUILDING.md](BUILDING.md). Record compiler flags, board, commit, before/after numbers, test results and any untested conditions. A build is separate from flashing or publishing.
4. Mark an item complete with a commit and evidence. For a trial with no demonstrated net benefit, record the negative result and retain the baseline. Leave hardware validation open when only host results exist.

**Evidence key.** Reproduced means a host test or simulator demonstrated the problem. Measured means the audit observed cost or output. Source means the code path exists but field incidence is unknown. Trial means the benefit remains a hypothesis. Host timings below are total CPU microseconds per 64-frame block at 44.1 kHz with firmware math, a serial engine and no hardware FFT. Never convert them directly to pedal load percentages.

## Implementation progress

Historical engineering record starting at 0.18.0. The table preserves the evidence available at each trial. See [work packages](WORK-PACKAGES.md) for the maintenance freeze and later board checks and the [changelog](CHANGELOG.md) for shipped versions.

| ID | Status | What changed | Evidence |
|---|---|---|---|
| 02 | Done (host) | Bands at 0 dB are left out of the block EQ and the global EQ (`eq_hold_*` in `engine/px_dsp.c`); a band that has just become flat keeps running 16384 samples so its glide and ring-out decay with it | `tests/engine/bench_idle.c`: flat 5-band 0.648 → 0.321 µs/block (bypass 0.314); one boosted global band 0.634 → 0.385; one boosted block band 0.646 → 0.392. `tests/engine/eq_skip_test.c` (both PX_RUNS modes): flat EQ equals bypass exactly, the difference to all-bands-running (1.5e-5) is that path's own rounding noise (1.4e-5). `tests/equiv.sh 9be6942`: 1168 hashed runs identical; `protected.sh --golden` identical. Pedal timing not measured |
| 08 | Partly done | Editor push check is throttled to once per 5 ms (`ED_CHECK_MS`). The audio-side `ui_hash` and the MIDI preset copy are unchanged (the same cost as the copy they would save, and they gate knob response) | Source reasoning only; editor tests pass. Not measured on the pedal |
| 09, 18 | Done (host) | One commit for a combined USB and reamp request; an unsaved flag makes an identical retry write again after a failure | `test_editor.mjs`: combined change = one write (4 erases, as for a single change), failed write → rc 2, identical retry writes and succeeds, then nothing. New sim controls `#failflash N`, `#erases` |
| 10 | Partly done | Tuner filter taps are computed in `audio_start`, before the first audio interrupt. Symmetric-tap pairing not done (about 25% fewer flops, not worth a numeric change) | `tunersim` passes. Firmware build not run |
| 13, 14 | Done | New `docs/edglobalsync.js` (revision-checked sends, saved only on a confirmed commit, retry button, timers cancelled on disconnect) used by `edglobal.js` | `test_editor_logic.mjs`, 5 new cases including HPF 20 then 80 under fake timers. Browser page tests not run (Playwright absent) |
| 15 | Done (host) | Limiter gain is kept through unrelated global writes and ceiling moves; reset only when the limiter is switched on or off. The release comment now says about 57 ms (coefficient not retuned) | `global_test.c`: before the fix the 0.9-amplitude case differed by 0.42, now under 1e-4. Needs `make wasm` (not run: container needed) |
| 19 | Done (host) | The editor watch hash is refreshed only when a command changed the state, so reads no longer swallow a pending knob push | `test_editor.mjs`: fails on the old firmware (tuner read), passes now |
| 23 | Done | `tools/op.mjs` checksums the manifest's files only and stages them in `build/release/`; CI uploads that | `test_op.mjs`: clean and populated workspaces give the same four files, a missing package fails |
| 24 | Done | `t3k.html` is a retirement notice with a link to the editor | Read only |
| 25 | Done | MIDI fixtures, unused pitch-name arrays, editor test labels | The three warnings are gone |
| 31 | Done | New `docs/edtunerpoll.js`: one read in flight, stale replies dropped, timer stopped on close or disconnect | `test_editor_logic.mjs`, 3 cases. Browser tests not run |
| 03 | Partly done (Mono Synth, host) | At rest (envelope and output level under 1e-7, no note ringing) Mono Synth skips the voice synthesis; trackers, envelopes, pick detector, phase (at the tracked pitch) and the level follower keep running (`engine/px_mono.h`) | Silent input, 64-frame block: voices 0 to 4 go 4.45/3.23/3.23/3.09/4.74 → 2.86/1.66/1.53/1.56/1.53 µs. `mono_test` passes both modes. First-note onset within 3 samples (0.07 ms) of the old code on 8 renders (4 pitches, with and without a bend); 10 ms envelope difference up to 1.6 dB around the attack (the phase no longer follows the vibrato while idle), mean 0.00. Hammond, Poly Octave and the other banks not touched; no pedal timing |
| 07 | Done (host) | Flute: sine and cosine of the fundamental once per sample, harmonics 2..5 by angle addition (offsets +0.28, -0.44, +0.30 rad kept) (`engine/px_mono.h`) | 8 renders (4 notes, with and without a bend): peak difference 1.6e-7, RMS -153 dBFS; host time 0.0790 → 0.0640 s (-19%). `equiv.sh`: only the Flute set differs. Code size and pedal timing: build ok, not timed on the pedal |
| 11 | Done (build only) | One raw tuner estimate is shared when the screen and the editor ask within 60 ms; each keeps its own smoothing, reference A and open state (`tuner_estimate_shared`, `firmware/openpocket.c`) | `make package` builds. Not run on a pedal: first-reading time and needle behaviour unverified |
| 16 | Done (host) | A fallback from the chip's block to the engine's FFT clears the software spectra (they held audio from before the unit took over) (`engine/px_pa_run.h`) | `pa_test.c`: an impulse, 16 blocks on a mock unit, a failing block: peak 0.0122 before, below 1e-6 now. Refusal at the start unchanged. Not run with the real unit |
| 17 | Done (host) | The lower Detune voice follows 1 / the upper voice's gliding ratio (one Newton step per sample while it glides; settled pairs untouched) (`engine/px_dsp.c`) | `detune_centre_test.c` (both PX_RUNS modes, both directions): worst centre error 11.9 cents → 0.0001. `fixed_pitch_test` passes. Needs listening for clicks |
| 20 | Done (build only) | Global settings are handed over with a sequence counter: the audio side takes a whole copy or leaves the flag for the next block (`firmware/px_audio.h`; no lock, no wait). The torn mix of old and new fields during one preempted write is no longer possible | `make package` builds. Not provable on the host: no interrupt model; the reasoning is in the code comment |
| 21 | Done (build only) | The research sub-commands of DIAG (a vector job, a buffer read) exist only in a build with `OP_HWFFT_RESEARCH`; the release answers the read-only status | `make package` builds. No test used them |
| 22 | Done | `docs/edslotwrite.js`: a slot or commit whose reply is lost is counted as applied, every attempted slot is restored, a sent commit is repeated on the restored bank, the display re-reads the slots, and an unconfirmed restore is said | `test_editor_logic.mjs`, 5 cases on a fake pedal with RAM and flash. Browser pages not run |
| 26A | Step 1 done | `tools/levels/level_trim.py`: root fixed, tables found by name from the engine's catalogue, counts checked, retired types kept, exempt types declared (FUZZ FACE, CONTINUUM, FIXED WAH; GT, EQ, BST not trimmed), `--report` read only, `--propose` measures in a temporary copy of `engine/` and writes `build/px_trim.proposed.h`, `--apply` re-checks. `level_audit.c`: `--defaults`, `--dry` (any sample rate resampled), `--catalog` | `--report` runs in `make test`. A 2-pass proposal flattens Poly Octave (-1.79), Choir (-1.62) and Acoustic Sim (-2.07): **not applied**, awaiting listening. `tools/levels/volume_audit/` (run.sh) reproduces the earlier 2704-row table (2 Continuum AUTO rows moved 0.01 LU, from 33). Steps 2 to 4 (listening, both boards) open |
| 30 | Done (CI report) | `firmware/build.sh` writes `firmware/build/ram-report.txt`; CI adds it to the job summary | `make package` writes it (RAM-code window free 928 B of 86016 after these changes, 976 before). No overlay done, as the ticket prefers |
| 32 | Done (host) | `firmware/px_ble_q.h`: the queue with drop and peak counters; the MIDI page line shows "LOST n" once messages were dropped | `tests/ble_q_test.c`: burst of 40 → 32 kept, 8 dropped, order, recovery, index wrap. Physical radio not tested |
| 33 | Done (host) | The Continuum stages start at rest on silence (env, coupling and roll-off states primed) | First 100 ms at full settings 0.060 (-24 dBFS) → below 1e-4; noon 0.00069 → below 1e-4. A settings change on silence (GAIN 0 → 100) still steps 0.02 (-34 dBFS): bounded in the test, not removed. `equiv.sh`: only Continuum sets differ |
| 34 | Done (host) | `tools/levels/volume_audit/`: `run.sh` (the audit), `extra.py`, `stats.py`, `summary.py` (per-model coverage, the M and R flags, what passed and what is not run) | Reproduces the earlier detail table; `summary.py` flags 19 models, as the doc's table. Not part of `make test` (minutes, needs scipy). Board and listening checks stay pending as listed |
| 26 | Partly done (readout on the pedal) | Since 0.18.0 PING carries the histogram's p50, p99, p99.9 and largest time after the profile (4 figures, tenths of a %); PING with argument 1 reads and restarts it; `node tools/timing.mjs [--all] [--editor] [--seconds N] [--label T]` appends a line to `build/timing.csv`. **Measured 2026-12-19 on the BlackBox (0.18.0, both cores, editor polling PING every 50 ms, 6 s per saved preset, 52 presets):** no late block, no clip, no shedding; DSP block time p99.9 at most 65 % (Acoustic), then 55 % (Poly Octaves, Ziggy), 50 % (Jazz Organ, Gig); the largest recorded 63 % (Acoustic), with p99 = p99.9 = p50 within the 5 % bins | (previous status:) | `firmware/px_timing.h`: a bounded histogram (5 % bins) with count and maximum of the DSP block's time, one increment per block in `dsp_load`; percentiles are read outside the interrupt | `tests/timing_test.c` (histogram, p50, p99, p99.9, maximum, reset); `make package` builds (RAM-code window free 912 B). **Added 2026-12-19 on Acoustic (the dearest preset, 65 % p99.9), 0.18.0, both cores:** with USB audio reamp playing a 10 s loop and the editor polling PING every 50 ms (12 s): p50 = p99 = p99.9 65 %, max 62 %, no late block, no clip, no shedding, no USB underrun or overrun (recEmpty, playEmpty, recFull 0); load 61.7 % with reamp on against 61.3 % off. With a preset switch (screen redraw) every 0.3 s for 13 s (34 switches, Acoustic and Ziggy): p99.9 65 %, max 63 %, nothing late or clipped. Over Bluetooth MIDI (the Mac's CoreMIDI port "YAFX-8904 Bluetooth"; delivery checked: a Program Change 4 moved the pedal to slot 4): a Program Change and a Control Change every 40 ms for 10 s (244 pairs, switching Acoustic and Ziggy) in a 13 s window gave p99.9 65 %, max 62 %, nothing late, clipped or shed. **Pocket X not measured:** the maintainer owns only a BlackBox, so every figure here is BlackBox; "per board" means that board. **Not done:** IRQ entry, hand-over, CPU1 work, join wait and output readiness are not instrumented, nothing is shown or read out yet, no per-board numbers |

| 04 | Done (host, Harmonizer, Detune, Pitch Shift) | `td_park` (engine/wp10/px_tdshift.h): a voice whose wet level is zero only feeds its anti-alias filter and history; the next sample restarts a voice at the head of the history. Whammy, Bass Sim and Smart Harmony untouched | `tests/engine/pitch_park_test.c` (both PX_RUNS modes): zero wet is bit-identical to bypass, sound within 16 blocks of raising the level, steady level within 3 % of an unparked engine; host time at zero wet about 40-50 % lower. **Caveat:** an up-shift restarts from the head, so Pitch Shift takes a few ms to settle when MIX rises (listen). Flashed to the BlackBox 2026-12-19: owner heard it, all ok. The cost sweep at default settings is unchanged (Detune 19.5, Pitch Shift 20.0, Harmonizer 11.0), as expected; the saving is only at zero wet |
| 05 | Done (host) | `pa_rv_run`: at room MIX 0 and after 4 s of silence the room is emptied and not run | `tests/engine/pa_test.c`: reopening after 7 s gives exactly the room of an unfed one; after 1 s the tail is kept. Flashed 2026-12-19: owner heard it, all ok. Saving not measured on the pedal |
| 06 | Measured, not implemented | Host cost over the block off at MIX 0 equals the default (Studio, Opto, Ring Mod, Lo-Fi, Slicer 2-3 ns per sample, Bitcrusher none); pedal sweep 1-2 % each | Saving at most 1-2 points for a setting rarely used; each model needs its own state audit. Left alone |
| 01 | Tried on the BlackBox, not kept | Gated `pxc_init` on a non-empty `.cram` (`_cram_hi != _cram_lo`) so the seven ways stay the data cache | Booted cold, cab IR on the FFT unit still +4 %. DSP load and largest block for the first 31 saved presets identical to the build without it (within 1 point; the one 3-point change, -1 STEP, is Pitch Shift's own change) - the data cache is not what limits the pedal, so there is nothing to gain and the boot-level risk is not worth it. Reverted |
| 12 | Done (BlackBox, cold boot) | The FFT check's six float tables (2,568 B) now live in `hwc_x`, the cab ring (8,704 B) that nothing uses until the check has ended (`may_alias` float views, `_Static_assert` on the size); they are the CPU's own arrays, the unit's buffers are `hwf_a` and `hwf_b` and unchanged | Main RAM free 14,088 -> 15,640 B with the Detune two-core buffers (about 1 KB) already counted. After a cold boot the check passes and the cab runs on the unit (IR on adds 4 % as before). **Not tested on the pedal:** forced refusal, timeout and FFT-only paths (they need a modified build); the host tests do not include `px_hwfft.h` |
| 29 | Measured; no change made | `HWC_PROF` (firmware/px_hwfft.h, build with `OP_DSP_EXTRA=-DHWC_PROF`) stamps the six stages of `hwc_block`; `node tools/cab_trial.mjs` reads them over PING (`ping().cab`, microseconds). **BlackBox 2026-12-19, 15 s, cabinet IR on, per 64-sample block (1,451 us):** to integers 8.6, forward job 3.7, ring copy + clear 7.6, multiply-accumulate 18.7, inverse job 3.7, to float 3.0; sum 45.3 us (3.1 % of the block), longest block 45.8 us, no wait spike, DSP block p99.9 30 % | The mirrored ring's copy and clear cost 7.6 us (0.5 % of a block). Two shorter vector jobs would add a job's dispatch and wait (about 3.7 us each) to save part of that: no net benefit, so the current path stays. The largest overhead outside the jobs is the float-to-integer conversion (8.6 us, 0.6 %), also left. Release build unchanged (identical SHA-256 to the build without the stamps) |
| 28 | Done (trial accepted, pending your listening) | `detune_par` (engine/px_dsp.c): with `px_wp4_on` the master runs the upper voice, the second core the lower one over a copy of the block, ratios precomputed; summed in the serial order. Wanted by `px_engine_wp4_wants` when DETUNE is on with MIX above 0. A refused post: the master runs both. A failed join: the unfinished samples have no lower voice, the core is retired as today | `tests/engine/detune_par_test.c`: one thread, two threads and a refused post are bit for bit the serial output (CENTS and MIX moved, a MIX 0 stretch); a helper lost at 0, 20, 40 samples: finite, level within 10 %. **BlackBox 2026-12-19, tools/detune_trial.mjs (DSP block time, % of the interval, p50 / p99.9 / largest):** DETUNE alone 40 / 50 / 48 serial → 30 / 40 / 37 two-core (load 32 → 24); with ENSEMBLE 70 / 80 / 79 → 55 / 70 / 65; with ENSEMBLE and ACOUSTIC SIM the serial build shed a block (shed 1, p99.9 65) and the two-core build runs it all (shed 0, 71 % load, p99.9 85, no late block). RAM-code window free 496 B |
| 27 | Partly done (board sweep) | Flashed BlackBox 0.18.0 and ran `tools/cost_table.mjs` (56 types, default settings, 2 cores, 2026-12-19); `docs/pxcost.js` regenerated. Large changes: Detune 45→20.2, Harmonizer 22.5→10.8, Poly Octave 45→38, Fuzz Face 15.3→10 | `tests/test_editor_logic.mjs` passes. **Not done:** hard attacks, quiet tails, extreme settings, mixed chains, per-model Valve/Range Master/Continuum profiling; readings are whole-percent integers |

Not done: **01, 12, 28, 29** need a board (and 26 beyond the histogram, 27 beyond the default-settings sweep) (and 26 beyond the histogram) (cache mode, FFT scratch lifetimes and DMA, deadline counters, cost sweep, two-core Detune, cabinet pipeline timing). **04, 05, 06** were looked at and not changed (03 is done for Mono Synth only): the pitch shifter's search lives inside `td_sample` so a dry skip needs a history-only path in that shifter, and the room's tail is never exactly empty on a real input (ADC noise), so a skip would alter the tail the ticket says to keep. 26A steps 2 to 4 and the Detune and Continuum listening remain.

**Verification state.** `bash tests/run_tests.sh` (native clang, Playwright skipped) exits 0 on this tree. `make test` (the container's gcc) exits 1 in this environment because its ThreadSanitizer step stops with "unexpected memory mapping"; that is the container, not these changes (it did the same before the first edit). The pitch baselines (+40 B engine state) and the protected hashes (Continuum cold start, Detune live change) were rewritten on purpose. `make wasm` and `make package` were run (RAM-code window free 928 B of 86016). Nothing was flashed, committed or published; no version change.

## Waste

### 01 · Return unused cache ways to the data cache

**Source · board trial.** [Startup](../firmware/openpocket.c#L840) calls [pxc_init](../firmware/px_cacheram.h#L17) to repurpose seven of eight data-cache ways. The release map shows zero bytes in the 28 KiB CRAM section. Initialisation also occupies 338 bytes of RAM code.

- Check absolute-address users, boot dependencies and [linker placement](../firmware/app.ld#L47). Gate reconfiguration on actual demand. Preserve the existing setup for builds with CRAM occupants.
- **Accept** after cold boots, preset swaps, flash reads, audio under redraw and USB load on both models. Verify the cache mode, empty and nonempty section builds, memory integrity and worst deadlines. Do not count returned cache as additional SRAM.

### 02 · Skip flat block EQ and unused global EQ bands

**Measured.** [eq_setup](../engine/px_dsp.c#L1440) constructs three or five sections even at unity. [Global EQ](../engine/px_dsp.c#L1855) enables all five for one change. A flat five-band block matched bypass at 0.647 µs versus 0.301 µs. One boosted global band cost about as much as five.

- Skip settled identity stages. Preserve per-band state and order through interpolation, residual decay and reactivation. Cover both processing modes.
- **Accept** with a bypass null at flat settings, unchanged active response, no step when returning to flat and lower measured flat and one-band cost. Extend [EQ edit tests](../tests/engine/eq_edit_test.c) and [global tests](../tests/engine/global_test.c).

### 03 · Reduce idle work in synth and octave banks

**Measured · trial.** Mono Synth cost 3.361 µs silent versus 3.366 playing. Hammond measured 4.833 versus 4.682 and Poly Octave 5.634 versus 5.752. Check existing idle paths in [Mono](../engine/px_mono.h), [bank synths](../engine/px_banksyn.h) and [ERB](../engine/px_erb.h) against the [anti-denormal input](../engine/px_dsp.c#L2598).

- Profile each family independently. Start with mono. Keep onset detection, phase, release tails and fast wake. Do not remove the anti-denormal offset globally. Evaluate the polyphonic cases separately.
- **Accept** only with cheaper idle blocks and unchanged first-note timing after 50 ms, 500 ms and 5 s rests. Check quiet sustained notes, high bends, retriggers, overlapping chord releases and rotary position.

### 04 · Reduce dry pitch-shifter work

**Measured.** [Pitch setup](../engine/px_dsp.c#L1022) and [fixed_pitch_sample](../engine/px_dsp.c#L2283) keep working at zero wet gain. In a two-tone run Detune took 1.731 µs dry versus 1.720 at mix 50. Harmonizer, Smart Harmony, Pitch Shift and Whammy also warrant checks.

- Suppress searches only after current and target wet levels reach zero and fades finish. Keep required history and tracking warm. Preserve dry trim and Whammy footswitch response. The two Detune histories differ because only one input is low-pass filtered.
- **Accept** with [dry endpoints](../tests/engine/dry_endpoint_test.c), [fixed intervals](../tests/engine/fixed_pitch_test.c), sustained zero-to-wet moves, no onset delay and lower dry cost. Test both PX_RUNS modes.

### 05 · Avoid inaudible room calculations

**Measured · trial.** [pa_rv_run](../engine/px_pa_run.h#L134) cost 0.835 µs total at zero mix versus 0.837 at 50. A zero wet output can still contain internal decay that becomes audible later.

- Separate output mixing from required history maintenance. Start with an empty room on sustained silence. Retain continuous processing if an optimisation changes a tail when the user raises MIX.
- **Accept** with [PA tests](../tests/engine/pa_test.c), impulses before and during mute, tail comparison on reopening and measured savings.

### 06 · Trim other dry paths without freezing modulation

**Measured · trial.** [Block selection and trims](../engine/px_dsp.c#L2567) produced dry output on the fixtures at zero MIX for Studio, Opto LA-2, Ring Mod, Bitcrusher, Lo-Fi Radio, CE Chorus, Dimension, Flanger and Uni-Vibe. Slicer DEPTH and Enhance BETTER also reached dry at the tested defaults.

- Profile each path. Keep compression detectors, clocks, sample counters, feedback and delay history as needed. Check non-default level and drive. Acoustic Sim BLEND zero selects piezo and must remain active.
- **Accept** per model with a measured saving, endpoint nulls where intended, and continuous wet re-entry during sustained audio. Run [modulation tests](../tests/engine/modulation_test.c) and dry endpoint tests.

### 07 · Share Flute harmonic calculations

**Measured prototype.** [Flute synthesis](../engine/px_mono.h#L298) evaluates five harmonic sines. Seven interleaved host passes per version fell from 4.755 to 3.888 µs median, an 18.2% reduction. Peak absolute difference was 5.22 × 10⁻⁸ full scale and RMS difference was −166.7 dBFS.

- Compute sine and cosine of the fundamental once per sample. Build harmonics two through five with angle-addition identities. Preserve offsets +0.28, −0.44 and +0.30 radians on harmonics two, three and four. Keep the breath, envelope, oscillator phase and tracker unchanged.
- **Accept** after comparing high bends, attacks, tails and the other four voices against reference renders. Report peak and RMS differences, target code size and pedal timing. Keep the original if register pressure erases the win.

### 08 · Stop repeatedly hashing unchanged state and copying MIDI presets

**Source.** [ed_service](../firmware/px_editor.h#L547) resets its interval only on a push. After 40 ms of inactivity it can hash every main-loop iteration. [Audio](../firmware/px_audio.h#L663) separately hashes the preset and [MIDI](../firmware/px_midi_io.h#L73) copies it while disconnected or send-disabled.

- Fix **19** first. Separate last-check and last-push time, or use a revision that covers all mutations. Sync MIDI once per relevant state or connection change. Keep the first outbound packet after reconnect correct.
- **Accept** with reduced idle hashes and copies, timely push delivery, no USB echo or CC burst, and unchanged local knob and footswitch response. Exercise [MIDI glue](../tests/midiio.c) and [editor watch](../tests/test_editor.mjs).

### 09 · Commit combined USB and reamp updates once

**Source.** [ed_usb_audio](../firmware/px_editor.h#L223) can call [st_commit](../firmware/px_store.h#L266) twice for one request, muting audio twice and potentially erasing four sectors without scenes or eight with scenes.

- Stage both validated changes and commit once. Coordinate with **18**. Keep temporary reamp routing out of persistent storage. Preserve the alternate bank, CRC, verification and header-last write.
- **Accept** with one sequence increment and audio hold for a combined change, none when unchanged, correct saved levels after reboot and the same behaviour with scenes present.

### 10 · Prepare tuner coefficients before the first interrupt

**Source.** [tn_capture](../firmware/px_tuner.h#L48) lazily computes the 24-tap windowed sinc. The filter then processes about 264,600 tap products per second.

- Initialise coefficients before audio starts. Benchmark symmetric tap pairing separately. Preserve capture history for instant local and remote tuning.
- **Accept** with [tuner simulation](../tests/tunersim.c), unchanged first-reading time and cents accuracy, and measured first and steady callback costs.

### 11 · Share tuner estimates across screen and Stage

**Source.** The [screen](../firmware/openpocket.c#L919) estimates every 100 ms while [Stage](edstage.js#L94) polls every 160 ms and [ED_TUNER](../firmware/px_editor.h#L513) can repeat the estimate.

- Cache a timestamped raw estimate. Keep smoothing, reference A, freshness and open/mute state correct for each consumer. Coordinate with **31**.
- **Accept** with fewer calculations when both views are open, fresh first readings, correct needle behaviour and reliable mute release on exit.

### 12 · Reclaim FFT self-test scratch

**Source · trial.** Six [boot-check arrays](../firmware/px_hwfft.h#L181) occupy 2,568 bytes of BSS after use. The check runs with audio already active.

- Prove non-overlapping lifetimes before reusing storage. Preserve alignment and isolate buffers that timed-out hardware may still write. Address **21** first.
- **Accept** with a linker-map reduction, known-vector checks, cold boots and forced refusal, timeout, FFT-only and full-offload tests. Reject any overlap with active audio or peripheral writes.

## Errors

### 13 · Report failed global saves honestly

**Reproduced.** [send](edglobal.js#L22) marks the editor saved even if [commit](pxedit.js#L304) resolves to 2, the firmware failure status.

- Handle nonzero results and thrown failures. Keep changes visibly unsaved, show the error and allow retry. Mirror [preset commit handling](edpresets.js#L110).
- **Accept** with mocked success, status 2, timeout and retry. Only a confirmed successful commit for the current revision may show “Saved on the pedal”.

### 14 · Prevent delayed replies from losing newer global edits

**Reproduced.** In [global settings](edglobal.js#L22), request HPF 20 Hz, edit to 80 Hz while the first reply is pending, then resolve it before the next debounce. The audit observed 20 then 20 sent.

- Snapshot requests and track edits and connection generations. Ignore obsolete responses. Cancel outstanding send and save timers on disconnect. Coordinate with **13**.
- **Accept** under fake timers with 20 then 80 transmitted, 80 confirmed and persisted, no obsolete saved indication and no write crossing a disconnect or device switch.

### 15 · Preserve limiter gain through unrelated global edits

**Reproduced.** [px_engine_globals](../engine/px_dsp.c#L1864) resets gain to unity. At 44.1 kHz feed a 0.9-amplitude 918.75 Hz cosine through a flat chain with limiter −12 dB. After 48,000 samples change only disabled room MIX to 42. At matching phase absolute output rose from 0.25344 to 0.67330, about 8.49 dB.

- Preserve gain for unchanged active limiting. Define deliberate behaviour for enable, disable and ceiling moves. The [release coefficient](../engine/px_dsp.c#L2788) implies about 56.7 ms at 44.1 kHz despite a 2 ms comment. Correct the explanation after verifying intent. Avoid incidental retuning.
- **Accept** against an uninterrupted reference for identical settings, inactive room edits and unrelated writes, in manual and trained modes. Add regression cases to [global](../tests/engine/global_test.c) and [training tests](../tests/engine/train_test.c).

### 16 · Prevent stale cabinet audio on accelerator fallback

**Reproduced with mock hooks.** [pa_ir_block](../engine/px_pa_run.h#L92) freezes software spectra during full offload. Feed a 0.5 impulse to software, simulate 16 successful accelerated blocks on silence, then fail the next call. Expired audio returned at 0.01624 peak, about −35.8 dBFS.

- Invalidate stale history on successful transition. Bound recovery with a fade or a time-history strategy. Avoid rebuilding eight transforms in a failing interrupt. Preserve the software-only and FFT-only paths.
- **Accept** with no expired impulse after fallback and measured continuity on sustained audio. Test initial refusal, forward, vector and inverse failure, re-enable and normal convolution. Add mock cases to [PA tests](../tests/engine/pa_test.c).

### 17 · Keep Detune centred during live edits

**Reproduced.** [Ratio setup](../engine/px_dsp.c#L1024) changes the lower target immediately while [fixed_pitch_sample](../engine/px_dsp.c#L2283) smooths only the upper voice. A depth jump from 0 to 100 gave +6.27 and −30 cents after 64 samples.

- Smooth a shared depth with reciprocal targets or matched smoothers. Preserve static ±3 to ±30 cent voicing and the upper anti-alias path. Avoid per-sample transcendental calculations.
- **Accept** with both sweep directions, block-by-block cents-centre error recorded, correct endpoints and no new clicks or worst-case load spike in either processing mode. Extend [fixed pitch tests](../tests/engine/fixed_pitch_test.c).

### 18 · Retry failed USB settings persistence

**Source.** [USB settings](../firmware/px_editor.h#L225) update live values before committing. An identical retry after failure can see unchanged values and incorrectly report success.

- Combine with **09**. Retain a dirty revision or restore failed changes coherently. Distinguish live reamp routing, saved levels and USB re-enumeration.
- **Accept** with injected first-write failure, identical retry, readback and reload. Confirm an actual successful write precedes the success reply. Test USB-only, gain-only and combined requests.

### 19 · Deliver knob updates when Stage reads the tuner

**Reproduced in the pedal simulator.** [Command completion](../firmware/px_editor.h#L536) refreshes the watch hash for reads. With watch enabled, push synth parameter 2 at 22, immediately change it to 35 and read the tuner inside 40 ms. After 120 ms the pedal read 35 but the editor had only received 22.

- Acknowledge only state actually sent or a confirmed editor mutation. Review every read-only command. Preserve suppression of editor-originated echoes.
- **Accept** in [test_editor.mjs](../tests/test_editor.mjs) with a second update delivered both with and without tuner, catalogue, level and ping reads. Repeat after a footswitch change.

### 20 · Verify coherent global settings handoff

**Source risk, unconfirmed.** [audio_globals](../firmware/px_audio.h#L466) publishes one struct and a pending flag. [a_commit](../firmware/px_audio.h#L140) consumes it during audio processing. A second write before acknowledgement needs explicit analysis.

- First establish the permitted interrupt and core interleavings. If overlap is possible, publish complete immutable snapshots with bounded handoff and coalescing. Avoid locks or waits on the audio path.
- **Accept** with alternating distinguishable configurations under rapid updates. Each block sees one whole configuration and the last edit eventually wins on one and two cores. Record a proof if existing scheduling excludes overlap.

### 21 · Keep active FFT experiments out of normal audio builds

**Source risk.** [ED_DIAG](../firmware/px_editor.h#L481) includes research vector work. [hwv_try](../firmware/px_hwfft.h#L162) checks full cabinet ownership but FFT-only operation can still use the same unit.

- Keep normal telemetry read-only and isolate active experiments in an idle diagnostic build. Preserve status replies expected by the editor.
- **Accept** by checking release and diagnostic builds in disabled, FFT-only and full-cabinet modes. Verify normal diagnostics cannot disturb audio buffers, hook state or running jobs.

### 22 · Verify bank state after uncertain write acknowledgements

**Source risk.** [writeSlots](edpresets.js#L102) rolls back acknowledged slots after an error. Losing the final reply can leave the actual RAM or committed bank uncertain.

- Simulate a dropped slot or COMMIT reply after the pedal applied the operation. Re-read affected slots and scene data before declaring rollback or retrying. Preserve unsaved active edits.
- **Accept** with interrupted bulk restore, reconnect, failed commit and undo. The displayed bank must match readback and a subsequent reboot. Report uncertainty if verification is impossible.

### 23 · Make package checksums independent of older builds

**Observed locally.** [Packaging](../tools/op.mjs#L23) hashes a wildcard, so old packages entered the checksum file. [CI](../.github/workflows/build.yml#L13) also collects a wildcard.

- Stage the current manifest, its two named device packages and binary in an isolated output directory. Generate checksums and upload from that set. Preserve historical files outside it.
- **Accept** with matching file lists and hashes from clean and deliberately populated workspaces, failure on missing current files and no unrelated uploads. Extend [build tests](../tests/test_op.mjs).

### 24 · Correct the retired TONE3000 callback instructions

**Source.** [Legacy callback](t3k.html#L29) directs users to an absent editor model browser.

- Check registered redirect dependencies before changing the route. Preserve required callbacks or provide an accurate retirement notice and current editor link.
- **Accept** by opening the legacy URL directly and testing any supported callback flow. No dead model navigation or misleading instructions remain.

### 25 · Remove stale test and catalogue warnings

**Observed in the native suite.** [MIDI fixtures](../tests/midisim.c#L151) initialise more fields than the current config contains. [Pitch labels](../engine/px_dsp.c#L273) include unused PN_PSH and PN_DROP arrays. [Editor assertions](../tests/test_editor.mjs#L315) call block 7 delay even though it now selects Drive.

- Align fixtures with actual fields, verify unused references, and correct stale descriptions. Preserve physical button names, compatibility aliases, catalogue numbering and migration logic.
- **Accept** with the affected warnings gone under the original warning flags, unchanged catalogue and stored IDs, and passing MIDI and editor tests.

## Improvements

### 26 · Measure the full audio deadline across both CPUs

**Measurement prerequisite.** [dsp_block](../firmware/px_audio.h#L167) measures only part of a service interval. At 64 frames the interval is about 1.45 ms. [Load shedding](../firmware/px_audio.h#L238) evaluates paired callbacks at an 85% threshold while individual DSP overruns are counted separately.

- Measure IRQ entry, capture, post-to-start, CPU0 and CPU1 work, join wait and output readiness. Use bounded counters and collect results outside the interrupt. Compare instrumentation enabled and disabled. Include normal CPU1 execution, [shared bank mode](../engine/px_dsp.c#L2804) and fallback.
- **Accept** with per-board p50, p99, p99.9 and maximum times plus overruns, missed callbacks, shedding and clipping. Include simultaneous USB audio, editor activity, screen redraws and Bluetooth MIDI. Record the firmware build and sample count so trials are comparable.

### 26A · Audit the trim table and match perceived loudness across effects

**High-priority quality check before 27 and any gain changes.** The [static trim table](../engine/px_trim.h) targets mean loudness at noon. [Factory type defaults](../engine/px_dsp.c#L1099) differ from noon, some models apply their own gain compensation, and the [runtime trim path](../engine/px_dsp.c#L1737) excludes Gate, EQ and Boost. A single synth type can also contain voices with different output levels. Check the complete signal path before changing a table entry.

**Host baseline complete.** See the [effect volume audit](#effect-volume-audit) for measured levels, ranked exceptions and proposed follow-ups. The new eight-source comparison supersedes the five-loop screening pass. The Loops column preserves that comparison. Calibration, listening and board validation remain open.

1. **Repair the measurement workflow first.** [level_trim.py](../tools/levels/level_trim.py#L8) resolves its root to tools, hard-codes old counts and labels, includes retired Delay and Reverb and lacks current Drive and Filter tables. Correct the root, enumerate canonical types using the engine catalogue, preserve reserved indices and explicitly declare internally matched or excluded types. Add a read-only report mode. Generate proposed changes into a separate file and reject missing or duplicate IDs before replacing anything. Fix obsolete tool paths in comments.
2. **Compare like with like.** Render each of the 56 models separately with identical input history and patch volume, first at actual defaults and then at documented unity settings. Include all five Mono voices and the other synth voicings. Disable Valve, automatic and trained gain correction, output EQ, limiter, IR and room for the reference pass. Measure the independent Valve separately. Repeat at soft, normal and hard playing levels. Check gate attenuation, Slow Swell attack, intentional boosts and level controls against their musical intent. Never flatten deliberate gain or make up for silence.
3. **Check switching and headroom.** Log BS.1770 integrated loudness relative to bypass, per-loop minimum and maximum, short-term changes on switching, true peak and clipping. Add direct type-to-type comparisons, long notes, chord and single-note fixtures, quiet tails and the three local recordings when available. Flag silent or gated-out material separately. Listen to outliers at fixed monitor volume. A large spread with a small mean needs investigation before a static trim change.
4. **Validate proposed corrections.** Adjust only the responsible layer, such as a per-type trim, voice compensation or default level. Preserve dry endpoints and user gain ranges. Retest all factory patches, scene changes, stored preset compatibility, PA output, leveller and limiter interaction. Verify on both boards using the recorded dry reference.

- **Accept** with a reproducible before/after table and listening notes. Proposed review flags are mean deviation beyond ±1 LU for nominally unity effects, any individual loop beyond ±3 LU, unexpected switch jumps or reduced peak headroom. Document intentional exceptions per model. Add regression tests for accepted levels and ensure a second calibration run is stable. Leave coefficients unchanged until the evidence supports adjustment.

### 27 · Recalibrate effect costs and identify hot signal paths

**Measured host shortlist.** [Editor cost data](pxcost.js#L3) uses an older BlackBox sweep. Harmonizer and Detune estimates of 22.5% and 45% were provisional. Poly Octaves, Jazz Organ, Fuzz + Wah, String Pad and Silicon Fuzz were expensive host presets.

- After **26**, run [cost_table.mjs](../tools/cost_table.mjs) on a designated test unit, preserving the prior patch. Add hard attacks, quiet tails, extreme settings and mixed chains. Profile Valve, Fuzz Face, Range Master, Acoustic Sim and Continuum separately. Check solver iterations and alias energy before changing oversampling or precision.
- **Accept** with repeatable board data, measurement date, firmware, model and uncertainty. Update the generator before regenerating data. Compare [editor estimates](edcost.js) to actual mixed-preset results. Keep estimates advisory.

### 28 · Trial a two-core Detune implementation

**Trial after 17 and 26.** Detune has independent upper and lower histories. [CPU dispatch](../firmware/px_audio.h#L410) already assigns CPU0 as master for eligible banks.

- Prototype separate outputs on the two cores, summed in original order. Never post recursively from CPU1. Handle rejected work and partial completion without advancing a voice twice. Do not disrupt existing [bank splitting](../engine/px_banksyn.h#L304).
- **Accept** only with matching audio, bounded worker-loss recovery, improved high-percentile deadlines and no UI or USB regressions. Compare serial, helper refusal and mixed bank presets with the same settings. Retain serial if the result is marginal or worse.

### 29 · Measure the complete hardware cabinet pipeline

**Trial after 16, 21 and 26.** Historical measurements of about 4 µs per real-128 transform exclude conversion, copying, vector work and waiting. [hwc_block](../firmware/px_hwfft.h#L121) duplicates 4,352 bytes of ring storage and copies 520 bytes per block to run a contiguous job. The wait limit is 200 µs per job.

- Time every stage. Compare the current mirrored ring against two shorter vector jobs only if the copy is significant. Preserve alignment, scaling, saturation, boot checks and fallback. Avoid real-64, documented in the driver to hang the unit.
- **Accept** only with a net benefit including dispatch and worst-case waits. Compare impulse, full-scale, quiet and near-clipping signals to software. Verify timeout recovery and absence of new overruns. Keep the current accelerator path as the reference.

### 30 · Budget RAM by region and measured use

**Release map.** Free bytes were 1,176 in RAM code, 14,184 main RAM, 22,528 low RAM and 106,864 in the DSP pool. The regions have different constraints. See [linker script](../firmware/app.ld#L15), [placement tool](../tools/ramcode.py) and [engine storage](../engine/px_dsp.h#L394).

- Report per-region changes in CI. Measure flash hot spots before moving code. Consider sharing Detune's second voice storage with mutually exclusive Smart Harmony and Bass Sim state only if pool pressure warrants the estimated 6.3 KiB gross saving. Audit resets, precomputation and fades first. Never overlap Mono Synth and Smart Harmony or the two simultaneous Detune histories.
- **Accept** with map deltas, stack margins, placement checks, no additional flash-write hazards and repeated type, scene and preset changes without old state leaking. Prefer leaving spare pool space over a risky overlay.

### 31 · Bound Stage tuner requests and reconnect cleanly

**Source risk.** [Stage polling](edstage.js#L77) starts a request every 160 ms while [the transport](pxedit.js#L118) serialises and retries requests. Slow replies can queue obsolete reads.

- Allow one poll in flight, discard stale completions and cancel future polling on close or disconnect. Keep tuner-open and mute status authoritative. Restore display and wake-lock behaviour on exit.
- **Accept** with delayed replies, timeouts, repeated open/close, reconnect and manual pedal exit. Verify queue depth stays bounded and a late response cannot reopen or repaint a closed tuner.

### 32 · Expose dropped Bluetooth MIDI messages

**Source.** The [BLE input queue](../firmware/px_ble.h#L30) silently drops messages when all 32 entries are occupied.

- Add overflow and peak-occupancy counters with bounded interrupt work. Surface them in compatible diagnostics. Keep calibration refusal, receive-only behaviour, ordering and USB echo suppression intact.
- **Accept** using a deterministic burst beyond capacity and simultaneous USB input. Verify counts, FIFO order, recovery and audio deadlines. Repeat with the physical radio before claiming reliable reception.

### 33 · Check Continuum cold-start noise

**Measured, audibility unknown.** Continuum peaked at 0.000686 full scale, approximately −63.3 dBFS, in the first 100 ms of digital silence. The later window was quiet. [Existing tests](../tests/engine/continuum_test.c#L155) examine the latter half.

- Add separate cold-start, bypass, scene recall and settled-silence measurements. Trace [filter and bias initialisation](../engine/px_continuum.h). Check whether the pedal fade already masks the transient.
- **Accept** with a documented first-window bound and unchanged settled output. If audible, reduce the transient without changing the drive response or delaying attacks. Otherwise keep the regression test and document the finding.

### 34 · Make the audit repeatable for future releases

**Quality work.** The baseline covered 56 selectable types, 206 controls, 32 additional voice and mode runs, 52 slot defaults, 11 global configurations and 2,642 follow-up control cases. Counts describe 0.18.0 and should evolve with the catalogue.

- Enumerate live canonical types with [engine catalogue functions](../engine/px_dsp.h#L139). Test endpoints, intermediate values, discrete labels, transitions, silence and return to bypass. Match reference filter history. Use shifted Whammy, nonzero parametric mid gain, gate releases and broadband hiss to expose conditional controls.
- Keep deterministic synthetic fixtures in tests. Where available, replay Dry.wav, Dry 2.wav and untitled.wav locally with [USB reamp](USB-AUDIO.md#reamp-mode-v110). Use the recorded dry channel for alignment. Keep private recordings out of version control.
- **Accept** with per-model coverage and failures, comparable output and timing reports, and a clear distinction between tests passed, tests skipped and board checks pending. Preserve the [protected audio tests](../tests/protected.sh), [pitch suite](../tests/pitch_qa.sh), both native worker tests including ThreadSanitizer, browser tests and installer simulations. The optional original PocketX_016 package was absent from the audit.

### 35 · Keep the editor's cost estimates true for every effect

**Found 2026-12-19.** The editor's effect picker showed Detune at 45 % after the board sweep had measured 20 % (`docs/pxcost.js` was regenerated, but the published editor still carried the old table). Detune is also cheaper at MIX 0 (voices parked) and on two cores, which a default-settings sweep does not show.

- Regenerate [pxcost.js](pxcost.js) with [cost_table.mjs](../tools/cost_table.mjs) after any change that moves a type's cost, and record the firmware and date it was measured on in the file (the editor can then say when the figures are older than the pedal's firmware). Publish with the editor; a stale table is a wrong label.
- Measure each type at its cheapest and dearest setting where cost depends on it (MIX 0 and 100, interval, voices, mode), not at the defaults only, and keep the whole-percent resolution in mind: a type that reads 1.0 may be 0.4 or 1.4. Give the picker a range or a rounded label where the spread is large.
- Compare the editor's sum for each of the 52 saved presets with the load the pedal reports for it (`tools/timing.mjs --all`). Report the largest errors and which types cause them.
- **Done 2026-12-19 (partly).** [pxcost.js](pxcost.js) now carries `COST_MEASURED` (firmware, date, idle), a test fails on a retired type or a missing stamp, and the editor shows the pedal's own share for a block that is running (`ownCost`), so settings-dependent types read true. [cost_check.mjs](../tools/cost_check.mjs) over the 52 saved presets: idle is 14 %, not 12; with that, estimates land within about ±2 points except WHAMMY +12 (measured 40, table 9), Pitch Shift −2 st (25 vs 22), Ziggy / POLY OCT FUZZ (51 vs about 46), Amps / CONTINUUM (37 vs about 31) and Jazz Organ (46 vs about 51). The dearest-setting sweep ([cost_ranges.mjs](../tools/cost_ranges.mjs), 23 types at 5 % or more, each setting at 0 and 100) is in `COST_MAX`, and the picker shows a range such as 9–25 % where the spread is 4 points or more (Whammy, Harmonizer 11–23, Continuum 13–16). Detune's default now reads 11.8 on two cores (the table said 20.2). A sweep at 0 and 100 can miss a setting that costs most in the middle or by choice (Whammy +12 read 40 on the board against 25 here). **2026-12-19, second pass, with a guitar playing.** The first table was measured with nothing playing, which understates types that follow the input: with the bundled loops playing into the pedal over USB (`tools/bed.mjs`, now on by default in `cost_table.mjs` and `cost_ranges.mjs`; `--silent` for none), Mono Synth reads 28.3 (was 22.3), Fuzz Face 14.2 (10), Smart Harmony 31.3 (27.7), Range Master 7.8 (5), Bass Sim 14.5 (19.5); the rest within 2 points. [cost_validate.mjs](../tools/cost_validate.mjs) puts 116 random chains (2 to 7 blocks, random types and settings, a quarter at 0 or 100) on the pedal and compares the pedal's load with the table's sum: with the default figures the error against the pedal is median -2, 10th to 90th percentile -5.5 to +1.6, rms 4.1 points (14 of 116 under by more than 5); counting halfway to the dearest setting (`costFit`, what the "may not fit" check now uses) it is median -1, rms 3.9, 5 of 116 under by more than 5. The pedal shed a block in 14 of the 130 chains (and the load it then reports is after the shedding, 45 to 76 %); the table put all 14 at 67 or more (11 at 80 or more; the first nine by the earlier table), and no unshed chain read above 78 %, so the "may not fit" warning (85) is not missing a chain the pedal sheds, though a chain the table puts at 67 to 79 can be shed. A running block reads the pedal's own share, so the table matters only for a block not yet on. `COST_MAX` also takes the dearest share seen in those runs. Remaining spread: settings-dependent types (Mono Synth 24 to 37, Whammy 10 to 25 in a chain but 40 at +12 on the board, Fuzz Face 10 to 18, Continuum 13 to 17 in a sweep but about 23 in the factory Amps preset); the editor shows the range for those. The sources hash of the engine is stamped in `pxcost.js` (`tools/cost_sources.mjs`) and `tests/test_editor.mjs` fails when the engine changes after the measurement: measure again, or `cost_table.mjs --restamp` when `cost_validate.mjs` shows the table still holds. **Still open:** a test against the age of a type's last engine change is not written.
- **Accept** with a table dated against the running firmware, a test that fails when `pxcost.js` and the type list disagree or the table is older than a type's last engine change, and the preset comparison inside ±5 points for all but flagged presets.

### 36 · Fuzz Face: TONE in place of PICKUP, without hiss

**Requested 2026-12-19.** [FUZZ FACE](../engine/px_dsp.c#L336) has PICKUP (single coil, P90, humbucker) as its third setting. Replace it with TONE. POLY OCT FUZZ has a tone control that adds hiss; neither fuzz may do that.

- Choose what TONE does in the circuit (a post-fuzz treble roll-off, as a Fuzz Face has none: see the research under 37) and keep the old PICKUP loading as a fixed voicing, so saved presets keep their sound as far as possible. Map old stored values on load (`px_block_canonical`).
- Measure the noise floor with the guitar silent and with a held note at TONE 0, 50 and 100 and FUZZ at 100: no rise in hiss against the current default. Check at 44.1 and 48 kHz.
- **Accept** with the setting renamed in the editor help, about text and docs, `edhelp.js` and `SOUNDS-AND-CONTROLS.md`, a noise table, and the engine tests passing (`make wasm`).

**Done 2026-12-19 (host, flashed; listening pending).** TONE (setting 3) replaces PICKUP and only takes treble off (100 = the circuit as it was); the pickup is fixed at P90. Hiss above 4 kHz at FUZZ 100 and a noise input of about -52 dBFS: Fuzz Face -80.6 / -78.4 / -76.4 dB at TONE 0 / 50 / 100; Poly Oct Fuzz -60.2 / -57.6 / -55.4 against -54.0 / -50.1 / -47.2 before (its TONE used to add up to 3.5 dB of treble). `tests/engine/fuzz_volume_test.c`. A stored PICKUP value now reads as TONE (a humbucker setting of 100 sounds flat, a single coil of 0 sounds dark): old presets need a look.

### 37 · Fuzz Face and POLY OCT FUZZ: one circuit, and the guitar's volume control

**Requested 2026-12-19.** Check that POLY OCT FUZZ and FUZZ FACE are modelled on the same Fuzz Face code, and that both clean up and turn "glassy" as the guitar's volume is rolled off.

- Research what a Fuzz Face does as the guitar volume falls: the fuzz drops out and the sound cleans up toward a thin, bright, glassy tone, because the pedal's low input impedance loads the pickup and the volume pot becomes the signal's source impedance. Record the sources in this file.
- Compare the code paths ([circuit](../engine/px_pedals.h#L395) against the [clipper](../engine/px_dsp.c#L1402)). State which parts are shared and which are not.
- Test with the input scaled to 100, 70, 40, 20 and 10 %: harmonic content (the ratio of the third harmonic to the fundamental), level and brightness of each pedal, against the research.
- **Accept** with a table for both pedals, a fix where either does not clean up, and no change to the sound at full volume beyond what 36 asks.

**Done 2026-12-19 (host, flashed; listening pending).** Not the same code: FUZZ FACE is the transistor circuit (`px_pedals.h`), POLY OCT FUZZ the older static clipper (`px_dsp.c`, `fuzz_setup`). Research: a Fuzz Face has a low input impedance (about 5 to 20 k) that loads the pickup (inductance 2.5 to 8 H) into a low-pass, so it sounds smooth and rolled off; turning the guitar down lowers the source impedance, the loading fades and the gain follows, so the fuzz drops out and the tone turns clear and bright (sources: Wikipedia on the Fuzz Face, Premier Guitar on input impedance, the Seymour Duncan, TDPRI and PedalPCB forum threads; community consensus rather than a circuit paper). Both pedals now fade their input below a normal playing level (`fz_vol`, knee 0.03, instant attack, 1.5 s release; linear below the knee). At 10 % guitar volume the output is about 20 dB down for the Fuzz Face and 8 dB for Poly Oct Fuzz. Not modelled: the source-impedance brightening ("glassy"), and the circuit stays fuzzy at FUZZ 100 and low volume. Needs your ears.

### 38 · Hammond: percussion fixed per register, RELEASE in place of PERC

**Requested 2026-12-19.** The Hammond has REGISTER and PERC. Set the percussion to a value that suits each register's genre (blues, gospel, jazz and so on), remove the PERC control, and put in the RELEASE setting that ENSEMBLE has.

- List the registers and the percussion each should carry (on or off, second or third harmonic, fast or slow decay, soft or normal) with the reason. Keep the key-click and tone as they are.
- Old presets: the stored PERC value is ignored, the stored settings keep their other meaning; check `px_block_canonical` and factory preset 22.
- **Accept** with RELEASE behaving as on ENSEMBLE (same range and curve), the editor text updated, and the engine tests passing.

**Done 2026-12-19 (host, flashed; listening pending).** PERC removed; each register carries its percussion (JIMMY strong, BLUES medium, ROCK light, GOSPEL none); RELEASE (10 ms to 1.5 s) takes its place at setting 2, default 5 (the old fixed fall of about 15 ms). A saved Hammond preset keeps its old PERC number as the RELEASE value (60 gives a long release): old presets need a look.

### 39 · Flute: less breath noise at high TONE

**Requested 2026-12-19.** At high TONE the breath sound of the Flute voice is overpowering. Reduce it slightly.

- Measure the breath level against the tone at TONE 0, 50 and 100 and reduce the high end of that curve by about 2 to 3 dB; keep the attack chiff.
- **Accept** with before and after levels in this file and your listening.

**Done 2026-12-19 (host, flashed; listening pending).** Breath scaled by 1 / (1 + 0.1 (cut - 1)) when TONE opens the filter: -6 dB at TONE 100, about -2.5 dB at TONE 75, none at and below TONE 55.

### 40 · Mono Synth: no beep when a string is touched or muted during a note

**Requested 2026-12-19.** An overtone can trigger a near-beep if a string is touched at the wrong moment, or muted slightly, during a note.

- Reproduce on the host: a note whose amplitude drops and whose pitch estimate jumps to a harmonic. Find which path produces the beep (the pitch tracker locking to an overtone, the envelope reopening, or the voice's pitch glide).
- Fix by holding the tracked pitch while the level falls and by requiring a larger change or a new pick before the pitch follows an overtone.
- **Accept** with a render of the case before and after, no change in the onset test of ticket 03's note, and `mono_test` passing.

**Done 2026-12-19 (host, flashed; listening pending).** Reproduced (`tests/engine/mono_mute_test.c`): a string touched over its node left the octave ringing, the voice jumped to it and kept 28 to 40 % of its level in all five voices. The tracker now refuses a jump to 2x to 5x the pitch with no new pick and closes the voice until the next pick; muted strings and picked octave changes are unchanged (`mono_test` passes).

### 41 · Editor: check the firmware on start and offer a newer one

**Requested 2026-12-19.** When the editor launches it should read the firmware on the pedal, check whether a newer one is available, and offer to go to the download page if so.

- Compare the pedal's version with `docs/firmware/manifest.json` (the same file the installer reads). Show one quiet message with a link to the installer; no nag after dismissal for the same version.
- Handle a pedal on the official firmware, an offline editor and an unreadable manifest without a message.
- **Accept** with a test in `tests/test_editor.mjs` for newer, same, older and unreadable cases.

**Done 2026-12-19 (host).** `docs/edfwcheck.js`; `docs/editor.js` calls it after connecting. The toast offers the installer once per release (kept in localStorage); silent for the same or a later release, the official firmware, an offline editor or an unreadable manifest. Tests in `tests/test_editor.mjs`. Needs the editor republished.

## Effect volume audit

**0.18.0 host results for ticket 26A.** All 56 selectable models were measured individually. At their starting settings **43 of 56** averaged within ±1 LU of bypass. **37 of 56** also stayed within ±3 LU on every recording. The other 19 deserve review. A flag can reflect intended dynamics, boost or spectral emphasis. It does not establish a faulty trim.

**Listening on the BlackBox, 2026-12-19 (tools/listen.mjs, 22 cases, defaults):** Slow Swell significantly quieter than off; Choir slightly quieter on every vowel; Ensemble, Smart Harmony, Poly Octave, Lowest Octave, Acoustic Sim, Hammond, Maximizer and Signature level. Changed: Slow Swell trim +6.46 to +11.46 dB (loops mean -6.1 to about -1.1 LU, the owner's dry files about +1.7; the factory preset 05 LEVEL 55 to 38 to stay at 0), Choir trim -1.44 to -0.44. Flashed (SHA 09b285cc...). Recheck by ear after flashing: pending.

### Ranked loudness work

| Rank | Finding | Next action and acceptance check |
|---|---|---|
| 1 | **Check boost defaults and headroom.** BMBOOST averaged +18.21 LU and Range Master +5.61. Factory 03 Treble Boost was +4.29. | Confirm intended entry levels. Test a new lower starting VOLUME on fresh selections separately from existing saved settings. Play into downstream drives and the PA output. Preserve intentional boost range and clipping character. Do not subtract 18 dB from every BMBOOST preset. |
| 2 | **Investigate Slow Swell with the leveller.** Mean changed from −6.36 LU off to +6.17 with AUTO at 0 dB. The first second after engagement averaged about −12.3 LU with AUTO off. | Compare sustained-note plateaus, rests and repeated attacks. Inspect [the gain law](../engine/px_level_law.h), [envelope](../engine/px_dsp.c#L870) and [measurement window](../engine/px_dsp.c#L1783) before moving the static trim. Preserve the intended fade and check long-note headroom. |
| 3 | **Match synth voices within families.** Ensemble Bagpipe averaged +7.17 LU versus Mixture −0.20. Choir OO was −6.17 versus EE +1.45. | Check drone energy separately from note level in [bank synthesis](../engine/px_banksyn.h#L397). Trial per-voice matching and smooth vowel interpolation. Sweep continuously to check for jumps. A shared family trim cannot remove the internal spread. Keep Mono Synth unchanged unless listening contradicts its close match. |
| 4 | **Compare Smart Harmony and Poly Octave at the same perceived level.** Smart Harmony was louder on all eight sources by 3.22–4.41 LU, mean 3.84. Each effect's mean stayed close to its original offset with half and double input. | First audition approximately −1.9 dB and +1.9 dB respectively in an offline comparison. Verify dry endpoints, harmony mix, octave balances, headroom and factory patches before proposing a gain change. Keep tracking and synthesis algorithms fixed. |
| 5 | **Investigate material-dependent levels.** Lowest Octave HQ averaged −0.3 LU on bundled loops and −4.5 on the three dry files. Talk Box, Acoustic Sim, wahs and Continuum also vary by phrase. | Compare identical pitches and dynamics across registers. Check cutoff, resonance and level-dependent response. Avoid a fixed correction based on one phrase. Check Envelope Wah in factory 09 as well as in isolation. |
| 6 | **Recheck smaller consistent offsets.** Hammond, Maximizer and Signature cross the mean threshold. | Compare voicings and level control positions. Retest accepted changes against the table below with the leveller off and on. Keep deliberate character and document exceptions rather than targeting numerical equality everywhere. |

### All models against bypass

LU values are differences in integrated loudness. Positive means louder. **Mean** weights all eight recordings equally. **Loops** averages five bundled files. **Dry** averages the three owner recordings. **Range** gives the smallest and largest individual differences. **AUTO** repeats the full clips with the automatic leveller targeting 0 dB from a fresh start. **Onset** compares a one-second window starting at live engagement to the identical window bypassed. **Peak** is the highest 4× oversampled normal-level output in dBFS, not a loudness difference. M flags a mean beyond ±1 LU and R flags a recording beyond ±3 LU, using unrounded values. The independent Valve is outside the 56-model count.

| Block | Model | Mean | Loops | Dry | Range | AUTO | Onset | Peak | Flag |
|---|---|---:|---:|---:|---|---:|---:|---:|---|
| GT | NOISE GATE | 0.00 | 0.00 | 0.00 | 0.00 to 0.00 | 0.00 | 0.00 | -15.2 | — |
| GT | TIGHT GATE | 0.00 | 0.00 | 0.00 | 0.00 to 0.00 | 0.00 | 0.00 | -15.2 | — |
| GT | NOISE SUPPRESSOR | 0.00 | 0.00 | 0.00 | 0.00 to 0.00 | 0.00 | 0.00 | -15.2 | — |
| DYN | SQUASH | +0.23 | 0.00 | +0.61 | -0.93 to +1.43 | -0.16 | +0.22 | -12.9 | — |
| DYN | STUDIO | +0.06 | 0.00 | +0.17 | -0.29 to +0.45 | -0.05 | +0.07 | -14.5 | — |
| DYN | OPTO LA-2 | +0.05 | 0.00 | +0.13 | -0.48 to +0.80 | -0.08 | +0.04 | -14.7 | — |
| DYN | SLOW SWELL | -6.36 | -6.12 | -6.76 | -12.26 to -0.22 | +6.17 | -12.32 | -19.2 | MR |
| PIT | OCTAVER | -0.40 | 0.00 | -1.06 | -1.70 to +0.87 | +0.04 | -0.66 | -15.9 | — |
| PIT | WHAMMY | 0.00 | 0.00 | 0.00 | 0.00 to 0.00 | 0.00 | 0.00 | -15.2 | — |
| PIT | DETUNE | +0.11 | +0.01 | +0.28 | -0.32 to +0.37 | +0.10 | +0.03 | -12.8 | — |
| PIT | POLY OCTAVE | -1.92 | -1.80 | -2.13 | -2.49 to -1.36 | -0.11 | -3.55 | -18.5 | M |
| PIT | LOWEST OCTAVE HQ | -1.83 | -0.25 | -4.45 | -6.04 to +3.23 | -0.40 | -3.64 | -16.2 | MR |
| PIT | POG OCTAVE HQ | 0.00 | -0.15 | +0.23 | -1.71 to +1.81 | +0.22 | +0.39 | -16.9 | — |
| PIT | PITCH SHIFT | +0.60 | +0.46 | +0.84 | +0.20 to +1.12 | +0.18 | +0.66 | -15.3 | — |
| PIT | BASS SIM | +0.17 | -0.33 | +1.00 | -1.36 to +1.24 | +0.16 | +0.54 | -10.7 | — |
| PIT | SMART HARMONY | +1.92 | +1.85 | +2.02 | +1.40 to +2.09 | +0.38 | +1.98 | -15.2 | M |
| PIT | HARMONIZER | +0.26 | +0.23 | +0.31 | +0.14 to +0.39 | +0.05 | +0.27 | -15.3 | — |
| SYN | ARCADE | -0.11 | -0.11 | -0.12 | -1.58 to +1.12 | +0.08 | -0.10 | -18.3 | — |
| SYN | ENSEMBLE | +1.61 | +1.51 | +1.78 | -0.37 to +3.50 | +1.60 | +0.44 | -15.5 | MR |
| SYN | CHOIR | -1.72 | -1.21 | -2.58 | -4.63 to +0.68 | +0.36 | -2.30 | -20.0 | MR |
| SYN | HAMMOND | -1.42 | -1.73 | -0.90 | -3.06 to +0.04 | +0.09 | -3.23 | -18.3 | MR |
| SYN | MONO SYNTH | -0.09 | -0.53 | +0.63 | -1.17 to +1.85 | +0.63 | -0.17 | -20.0 | — |
| SFX | RING MOD | +0.10 | 0.00 | +0.26 | -0.21 to +0.48 | -0.10 | +0.05 | -11.3 | — |
| SFX | BITCRUSHER | -0.35 | 0.00 | -0.93 | -1.35 to +0.35 | -0.08 | -0.45 | -14.2 | — |
| SFX | SLICER | +0.05 | 0.00 | +0.14 | -0.11 to +0.33 | -0.10 | +0.23 | -13.8 | — |
| SFX | LO-FI RADIO | +0.59 | 0.00 | +1.57 | -0.92 to +2.21 | +0.24 | +0.89 | -13.1 | — |
| SFX | ACOUSTIC SIM | +0.28 | 0.00 | +0.76 | -6.94 to +3.90 | +0.43 | -0.63 | -16.1 | R |
| EQ | 5 BAND | 0.00 | 0.00 | 0.00 | 0.00 to 0.00 | 0.00 | 0.00 | -15.2 | — |
| EQ | GRAPHIC 5 | 0.00 | 0.00 | 0.00 | 0.00 to 0.00 | 0.00 | 0.00 | -15.2 | — |
| EQ | PARAMETRIC | 0.00 | 0.00 | 0.00 | 0.00 to 0.00 | 0.00 | 0.00 | -15.2 | — |
| MOD | CE CHORUS | -0.02 | 0.00 | -0.04 | -0.43 to +0.30 | +0.02 | +0.03 | -15.6 | — |
| MOD | DIMENSION | -0.01 | 0.00 | -0.02 | -0.62 to +1.34 | -0.05 | -0.04 | -15.3 | — |
| MOD | FLANGER | +0.06 | 0.00 | +0.18 | -0.79 to +0.56 | +0.07 | +0.02 | -15.2 | — |
| MOD | PHASE 90 | -0.44 | -0.30 | -0.68 | -2.68 to +1.17 | +0.02 | -1.33 | -15.2 | — |
| MOD | SMALL STONE | +0.12 | 0.00 | +0.33 | -1.34 to +1.39 | -0.04 | -0.54 | -12.2 | — |
| MOD | UNI-VIBE | +0.30 | 0.00 | +0.80 | -1.52 to +1.70 | +0.29 | +0.84 | -14.5 | — |
| MOD | OPTO TREMOLO | +0.11 | 0.00 | +0.31 | -0.30 to +0.38 | +0.37 | -0.36 | -14.5 | — |
| MOD | BIAS TREMOLO | +0.05 | 0.00 | +0.14 | -0.11 to +0.22 | +0.10 | -0.04 | -14.5 | — |
| MOD | HARMONIC TREM | +0.06 | 0.00 | +0.16 | -0.07 to +0.38 | +0.08 | +0.12 | -16.0 | — |
| MOD | ROTARY | -0.03 | 0.00 | -0.08 | -0.48 to +0.37 | +0.12 | +0.12 | -12.5 | — |
| MOD | VIBRATO | 0.00 | 0.00 | +0.01 | -0.03 to +0.01 | +0.03 | 0.00 | -15.2 | — |
| DRV | FUZZ FACE | +0.35 | +0.54 | +0.03 | -1.68 to +3.13 | +0.05 | +0.05 | -26.8 | R |
| DRV | POLY OCT FUZZ | +0.24 | 0.00 | +0.65 | -1.86 to +3.24 | +0.07 | +0.04 | -28.1 | R |
| DRV | ACOUSTIC DRIVE | +0.32 | -0.19 | +1.17 | -2.52 to +1.60 | +0.28 | +0.85 | -18.2 | — |
| DRV | CONTINUUM | +1.22 | +0.44 | +2.53 | -1.59 to +5.27 | +0.36 | +1.05 | -24.5 | MR |
| FLT | FIXED WAH | +1.86 | +1.00 | +3.28 | -0.61 to +3.95 | +0.37 | +2.37 | -11.1 | MR |
| FLT | ENVELOPE WAH | +0.80 | +0.16 | +1.86 | -5.38 to +4.02 | +0.54 | +1.96 | -12.9 | R |
| FLT | AUTO WAH | +0.89 | 0.00 | +2.38 | -4.07 to +4.69 | +0.83 | +2.02 | -10.3 | R |
| FLT | TALK BOX | +0.16 | +0.38 | -0.20 | -5.63 to +6.43 | +1.66 | +0.50 | -15.0 | R |
| BST | EP BOOST | +0.33 | +0.03 | +0.82 | -0.24 to +1.17 | +0.11 | +0.39 | -14.0 | — |
| BST | MAXIMIZER | +1.27 | +1.36 | +1.11 | +0.42 to +2.02 | +0.18 | +0.96 | -14.1 | M |
| BST | ENHANCE | +0.04 | +0.07 | 0.00 | -0.80 to +1.10 | -0.10 | -0.01 | -17.7 | — |
| BST | ACOUSTIC PRE | +0.30 | +0.42 | +0.10 | -0.03 to +0.64 | +0.04 | +0.31 | -15.6 | — |
| BST | SIGNATURE | +1.01 | +0.62 | +1.67 | -1.47 to +2.65 | +0.25 | +1.64 | -13.4 | M |
| BST | RANGE MASTER | +5.61 | +5.33 | +6.09 | +3.03 to +7.57 | +1.35 | +5.91 | -19.4 | MR |
| BST | BMBOOST | +18.21 | +17.79 | +18.91 | +15.15 to +20.48 | +9.13 | +18.64 | -7.6 | MR |
| Global | Valve | +0.05 | -0.08 | +0.27 | -0.61 to +0.45 | +0.06 | — | -18.1 | — |

### Input level and knob position

Each cell is the mean LU difference against bypass at the same input gain. Soft and hot use 0.5× and 2× the normal signal with the type defaults unchanged. Noon sets every parameter to 50, including output controls and voice selectors. This deliberately differs from a calibrated unity setting. Gate selection retains the base preset controls for the default pass. The three gate results describe guitar activity on these recordings, not noise-floor attenuation. Peak is the highest 4× oversampled output at double input gain.

| Model | Soft | Normal | Hot | Noon | Hot peak dBFS |
|---|---:|---:|---:|---:|---:|
| NOISE GATE | 0.00 | 0.00 | 0.00 | 0.00 | -9.2 |
| TIGHT GATE | 0.00 | 0.00 | 0.00 | 0.00 | -9.2 |
| NOISE SUPPRESSOR | 0.00 | 0.00 | 0.00 | 0.00 | -9.2 |
| SQUASH | +1.67 | +0.23 | -2.05 | +0.23 | -8.0 |
| STUDIO | +0.53 | +0.06 | -0.70 | +0.06 | -8.8 |
| OPTO LA-2 | +0.86 | +0.05 | -1.17 | +0.05 | -9.7 |
| SLOW SWELL | -3.63 | -6.36 | -8.18 | -0.28 | -13.2 |
| OCTAVER | -0.45 | -0.40 | -0.43 | -0.40 | -10.0 |
| WHAMMY | 0.00 | 0.00 | 0.00 | 0.00 | -9.2 |
| DETUNE | +0.09 | +0.11 | +0.10 | +0.11 | -6.8 |
| POLY OCTAVE | -1.92 | -1.92 | -1.92 | -1.92 | -12.4 |
| LOWEST OCTAVE HQ | -1.84 | -1.83 | -1.84 | -1.83 | -10.1 |
| POG OCTAVE HQ | 0.00 | 0.00 | 0.00 | 0.00 | -10.8 |
| PITCH SHIFT | +0.59 | +0.60 | +0.60 | -0.16 | -9.3 |
| BASS SIM | +0.07 | +0.17 | +0.26 | +0.97 | -4.9 |
| SMART HARMONY | +1.90 | +1.92 | +1.93 | +0.98 | -9.1 |
| HARMONIZER | +0.24 | +0.26 | +0.26 | +0.26 | -9.3 |
| ARCADE | +1.50 | -0.11 | -2.61 | -0.08 | -15.2 |
| ENSEMBLE | +3.47 | +1.61 | -1.28 | +1.00 | -12.7 |
| CHOIR | -0.16 | -1.72 | -4.07 | -2.17 | -17.6 |
| HAMMOND | +0.55 | -1.42 | -4.24 | -0.49 | -15.8 |
| MONO SYNTH | +0.37 | -0.09 | -1.10 | +0.27 | -16.0 |
| RING MOD | +0.09 | +0.10 | +0.10 | +0.10 | -5.3 |
| BITCRUSHER | -0.34 | -0.35 | -0.36 | -0.35 | -8.2 |
| SLICER | +0.04 | +0.05 | +0.05 | +0.05 | -7.8 |
| LO-FI RADIO | +0.60 | +0.59 | +0.55 | +0.11 | -8.2 |
| ACOUSTIC SIM | +0.27 | +0.28 | +0.28 | -1.21 | -10.1 |
| 5 BAND | 0.00 | 0.00 | 0.00 | 0.00 | -9.2 |
| GRAPHIC 5 | 0.00 | 0.00 | 0.00 | 0.00 | -9.2 |
| PARAMETRIC | 0.00 | 0.00 | 0.00 | 0.00 | -9.2 |
| CE CHORUS | -0.02 | -0.02 | -0.02 | -0.02 | -9.6 |
| DIMENSION | -0.01 | -0.01 | -0.01 | -0.01 | -9.3 |
| FLANGER | +0.06 | +0.06 | +0.06 | +0.06 | -9.1 |
| PHASE 90 | -0.45 | -0.44 | -0.45 | -0.44 | -9.2 |
| SMALL STONE | +0.12 | +0.12 | +0.12 | +0.12 | -6.2 |
| UNI-VIBE | +0.29 | +0.30 | +0.30 | +0.30 | -8.5 |
| OPTO TREMOLO | +0.10 | +0.11 | +0.11 | +0.11 | -8.5 |
| BIAS TREMOLO | +0.04 | +0.05 | +0.04 | +0.05 | -8.8 |
| HARMONIC TREM | +0.05 | +0.06 | +0.06 | +0.06 | -10.0 |
| ROTARY | -0.04 | -0.03 | -0.03 | -0.03 | -6.5 |
| VIBRATO | -0.01 | 0.00 | 0.00 | 0.00 | -9.1 |
| FUZZ FACE | +2.69 | +0.35 | -3.63 | -1.17 | -26.1 |
| POLY OCT FUZZ | +3.61 | +0.24 | -4.14 | +0.24 | -27.8 |
| ACOUSTIC DRIVE | +0.72 | +0.32 | -0.67 | +0.51 | -14.2 |
| CONTINUUM | +4.99 | +1.22 | -3.43 | +1.22 | -23.1 |
| FIXED WAH | +1.85 | +1.86 | +1.86 | +7.85 | -5.0 |
| ENVELOPE WAH | +1.88 | +0.80 | -0.79 | +0.63 | -5.3 |
| AUTO WAH | +0.89 | +0.89 | +0.89 | +0.89 | -4.3 |
| TALK BOX | -0.45 | +0.16 | +0.39 | +1.85 | -10.8 |
| EP BOOST | +0.32 | +0.33 | +0.32 | +6.33 | -7.9 |
| MAXIMIZER | +1.26 | +1.27 | +1.25 | +1.27 | -8.1 |
| ENHANCE | +1.41 | +0.04 | -1.24 | +6.03 | -12.6 |
| ACOUSTIC PRE | +0.29 | +0.30 | +0.29 | -0.14 | -9.6 |
| SIGNATURE | +0.99 | +1.01 | +1.01 | +0.64 | -7.4 |
| RANGE MASTER | +7.36 | +5.61 | +2.42 | -0.72 | -19.2 |
| BMBOOST | +19.59 | +18.21 | +15.12 | +18.21 | -6.8 |
| Valve | +0.13 | +0.05 | -0.55 | — | -13.6 |

### Voices, intervals and independent stages

Only the named selector changes from the starting settings. Values are eight-source mean LU versus bypass with AUTO off. Choir samples the continuous vowel control at 0, 13, 25, 38, 50, 63, 75, 88 and 100. Whammy uses the first knob value displaying each extreme. Room uses the default mix of 25. The IR used the software path.

| Family | Setting and mean LU |
|---|---|
| MONO SYNTH | LEAD -0.09 · SQUARE -0.02 · PULSE -0.13 · BASS -0.01 · FLUTE -0.10 |
| ENSEMBLE | STRINGS +1.61 · BRASS +2.53 · PIPE +1.11 · MIXTURE -0.20 · BAGPIPE +7.17 |
| CHOIR | OO -6.17 · OO-OH -5.09 · OH -2.82 · OH-AH -1.76 · AH -1.72 · AH-EH -0.32 · EH +0.36 · EH-EE +1.00 · EE +1.45 |
| HAMMOND | JIMMY -1.86 · BLUES -1.42 · ROCK -1.01 · GOSPEL -0.31 |
| ARCADE | Square +0.27 · Pulse 25% -0.11 · Pulse 12.5% -1.47 |
| WHAMMY | -12 -0.08 · +12 +0.62 |
| HARMONIZER | -OCT +0.07 · -m7 +0.03 · -5TH +0.02 · -4TH +0.08 · -3RD +0.10 · -m3 +0.13 · +m3 +0.26 · +3RD +0.26 · +4TH +0.26 · +5TH +0.26 · +m7 +0.38 · +M7 +0.36 · +OCT +0.38 |
| BASS SIM | JAZZ +0.17 · VINTAGE +0.74 · FLATS -0.79 |
| SLICER | P1 -0.59 · P2 -0.62 · P3 -0.58 · P4 +0.05 · P5 -1.17 · P6 +0.47 · P7 +0.26 · P8 -2.02 |
| ACOUSTIC SIM | DREAD +0.28 · ORCH -0.08 · JUMBO +0.54 |
| DIMENSION | 1 +0.19 · 2 -0.01 · 3 +0.14 · 4 +0.03 |
| ROTARY | SLOW -0.11 · FAST -0.03 |
| TALK BOX | WOW +0.16 · YEAH +1.02 · YOU +1.85 · WHY -0.05 · TALK +1.04 |
| EP BOOST | EARLY +0.33 · LATE +0.54 · FAT +1.29 |
| Output | IR -0.31 · Room +0.24 · IR + Room -0.08 |
| Hum | 50 Hz -0.02 · 60 Hz -0.02 · Auto -0.02 |

### Factory patch check

Normal playback of each complete factory patch, including its saved patch volume, against the same flat reference. **24 of 26** averaged within ±1 LU. This comparison does not read or modify player slots.

| Slot | Patch | Mean LU | Range LU | Peak dBFS |
|---|---|---:|---|---:|
| 01 | CLEAN COMP | +0.06 | -0.85 to +1.02 | -13.5 |
| 02 | STUDIO CLEAN | +0.10 | -0.30 to +0.55 | -14.3 |
| 03 | TREBLE BOOST | +4.29 | +1.88 to +6.29 | -21.0 |
| 04 | EP PUSH | +0.84 | -1.26 to +3.11 | -12.9 |
| 05 | SLOW SWELL | -0.19 | -6.41 to +6.59 | -12.8 |
| 06 | FUZZ FACE | -0.25 | -2.28 to +2.53 | -27.4 |
| 07 | SILICON FUZZ | +0.02 | -2.12 to +3.64 | -28.2 |
| 08 | POLY FUZZ | +0.40 | -2.15 to +3.85 | -28.8 |
| 09 | ENV WAH | +1.17 | -6.39 to +4.94 | -9.9 |
| 10 | LFO WAH | +0.98 | -3.79 to +4.11 | -13.3 |
| 11 | FUZZ + WAH | +0.21 | -4.17 to +5.13 | -28.3 |
| 12 | CE CHORUS | +0.05 | -0.19 to +0.39 | -15.6 |
| 13 | JET FLANGER | +0.12 | -0.59 to +0.87 | -15.6 |
| 14 | PHASE 90 | -0.21 | -2.84 to +1.47 | -17.2 |
| 15 | UNI-VIBE | +0.41 | -0.84 to +1.46 | -14.0 |
| 16 | SURF TREM | +0.04 | -0.27 to +0.55 | -12.8 |
| 17 | ROTARY | -0.01 | -0.55 to +0.47 | -12.3 |
| 18 | POLY OCTAVES | -0.02 | -0.64 to +0.86 | -17.2 |
| 19 | WHAMMY +12 | +0.10 | -0.30 to +0.68 | -14.9 |
| 20 | -1 STEP | -0.11 | -0.24 to +0.13 | -15.2 |
| 21 | MONO LEAD | +0.50 | -0.57 to +2.44 | -19.4 |
| 22 | JAZZ ORGAN | +0.05 | -1.53 to +1.61 | -18.1 |
| 23 | STRING PAD | +0.04 | -1.55 to +1.79 | -16.9 |
| 24 | SYNTH BASS | +0.15 | -1.56 to +2.56 | -20.2 |
| 25 | SLICER | +0.12 | -0.57 to +0.65 | -12.5 |
| 26 | NOISY ROOM | +0.17 | -0.06 to +0.47 | -14.6 |

### Reproduction and limits

- Use the [host level audit](../tools/levels/level_audit.c) as a meter and render through [the release engine](../engine/px_dsp.c) with firmware math, 44.1 kHz mono, 64-frame blocks, no fast math and floating-point contraction disabled. Use the same gated K-weighted integrated loudness implementation throughout. This is an engineering comparison, not a certified true-peak or broadcast measurement.
- Start each render from a fresh engine and base preset, all blocks and Valve off, patch volume 50, global processing off. Compare the same clip with one canonical, non-retired model enabled via [px_type_defaults](../engine/px_dsp.c#L1099). Include block zero. For Valve alone retain base drive 71 and unity level. For live engagement start bypassed with the model selected, then use px_engine_knobs one-third into the file rounded down to a 64-frame boundary. The onset column includes natural attack and detector settling, not a click measurement.
- Play arpeggio, chords, chug, lead and riff from [the bundled loops](../assets/loops/manifest.json) at 0.15×, plus Dry.wav, Dry 2.wav and untitled.wav at recorded gain resampled from 48 kHz using a 147/160 polyphase ratio. Do not normalise. The private inputs are local. Use the Loops column for public reproduction. The original 53 non-gate loop means agreed within 0.006 LU of the earlier rounded defaults pass.
- No full-scale samples occurred in the main default, sensitivity, AUTO, noon, voice or preset renders. The highest estimated hot peak was Auto Wah at −4.29 dBFS. Results apply to these inputs and the engine output before the physical output path. They do not guarantee headroom in stacked chains. Listening, actual direct type swaps, trained levelling, physical pedal verification and any gain changes remain open.

## Effect checklist

Use the relevant row when validating a ticket. Each row is a validation target or experiment, not a claim of a defect. The named settings are starting points. Include non-default trims, bypass and scene recall. Preserve the 26 factory sounds and 26 initial user slots.

| Block | Effect | Controls | Targeted check |
|---|---|---:|---|
| GT | NOISE GATE | 2 | Keep the detector running for the gate meter. Test the threshold at the noise floor. |
| GT | TIGHT GATE | 3 | Range and release interact. Preserve the fast stop when reducing idle work. |
| GT | NOISE SUPPRESSOR | 3 | HUSH needs a noise floor. Keep the tone versus hiss regression case. |
| DYN | SQUASH | 3 | Check fast attack pumping before changing envelope rates. |
| DYN | STUDIO | 4 | At zero mix skip gain application but maintain the detector. |
| DYN | OPTO LA-2 | 3 | Keep optical recovery state on dry to wet moves. |
| DYN | SLOW SWELL | 3 | Retest retriggers on legato and very short rests. |
| PIT | OCTAVER | 5 | Check octave divider resets and sub harmonics at the end of a note. |
| PIT | WHAMMY | 3 | Default unison is exactly dry here. Preserve footswitch glide on wake. |
| PIT | DETUNE | 2 | Avoid two full searches at dry. Match voice glide during edits. |
| PIT | POLY OCTAVE | 5 | Highest default serial cost in the host sweep. Verify split and join on actual chords. |
| PIT | LOWEST OCTAVE HQ | 4 | Exercise a midrange cutoff. The two endpoints alone obscure its effect. |
| PIT | POG OCTAVE HQ | 5 | Profile selected octave combinations and bank balance on both CPUs. |
| PIT | PITCH SHIFT | 3 | Profile upward and downward searches separately at extreme fine offsets. |
| PIT | BASS SIM | 5 | Measure the octave-down stage separately from the bass tone models. |
| PIT | SMART HARMONY | 5 | Keep the tracker alive through short rests. Skip muted shifter work first. |
| PIT | HARMONIZER | 2 | At zero mix preserve history without a full alignment search. |
| SYN | ARCADE | 5 | Keep arpeggio phase continuous through any idle shortcut. |
| SYN | ENSEMBLE | 5 | Test all five voices with overlapping note releases before idling bands. |
| SYN | CHOIR | 5 | Check transitions at vowel boundaries and sustained chords. |
| SYN | HAMMOND | 5 | Costly even on silence. Preserve rotor phase and percussion retrigger. |
| SYN | MONO SYNTH | 5 | High idle cost. Test bends and first high note after a pause for each voice. |
| SFX | RING MOD | 3 | Advance carrier phase if skipping multiplication when dry. |
| SFX | BITCRUSHER | 3 | Low cost. Preserve sample counter across bit and rate changes. |
| SFX | SLICER | 3 | Depth zero is dry. Retain the pattern clock across mute. |
| SFX | LO-FI RADIO | 3 | Skip wet filtering only with a clean restart of the noise and filter states. |
| SFX | ACOUSTIC SIM | 5 | Blend zero is piezo. Compare the three body models separately. |
| EQ | 5 BAND | 5 | Flat defaults match bypass. Skip settled identity bands after glide. |
| EQ | GRAPHIC 5 | 5 | Flat defaults match bypass. Preserve the five fixed centres. |
| EQ | PARAMETRIC | 5 | Bypass flat bands. Mid Q and frequency need nonzero gain to matter. |
| MOD | CE CHORUS | 3 | Keep the delay line fed at dry mix to avoid a missing first repeat. |
| MOD | DIMENSION | 2 | Compare all four settings and maintain modulator phase. |
| MOD | FLANGER | 5 | Avoid flushing feedback on a temporary dry setting. |
| MOD | PHASE 90 | 2 | Track sweep smoothness at low rates and compare phase continuity. |
| MOD | SMALL STONE | 3 | Check feedback peaks at the ends of the sweep. |
| MOD | UNI-VIBE | 3 | Dry mix is transparent here. Preserve modulation phase. |
| MOD | OPTO TREMOLO | 2 | Low cost. Check minimum gain and switching at maximum depth. |
| MOD | BIAS TREMOLO | 3 | Keep bias shaping. Check alias energy on bright input. |
| MOD | HARMONIC TREM | 3 | Test crossover cancellation with depth changes. |
| MOD | ROTARY | 3 | Preserve acceleration during slow and fast switches. |
| MOD | VIBRATO | 2 | Keep the delay tap continuous through depth moves. |
| DRV | FUZZ FACE | 5 | High signal-dependent cost. Benchmark solver iterations on hard attacks. |
| DRV | POLY OCT FUZZ | 5 | Time bank and fuzz separately before changing the existing split. |
| DRV | ACOUSTIC DRIVE | 5 | Check the actual blend law and output trim before adding dry shortcuts. |
| DRV | CONTINUUM | 5 | Small startup transient on digital silence. Check stage initialisation. |
| FLT | FIXED WAH | 3 | Low cost. Check resonance at maximum gain. |
| FLT | ENVELOPE WAH | 4 | Preserve detector memory across brief gaps in playing. |
| FLT | AUTO WAH | 4 | Keep sweep phase advancing during bypass transitions. |
| FLT | TALK BOX | 5 | Check vowel intelligibility and resonance across all five phrases. |
| BST | EP BOOST | 2 | Compare early, late and fat voicings at matched loudness. |
| BST | MAXIMIZER | 2 | Check peak expansion against global limiting. |
| BST | ENHANCE | 2 | Better zero matched dry at default loudness. Avoid assuming that at other levels. |
| BST | ACOUSTIC PRE | 5 | Skip inactive notch work only after stored filter energy clears. |
| BST | SIGNATURE | 5 | Compare tilt and saturation on strong attacks. |
| BST | RANGE MASTER | 4 | High signal-dependent cost. Sweep pickup and voicing together. |
| BST | BMBOOST | 2 | Largest live stress peak in the audit. Check output headroom into Valve and drive. |

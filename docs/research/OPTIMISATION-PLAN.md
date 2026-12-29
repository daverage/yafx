# Optimisation plan: smaller, lighter, faster

Written 2026-12-29 for the branch `full-pedal`. It follows [DSP-OPTIMISATION-SPRINT.md](DSP-OPTIMISATION-SPRINT.md), which is finished. Step 4 has been started (see the log); nothing has been flashed.

## Goals

1. **Shrink:** make room in flash and RAM, so that features no longer have to be removed to fit new ones.
2. **Lighten:** lower the load of the dearest effects, so that more of them fit together. The pedal switches a block off at 85 %.
3. **Same sound:** no change in quality, tracking or latency without the owner's approval by ear.

## Where we are

Measured on the build of 2026-12-29.

| Memory | Used | Free | State |
|---|---:|---:|---|
| Flash (the app's area) | 577,148 B of 581,564 | **4,416 B** | Nearly full |
| Main RAM | 97,028 B of 98,304 | **1,276 B** | Nearly full |
| Engine pool | | 1,848 B | Nearly full |
| Fast code RAM | 99,172 B of 102,400 | 3,224 B | Tight |
| Low RAM | 24,576 B of 24,576 | 0 | Full |
| Cache RAM | 0 of 28,672 B | 28,672 B | Leave it: buffers there added about 4 points to every preset |

Largest items in flash: fonts 138,957 B, built-in NAM captures 67,356 B (12 of 5,613 B each), code run from flash 225,156 B, code copied to fast RAM 95,880 B.

Dearest effects, in % of an audio block (`docs/pxcost.js`, default settings, guitar playing):

| Group | Load |
|---|---|
| NAM | 45 |
| POG Octave HQ, Poly Octave | 36, 34 |
| Modelled amps | 33 (JCM2000, Mark IV, Pro Mod, 5150), 28 (AC15, JCM900, Shirley), 16 (Twin) |
| Hammond and the other synths | 22 to 30 |
| Smart Harmony, Poly Oct Fuzz, Lowest Octave, Pitch Shift | 20 to 24 |
| Fuzz Face; Acoustic Sim, Feedback | 16.5; 15 |
| Reverbs; drives | 9 to 13; 8.5 to 11 |

The amps are the new target. The earlier sprints worked on octaves, synths and trackers, before the amps came back.

## Rules

1. Bit-identical (`tests/equiv.sh HEAD`), or shown to be no worse and approved by ear.
2. The pedal decides. Host timing only screens ideas.
3. Keep a load change only if it saves 1 point or more, in two runs. Noise is about 0.5 points.
4. Compare builds at the same clock. Use 360 MHz: the cost tools refuse 396.
5. One change at a time, each with its figure logged, including the failures.
6. No write to the pedal without the owner's instruction. Dry run first, and back up the presets.
7. Every build records its memory report. No step may leave less free than it found, unless the plan says so.

## Priorities

Reordered on 2026-12-29, after the first compiler trial. Step numbers are kept, so they are no longer in order.

| Priority | Step | What | Expected gain | Basis | Risk | State |
|---|---|---|---|---|---|---|
| **1** | 1 | Measure properly | None by itself; every load figure below depends on it | | Low | Next |
| **2** | 2 | Pack the large fonts | About 85 KB flash | Measured on the font data | Low | Ready; depends on nothing |
| **3** | 4 | New compiler | 10 KB flash for the engine, 24 KB with the main firmware. Speed unknown: −3 to +9 % | Size measured here; speed from its authors, on other firmware | Medium | Builds and links; sound and speed not tested |
| **4** | 4a | Hardware loops | About 0.1 points per loop run once a sample, 0.3 per loop run at four times the rate. Estimate | 63 to 67 loops fit; cycle costs measured | Low: same sound, bit for bit | After step 4 |
| **5** | 5 | Amps: profile, then restructure | Unknown until profiled | | Medium | After 4a |
| **6** | 6 | Amps: share the work between the cores | Up to about 20 points on a full chain, estimate | The cost table; the same method works after an octave | Medium, adds 1.45 ms | Delay accepted by the owner; after step 5 |
| **7** | 4b | Unrolled loops, fixed-point filters | About 5 % of a filter loop; fixed point up to 40 % of a filter's arithmetic. Estimates | Compiled code read, cycle costs measured | Low; medium for fixed point | Where the profile points |
| **8** | 7 | Octaves, drives, reverbs | 1 to 3 points each, estimate | The last sprint's results | Medium | |
| When needed | 3 | Find RAM | 4 to 13 KB | Sizes measured, sharing not proven | Medium | Before any step that needs more than the 1.3 KB free |
| Last | 8 | Chip maths (CORDIC) | Small, unknown | Published timings | Low | Only if a problem remains |
| Last | 9 | Hardware EQ probe | 4 to 5 points on POG at most, estimate | Published timings | High | Only if a problem remains |

**Why this order**

- **Measuring is first**, because neither the compiler nor the loops can be judged without a baseline.
- **Fonts stay high** although the new compiler also frees flash: they are the larger and surer gain, and they count whichever compiler wins. Steps 1 and 2 can be done side by side.
- **The compiler moves up**: it builds with no source changes, and the loop tool needs its assembly output.
- **Hardware loops come before the amp profile**: they are mechanical, keep the sound, and change what the profile shows. The amps and drives gain most.
- **RAM moves down**: nothing above it is known to need more. The new compiler does not free any (1,316 to 1,380 B free, against 1,276).

---

## 1. Measure properly

The current tools can miss a real gain, or report one that is not there.

- [ ] **1.1 Finer timing.** `firmware/px_timing.h` counts block times in 5-point steps, so p99 cannot show a 5 % change. Use 1-point steps up to 100 %, about 300 B more RAM; do it after step 3 or in a test build only.
- [ ] **1.2 Play a guitar during `timing.mjs`.** It measures silence now, unless something else plays. Use `tools/bed.mjs`, as `cost_table.mjs` does.
- [ ] **1.3 Fix `cost_validate.mjs`.** It plays `build/bed.wav` but does not make the file. In a fresh worktree it measures silence and gives no warning.
- [ ] **1.4 Count CPU time per stage in the amps** with a test-only flag, like `OPT_PROF` for the octaves.
- [ ] **1.5 One baseline.** Record size, memory, `cost_table.mjs` (two runs), timing for the heaviest ten presets, and reamp captures of five presets: clean amp, high-gain amp, POG, a synth, NAM. Start each file with 30 s of silence, and capture the cabinet and room settings.

**Done when** two baseline runs of the same build agree within 0.5 points, and the reamp error is recorded for each preset. The pedal and host have not always matched closely (WORK-PACKAGES, 2026-12-24 and 12-26), so compare build with build, not only with the host.

## 2. Pack the large fonts

Fonts are stored as plain 4-bit pixels, most of them empty or full. Simple run-length packing was tried on the real data:

| Font | Now | Packed |
|---|---:|---:|
| XL (tuner) | 47,988 B | 9,450 B |
| HG | 42,174 B | 12,259 B |
| NM (titles) | 25,200 B | 8,893 B |
| MD, LB, SM | 23,595 B | 13,284 B |

- [ ] **2.1** Pack XL, HG and NM in `tools/mkfont.py`; unpack a row at a time in `firmware/ui_text.h`. Saves 84,760 B, less a small decoder.
- [ ] **2.2** Leave the small fonts as they are. They save only 10 KB more and are drawn most often.
- [ ] **2.3** Check drawing speed on the pedal: tuner, preset change, and the PLAY screen under load.

**Done when** every simulator screen is pixel-identical to before, and there are no new late blocks on the pedal.

The 12 built-in NAM captures (67 KB) all stay: owner's decision, 2026-12-29.

## 3. Find RAM

| Candidate | Size | Idea | Check first |
|---|---:|---|---|
| Tuner buffers (`tn_lin`, `tn_buf`, `tn_d`) | 10,824 B | Share with something that never runs while tuning | What stays active under the tuner |
| Scene records (`st_scene`) | 9,516 B | Keep the current preset's; read the others from flash | Speed of a preset change; saving stays safe in a power cut |
| Bluetooth editor queue (`bed_out_q`) | 4,096 B | Smaller queue | Largest reply; phone reliability is still being tested |

- [ ] **3.1** Prove for each one who uses it and when. Take the easiest.
- [ ] **3.2** Do not move audio buffers to the cache RAM (see above).

**Done when** at least 4 KB of main RAM is free, with the store, tuner and Bluetooth tests passing.

## 4. New compiler, for the engine only

YAFX is built with JieLi's compiler, based on LLVM 4. An open one based on LLVM 23 now exists for this chip: [pi32v2-llvm](https://github.com/tidelands/pi32v2-llvm).

**For:** its authors measured 9.1 % less time over 28 synth modules, and about 4.6 % less code over other FM-1 firmwares.
**Against:** their float filter loop is still about 3 % slower than JieLi's (73.6 against 71.6 cycles), and YAFX has many of those.

Only `engine/px_dsp.c` changes compiler. The drivers and, above all, **the update loader stay with JieLi's**: a bad loader could leave a pedal that does not start.

- [x] **4.1** Get release `pi32v2-23.1.8-6`, check its SHA-256, unpack it outside the repository, and record the version.
- [x] **4.2** Compile `px_dsp.c` with the same options plus `-ffp-contract=off`. Never use `-ffast-math`. Fused arithmetic or fast maths could change the sound.
- [x] **4.3** Link it with JieLi's objects. Check `tools/ramcode.py`, `tools/check_calls.py` and that no hand-written routine changed.
- [x] **4.4** Compare the size and the fast code RAM. It must fit in 3,224 B more than today.
- [ ] **4.5** Compare the results off the pedal: run both compilers' versions of the main routines in the project's simulator on the same input.
- [ ] **4.6** With the owner's go-ahead, flash it and repeat the baseline.

**Go / no-go:**

| Result on the pedal | Decision |
|---|---|
| Heaviest presets 5 % lower or better, none clearly worse, sound the same | Adopt for the engine; then try the rest of the firmware for size |
| Faster on some effects, slower on others | Use it for the faster ones only, if the engine can be split cleanly |
| Under 5 %, or any unexplained sound change | Stop, log the figures, look again at a later release |

`make test` does not check this: it compiles for the computer, not the pedal.

## 4a. Hardware loops

The chip can repeat a short loop with no jump at all: `rep`, up to 32 bytes of code, with no jump or call inside. An ordinary loop pays 6 to 8 cycles for its jump on every pass. **Neither compiler uses `rep` for ordinary C loops** (checked in both images on 2026-12-29); in the engine only hand-written code has it: NAM and the half-band filters of the octave banks.

Counted in the audio code that runs from fast RAM:

| Counted loops | JieLi's compiler | New compiler |
|---|---:|---:|
| Fit in 32 bytes, so can become `rep` | 63 | 67 |
| 33 to 64 bytes: perhaps, if made shorter or split | 36 | 9 |
| Longer | 15 | 15 |

They are in the common path (`px_engine_part`, 15), the SFX, `rig_run`, `drive_buffer`, `triode_block`, `cab_detail_run`, `nam_run` and others. A loop run once a sample saves about 450 cycles a block (0.1 points); one at four times the rate about 1,800 (0.3 points). The amps and drives gain most.

- [ ] **4a.1 Convert them after compiling.** A small tool rewrites the compiler's own assembly: a counted loop of up to 32 bytes with no jump or call inside becomes `rep`. The arithmetic is untouched, so the sound is the same bit for bit, no C changes, and new effects benefit too. It needs the new compiler's assembly output, so do it after step 4.
- [ ] **4a.2 Refuse the unsafe ones.** Skip a loop that reads its own counter, is entered from outside, or lies within another `rep`. `rep` leaves the counter at 0, as the ordinary loop does, but a count of 0 skips the body instead of running it.
- [ ] **4a.3 If step 4 ends with JieLi's compiler,** write the hottest ones by hand instead: `triode_block`, `drive_buffer`, `rig_run`.
- [ ] **4a.4 Measure** a high-gain amp, a drive and the empty chain on the pedal. Keep it if an amp drops by 1 point or more.

## 4b. Unrolled loops and fixed-point filters

For the loops too long for step 4a.

- [ ] **4b.1 Unroll the shortest hot loops** by 2 or 4, starting with `bq_block2` (about 55 cycles of work a sample before the jump) and the small loops in `rig_run`, `triode_block` and `drive_buffer` (7 to 27 cycles). Bit-identical. It costs fast code RAM, which is short: record it.
- [ ] **4b.2 Fixed-point filters, a trial on one.** The float unit is not pipelined: a multiply and an add take 4 cycles, an integer multiply-add 2. A filter's arithmetic is about 18 cycles in float and 10 in fixed point. NAM already uses this. Try the oversampling filters first. Not bit-identical: require an error below -100 dB, no limit cycles at low frequencies, and the owner's ear.

Do 4b.1 after steps 4 and 4a: the new compiler may unroll differently, and `rep` is better where it fits.

**Not worth a trial for load:** the chip's sample-rate converter (about 700 cycles an output, and its fixed filter would change the sound) and its packed 8 and 16-bit instructions (too coarse for the audio path). The memory-copy unit (`DMA_COPY`) is untested, but no large copy is known in the audio path.

## 5. Amps: profile, then restructure

Most of the amps cost 28 to 33 % and share one path (`engine/px_rig_run.h`), run at four times the sample rate.

- [ ] **5.1** Split the cost: oversampling up and down, gain stages, tone, the rest.
- [ ] **5.2** Read the compiled inner loop. Look for values reloaded or moved to the stack; that is what paid on the octaves (3.2 and 3.6 points).
- [ ] **5.3** Fix the largest item first, bit-identical.

Not allowed without approval by ear: less oversampling or fewer stages.

**Done when** the dearest amp is at least 3 points lower, or the profile shows that nothing big is left.

## 6. Amps: use the second core

After an octave or a synth, the amp, cabinet and effects behind it already run on the second core (`engine/px_tail.h`, bit for bit the same sound). A plain drive + amp + cabinet + reverb chain has no octave, so it stays on one core. By the table, drive 10 + 5150 33 + cab 5 + delay 4 + hall 11 is about 63 % on that core. With everything after the amp on the other one, the busier core would carry about 43 %, before the cost of handing over.

- [ ] **6.1** On the host, hand over the end of such chains too: `px_engine_tail_wants` decides when.
- [ ] **6.2** Only do it when the chain would otherwise be too heavy, as it adds one block of delay (1.45 ms).
- [ ] **6.3** Measure drive + 5150 + cab + delay + hall both ways.

The owner accepts 1.45 ms more delay on heavy amp presets (2026-12-29). Presets with an octave or a synth already have it.

## 7. Octaves and drives

Do this after step 4, with whichever compiler won.

- [ ] **7.1** POG and Poly Octave: look again at the second pass (the voices), which took about 70 % of the bank's time when last measured.
- [ ] **7.2** Fuzz Face (16.5 %) and the four fitted drives (10 to 11 %): profile as in step 5. They share the oversampling code, so a gain there may count for the amps too.
- [ ] **7.3** Reverbs (9 to 13 %): profile once. Stop if no stage stands out.

## 8. Chip maths (CORDIC)

The chip can do square root, sine, exponential and logarithm in about 20 to 45 cycles. The published speed-ups are against slow library versions; YAFX's own (`firmware/px_math.c`) are already short, and the unit was found no faster for `tanh`.

- [ ] **8.1** Time square root, sine, exponential and power against `px_math.c` on the pedal.
- [ ] **8.2** List where each is called for every sample. Calls made only when a knob moves do not matter.
- [ ] **8.3** Replace only where the saving is 1 point or more. The results are not bit-identical, so compare by ear and by reamp.

## 9. Hardware EQ probe

The chip has a filter unit that works beside the cores ([measurements](https://github.com/joakimeriksson/fm1-emu/pull/102), [driver](https://github.com/joakimeriksson/fm1-dock/pull/29)). It is not fast, at about 0.3 to 0.4 % of a block per filter, and YAFX's EQ effects cost only 0 to 2 %.

The one good fit is the first pass of the POG bank. It would take about 190 µs there, against about 65 µs on each core now (estimates), so the cores need other work meanwhile. It also needs about 4.6 KB of RAM.

- [ ] **9.1** Only if POG is still a problem after steps 4 and 7: a test build that runs these filters on the unit while both cores are busy.

**Drop it if** it saves less than 3 points, clicks when settings change, or disturbs the audio.

---

## Not in this plan

Ruled out by measurement or by the owner ([WORK-PACKAGES.md](../WORK-PACKAGES.md), "Dropped or not pursued"): a higher clock or voltage, the vector unit for NAM or the filter banks, float multiply-accumulate in the bank loops, skipping idle bands, buffers in the cache RAM, and lower-quality modes.

## Decisions of the owner

| Question | Answer |
|---|---|
| Start with steps 1 and 2? | Yes (2026-12-29) |
| Flash the new compiler's build for step 4.6? | Yes, once both compilers' output has been compared off the pedal (2026-12-29) |
| How many of the 12 built-in NAM captures stay? | All (2026-12-29) |
| Is 1.45 ms more delay acceptable on heavy amp presets (step 6)? | Yes (2026-12-29) |

## Log

| Date | Step | Result |
|---|---|---|
| 2026-12-29 | 4.1 to 4.4: new compiler, off the pedal | Release checked and unpacked in `~/.pi32v2-llvm`. The engine compiles unchanged (drop `-mfprev1`: `-mcpu=r3` includes it) and links with JieLi's linker. Flash 10,032 B smaller; hand-written routines byte-identical. **Trap:** it inlines less, so hot helpers stay in flash: add `hb_br3 td_ncorr td_job_eval td_aa_track pxp_ff_bjt bs_kband_set amp_gain` to `RAM_DSP`. With them, 2,656 B of fast code RAM are free (3,224 before). Speed and sound not yet tested |
| 2026-12-29 | Priorities reordered | After the compiler trial, at the owner's request |
| 2026-12-29 | New compiler, whole firmware (extra trial) | All of it compiles with no errors, start-up assembly and JieLi's I2S bitcode included. Engine and main firmware from the new compiler, the rest from JieLi's: links, 553,420 B, **23,728 B smaller**. Not run on a pedal. The update loader stays with JieLi's |
| 2026-12-29 | 4a added | Loops counted in both images |
| 2026-12-29 | 4b added | Compiled loops read: `rep` in 9 functions of the image, none of them a compiled filter, drive or amp loop |
| 2026-12-29 | Plan written | Sizes and font packing measured on the computer; nothing changed in the firmware |

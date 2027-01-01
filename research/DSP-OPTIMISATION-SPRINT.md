# DSP optimisation sprint

Plan, task list and log. Started 2026-12-28 on the branch `research/dsp-optimisation-sprint`, from `8190a22` (0.19.14).

The owner opened this work on 2026-12-28. It is an exception to the 0.19.14 maintenance freeze for the tasks below only. It replaces the twelve work packages of the first brief (`docs/FRAMEWORK-INPUTS.md`, not in Git). [Not pursued](#not-pursued) says what was left out and why.

## Goal

Lower the load of the heaviest effects without a loss in sound, tracking or latency. Headroom buys combinations of effects: the pedal sheds a block at 85 %.

## Rules

1. **A change is bit-identical, or it is proven not worse and the owner has listened to it.** Bit-identical means `tests/equiv.sh HEAD`.
2. **The pedal decides.** Host timing only screens ideas. An earlier split of the octave loop was sound on paper and slower on the pedal.
3. **Accept a saving of 1 point of block load or more**, or a repeatable smaller one on several effects. The noise between runs is about 0.5 points.
4. **Measure the peak as well as the mean.** Late blocks come from peaks.
5. One change at a time, each behind a switch or in its own commit. Revert what does not pay, and log the figure.
6. **No write to a pedal without the owner's instruction**, dry run first.
7. An engine edit needs `make wasm`. `docs/pxcost.js` is measured again when the cost of an effect changes.
8. Fast code memory is the tight budget: 8,256 B free at the start.

## Tasks

Status: Open, In progress, Done (host), Done (board), Dropped.

### T1. One-bit choice of the pitch tracker's lags

Mono Synth, Smart Harmony and Feedback share one tracker. Each sweep (about 5 ms) correlates the signal with itself at 178 lags, 120 to 184 products each. The trial compares the signs of the samples first, 32 at a time, and computes the real correlation only at the peaks of that score. The idea comes from the bitstream autocorrelation in [Cycfi Q](https://github.com/cycfi/q) (MIT). The code is our own.

The schedule is unchanged: a skipped lag still takes its place, so a sweep ends at the same sample and latency stays the same.

| Task | Status | Done when |
|---|---|---|
| T1.1 Screen the idea on recorded guitar | Done (host) | Agreement and work left are known |
| T1.2 Build it behind `PX_MO_BITS` (default 1 since T1.8) | Done (host) | `equiv.sh HEAD` identical with the switch off; the trial builds for the pedal |
| T1.3 Existing tracker tests with the switch on | Done but for one case (T1.4) | All pass at 44.1 and 48 kHz. **One fails at 48 kHz** |
| T1.4 Two strings at once: the missed survivor at 48 kHz | Accepted: `mono_overlap` allows 2 at 48 kHz with the switch on | Fixed without a higher peak load, or the owner accepts it. The pedal runs at 44.1 kHz |
| T1.5 Run the trial's tests from `run_tests.sh` | Done (host), at 44.1 kHz | The switch cannot rot unnoticed |
| T1.6 Cost on the BlackBox, switch off and on | Done (board): **mean lower, p99 higher, so not accepted as it is** | `cost_table.mjs --only` for the three effects, two runs each, mean and peak |
| T1.6b Spread the one-bit pass over the sweep, measure again | Done (board): mean 1.5 to 2.8 points lower, p99 level with the switch off but for one LEAD run one 5-point step higher | p99 no higher than with the switch off, and the mean still 1 point lower |
| T1.7 Listening: single notes, bends, fast runs, chords | Done: the owner plays it and keeps it | The owner hears no difference, or prefers it |
| T1.8 Make it the default, or remove it | Done: **default on** | T1.3 to T1.7 closed |

If T1.6 pays, the tracker's two-core split is no longer needed and its code can go, which gives fast code memory back.

### T2. Mono Synth's sines and exponentials

FLUTE makes six sine or cosine calls and one `expf` for every sample, and the other voices make one or two such calls. `sinf`, `cosf` and `expf` run from flash.

| Task | Status | Done when |
|---|---|---|
| T2.1 One call for sine and cosine of the same angle; no vibrato sine while its depth is 0 | Done (host) | Bit-identical |
| T2.2 Vibrato and slow drift by a rotating phasor, corrected every 128 samples, behind `PX_MO_PHASOR` (default 1 since T2.5) | Done (host) | Pitch deviation from the old voice under 0.1 cent |
| T2.3 FLUTE's pitch scoop by a recurrence in place of `expf`, same switch | Done (host) | As T2.2 |
| T2.4 Cost on the BlackBox, all five voices, switch off and on | Done (board): FLUTE 5 points lower, the others unchanged | Two runs each |
| T2.5 Listening: FLUTE (the only voice it helps) | Done: poor tracking reported, then withdrawn as a possible mistake; **default on** | The owner hears no difference |

### T3. The octave bank's inner loop

POG OCTAVE HQ costs 39.5 % and POLY OCTAVE 37.0 %, the two dearest effects. The loop (`erb_l_b2_t`, `engine/px_erb_par.h`) spends its time moving values to and from the stack.

| Task | Status | Done when |
|---|---|---|
| T3.1 Take the refresh test out of the step loop | Done (host) | Bit-identical |
| T3.2 Keep a band's values side by side, so that one pointer reaches them all (replaces "sum in registers": the sums run across bands, so they must live in memory) | Done (host) | Bit-identical |
| T3.3 Read the compiled loop after each; count loads and stores | Done (host) | Fewer than before, or stop |
| T3.4 Cost on the BlackBox | Done (board): 3.2 and 3.6 points lower, **accepted** | Two runs each |

### T4. Bass Sim's peak

Bass Sim runs at a median of 35 % and a 99th percentile of 55 %. A periodic heavy block from the shifter's splice search (`td_corr`, `engine/wp10/px_tdshift.h`) is the likely cause.

| Task | Status | Done when |
|---|---|---|
| T4.1 Find which blocks are heavy, on the host, from the search's own work counters | Done (host): the splice search | The cause is shown |
| T4.2 Make a tap of the search cheaper (replaces "spread or thin the search", which would change the sound) | Done (host) | Bit-identical |
| T4.3 Peak on the BlackBox | Done (board): p99 50 to 45; the mean within the noise | p99 lower, mean no higher |

T4 stops at T4.1 if the fix needs a new search design.

### T5. The shared synth bank

Arcade, Ensemble, Choir and Hammond share one bank (`engine/px_banksyn.h`, 27 to 30 %). Apply what T3 teaches. No separate study.

| Task | Status | Done when |
|---|---|---|
| T5.1 Carry over T3's changes that paid | Done (board): bit-identical, but 0 to 0.8 points, **under the 1 point asked** | Bit-identical, 1 point on the pedal |

### T6. Close

| Task | Status | Done when |
|---|---|---|
| T6.1 Full tests, cost table measured again, results here and in [WORK-PACKAGES.md](../WORK-PACKAGES.md) | Done for the four effects that changed (FEEDBACK reads too unevenly) | `make test` passes |
| T6.2 Merge, version and release | Done: 0.19.15 (T1 to T3). T4 and T5 are not in it | The owner decides |

Order: T1, T2, T3, T4, T5, T6. The pedal steps T1.6, T2.4 and T3.4 can share one session.

## Results

### T1, host, 2026-12-28

**Screening.** 5,270 pitched windows from the five loops in `assets/loops` and `docs/nam_di.wav`, period search alone, one lag either side of each peak and the peak followed to its top: 99.54 % identical, 0.06 % a different note, 0.36 % missed, with 11.9 % of the products.

**The whole tracker**, sample by sample, against the full search (`tests/engine/mono_bits_test.c`, threshold −0.10):

| Recording | Same pitch | Lags computed, of 178 |
|---|---:|---:|
| arpeggio | 100 % | 30.8 |
| chug | 100 % | 34.0 |
| lead | 100 % | 27.3 |
| nam_di | 100 % | 20.0 |
| riff | 100 % | 34.3 |
| chords | 95.4 %, another 1.1 % within 1 % | 41.9 |

Chords have no single right pitch. The longest stretch that differs there is 141 ms.

**Threshold.** The first build used 0.10. The two-string test (72 pairs) showed that it dropped weak peaks. At −0.10 the count at 44.1 kHz is better than the full search's, for 6 to 10 more lags a sweep. Lower still brings nothing.

| `mono_overlap`, 72 pairs | Full search | 0.10 | −0.10 |
|---|---:|---:|---:|
| 44.1 kHz: missing at 60 ms | 11 | 12 | **10** |
| 44.1 kHz: wrong / survivors missed | 1 / 1 | 1 / 1 | 1 / 1 |
| 48 kHz: missing at 60 ms | 12 | 13 | 12 |
| 48 kHz: wrong / survivors missed | 2 / 1 | 2 / 2 | 2 / **2, limit is 1** |

`mono_test`, `mono_mute_test`, `sharm_test` and `feedback_test` pass with the switch on, in both `PX_RUNS` modes, at −0.10.

**Size on the pedal** (built at 0.10, not flashed): 448 B more fast code, 7,808 B left.

The saving on the pedal is under [Board](#board-blackbox-2026-12-28).

### T2, host, 2026-12-28

**T2.1** is bit-identical: `px_sincosf` (`firmware/px_math.c`) against `sinf` and `cosf` on 59.9 million angles, and all five voices against `8190a22`. It costs 48 B of fast code.

**T2.2 and T2.3**, against the exact sines, 20 s a voice:

| Voice | Largest pitch deviation, cent | Difference signal, dB below the voice |
|---|---:|---:|
| LEAD | 0.0001 | 88 |
| SQUARE | 0.0001 | 88 |
| PULSE | 0 | 105 |
| BASS (uses neither) | 0 | identical |
| FLUTE | 0.0003 | 77 |

The limit was 0.1 cent. The first form took the exact value at the start of each block. `mono_test` failed it, because the sound then depended on the block size. The present form counts its own 128 samples and passes. It costs 400 B more fast code (7,808 B free).

### T3, host, 2026-12-28

Bit-identical in every two-core split (`wp4_erb_test`) and to `8190a22`. The history held each kind of value in a table of its own, 2,448 B apart for one step. The loop spent its time rebuilding addresses. One step of the compiled loop, without the refresh:

| | Instructions | Loads and stores |
|---|---:|---:|
| POLY OCTAVE, before | 227 | 50 |
| POLY OCTAVE, now | 195 | 42 |
| POG OCTAVE HQ, before | 176 | 49 |
| POG OCTAVE HQ, now | 156 | 43 |

That is a static count of the loop, not a time. The first pass (`erb_l_b1`) is unchanged in substance. The change costs 8 B of fast code (8,200 B free with both switches off).

### Board, BlackBox, 2026-12-28

Two runs a build, the guitar loops playing in over USB. Cost is the mean load above idle, in points; p99 is the 99th percentile of the total block time in %, in steps of 5. The pedal had 0.19.13 before and after (its engine is 0.19.14's), measured both times.

| Effect | Before: cost, p99 | T2.1 and T3 | with `PX_MO_PHASOR` | with `PX_MO_BITS` |
|---|---|---|---|---|
| POLY OCTAVE | 37.3 / 37.5, 55 | **34.3 / 34.0, 50** | 34.2 / 34.3, 50 | 34.3 / 34.3, 50 |
| POG OCTAVE HQ | 40.0 / 39.8, 55 | **36.3 / 36.2, 55** | 36.3 / 36.3, 55 | 36.0 / 36.0, 55 |
| SMART HARMONY | 26.8 / 25.0, 55 | 27.8 / 25.7, 55 | 26.5 / 26.3, 55 | 24.3 / 23.7, **60** |
| FEEDBACK | 14.3 / 17.3, 40 | 16.7 / 17.7, 40 | 12.5 / 20.3, 40 to 45 | 15.2 / 16.8, **50** |
| MONO LEAD | 24.3 / 23.5, 45 | 24.7 / 23.3, 45 | 24.7 / 24.7, 45 | 21.7 / 20.8, **50 to 55** |
| MONO SQUARE | 25.2 / 25.0, 45 | 25.3 / 25.3, 45 to 50 | 23.7 / 24.8, 45 | 23.2 / 22.7, **55** |
| MONO PULSE | 24.3 / 26.2, 45 | 24.8 / 25.2, 50 | 25.5 / 25.8, 45 | 21.8 / 23.7, **55** |
| MONO BASS | 23.8 / 23.7, 45 | 24.0 / 24.0, 45 | 24.7 / 24.2, 45 | 21.2 / 21.8, **55** |
| MONO FLUTE | 31.5 / 31.5, 50 | 31.5 / 31.2, 50 to 55 | **25.8 / 27.2, 45 to 50** | 28.2 / 28.2, **60 to 65** |

- **T3 holds.** No other effect moved beyond the noise.
- **T2.1 saves nothing measurable.** It stays because `PX_MO_PHASOR` uses its function.
- **T1 raises the peak.** `mo_bits` scores all 178 lags in one go at the start of a sweep, in one audio block, and the trial runs on one core where the full search uses two. Spreading the scoring over the sweep (T1.6b, below) cured it.
- FEEDBACK's mean moves by several points between runs of the same build: this test cannot judge it.

### T1.6b, host, 2026-12-28

The scoring now runs lag by lag, two lags ahead of the correlation; the bit count is cheaper; and following a peak to its top happens as the lags are computed, not at the end of the sweep. The pitch track is **identical to the first build's**, sample by sample, on all six recordings, so the T1 results above still hold.

Estimated tracker work in a 64-sample block (hand-weighted instruction counts, not pedal time; the judge is left out):

| Recording | Mean, before / now | p90, before / now | p99, before / now | Largest, before / now |
|---|---|---|---|---|
| arpeggio | 11.2k / 10.5k | 27.9k / 14.6k | 33.8k / 19.1k | 49.3k / 36.8k |
| chords | 13.1k / 12.4k | 31.5k / 18.9k | 41.2k / 27.6k | 56.6k / 39.8k |
| chug | 11.7k / 10.9k | 28.6k / 17.5k | 36.1k / 24.6k | 49.3k / 36.8k |
| lead | 10.7k / 10.0k | 25.8k / 15.0k | 39.1k / 23.0k | 53.0k / 36.8k |
| nam_di | 9.4k / 8.6k | 23.3k / 13.9k | 33.0k / 22.5k | 49.3k / 43.7k |
| riff | 11.9k / 11.1k | 25.9k / 14.7k | 31.3k / 20.0k | 49.3k / 36.8k |

A pace limit on the chosen lags was tried and dropped: p99 hardly moved, and what was left over at the end of the sweep raised the largest block to 88k at worst.

**On the BlackBox**, two runs, cost and p99 as in the Board table:

| Effect | Switch off | First build | T1.6b |
|---|---|---|---|
| SMART HARMONY | 27.8 / 25.7, 55 | 24.3 / 23.7, 60 | **23.7 / 24.2, 50 to 55** |
| FEEDBACK | 16.7 / 17.7, 40 | 15.2 / 16.8, 50 | 15.2 / 17.8, 40 |
| MONO LEAD | 24.7 / 23.3, 45 | 21.7 / 20.8, 50 to 55 | **22.7 / 22.2, 45 to 50** |
| MONO SQUARE | 25.3 / 25.3, 45 to 50 | 23.2 / 22.7, 55 | **23.5 / 22.3, 45 to 50** |
| MONO PULSE | 24.8 / 25.2, 50 | 21.8 / 23.7, 55 | **22.8 / 22.8, 50** |
| MONO BASS | 24.0 / 24.0, 45 | 21.2 / 21.8, 55 | **21.2 / 21.2, 45** |
| MONO FLUTE | 31.5 / 31.2, 50 to 55 | 28.2 / 28.2, 60 to 65 | **29.0 / 29.5, 50 to 55** |

No shedding or bypass. The next step is listening (T1.7). The 48 kHz two-string case (T1.4) is unchanged. Fast code free with the switch on: 7,384 B (7,760 B with the first build).

### Everything together, BlackBox, 2026-12-28

The default build (T1, T2, T3), two runs, against the release. Cost, then p99:

| Effect | Release | Now | Saved, mean |
|---|---|---|---:|
| POLY OCTAVE | 37.3 / 37.5, 55 | 34.2 / 34.2, 50 | 3.2 |
| POG OCTAVE HQ | 40.0 / 39.8, 55 | 36.2 / 36.3, 55 | 3.7 |
| SMART HARMONY | 26.8 / 25.0, 55 | 23.2 / 22.7, 55 | 3.0 |
| MONO LEAD | 24.3 / 23.5, 45 | 22.0 / 21.7, 45 | 2.1 |
| MONO SQUARE | 25.2 / 25.0, 45 | 23.3 / 22.8, 45 | 2.1 |
| MONO PULSE | 24.3 / 26.2, 45 | 22.8 / 24.0, 45 to 50 | 1.9 |
| MONO BASS | 23.8 / 23.7, 45 | 21.7 / 22.3, 45 | 1.8 |
| MONO FLUTE | 31.5 / 31.5, 50 | 25.3 / 25.3, 50 | 6.2 |
| FEEDBACK | 14.3 / 17.3, 40 | 13.7 / 16.2, 40 to 45 | too noisy to judge |

No shedding or bypass. The engine's state grew by 324 B (`engine_bytes` in the two `pitch_qa` baselines); 6,992 B of fast code are free.

### T4 and T5, host, 2026-12-29

Both are bit-identical to 0.19.15 (`tests/equiv.sh`, 528 runs). The counts below are of the compiled loops, not times.

**T5, the synth bank.** The octaves' fault was not here: a band already kept its values close together. But one loop ran a band's filter and its harmonics together, more than the registers hold, and about 41 of its 150 to 180 instructions were moves to and from the stack. The band now runs in two passes: the filter leaves its two values in the band's own two rows, and the harmonics are written over them. The coefficients, the rows and the scratch memory are the same size or smaller.

| One step of a band, by the harmonics it needs | Before | Now (both passes) |
|---|---:|---:|
| 2 | 158 | 123 |
| 4 | 149 | 141 |
| 6 | 174 | 154 |
| 8 | 179 | 157 |

**T4, Bass Sim's peak.** The splice search is the cause. A block either runs none of it or a steady 5,600 or so taps (a tap: one multiply and add):

| Recording | Blocks with no search | Taps in a block, mean | p99 |
|---|---:|---:|---:|
| riff | 81 % | 682 | 5716 |
| nam_di | 82 % | 624 | 5756 |
| chords | 71 % | 1105 | 5772 |
| arpeggio | 70 % | 1189 | 5792 |
| chug | 65 % | 1408 | 5796 |
| lead | 84 % | 540 | 5704 |

The search stepped both its pointers by a variable stride after every tap. The strides are 2, 4 and 8, so each has its own loop now (`td_dot2`, `td_dot4`, `td_dot8` in `engine/wp10/px_tdshift.h`): 36 instructions for eight taps, 62 before. The search itself, its pace and what it picks are the same. PITCH SHIFT, WHAMMY and the other effects on this shifter use it too.

**On the BlackBox**, two runs a build, cost and p99 as in the Board table; "peak" is the highest block time seen in %:

| Effect | 0.19.15's engine: cost, p99, peak | T4 and T5 |
|---|---|---|
| BASS SIM | 16.5 / 15.8, 50, 51 | **15.0 / 14.3, 45, 44 to 45** |
| PITCH SHIFT | 22.3 / 18.0, 45, 42 | 18.0 / 18.5, **40, 37** |
| WHAMMY | 10.0 / 10.0, 25, 41 | 10.0 / 10.0, 30, 37 |
| HAMMOND | 30.7 / 30.5, 45, 44 | 29.8 / 29.8, 45, 44 |
| CHOIR | 28.3 / 28.3, 45, 42 | 27.8 / 27.8, 45, 41 |
| ENSEMBLE, STRINGS | 28.0 / 28.0, 45, 42 | 27.5 / 27.3, 45, 41 |
| ENSEMBLE, BRASS | 26.5 / 26.3, 45, 42 | 25.5 / 26.0, 40, 41 |
| ARCADE | 26.5 / 26.8, 45, 41 | 26.7 / 26.7, 45, 40 to 41 |
| POLY OCTAVE (code unchanged, a check on the noise) | 34.2 / 34.3, 50, 48 | 34.0 / 29.0, 45 to 50, 43 to 53 |

No shedding or bypass. PITCH SHIFT's mean and the last POLY OCTAVE run show that a single run can be 4 to 5 points out.

`docs/pxcost.js` has the ten types on this code measured again (`tools/cost_ranges.mjs --only`), averaged with the runs above. A third BASS SIM reading was 17.4, so its mean is no lower than the table's old 15.5: only its peak is a clear gain. The dearest settings read 0.4 to 7.6 points lower than the table, one reading each; the table keeps the older, higher ones, which are safe.

## Not pursued

| Idea | Reason |
|---|---|
| Antiderivative anti-aliasing instead of oversampling | Half a sample of delay and 2.4 dB lost at 10 kHz at 44.1 kHz |
| Fast approximate maths (Korg, Brickworks, DaisySP) | Less accurate, and nearly all calls run only when a setting changes |
| Cheaper interpolation in the modulation effects | They cost 2 to 5 % in all |
| Another band-limited step for the oscillators | The present one already works only round the step |
| Silence detection | Declined before: a guitar is never digitally silent |
| Reverb rewrite | The Room already stops when it is silent |
| Installable effects, or a framework as the base | About 8 KB of fast code memory, and no gain for firmware we control |

## Sources read

Checked out on 2026-12-28. Code taken from any of them needs its notice kept.

| Project | Commit | Licence | Use |
|---|---|---|---|
| [Cycfi Q](https://github.com/cycfi/q) | `b813c79` | MIT | T1, the idea only |
| [OWL DSP](https://github.com/RebelTechnology/owl-dsp) | `d958cee` | GPL-3.0 | T2.2, `QuadratureLFO.h` as reference |
| [Brickworks](https://github.com/Orastron/brickworks) | `f412e50` | GPL-3.0 | None |
| [logue SDK](https://github.com/korginc/logue-sdk) | `e78b16c` | BSD-3-Clause | None |
| [DaisySP](https://github.com/electro-smith/DaisySP) | `2c72eaf` | MIT | None |
| [FAUST libraries](https://github.com/grame-cncm/faustlibraries) | `d501ba4` | Per function | Reference |
| [ToneFX VFX SDK](https://github.com/ricardojlrufino/tonefx-vfx-effects-sdk) | `3d442de` | MIT | Possible export target, outside this sprint |

## Log

Newest first.

| Date | Task | Result |
|---|---|---|
| 2026-12-29 | T4, T5 | Bass Sim's splice search and the synth bank's loop, bit-identical. BlackBox: Bass Sim's p99 50 to 45, highest block 51 to 45, Pitch Shift's 42 to 37; the synths 0 to 0.8 points. Kept on a branch, not released |
| 2026-12-28 | T6 | Released as 0.19.15. Load table measured again for POLY OCTAVE, POG OCTAVE HQ, SMART HARMONY and MONO SYNTH; the random chains that held POG OCTAVE HQ or MONO SYNTH and did not shed read within 2 points of the estimate, but for one with FEEDBACK (20 under); none held the other two |
| 2026-12-28 | T1.8, T2.5 | Owner: keep both. `PX_MO_BITS` and `PX_MO_PHASOR` are on by default; 0 still builds the old paths and `run_tests.sh` tests them. Against `8190a22` only Mono Synth, and random chains through its code, differ in `equiv.sh`. The two together are measured (above). Follow-up: `px_engine_wp4_wants` still asks for the two-core arrangement for these three effects, which no longer use it |
| 2026-12-28 | T1.7, T2.5 | Owner, playing: the one-bit build tracks better than the `PX_MO_PHASOR` build, which did not track well. Not explained: on 26 host recordings (the owner's included) the `PX_MO_PHASOR` build's pitch and envelope are bit-identical to the normal build's, and one-bit differs in 0 to 3.4 % of them. Open: the voice played (FLUTE), or the two-core tracker on the pedal, which the one-bit build does not use. `PX_MO_PHASOR` stays off |
| 2026-12-28 | T1.6b | One-bit scoring spread over the sweep, on the host: same pitch track, p99 of the estimated work 32 to 44 % lower. Off is identical to `8190a22` (528 runs). On the BlackBox: mean 1.5 to 2.8 points lower, p99 back level (one LEAD run a step higher). Left on the pedal for T1.7 |
| 2026-12-28 | T1.6, T2.4, T3.4 | Measured on the BlackBox, then 0.19.13 put back. T3 accepted (3.2 and 3.6 points). `PX_MO_PHASOR` 5 points on FLUTE, waits for listening. `PX_MO_BITS` 2 to 3 points of mean but 5 to 10 more at p99: rework first |
| 2026-12-28 | T3.1 to T3.3 | A band's history side by side and the loop cut at the refreshes: 11 to 14 % fewer instructions a step, bit-identical. Not measured on the pedal |
| 2026-12-28 | T2.1 to T2.3 | One sine and cosine call (bit-identical, always on); stepped slow sines and scoop behind `PX_MO_PHASOR`, off by default. Not measured on the pedal, not listened to |
| 2026-12-28 | T1.5 | Both trials are built and tested by `run_tests.sh` |
| 2026-12-28 | T1.1 to T1.3 | Built behind `PX_MO_BITS`, off by default; off is identical to `8190a22` (528 runs). On: same pitch as the full search on five of six recordings. The 48 kHz two-string test fails by one case (T1.4). Not flashed, not measured on the pedal, not listened to |

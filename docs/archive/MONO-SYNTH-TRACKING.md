# Mono Synth tracking improvement plan

Proposed work · Baseline `fe936ec` · 21 December 2026

**First priority — keep the synth audible when the player catches a second string.** The reported failure is frequent silence. Its cause is still unconfirmed. Reproduce it before changing thresholds or replacing the tracker.

## What the player should hear

| Playing situation | Desired behaviour |
| --- | --- |
| A second string brushes a sustained note | Keep the established note sounding while it remains credible. Avoid a new attack, an octave beep or a sudden bass note. |
| Both strings start together | Sound one credible string promptly. Prefer a clearly dominant string. If equally strong, either real note is acceptable, with no switching back and forth. |
| A new note is played over a ringing string | Follow the deliberate new attack. Avoid holding the previous note indefinitely. |
| One string stops | Recover the surviving note without requiring another pick. |
| A hammer-on, tap or slide changes the pitch | Follow the change even when it misses the hard-pick threshold. |
| The player touches a harmonic node or damps the string | Let the voice die away naturally. Preserve the [overtone fix from ticket 40](RANKED-UPDATES.md#40--mono-synth-no-beep-when-a-string-is-touched-or-muted-during-a-note). |

Keep the effect monophonic. When neither string has credible pitch evidence, allow a short hold followed by a controlled release. Never sustain indefinitely on noise.

## 1. Reproduce and locate the silence

- [ ] Add a host regression test alongside [mono_test.c](../tests/engine/mono_test.c) and [mono_mute_test.c](../tests/engine/mono_mute_test.c). Start with A2 alone, brush D3, then leave A2 ringing. Repeat with both starting together and with only D3 surviving. Include a clean single-string control.
- [ ] Cover open E+A, G+B, thirds, fifths, octaves and adjacent fretted notes. Vary relative levels (0, −6, −12 and −20 dB), pick offsets (0, 10, 40 and 150 ms), overlap duration and which string stops first. Include short accidental brushes and long overlaps.
- [ ] Audition existing dry takes and tag reproducible failures by filename and timestamp. Where coverage is missing, record isolated strings and real overlaps, including muted attacks. Keep input gain fixed. Use the same dry input for every comparison. See [USB reamping](USB-AUDIO.md#reamp-mode-v110).
- [ ] Capture dry and wet audio plus a host-only trace at each tracker decision and gate transition. Log pick time, fast/slow/peak levels, gate state, rest count, attack pending, NSDF maximum, raw and corrected periods, candidate count, accepted pitch, harmonic mute, envelope and wet RMS.
- [ ] Compare the isolated synth with the full preset. Check input gate and routing if the isolated synth keeps playing. Save a failing case and a passing control before tuning.

### Distinguish the failure paths

| Trace in [px_mono.h](../engine/px_mono.h) | What to investigate |
| --- | --- |
| Gate open, lock retained, harmonic mute set, envelope falling | Did one ambiguous estimate trigger the 2×–5× overtone guard before the candidate was confirmed? Does the mute persist after the original pitch returns? |
| Gate open, no lock | Inspect rejected peaks in [px_period.h](../engine/px_period.h) and candidate resets. An invalid estimate alone does not clear an existing lock. |
| New pick, attack pending, envelope fading | Measure time to reacquire and whether repeated attacks restart the fade. |
| Gate closes despite a ringing string | Check beating, peak-relative gating and the rest timeout against the dry signal. |
| Lock and envelope healthy, output silent | Inspect voice state, downstream blocks and the preset signal path. |

## 2. Fix the demonstrated dropout first

Test one change at a time against the saved failure. Keep the current implementation as the A/B reference.

- [ ] **If harmonic mute is responsible**, separate rejection of an octave jump from silencing the voice. Reject the suspect jump immediately. Briefly retain a credible previous note while checking whether its fundamental persists. Release on confirmed damping. Allow recovery when the original note returns or a new string shows independent attack evidence. A clean, stable overtone alone must never reopen the voice.
- [ ] **If acquisition fails**, distinguish cold starts from overlaps with a valid lock. For cold starts, compare credible string candidates with the shared low period. For overlaps, test one missed sweep of candidate tolerance, requiring the next valid estimate to agree. Expire stale candidates on a new pick or rest.
- [ ] **If the envelope closes**, compare the existing envelope with one driven by the existing 55 Hz high-pass output. Check low strings, soft picks, beating and hum before changing the cutoff.
- [ ] Keep the first fix narrow. Run the full two-string matrix and listen to matched renders before combining changes.

## 3. Improve articulation and pitch selection

- [ ] Add unpicked 110 → 220 Hz and 110 → 165 Hz controls, then real hammer-ons, pull-offs, taps, bends and slides. Compare against touched-node decays at the same pitches. Test separate evidence for rising partials and continuous pitch movement.
- [ ] Trial interpolation of the second peak with the existing 22-sample guard. Evaluate a lower guard separately on bright high notes and bends.
- [ ] Test extending major-third correction to lag 180 and evaluate fifths separately. At 44.1 kHz the G3+B3 common period is about 225 decimated samples, outside the 184-lag search. Include this case even if the extension passes. Check weak-fundamental bass notes for false corrections.
- [ ] Check [Smart Harmony](../engine/px_sharm.h) after every shared tracker change. Keep synth-specific envelope and mute policy separate from shared pitch selection.

## 4. Optimise only after the musical tests pass

- [ ] Compare a wider window during stable low notes with the current attack window. Measure low E, drop D, rapid changes and recovery after a brush.
- [ ] Benchmark stride-two scanning separately. Supply valid neighbours for every peak and refinement lookup. Measure worst audio-block time, sweep rate, CPU and RAM. A fixed 460-product budget can spend saved work on more frequent sweeps.
- [ ] Check 44.1 and 48 kHz separately. Scale timing, envelope coefficients and confirmation durations where needed. Document the low-frequency limit at each rate.
- [ ] Refresh the standalone header after accepting engine changes. Compare identical inputs and controls against the engine at unity trim.

## Acceptance and evidence

The following are proposed targets. Establish baseline measurements first and report exceptions per clip.

- [ ] On labelled sustained-note brushes, no new wet dropout lasting 20 ms or longer. Flag consecutive 10 ms RMS windows more than 30 dB below the matched single-note control while that control remains audible. Review flagged audio by ear.
- [ ] On simultaneous clean two-note starts, produce a stable audible note from either string within 60 ms. After one string stops, settle on the survivor within 60 ms without a fresh pick. Score pitch and wet level separately, accounting for Bass's intentional octave shift. Use zero glide for timing.
- [ ] Preserve the existing single-note test limits, picked octave transitions, overlapping-string protections, silence rejection and touched-string release in all five voices. Verify both engine paths with `make test` and report unrelated failures separately.
- [ ] Compare baseline and candidate dry/wet renders, worst and median acquisition time, longest dropout, wrong-octave events, false retriggers and recovery time. Include the worst clips, not just averages.
- [ ] Verify hardware timing and listen on the pedal before calling the change ready for release. Host results alone cannot establish pedal performance.

## Previous experiments to retain as controls

At `fe936ec`, isolated host trials with `PX_RUNS=1` found a worst single-note acquisition of 41 ms and maximum error of 6.3 cents. Resetting the sweep at sample 440 raised worst acquisition to 44 ms. The nearby octave override failed the 297 Hz overlap test. The 0.55 × peak harmonic guard restored an unpicked synthetic octave but brought back the touched-string beep. Keep both failure cases in the suite.

High-pass envelope detection, second-peak interpolation and widening the major-third range each passed the existing mono tests in isolation. Their benefit on real two-string dropouts remains unproven.

## First overlap baseline — aa50dbd

Run the commands at the top of [mono_overlap.c](../tests/engine/mono_overlap.c). The experiment calls the isolated Lead voice at 44.1 kHz, zero glide, with one continuing synthetic string and one that fades out. Eight ordered pairs × four levels × four delays × two durations give 256 cases. Only complete 10 ms windows **after** the brush ends are scored. Column 6 is the longest consecutive dropout. Columns 7 and 8 count total flagged time with harmonic mute or missing lock, sampled at window ends.

- 34 cases had at least 20 ms below −30 dB relative to the matched control. The longest was 610 ms within the 800 ms render.
- 24 showed harmonic mute during dropout (20 with 220 Hz surviving a 110 Hz brush, four with 110 Hz surviving 116.54 Hz). The other ten showed missing lock. Inspect acquisition timing separately from latched mute.
- First reproducible case to trace: 220 Hz with 110 Hz at −12 dB, simultaneous start, 80 ms brush. Compare with the touched-node test before changing harmonic protection.

These are observations from synthetic stimuli, not estimates of how often guitarists will hear silence. This probe does not score pitch accuracy, silence during overlap or full-preset behaviour.

## Experiment 1 — recover after a transient harmonic

The 220 Hz survivor with a −12 dB 110 Hz brush entered the harmonic guard after the lower string faded. The tracker still had a lock, but the voice closed. Compare the newest and oldest 160 samples of the existing filtered snapshot. Trial a 75% energy threshold for allowing a confirmed octave change. Preserve the veto when energy falls sharply. Clear the synth mute when the original pitch returns. Smart Harmony stays on the previous policy.

| Isolated Lead, 44.1 kHz | Baseline | Candidate |
| --- | ---: | ---: |
| Post-brush gaps ≥20 ms | 34 | 20 |
| With harmonic mute | 24 | 10 |
| With missing lock | 10 | 10 |
| Worst gap | 610 ms | 590 ms |

The overlap probe now fails on regressions for weak lower octaves and the semitone pair. Ten longer failures remain with a 220 Hz survivor and a stronger lower string. The other ten are 20 ms acquisition gaps. Next compare equal-level octave blends against touched nodes at different pluck positions. Energy alone can be ambiguous. Check real DI and hardware before promotion.

## Experiment 2 — bounded fallback and filtered energy

Research candidate. Keep the single tracker and its existing pitch confirmation. After about 25 ms without lock at 44.1 kHz, check at most two weaker correlation peaks for energy at the fundamental and second harmonic. Require three agreeing fallback estimates. Also check a suspected low common period for a missing fundamental before accepting a bass note under a pair of strings. Smart Harmony keeps the previous policy.

For octave changes compare the most recent 160 filtered samples with a decaying peak of the same energy, updated once per sweep. This catches slow damping that the adjacent-window comparison missed. Clear the mute on a confirmed note. No user setting or second tracker is needed.

| Synthetic Lead tests | Original 44.1 kHz | Candidate 44.1 kHz | Original 48 kHz | Candidate 48 kHz |
| --- | ---: | ---: | ---: | ---: |
| Gaps ≥20 ms after a brush, out of 256 | 34 | 2 | 27 | 3 |
| No lock at 60 ms, out of 72 pairs | 48 | 11 | 50 | 12 |
| Locked to neither note at 60 ms | 12 | 1 | 10 | 2 |
| Missed the surviving note at 500 ms | 24 | 1 | 22 | 1 |

The original reference is aa50dbd. A pitch within 4% of either string counts as a match for this coarse test. Use the separate single-note tuning checks for intonation. The pair test reads tracker state, while the brush test measures wet audio against the same note played alone. Both rates and both engine paths run in the host suite. The ceilings record known failures and should fall as tracking improves.

The worst remaining gap is 590 ms. An equal-level 110 Hz string arriving 10 ms after 220 Hz is hard to distinguish from damping a single string at its octave node. Keep this failure visible. More permissive octave rules risk reviving the overtone beep. A separate sweep over 12 notes and six pluck positions showed no octave jumps at 4 or 10 ms damping constants. The regular mute test now includes a 16 ms slow touch in every voice.

Host measurements on this Mac showed 4 extra bytes per tracker (8 per engine including Smart Harmony). Median processing time on two dry takes stayed near 45 and 39 ns/sample. A stress mix of short passages from both recordings rose from 47.2 to 48.2 ns/sample. These are host averages, not pedal deadlines. The fallback can add up to four full-window Goertzel evaluations plus a fundamental check on a suspect low note.

**Stopping point.** Keep the bounded search. A third peak gave no improvement in the comparison, a shorter window increased wrong notes, and two confirmations instead of three increased false starts in a trial with a shorter wait. Before changing the guard again, capture paired real examples of octave brushes and touched nodes, then measure worst-block time on hardware. The local dry takes alone did not reproduce a sustained dropout during loud input.

The committed simulator engine was rebuilt from this candidate. The editor cost stamp is intentionally unchanged. Its validation check remains open until pedal measurements confirm or replace the cost estimates. No hardware or preset store was changed.

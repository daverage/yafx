# FEEDBACK effect review (0.19.x, unreleased)

Status: review of the Pitch FEEDBACK type as the working tree had it on 2026-12-22 (`engine/px_feedback.h`, 45 lines, with its hooks in `px_dsp.c`, `ui.h`, `px_audio.h`). Not released: the published 0.19.0 does not contain it. The owner's verdict: not good, belongs under SFX not PITCH, uses too much DSP.

## What it does

`feedback_run` runs Smart Harmony's pick detector and mono tracker (`sh_track`, `px_mono`) on every sample. While the tracker holds a lock it latches a register (the 3rd harmonic below 180 Hz, else the 2nd; or a fixed 2nd to 4th), then adds a **free-running sine** at that harmonic of the tracked fundamental. The sine's gain follows the string's peak, a bloom (the ONSET time, squared) and a release. Nothing is fed back: the input is not filtered, delayed or resonated, so the added tone is not made of the string's own energy.

## Measurements (host, synthetic plucked strings from `tests/engine/mono_overlap.c`'s model; 44.1 kHz)

| Case | ns per sample |
|---|---|
| all blocks off | 5.7 |
| FEEDBACK, LEVEL 0 (producing nothing) | 24.7 |
| FEEDBACK, LEVEL 70 | 28.8 |
| SMART HARMONY | 35.1 |
| BASS SIM | 21.9 |

- About 85 % of its cost is the tracker, which runs whether or not the effect is audible. LEVEL 0 costs nearly as much as LEVEL 70. On the BlackBox the other session measured 23.3 at the defaults (21.2 to 24.0 over the settings tested), the same order as Bass Sim and Mono Synth for an effect that adds one sine.
- The oscillator itself is cheap but not free: `sinf` per sample from the engine's libm, which has no hardware support on the chip.
- Tracking is accurate on clean notes: the added sine stays within 0.4 to 1.3 cents of the string's own partial (0.14 to 0.23 Hz) on the six open-string-range notes tested. Frequency is not the problem.

## Why it does not sound like feedback (from the code; I cannot listen)

1. **It is a synthesiser on top of the guitar, not a resonance of it.** The sine has no phase relation to the string. Where it meets the string's own partial it beats (0.2 Hz at the figures above, more on a worn tracker), and its timbre is a pure tone with a mild waveshape (`x*(1.2 - 0.2 x^2)`), where amp feedback is a distorted, string-flavoured sustained partial. A sine at the 2nd or 3rd harmonic reads as a whistle or a theremin.
2. **No dependence on the guitar's sound or the gain stage.** Real feedback grows from the loop gain at a frequency (J. O. Smith, PASP: "if the loop gain ... is greater than 1 at any frequency", the howl appears; the model is the distorted amp with its output coupled back to the strings at some gain and delay). This effect's level does not care whether the signal before it is clean or distorted.
3. **Level follows only the peak envelope** (capped at 0.2), so it neither blooms from the string's decay nor ducks when the string is damped except through the fixed release.
4. **Mono tracker limits carry over**: chords and two-string overlaps drop the lock (Smart Harmony's own limit), and the effect then stops, rather than sustaining one partial of the chord.

## Placement and data issues found

- It sits in the **PITCH** block as type 15 (`PX_PIT_FEEDBACK`), and shares action 13 (Whammy's momentary stomp). The owner wants it under **SFX**. Because 0.19.0 is published without it, no stored preset in the field has the type: it can be moved without a conversion. The pedal used for development holds only test presets with it.
- `tools/levels/level_trim.py` fails the host test run: **PIT_DB has 15 entries, the engine has 16 types in block PIT**. That is what makes `tests/run_tests.sh` exit 1 on this tree (every other step passes). A new type needs a loudness-trim entry; if it moves to SFX, an entry in the SFX table instead.
- The tracker is reset and set up in three places in `px_dsp.c` (set, preset change, run); with `LEVEL = 0` it still runs. Any redesign should skip the tracker when the effect is off or at zero.

## Research: what is known, and what I could not read

Read:
- J. O. Smith, *Physical Audio Signal Processing*, "Amplifier Feedback" (https://ccrma.stanford.edu/~jos/pasp05/Amplifier_Feedback.html): the amp output couples back to the strings with some gain and delay; the delay is set by hand to emphasise partials; a soft clipper models the distortion; sustained howl needs loop gain above 1; pre- and post-distortion filters are a few-band EQ.
- Das and Rau, "No Pain, No Sustain" (CCRMA Music 220C, https://ccrma.stanford.edu/~orchi/220C/index.html): a *looper* sustain pedal: onset detection, AMDF pitch with parabolic interpolation, phase-aligned loop until the next onset; weak on the low E with a 1024-sample buffer. Cheap and string-timbred, but it is a freeze, not feedback.
- MusicRadar, "How to simulate screaming guitar amp feedback" (2018): physics only; a plugin (Softube Acoustic Feedback) with Feedback, Tolerance and Dry/Wet controls "can even account for changes and bends in the note". Internals not given.

Could not read (HTTP 403, 410 or unreadable PDF): the US patent 10,056,061 "Guitar feedback emulation" and 7,572,972 "System and method for simulation of acoustic feedback"; the AES 2014 paper on an adaptive digital oscillator for feedback emulation (Gabrielli et al., AES e-library 17213); the CCRMA AES 143 "infinite sustain" PDF; the Sound On Sound Boss FB-2 review. Search-result summaries mention these but I have not verified their content, so nothing here relies on them. The EBow principle (pickup coil, amplifier, driver coil on one string) and Berdahl's actively controlled guitar work (DSP senses string motion, drives an actuator) came from search snippets only.

## Options

A. **Keep the sine, make it cheap and honest.** Skip the tracker when off; replace `sinf` with the engine's `sin_hq`; run the tracker decimated. Saves most of the cost. Does not fix the sound.
B. **A real feedback loop (recommended to prototype).** One fractional delay line of one period over the harmonic number (T/h) from a cheap pitch estimate, fed from the guitar plus its own soft-clipped, low-passed output, with loop gain rising from below 1 to just over 1 during the bloom. The sustained partial is then the string's own, with phase, timbre and drive, and bends follow because the delay moves with the tracker. A damper (one-pole low-pass in the loop) sets the character; a soft clipper holds stability. Cost: one delay read with interpolation, a one-pole filter, a clipper, per sample, plus a pitch estimate that need not be sample-rate. Needs a stability proof (loop gain bound with the clipper) and a test against the existing tracker on bends.
C. **Resonator bank**: one high-Q band-pass at the harmonic, same idea without the delay line; weaker timbre.
D. **A looper-style sustain** (as the CCRMA project): a different effect.

## Plan if the owner agrees

1. Move the type to SFX, with the SFX action for the momentary stomp (not Whammy's), the loudness-trim entry, editor help and about text, and the cost table, as one change, bit-identical for everything else (`equiv.sh`, protected golden).
2. Prototype B on the host first (`tests/engine/feedback_test.c` gains: stability under every LEVEL/ONSET/HARMONIC, bloom time, bend tracking, release, no output when the string is silent, and a ns/sample budget, for example under 12 ns/sample at LEVEL 70, against 28.8 today).
3. Render loops for the owner's ears (`make render`) with A (the current sine) beside B; flash B only if it passes the host tests and the owner prefers it; measure on the pedal with `cost_table --only`.
4. Only then add it to the effects pages and the controls guide.

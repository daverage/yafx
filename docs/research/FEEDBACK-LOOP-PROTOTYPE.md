# FEEDBACK as a real loop: host prototype (2026-12-22)

Status: research prototype, not in the engine or firmware. Code: `tools/research/feedback/fb_proto.c` (standalone; `cc -O2 fb_proto.c -lm`; usage in its header). Follows option B of [FEEDBACK-EFFECT-REVIEW.md](FEEDBACK-EFFECT-REVIEW.md).

## The model

One recirculating loop, as in J. O. Smith's amplifier-feedback model, tuned to the note being held:

```
in --(x0.5)--> (+) --> soft clipper --> delay of one period of h f0 --> damper (2 one-poles) --> HP --> loop gain G --> back to (+)
                                  |
                                  +--> wet tap (x LEVEL)
```

- **The loop is a comb on the string's own partials.** Below gain 1 it only emphasises them; as G climbs past 1 over BLOOM it starts to sustain, and the clipper holds the level. The sustained partial is therefore built from the string's energy, with its phase and a clipped, string-flavoured timbre (the earlier sine had neither).
- **Tuning is exact because the filters' phase is part of the delay.** The delay is `fs/(h f0)` minus the loop filters' own phase lag (computed from the exact discrete one-pole responses). First attempts without this sat 50 to 250 cents off, or at the wrong mode (the comb resonates at every multiple; the low-pass in the loop, placed at 1.3 to 2 times the harmonic, picks the chosen one). With it, the sustained note on a synthetic plucked string is within +-0.3 cents of the chosen harmonic for h = 1, 2 and 3.
- **G is the net gain at the harmonic**: the damper's loss is made up, so BLOOM ends at G 1.06 whatever the TONE.
- A new note (fast envelope over slow) drops G to 0.55 and re-tunes the delay once the new pitch has been read; the old loop content dies in a few cycles.

## Results (synthetic string, 110 Hz held 3 s, then 164.8 Hz)

Added loop signal after the string has gone (rms 0.003 in the dry signal): 0.04 to 0.06 for as long as the loop is held, within about 0.5 s of the onset at BLOOM 0.3 s; the peak of the output stays below 0.5. On the five-loop `lead` it blooms on held notes and is cut short by fast notes (as it should: BLOOM must be shorter than the note).

## Not done

- Pitch is a quick decimated autocorrelation, with octave errors on decays. The engine port uses `px_mono` / Smart Harmony's tracker, only while the effect is on.
- Per-sample `expf`/`atan2` (damper coefficients, phase compensation) belong at control rate (once per 64 samples; the pitch moves slowly).
- No release control yet (HOLD runs 6 s after the string stops; real feedback stops when the string is damped); chords hold the previous lock.
- Cost not measured on the pedal; the loop itself is one interpolated delay read, three one-poles and a clipper per sample.
- Placement under SFX, the loudness trim entry and all the pedal-side work in the review's plan, step 1.

# How other feedbackers work (review, 2026-12-22)

Why: the 0.19.3 test build's FEEDBACK (a delay loop tuned to a harmonic of the tracked note, see [FEEDBACK-LOOP-PROTOTYPE.md](FEEDBACK-LOOP-PROTOTYPE.md)) was judged "an artificial note": it does not behave as real feedback does.

## Sources read

- J. O. Smith, *PASP*, Amplifier Feedback: https://ccrma.stanford.edu/~jos/pasp/Amplifier_Feedback.html. The amp output couples back to the strings with some gain and delay; the delay emphasises certain partials; loop gain over 1 at any frequency gives the howl; the pre- and post-distortion gains are frequency dependent (about three EQ bands in commercial devices).
- US 7572972 (Softube, "Simulation of acoustic feedback"), https://patents.google.com/patent/US7572972, read verbatim by a helper.
- Sound On Sound: Boss FB-2 (Nov 2012), DigiTech FreqOut (Nov 2017); Boss's FB-2 product page; an alt.guitar thread (2012).
- Not readable (HTTP 403): US 10056061 "Guitar feedback emulation" (Justia) and the AES 2014 paper "Adaptive Digital Oscillator for Virtual Acoustic Feedback" (Gabrielli et al.). The search summaries describe them (peak detector picking the feedback frequency; an equaliser-based synthesiser that boosts the existing content, against a tone-based one; a tuned nonlinear oscillator), but I have not read them, so nothing below rests on them.

## What the real ones do

**The loop contains the amplifier.** In Softube's patent the signal flow is: guitar input, summed with the feedback, then the *non-linear amp model* (arctan in one embodiment; "must be non-linear to get self-oscillations"), then the room (a delay and an attenuation, the attenuation is the "distance" control), then the *string model* (a band-pass that keeps one or a subset of harmonics of the fundamental), back to the sum. The output of the loop is what you hear. The patent's device sits between the guitar and the real amp.

**The partial is chosen by the loop, not by a ratio.** "It is more or less unpredictable which harmonic will survive": the patent keeps a database of which harmonics pass the band-pass for each fundamental. FreqOut: seven types (sub-octave, 1st, 2nd, 3rd, 5th harmonic, Natural Low, Natural High); the Natural types "may well produce different feedback harmonics every time you play the same note", and the result depends on pickup and tone control settings. The Boss FB-2 (a reviewer's inference, Boss gives no circuit) is a tracking band-pass frozen on the last note while the gain fades up; Boss: "not an artificial, oscillator-driven sound".

**Pitch tracking is two-stage.** A rough estimate for the note, and a finer, faster estimate that follows vibrato and small changes (the patent).

**Behaviour you can hear**
- Starts only when the string is loud ("initiated only if the signal energy is large").
- Fades in over about one to two seconds (FB-2); FreqOut's ONSET sets the rate. The held feedback keeps working through vibrato; sliding to another note moves out of the filter and the feedback is reduced or lost (FB-2).
- With a low level at the amp it can die away, leaving boosted hum and noise (FB-2).
- On release the transition back is smooth (FB-2).
- Best first in the chain (FreqOut); chords are unpredictable; with the dry killed it behaves like an EBow (FreqOut).
- The distortion is the amp's: Softube's manual says the result "depends greatly on your guitar, preamp, volume, and the note", and its TOLERANCE control (moderate / normal / rampant) sets how forgiving it is of unstable notes, bends and noise.

## Why mine sounded artificial

1. **Its own clipper, its own level.** The loop makes the same clipped, steady level whatever the guitar does; real feedback is the *guitar's own signal amplified by the amp*, so it carries the string's timbre, dynamics and the preset's drive. Mine sat in the SFX block as an added tone with a fixed amplitude.
2. **One fixed partial, never moving.** Real feedback picks the partial with the most loop gain and hops between partials (the fundamental, then the octave, then the 12th) as the coupling changes; it also wanders in level and a little in pitch. Mine locked to f0 x h, exactly, forever.
3. **The dry string and the feedback do not cross over.** In real feedback the natural decay of the pick is taken over by the feedback, by the same partial of the same string. Mine added a new tone on top of a decaying note.
4. **No amp in the loop.** The loop gain, and so the build-up, did not depend on the drive or the volume, and the loop stood on its own instead of feeding the downstream drive.

## Design for v2 (proposed)

- **Boost the string's own partial (the FB-2 / Softube string model), do not generate one.** A narrow band-pass on the tracked partial inside the loop, fed from the guitar, with a regenerative gain; the output is the guitar plus the band-passed, boosted partial. When the string is gone, the loop's own memory carries it.
- **Several candidate partials compete.** The 1st to 4th harmonics (and the 5th, 2nd-octave, sub) each get a coupling gain that drifts slowly (a random walk, "the sweet spot") and a level-dependent bias; the winner builds first and can hop to another over seconds. A NATURAL mode uses that; the fixed modes (ROOT, 2ND, 3RD) pin it. TOLERANCE sets how much the loop forgives bends and unstable notes.
- **The nonlinearity before the downstream drive.** Put FEEDBACK ahead of DRIVE in the default order, and let the drive distort it as an amp does; add a GAIN that sets how fast the loop builds (like standing nearer the amp), and a distance-like attenuation.
- **Crossover from the dry note.** The loop's gain starts at the string's own decay rate, so the dry string and the feedback join, the pick is untouched, and the level follows how hard it was played at first.
- **Two-stage pitch** (rough note, fine tracking for bends and vibrato) from the existing tracker; keep the loop's phase compensation, which gave cent-level tuning.
- Keep the momentary stomp (off and idle until held) and the cost target (the tracker was 85 % of the load; a slower, cheaper tracker for the loop).

## Open questions

- Does the owner want NATURAL (unpredictable, hopping) as the default, or a stable mode first?
- Should the loop stay a stand-alone block, or sit inside the DRIVE block's gain stage so the amp is truly in the loop (more authentic, more work, and it ties the effect to one drive type)?

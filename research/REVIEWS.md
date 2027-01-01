# YAFX strategic and technical review

**My conclusion is that YAFX is approaching the point where improving how the existing effects work together will deliver more value than adding another batch of effects.**

The biggest opportunities are parallel processing, live performance controls, intelligent DSP management, improved pitch processing and some significant editor improvements.

There are also two preset-handling problems I would fix before the next feature release.

## 1. What I reviewed

I cross-referenced the available conversation history with the current GitHub repositories, including their development history, research findings, engineering backlog, firmware, DSP engine, editor and published website branch.

| Source | Reviewed |
|---|---|
| [DaveRage/YAFX](https://github.com/daverage/yafx) | Current firmware and former OpenPocket fork |
| [YAFX Research](https://github.com/daverage/yafx-research) | UltraRig investigation and hardware research |
| [UltraRig master register](https://github.com/daverage/yafx-research/blob/ur-research/docs/research/ultrarig/MASTER-REGISTER.md) | Findings, experiments and outstanding research |
| [UltraRig feature comparison](https://github.com/daverage/yafx-research/blob/ur-research/docs/research/ULTRARIG-FEATURE-NOTES.md) | Alpha 14.1 functionality |
| [Engineering backlog](https://github.com/daverage/yafx/blob/main/docs/RANKED-UPDATES.md) | Tickets 1–41 and experimental results |
| [Release history](https://github.com/daverage/yafx/blob/main/docs/CHANGELOG.md) | Evolution from OpenPocket |
| [Published website](https://daverage.github.io/yafx/) | Installer, editor and release consistency |

The current release is **0.18.1**, commit `0b481b0`. The GitHub build passed, and the published firmware manifest matches that release.

I could retrieve relevant historical conversations, although I cannot guarantee every individual message was returned. This is a source and research review, supplemented by targeted executable tests. I haven't physically tested the pedal or independently repeated the hardware benchmarks.

---

# 2. Where YAFX is now

Quite a few things we previously discussed have already been implemented.

| Capability | Current position |
|---|---|
| Polyphonic octave | Implemented |
| POG-inspired octave including +2 | Implemented |
| Lowest-note octave | Implemented with revised WP9 layout |
| Polyphonic pitch shifting | WP10 implemented |
| Whammy | Implemented |
| Intelligent harmony | Implemented |
| Dual-voice detune | Implemented with dual-core optimisation |
| Bass simulation | Implemented |
| Guitar synthesis | Multiple polyphonic and monophonic voices |
| Valve emulation | Implemented |
| Sixpence | Implemented as BMBoost |
| Signature morphing amplifier | Implemented as Continuum |
| Acoustic simulation | Implemented |
| Hardware FFT acceleration | Implemented for cabinet convolution |
| Dual-core DSP | Implemented for selected workloads |
| Bluetooth MIDI | Alpha |
| Scenes | Up to three |
| MIDI learn | Browser-based |
| DSP cost prediction | Implemented |
| Automatic loudness matching | Implemented |
| Editor undo and redo | Implemented |
| Scene difference indicators | Implemented |
| Live gate meter | Implemented |
| USB reamping | Implemented |
| Stage view | Implemented |

This changes the strategic question considerably.

YAFX already has the foundations of a specialist pitch, synthesis and performance processor.

I would lean further into that identity.

---

# 3. The biggest missing features

These are my priorities, ranked by their potential benefit to YAFX specifically.

| Rank | Feature | User benefit | Engineering effort | Additional DSP |
|---:|---|---|---|---|
| 1 | Parallel signal paths | Very high | High | Low routing overhead |
| 2 | Assignable performance controls | Very high | Medium | Negligible |
| 3 | Intelligent DSP protection | Very high | Medium | Negligible |
| 4 | Scene morphing | Very high | Medium | Low |
| 5 | Freeze and sustain | Very high | High | Medium to high |
| 6 | Reusable effect presets | High | Low | None |
| 7 | Setlists and performance mode | High | Low–medium | None |
| 8 | Dedicated clean tracking input | High | Medium | Low |
| 9 | Improved pitch quality modes | High | High | Variable |
| 10 | MIDI clock and tempo sync | High | Medium | Low |
| 11 | Input calibration | High | Low–medium | Low |
| 12 | Complete backup and restore | High | Medium | None |
| 13 | Feedback and infinite sustain simulation | High | High | Medium |
| 14 | Short creative delay | Medium–high | Medium | Low CPU, significant RAM |
| 15 | Offline browser editor and simulator | Medium–high | Medium | None on pedal |

## 4. Parallel processing

**This is the single biggest architectural improvement I would make.**

UltraRig supports parallel routing, branch levels, crossover and different joining behaviours. YAFX currently has a reorderable serial chain.

Parallel routing would unlock a huge number of sounds using effects you have already spent months developing.

### Example 1. Guitar and bass simultaneously

```mermaid
flowchart TD
    A[Guitar] --> B[Gate and compression]
    B --> C[Lowest Octave HQ]
    B --> D[Continuum]
    C --> E[Bass EQ]
    D --> F[Chorus]
    E --> G[Mix]
    F --> G
    G --> H[Output]
```

The bassist simulation could remain clean while the guitar goes through distortion.

### Example 2. Synth under guitar

```mermaid
flowchart TD
    A[Guitar] --> B[Clean input]
    B --> C[Choir or Ensemble]
    B --> D[BMBoost]
    C --> E[Slow Swell]
    D --> F[Continuum]
    E --> G[Blend]
    F --> G
    G --> H[Output]
```

This would create a pad underneath the guitar without sending the entire synth through the guitar's drive.

### Example 3. Parallel distortion

- Clean guitar retains the attack.
- A second path provides saturated fuzz.
- A blend control determines the balance.

This is particularly useful for bass, octave fuzz and aggressive guitar sounds.

### How I would implement it

Start with a deliberately restricted architecture.

- One split point.
- One merge point.
- Each existing block can be assigned to A or B.
- Independent branch levels.
- Serial processing before and after the split.
- Scene-specific blend settings.
- Optional latency compensation.

Avoid duplicating blocks initially.

This keeps the existing effect catalogue and reduces the additional memory requirements. Running both branches still costs the combined DSP of their effects.

The important engineering challenge is phase alignment. Mixing a pitch-shifted signal with a substantially earlier dry signal can create timing and tonal problems.

**Parallel routing should be the flagship feature of a major YAFX release.**

---

# 5. Assignable performance controls and macros

This is something you also wanted from the NUX Amp Academy Stomp.

YAFX is in a better position to implement it because you control the firmware.

I would introduce a **Perform mode**.

Each preset could expose four virtual performance controls, selectable using the existing hardware controls and accessible through MIDI.

| Control | Example assignment |
|---|---|
| Macro 1 | Continuum gain |
| Macro 2 | Octave blend |
| Macro 3 | Modulation depth |
| Macro 4 | Overall patch volume |

The interesting part comes when a macro controls several parameters simultaneously.

### Example macro called BIGGER

| Parameter | Minimum | Maximum |
|---|---:|---:|
| Continuum gain | 35 | 75 |
| Bass | 45 | 55 |
| Mid | 60 | 48 |
| Chorus depth | 0 | 35 |
| Room | 10 | 30 |
| Patch volume | 50 | 47 |

One movement could transform a rhythm sound into a significantly larger lead sound while compensating for the increase in volume.

I would support:

- Minimum and maximum values.
- Inverted ranges.
- Linear and curved responses.
- Multiple destinations.
- MIDI CC assignment.
- Soft takeover.
- Preset-specific mappings.
- Operation without a connected browser.

The current MIDI learn implementation stores learned controls in the browser. Native mappings would substantially improve standalone operation.

**This is one of the highest-value features available for relatively little DSP cost.**

---

# 6. Scene morphing

You already have much of the underlying structure required.

Scenes share effect models and routing, with individual parameter values, effect states and patch volume.

That makes them good candidates for interpolation.

| Setting | Scene A | Scene B |
|---|---:|---:|
| Gain | 20 | 80 |
| Bass | 50 | 65 |
| Chorus depth | 5 | 40 |
| Octave up | 0 | 45 |
| Room | 10 | 35 |

Introduce a transition time between scenes.

- Instant
- 100 ms
- 250 ms
- 500 ms
- 1 second
- 2 seconds
- 5 seconds
- MIDI controlled

This would allow sounds to evolve while playing.

A held footswitch could gradually introduce a synth, increase distortion and open a filter. Releasing it could return to the original sound.

Continuous parameters should glide, with discrete controls switching at defined points. Effects entering and leaving the chain need controlled fades and DSP budgeting.

I would prioritise this above adding a fourth scene.

---

# 7. Freeze, sound hold and sustain

I think this is the most obvious missing creative effect.

It fits directly with YAFX's synthesis, octave and experimental processing.

I would investigate three different implementations.

| Mode | Behaviour | Complexity |
|---|---|---|
| HOLD | Sustain the current synth or organ sound | Low–medium |
| FREEZE | Capture and sustain a chord or note | High |
| FEEDBACK | Gradually introduce a sustained harmonic | Medium–high |

### HOLD

Start here.

Investigate holding the existing synth's internal voice, envelope and frequency state while continuing to accept dry guitar.

Some waveform-following voices may require additional resynthesis because they depend on continuous input.

### FREEZE

Capture the harmonic content of a chord and resynthesise it indefinitely.

The existing hardware FFT work makes this worth investigating, although performing cabinet convolution and spectral freezing simultaneously would need resource testing.

Suggested controls:

- Attack
- Decay
- Tone
- Blend
- Mode

### FEEDBACK

A controllable feedback simulator inspired by the behaviour of a guitar interacting with a loud amplifier.

Options could include:

- Fundamental
- Octave
- Fifth
- Second octave
- Natural harmonic selection

Your existing pitch detection and synthesis research could provide much of the foundation.

This would be a genuinely distinctive addition to the pedal.

---

# 8. Intelligent DSP management

This area still needs engineering attention.

Your current DSP architecture has improved enormously since the early OpenPocket builds.

The latest measured costs are interesting.

| Effect | Approximate additional DSP |
|---|---:|
| Lowest Octave HQ | 29% |
| Poly Octave | 37.3% |
| POG Octave HQ | 40.2% |
| Smart Harmony | 31.3% |
| Mono Synth | 28.3% |
| Hammond | 30.8% |
| Ensemble | 28.2% |
| Poly Oct Fuzz | 24% |
| Pitch Shift | 20.2% |
| Bass Sim | 14.5% |
| Fuzz Face | 14.2% |
| Continuum | 13% |
| Detune | 11% |
| Harmonizer | 11% |
| Phase 90 | 4% |

These are measured BlackBox estimates with guitar input, generally at default settings. The baseline processing cost is approximately 14%.

Source: [Current DSP cost table](https://github.com/daverage/yafx/blob/main/docs/pxcost.js).

## The current problem

The firmware can switch off the most expensive effect when overloaded.

That is a reasonable emergency protection mechanism, but musically it can produce the worst possible outcome.

Imagine a preset built around Lowest Octave HQ where adding modulation causes the octave to disappear.

### I would introduce three improvements

#### A. Effect priority

Allow each block to have a priority.

| Priority | Behaviour |
|---|---|
| Essential | Preserve wherever possible |
| Normal | Standard behaviour |
| Optional | First candidate for removal |
| Adaptive | Reduce processing quality where supported |

The emergency bypass must remain available regardless of priority.

#### B. Quality settings

Where there is a measurable benefit, support selectable quality.

- Eco
- Normal
- High

Potential candidates include oversampled drives, filter banks, synthesis voices and pitch processing.

I would initially make these explicit preset settings. Automatic quality changes during a performance could produce audible changes.

#### C. Better prediction

The engineering backlog reports that 14 of 130 random chains caused load shedding. Some were estimated below the editor's 85% warning threshold.

The notes also contain a contradictory claim that the warning misses none of these cases.

The validation script records the basic summed cost, while the editor uses a different `costFit` calculation. The current evidence therefore doesn't establish how accurately the actual editor warning predicts shedding.

I would test the real editor calculation against every measured chain and report:

- Correct warnings.
- Unnecessary warnings.
- Missed overloads.
- Worst-case settings.
- Scene transitions.
- One-core fallback behaviour.

The editor should then offer practical recommendations, for example:

> This combination may overload the pedal. Switching POG Octave HQ to Poly Octave would save approximately 3% DSP.

Sources: [Cost validation](https://github.com/daverage/yafx/blob/main/tools/cost_validate.mjs), [Editor prediction](https://github.com/daverage/yafx/blob/main/docs/edcost.js), [Firmware protection](https://github.com/daverage/yafx/blob/main/firmware/px_audio.h).

---

# 9. What remains from the UltraRig research?

A lot of the original findings have now been acted upon.

The December research register is valuable historical evidence, but parts of it have been superseded by subsequent YAFX development.

| UltraRig research area | Current YAFX position | Recommendation |
|---|---|---|
| Hardware FFT | Used for cabinet processing | Retain and investigate spectral effects |
| Dual-core processing | Selected workloads distributed | Expand selectively |
| DSP arithmetic | Several optimisations completed | Profile remaining expensive functions |
| Higher clock speeds | Previous stability problems | Deprioritise |
| CPU scheduling | Improved, still measurable opportunities | Complete timing analysis |
| Pitch shifting | WP10 implemented | Investigate optional high-quality mode |
| Parallel routing | Missing | High priority |
| Oversampling selection | Fixed per effect | Investigate |
| DSP availability indicators | Partially implemented | Improve |
| Gate level display | Implemented | Complete |
| Typed parameter values | Implemented | Complete |
| Undo and redo | Implemented | Complete |
| Scene differences | Implemented | Complete |
| Reusable block settings | No general user library identified | Add |
| Hardware-free demo | Local simulator exists | Make browser accessible |

## Stop pursuing clock speed for now

The earlier research established that:

- 372 MHz was the reliable working baseline.
- 384 MHz demonstrated some successful testing.
- 396 MHz still failed after approximately 513 seconds under one raised-supply configuration.
- DSP optimisation had already recovered performance comparable to a meaningful clock increase.

The dual-core Detune results are a stronger argument for continued architectural optimisation.

| Test | Serial | Dual-core |
|---|---:|---:|
| Detune median DSP time | 40% | 30% |
| Detune and Ensemble median | 70% | 55% |
| Detune and Ensemble peak | 79% | 65% |
| Detune, Ensemble and Acoustic Sim | Effect shed | All effects running |

These are recorded development-build measurements. Final listening acceptance is still outstanding in the engineering notes.

Also, one recent development build had only **496 bytes remaining in its dedicated RAM-code region**. That is a specific executable memory region, separate from overall available RAM.

I would make memory utilisation and timing budgets part of every feature decision.

## Complete the timing investigation

Ticket 26 remains particularly important.

Current measurements cover DSP processing, but the complete audio deadline also includes interrupt handling, input capture, inter-core communication, output preparation and competing work.

The nominal 64-frame processing interval at 44.1 kHz is approximately 1.45 ms.

Measure the entire path under:

- Maximum DSP load.
- USB audio.
- Bluetooth MIDI.
- Rapid preset changes.
- Editor activity.
- Screen redraws.
- Simultaneous combinations.
- CPU1 fallback.

I would complete this before attempting major additional scheduling changes.

---

# 10. Pitch processing improvements

Pitch remains one of YAFX's strongest differentiators.

I would protect the existing musical behaviour of Poly Octave, POG Octave HQ and Poly Oct Fuzz while investigating improvements independently.

## A. Dedicated clean tracking input

The tracker should have access to an appropriately conditioned guitar signal independently of the audible effect order.

This would allow configurations such as:

- Fuzz before a monophonic synth.
- Distortion before Smart Harmony.
- Compression before a pitch effect.
- Modulation before a tracking-dependent effect.

The clean signal supplies the pitch information while the audible path supplies the desired tone where the algorithm allows it.

I would establish this as an explicit engine capability and audit which existing effects already obtain suitable independent input.

## B. Optional high-quality pitch shifting

Our UltraRig research identified two broad approaches.

| Mode | Technology | Advantage |
|---|---|---|
| Live | Time-domain pitch shifting | Lower latency |
| High quality | Spectral processing | Potentially cleaner sustained chords and larger shifts |

The UltraRig investigation found a 1024-point FFT operating at 24 kHz in its high-quality approach, giving an analysis window of approximately 42.7 ms.

That window length is not automatically its end-to-end latency, but it illustrates the trade-off.

YAFX now has the hardware FFT experience to investigate an independent spectral design.

I would benchmark:

- Full chords.
- Open strings.
- Distorted guitar.
- Semitone detuning.
- Octave shifts.
- Transients.
- Vibrato.
- Sustained notes.

Keep the current low-latency engine as the default unless the alternative demonstrably improves both the musical result and the relevant performance requirements.

## C. Lowest-note tracking

The WP9 work has already addressed some of the earlier concerns about frequency resolution.

The next step should be a proper musical benchmark.

| Test | What to measure |
|---|---|
| Open E major | Unwanted upper-note octave leakage |
| Walking bass under chords | Note handover |
| Power chords | Fundamental stability |
| Fingerstyle | Independent string attacks |
| Palm muting | False triggering |
| Dropped tunings | Low-frequency reliability |
| Moving chord inversions | Correct lowest-note selection |
| Bass guitar | Extended low-frequency response |

Reuse the earlier GuitarSet work alongside recordings from your own guitars.

I would publish a repeatable benchmark with separate measurements for leakage, wanted-note loss, latency and false triggering.

That would also help establish where YAFX genuinely competes with dedicated commercial octave pedals.

---

# 11. Continuum and analogue modelling

There is an interesting difference between the signature amp we originally discussed and what is currently implemented.

| Gain position | Original intention | Current Continuum |
|---|---|---|
| Low | Vox AC30 | Vox AC15 Top Boost |
| Middle | Marshall JCM800 | Marshall JCM900 |
| High | Mesa Dual Rectifier | Peavey 5150 |

The current Continuum uses a single changing preamp architecture with interpolated stage characteristics, tone shaping and power-stage behaviour. This is broadly the approach we originally wanted.

[Continuum implementation](https://github.com/daverage/yafx/blob/main/engine/px_continuum.h)

I would keep the existing sound and develop a separate **Continuum Signature** variant using your original three reference amplifiers.

Suggested objectives:

- AC30-style clean and edge-of-breakup response.
- JCM800-style midrange and guitar-volume cleanup.
- Rectifier-style high-gain saturation.
- Consistent perceived loudness throughout.
- No NAM dependency.
- Five existing controls.

### Sixpence / BMBoost

Our previous measurements showed excellent compression and frequency-response matching, although the harmonic distortion remained further from the physical pedal.

| Measurement | Updated model | Physical pedal |
|---|---:|---:|
| 440 Hz compression | 5.53 dB | 5.33 dB |
| 220 Hz THD | 1.30% | 0.48% |

I would revisit the remaining discrepancy using harmonic-by-harmonic comparisons and dynamic guitar input.

The next improvement should focus on how the pedal responds to playing dynamics and guitar volume, since the static frequency response is already close.

---

# 12. Editor improvements

Several of these could be introduced without firmware changes.

## A. An effect preset library

Save individual effects independently of complete patches.

For example:

- My Sixpence setting
- Warm Valve
- POG Organ
- Subtle doubling
- Hammond lead
- Telecaster acoustic
- Thick rhythm fuzz

Allow users to:

- Save a block.
- Recall it in another patch.
- Copy and paste between patches.
- Export individual effects.
- Share settings.
- Favourite models.

This would make experimenting considerably easier.

## B. Setlists

Stage view currently provides access to the active preset, effects, footswitches, tuner and adjacent presets.

I would add a separate setlist layer.

| Song | Preset | Scene |
|---|---|---|
| Song 1 | 08 | A |
| Song 2 | 21 | B |
| Song 3 | 08 | C |
| Song 4 | 16 | A |

This would allow the same preset to appear repeatedly without copying it or overwriting slots.

Further additions could include song notes, upcoming sounds and performance lock.

## C. Direct MIDI scene selection

I couldn't identify documented direct scene selection in the current musical MIDI implementation.

Add explicit controls for:

- Scene A, B and C.
- Next and previous scene.
- Macro values.
- Scene morph position.
- Freeze.
- Tap tempo.

These should work from supported external controllers without requiring the editor to be open.

## D. Browser-based demonstration

You already have a local simulator.

I would make a hosted version accessible through a **Try YAFX** button.

Let people:

- Explore the editor.
- Play the factory presets.
- Change effects.
- Upload a dry guitar recording.
- Compare sounds.
- Build presets before purchasing or installing the firmware.

This could become one of your strongest adoption tools, particularly alongside Yet Another Guitar Channel.

---

# 13. Problems I found that should be fixed

## High priority 1. Incompatible presets can produce unpredictable sounds

Despite the clear warning that original OpenPocket presets are incompatible, the editor still exports the generic `openpocket-presets` format.

The importer accepts this format and attempts to interpret the contents.

I tested the actual preset conversion functions with an unknown drive type.

The result was:

| Existing drive | Imported drive | Result |
|---|---|---|
| Fuzz Face | Unknown drive | Fuzz Face with imported parameters |
| Continuum | Unknown drive | Continuum with imported parameters |

The same file produced different sounds depending on the existing preset.

The importer generates a warning, but the parameters have already been applied to an unrelated effect.

I confirmed that the published GitHub Pages branch contains the same code.

**Recommendation**

- Introduce a YAFX-specific preset format.
- Include firmware version and effect catalogue information.
- Validate the entire file before applying anything.
- Explicitly recognise supported historical YAFX layouts.
- Reject incompatible models or offer a controlled conversion.
- Never apply unknown effect parameters to an unrelated existing model.

Keep compatibility with existing valid YAFX backups.

[Preset parser and exporter](https://github.com/daverage/yafx/blob/main/docs/pxedit.js)

## High priority 2. Bank imports can understate what will be overwritten

I also reproduced an issue using the editor's actual bank import function with a mocked pedal state.

A backup containing factory slots can reset a currently customised slot without identifying that customised slot in the replacement count.

In my test, the confirmation was generated with:

- Zero explicitly listed user replacements.
- The destructive warning flag disabled.
- A planned reset of a customised slot to factory.

The dialogue does mention factory restoration generally and provides an undo mechanism, but it should explicitly account for every existing user preset affected.

[Bank import implementation](https://github.com/daverage/yafx/blob/main/docs/edpresets.js)

## High priority 3. Presets can change meaning across firmware versions

Version 0.18.1 introduces two important examples.

- Fuzz Face PICKUP becomes TONE.
- Hammond PERC becomes RELEASE.

Existing numerical values are reused for controls with different musical meanings.

This preserves the data while changing the sound.

I would introduce explicit parameter migration rules, sensible defaults for replacement controls and a list of affected presets after updating.

## Medium priority 4. Complete backups

The current preset export is useful, but a complete backup should also cover supported:

- Global settings.
- MIDI mappings.
- Output configuration.
- USB configuration.
- Cabinet settings and associated user data.
- Setlists.
- Future macros.

Version the backup independently from the firmware.

## Medium priority 5. Research and documentation consistency

There are still several inconsistencies:

- Current user guides retain OpenPocket headings.
- The README says there are no amp blocks, although Continuum is effectively an amp implemented inside DRIVE.
- Historical documentation contains references to retired functionality.
- The engineering backlog has outdated implementation-status statements alongside newer completed measurements.
- Detune has development-board measurements, while final-release hardware validation remains unclear.

I would separate historical research, current behaviour, experimental features and release-qualified results.

Preserve the original OpenPocket attribution and technical identifiers where compatibility requires them.

---

# 14. Effects I think are genuinely missing

If we concentrate purely on new sounds, this would be my shortlist.

| Effect | Priority | Reason |
|---|---|---|
| Freeze | Very high | Natural extension of synthesis |
| Feedback simulator | Very high | Distinctive performance effect |
| Synth hold | Very high | Enables layered playing |
| Short slapback delay | High | Complements existing drives and modulation |
| Auto double tracker | High | More natural doubling than static detune |
| Micro pitch with variable delay | High | Wider, thicker guitar sounds |
| Envelope-controlled pitch | High | Creative pitch modulation |
| Pattern sequencer | High | Extends synthesis and filters |
| Tremolo picking / rhythmic gate | Medium–high | Tempo-based creative processing |
| Shimmer | Medium | Pitch and ambience combination |
| Resonator | Medium | Metallic and physical-model-inspired tones |
| Tape degradation | Medium | Extends existing lo-fi processing |
| Dedicated bass preamp | Medium | Complements Bass Sim and Lowest Octave |
| Reverse swell | Medium | Ambient performance possibilities |

### The delay question

I know delay was deliberately removed from the project's current positioning.

I would reconsider a restricted short delay.

At 44.1 kHz mono, the approximate raw buffer requirements are:

| Maximum delay | 16-bit | 32-bit float |
|---|---:|---:|
| 30 ms | 2.6 KB | 5.3 KB |
| 100 ms | 8.8 KB | 17.6 KB |
| 200 ms | 17.6 KB | 35.3 KB |
| 500 ms | 44.1 KB | 88.2 KB |

A 30–200 ms delay could enable:

- Slapback.
- Double tracking.
- Haas-style widening where stereo routing permits.
- Short tape echo.
- Modulated doubling.
- More convincing early reflections.

I would check the available data-memory regions and buffer-sharing opportunities before committing to it.

---

# 15. What I would deliberately avoid

| Feature | Reason |
|---|---|
| NAM capture support | Moves YAFX back towards the original OpenPocket proposition and consumes valuable resources |
| Large amp catalogue | Continuum is a more interesting differentiator |
| Full cabinet library | Existing output processing covers the core requirement |
| Long stereo delays | Memory pressure |
| Large conventional reverb engine | Limited differentiation against existing processors |
| Looper | Significant memory and interface demands |
| Unrestricted duplicated effects | Complicates DSP budgeting and preset storage |
| Permanent 396 MHz operation | Previous stability evidence |
| Full polyphonic MIDI guitar conversion | Large research commitment with uncertain musical benefit |
| Wholesale RTOS rewrite | Significant regression risk without a demonstrated requirement |

I would also avoid automatically copying every feature that appears in UltraRig. Its resource allocation and product objectives differ from YAFX's.

---

# 16. My recommended development roadmap

## 0.18.2 — Reliability

- Fix incompatible preset handling.
- Fix factory-slot replacement warnings.
- Introduce parameter migration rules.
- Verify DSP prediction against actual overloads.
- Complete release-specific hardware testing.
- Clean up documentation and engineering status.
- Complete outstanding Detune listening tests.

## 0.19 — Performance and editing

- Individual effect presets.
- Copy and paste effect settings.
- Direct MIDI scene selection.
- Setlists.
- Improved DSP recommendations.
- Complete backup and restore.
- Input calibration.

## 0.20 — Performance controls

- Assignable macros.
- Native MIDI mappings.
- Scene morphing.
- Momentary parameter changes.
- Tap tempo and MIDI clock.
- Performance screen.

## 0.21 — Parallel processing

- Single split and merge.
- A/B routing.
- Branch level controls.
- Independent tracking input.
- Phase and latency management.
- Scene-specific blend.
- Dedicated parallel factory presets.

## 0.22 — Creative synthesis

- Synth hold.
- Freeze.
- Feedback simulator.
- Envelope-controlled pitch.
- Pattern modulation.
- Short delay feasibility and implementation.

## 0.23 — Audio quality

- Continuum Signature.
- Improved BMBoost harmonic matching.
- Optional spectral pitch shifting.
- Improved lowest-note evaluation.
- Configurable processing quality.
- Additional profiling and optimisation.

## 1.0 — Production release

- BlackBox and Pocket X hardware qualification.
- Long-duration stability testing.
- Demonstrated recovery procedures.
- Versioned preset compatibility.
- Hosted interactive simulator.
- Complete user documentation.
- Curated factory sounds.
- Published audio and latency measurements.

---

# 17. What I think YAFX should become

I would position the project around five pillars.

| Pillar | Purpose |
|---|---|
| **Pitch** | Octaves, harmony, pitch shifting and bass generation |
| **Synthesis** | Transform the guitar into other instruments |
| **Tone** | Analogue-inspired circuits, valve behaviour and Continuum |
| **Layering** | Parallel signal paths, blending and sustain |
| **Performance** | Scenes, macros, morphing and MIDI |

The first three are already established. The final two represent the biggest opportunity.

My strongest recommendation is to prioritise **parallel routing, macros and scene morphing** after resolving the reliability issues.

Those three features would multiply the usefulness of almost every effect you have already developed, without requiring you to build dozens of new algorithms.

They would also give YAFX a much clearer identity as a creative guitar instrument in its own right.

**Yes, the hardware FFT is being used effectively, but only for a relatively small part of what YAFX does.** There are other opportunities worth investigating, particularly with the hardware vector accelerator that accompanies it.

I've checked the actual 0.18.1 implementation against our previous UltraRig research.

The important distinction is that we have two potential acceleration mechanisms available.

- **Hardware FFT** for frequency-domain transformations and convolution.
- **Hardware vector processing** for batches of mathematical operations, including multiply-accumulate operations.

I suspect the second offers more potential for improving our existing effects.

# 1. What are we currently using?

| Processing | Current implementation | Hardware accelerated? |
|---|---|---|
| Cabinet forward FFT | 128-point real FFT | ✅ |
| Cabinet convolution | Integer complex multiply-accumulate | ✅ |
| Cabinet inverse FFT | 128-point inverse FFT | ✅ |
| Cabinet IR initialisation | Software FFT | ❌ |
| Poly Octave | ERB filter bank | ❌ |
| POG Octave HQ | ERB filter bank | ❌ |
| Lowest Octave HQ | ERB filter bank | ❌ |
| Poly Oct Fuzz | ERB filter bank | ❌ |
| Polyphonic synthesis | Filter banks and resynthesis | ❌ |
| Mono Synth detection | Normalised autocorrelation | ❌ |
| Smart Harmony detection | Normalised autocorrelation | ❌ |
| Tuner | Normalised autocorrelation | ❌ |
| Pitch Shift | Time-domain correlation and interpolation | ❌ |
| Whammy | Time-domain correlation and interpolation | ❌ |
| Detune | Dual-core time-domain processing | ❌ |
| Acoustic Sim | Filters and delay network | ❌ |
| Room reverb | Feedback delay network | ❌ |
| Oversampling | CPU half-band filters | ❌ |

Here, hardware acceleration specifically means the FFT/vector unit. Several of these already benefit from dual-core execution and processor-specific optimisations.

When the cabinet is disabled, I found no other production audio effect using the FFT/vector unit.

# 2. How good is the existing implementation?

Actually, very good.

The cabinet processing is considerably more advanced than simply replacing a software FFT with a hardware FFT.

```mermaid
flowchart TD
    A[Audio samples] --> B[CPU float to integer]
    B --> C[Hardware FFT]
    C --> D[Spectrum history]
    D --> E[Hardware vector convolution]
    E --> F[Hardware inverse FFT]
    F --> G[CPU integer to float]
    G --> H[Audio output]
    style C fill:#16794c,color:#fff
    style E fill:#16794c,color:#fff
    style F fill:#16794c,color:#fff
```

The measurements from 19 December show the following.

| Operation | Time | Audio block budget |
|---|---:|---:|
| Float to integer | 8.6 µs | 0.59% |
| Hardware forward FFT | 3.7 µs | 0.25% |
| Ring copy and clear | 7.6 µs | 0.52% |
| Hardware vector convolution | 18.7 µs | 1.29% |
| Hardware inverse FFT | 3.7 µs | 0.25% |
| Integer to float | 3.0 µs | 0.21% |
| **Total** | **45.3 µs** | **3.12%** |

The audio block budget is approximately 1,451 µs.

The original software cabinet processing consumed around 14% DSP. The accelerated implementation has brought that down to approximately 3–4%.

That is a substantial improvement.

The implementation also has startup validation, bounded waits and software fallback.

I would retain all of that.

Sources: [Hardware FFT implementation](https://github.com/daverage/yafx/blob/main/firmware/px_hwfft.h) · [Cabinet engine](https://github.com/daverage/yafx/blob/main/engine/px_pa_run.h) · [Benchmark ticket 29](https://github.com/daverage/yafx/blob/main/docs/RANKED-UPDATES.md)

# 3. Are we doing anything in software that could simply be moved?

## Yes, one immediately identifiable example

### Cabinet IR initialisation

In `pa_ir_init()` we still perform software FFTs to prepare the cabinet impulse response.

The cabinet is a fixed 512-sample impulse response divided into eight partitions.

Each partition is transformed in software when the cabinet is initialised.

**I would remove that runtime work entirely.**

Because the impulse response is fixed, we could calculate its frequency-domain representation during the firmware build.

Store the resulting coefficients directly in the firmware.

Potential benefits:

- No runtime FFT calculations for preparing the fixed IR.
- Faster cabinet activation.
- Reduced risk of processing spikes when enabling the cabinet.
- Potentially less runtime coefficient preparation.

The trade-off is additional firmware storage, depending on which representations we retain.

This would improve initialisation rather than continuous DSP consumption. We should measure the activation spike before deciding whether the change is worthwhile.

The software FFT fallback should remain available.

[Current implementation](https://github.com/daverage/yafx/blob/main/engine/px_pa_run.h)

# 4. Where I think the real opportunities are

I've ranked these by where I would invest investigation time.

| Candidate | Current DSP cost | Potential approach | Priority |
|---|---:|---|---|
| ERB octave banks | 29–40% | Vector acceleration | Very high |
| Polyphonic synth banks | 27–31% | Vector acceleration | Very high |
| Mono pitch detection | Part of 28–31% | FFT autocorrelation or vector operations | High |
| Smart Harmony | 31% | Shared accelerated detection | High |
| Pitch Shift | 20% | Vector correlation or spectral alternative | Medium–high |
| Oversampling | Distributed | Vector FIR processing | Medium |
| Tuner | Main-loop processing | FFT autocorrelation | Medium |
| Cabinet initialisation | Occasional | Precalculation | Medium |
| Acoustic Sim | 15% | Alternative convolution architecture | Medium |
| Room reverb | Variable | Alternative convolution architecture | Low |

These are investigation candidates. The total effect costs are measured figures, not estimates of what acceleration would save.

## 5. ERB filter banks — the biggest potential opportunity

This is where I would start.

Our octave effects use banks of filters to divide the guitar signal into frequency regions.

The POG implementation uses a particularly fine 46-band bank.

Conceptually, we repeatedly perform similar operations across numerous independent frequency bands.

```mermaid
flowchart TD
    A[Guitar samples] --> B[Filter bank]
    B --> C[Low bands]
    B --> D[Middle bands]
    B --> E[High bands]
    C --> F[Phase processing]
    D --> F
    E --> F
    F --> G[Voice reconstruction]
    G --> H[Output]
```

The expensive operations potentially include:

- Filter coefficient multiplication.
- Complex arithmetic.
- Phase calculations.
- Amplitude estimation.
- Envelope smoothing.
- Harmonic generation.
- Summing multiple frequency bands.

Many of these are repeated across bands.

### Could we move this directly to the hardware FFT?

No straightforward equivalent exists.

The ERB bank has frequency-dependent bandwidths and particular phase and transient characteristics. A conventional FFT has uniformly spaced frequency bins.

Replacing one with the other would change the algorithm and potentially the sound, tracking and latency.

### Could we use the vector accelerator?

Potentially.

The independent bands provide an opportunity to process multiple values together.

I would investigate restructuring selected operations so the hardware vector unit can process batches of bands.

| Current approach | Experimental approach |
|---|---|
| Process individual band states | Process groups of independent band states |
| Repeated scalar multiplication | Batched vector multiplication |
| Scalar accumulation | Vector multiply-accumulate |
| Interleaved state structures | Contiguous arrays suitable for vector operations |

The main obstacle is that recursive filters depend on previous samples. We can parallelise across independent bands more readily than across consecutive samples.

The hardware's integer arithmetic, submission overhead, memory layout and conversion costs could also eliminate the benefit.

**I would benchmark this before changing any of the existing algorithms.**

Even a 20% relative improvement in POG Octave HQ would recover approximately eight percentage points of total DSP.

That is enough to make a meaningful difference to available effect combinations.

[ERB implementation](https://github.com/daverage/yafx/blob/main/engine/px_erb.h) · [Synth banks](https://github.com/daverage/yafx/blob/main/engine/px_banksyn.h)

# 6. Mono Synth, Smart Harmony and tuner

This is probably the most interesting application of the FFT itself.

All three use variations of McLeod-style pitch detection.

A significant part of this involves comparing a signal against delayed versions of itself to find repeating patterns.

The current implementation performs time-domain correlation.

There is an established mathematical alternative using FFT-based autocorrelation.

```mermaid
flowchart TD
    A[Input window] --> B[Hardware FFT]
    B --> C[Magnitude squared]
    C --> D[Hardware inverse FFT]
    D --> E[Autocorrelation]
    E --> F[Normalisation]
    F --> G[Pitch selection]
```

The resulting correlation values can then feed the existing pitch selection logic, provided the windowing, lag range and normalisation are reproduced correctly.

### Why this is worth investigating

Our previous hardware measurements recorded approximately:

| Transform | Hardware execution |
|---|---:|
| 128-point forward FFT | 3.7 µs |
| 128-point inverse FFT | 3.7 µs |
| 1024-point forward FFT | 39 µs |
| 1024-point inverse FFT | 39 µs |

A 1024-point forward and inverse pair therefore takes approximately 78 µs before preparation, multiplication, normalisation and other overheads.

If performed once every 5 ms, those two transforms alone represent approximately 1.56% of elapsed processing time.

However, our existing tracker is already quite clever.

It:

- Downsamples the input.
- Uses relatively short analysis windows.
- Spreads correlation calculations across samples.
- Avoids some unnecessary searches.
- Uses additional harmonic checks.

For short windows, direct correlation may still beat FFT-based correlation.

I would compare three implementations.

| Implementation | Objective |
|---|---|
| Current McLeod | Reference |
| Vector-accelerated McLeod | Preserve existing tracking behaviour |
| FFT-accelerated McLeod | Reduce correlation workload |

The tuner is a particularly sensible first experiment because it uses a longer analysis window and operates outside the main audio processing path.

Once validated, we could investigate Mono Synth and Smart Harmony.

[Mono tracker](https://github.com/daverage/yafx/blob/main/engine/px_mono.h) · [Tuner](https://github.com/daverage/yafx/blob/main/firmware/px_tuner.h)

# 7. Pitch Shift and Whammy

We have already investigated part of this.

The earlier UltraRig research demonstrated that the vector accelerator could perform batches of correlation calculations substantially faster under certain conditions.

| Previous experiment | Result |
|---|---|
| Hardware dot-product correctness | 4,064 exact outputs |
| 64 rows of 16 terms | 3.4× faster with prepacked integers |
| Unexpected timing spike | Approximately 100 µs |
| Fixed-point conversion | Changed 49 of 512 guitar alignment decisions |

The previous conclusion was to defer integration.

I agree with that decision given the evidence at the time.

However, the production pitch engine has since changed. WP10 distributes its alignment search more evenly, and the architecture now supports more pitch effects.

I would revisit the measurements against the current implementation because the benefits could potentially apply to:

- Pitch Shift
- Whammy
- Detune
- Harmonizer
- Bass Sim

The first experiment should retain the current floating-point implementation as the reference, including its final alignment decisions.

The hardware could potentially identify promising alignment candidates while the CPU performs the final accurate comparison.

The complete cost of data preparation and submission must be included.

[Previous accelerator research](https://github.com/daverage/yafx-research/blob/ur-research/docs/research/ultrarig/evidence/dsp-accelerator-372.md) · [Current pitch engine](https://github.com/daverage/yafx/blob/main/engine/wp10/px_tdshift.h)

# 8. Could we implement UltraRig-style high-quality pitch shifting?

**Yes. This is probably the most interesting new capability the hardware FFT could enable.**

Our previous investigation identified UltraRig's high-quality processing as using:

- 1024-point hardware FFT.
- 24 kHz internal sample rate.
- 512-sample hop.
- Spectral peak processing.
- Fractional frequency reconstruction.

We now have practical experience using the same hardware transform unit in production.

That removes a significant technical unknown.

I would investigate an independently designed spectral pitch engine with several configurations.

| FFT size | Sample rate | Analysis window |
|---:|---:|---:|
| 256 | 22.05 kHz | 11.6 ms |
| 512 | 22.05 kHz | 23.2 ms |
| 1024 | 22.05 kHz | 46.4 ms |
| 512 | 44.1 kHz | 11.6 ms |
| 1024 | 44.1 kHz | 23.2 ms |

These are analysis-window durations, not measured end-to-end latency.

The advantage of 22.05 kHz is straightforward half-rate processing from YAFX's existing 44.1 kHz engine.

I'd be particularly interested in comparing a 512-point half-rate implementation against WP10 for:

- Drop tuning.
- Full chords.
- Sustained notes.
- Twelve-string simulation.
- Polyphonic harmonisation.
- Pitch shifting beyond one octave.

This would be an optional quality mode until proven superior.

# 9. Something else we should investigate — sharing the analysis

We currently have multiple effects that require knowledge of the frequency content of the guitar.

A common spectral analysis service could potentially provide information to several effects.

```mermaid
flowchart TD
    A[Clean guitar input] --> B[Shared hardware FFT]
    B --> C[Frequency and energy data]
    C --> D[Pitch detection]
    C --> E[Lowest-note analysis]
    C --> F[Feedback detection]
    C --> G[Adaptive filtering]
    C --> H[Spectral freeze]
```

Possible applications include:

- Improved lowest-note candidate detection.
- Harmonic feedback simulation.
- Adaptive noise suppression.
- Automatic EQ.
- Input calibration.
- Freeze.
- Spectral visualisation.

This would only make sense where the effects require compatible analysis windows, input sources and update rates.

I wouldn't force the current ERB octave processing onto this architecture.

# 10. One architectural limitation we need to address

The current hardware implementation is specifically designed around cabinet processing.

It has dedicated buffers, descriptors, scaling and 128-point transform configurations.

Before introducing another consumer, I would create a small shared accelerator interface supporting:

- Multiple validated FFT sizes.
- Forward and inverse transforms.
- Vector operations.
- Explicit ownership.
- Bounded execution.
- Contention detection.
- Cabinet priority.
- Safe software fallback.
- Timing counters.
- Shared scratch memory where lifetimes permit.

The FFT and vector operations use shared hardware resources. We cannot assume they can execute simultaneously or that a second core can independently submit work safely.

I would also investigate whether useful CPU calculations can run while an accelerator job is in progress. The current implementation submits work and waits for completion.

There may be an opportunity to overlap independent calculations with longer hardware jobs.

# 11. What might we recover?

This is the scale of improvement that would justify the work.

These are **illustrative engineering targets**, not measured predictions.

| Effect | Current DSP | Target DSP | Saving |
|---|---:|---:|---:|
| POG Octave HQ | 40.2% | 32% | 8.2 pp |
| Poly Octave | 37.3% | 30% | 7.3 pp |
| Lowest Octave HQ | 29% | 23% | 6 pp |
| Hammond | 30.8% | 25% | 5.8 pp |
| Mono Synth | 28.3% | 23% | 5.3 pp |
| Smart Harmony | 31.3% | 25% | 6.3 pp |
| Pitch Shift | 20.2% | 17% | 3.2 pp |

If we could achieve those targets, the combinations available would change considerably.

For example:

| Example chain | Current estimate | Target |
|---|---:|---:|
| Baseline | 14% | 14% |
| POG Octave HQ | 40.2% | 32% |
| Hammond | 30.8% | 25% |
| Chorus | 2% | 2% |
| **Total** | **87%** | **73%** |

That particular combination could move from exceeding the current protection threshold to having useful headroom, subject to real hardware testing.

# 12. My recommended research programme

I would undertake this before adding more substantial DSP features.

| WP | Investigation | Deliverable |
|---|---|---|
| FFT-0 | Accelerator utilisation audit | Measured usage, availability and contention |
| FFT-1 | Current DSP hotspot profiling | Cost per mathematical operation and effect stage |
| FFT-2 | Cabinet coefficient precalculation | Activation timing and memory comparison |
| FFT-3 | Vectorised ERB processing | Independent band-processing benchmark |
| FFT-4 | Vectorised synthesis | Hammond, Ensemble and Choir benchmarks |
| FFT-5 | Hardware autocorrelation | Tuner, Mono Synth and Smart Harmony comparison |
| FFT-6 | Current WP10 vector evaluation | End-to-end correlation benchmark |
| FFT-7 | Shared accelerator interface | Safe multi-effect hardware access |
| FFT-8 | Spectral pitch prototype | Quality, latency and CPU comparison |
| FFT-9 | Shared spectral analysis | Feasibility and useful consumers |

For every optimisation I would insist on:

- Unchanged clock and voltage.
- Existing software reference retained.
- Complete processing costs including conversions.
- Worst-case timing alongside averages.
- No additional latency for existing effects.
- Audio equivalence testing.
- Testing with cabinet processing enabled and disabled.
- No increase in missed audio deadlines.
- No regression to Poly Octave or Poly Oct Fuzz.

## My verdict

The hardware FFT is **well implemented but underutilised across the wider engine**.

I haven't found a large, continuously running software FFT that someone has forgotten to move onto the hardware. The cabinet initialisation is the clearest direct exception.

The larger opportunity is the mathematical processing currently performed by the CPUs.

**My first priority would be investigating vector acceleration of the ERB filter banks. My second would be FFT and vector acceleration of pitch detection. My third would be an entirely new hardware-assisted spectral pitch engine.**

I would pursue those before spending any more time trying to increase the processor clock speed.

#

# YAFX DSP Optimisation Sprint

## 1. Objective

Identify and implement practical optimisations that reduce DSP consumption in YAFX without compromising audio quality, functionality, latency or stability.

The purpose is to recover processing headroom for existing and future effects on the M-VAVE BlackBox hardware.

**This is a rapid engineering sprint.** Prioritise implementing and measuring promising ideas over extensive theoretical analysis, exhaustive testing or perfecting marginal improvements.

Try an optimisation, measure it, make a decision and move on.

---

## 2. Development principles

- Work autonomously through all work packages.
- Start from the latest YAFX main branch.
- Create a dedicated optimisation branch.
- Preserve a clean baseline for comparison.
- Reuse existing test harnesses and infrastructure.
- Avoid introducing entire external frameworks.
- Extract or adapt individual algorithms where appropriate.
- Retain existing firmware architecture and hardware optimisations.
- Prefer simple, maintainable implementations.
- Commit successful changes independently.
- Revert unsuccessful experiments immediately.
- Do not pause for approval between work packages.

Do not spend hours investigating individual algorithms that show little promise.

## 3. Success criteria

Every accepted optimisation must satisfy two primary requirements.

1. **DSP consumption is reduced.**
2. **Audio quality is maintained or improved.**

### Decision thresholds

| Result | Action |
|---|---|
| More than 10% reduction in affected processing cost | Strong candidate |
| 5–10% reduction | Accept if audio quality is preserved |
| 2–5% reduction | Accept if simple and low risk |
| Less than 2% reduction | Generally discard unless widely applicable or effectively free |
| No measurable improvement | Discard |
| Increased processing cost | Discard |
| Audible degradation | Discard |
| Increased latency | Discard |
| New instability | Discard |

Improvements must exceed normal benchmark variation.

Evaluate savings both within the affected algorithm and within a representative complete signal chain.

Small improvements to commonly executed functions may be more valuable than large improvements to rarely used effects.

## 4. Constraints

Preserve:

- Existing effects and their intended voicing.
- Existing parameter ranges and behaviour.
- Factory presets and user preset compatibility.
- Existing sample rates and processing block sizes.
- Existing signal routing.
- Hardware FFT acceleration.
- Existing processor clock speeds.
- Existing memory architecture.
- Single-precision floating-point processing.
- Existing real-time safety requirements.

Avoid:

- Dynamic memory allocation during audio processing.
- Additional permanent buffers where possible.
- Significant increases in firmware size.
- Additional processing latency.
- Unnecessary dependencies.
- Changes to the editor, installer or user interface.
- New user-facing features.
- Generic replacements for carefully calibrated circuit models.

Do not modify the upstream OpenPocket repository.

---

# 5. Rapid development methodology

## Stage A: Establish baseline

**Target time: 15–20 minutes.**

Review the current implementation, existing benchmarks and previous optimisation work.

Identify:

- Most expensive active effects.
- Most frequently executed mathematical operations.
- Current performance bottlenecks.
- Existing hardware-specific optimisations.
- Previously attempted and rejected approaches.

Record baseline performance for a small representative selection of effects and signal chains.

Do not rebuild existing testing infrastructure unnecessarily.

## Stage B: Rapid experimentation

**Target time: 5–15 minutes per candidate.**

For each candidate:

1. Identify the relevant implementation.
2. Make the smallest practical experimental change.
3. Compile.
4. Benchmark against the baseline.
5. Run a short audio comparison.
6. Accept, reject or defer.
7. Move immediately to the next candidate.

If an approach is clearly unsuitable during source inspection, skip implementation and record the reason.

If an experiment shows no meaningful improvement after one or two sensible attempts, abandon it.

## Stage C: Combined validation

**Target time: 20–30 minutes.**

Combine successful optimisations and run the existing regression suite once against the resulting build.

Perform a final comparison against the original baseline.

Do not run the entire regression suite after every minor experiment.

### Overall time budget

Aim to complete the initial investigation and implementation within **two to three hours of active development**, excluding unavoidable build delays and physical hardware testing.

Prioritise high-value work packages if time becomes constrained.

---

# 6. Reference repositories

Use the following as sources of individual implementation techniques.

| Project | Repository | Primary interest |
|---|---|---|
| YAFX | [daverage/yafx](https://github.com/daverage/yafx) | Existing implementation |
| Brickworks | [Orastron/brickworks](https://github.com/Orastron/brickworks) | ADAA and mathematical functions |
| Korg logue SDK | [korginc/logue-sdk](https://github.com/korginc/logue-sdk) | Embedded mathematical approximations |
| FAUST | [grame-cncm/faustlibraries](https://github.com/grame-cncm/faustlibraries) | Recursive oscillators and filters |
| DaisySP | [daisyaudio/DaisySP](https://github.com/daisyaudio/DaisySP) | Oscillators, BLEP and utility functions |
| OWL DSP | [RebelTechnology/owl-dsp](https://github.com/RebelTechnology/owl-dsp) | Interpolation and embedded DSP |
| ToneFX | [tonefx-vfx-effects-sdk](https://github.com/ricardojlrufino/tonefx-vfx-effects-sdk) | Lightweight mathematical functions |

Check licensing and attribution requirements for any incorporated source code.

Prefer straightforward native C implementations compatible with the existing engine.

---

# 7. Work packages

Work packages are ordered by expected return on development effort.

## WP1: Eliminate redundant calculations

**Priority: Critical**  
**Risk: Very low**

Audit the active DSP processing loops for avoidable work.

Focus on:

- Repeated expressions.
- Duplicate mathematical function calls.
- Constant calculations inside sample loops.
- Repeated division by unchanged values.
- Repeated buffer index calculations.
- Repeated parameter conversions.
- Duplicate coefficient calculations.
- Unnecessary floating-point conversions.
- Values that could be calculated once per block.
- Values that could be calculated once per parameter change.
- Avoidable branching.

Inspect generated target assembly where useful to establish whether the compiler already performs the optimisation.

### Primary source files

- `engine/px_dsp.c`
- `engine/px_runs.h`
- `engine/px_mono.h`
- `engine/px_banksyn.h`
- `engine/px_erb.h`
- `engine/px_drive_os.h`
- `engine/px_continuum.h`
- `firmware/px_math.c`

Prioritise mathematically equivalent changes capable of producing identical output.

---

## WP2: Combined sine and cosine calculations

**Priority: Critical**  
**Risk: Very low**

The existing mathematical library performs separate argument reduction for sine and cosine.

Introduce a combined implementation where both values are required for the same input.

```c
px_sincosf(theta, &sine, &cosine);
```

Reuse existing:

- Argument reduction.
- Polynomial approximations.
- Quadrant calculations.
- Mathematical constants.

Investigate all applicable locations, particularly Mono Synth.

Preliminary host testing of this approach across 1,000,001 inputs produced no numerical mismatches.

Confirm whether the actual firmware compiler produces a measurable saving.

If it does not, discard the change.

---

## WP3: Recursive oscillators

**Priority: Critical**  
**Risk: Low**

Reference:

[FAUST oscillators.lib](https://github.com/grame-cncm/faustlibraries/blob/master/oscillators.lib)

Investigate:

- Magic circle oscillators.
- Recursive quadrature oscillators.
- Waveguide oscillators.
- Fixed-frequency sine recurrence.
- Complex rotation oscillators.

Potential targets:

- Mono Synth vibrato.
- Flute pitch movement.
- Breath modulation.
- Slow pitch instability.
- Rotary speaker modulation.
- Other fixed-frequency modulation sources.

Start with locations currently performing full trigonometric calculations per sample.

Do not replace existing inexpensive triangular or parabolic LFOs unless there is a demonstrated saving.

### Quick validation

- Frequency accuracy.
- Amplitude stability.
- Phase continuity.
- Reset behaviour.
- Short accelerated drift test.
- Processing cost.

Discard approaches requiring expensive or frequent renormalisation that eliminates the performance benefit.

---

## WP4: Exponential envelope recurrence

**Priority: Critical**  
**Risk: Low**

Identify exponential calculations involving predictable time progression.

For example:

```c
expf(-age / time_constant)
```

Where appropriate, replace repeated evaluation with a precomputed coefficient and recursive multiplication.

```c
coefficient = expf(-1.0f / (sample_rate * time_constant));
```

During processing:

```c
value *= coefficient;
```

Potential targets:

- Mono Synth pitch settling.
- Attack and decay curves.
- Synth envelopes.
- Compressor recovery.
- Gain smoothing.
- Filter movement.
- Modulation depth transitions.

Preserve retriggering, initial conditions and parameter-change behaviour.

Only apply where the mathematical relationship is appropriate.

---

## WP5: Inactive processing and silence detection

**Priority: High**  
**Risk: Low to medium**

Investigate processing that continues despite contributing nothing to the output.

Potential candidates:

- Fully dry effects.
- Zero-depth modulation.
- Inactive synth voices.
- Silent oscillators.
- Unused parallel paths.
- Disabled processing stages.
- Completed envelopes.
- Decayed feedback networks.
- Zero-gain harmonic components.
- Unused pitch voices.

Review existing optimisations first.

Preserve:

- Delay and reverb tails.
- Pitch tracker readiness.
- Oscillator phase continuity.
- Envelope state.
- Click-free reactivation.
- Existing bypass behaviour.

Do not suspend tracking or state updates where doing so would introduce audible startup artefacts.

---

## WP6: Fast mathematical functions

**Priority: High**  
**Risk: Medium**

References:

- [Korg float_math.h](https://github.com/korginc/logue-sdk/blob/main/platform/nts-3_kaoss/common/utils/float_math.h)
- [Brickworks bw_math.h](https://github.com/Orastron/brickworks/blob/main/include/bw_math.h)
- [ToneFX vfx_math.h](https://github.com/ricardojlrufino/tonefx-vfx-effects-sdk/blob/main/src/spec/include/vfx_math.h)
- [DaisySP dsp.h](https://github.com/daisyaudio/DaisySP/blob/master/Source/Utility/dsp.h)

Benchmark selected alternatives to:

- `sinf`
- `cosf`
- `expf`
- `logf`
- `powf`
- `sqrtf`
- Reciprocal operations.

Prioritise functions executing at audio rate.

### Existing preliminary findings

| Function | Maximum observed error |
|---|---:|
| YAFX sine | 0.000000157 |
| Korg fast sine | 0.000039165 |
| YAFX `sin_hq` | 0.001090500 |
| YAFX exponential, relative | 0.0000289% |
| ToneFX exponential, relative | 0.0085384% |

These preliminary results establish numerical accuracy over the previously tested ranges. Performance remains unverified.

Avoid global replacements.

Use lower-precision functions selectively where they are demonstrably faster and sufficiently accurate.

Retain existing precision for sensitive filter coefficients, pitch tracking and recursive calculations.

---

## WP7: Anti-aliased nonlinear processing

**Priority: High**  
**Risk: Medium to high**

References:

- [Brickworks bw_satur.h](https://github.com/Orastron/brickworks/blob/main/include/bw_satur.h)
- [Brickworks bw_clip.h](https://github.com/Orastron/brickworks/blob/main/include/bw_clip.h)

Investigate whether Antiderivative Anti-Aliasing (ADAA) can reduce the cost of existing oversampled nonlinear processing.

### Test in this order

1. Existing clipping implementation.
2. First-order ADAA at native sample rate.
3. First-order ADAA with 2x oversampling where appropriate.

Start with simple nonlinear stages.

Potential candidates:

- Poly Oct Fuzz clipping.
- Acoustic Drive.
- Generic saturation stages.
- Synth saturation.

Only proceed to more complicated drive algorithms if the initial results demonstrate clear benefits.

### Reject immediately if there is:

- Audible high-frequency loss.
- Increased aliasing.
- Unacceptable phase differences.
- Additional latency.
- Changed drive character.
- Significant additional compensation requirements.
- No measurable processing reduction.

Do not replace the existing Sixpence, Rangemaster, Fuzz Face, Valve or Continuum circuit models with generic waveshapers. (The Fuzz Face is since 2026-12-30 a model fitted to its solved circuit, chosen by the owner by ear: [PEDALS.md](PEDALS.md).)

---

## WP8: Interpolation optimisation

**Priority: Medium**  
**Risk: Medium**

References:

- [OWL Interpolator.h](https://github.com/RebelTechnology/owl-dsp/blob/main/src/Interpolator.h)
- [OWL InterpolatingCircularBuffer.h](https://github.com/RebelTechnology/owl-dsp/blob/main/src/InterpolatingCircularBuffer.h)
- [DaisySP delayline.h](https://github.com/daisyaudio/DaisySP/blob/master/Source/Utility/delayline.h)

Compare existing four-point Hermite interpolation with:

- Three-point quadratic interpolation.
- Three-point cubic implementations where applicable.
- Alternative four-point polynomial formulations.
- Optimised fractional delay calculations.
- Linear interpolation where quality is demonstrably equivalent.

Potential candidates:

- CE Chorus.
- Dimension.
- Vibrato.
- Flanger.
- Rotary speaker.
- Detune.

Preserve existing modulation character and high-frequency response.

Initially exclude HQ octave and pitch engines from lower-quality interpolation experiments.

Abandon any candidate that introduces obvious dullness, modulation noise or additional pitch artefacts.

---

## WP9: Oscillator anti-aliasing

**Priority: Medium**  
**Risk: Medium**

Reference:

[DaisySP dsp.h](https://github.com/daisyaudio/DaisySP/blob/master/Source/Utility/dsp.h)

Investigate:

- `ThisBlepSample`
- `NextBlepSample`
- `ThisIntegratedBlepSample`
- `NextIntegratedBlepSample`
- Alternative PolyBLEP implementations.

Compare against existing YAFX oscillator processing.

Potential targets:

- Mono Synth sawtooth.
- Square wave generation.
- Pulse-width modulation.
- Other discontinuous oscillator waveforms.

Check whether corrections can be applied only around discontinuities, avoiding unnecessary computation during the remainder of the waveform.

Accept only if alias suppression is maintained and processing cost decreases.

---

## WP10: Block-level processing improvements

**Priority: Medium**  
**Risk: Medium**

The engine already uses specialised block-processing loops. Review the remaining opportunities.

Investigate:

- Moving effect selection outside sample loops.
- Local caching of frequently accessed structure members.
- Reducing repeated memory loads and stores.
- Hoisting constant coefficient calculations.
- Removing unnecessary branches.
- Simplifying circular buffer wrapping.
- Reducing repeated state access.
- Combining compatible processing passes.
- Avoiding redundant format conversions.
- Appropriate small-loop unrolling.

Check generated code where necessary.

Avoid aggressive unrolling that increases instruction memory pressure or firmware size disproportionately.

---

## WP11: Pitch and synthesis processing efficiency

**Priority: Medium**  
**Risk: Medium to high**

Review existing specialist processing for low-risk computational savings.

Targets:

- ERB filter banks.
- Poly Octave HQ.
- Lowest Octave HQ.
- POG-style octave processing.
- Polyphonic pitch shifting.
- Waveform-following synthesis.
- Bass simulation.
- Smart Harmony.

Investigate:

- Shared intermediate calculations.
- Repeated frequency calculations.
- Redundant magnitude calculations.
- Avoidable square roots and divisions.
- Unused harmonic processing.
- Shared tracking information.
- Hardware acceleration already available to the firmware.

Preserve existing:

- Tracking accuracy.
- Chord recognition.
- Low-frequency response.
- Attack behaviour.
- Latency.
- Phase relationships.
- Anti-aliasing.
- Note separation.

Do not redesign the tracking algorithms or reduce spectral resolution during this sprint.

If a change requires extensive musical validation, defer it.

---

## WP12: Reverb efficiency

**Priority: Low**  
**Risk: Medium**

Reference:

[Brickworks bw_reverb.h](https://github.com/Orastron/brickworks/blob/main/include/bw_reverb.h)

Review the existing YAFX Room implementation for reusable efficiency techniques.

Investigate:

- Feedback matrix simplification.
- Reduced delay-line indexing overhead.
- Diffusion processing.
- Damping calculations.
- Memory access patterns.
- Existing silence detection.
- Redundant calculations.

The current implementation uses approximately 31.7 KiB of delay memory. The complete Brickworks implementation requires approximately 147.6 KiB at 44.1 kHz.

Do not replace the current implementation with the full Brickworks reverb.

Do not develop a new plate or ambient reverb as part of this sprint.

Skip this work package if no straightforward optimisation is apparent.

---

# 8. Explicit exclusions

Do not spend development time on:

- Replacing the existing DSP engine.
- Adopting FAUST as a development dependency.
- Porting entire external DSP libraries.
- Building a plugin architecture.
- Implementing VFX support.
- Adding new effects.
- Developing alternative amp models.
- Replacing existing circuit simulations.
- Rewriting working code for stylistic consistency.
- Increasing processor clock speeds.
- Developing a new benchmark framework when existing tools are sufficient.
- Exhaustive parameter sweeps.
- Large listening studies.
- Proving mathematical equivalence where a straightforward comparison is sufficient.

The aim is practical performance improvement.

---

# 9. Rapid testing protocol

Use proportionate testing based on the risk of each change.

## Level 1: Mathematically equivalent changes

Examples include redundant calculation removal, shared intermediate values and combined sine/cosine processing.

Run:

- Compilation.
- Short benchmark.
- Output comparison against baseline.
- Relevant existing unit test.

Identical output or insignificant floating-point differences are sufficient, provided there is no accumulated instability.

Move on.

## Level 2: Approximation changes

Examples include recursive oscillators, alternative mathematical functions and interpolation.

Run:

- Short benchmark.
- Frequency sweep or representative synthetic signal.
- Short guitar DI comparison.
- Relevant stability check.
- Relevant existing regression test.

Reject obvious regressions immediately.

Avoid prolonged attempts to rescue marginal candidates.

## Level 3: Nonlinear or phase-sensitive changes

Examples include ADAA, pitch processing and oversampling changes.

Run:

- Performance benchmark.
- Frequency sweep.
- Two-tone test.
- Short guitar DI comparison.
- Basic aliasing comparison.
- Latency check.
- Existing relevant regression tests.

Only continue if early results are clearly promising.

## Representative audio material

Reuse existing fixtures wherever possible.

A sufficient initial selection is:

- Clean single notes.
- Open chords.
- Low-E notes.
- High-register notes.
- Palm-muted playing.
- Sustained notes.
- Silence.
- Frequency sweep.

Five to ten seconds of each relevant input is sufficient for initial screening.

Use longer tests only where necessary to detect instability or accumulated drift.

---

# 10. Representative signal chains

Use a small selection of realistic chains to confirm that individual improvements translate into useful overall savings.

| Chain | Effects |
|---|---|
| Clean | Gate, Studio Compressor, CE Chorus, EQ |
| Rock | Valve, Boost, Continuum, EQ |
| Fuzz | Compressor, Poly Oct Fuzz, Phase 90 |
| Octave | Compressor, POG Octave HQ, modulation |
| Synth | Gate, Mono Synth, modulation |
| Poly synth | Waveform-following synth, modulation, EQ |
| Ambient | Compatible pitch effect, modulation, PA Room |
| Stress | Existing highest-cost supported combination |

Adapt these to the actual routing and block compatibility of the current firmware.

There is no requirement to test every possible combination.

---

# 11. Performance measurement

Record where available:

- Average processing time per block.
- Peak processing time per block.
- DSP utilisation.
- Late blocks.
- Processing cycles.
- Firmware size.
- Static memory consumption.
- Additional working memory.
- Processing latency.

Use identical compiler options and processor settings for comparisons.

Host benchmarks are useful for screening candidates. They must not be presented as verified Blackbox performance.

Where the target hardware is unavailable, use existing simulation, target compilation and assembly inspection to identify likely improvements.

Prepare a single instrumented firmware build containing successful candidates for hardware verification.

Avoid requiring a separate firmware installation for every experiment.

---

# 12. Early stopping rules

Immediately stop investigating a candidate if:

- It clearly increases computational complexity.
- It requires significantly more RAM.
- Existing code already implements the same optimisation.
- The compiler already removes the redundant work.
- The initial benchmark shows no worthwhile improvement.
- It introduces audible artefacts.
- It changes the established character of an effect.
- It requires substantial architectural changes.
- It introduces licensing complications disproportionate to the benefit.
- It would require extensive testing to establish basic suitability.

Record the outcome in one or two sentences and continue.

Do not become invested in making a particular external algorithm work.

---

# 13. Deliverables

## A. Optimised source branch

Create a branch named:

```text
research/dsp-optimisation-sprint
```

Include only successful or clearly identified provisional optimisations.

Keep changes independently reversible.

## B. Results report

Produce:

```text
docs/research/DSP_OPTIMISATION_SPRINT.md
```

Include a concise results table.

| WP | Experiment | Before | After | Saving | RAM change | Audio result | Decision |
|---|---|---:|---:|---:|---:|---|---|
| 1 | Redundant calculations | | | | | | |
| 2 | Combined sincos | | | | | | |
| 3 | Recursive oscillators | | | | | | |
| 4 | Exponential recurrence | | | | | | |
| 5 | Inactive processing | | | | | | |
| 6 | Fast maths | | | | | | |
| 7 | ADAA | | | | | | |
| 8 | Interpolation | | | | | | |
| 9 | BLEP | | | | | | |
| 10 | Block processing | | | | | | |
| 11 | Pitch and synthesis | | | | | | |
| 12 | Reverb | | | | | | |

Classify each result as:

- **Accepted:** Demonstrated improvement with sufficient validation.
- **Provisional:** Promising improvement requiring hardware confirmation.
- **Rejected:** Tested and unsuitable.
- **Skipped:** No practical opportunity identified.
- **Deferred:** Potentially valuable but outside the rapid sprint scope.

## C. Firmware

Produce where supported:

- Baseline comparison build.
- Optimised firmware build.
- Instrumented optimised build for hardware verification.
- Relevant installation instructions.

Do not publish a production release or merge into main during this research sprint.

## D. Executive summary

Report:

- Overall measured DSP reduction.
- Best individual optimisation.
- Most improved effect.
- Improvement to demanding signal chains.
- Change in memory consumption.
- Change in firmware size.
- Any remaining risks.
- Hardware testing required.
- Recommendation on merging.

Clearly distinguish measured results from estimates.

---

# 14. Final instructions to the development agent

Work through the brief autonomously and maintain momentum.

The highest priorities are eliminating unnecessary work, sharing calculations, replacing predictable repeated mathematical operations with recurrence and finding straightforward improvements in existing processing loops.

External libraries are sources of ideas and reusable code. There is no requirement to incorporate any of them.

Spend the majority of development time implementing and measuring changes. Keep documentation concise and testing proportionate to risk.

**A simple optimisation that saves 3% today is preferable to a speculative 15% optimisation that consumes the entire sprint.**

If an experiment works, retain it. If it fails, revert it. If it becomes complicated, defer it.

Complete the sprint with a working, measurable, independently reviewable firmware build.

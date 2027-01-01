# YAFX sounds and controls

YAFX is built for guitar pitch effects, synth voices and boosts, with scenes and footswitch gestures
for live switching. [Live controls](#controls) · [Footswitch gestures](#footswitch-gestures) · [Global settings](#global-settings)

New to the pedal? Start with the [user manual](MANUAL.md) (buttons, pages, screenshots).

## Signal chain

The default chain is **Gate → Boost / Preamp → Dynamics → Pitch → Synth → Filter → Drive / Fuzz → Special FX → Amp → Cab → EQ → Modulation → Delay → Reverb**.
The separate Valve input stage sits ahead of it. Each patch stores its own block order. On PLAY,
double-click PUSH to grab the selected block, turn PARA to move it, then press PUSH to drop it.

Each block stores its effect model, on/off state and up to five parameters. The display shows values such as
semitones, gain in dB, frequency or an effect-specific setting.

### Parallel paths (v0.19.0)
**Patch settings → Paths** switches parallel routing on: ROUTING, the level of PATH A and PATH B, SPLIT (after which block the chain divides) and MERGE (where the paths join). An effect between them has a PATH row after its settings (A or B). A footswitch gesture can mute path A or B, or swap them. Factory presets 27 to 29 use it. See the [manual](MANUAL.md#6-scenes-paths-and-patch-volume). Since 0.23.0 switching paths on costs next to nothing by itself.

### SYN — waveform-following synths
Play these voices from a normal guitar. The bank synths shape the guitar’s harmonics to follow picks,
bends, slides, mutes and chords. MONO SYNTH is the exception: it finds the note you play and sounds it with
oscillators of its own, for single-note lines.

| Family | Type | Settings | How it works |
|---|---|---|---|
| Chords (filter bank) | ENSEMBLE | VOICE (STRINGS 0-20, BRASS 21-40, PIPE 41-60, MIXTURE 61-80, BAGPIPES 81-100), ATTACK, RELEASE, OCTAVE, LEVEL | STRINGS swell in behind a chorus; BRASS opens on the pick; PIPE and MIXTURE are organ ranks that speak at once, MIXTURE with its fifths and high ranks drawn. BAGPIPES is a reedy chanter over three drones that stay in A whatever you play. OCTAVE sets the octaves below and above the note; on BAGPIPES it sets the drones (0: none, for other keys) |
| | CHOIR | VOWEL (OO, OH, AH, EH, EE, moving smoothly between them), ATTACK, RELEASE, OCTAVE, LEVEL | the whole choir sings one vowel, shaped by its first three formants |
| | HAMMOND | REGISTER (JIMMY, BLUES, ROCK, GOSPEL: each with the percussion its style uses, strong, medium, light, none), RELEASE, DRIVE, LESLIE (0 off, 1-49 CHORALE slow, 50-100 TREMOLO fast), LEVEL | a tonewheel organ's drawbars, with percussion on each pick, a valve drive and its own Leslie whose rotors ramp between speeds |
| | ARCADE | WAVE (SQUARE, PULSE 25 %, PULSE 12.5 %), ARP (0 off, then an octave flip 6-24 times a second), CRUSH (sample rate and bits), RELEASE, LEVEL | v98: a polyphonic chip voice. Each note becomes a square or pulse built from its own harmonics. Nothing is pitch-tracked, so chords work |
| One note | MONO SYNTH | VOICE (LEAD 0-20, SQUARE 21-40, PULSE 41-60, BASS 61-80, FLUTE 81-100), TONE, SUB, GLIDE, LEVEL | LEAD pairs two slightly detuned saws. SQUARE uses one square wave with a quiet octave divider. PULSE sweeps the pulse width through a light chorus. BASS locks a saw and square together an octave down. FLUTE adds breath and delayed vibrato. TONE 55 and SUB 20 give the Classic sounds. Lower SUB to thin out SQUARE and PULSE, or raise it above 20 to add more lower octave to any voice. GLIDE slides between notes (0 changes immediately, 100 takes about half a second). Play one note at a time: on a chord it keeps the last note it was sure of. After a rest the note sounds about 15 ms (high) to 40 ms (lowest string) after the pick, the time it takes to know the pitch |

SQUARE SYNTH, SQ BRASS, SQ BASS and SQ FLUTE are retired: a preset, its scenes or a preset file that uses one loads MONO SYNTH with the closest voice. The sound is new, so check the preset.

BANK ORGAN, STRINGS, STRINGS OCTAVE, CHOIR PAD, CHOIR OCTAVE, BRASS and PIPE ORGAN are retired. A saved preset, its scenes or a preset file that uses one loads the closest voice of ENSEMBLE, CHOIR or HAMMOND, with the same RELEASE and LEVEL on the pads.


AMP opens Synth, CAB opens Pitch, DLY opens Drive / Fuzz and REV opens Filter on the physical pedal.
The [changelog](CHANGELOG.md) describes the v99 change of block layout.

### BST — BOOST / PREAMP

RANGEMASTER, EP BOOST, MAXIMIZER, ACOUSTIC PRE (for a piezo pickup into a PA or a recorder: LOW CUT 20 to 200 Hz, DEQUACK, BODY, a feedback NOTCH 80 Hz to 4 kHz, LEVEL -12 to +12 dB), SIGNATURE, and ENHANCE (moved here from SFX: BETTER adds second-harmonic warmth in parallel with the untouched signal, LOUDER is a clean 0 to +12 dB boost; [ENHANCE.md](https://github.com/daverage/yafx/blob/archive/pre-gold/docs/ENHANCE.md)). Details in [PEDALS.md](PEDALS.md). It is reached with the FX button (GT, BST, DYN, SFX, EQ in the chain order), can be assigned to a footswitch in STOMP mode like any block, and is CC 29 (on/off), 61 (model), 97 and 102..105 (settings), toggle CC 17 in [MIDI.md](MIDI.md).

SIGNATURE combines broad tone shaping, JFET-inspired harmonic color, pick attack enhancement and clean output gain. Its controls are BODY, FOCUS, RICHNESS, PUNCH and LEVEL (−12 to +12 dB). v98: RICHNESS follows your playing level (up to −17 dB of second harmonic at 100 at any level; before, a DI guitar got −30 dB), and PUNCH lifts the pick by up to about 8 dB (it was 5). v99: both keep that strength on a quiet input, down to about -60 dBFS, FOCUS also pushes the mids (+4 dB at 650 Hz at 100, Rangemaster-style), and RICHNESS is the traced Xotic EP Booster V2's JFET stage (RICHNESS turns its GAIN). [SIGNATURE in the pedal guide](PEDALS.md#signature-bst)

BMBOOST is a buffered treble boost with independent VOLUME and GAIN controls. Both start at 50. GAIN drives the clipping stage, and VOLUME sets the output level. Either control at zero mutes the block once the control has settled. The v108 calibration raises the clipping headroom and preserves the clean gain and EQ.

### Effects

NOISE GATE is the simple, inexpensive gate with THRESH and RELEASE. It opens over THRESH, stays open down to 3 dB under it and for 50 ms after, so a note that dies away does not make it crackle, and then fades over RELEASE.
NOISE SUPPRESSOR uses a clean-input sidechain before Valve and PRE / BOOST, regardless of its position in the chain.
Its controls are THRESH, RELEASE and HUSH. THRESH 0 disables broadband reduction while HUSH remains available.
Mains hum has its own filter in the [global settings](#global-settings). HUSH gently expands the high band using a fixed complementary crossover.
The suppressor manages hold, hysteresis and its approximately 80 dB maximum reduction internally.
Set THRESH as low as practical for quiet picking, legato and volume swells. A gate cannot distinguish a wanted note below the noise floor from noise.

TIGHT GATE tells a stopped string from a ringing one. It listens to the clean guitar, as the suppressor does, so it works the same before or after a drive. A note that rings down keeps the gate open to about 6 dB under THRESH and then fades over RELEASE (10 ms to 1 s, 100 ms at 50); a string you mute closes it within about 65 ms whatever RELEASE is set to. RANGE is how far it turns down: 0 = off, 25 = −20 dB, 50 = −40 dB, 100 = −80 dB; a lower RANGE leaves a little room sound between notes. THRESH 0 switches the gate off.

NOISE REDUCER (0.10.0 to 0.12.0) was removed: it made little audible difference for about 13 % of a core. A preset saved with it loads as NOISE SUPPRESSOR with the same RELEASE, THRESH 40 and HUSH 0.

**Patch settings → Patch volume** balances patches independently of any effect, from −15 to +15 dB in 0.3 dB steps (50 = 0 dB).
On the pedal, FX from the patch list (HOME, then FX) opens Patch settings. Press PARA on **Volume**, turn it to adjust and press again to keep it; the browser list has a Patch volume action. Patch lists show the level alongside each name.
MASTER retains its existing behavior.

Keep GATE before pitch processing.
When placed after pitch processing, an additional internal 100 ms hold accommodates delayed wet output without adding audio latency.
See [implementation and validation](https://github.com/daverage/yafx/blob/archive/pre-gold/docs/research/NOISE-SUPPRESSOR.md).

| Block | Types |
|---|---|
| GT | NOISE GATE (THRESH, RELEASE), NOISE SUPPRESSOR (THRESH, RELEASE, HUSH), TIGHT GATE (THRESH, RANGE, RELEASE) |
| DYN | SQUASH (Dyna Comp), STUDIO (parallel, MIX), OPTO LA-2 (optical, slow release), SLOW SWELL (violin-style attack) |
| PIT | OCTAVER (analog: SUB −1, SUB −2, UP +1), LOWEST OCTAVE HQ (0.19.3: DRY, OCT −1, OCT +1, RANGE, SHAPE. SHAPE tidies the added octaves, not your dry guitar: up from 0 it takes out the sub rumble that makes a low octave heavy (a 4th-order high-pass, 20 to 120 Hz) and rounds the top (a 4th-order low-pass, 2.5 kHz to 300 Hz), with a make-up gain of up to +7.6 dB for what the sub carried so the bass keeps its level. Default 60; 0 is off), POLY OCTAVE (named POLY OCTAVE 2 until 0.15.0; saved presets keep their settings; POG's +1 and −1 voicing with no CHARACTER, the finer bank: DRY, OCT −1, OCT +1, RANGE, OCT −2), POG OCTAVE HQ (a POG-inspired octave on a finer 46-band bank: DRY, OCT −1, OCT +1, OCT +2, CHARACTER; CHARACTER 50 is the POG's measured colour, 100 more of it: a brighter, organ-like +1 that carries the pick, and a thicker −1 with more midrange; see [POG-OCTAVE.md](https://github.com/daverage/yafx/blob/archive/pre-gold/docs/research/POG-OCTAVE.md)), WHAMMY (SHIFT −12 to +12 semitones, MIX, GLIDE; since v106 on PITCH SHIFT's low-latency engine, so chords stay whole), HARMONIZER, SMART HARMONY, DETUNE and PITCH SHIFT. HARMONIZER shifts the whole signal by a fixed interval and adds it to the dry guitar. It uses the same engine as PITCH SHIFT and accepts chords. DETUNE uses two copies of that engine, one up and one down by 3 to 30 cents. Check the editor’s CPU meter when combining DETUNE with other demanding effects. Its 13 choices include a minor seventh above or below and a major seventh above. SMART HARMONY follows a single-note line. Set KEY and SCALE (major, minor, Dorian, Mixolydian or harmonic minor), then choose an INTERVAL from a third to an octave in either direction. For example, a third above in C major adds E over C and F over D. MIX sets the added voice level and GLIDE smooths interval changes. Let one string stop before picking the next for the clearest result. PITCH SHIFT moves the whole signal, chords included, from −12 to +12 semitones with FINE ±50 cents and MIX, with about 14 ms of added delay. Presets saved with POLY SHIFTER or DOWN TUNE load as PITCH SHIFT with the same interval. BASS SIM makes the guitar an electric bass: everything you play, chords too, an octave down on the same engine (about 14 ms of added delay, the attack itself not delayed), then a bass's tone and response. MODEL picks the instrument (JAZZ: bright single coils with roundwound strings; VINTAGE: a mellow neck pickup; FLATS: flatwound strings, dark and thumpy), TONE is the bass's tone control (100 fully open), ATTACK goes from soft fingers (0) over as you play (50) to a hard pick (100), SUSTAIN holds long notes up by as much as 12 dB, LEVEL ±12 dB. Above TONE 50, the effect gradually reduces hiss after the pick. Brighter notes keep more treble, regardless of tuning. JAZZ and VINTAGE are fitted to recordings of real basses; FLATS to a single recorded note, so it is more of a voicing. |
| SFX | RING MOD, BITCRUSHER, SLICER (8 rhythm patterns), LO-FI RADIO, FEEDBACK (0.19.3: amp feedback on the note you play, single notes. Four narrow resonators on the first four harmonics are fed by the guitar and by their own clipped sum (the amp in the loop); the loop sustains from the first moment and its level swells in over BLOOM, so the sound is the string's own partial boosted, never a generated tone, tuned to within a few cents. In AUTO (natural) the partials compete and their couplings drift, so the note may hop to another harmonic now and then, as real feedback does; ROOT, 2ND, 3RD, 4TH pin one. LEVEL, BLOOM (the swell, rising steadily in dB, 50 ms to 4 s; its top level follows how hard you played), HARMONIC, TOLERANCE (how wide the filters are: tight follows the string exactly, wide forgives bends), RELEASE (0.3 to 6 s). Put it before DRIVE so the drive distorts it. Assign **Feedback (momentary)** to a footswitch in STOMP mode: the effect is off, and its tracker idle, until you hold the switch; see [FEEDBACK-LOOP-PROTOTYPE.md](research/FEEDBACK-LOOP-PROTOTYPE.md)), ACOUSTIC SIM (v101: an electric guitar as a miked steel-string acoustic, polyphonic, no pitch tracking. BLEND goes from PIEZO (the bridge pickup's sound, no body) to MIC (the miked body, the default), level-matched; MODEL DREAD / ORCH / JUMBO picks the body; BODY sets how much the body's resonances and its short wooden ring-out sound (50 as voiced, 0 none, 100 twice); TOP sets the string attack and the air; LEVEL ±12 dB. Inside, a single-coil pickup's resonance is undone and four bands sharpen the pick attack and make the treble die away sooner, as an acoustic's body takes it. Use it with the Valve off and a full-range output. DREAD's body is fitted to measured piezo-to-microphone responses of a real Yamaha dreadnought; ORCH and JUMBO are scaled from it; see [ACOUSTIC_SIM.md](https://github.com/daverage/yafx/blob/archive/pre-gold/docs/ACOUSTIC_SIM.md)) |
| DRV | FUZZ FACE (a model fitted to the two-transistor circuit, with FUZZ, VOLUME, TONE (50 is flat, below takes treble off, above adds up to 3 dB), BIAS and a germanium / silicon TRANSISTOR switch: it cleans up with the guitar's volume, below a normal playing level the input to the fuzz falls with the square of the level), POLY OCT FUZZ (octaves up and down on a filter bank into a Fuzz Face clipper that cleans up with the guitar's volume the same way: DOWN, UP, FUZZ, TONE (treble off only), LEVEL), ACOUSTIC DRIVE (a drive for a piezo: it takes the lows and fizz off before a soft clipper and blends the dry guitar back; DRIVE, BLEND, PIEZO, TONE, LEVEL), RODENT (a ProCo RAT style distortion, ported from the open-source plugin Rodent: DIST, FILTER (up is darker), LEVEL, DIODES (SILICON, LED, GERMAN); at high DIST its op-amp runs out of bandwidth and speed, which rounds the top), MUFF (a Big Muff style fuzz, ported from the open-source BYOD: SUSTAIN, TONE, LEVEL, MIDS (50 = the pedal's own scoop), MODEL (Triangle, Ram's Head, Russian); two clipping stages in a row), BRIT CRUNCH (a Crunch Box style Marshall in a box, ported from the open-source Timbrex: DRIVE, TONE, LEVEL, AIR, POWER (25W Schottky diodes, 50W LEDs, 100W none: only the op-amps clip)), MONARCH (a King of Tone style overdrive, ported from the open-source plugin Monarch of Tone: DRIVE, TONE, LEVEL, PRESENCE (0 = the pedal's trimmer off), MODE (BOOST: only the op-amps clip, DRIVE: soft diodes, DISTORT: a hard diode pair)) |
| FLT | FIXED WAH (the Vox V847 tone curve with the pedal parked; POSITION, PEAK, LEVEL), FOOT WAH (the same wah for a momentary footswitch or a MIDI pedal on PEDAL: GLIDE is the time from heel to toe, 0 to 2.4 s, and after AUTO OFF at the heel, 0.2 ms to 2 s or never, the guitar is dry; PEAK, LEVEL), ENVELOPE WAH (Mu-Tron), AUTO WAH (LFO, or fixed wah with DEPTH 0), TALK BOX (the envelope wah's idea with a mouth instead of one peak: the guitar is made to buzz as a talk box's driver does, then shaped by the first three formants of a voice, and how hard you play opens the mouth. WORD is what it says as it opens and closes: WOW, YEAH, YOU, WHY, or TALK, another vowel with each pick; SENS how little it takes to open it, SPEED how fast it moves, BUZZ how much there is for the vowels to shape, LEVEL ±12 dB. Chords work and there is no added delay) |
| EQ | 5 BAND, GRAPHIC 5 (the Mesa "V"), PARAMETRIC |
| MOD | CE CHORUS, DIMENSION (4 modes), FLANGER, PHASE 90, SMALL STONE, UNI-VIBE, OPTO TREMOLO, BIAS TREMOLO, HARMONIC TREM, ROTARY (Leslie, real SLOW↔FAST ramp), VIBRATO |
### AMP, CAB, DELAY and REVERB

These blocks, and the drives TS9, KLON, M77 OD and SWEDE HM-2, are the original firmware's own, brought back with their sound unchanged, except JCM900 B, which is new in 0.27.0.

| Block | Types |
|---|---|
| AMP | TWIN, AC15 TB, JCM900 A, JCM900 B, JCM2000, MARK IV, SHIRLEY, PRO MOD, 5150 (GAIN, BASS, MID, TREBLE, PRESENCE), NAM (MODEL, GAIN, BASS, MID, TREBLE) |
| CAB | 1x12 US OPEN, 2x12 BLUE, 4x12 GREEN, 4x12 T75, 4x12 V30, 1x12 CREAM (BODY, BRIGHT, MIC), DI (NO CAB), USER IR (SLOT, LOW CUT, HIGH CUT, LEVEL) |
| DLY | DIGITAL, ANALOG BBD, DUAL TAP (TIME, FDBK, MIX, TONE), MEMORY MAN (RATE, DEPTH), TAPE EP-3 (TONE, WOW), SPACE ECHO (HEADS, WOW), REVERSE, LO-FI (GRIT) |
| REV | ROOM, HALL, CATHEDRAL, PLATE, AMBIENT (DECAY, TONE, MIX), SPRING (DRIP), SHIMMER (SHIMMER), GATED (HOLD, TONE, MIX) |

**NAM** plays Neural Amp Modeler networks: 4 built-in models (TWIN, AC15, JCM900, MARK IV). GAIN sets the level into the network (±12 dB); BASS, MID and TREBLE are an EQ after it. The built-in models have no cabinet: keep a CAB after the AMP. The network's memory is taken from the delay's, so with NAM chosen the delay is at most about 0.3 s, while TIME still shows the longer figure. NAM adds 1.5 ms of latency, except in a preset with parallel paths. So does a modelled amp, Cab, Delay or Reverb after an octave or a synth, or at the end of a chain that is too much for one core, such as a high-gain amp with a drive before it and Cab, Delay and Reverb after it (the second core runs them). Once a preset has it, it keeps it until the next preset. Changing the model stops the sound for a moment.

**Your own captures:** 19 slots, U1 to U19 while empty. U12 to U19 are at the places in MODEL of the eight models that were built in up to 0.27.0 (SUPER 59, SHIRL CL, SHIRLEY, JCM2000, JVM OD2, PRO MOD, 5150 and 6505 RED), so no saved preset or MIDI value moves; the editor has those eight as files. A slot from U12 on that holds other data on your pedal is left alone and cannot be used. The web editor loads them from .nam files (A2 format, 48 or 44.1 kHz), sets their level like the built-in ones and fits a 48 kHz capture to the pedal's 44.1 kHz. They cost the same as the built-in models. A capture with a cabinet in it wants CAB off. See the [manual](MANUAL.md).

**FROZEN** is an amp the web editor's **Freeze** makes: one amp fitted to the Valve, boost, drive, EQ and amp together, for less DSP. It belongs to the patch and takes no capture slot. GAIN at 0 dB, and BASS, MID and TREBLE at 50, are the sound as it was frozen; GAIN is the level going in, as the guitar's volume. See the [manual](MANUAL.md).

**USER IR** plays a cabinet impulse response of your own: 21 slots, filled from WAV files in the web editor (U1 to U21 while empty). The first 512 samples at 44.1 kHz (11.6 ms) are used, with no added latency. LOW CUT is off at 0, then 20 to 400 Hz; HIGH CUT is off at 0, then 20 kHz down to 2 kHz; LEVEL is ±12 dB. The pedal matches the loudness of every IR to the modelled cabinets (measured with 101 IRs behind the amps: within about 0.6 dB). An empty slot passes the sound. Another slot stops the sound for a moment. Beside NAM, its memory comes out of the delay: at most about 0.2 s then, or 0.1 s with SHIMMER too. See the [manual](MANUAL.md).

**Not brought back:** delay and reverb tails that ring on after a preset change.

**Changes from the original:** AMP and CAB settings glide over 23 ms, because a footswitch can now move a setting from end to end at once. At rest the sound is the same.

**Processor load** of these blocks, each alone at 360 MHz, measured on a BlackBox: KLON, M77 OD, SWEDE HM-2, RODENT and MUFF 9 to 12 %, TWIN 15, JCM900 B 21, AC15 TB and SHIRLEY 24, JCM900 A 26, the other modelled amps 28 to 29, NAM 43, the cabs 5 to 6 (USER IR 8), the delays 3 to 5, the reverbs 8 to 12. Their settings hardly change it.

### AMP — 8 amps, fitted to captures of the real ones (GAIN, BASS, MID, TREBLE, PRESENCE)
Each amp is fitted by computer to a capture of the real amp . With the knobs at noon it sounds like the capture.

| Type | Style | Reference |
|---|---|---|
| TWIN | American clean | Fender Twin Reverb |
| AC15 TB | chime | Vox AC15 Top Boost |
| JCM900 A | British crunch | Marshall JCM900, channel A (called JCM900 before 0.27.0) |
| JCM2000 | British lead | Marshall JCM2000 DSL |
| MARK IV | American lead | Mesa Boogie Mark IV |
| SHIRLEY | boutique crunch | Friedman Dirty Shirley |
| PRO MOD | modern rock | Splawn Pro Mod |
| 5150 | high gain | Peavey 5150 |

Each amp = 1 to 4 preamp stages (gain, asymmetry, RC filters per stage) oversampled ×4, input filter (tightness),
a "bright" cap that fades as the gain goes up, a tone stack, presence, resonance, power-stage saturation and supply
sag (asymmetric triode curve, bias shift that follows your playing, sag that reaches the preamp too). All 8 amps are
level-matched (±0.1 dB).

**JCM900 B** (0.27.0, GAIN, BASS, MID, TREBLE, PRESENCE) is not fitted to a capture. It is the lead channel of the JCM900 Dual Reverb 4500, worked out
from the part values on Marshall's drawings (CD0189 issue 2): V1a with its cathode capacitor, the GAIN pot on both sides of the op-amp, the two clipping
LEDs, V1b, the tone controls as the circuit has them (so BASS, MID and TREBLE affect each other), PRESENCE, and both halves of V2. The drawings leave some
things open: the master volume is fixed, and the power amp is a soft limiter. It adds 1 dB in loudness for 24 dB more guitar at GAIN 50,
where JCM900 A adds 11. At GAIN 0 it is quiet in drive but not silent, as the real pot would be.

**CAB:** speaker resonance, presence dips and peaks taken from the makers' curves (the V30 from 8 measured amp / amp + cab pairs). MIC moves the microphone from the edge (dark) to the centre (bright). A detail layer adds the cone's breakup resonances, the comb filtering of an off-axis mic and the rear wave of the open-back cabinets.

### Overload (v75)

The pedal watches how much of each audio block's time the effects take. When it stays over 85 % for four blocks in a row it **switches off the heaviest block** (a short fade, nothing in the preset changes), then waits a moment and, if it is still over, the next heaviest, up to three. Only when that is not enough, or there is nothing left to switch off, does it do what it always did: pass the dry guitar through (BYPASS). The screen reads **SHED 71%** instead of DSP while a block is off for the load, and the web editor hatches its tile and offers **Bring back**. From PLAY, press **FX + PUSH** together when SHED is shown. From Global → Diagnostics, press PUSH. Recovery retries the paused effects. The safeguard can shed them again if the patch is still too heavy. The pedal automatically retries a block after about two seconds with enough spare capacity. If it overloads again within ten seconds, use Bring back or change preset. Every preset change starts clean. The gate is never switched off. The web editor also warns before you switch on a block or pick a type that its estimate says will not fit (see [Web editor](#web-editor)). The level stays: while a block plays, the pedal measures how much louder or quieter it makes the sound, and that gain stands in for it when it is switched off. The safety bypass likewise plays the guitar at the preset's loudness. BYPASS as you press it, and a block you switch off yourself, stay as they were. A block alone on a parallel path still silences that path.

## Factory presets and your own sounds
The factory presets are level-balanced to the dry guitar. Each preset’s **Patch volume** (Patch Settings,
-15..+15 dB) is set so that the mean loudness over the five bundled guitar loops (ITU-R BS.1770) is within 0.4 dB of the dry guitar (TREBLE BOOST is meant to be about 4 dB louder) (`tools/levels/preset_levels.py`; `tests/engine/factory_test.c` keeps it
within 0.5 dB and the peaks under -3 dBFS). The estimated processor share of every preset is under 55 % (the editor's `docs/pxcost.js`).

| Group | Slots |
|---|---|
| Clean, boost, amp and dynamics | 01 CLEAN COMP (SQUASH), 02 AC15 CHIME (STUDIO, AC15, 2x12 BLUE, ROOM), 03 TREBLE BOOST (RANGEMASTER), 04 SURF TWIN (STUDIO, TWIN, 1x12 US OPEN, BIAS TREMOLO, SPRING), 05 SHIMMER SWELL (SLOW SWELL, TAPE EP-3, SHIMMER) |
| Drive and fuzz | 06 FUZZ FACE, 07 METAL RHYTHM (Noise Suppressor, TS9, 5150, 4x12 V30), 08 POLY FUZZ (POLY OCT FUZZ) |
| Wah and talk box | 09 ENV WAH (with SQUASH), 10 TALK BOX (with SQUASH), 11 FUZZ + WAH |
| Modulation, bass and acoustic | 12 80S CLEAN (SQUASH, DIMENSION, DIGITAL, PLATE), 13 JET FLANGER, 14 PHASE 90, 15 UNI-VIBE, 16 BASS GUITAR (BASS SIM, STUDIO), 17 ACOUSTIC ROOM (ACOUSTIC SIM, STUDIO, ROOM) |
| Pitch | 18 SMART THIRDS (SMART HARMONY in C major, TS9, ANALOG BBD: set KEY and SCALE to your song), 19 WHAMMY +12, 20 -1 STEP (PITCH SHIFT −2) |
| Synths | 21 MONO LEAD (MONO SYNTH), 22 JAZZ ORGAN (HAMMOND + ROTARY), 23 CHOIR HALL (CHOIR, HALL), 24 SYNTH BASS (MONO SYNTH) |
| Special effects | 25 SLICER ECHO (SLICER, DUAL TAP, AMBIENT), 26 FEEDBACK LEAD (Noise Suppressor, FEEDBACK, SHIRLEY, 4x12 GREEN, DIGITAL) |
| Parallel paths | 27 PAD + CLEAN, 28 CLEAN + MUFF (the clean guitar beside MUFF), 29 GUITAR + OCT |
| Amp captures | 30 NAM CLEAN (NAM TWIN, 1x12 US OPEN, HALL), 31 NAM LEAD (NAM MARK IV, 4x12 V30, DIGITAL) |
| Initially blank | 32–52 (INIT 32 to INIT 52, gate only, LEVEL 0 dB) |

Six slots changed in 0.28.0: 02, 07, 17, 23, 25 and 28 were STUDIO CLEAN, SILICON FUZZ, ROTARY, STRING PAD, SLICER and PARALLEL FUZZ. Seven slots changed in 0.21.0: 04, 05, 10, 12, 16, 18 and 26 were EP PUSH, SLOW SWELL, LFO WAH, CE CHORUS, SURF TREM, POLY OCTAVES and NOISY ROOM.

Presets you have saved are not touched: this is only what an unsaved slot plays and what **restore** gives back. The settings are a first set by ear-less measurement (the loudness and the processor share are
measured; the voicing is not yet judged on a pedal).

**Levels (v36)**: every block type, with its knobs at noon, keeps the loudness when switched on (`engine/px_trim.h`); each preset has its own **Patch volume** to balance your sounds. The amps, NAM and the cabs behind them are matched too since 0.22.0 (the amps came in 11 to 16 dB louder than the guitar before,
NAM 8 to 12). They are matched at GAIN 50 with the bundled loops: GAIN 20 to 80 stays within about 2 dB, and one NAM model differs from another by up to about 2 dB. A high-gain amp compresses, so with a quiet guitar or soft
playing it still comes out louder than the guitar alone (about 7 to 8 dB with the guitar 8 dB down). Presets saved on an older version with an amp or a cab on get the difference added to their Patch volume, in every scene, by the web installer
and by the editor's import, up to its +15 dB limit (not with the Leveller on: it sets the loudness, and learns sounds with an amp or a cab again); an update with the command-line flasher does not do this. With parallel paths the whole preset is raised, so check the balance of Path A and Path B. The output ends in a soft
limiter (transparent up to -2 dBFS) instead of a hard clip.

## Controls
| Control | Action |
|---|---|
| KNOB (PARA) | PLAY: pick the block · EDIT page: pick the line, in the order drawn (ON at the top, the model, the settings) · editing: change the value (turn fast = steps of 5; a list such as NAM MODEL or USER IR moves one filled entry per click) |
| PUSH (knob) | PLAY → open the block's EDIT page at once · model/setting line → edit · ON/OFF → toggle · editing → confirm |
| PUSH **double-click** (PLAY) | **MOVE** the selected block: knob = move it, PUSH = drop, HOME = put it back (the block's page shows for a moment between the clicks) |
| PUSH **long press (0.8 s)** | **SAVE**: store the current sound (see below) |
| HOME | Back to PLAY. On PLAY, opens the preset list. Hold for 0.7 s to open the tuner. Release and hold again for **GLOBAL**. |
| Right / left footswitch | next / previous preset (on a block's EDIT page it also goes back to PLAY, where the preset shows). Coming back to a preset you edited without saving gives the edit back (one edit is kept) |
| **Both footswitches** | **tuner** (the first one changes the preset at once, as always; the second within about 0.15 s changes it back and opens the tuner). Both again leave it |
| **HOME + CAB** | Cycles **PATCH → STOMP → SCENE** on a patch with scenes enabled. In PATCH, the footswitches change presets. In STOMP, each does what the patch assigns to it: an effect, Valve or bypass on / off, or [any setting](#any-setting-on-a-footswitch). In SCENE, the left switch selects the previous scene and the right selects the next, wrapping round the scenes in use. The PLAY footer shows the assignments, for example `STOMP   L: VLV   R: BYP`. Saving a patch saves the mode with it, and loading the patch brings that mode back. Patches saved before v100 keep whatever mode the pedal is in. |
| Footswitch held + a block button (STOMP) | Assigns that footswitch. MOD, AMP, CAB, DLY and REV step through their own blocks. FX cycles through Valve, all fourteen blocks, BYPASS, momentary Whammy (WHM) and unassigned. Save the preset to keep its assignments. |
| BYPASS on a footswitch (STOMP) | the dry guitar, every block off (DSP off); the footer turns red (`BYPASSED`). Press again to come back. Leaving STOMP mode ends it. STOMP mode is kept in the flash with the next save |
| FX, MOD, AMP, CAB, DLY, REV | Select the button's block on PLAY; again: its next one, along the chain, Valve last. On an effect's page, the page of the next. As delivered FX has GATE, BOOST / PREAMP, DYNAMICS, SPECIAL FX, EQ and Valve, MOD has MOD, AMP has SYNTH and AMP, CAB has PITCH and CAB, DLY has DRIVE / FUZZ and DELAY, REV has FILTER and REVERB. The web editor's **Global → Pedal buttons** gives each block the button you want. |
| Hold one of them (0.5 s) | Open the page of its selected block |
| **HOME + PUSH** | **BYPASS**, in any footswitch mode; again to come back. In PATCH mode loading a patch ends it, too |
| **HOME + FX** | MIDI and USB audio settings |
| MASTER | output volume |

**Every menu on the pedal works the same way** (Valve, Patch, Scenes, Footswitches, MIDI and Global): turn PARA to move to a row and press it to
edit the row or open its page. While editing, turn to change the value, press to keep it, or press HOME to put the old value back.
Otherwise HOME goes back. Valve's first row switches on or off at the press, like ON on an effect's page.

To open **Scenes** from PLAY, press **HOME**, then **FX**, turn PARA to **Scenes** and press it.
In the web editor, enable **Scenes** on the Sound page to copy the current sound to A, B and C.
To play **momentary Whammy**, enable WHAMMY in PITCH and assign **WHM** to either footswitch in STOMP mode. In the editor, choose **Whammy (momentary)** under **Sound → Footswitches**. Set SHIFT to the interval you want underfoot, such as +12, and use GLIDE to set the speed in both directions. The press slides toward SHIFT, holding sustains that interval, and release glides back to unison. The assigned switch reserves its hold and double-tap actions for playing Whammy in STOMP mode. Saving keeps the SHIFT interval and assignment.

The A/B/C/D buttons recall scenes in any footswitch mode. Choose **Stomp** under **Footswitches** to keep the pedal
switches on their stomp assignments while you select scenes in the editor. Choose **Scene** there to use both pedal
switches for scene navigation.
On the pedal, turn the knob to select a row and press **PUSH** to edit or confirm it. To enter a name,
turn the knob to choose a character, press **PUSH** to advance, and tap **FX** to finish. **HOME** cancels
an edit or returns to Patch Settings. Hold **PUSH** to save the patch.
Set **Scene Count** to **2**, **3** or **4**. With 2, either scene footswitch toggles between A and B. The first time you choose 4,
D starts as the sound that is playing. If a scene you hide was active or the default, A takes its place. A hidden scene's sound and
name remain saved and become available again when you raise the count.
On MIDI, Control Change **116 to 119** select scenes **A to D**, one button of a foot controller for each ([MIDI](MIDI.md#scenes)).
The PLAY header shows the active scene or footswitch mode and the patch output level.
Each scene has its own block on/off states, settings, Valve and patch volume. Models and routing are shared.
Select a scene to edit it, and use **Copy scene to** to duplicate its sound settings. Set the default scene
and save the patch. A scene switch acts on press and skips the usual edit debounce. In SCENE mode the
footswitches' double tap and hold gestures work as in STOMP mode (v100); pressing both does not open the tuner, so use **Hold HOME**.

On **GLOBAL**, turn PARA to select **Output EQ**, **Input High-Pass**, **Hum Filter**, **Limiter**, **Leveller**, **Level Training**, **Synth Noise**,
**Tuner Lights**, **Button Lights**, or **Clock Speed**. Press PARA to edit, turn it to adjust, and press it again to confirm. The effects
apply live across presets. Output EQ opens a page of its own. Press HOME to go back from it, then press HOME on
the main Global page to save and go back to PLAY. Open **Diagnostics** from the bottom of the Global list.

On **VALVE**, press PARA on the first row to switch Valve on or off. **Drive** goes from 0 to +24 dB. The stage sits ahead of the
effects chain and can run with COMP.

**Level** adjusts the valve output from −12 to +12 dB in 0.5 dB steps. Level changes the gain after the valve stage. Set it to 0 dB for unity or raise it for a boost
at low Drive. Hold PARA to save the preset. Presets saved before
Level was added load at 0 dB. In the browser editor, switch **Valve** on in the Sound section, beside the block's settings. The Level slider appears on supported firmware.

**Screen**: each effect has one colour, the same on the pedal and in the web editor. PLAY shows the chain as ten tiles in
signal order, joined by a line: a filled tile is on, a dark one with coloured letters is off, the outlined one is selected.
Below them are the preset's number and name and the type of the selected effect. EDIT shows an effect's settings as rows, each
with its value and a bar. The page is filled with the effect's colour and has a red dot while the effect is on, and is dark
while it is off. The other pages (presets, save, tuner, patch, scenes, MIDI, Global) are pale, with the chosen row in black. Names are
stored in capitals and shown in sentence case.
`DSP xx%` (top left of PLAY, top right of EDIT) is the DSP load; `Vol` is the MASTER volume. The diagnostics page shows
which cores ran. **Overload guard**: the effects are bypassed until the next change, the page turns red and reads
`Overload: switch an effect off`, with the peak load in place of the DSP load.
Top right of PLAY: the **battery**, from the chip's own VBAT/4 channel (`USB` when the 5 V supply is there); the
diagnostics page shows the same reading in volts.

## MIDI over USB-C ([MIDI.md](MIDI.md))

For a boost while held, choose **Momentary** under **New switches** on the editor’s MIDI page and teach the boost block’s **On / off** control. The block follows the incoming CC (64–127 on, 0–63 off). **Toggle** flips it on each press.
**HOME + FX** together: the MIDI page (CHANNEL OMNI or 1 to 16, SEND, USB AUDIO, REAMP and its IN and OUT levels: [USB-AUDIO.md](USB-AUDIO.md)). Program Change 0 to 51 loads slot 1 to 52;
Control Change sets the sound; the pedal sends Program Change and Control Change for what you do on it.

| Block | On / off | Model | Setting 1 | 2 | 3 | 4 | 5 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| GATE | 20 | 52 | 33 | 34 | 35 | 36 | 37 |
| DYNAMICS | 21 | 53 | 39 | 40 | 41 | 42 | 43 |
| PITCH | 22 | 54 | 44 | 45 | 46 | 47 | 48 |
| SYNTH | 23 | 55 | 49 | 50 | 51 | 70 | 71 |
| SFX | 24 | 56 | 72 | 73 | 74 | 75 | 76 |
| EQ | 25 | 57 | 77 | 78 | 79 | 80 | 81 |
| MOD | 26 | 58 | 82 | 83 | 84 | 85 | 86 |
| DRIVE | 27 | 59 | 87 | 88 | 89 | 90 | 91 |
| FILTER | 28 | 60 | 92 | 93 | 94 | 95 | 96 |
| BST (BOOST / PREAMP) | 29 | 61 | 97 | 102 | 103 | 104 | 105 |

On / off: 64 and up is on. Settings 0 to 127 are 0 to 100. Model: the whole 0 to 127 range is divided between the block's models.
CC 7 is the MASTER volume. Details and the limits: [MIDI.md](MIDI.md).

## Saving your sounds (v25)

Slots 1–31 have factory sounds and 32–52 start blank. You can save to any slot. The editor checks a bank before offering to replace sounds. Each entry needs a unique slot number from 1 to 52. A factory entry resets that slot, including any saved edits. A single imported sound opens for audition before you save it.

- `Hold to save` on PLAY means the sound has been edited since the preset was loaded.
- **Long press on PUSH**: SAVE page. The knob picks the slot (1 to 52; the current preset is offered first; the
  screen shows the name of the sound that will be replaced), PUSH saves, HOME cancels.
- At the very end of the list: **RESTORE FACTORY** puts the current slot back to its factory preset (the footer reads
  `PUSH: RESTORE`; on a slot that already holds its factory sound, PUSH does nothing).
- A sound saved to another slot keeps its name: rename it in the web editor.
- The pedal starts on the slot saved last.
- Sounds are kept in flash (0xC0000–0xCA000, two copies): a power cut during a save leaves the previous version,
  never a damaged slot. They **survive YAFX updates** (the update loader only writes the app area). The sound
  is muted for about 0.1 s while saving. The block order is saved too. Sounds saved with v25–v28 are converted at
  the first start of v29 (the SYN block off, the default order).

## Tuner
Both footswitches, or a long press on HOME. The output is muted while the tuner is open (v36). The note, how far off it
is in cents, and an amber arrow on the side of the note that points toward in tune. Any switch leaves it.

v75: it reads from **25 Hz to 1.5 kHz** (a 5-string bass's low B is 31 Hz; it used to stop at 61 Hz) and is steadied: the median of the last five readings, a note change shown at once,
the in-tune state from 4 cents until 7 so it does not flicker at the edge. The reading is the same McLeod pitch detector as Mono Synth and Smart Harmony, using a longer 76 ms window on the input sampled at 11 kHz, then the fundamental's own frequency from how far its
phase turns between two windows, so a string's stretched upper partials do not pull it sharp (they did, by about 2 cents). On synthetic strings it is within 1.5 cents from B0 to E6 (tests/tunersim.c; not yet heard on a real
guitar). **The knob sets the reference A** (415 to 466 Hz, one hertz a detent; the editor's Global panel too; kept with the next save). Tuner lights: see "Global settings".

## Global settings

These settings apply across presets. Open **GLOBAL** from the tuner with another HOME hold and press HOME from the main list to save and exit. In the web editor, open **Global** in the header. Changes apply live and the editor saves them automatically.

| Setting | What it does |
|---|---|
| Input high-pass | off, or 20 to 140 Hz: cuts a steady low rumble before every effect (25 Hz and below for bass, about 80 Hz for a guitar on a loud stage) |
| Hum filter | off, 50 HZ, 60 HZ or AUTO: three narrow notches on the mains frequency and its next two harmonics, before every effect. AUTO listens for which mains it is. It was the HUM control of NOISE SUPPRESSOR and TIGHT GATE; presets that used it keep their other settings, so switch it on here once |
| Output EQ | five bands, 80 Hz shelf, 250 Hz, 1 kHz, 3.5 kHz, 9 kHz shelf, each -12 to +12 dB |
| Limiter | off, **TRAINED** (the ceiling follows how you play, see "Level training"), or a fixed ceiling from -0.5 to -12 dB on the output |
| Leveller (v107) | off, or a target of 0, +3, +6, +9 or +12 dB over your guitar alone. See below. |
| Level training | START or RETRAIN: the pedal listens to you play loud, then normally |
| Synth noise | LEARN, or the level it has learned (for example -54 DB): MONO SYNTH ignores the guitar's own noise. See "Synth noise" |
| Tuner reference A | 415 to 466 Hz (also the knob on the tuner page) |
| Tuner lights | BLINK (HOME blinks, as before), NEEDLE (one of the seven button lights moves from HOME to CAB with the cents; the three in the middle are steady when in tune), STROBE (one light chases toward the side the note is out to, faster the further out) |
| Button lights | turn the lights off while you play. The tuner still uses its chosen lights mode. The editor labels this setting **Lights off**. |
| Clock speed | 396 MHZ (as delivered on a BlackBox) or 360 MHZ (as delivered on a Pocket X, where 396 has not been tested), from the next start; the page says what it runs at now. 396 costs every effect about a tenth less of the processor and changes nothing in the sound. After a crash at 396 the pedal starts at 360 and saves that. If only the second core fails, it goes to 360 at once and saves it when you open the tuner or save something. |

The defaults change nothing in the sound. Older stores read as the defaults (v99: the TAILS setting went with the delay and reverb).

### Leveller (v107)

The leveller evens out presets and scenes without taking away the level changes you make on purpose.

- It measures each sound once, while you play near your normal level, and remembers it. When you come back to a preset, a scene or a stomp setting it has heard, the level is right at once. It measures again only when the sound itself is new or edited. It remembers 104 sounds; after that a new one takes the place of an old one. What it has learned is written to the pedal with the next save (a preset, or the Global page with a change), because writing interrupts the sound for a moment; if you switch off before that, it learns those sounds again.
- It needs the [level training](#level-training) first, and the pedal asks for it when you switch the leveller on. **AUTO is gone since 0.27.0:** it measured whatever you happened to play, so a high-gain amp ended up as much as 11 dB too quiet after soft playing. If you used AUTO and have trained the pedal, the leveller stays on; if not, it is off until you do.
- The setting is where everything lands: **0 dB** is as loud as your guitar alone, and **+6 dB** is 6 dB louder.
- The level controls after your last amp or drive stay yours, and so does the patch volume. That is each effect's **LEVEL** or **VOLUME** (the last drive's own too), the **GAIN** of EP BOOST, RANGE MASTER and BMBOOST, and ENHANCE's **LOUDER**; with no amp or drive on, all of them and **Valve Level**. So a drive with LEVEL +6 dB and no amp after it is 6 dB louder, and a solo scene with patch volume +3 dB is 3 dB louder.
- A level control **in front of** an amp or a drive makes it clip more, and the leveller keeps the loudness the same (since 0.27.0; before, it added the control's dB to the output). For a louder solo with a boost into an amp, raise the scene's patch volume. This holds for a clean amp too.
- Tone controls, drive, mix, EQ and type changes are what it corrects. Turning EQ bands up makes the sound brighter or fuller, not louder.
- Silence and quiet gaps are not measured. While a knob keeps moving (an expression pedal, for example), it doesn't correct; it measures again once the knob has stayed put for about half a second of playing.
- It corrects by up to ±18 dB. The limiter still comes after it.

### Level training

The trained leveller and the trained limiter need to know how you play. The first time you switch either one on, the pedal asks; after that, use **LEVEL TRAINING: RETRAIN** on the Global page or **Retrain** in the editor when you change guitar, pickups or the way you play.

1. **Play as loud as you can.** 4 seconds of playing. Only the time the guitar sounds counts, so pauses do not matter.
2. **Now play as you normally do.** 6 seconds of playing, after a short wait to read the screen.

Nothing in the sound changes while it listens. Step 1 has to be at least 3 dB louder than step 2, or it asks you to do it again. HOME (or **Cancel**) stops it: the old training stays, and a control that was waiting for its first training stays off. A new training makes the trained leveller measure its sounds again.

The trained **limiter** lets your normal playing through and holds the loudest playing 1 to 6 dB over it (a third of the distance between your normal and your loud). The ceiling follows the sound: a preset with more LEVEL, a higher patch volume or the leveller's target raises it by as much, so a lead boost stays a boost. Until a sound has been measured, the ceiling is the fixed -0.5 dB.

### Synth noise

For **MONO SYNTH** only. If hum or hiss from your guitar starts notes, or keeps one going after you stop, let the pedal learn that noise.

1. Turn the guitar's volume up, as you play, and set **Hum Filter** first if you use it.
2. Choose **SYNTH NOISE: LEARN** on the Global page and push PARA, or press **Learn** in the editor.
3. Mute all the strings with both hands for about 3 seconds.

If a string sounds, or the noise is too loud to tell from playing, it says **NOT QUIET ENOUGH**: push to try again. HOME (or **Cancel**) stops it and changes nothing.

A note then has to be 1.5 times as loud as the learned noise to start, and it ends when it has faded to 1.15 times the noise. So with loud noise a note ends a little sooner, and very soft notes may not start. The pedal compares your guitar as it comes in, so a compressor, a boost or a drive in front of MONO SYNTH does not bring the hum back. (With a Delay, a Reverb or FEEDBACK in front it compares the sound that reaches the synth, so that their tails still play it.) The guitar's sound and the other effects are not changed.

Learn again after you change guitar, pickups, Hum Filter or room. On the pedal, push once to switch it off and push again to learn; the editor has **Learn again** and **Off**.

## Any setting on a footswitch
On PLAY, tap **HOME → FX**, open **Footswitches**, then **LEFT** or **RIGHT**. In the web editor: **Sound → Footswitches**. In STOMP mode the press then controls:

| CONTROL | SETTING | CHANGE TO |
|---|---|---|
| any block | ON / OFF, or any setting of its type | the setting's other value |
| VALVE | ON / OFF, DRIVE, LEVEL | the other value |
| VOLUME | the patch volume | the other value |
| BYPASS, PATH A, PATH B | | |
| SCENE A, B, C, D (scenes on, those in use) | | |

- **LATCH**: a press switches, the next press switches back. On a scene, the next press returns to the scene before.
- **MOMENTARY**: switched while you hold it. It has no double tap or hold gesture.
- A setting, Valve or the patch volume is changed on top of the patch: its own value is not touched, so a save keeps it and the patch does not read as edited. The button lights and the tiles show what you hear.
- A latched switch goes off when you change that setting by hand, choose another type, another scene or another patch, or leave STOMP mode. A held one lets go when the tuner opens.
- A setting glides to the new value in 23 ms, as a turned knob does. A setting that picks something (a voice, a key) changes at once.
- One switch controls one setting. For several at once, use a scene.
- The assignment belongs to the patch. An earlier firmware shows such a switch as unassigned, and forgets it when it saves. Preset files and backups do not carry footswitch assignments.
- From MIDI, no assignment is needed: a controller that sends one value at the press and another at the release does the same with the [CC of the setting](MIDI.md).

## Footswitch gestures
On PLAY, tap **HOME → FX**, turn PARA to **Footswitches** and press it. Turn PARA to select a switch and gesture.
Press PUSH to edit, turn to choose an action and press again to apply. HOME cancels the current edit or goes back.
Hold PUSH to save the assignments with the patch. The same settings are under **Sound → Footswitches** in the web editor.

- **Double tap** defaults to **Next Patch** on either footswitch in Stomp and Scene modes. Choose an action or **Off** for a patch that needs different behavior. In Patch mode each press moves one patch in its usual direction.
- **Hold** defaults to Off. A configured hold takes back the initial press before its action runs. In Scene mode, a double tap returns to the scene that played before the first tap before running its action. Single presses still act immediately.
- A momentary footswitch in Stomp mode, Whammy included, uses its press and release: no double tap or hold.

Actions include toggling one of the blocks or Valve, bypass, tuner, next or previous patch, and cycling the footswitch mode.

## Web editor
- **What a type costs.** The type list shows each type's share of the processor, and marks the ones that **may not fit** beside the other blocks of the sound. You can still choose them. The line under the list gives the total against the 85 % limit. The shares are estimates, measured on a BlackBox with default settings (`docs/pxcost.js`). What the blocks use now is in the DSP panel at the top.
- **Type a value.** Click the number beside a slider, or press Enter on the slider, and type: `400 ms`, `0.4 s`, `1.5 kHz`, `-6`. The editor takes the nearest value the pedal has. Esc leaves it as it was.
- **Undo and redo.** The two arrows beside Compare, or Ctrl / ⌘ + Z and Ctrl / ⌘ + Shift + Z. The last 100 changes to the current sound, parallel paths included, also those made on the pedal or by MIDI. In a patch with scenes, undo goes to the scene where the change was made. Loading another preset, Revert, Import and switching scenes on or off start it anew.
- **What a setting does.** Each setting has a **?** beside its name. Point at it, reach it with Tab, or tap it, for a sentence on what the setting does. Esc, or a click elsewhere, closes it. The texts are in `docs/edhelp.js`.
- **Gate level.** On the gate's page a line under **Thresh** shows your guitar's level on the same scale, brighter while the gate is open. Stop the strings and set Thresh just above what is left. The line needs firmware with editor protocol 20.
- **Scene dots.** In a patch with scenes, a dot marks every block and setting that is not the same in all of them. Point at the dot beside a setting for its value in each scene.

## Stage view (v75)
The web editor's **Stage** button: a big second display for the pedalboard (put a phone or laptop beside it). The preset, the blocks that are on (tap one to switch it), the two footswitches with their assignment and
gestures (tap one as on the pedal), previous / next preset, a **tuner** (the pedal's own: it opens its tuner page, the output is muted, the editor draws the note and the needle), a screen lock (tap to lock, hold the padlock for
a second to unlock), and three looks (Color, AMOLED, Mono). The screen stays on where the browser allows it.

## Diagnostics

Open **GLOBAL** by holding HOME for the tuner, releasing it, and holding it again. Select **Diagnostics** at the bottom
of the list and press PARA. Turn PARA to switch diagnostic pages. Audio plays while they are open. When the load safeguard has paused blocks, PUSH retries them and keeps Diagnostics open. Green indicates normal
operation, amber indicates DSP load above 80%, and red indicates a late block or bypassed effects.

- **Page 1, the DSP:** the load as a bar with the safety bypass's limit marked (`GUARD 85%`)
  and the peak since the preset was set; which cores ran (`C1` the second core, `C0` the fallback on the main core, `BOTH`)
  and `PK`, the highest block load since boot; a line for each core, which reads `--` when it does not apply;
  `LATE` (blocks that ran late), `CLIP` (blocks at the soft clipper) and `BYPASS`; the four costliest blocks as bars, the
  heaviest in amber.
- **Page 2, input and power:** a meter for each input channel (`L -62 DB`, dB below full scale; with nothing plugged in,
  the pedal's own noise floor), with the last 3 dB marked as the clip zone; a marker that lights for 2 s when the output
  reaches the soft clipper, with the count; the battery as a cell with its volts and percent (`USB` on the 5 V supply);
  the raw battery readings (`C9`, `CH`).

## Audio input (v26–v28)
Like the official firmware: input and output in 24 bits (v26), and the guitar read from the left channel only (v28).
The right input channel only carries constant noise (−77 dB); before v28 it was mixed into the sound, and the
high-gain amps of that time turned it into a constant hiss, even with nothing plugged in.

## Checks run on the PC (with the pedal's own math library, `firmware/px_math.c`)

_Measured at v35 on the original amp, cabinet, delay and reverb chain. Those blocks no longer exist; the current checks are in `tests/run_tests.sh`._

- 2,443 configurations (every block × type × extreme settings, changed while playing; signal, silence, very loud
  signal): 0 NaN.
- 231 long runs (3 s plucked string + 8 s of silence, every model at full settings): nothing runs away; only the
  delays at FDBK 100 keep repeating (by design).
- Pitch shifters: 100 % of the energy on the target note (440 Hz, 110 Hz, −7 semitones) thanks to phase alignment
  at every crossfade (SOLA).
- Digital silence: no more denormal numbers (silence used to cost 25× more CPU on the PC).
- Memory: engine 247 KB in the 336 KB POOL area (v35: delay and reverb in 16 bits; v34: 332 KB).
- Preset saving (`tests/test_store.c`): power cut simulated at 1,286 points of a save → old version kept 578 times,
  new one 708 times, never a damaged slot; no write outside the preset area.
- CPU: v25 loaded the pedal too much (DOOM SLUDGE in BYP at 89 % on v26). v27 computes the cabinets and the amp
  differently (same sound, 0.5 dB on average): about −16 % on DOOM SLUDGE, −19 % on GROOVE METAL, i.e. +16 to +22 %
  over v24 (BYP guard at 85 %).

## USB update (v24)
Over USB the pedal shows up as a MIDI device named "YAFX" ("OpenPocket" before v113) (and, with the USB AUDIO setting on, a sound card: [USB-AUDIO.md](USB-AUDIO.md)). The installer page (`docs/install.html`, published
on GitHub Pages) recognises it, installs a new version or takes the pedal back to the official firmware. During an
update the screen shows `UPDATE` and the current step; if it fails, `FAILED -N`, then the pedal restarts on the
previous version (nothing is written before the pedal has checked the package).

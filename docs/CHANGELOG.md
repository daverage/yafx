# Yet Another FX changelog (OpenPocket fork)

Historical releases retain their original names and version numbers. YAFX is the new identity of the existing fork.

Every release, newest first. This file replaces the per-version WHATS-NEW files.

## YAFX 0.28.0

- **USER IR: your own cabinets.** The CAB block plays impulse responses you load from WAV files in the web editor: 21 slots, with LOW CUT, HIGH CUT and LEVEL. The pedal matches their loudness to the built-in cabinets. [How to load them](MANUAL.md)
- **19 slots for your own NAM captures,** up from 11. To make room, four models stay built in (TWIN, AC15, JCM900 and MARK IV). The other eight (SUPER 59, SHIRL CL, SHIRLEY, JCM2000, JVM OD2, PRO MOD, 5150 and 6505 RED) are files now, the same to the bit. **The web installer puts back the ones your presets use,** and the editor has them all under **Your captures**.
- **Some of the new slots may not be usable on your pedal.** U12 to U19 are in memory where the original firmware can keep data. YAFX never overwrites what it finds there. A model whose own slot is taken goes into a free one, and your presets are set to it.
- **NAM starts on TWIN** when you choose it. Before, it would start on the model in the middle of the list, which is a slot of yours now and may be empty.
- **Six new factory presets:** 02 AC15 CHIME, 07 METAL RHYTHM, 17 ACOUSTIC ROOM, 23 CHOIR HALL, 25 SLICER ECHO and 28 CLEAN + MUFF, in place of STUDIO CLEAN, SILICON FUZZ, ROTARY, STRING PAD, SLICER and PARALLEL FUZZ. Presets you have saved are not touched.
- **A read fault at power-on no longer hides your presets.** If the newest copy of the presets reads back wrong, the pedal now uses the copy before it. It started with an empty bank before.
- **Editor:** a late answer from the pedal could shift every effect name by one, and an import or a backup would then use the wrong effects. Fixed. Undo and redo cover the parallel paths, the move arrows stay inside a path, Freeze works offline after its first use, and the page names Bluetooth when you are connected over it.
- **Installer:** Resume asks which pedal you have (it could take a BlackBox for a Pocket X). A backup that could not be put back is kept until a new one has been read. The links to the editor and the notes show again after an update.
- **An update with the command-line flasher does not put models back:** open the editor afterwards. It names the presets that miss one and offers to put it back.
- **Not judged by ear yet:** the new presets were levelled by measurement. Not tested on a Pocket X. Back up your presets in the web editor before you update.

## YAFX 0.27.0

- **JCM900 B, a new amp:** the lead channel of the Marshall JCM900 Dual Reverb, worked out from the circuit drawings, not from a capture. The amp that was called JCM900 is now **JCM900 A**; presets and preset files that use it still load. [What the controls do](SOUNDS-AND-CONTROLS.md)
- **The Leveller leaves your boosts alone.** It counted a boost in front of an amp as extra loudness and turned the sound down, by up to 12 dB, although the amp had already compressed it. It now counts only the level controls from the last amp or drive on. A boost into an amp therefore adds drive but hardly any loudness, on a clean amp too: **for a louder solo, raise the scene's patch volume.**
- **The Leveller's AUTO is gone.** It followed whatever you happened to play and could be 11 dB out. The Leveller now needs the level training. If yours was on AUTO, it uses your training, or is off until you do one.
- **High-gain amps no longer cut out** as notes die away. An offset inside the amp could hold its power stage shut. This changes the sound of the amps modelled on captures slightly; their loudness is as before.
- **Effects switch on and off cleanly:** no small step at the end of the fade, no old sound when you switch one on again, and no click from the pitch effects.
- **ACOUSTIC SIM** no longer goes quiet for several seconds after you turn the guitar down. **JCM900 A** is less harsh at high GAIN.
- **SYNTH NOISE** also works with a strong boost or drive in front of MONO SYNTH.
- **Fuzz presets start with TONE at 50.** FUZZ FACE and POLY OCT FUZZ in the factory presets still had an older, brighter TONE. Presets you have saved are not changed.
- **Presets saved before 0.26.0:** the installer and the editor's import now move the LEVEL of the effects matched in 0.26.0 with the Leveller on too, and in every scene of a preset that used CONTINUUM.
- **MIDI:** AMP has 10 models now. If a controller chooses an amp by Control Change, set it again. [MIDI guide](MIDI.md)
- The editor's load figures were measured again on a BlackBox.
- **Tested on a real BlackBox** for load and dropouts, not on a Pocket X. The new amp and the Leveller have not been judged by ear yet. Back up your presets in the web editor before you update.

## YAFX 0.26.0

- **Seven effects now match the guitar's loudness.** Every effect type was measured on the five bundled loops, and these were corrected: **SWEDE HM-2** (3.9 dB louder), **M77 OD** (1.7 louder), **KLON** (1.9 quieter), **MUFF** (2.0 quieter) and **ACOUSTIC SIM** (2.1 quieter).
- **The voices of ENSEMBLE and the vowels of CHOIR match each other.** Bagpipes are 6.1 dB quieter, Brass 1.4 quieter and Mixture 1.2 louder; Strings and Pipe are as they were. CHOIR goes from OO to EE without getting louder: OO is 4.2 dB louder, EE 2.4 quieter, AH as it was.
- **Your saved presets keep their sound.** The web installer, and the editor's import of an older file, move the **LEVEL** of these effects the other way, in every scene, and list what changed. A drive then still pushes the amp behind it as before. A LEVEL that reaches 100 is marked: check its loudness. **With the Leveller on they leave LEVEL alone,** and the Leveller measures those sounds again, once, as you play them.
- **Not converted:** a value that a footswitch or a MIDI controller sets for one of these LEVELs, and a KLON, M77 OD, SWEDE HM-2 or MUFF brought back by **Unfreeze** from an amp frozen before this version. **An update with the command-line flasher converts nothing:** make a backup in the editor first and import it afterwards.
- Every other effect, and every factory preset, sounds bit for bit as in 0.25.0.
- **Not tested on a real pedal yet:** the levels were measured on a computer, and nobody has judged them by ear. Back up your presets in the web editor before you update.

## YAFX 0.25.0

- **SYNTH NOISE: MONO SYNTH ignores your guitar's own hum.** Loud single-coil hum could start notes on MONO SYNTH, or hold one after you had stopped. On the pedal's GLOBAL page (**SYNTH NOISE: LEARN**) or in the editor's Global settings, mute the strings and let the pedal listen for about 3 seconds. MONO SYNTH then starts a note only above that noise. Your guitar's sound is not touched, and no other effect uses it. In computer tests with steady hum at -54 dB, false notes went from sounding all the time to none; played notes ended 3 to 30 % sooner over that hum. It is off until you use it, and the sound is then bit for bit that of 0.24.0. [How to use it](SOUNDS-AND-CONTROLS.md#synth-noise)
- **Momentary footswitches in MIDI Learn.** The web editor can set a learned MIDI switch to work only while you hold it. [MIDI guide](MIDI.md)
- **The two Royal Blood preset files** in `docs/presets` use the JCM900 amp and a 4x12 T75 cab in place of CONTINUUM.
- The editor protocol is 30.
- **Not tested on a real pedal yet:** SYNTH NOISE was tested on a computer and a simulated pedal only, and nobody has judged it by ear. Back up your presets in the web editor before you update.

## YAFX 0.24.0

- **A fourth scene.** Scene Count now goes from 2 to 4, on the pedal and in the editor. A new scene D starts as the sound that is playing. Patches you have stay as they are.
- **A MIDI button for each scene.** Control Change 116, 117, 118 and 119 select scene A, B, C and D, so a foot controller with four buttons can have a scene on each. [How to set the buttons](MIDI.md#scenes)
- **Going back to an older version:** 0.23.0 and earlier read the presets, but a patch with four scenes opens with three. If D was its default, D's sound becomes C's. Saving a patch with a fourth scene also overwrites a preset area of the official firmware, which matters only if you go back to that firmware.
- The effects sound as in 0.23.0. The editor protocol is 29.
- **Not tested on a real pedal yet:** the new scene, its storage and the MIDI numbers were tested on a simulated pedal only. Back up your presets in the web editor before you update.

## YAFX 0.23.0

0.22.0 was never published: its level-matched amps and cabs are part of this release.

- **Freeze: a drive and its amp as one.** The web editor can turn the amp, with the Valve, boost, drive and EQ right in front of it, into one fitted amp that takes less of the processor. It works for NAM amps too, and still cleans up with the guitar's volume. The fit runs in your browser and takes a couple of minutes on a fast computer; you compare it with the original before you keep it, and **Unfreeze** brings the original back. Over 21 chains measured on a BlackBox the mean load fell from 45.9 to 36.1 %, with the tone 0.64 dB off on average. A frozen amp belongs to its preset and is saved, copied, exported and backed up with it; the pedal holds 60. Parallel paths cannot be frozen, and a Fuzz Face stays live. [How to use it](MANUAL.md#amp-amp)
- **Four new drives**, ported from open-source projects: **RODENT** (RAT style; silicon, LED or germanium diodes), **MUFF** (Big Muff style; Triangle, Ram's Head and Russian), **BRIT CRUNCH** (Marshall style crunch in a box) and **MONARCH** (King of Tone style; boost, overdrive or distortion). Measured on a BlackBox they take 11, 13, 16 and 19 % load. Thanks to accraze, Jatin Chowdhury (BYOD), Victor Costa (Timbrex) and tehguitarist (Monarch of Tone): see [NOTICE.md](https://github.com/daverage/yafx/blob/main/NOTICE.md).
- **New FOOT WAH** in the Filter block: a wah for a momentary footswitch. Press and it sweeps up to the toe, let go and it sweeps back and switches itself off. GLIDE sets the time of the sweep, AUTO OFF how long it waits. It takes about 2 % load. [Setting it up](MANUAL.md#5-footswitches)
- **Parallel paths no longer cost extra.** Switching paths on used to bring the amp, cab, delay and reverb back to the first core, before you had put anything on path B. They now stay on the second core, and NAM keeps its split over both. Load on a BlackBox with paths off / on: TS9 + 5150 + Cab + Delay + Reverb 41 / 41 % (on was 55), Poly Octave + 5150 + Cab 40 / 40 (79), NAM + Cab + Delay + Reverb 51 / 51 (69). **Presets with paths and a heavy chain or NAM now have the same 1.5 ms of added latency as without paths.**
- **Amps and cabs keep the guitar's loudness.** Switching on an amp came in 11 to 16 dB louder than the guitar, and NAM 8 to 12 dB. Every amp at GAIN 50 now averages level with the dry guitar over the bundled loops, and an amp with a cab stays within about 0.8 dB. NAM models differ from each other by up to about 2 dB. A high-gain amp compresses, so with soft playing it still comes out louder than the guitar alone.
- **Your saved presets are matched to it.** The web installer, and the editor's import of an older file, raise the patch volume of presets that have an amp or a cab on, in every scene, and list what changed. **With the Leveller on they leave the volume alone,** because the Leveller sets the loudness itself; it measures sounds with an amp or a cab again, once, as you play them. A preset that reaches the +15 dB limit is marked: check its loudness. With parallel paths the whole preset is raised: check the balance of Path A and Path B. **An update with the command-line flasher does not do this:** make a backup in the editor first and import it afterwards.
- The factory presets SURF TWIN, FEEDBACK LEAD, NAM CLEAN and NAM LEAD were levelled again for it.
- **NOISE GATE no longer crackles** as a low note dies away: it closes 3 dB under THRESH instead of 1, and holds for 50 ms. Presets that use it may close slightly later.
- **A setting changed by a footswitch shows on screen.** The effect's page, its tile, Valve and the patch volume show the value the switch has set, on the pedal and in the web editor. Change it by hand and it goes on from there.
- Fixed in the web editor: sliders whose filled part did not match their value.
- The web editor's load estimate follows frozen amps, parallel paths and the Leveller.
- **MIDI: the model numbers of the Drive and Filter blocks have moved**, because both have new models. If a controller chooses a drive or a filter model by Control Change, set it again from the [MIDI guide](MIDI.md).
- Apart from the amps, the cabs and NOISE GATE, the effects you had sound bit for bit the same. The editor protocol is 28.
- **Licence:** BRIT CRUNCH and MONARCH are AGPL-3.0, the rest of YAFX is GPL-3.0 with the parts named in NOTICE.md. A firmware built with them carries both licences.
- Tested on one BlackBox. **Not tested on a Pocket X.**

## YAFX 0.21.0

- **Seven new factory presets:** 04 SURF TWIN, 05 SHIMMER SWELL, 10 TALK BOX, 12 80S CLEAN, 16 BASS GUITAR, 18 SMART THIRDS and 26 FEEDBACK LEAD. They take the places of EP PUSH, SLOW SWELL, LFO WAH, CE CHORUS, SURF TREM, POLY OCTAVES and NOISY ROOM. A slot you have saved to keeps your preset.
- **FUZZ FACE is a new, lighter model**, fitted to the solved circuit it replaces and chosen by ear. The controls are the same, and it still cleans up with the guitar's volume. **Your presets that use it will sound slightly different:** on guitar the loudness is within 0.9 dB of the old one and the tone usually within 1 dB (at worst 3.3 dB in one band, silicon at FUZZ 100). Alone it adds 6.5 % load on a BlackBox at 360 MHz. PARALLEL FUZZ was levelled again for it.
- **Heavy amp chains use both cores.** Without an octave or a synth, a chain whose blocks are heavy enough together now runs its end, from the AMP on, on the second core. Measured on a BlackBox at 360 MHz: TS9 + 5150 + Cab + Delay + HALL 44 % load, where the blocks add up to 59. **This adds 1.5 ms of latency to those presets.** Lighter ones stay as they were.
- **An effect switched off for overload leaves its level behind.** The preset keeps about the loudness it had, instead of dropping when a boost, a drive or an amp goes. Three overloaded chains on a BlackBox stayed within about 2 dB. The safety BYPASS plays at the preset's loudness too.
- **Fixed:** a delay before a drive, with a reverb at the end of the chain, shared a buffer with it and could run on both cores at once in presets with an octave or a synth.
- The audio engine is built with a newer compiler. In a comparison with the old one on a BlackBox, before the last of its tuning, the ten heaviest of 37 presets took 3.5 % less load (38.9 to 37.5 points) and all 37 took 1.7 % less on average. The effects' output is bit for bit the same with either compiler.
- **The editor's load estimate is right for presets with an amp.** It follows how the pedal shares the work: on newly measured chains with an amp it is off by 1.1 points on average and 12 at most (it was 8 and 39). The "may not fit" warning starts at 74 %; of 232 chains measured on a BlackBox it warns on all 8 that lost a block, and on 11 of the 224 that did not.
- The load shown beside each effect was measured again. It cannot be compared directly with 0.20.0's, as the empty preset it is counted from read differently.
- 24 new demos on the Sounds page: amps, NAM, drives, delays, reverbs and the new presets.
- The fonts are stored packed, which frees 85 KB of flash. The screens are the same, pixel for pixel.
- Tested on one BlackBox. **Not tested on a Pocket X.** Controls, MIDI, stored presets and the editor protocol (27) are unchanged.

## YAFX 0.20.0

- **Amps, cabs, delay and reverb are back**, from the original firmware: 8 amps and NAM with 12 models, 7 cabs, 8 delays, 8 reverbs, and the drives TS9, KLON, M77 OD and SWEDE HM-2. They are four new blocks, so there are 14; every existing effect sounds bit for bit the same.
- They share the buttons that carry their names: AMP has Synth and Amp, CAB has Pitch and Cab, DLY has Drive and Delay, REV has Filter and Reverb.
- **Gone: the PA output** (Global → PA output). Use the Cab and Reverb blocks.
- **The installer keeps your pedal as you had it.** Before an update it saves your presets, their footswitches and modes, the global settings, the level training and USB AUDIO to a backup file. After it, it converts what the new version needs and puts everything back, then reads it again to check. It also works from 0.19.x, whose presets the new version keeps in another place. The MIDI channel cannot be read from the pedal: if you changed it, set it again. If the backup cannot be read, nothing is installed the first time you press Install. (An update with the command-line flasher does not do this.)
- Not every combination fits the processor, and the editor marks what may not. Its figures for the new blocks were measured on a BlackBox: drives 10 to 11 %, amps 16 to 34, NAM 45 (55 with parallel paths), cabs 5 to 6, delays 3 to 5, reverbs 9 to 13, each alone. With NAM chosen the delay is at most about 0.3 s.
- **CONTINUUM is gone from DRIVE / FUZZ**, to make room: the AMP block has the amps it was made of (AC15 TB, JCM900, 5150). A preset that used it keeps everything else, with its drive off: choose an AMP. A backup file that has it still imports, and says which presets.
- **NAM can be combined with a synth or an octave.** The network is shared between the two cores by layers. This adds 1.5 ms of latency in presets that use NAM, except those with parallel paths. The sound is the same, bit for bit.
- Measured on a BlackBox with a guitar playing, settings at half: NAM + Cab 49 % load, Mono Synth + NAM + Cab 61, Ensemble + NAM + Cab 69, Poly Octave or POG Octave HQ + NAM + Cab 78. **Still too much:** Poly Octave or POG Octave HQ with NAM, Cab and a Delay, with or without a reverb. The pedal switches off a block there.
- **An octave or a synth with a modelled amp, Cab, Delay and Reverb fits.** The blocks at the end of the chain (AMP, CAB, DLY, REV, MOD, EQ) run on the second core. Measured on a BlackBox, settings at half: Poly Octave or POG Octave HQ + 5150 + Cab + Delay + HALL 56 % load, with a chorus and SHIMMER 59, with TWIN 48; Mono Synth + 5150 + Cab + Delay + HALL 52, Ensemble 65. It adds 1.5 ms of latency to those presets. The sound is the same, bit for bit, and switching the octave or a block on and off makes no step.
- **Load your own NAM captures.** The pedal has 11 slots for them, kept through updates. In the web editor, choose NAM in the AMP block and add your .nam files (A2 format) under Your captures. A capture made at 48 kHz is fitted to the pedal's 44.1 kHz: on two real ones the difference from the original fell from 6 and 16 % to under 0.05 %. You can also play it as it was made, to compare.
- Two new factory presets show NAM: 30 NAM CLEAN and 31 NAM LEAD.
- **On a BlackBox the processor runs at 396 MHz instead of 360**, so every effect costs about a tenth less: Poly Octave + NAM + Cab + Delay now fits (76 % load). Global → Clock speed puts it back to 360 from the next start. If the pedal crashes at 396, it restarts at 360 and stays there until you choose 396 again; if the second core fails, it slows down at once. Tested for 40 minutes on one BlackBox, with nothing going wrong. **A Pocket X stays at 360 MHz**, as 396 has not been tested on one; you can choose 396 in the same place.
- **No more crash about two seconds after an overload.** When a preset was far too heavy, the pedal gave up its second core and then tried to start it again while playing, which could crash it. The second core now stays off until you switch the pedal off and on.
- Not brought back: your own cab impulse responses, tails after a preset change, and MIDI CC numbers for Delay and Reverb (none are free). AMP and CAB have theirs.
- **The buttons have one rule.** FX, MOD, AMP, CAB, DLY and REV: press to select the button's block, press again for its next one, hold to edit it. HOME goes back to PLAY, and from PLAY to the patch list; hold it for the tuner, again for Global.
- **Choose which blocks each button has**, in the web editor: Global → Pedal buttons. Several blocks can share a button. As delivered they are where they were.
- **Moved:** MIDI is HOME + FX together (it was hold FX). The footswitch mode is HOME + CAB (it was hold CAB). Patch settings are HOME, then FX, and no longer follow Valve on the FX button. A second press of a block button no longer switches the block on or off: use a footswitch or the block's page.
- **New: HOME + PUSH is BYPASS**, in any footswitch mode.
- **A footswitch can control any setting.** In STOMP mode each footswitch can switch any block, any setting of any block, Valve (on / off, Drive, Level), the patch volume, a path, BYPASS or a scene. LATCH changes it at a press and back at the next; MOMENTARY changes it while the switch is held. Set it on the pedal (Patch settings → Footswitches → LEFT or RIGHT) or in the web editor (Sound → Footswitches).
- The switch plays on top of the preset: the saved value stays, and playing it does not mark the preset as edited.
- Existing presets keep their assignments, the momentary Whammy and Feedback included. An earlier firmware shows the new kind as unassigned.
- Fixed: these settings jumped with a click when moved a long way at once and now glide as the others do: ACOUSTIC DRIVE's DRIVE, ENSEMBLE and CHOIR LEVEL, Smart Harmony MIX. Smart Harmony's INTERVAL no longer clicks when it goes from above the note to below it. A sound at rest is bit for bit the same.
- On a phone the web editor shows five blocks in a row, so their names fit and a tap opens a block instead of switching it.
- Fixed: after a save, the web editor's preset list could show presets under the wrong numbers, when the pedal answered late. The presets on the pedal were not moved by this.
- Editor protocol 27 ([a footswitch with any setting](EDITOR-PROTOCOL.md#any-setting-on-a-footswitch-protocol-25)).

## YAFX 0.19.15

- **Lower load on the heaviest effects.** Mean load measured on a BlackBox with a guitar playing, against 0.19.14: Mono Synth FLUTE 31.5 to 25.3 %, its other voices about 2 points less, POG OCTAVE HQ 39.9 to 36.2 %, POLY OCTAVE 37.4 to 34.2 %, Smart Harmony 25.9 to 23.0 %. Peak load is level or lower, but for single runs of Mono Synth PULSE and Feedback that read one 5-point step higher.
- POLY OCTAVE and POG OCTAVE HQ sound exactly as before: the same sums, with each band's history side by side in memory.
- The note tracker of Mono Synth, Smart Harmony and Feedback now compares the signs of the signal first and computes in full only the likely pitches. On the five test recordings of single-note and riff playing it follows the same pitch; it can choose differently on chords, which have no single right note.
- Mono Synth's vibrato, slow drift and FLUTE's pitch scoop are stepped instead of computed afresh for every sample. The pitch stays within 0.0003 cent of 0.19.14's.
- The editor's DSP estimates for these four effects were measured again.
- No change to presets, controls, MIDI or the editor protocol. Details: [DSP optimisation sprint](research/DSP-OPTIMISATION-SPRINT.md).

## YAFX 0.19.14

- The editor checks preset files before import. A malformed entry, repeated slot or invalid bank destination stops the whole import before anything is written. The message identifies the problem.
- The USB reamp comparison tool now includes the global cabinet IR and room reverb settings in new captures.
- The feature set is frozen for maintenance. No changes to audio processing, stored presets or the editor protocol.

## YAFX 0.19.13

- **The installer's preset conversion now runs on a real pedal; no change to the sound or the firmware.** A real pedal reports its version as `v0.18.1`, and `readStore` (`docs/pxstore.js`) passed that on, so the conversion rules (which compare `0.18.1`) judged every store "unsupported" and neither backed up as an old store nor converted anything. The simulator reports the bare number, which is why the tests did not see it. Found by running the installer's round trip on a BlackBox: 0.18.1 flashed, its bank read, 0.19.12 flashed, the converted presets written back (2 of 2 written, 0 failed) and the whole bank compared with its state before (identical in all 52 slots). The version is now read as `X.Y.Z` (the identity is the fallback), with a test.

## YAFX 0.19.12

- **About 4 points less load on every preset; no change to the sound.** 0.19.3 moved the FFT unit's convolution buffers (`hwc_x`, `hwc_h`, 13 KB, `firmware/px_hwfft.h`) into the cache-way RAM to save main RAM, and every preset has cost 4 points more since, with nothing running: bisected on a BlackBox by building and flashing 0.18.0, 0.18.1, 0.19.0, 0.19.2, 0.19.3, 0.19.6 and 0.19.8 and reading the load of an empty preset with a guitar playing (12, 13, 13, 13, 17, 17 and 17 %), then 0.19.3 and 0.19.11 with only that change reverted (13 % each). The buffers are in the main RAM again (9.5 KB of it free). The effects' own costs did not move (PITCH SHIFT 23 to 24 %, FUZZ FACE 15 to 16 % from 0.18.0 to now).

## YAFX 0.19.11

- **No change to the sound.** The editor's DSP estimates (`docs/pxcost.js`: the cost shown beside each effect type, and its dearest setting, which the "may not fit" warning uses) were measured again on a BlackBox running 0.19.10, all 57 types alone with a guitar playing, plus the dearest setting of each heavy type. Several moved with this series' two-core work: SMART HARMONY 31.3 -> 26.7 %, FEEDBACK 25.0 -> 19.2, MONO SYNTH 30.3 -> 25.0, LOWEST OCTAVE HQ 21.2, ENSEMBLE 29.0 -> 27.7, CHOIR 29.0 -> 28.3; PITCH SHIFT measures 23.7 (was 20.3) and FUZZ FACE 15.5 (was 14.0). The page tests (Playwright) now run on a host with Playwright installed; three expectations in `tests/browser/test_editor_page.mjs` that had gone stale (the cost list and the may-not-fit wording) were corrected.

## YAFX 0.19.10

- **No change to the sound.** The two-core passes (OCT FUZZ, LOWEST OCTAVE HQ, the note tracker of MONO SYNTH, SMART HARMONY and FEEDBACK) run a whole range of bands or lags in one function instead of calling the item function once per item. Measured on a BlackBox: OCT FUZZ 24.9 -> 24.3 %, SMART HARMONY 27.6 -> 26.6 %, MONO SYNTH 25.3 -> 25.0 %, LOWEST OCTAVE HQ unchanged at 21.0 %. Bit for bit as before (host tests, ThreadSanitizer, `tests/equiv.sh`).
- The editor's worst-case load figures (`docs/pxcost.js`, the dearest setting of each effect) were measured again on 0.19.10: SMART HARMONY 44.4 -> 38.6 %, MONO SYNTH 38.0 -> 33.0 %, FEEDBACK 25.0 -> 23.8 %.

## YAFX 0.19.9

- **Lower load, same sound.** The note tracker (the McLeod pitch follower) of **MONO SYNTH**, **SMART HARMONY** and **FEEDBACK** now runs on both of the pedal's cores: its lag correlations are shared between the cores while the filters, the pick and the voice stay in order on the first. Measured on a BlackBox (cost of the effect alone, in % of an audio block, two runs each): MONO SYNTH 30.0 -> 25.3, SMART HARMONY 32.0 -> 27.6, FEEDBACK 24.1 -> 20.1. The output is bit for bit what it was (host test for every split, two threads and a helper that stops part way; `tests/equiv.sh` identical).
- **LOWEST OCTAVE HQ** runs its bank on two cores: 30.1 -> 21.0 % of a block (peak 51 -> 39).
- OCT FUZZ and LOWEST OCTAVE HQ share one two-core primitive (`engine/px_par.h`); 428 bytes of RAM code back. The editor's cost table (`docs/pxcost.js`) has the new figures.

## YAFX 0.19.8

- **No change to the sound.** Web editor fixes: the footswitch list now shows "Feedback (momentary)" as soon as you choose the FEEDBACK effect (it used to keep the Whammy label until a refresh); swiping over the routed signal path on a touch screen scrolls it instead of dragging a tile (hold a tile to lift it); a reopened editor reconnects over Bluetooth by itself to the pedal it used last, without the chooser (Chrome 122+; USB already did). *Editor-only update after the release:* the automatic Bluetooth reconnect on load is switched off again (on a phone the chooser then stopped finding the pedal; a failed radio link is now let go); the loading bar fills while a known pedal's effect list is checked; on a phone the scene settings sit two to a row and the effect panel wastes less height.

## YAFX 0.19.7

- **Web editor over Bluetooth (alpha, not yet tried on a pedal).** The editor's SysEx frames now also travel over the pedal's Bluetooth LE MIDI link when BLUETOOTH is ON (MIDI page): `firmware/px_ble_ed.h` collects the frames the radio stack hands over and queues the replies, `px_editor.h` answers on the link a request came in on. The page has a **Connect over Bluetooth** button (Web Bluetooth, `docs/pxble.js`: Chrome and Edge on a computer or an Android phone); a Mac can also pair the pedal in Audio MIDI Setup and use the ordinary Connect. The firmware update protocol is not reachable over Bluetooth, and there is no pairing, so anyone in range can edit presets while the setting is on. Costs about 4.7 KB of RAM (23.5 KB left). Tests: `tests/test_ble_ed.c`, `tests/test_ble_ed.mjs` (the editor through the real BLE-MIDI codec against the simulated pedal, at 20 and 244-byte notifications). No change to the sound.
- **Web editor as an app (PWA).** Chrome and Edge (desktop, Android) offer **Install app**: a button in the editor's header and, once, a message. Installed, it opens full screen from the home screen or Start menu and loads without a network (`docs/editor.webmanifest`, `docs/sw.js`, `docs/edpwa.js`, icons `icon-*.png`). The service worker caches only the editor's own files and fonts; the installer and the firmware packages always come from the network. Its cache name carries the firmware version (`docs/sw.js` `CACHE`, checked by `tests/test_pwa.mjs`).
- **Web editor on a phone, and accessibility.** Checked at 412 x 915, 375 x 667 and 915 x 412 in Chrome with axe-core (WCAG 2.2 AA rules): no sideways scrolling in any view. Fixed: the connection button had no name on a phone; the bar wrapped its words in a phone held sideways (now icons, words kept for a screen reader); several buttons' spoken names did not contain their visible words (the effect tiles, DSP load, Keys); the preset page had no main landmark or heading; the "?" buttons, checkboxes and summaries are at least 24 px; the update link shows a download icon, not three dots. Then, from a phone's screenshots: **on/off settings are switches** like the Parallel routing one (Global: Cab IR, Room reverb, Lights off; MIDI: Program Change loads presets), not tick boxes; the parallel-routing chain keeps readable, tappable tiles on a phone and scrolls sideways; the Stage view's tools sit two by two under its name; the effect's "About X% DSP" line keeps its place (it used to jump a line as the load moved, pushing the page down); controls under a finger are 44 px (nudge arrows, the tile power dots, selects, sliders, segmented choices, menu rows, the bar). Known: the "..." button inside each preset row is hidden from screen readers (a button inside a list option); the same menu opens from the keyboard with the Menu key or Shift+F10.

## YAFX 0.19.6

- **No change to the sound or the firmware's behaviour.** `make test` no longer ends with "Error 1" when nothing failed: ThreadSanitizer cannot start in the emulated amd64 container, and those two runs are now skipped there (and reported) instead of counted as failures. A failing test now prints its command and exit code.
- The simulator's source hash (`px_engine.wasm.sources`) and the cost table's stamp covered two superseded lowest-note headers that were never committed; a fresh clone failed `tests/test_audio.mjs`. Both are stamped again against the committed engine, with the engine and its cost figures unchanged.
- Superseded lowest-note experiments moved to `exports/archive/`.

## YAFX 0.19.5

- **Web editor: update link.** When the pedal's firmware is older than the newest release, the editor's header shows "Update to X.Y.Z", a link to the installer, on every connection. Until now it said so once, in a toast, per release and per browser. The toast stays. No change to the sound or the firmware's behaviour.

## YAFX 0.19.4

- **No change to the sound or the firmware's behaviour.** The version label moves on so the release, the installer and the website agree with the source.
- **Demos** on the Sounds page: a new one for FEEDBACK and a new one for LOWEST OCTAVE HQ (the old one pre-dated the 0.18 tracker and SHAPE). Rendered by `tools/research/demo_render.c` from the Guitar-TECHS loops, at the type defaults, cab off.
- **Repository tidy-up.** The standalone single-header exports (`lowest_octave_hq.h`, `lowest_note_2.h`, `mono_synth.h`, `bass_sim.h`, `virtual_bass.h`) moved from the repository root to `exports/`; superseded notes are in `docs/archive/`, research in `docs/research/`, and `docs/README.md` indexes the guides.

## YAFX 0.19.3

- **FEEDBACK** is new in SFX: amp feedback on the note you play, for single notes. Four narrow resonators on the first four harmonics are fed by the guitar and by their own clipped sum, so the sound is the string's own partial boosted, never a generated tone. Its level swells in steadily (rising in dB) over BLOOM, 50 ms to 4 s, to a top that follows how hard you played, and fades out smoothly; a new note takes over in 40 ms. In AUTO the harmonics compete and drift, so the note can hop to another, as real feedback does; ROOT, 2ND, 3RD and 4TH pin one. TOLERANCE sets how wide the filters are (tight follows the string exactly, wide forgives bends), RELEASE how long it holds after the string is gone. The tracker sleeps once the note is locked. Assign **Feedback (momentary)** to a footswitch in STOMP mode: the effect, and its tracker, are off until you hold the switch. About 25 % of the DSP while a guitar plays continuously.
- **LOWEST OCTAVE HQ** gets a fifth control, SHAPE. It is a 4th-order high-pass (20 to 120 Hz) and a 4th-order low-pass (2.5 kHz to 300 Hz) on the added octaves, with make-up gain for what the sub carried (up to +7.6 dB), so the bass loses its sub-sonic boom and the bleed in the high end and sits like a bass in a mix. Default 60; 0 is off. A saved preset keeps the value that was in its fifth slot. The tracker is the 0.18.0 one.

## YAFX 0.19.2

- **PATH row reachable.** On the pedal, an effect between the split and the merge of parallel routing has a PATH row after its settings. With five settings that made six rows on a five-row screen, and the page drew the sixth below the screen instead of scrolling. The page now scrolls to it, as the type list and the other long pages do.
- **User manual.** [MANUAL.md](MANUAL.md), also in the Docs section of the site, with screenshots of the pedal's screen, the buttons and their shortcuts, every page, and a list of the effects.

## YAFX 0.19.1

- **Fewer clicks on heavy presets.** The overload guard used to judge the average of two audio blocks and wait for four in a row over 85 %, so a preset whose heavy blocks come in bursts (Bass Sim with Mono Synth and a drive) clicked 7 to 24 times before an effect was switched off. A block that runs late now counts at once: three within about a second switch off the heaviest effect. In a test on a BlackBox the clicks before the guard acted fell from 24, 7 and 14 to 3.
- **Editor.** The DSP meter turns red when late audio blocks happened in the last 10 seconds, and the details say so. The details popup opens just under the meter, so the whole list is in view.

## YAFX 0.19.0

- **Parallel routing.** The editor has two effect paths, and the pedal has a PATHS page and a PATH row. A footswitch can mute path A or B, or swap them. Three new factory presets (27 to 29) use it: PAD + CLEAN, PARALLEL FUZZ and GUITAR + OCT. A scene may now change the effect type within a block.
- **Mono Synth** keeps its lock when a second string rings over the first or fades away from it. In the host tests, post-brush dropouts of 20 ms or more fell from 34 to 2 of 256 cases. Its CPU cost on a BlackBox is unchanged.
- **Load shedding** picks the block to drop with the parallel paths in mind, and restores it by itself after about 2 seconds of calm load. It will not restore a block that was shed again within about 10 seconds.
- **Processing time.** Poly Octave and POG Octave HQ use about 1 point less of the audio block (36.5 and 39.2, from 37.8 and 40.2), and the five bank synths about 1 point less. The sound is bit-for-bit the same.
- **Editor and installer.** Preset conversion now happens in the web app, from 0.18.0 and later. The may-not-fit warning starts at 75 % load, from 130 measured chains.

## YAFX 0.18.1

- **Fuzz Face** has a TONE control in place of PICKUP. A saved PICKUP value now reads as TONE. Both fuzzes follow the guitar's level, so rolling back the volume keeps the loudness steady. TONE on both fuzzes is flat at 50 (the circuit as it is), darker below and a little brighter above (up to 3 dB); the default is 50 and a saved PICKUP reads as TONE 50.
- **Hammond** has RELEASE in place of PERC, and percussion now follows the registration. A saved PERC value now reads as RELEASE. The flute is less breathy at TONE 100.
- **Mono Synth** no longer makes a high overtone beep on some notes.
- **Slow Swell** and **Choir** levels are matched to the other pitch effects, and factory preset 5 is quieter.
- **Editor** shows the CPU cost of each effect from measurements made with a guitar playing, and tells you when a newer firmware is available.
- Bluetooth, USB audio and screen timing were measured on a BlackBox and are unchanged.

## YAFX 0.18.0

- **Harmonizer** now uses the same pitch shifter as Pitch Shift. Try a fifth above a chord or a minor seventh above a riff. All 13 fixed intervals and the original Mix control are available.
- **Detune** runs two Pitch Shift voices, one sharp and one flat. Cents ranges from ±3 to ±30. Start at Cents 25 and Mix 50 for subtle doubling.
- Existing presets keep their settings. These effects can sound different and Detune can use more processing time. Check the CPU meter when using a busy preset.
- Smart Harmony keeps its key and scale controls for single-note lines. Mono Synth and the polyphonic octave effects are unchanged.
- [Hear Harmonizer and Detune](https://daverage.github.io/yafx/sounds.html#harmonizer-demo).

## YAFX 0.17.1

- **Smart Harmony** adds a second voice to a lead line. Choose the key, scale and interval, then adjust the blend and glide. Play one note at a time for best results.
- **Harmonizer** adds three seventh intervals. Existing presets retain their original intervals.
- **Bass Sim** reduces hiss after the pick above Tone 50. The filter follows brightness without pitch tracking or extra buffering.
- **Mono Synth** has revised voices and tracking. Try Tone 55 and Sub 20 for the Classic sounds. Lower Sub to thin out Square or Pulse. The Mono Lead factory preset has been levelled to match the dry guitar.
- **Tuner** shares its pitch detector with Mono Synth and Smart Harmony, using a longer listening window.
- **Editor** groups USB audio levels and reamp controls in a separate panel and shows CPU estimates for small effects.
- [Hear the demos](https://daverage.github.io/yafx/sounds.html#smart-harmony-demo).

## YAFX 0.17.0

- **Bluetooth MIDI input (alpha).** The standard firmware can receive Program Change and Control Change over BLE. Turn on **BLUETOOTH** in the pedal's MIDI menu, save and power-cycle. The radio starts off by default.
- **Verified on BlackBox with macOS.** The pedal advertises as **YAFX-XXXX** and exposes **Yet Another FX** as its BLE manufacturer. Direct foot-controller compatibility and Pocket X hardware are unverified.
- **USB remains the connection for the editor and audio.** The Bluetooth alpha receives MIDI performance controls.

See the [Bluetooth MIDI setup](MIDI.md#bluetooth-midi-alpha).

## YAFX 0.16.0

Three new effects, a hum filter for every preset, and an editor that explains itself. **Presets are kept**, but some will sound different: see "Check these presets" below.

- **PITCH BASS SIM is new: your guitar as an electric bass.** Everything you play, chords too, sounds an octave down with a bass's tone. MODEL picks a bright Jazz, a mellow Vintage or dark, thumpy Flats. Controls: MODEL, TONE, ATTACK, SUSTAIN, LEVEL.
- **FILTER TALK BOX is new: the guitar says words.** WORD picks WOW, YEAH, YOU, WHY or TALK, and your picking opens the mouth. Chords work. Controls: WORD, SENS, SPEED, BUZZ, LEVEL.
- **SYNTH MONO SYNTH is new: a classic synth for leads and bass lines.** It finds the note you play and sounds it with its own oscillators, one note at a time. VOICE picks LEAD, SQUARE, PULSE, BASS or FLUTE. Controls: VOICE, TONE, SUB, GLIDE, LEVEL.
- **The hum filter is now a GLOBAL setting**, so it works in every preset, with or without a gate. Choose OFF, 50 HZ, 60 HZ or AUTO on the pedal's GLOBAL page or in the editor.
- **POLY OCTAVE: RANGE now keeps the low octave to the low notes of a chord.** Before, a low note in a chord brought the low octave back under the high notes too.
- **Editor: every effect has a short description**, and a **?** beside each setting says what it does.
- **Website:** audio demos on the Sounds page, and pictures of the pedal's screens on the home page.

**Check these presets**

- **You used HUM on NOISE SUPPRESSOR or TIGHT GATE:** the hum filter is off after the update. Switch it on once on the GLOBAL page.
- **SQUARE SYNTH, SQ BRASS, SQ BASS and SQ FLUTE are retired.** A preset that used one loads MONO SYNTH with the closest voice.
- **CONTINUUM 2 is retired.** A preset that used it loads CONTINUUM with the same settings, so its amps are different.
- **POLY OCTAVE with RANGE above 0** has less low octave under chords, and a little less of the low octave's upper harmonics on low notes.
- **MIDI: the values that choose a GATE, SYNTH, PITCH, FILTER or DRIVE type have moved**, as types were added, retired or put in a new order. On the gates, setting 3 is now HUSH on NOISE SUPPRESSOR, and HUM is gone. Check any controller or song that uses them.

Two effects have new names, with the same settings: POLY OCTAVE 2 is now POLY OCTAVE, and SIXPENCE is now BMBOOST. The factory presets SQUARE LEAD and SQ BRASS are now MONO LEAD and SYNTH BASS.

Measured on a BlackBox with default settings: BASS SIM takes about 19 % DSP, MONO SYNTH 24 % and TALK BOX 5 %.

**Known limits**

- **Donner Pocket X:** this release has been tested on a real BlackBox, but not yet on a real Pocket X. If you try it on one, please [tell us how it goes](https://github.com/daverage/yafx/issues).
- **Bluetooth does not work yet.** Bluetooth audio and Bluetooth MIDI are unavailable; use USB.

| Pedal | Firmware file |
|---|---|
| Donner Pocket X | `PocketX_0.16.0.fwsc` |
| M-VAVE BlackBox | `BlackBox_0.16.0.fwsc` |

## YAFX 0.15.0

A new look on the pedal and the web pages, and menus that all work the same way. **Presets are kept, and the sound is unchanged.**

- **New pedal screens.** PLAY shows the chain as ten coloured tiles joined by a line: filled is on, dark is off, outlined is selected. An effect's page fills with its colour while it is on. Text and values are larger. Overload and BYPASS turn the whole screen red.
- **Every menu works the same way.** On MIDI, VALVE, PATCH, SCENES, FOOTSWITCHES and GLOBAL, turn the knob to a row and press it to edit the row or open its page. Turn to change the value, press to keep it, or press HOME to put the old value back. Lists go round from the last row to the first.
- **MIDI, VALVE and PATCH have changed the most.** The knob no longer changes a value before you press it. On VALVE, all three rows can be selected, and pressing the first switches Valve on or off.
- **Scenes and Footswitches are now rows of PATCH.** From PLAY, press HOME, then FX, turn to the row and press it. FX no longer opens Footswitches.
- **GLOBAL: HOME during an edit now cancels it** and stays on the page. Before, it kept the change and left.
- **The web editor, installer, website and simulator use the same colours and fonts as the pedal.**
- **Editor:** the header shows the pedal's name without repeating the firmware version.

| Pedal | Firmware file |
|---|---|
| Donner Pocket X | `PocketX_0.15.0.fwsc` |
| M-VAVE BlackBox | `BlackBox_0.15.0.fwsc` |

## YAFX 0.14.0

New chord synths, far fewer pitch-shift dropouts in heavy presets, less processor load for many effects, and a more capable editor. **Presets are kept**, but one that used a retired synth loads the closest new voice and will sound different. PITCH SHIFT, WHAMMY and FUZZ FACE sound slightly different; every other effect is meant to sound the same.

- **SYNTH ENSEMBLE: strings, brass, pipe organ, mixture and bagpipes on one VOICE knob.** Controls: VOICE, ATTACK, RELEASE, OCTAVE, LEVEL. The bagpipes' drones stay in A whatever you play; set OCTAVE to 0 to silence them for other keys.
- **SYNTH CHOIR: a choir whose vowels are vowels.** VOWEL moves smoothly through OO, OH, AH, EH and EE.
- **SYNTH HAMMOND is new.** The same knobs as before: REGISTER, PERC, DRIVE, LESLIE and LEVEL.
- **Retired: BANK ORGAN, STRINGS, STRINGS OCTAVE, CHOIR PAD, CHOIR OCTAVE, BRASS and PIPE ORGAN.** Saved presets, their scenes and preset files load the closest voice of ENSEMBLE, CHOIR or HAMMOND. A BANK ORGAN sound comes out about 2 dB quieter. The factory presets JAZZ ORGAN and STRING PAD use the new types.
- **MIDI: the values that choose a SYNTH type have moved**, as there are fewer types. Check any controller or song that selects one.
- **PITCH SHIFT and WHAMMY: far fewer dropouts from up-shifts in a heavy preset.** The search for the next splice is lighter and spread further. PITCH SHIFT at +12 peaks at 35 % DSP, was 53 %.
- **Less DSP.** Measured on a BlackBox with the same guitar part: ACOUSTIC DRIVE 6 % (was 11), RANGE MASTER 6 % (was 9), EP BOOST 3.5 % (was 6), CE CHORUS and FLANGER 2 % (was 4). ARCADE takes about 27 % (was 49). Other modulation, filter, boost and special effects are also a little lighter.
- **FUZZ FACE: closer to the exact circuit**, with lower load peaks. The change is largest with FUZZ at 100.
- **Editor:** the type list shows what each effect costs and marks the ones that may not fit; click a value to type it; undo and redo; a bar under the gate's THRESH shows your guitar's level; dots mark what differs between scenes.

| Pedal | Firmware file |
|---|---|
| Donner Pocket X | `PocketX_0.14.0.fwsc` |
| M-VAVE BlackBox | `BlackBox_0.14.0.fwsc` |

## YAFX 0.13.0

A leveller and limiter that learn how you play, a new gate, and a safer installer. **Presets are kept.** A preset that used NOISE REDUCER loads NOISE SUPPRESSOR instead; every other sound is meant to be unchanged.

- **LEVEL TRAINING: the leveller and the limiter set themselves to your playing.** On the pedal's GLOBAL page or in the web editor, play as loud as you can, then as you normally do (about 10 seconds of playing). The trained leveller measures each sound once and remembers it (104 sounds), so a preset or scene it has heard is at the right level straight away. The trained limiter leaves your normal playing alone and holds only the loudest. Run RETRAIN when you change guitar or pickups. AUTO and the fixed settings are still there, and your current settings stay as they are until you choose TRAINED.
- **GATE TIGHT GATE: a new gate.** It tells a stopped string from a ringing one: a string you mute closes it within about 65 ms, and a note that rings down fades over RELEASE. Controls: THRESH, RANGE, RELEASE, HUM. It listens to the clean guitar, so it works the same before or after a drive.
- **GATE NOISE REDUCER removed.** It made little audible difference for about 13 % DSP. A preset saved with it loads as NOISE SUPPRESSOR with the same RELEASE and HUM.
- **Installer: BlackBox firmware 022 and later is refused.** M-VAVE changed the memory layout in 022, and installing YAFX over it would leave the pedal unable to start. The installer and the command-line flasher now stop before anything is sent, in both directions, and say why. The installer also says why the stock firmware button is disabled.

| Pedal | Firmware file |
|---|---|
| Donner Pocket X | `PocketX_0.13.0.fwsc` |
| M-VAVE BlackBox | `BlackBox_0.13.0.fwsc` |

## YAFX 0.12.0

A cabinet and room for playing straight into a PA, a second CONTINUUM amp, and a lot less processor load. **Presets are kept.** CONTINUUM, FUZZ FACE, POLY OCT FUZZ, ARCADE, STRINGS OCTAVE and CHOIR OCTAVE sound a little different; everything else is meant to sound the same.

- **PA OUTPUT: a cabinet and a room for every preset.** Global > PA OUTPUT (and the web editor's Global panel) has CAB IR, a 4x12 cabinet (Guitarix's, GPL), and ROOM REVERB with MIX, DECAY and TONE, for going into a PA, a desk or headphones with no amp after the pedal. Both start off. The cabinet runs on the chip's own FFT hardware, about 4 % DSP, and falls back to ordinary code if the start-up check fails.
- **DRIVE CONTINUUM 2: a new amp.** The same continuous preamp through a Fender Twin Reverb at GAIN 0, a Marshall JCM2000 at 50 and a Peavey 5150 at 100. Controls as CONTINUUM.
- **DRIVE CONTINUUM: less fizz in the middle.** The JCM900's preamp stages roll off at 7 kHz (were about 21 kHz), so GAIN around 50 is smoother at the top; the loudness stays matched.
- **POG OCTAVE HQ runs on both cores:** about 40 % DSP, was 57 %. The sound is identical.
- **PITCH SHIFT and WHAMMY: lower load peaks.** The search for the next splice is spread evenly, so up-shifts no longer pile their work into single moments. The sound is identical. A preset that is already very heavy can still overload.
- **FUZZ FACE and POLY OCT FUZZ use much less DSP** (less oversampling, judged by ear).
- **ARCADE:** the arpeggio's steps crossfade over 8 ms, so they don't click.
- **STRINGS OCTAVE and CHOIR OCTAVE: OCTAVE MIX reaches further.** 50 is now twice the old blend (+6 dB) and 100 four times; turn it down to about 25 for the old balance at 50.
- **Editor:** the DSP load list also shows the input stage, the output stage and the audio I/O.

| Pedal | Firmware file |
|---|---|
| Donner Pocket X | `PocketX_0.12.0.fwsc` |
| M-VAVE BlackBox | `BlackBox_0.12.0.fwsc` |

## YAFX 0.11.0

A noise reducer in the GATE block, a tighter low end on CONTINUUM's high-gain end, and an editor fix. **Presets are kept.** CONTINUUM sounds different above GAIN 50; everything else is unchanged.

- **GATE NOISE REDUCER: hiss taken out band by band, not the guitar switched off.** Six bands (split at 250, 700, 1500, 3000 and 6000 Hz) each find their own noise floor by minimum statistics, the method of speech and studio noise reduction, and each is turned down only when it holds nothing but hiss, so the hiss above a held low note goes too, and a note rings out until it reaches the hiss. It learns your rig's noise by itself (a steady floor in about 2 s) and never takes a decaying note or steady playing for noise. No added latency. Short quiet bursts (a button's click, USB interference) are reduced with the hiss instead of opening a band; with REDUCTION 0 the signal is untouched. Controls: STRENGTH (how far above the noise a band must be to stay open), REDUCTION (the most a band is turned down, to −60 dB), RELEASE (20 to 500 ms), HUM (as the suppressor's).
- **DRIVE CONTINUUM: a tighter 5150.** Its low end built up past the JCM900 (about 8 dB more below 90 Hz at GAIN 100): the 5150's input high-pass is now 150 Hz (was 96) and its resonance +3 dB (was +6.2), about 4 dB less bass at full GAIN. GAIN 0 to 50 is unchanged and the loudness stays matched.
- **Editor: a name still being typed is saved.** Typing a new name in the name box and then pressing Save, Save as or Ctrl/⌘+S without leaving the box saved the old name (and said so). The name in the box is now applied first, and Save is available as soon as a new name is typed.

| Pedal | Firmware file |
|---|---|
| Donner Pocket X | `PocketX_0.11.0.fwsc` |
| M-VAVE BlackBox | `BlackBox_0.11.0.fwsc` |

## YAFX 0.10.0

A new amp in the DRIVE block. **Presets are kept; every other sound is unchanged.**

- **DRIVE CONTINUUM: one amp from chime to high gain.** GAIN moves continuously through three amps fitted to captures of the real ones (the fitted amps of OpenPocket v34): a Vox AC15 Top Boost at 0, a Marshall JCM900 at 50 and a Peavey 5150 at 100. It is one preamp whose stage gains, biases and filters, tone stack and power stage move together (the 5150's fourth stage fades in over the top half), not a switch between amps; the loudness stays the same over the whole GAIN knob. Controls: GAIN, BASS, MID, TREBLE, LEVEL (±12 dB). Put a cab sim (or an amp's power section and cabinet) after the pedal.

| Pedal | Firmware file |
|---|---|
| Donner Pocket X | `PocketX_0.10.0.fwsc` |
| M-VAVE BlackBox | `BlackBox_0.10.0.fwsc` |

## YAFX 0.9.0

Gig fixes from a review of all the sound processing, and real version numbers. **Presets are kept.** PITCH SHIFT, WHAMMY and PHASE 90 sound different; everything else is unchanged.

- **Version numbers are now major.minor.patch.** This release is **0.9.0** (it was v115, build 1015); the pedal reports `PocketX_0.9.0` / `BlackBox_0.9.0` and the packages are named the same. The installer still recognises pedals on the older numbered builds.
- **Factory preset 20 is now called -1 STEP** (it was DROP D; the same sound, PITCH SHIFT −2 semitones).

- **PITCH SHIFT and WHAMMY stay clean.** After about 6 minutes of use they turned harsh and kept getting worse (-1 STEP and momentary Whammy included); bypassing the block didn't help. They now sound the same after hours as at power-on.
- **PHASE 90 reworked.** The sweep no longer follows how hard you pick, the added grit (about 10 % harmonics on a loud note) is gone, and DEPTH no longer stalls the sweep above 57: the swoosh is smooth over the whole knob.
- **PITCH SHIFT:** no burst of aliasing when going from a shift up to a shift down.
- **ACOUSTIC PRE:** turning NOTCH no longer clicks.
- **Tuner:** reads true; it was about 0.7 cents flat (it assumed 44 100 Hz, the pedal runs at 44 117.6 Hz).
- **Range Master** and the **noise gate's HUM** setting: out-of-range stored values are handled safely.

| Pedal | Firmware file |
|---|---|
| Donner Pocket X | `PocketX_0.9.0.fwsc` |
| M-VAVE BlackBox | `BlackBox_0.9.0.fwsc` |

## YAFX v114 · build 1014

Fixes from a review of the firmware, and a BYPASS you can't miss. **The sound processing (engine) is unchanged; presets are kept.**

- **BYPASS fills the screen.** When BYPASS is on (a STOMP footswitch, or a double tap / hold gesture in any footswitch mode), the play screen turns red with BYPASSED, the preset, and the footswitches (STOMP) or the scene (SCENE).
- **Timing no longer misfires every 3 minutes.** The pedal's millisecond clock jumped back to zero every 178.9 s, so a button hold, the debounce or a USB retry could fire early around that moment.
- **"SAVED" no longer freezes the pedal** for 0.7 s; the buttons and MIDI keep working while it shows.
- **MIDI model changes** (Control Change) follow the editor's rules and keep the block's settings; a failed MIDI-settings save now says NOT SAVED.
- **Store and editor:** a damaged stored HIGH-PASS value reads as off (it could wrap to 44 Hz); a failed slot write from the editor is undone in the pedal; the global settings are checked the same way by the editor and at power-on (a stored LIMITER above 24 now reads as 24).
- The diagnostics page shows the real 85 % load limit on both cores.
- Code clean-ups with no audible change (the output stage is bit-identical).

| Pedal | Firmware file |
|---|---|
| Donner Pocket X | `PocketX_1014.fwsc` |
| M-VAVE BlackBox | `BlackBox_1014.fwsc` |

## YAFX v113 · build 1013

The firmware takes the Yet Another FX name. **Names and screens only: no DSP, preset format, SysEx header, USB VID/PID, flash layout or package marker changed.**

- **Pedal screens** say YAFX at start-up and in safe mode.
- **USB**: manufacturer "Yet Another FX"; the MIDI and audio device is "YAFX" (it was "OpenPocket"); the update loader is "YAFX Update" (was "OpenPocket Update"). Your DAW or system may list the pedal as a new device once; re-select it. The USB audio device name changes the same way, so a reamp tool should look for "YAFX" (`tools/reamp/usb_reamp.py` accepts both names).
- **Upgrading from earlier fork builds needs no stock firmware.** The installer and editor of this release recognise both the YAFX and the earlier OpenPocket device and loader names, so a pedal on v112 or older updates straight to v113, and an interrupted install left by an older loader can be finished.
- **Kept on purpose:** the package identities PocketX_1013 / BlackBox_1013, the loader identity `ota-OpenPocket_900` (the update mechanism matches it; the hosts also accept `ota-YAFX_900`), SysEx headers, the `openpocket-presets` file format and the editor's storage keys. Presets and backups from this fork stay valid; presets from the original upstream OpenPocket remain incompatible.
- The command-line flasher and the simulator use the YAFX names.

## OpenPocket v112 · build 1012

- **LO-FI RADIO is exactly dry at MIX 0.** Since v107 its level trim (+1.8 dB) stayed on at MIX 0, so the effect at zero was about 2 dB louder than bypass. The trim now fades in below MIX 25 and is the same as before from the stock MIX 25 upward.
- No other sound changed. The host tests for WHAMMY now match its range of -12 to +12 semitones and the feathering to dry near unison.
- Known: WHAMMY with GLIDE at 0 (an instant jump) ticks once as it crosses unison. From GLIDE 5 up it stays clean.

| Pedal | Firmware file |
|---|---|
| Donner Pocket X | `PocketX_1012.fwsc` |
| M-VAVE BlackBox | `BlackBox_1012.fwsc` |

## OpenPocket v111 · build 1011

- **A clean-up release. The sound is unchanged from v110** (the engine is bit-identical, checked on 1064 runs).
- **The preset store reads the current format only** (formats 10 and 11, written since v99). A store from an older firmware is left untouched: it is not read and not written over. The old-layout (delay and reverb) conversions, the Valve and Rangemaster upgrades and the editor's old-layout file import are removed.
- **A leaner tree.** Research notes, lab tools, test-channel builds and the per-version notes are gone from the main branch. Everything that was removed is kept at the tag `archive/pre-gold`. These notes now live in this one file.
- **Installer page:** the `?channel=` test-build option is removed.
- **Removed with the research code:** the Bluetooth test image (and `make ble`, `make log`, the Chocolate Plus tool), the timing, watchdog, contention-probe and clock-selection research flags, and the USB measurement option. The released firmware image is byte for byte the same as before this removal.

## OpenPocket v110 · build 1010

- **Reamp is on the pedal.** Hold FX for 0.8 s to open the MIDI page. New rows: **REAMP** (on or off, live, never saved, needs USB AUDIO on), **REAMP IN** and **REAMP OUT**. PLAY's status shows `RMP` while reamp is on.
- **Levels to balance a reamp.** REAMP IN sets the playback's level into the input and REAMP OUT sets the effects sound (left channel) in the recording, each from -24 to +12 dB in 1 dB steps. The dry channel (right) stays the reference. Both are saved and read 0 dB until you change them, so reamp at 0 dB sounds as it did in v102.
- **Web editor.** The USB audio row has REAMP IN and OUT sliders when the pedal runs this firmware (editor protocol 18).

Checked by the host tests (pedal screen, store, editor protocol and USB audio) and the firmware build. Details: [USB-AUDIO.md](USB-AUDIO.md#reamp-mode-v110).

| Pedal | Firmware file |
|---|---|
| Donner Pocket X | `PocketX_1010.fwsc` |
| M-VAVE BlackBox | `BlackBox_1010.fwsc` |

## OpenPocket v109 · build 1009

When you assign a stomp action by holding a footswitch and pressing a block button, that press stays out of the double-tap sequence. The next tap plays the newly assigned action.

## Play live

- **Edit footswitch gestures on the pedal.** From PLAY, tap **HOME → FX → FX**. Turn PARA to select Left Double, Left Hold, Right Double or Right Hold. Press PUSH to edit, turn to choose an action and press again to apply. HOME backs out. Hold PUSH to save the assignments with the patch. The web editor can edit the same settings.
- **Double tap for the next patch.** In Stomp and Scene modes, an unset double tap on either footswitch goes to the next patch. Existing action assignments take precedence. Choose **Off** to disable a gesture on a particular patch. Patch mode keeps its normal per-press navigation. A switch assigned to momentary Whammy in Stomp mode follows press and release.
- **Restore blocks after overload.** When PLAY shows **SHED**, press **FX + PUSH** together to retry the paused blocks. You can also press PUSH from Global → Diagnostics. The load safeguard runs again if the patch still exceeds the available processing time.

## Sounds

- **BMBoost** joins BOOST / PREAMP with independent Volume and Gain. The shipped rail limits restore loud-input dynamics while keeping the existing EQ and tapers. In the BlackBox recordings, strongest-input compression at 440 Hz was within 0.20 dB of the physical reference across all 16 active control combinations. At Volume 50 and Gain 50, 220 Hz THD fell from 22.27% to 1.30% compared with the initial model.
- **Lowest Octave HQ** uses the evaluated low-note tracking layout for the octave-down voice. RANGE continues to set the upper note cutoff for that voice.

The [v107 Leveller, global EQ and limiter](SOUNDS-AND-CONTROLS.md#global-settings) are available across presets. See the [pedal controls guide](SOUNDS-AND-CONTROLS.md) and [installation and recovery guide](BUILDING.md).

| Pedal | Firmware file |
|---|---|
| Donner Pocket X | `PocketX_1009.fwsc` |
| M-VAVE BlackBox | `BlackBox_1009.fwsc` |

## OpenPocket v108 · build 1008

## Play live

- **Edit footswitch gestures on the pedal.** From PLAY, tap **HOME → FX → FX**. Turn PARA to select Left Double, Left Hold, Right Double or Right Hold. Press PUSH to edit, turn to choose an action and press again to apply. HOME backs out. Hold PUSH to save the assignments with the patch. The web editor can edit the same settings.
- **Double tap for the next patch.** In Stomp and Scene modes, an unset double tap on either footswitch goes to the next patch. Existing action assignments take precedence. Choose **Off** to disable a gesture on a particular patch. Patch mode keeps its normal per-press navigation. A switch assigned to momentary Whammy in Stomp mode follows press and release.
- **Restore blocks after overload.** When PLAY shows **SHED**, press **FX + PUSH** together to retry the paused blocks. You can also press PUSH from Global → Diagnostics. The load safeguard runs again if the patch still exceeds the available processing time.

## Sounds

- **BMBoost** joins BOOST / PREAMP with independent Volume and Gain. The shipped rail limits restore loud-input dynamics while keeping the existing EQ and tapers. In the BlackBox recordings, strongest-input compression at 440 Hz was within 0.20 dB of the physical reference across all 16 active control combinations. At Volume 50 and Gain 50, 220 Hz THD fell from 22.27% to 1.30% compared with the initial model.
- **Lowest Octave HQ** uses the evaluated low-note tracking layout for the octave-down voice. RANGE continues to set the upper note cutoff for that voice.

The [v107 Leveller, global EQ and limiter](SOUNDS-AND-CONTROLS.md#global-settings) are available across presets. See the [pedal controls guide](SOUNDS-AND-CONTROLS.md) and [installation and recovery guide](BUILDING.md).

| Pedal | Firmware file |
|---|---|
| Donner Pocket X | `PocketX_1008.fwsc` |
| M-VAVE BlackBox | `BlackBox_1008.fwsc` |

## What's new in v107 (build 1007)

- **LEVELLER** (Global settings, under LIMITER; also in the web editor's Global panel): OFF, or a target of 0, +3, +6, +9 or +12 dB over your guitar alone. After a preset, a scene or a change, it measures about 3 seconds of your playing, corrects the loudness the effects added or took away, and holds that correction until the next change. It never rides your dynamics. Each effect's LEVEL and VOLUME, the GAIN of EP BOOST and RANGE MASTER, ENHANCE's LOUDER, Valve Level and the patch volume stay yours, on top of the target. Details: [Sounds and controls](SOUNDS-AND-CONTROLS.md#leveller-v107). OFF (the default) leaves the sound exactly as it was.
- **Effect levels reviewed** ([report](https://github.com/daverage/yafx/blob/archive/pre-gold/docs/research/LEVEL-REVIEW-2026-12.md)). The bank synths (BANK ORGAN, STRINGS, CHOIR PAD, BRASS, PIPE ORGAN, SQ BRASS/BASS/FLUTE, the OCTAVE pads, ARCADE, HAMMOND) were 3 to 7.5 dB louder than your guitar at their default settings and now match it. ACOUSTIC SIM (+2 dB) and LO-FI RADIO (−1.8 dB) are corrected too. The factory synth presets' LEVEL went back to about 50; they sound as loud as before.
  Saved presets of your own that use a bank synth, ACOUSTIC SIM or LO-FI RADIO play at the corrected level: raise the patch volume if you had set it for the old one.
- **Load**: the bank synths and OCT FUZZ share their octave bank across both cores (bit for bit the same sound), and FUZZ FACE runs over the whole block.
- **Second core**: after an overload, it restarts by itself once the load has stayed under 70 % for 2 seconds (at most 20 times per power-on). A crash caused by a too-small stack on the second core is fixed.

v107 includes everything in [v106](#openpocket-v106), which was not published on its own: PITCH SHIFT, WHAMMY on the low-latency engine (SHIFT −12 to +12: older WHAMMY presets play half their old interval), the calibrated Range Master and cheaper bank synths.

## OpenPocket v106

- **PITCH SHIFT.** A new PITCH type moves the whole signal, chords included, from −12 to +12 semitones with FINE ±50 cents and MIX. It runs on a low-latency time-domain engine and adds about 14 ms of delay. It replaces POLY SHIFTER and DOWN TUNE. Saved presets with either type open as PITCH SHIFT with the same SHIFT, FINE and MIX.
- **WHAMMY on the same engine.** Chords stay whole and the attack is no longer delayed. SHIFT now covers −12 to +12 semitones (it was ±24), so 100 is +12. A saved WHAMMY preset keeps its stored SHIFT value, which now gives half the interval it gave before. Check it, and set SHIFT to 100 for an octave up. Factory preset 19 WHAMMY +12 is already set.
- Low notes in PITCH SHIFT and WHAMMY now stay in tune. In earlier test builds, the low E string drifted up to 143 cents flat at −12.
- **Range Master.** The calibrated Range Master replaces the Rangemaster and adds its own GAIN control. Saved Rangemaster presets open with GAIN at 50.
- **Bank synths use less processing.** CHOIR, PIPE ORGAN, BRASS and ARCADE use up to 29 % less, and the sound is bit-for-bit the same.
- Factory preset 20 is now **DROP D** (PITCH SHIFT −2 semitones at unity level). It was DETUNE.

## OpenPocket v105 

- **POLY OCTAVE 2 replaces POLY OCTAVE HQ.** The PITCH type that was POLY OCTAVE HQ now has the POLY OCTAVE 2 voicing (POG's +1 and -1, RANGE that keeps notes below the cutoff whole, OCT -2). Same five controls in the same places, so saved presets, scenes and the factory preset POLY OCTAVES keep their settings and change sound. RANGE shows its note up to C#6.
- The v104 id of POLY OCTAVE 2 is retired; a preset that holds it becomes the same type 4 on load.
- Load: this type now costs about 63 % on the BlackBox with every knob at 50 % (POLY OCTAVE HQ was 41 %).
- A Phase 90 model for the phaser (JFET history and coupling capacitors).

## OpenPocket v104 · build 1004

- **POLY OCTAVE 2** (PITCH). A polyphonic octave with the +1 and -1 voicing of POG OCTAVE HQ and no CHARACTER: **DRY, OCT -1, OCT +1, RANGE, OCT -2**. RANGE sets the highest note that gets an octave-down (1 is B1, 50 is C4, 100 is about C#6, 0 is no cut). A note below the cutoff sounds as it does with RANGE off, harmonics included, on single notes and in chords; a note above it is cut. A chord that holds one note below the cutoff keeps the octave of its other notes too. Load on the BlackBox with every knob at 50 %: 63 % (POG OCTAVE HQ 62 %, POLY OCTAVE HQ 41 %, idle 2 %).
- **POLY SHIFTER** now runs on a delay-line voice (the one WHAMMY uses) with a **WINDOW** control for the grain length: SHIFT and FINE glide, MIX 0 is the input unchanged, and the shifted voice is level-matched across the range.
- **Reamp** (editor: the **Reamp** switch in the USB audio row, once USB audio is on): turns the computer's playback into the pedal's input for testing. Not stored; off after a power cycle.

## OpenPocket v103 · build 1003

- **Momentary Whammy.** Enable WHAMMY in PITCH and assign **WHM** to either footswitch in STOMP mode (editor: **Sound → Footswitches → Whammy (momentary)**). SHIFT sets the interval underfoot, GLIDE the speed both ways: the press slides to SHIFT, holding sustains it, release glides back to unison. The assigned switch gives up its hold and double-tap actions in STOMP mode.
- **Modulation.** Bias Tremolo and the boost controls change smoothly, Script Phase 90's sweep is recalibrated, and a modulation MIX of zero is exactly unity.
- **Boosts and fuzz.** EP Boost starts at its DC operating point, Rangemaster oversampling is repaired, and Fuzz Face and Slow Swell are fixed.
- USB reamp now rejects interrupted takes.

## OpenPocket v102 · build 1002

- **USB reamp, for testing effects on the pedal itself.** With USB AUDIO on, the editor's `USB_AUDIO` command with reamp set makes the computer's playback the pedal's input. The recording then carries the effects sound on the left and the dry input as the pedal received it on the right, frame for frame. It is not stored: after a power cycle the pedal is normal again.
  - `node tools/research/usb_reamp.mjs DI.wav PREFIX` switches it on, plays the file, records wet and dry, and switches it off. `python3 tools/research/reamp/compare_render.py PREFIX` renders the dry channel through the host engine and compares it with the wet one (measured on a BlackBox: -66 dB).
  - Start the file with about 30 s of silence: the pedal learns the computer's clock ratio in its first ~20 s.
  - The dry channel differs from the file by about -11 dB (a timing wobble of about a frame, above 1 kHz). Use the dry channel, not the file, as the reference for what the effects received.
  - It costs no measurable DSP time.

[USB audio and reamp details](USB-AUDIO.md)

## OpenPocket v101 · build 1001

- **New SPECIAL FX type: ACOUSTIC SIM.** It makes an electric guitar sound like a miked steel-string acoustic. It works on chords, with no pitch tracking and no added latency.
  - **BLEND** goes from **PIEZO** (the bridge pickup's sound, no body) to **MIC** (the miked body, the default). Both ends play at about the same level.
  - **MODEL** picks the body: **DREAD**, **ORCH** or **JUMBO**. DREAD is fitted to piezo-to-microphone measurements of a real Yamaha dreadnought; ORCH and JUMBO are scaled from it.
  - **BODY** sets how much of the body's resonances and short wooden ring-out you hear: 50 as voiced, 0 none, 100 twice as much.
  - **TOP** sets the pick attack and the air. **LEVEL** is ±12 dB.
  - Inside, it takes out a single-coil pickup's own resonance and adds the presence an acoustic has; four bands sharpen the pick attack and let the treble die away sooner, as an acoustic's body does. All of it is filtering, nothing that distorts.
  - It is voiced for a single-coil pickup. Use it with the Valve off and a full-range output (PA, headphones or a recorder, not a guitar amp).
  - **Put PITCH before ACOUSTIC SIM.** An octave after it also shifts the body's resonances and its ring-out, and sounds synthetic and warbly.
  - It uses about 15 % of the pedal's DSP time.

[Pedal controls](SOUNDS-AND-CONTROLS.md) · [How ACOUSTIC SIM works](https://github.com/daverage/yafx/blob/archive/pre-gold/docs/ACOUSTIC_SIM.md)

## OpenPocket v100 · build 1000

- **Each preset keeps its footswitch mode.** Saving a preset now saves the mode it is in (PATCH, STOMP or SCENE), and loading it brings that mode back. Before, the mode was one setting for the whole pedal, and passing through a preset without scenes dropped SCENE mode for good, so a scene preset came back in PATCH mode. Presets saved before v100, and presets the editor writes from a file or the library, have no saved mode and keep the mode the pedal is in. A preset saved in SCENE mode whose scenes were turned off later loads in PATCH mode. The preset store's format is unchanged.
- **Double tap and hold in SCENE mode.** The footswitches' gestures now work in SCENE mode, as in STOMP mode. The scene still changes the moment you press. A **hold** (0.7 s) takes that scene change back, then runs its action. A **double tap** goes back to the scene you started on, then runs its action. You hear the other scene briefly while a gesture happens. A footswitch with no gesture set works as before. Pressing both footswitches still does not open the tuner in SCENE mode: use Hold HOME, or set a gesture to the tuner.
- **Editor:** in SCENE mode the footswitch panel shows each footswitch's Double tap and Hold, and hides the Press assignments, which SCENE mode does not use.
- **Build numbers:** the build is 900 + the version, so v100 is build 1000 (`PocketX_1000.fwsc`, `BlackBox_1000.fwsc`). The installer and the command-line flasher accept four-digit builds. An installer page left open from before needs a reload to install it.

[Pedal controls](SOUNDS-AND-CONTROLS.md) · [MIDI](MIDI.md)

## OpenPocket v99 · build 999

- **A new block layout.** DELAY and REVERB are gone; their two places are two new blocks, **DRIVE / FUZZ** and **FILTER**. The ten blocks are now NOISE GATE, BOOST / PREAMP, DYNAMICS (was COMPRESSOR), PITCH (was OCTAVE), SYNTH, FILTER, DRIVE / FUZZ, SPECIAL FX, EQUALIZER and MODULATION, plus VALVE INPUT outside the chain.
- **Seven effects moved, with the same sound** (bit for bit on the PC): FUZZ FACE (from BOOST), POLY OCT FUZZ (from SYNTH) and ACOUSTIC DRIVE (from SPECIAL FX) are DRIVE / FUZZ; FIXED WAH (from BOOST), ENVELOPE WAH and AUTO WAH (from SPECIAL FX) are FILTER; SQUARE SYNTH (from SPECIAL FX) is a SYNTH type.
- **Your presets are converted once**, on the pedal at the first boot and in the editor when you import an older file: the delay and reverb are dropped, the moved effects keep their settings, on/off and scene settings, and the new block goes next to where its effect was in the order. Footswitch assignments to DELAY and REVERB now switch DRIVE / FUZZ and FILTER.
- **Buttons and MIDI:** the DLY and REV buttons (and their lights) are DRIVE / FUZZ and FILTER. DELAY's and REVERB's MIDI numbers (CC 27 / 59 / 87-91, CC 28 / 60 / 92-96, toggles 15 and 16) now control DRIVE / FUZZ and FILTER.
- **Removed with the delay and reverb:** the global TAILS setting, MIDI clock sync (the MIDI page's CLOCK > DELAY row; clock and transport messages are now ignored) and the two-core wet lanes.
- **Retired effects purged:** the code of every retired synth, the six hidden SPECIAL FX types (PULSE, CHIP, CROSS, FORMANT, CROSS SAW, CROSS TRI) and the vendored Felucca synth engines. Their type numbers stay reserved, so a preset that used one loads with that block off.
- **26 factory presets, 26 for you.** Slots 01..26 are the factory sounds, one or two for each common use (clean and compressed, boosts, fuzz, wahs, modulation, octaves, synths, a slicer and a hum filter); slots 27..52 are blank (INIT 27..INIT 52) for your own presets. Presets you have saved stay where they are. Every factory preset's level is measured again without the reverb.
- **HAMMOND and BANK ORGAN hear one pick per note.** On a real guitar the pick detector fired again every 60 ms through a held note, so HAMMOND ticked and both organs restarted their percussion. HAMMOND's key click is also gone: a pick no longer adds a click.
- **SIGNATURE's RICHNESS and PUNCH work on a quiet input.** Both followed fixed thresholds that a quiet guitar never reached: on a re-amp at about -55 dBFS the pedal gave about 15 % of the RICHNESS colour and a fifth of the PUNCH lift. Both now hold their strength down to about -60 dBFS (PUNCH: +3.4 dB on the pick at -54 dBFS, was about +2), with under 0.7 dB of flutter on -80 dBFS hiss. **FOCUS** also pushes the mids now, like a Rangemaster (a broad +4 dB at 650 Hz at 100, on top of its bass cut and top-end lift): at 100 it is -7.7 dB at 80 Hz, +3.9 dB at 700 Hz and +4.8 dB at 8 kHz, and about 1 dB louder than before (use LEVEL). **RICHNESS** is now the traced Xotic EP Booster V2's JFET stage (RICHNESS turns its GAIN): mostly second harmonic (about -34 / -26 / -17 dB at 25 / 50 / 100), smoothed by the circuit's 3 kHz filter, with the circuit's one-sided clipping on hot picks. Measurements: [SIGNATURE.md](https://github.com/daverage/yafx/blob/archive/pre-gold/docs/SIGNATURE.md).
- **Smaller and lighter:** the firmware image is about 31 KB smaller, and 25 KB more of the fast RAM code window is free.

[Pedal controls](SOUNDS-AND-CONTROLS.md) · [MIDI](MIDI.md)

## OpenPocket v98 · build 998

- New pitch type POG OCTAVE HQ: a POG-inspired polyphonic octave with DRY, OCT -1, OCT +1, OCT +2 and CHARACTER. A finer 46-band bank keeps chords from warbling on the +1; CHARACTER adds the POG's organ-like colour. Details in [PEDALS.md](PEDALS.md#pog-octave-hq-pit-v98-a-pog-inspired-polyphonic-octave) and [research/POG-OCTAVE.md](https://github.com/daverage/yafx/blob/archive/pre-gold/docs/research/POG-OCTAVE.md).
- POLY OCTAVE HQ and POLY OCT FUZZ sound exactly as before.
- Delay and reverb run their filters at half rate by default; delay, reverb and the shimmer use less memory.
- The editor re-reads the pedal's controls when a type gains a parameter, even if the firmware version is unchanged.
- Code-review fixes: a two-core race in delay and reverb, lower load on several blocks.

[Pedal controls](SOUNDS-AND-CONTROLS.md)

## OpenPocket v97 · build 997

- Save two or three scenes per patch. Each scene recalls effect states, parameters, Valve settings and patch level. Delay and reverb tails carry over when TAILS is on.
- On the pedal, open Scenes from PLAY with HOME, FX, then PUSH. Set Scene Count to 2 for A/B switching, or 3 for A/B/C. Scene C stays saved when hidden. Hold CAB to cycle footswitch modes on a scene-enabled patch.
- The PLAY screen shows the active scene and patch level. The web editor puts scene selection above the signal chain and groups patch and footswitch controls beside the effect editor.
- Strings Octave and Choir Octave use the pad's existing octave voices. Octave Mix adjusts their level.
- Poly Shifter uses the Poly Octave HQ voices at exact octaves. Older patches using Drop Tune open with the pitch block bypassed.

[Pedal controls](SOUNDS-AND-CONTROLS.md)

## OpenPocket v96 (build 996)

In build 996 the synths are rebuilt so that none of them guesses which note you play. Each one is built straight from the guitar's own waveform, as SQUARE SYNTH and POLY OCTAVE HQ always were. They follow picks, bends, slides and mutes with no tracking delay, and the chord types play chords. POLY SHIFTER now works the same way, and a new DROP TUNE gives drop tuning on a standard-tuned guitar. The rest of v95 is kept.

## SYNTH block

| Type | What it is | Controls |
|---|---|---|
| BANK ORGAN | Drawbar organ (16′ 8′ 4′ 2⅔′ 2′) from POLY OCTAVE HQ's 26 bands. PERC restarts on each pick. Pair it with MOD ROTARY. | REGISTER (JAZZ, FULL, GOSPEL, CHURCH), PERC, SUSTAIN, TONE, LEVEL |
| STRINGS | Bowed pad with an ensemble chorus | TONE, ATTACK, RELEASE, CHORUS, LEVEL |
| CHOIR PAD | The string pad through three vowel formants | VOWEL (AH OH OO EH EE), ATTACK, RELEASE, CHORUS, LEVEL |
| BRASS | Brass section: the filter opens on the pick, then settles | TONE, BITE, RELEASE, WIDTH, LEVEL |
| PIPE ORGAN | Stops from 16′ to 1′ | STOPS (FLUTES, DIAPASON, FULL, MIXTURE), SWELL, RELEASE, TONE, LEVEL |
| SQ BRASS, SQ BASS, SQ FLUTE | SQUARE SYNTH's own square and sub, shaped into a brass lead, a bass or a flute. SQ FLUTE's breath is on ENVELOPE, so ENVELOPE 0 gives a clean note. | CUTOFF, RESONANCE, ENVELOPE, SUB, LEVEL |
| POLY OCT FUZZ | Unchanged | DOWN, UP, FUZZ, TONE, LEVEL |

The chord types process every harmonic of every string, so a chord sounds rich rather than like a clean synth. On a BlackBox one chord pad takes about half of the DSP, BANK ORGAN about a third, and the SQ voices under a tenth.

**Retired:**
- **SYNTH:** ANALOG, ARCADE, ARCADE SPLIT, INSTRUMENT, ENSEMBLE and CHOIR (the note-tracking synths, which missed notes and jumped octaves on a normal pickup).
- **SFX:** CROSS OSC and SQUARE SYNTH HQ.

A preset that uses a retired type loads with that block off, and its settings are kept. The factory synth presets 19–30 now use the new types: SQUARE LEAD, JAZZ ORGAN, STRING PAD, CHOIR AAH, BRASS SECTION, PIPE ORGAN, FULL ORGAN, CHOIR OOH, SQ FLUTE, SQ BASS, SQ BRASS and POLY FUZZ.

## OCTAVE block

- **POLY SHIFTER** now runs on POLY OCTAVE HQ's filter bank, replacing the phase vocoder. Every partial of every string moves by the interval, so chords stay clean. On a low E chord about 60 % of the output lands on the right notes, against about 8 % before.
  - Latency is a few milliseconds instead of 17.
  - Same controls as before: SHIFT −12 to +12 semitones, FINE, MIX and ATTACK.
  - The shifted voice stops near 5 kHz.
  - To tune the whole guitar down, use SHIFT −1 (E♭ standard) or −2 (D standard) at MIX 100.
- **DROP TUNE** (new) moves only the low E string's notes down, so you can play drop-D riffs on a standard-tuned guitar with the same fingering.
  - DROP sets 1–5 semitones (2 = drop D).
  - RANGE sets the highest fret counted as the low string (default 3).
  - MIX defaults to 100.
  - Limits: one pickup mixes the strings, so only notes under about A2 can be recognised as the low string. Harmonics shared with other strings move with the low note.

Preset files to load in the editor: `docs/presets/synth-showcase.json` (the synths) and `docs/presets/tunings.json` (E♭, D and C standard, drop D and drop C♯).

## Memory

Retiring the phase vocoder and the old note tracker frees about 29 KB of DSP memory and 3 KB of low RAM. The firmware is about 10 KB smaller.

## Preserved features

Build 996 keeps v95's noise suppressor, patch volume, SIGNATURE, the Fuzz Face and Rangemaster optimisations, Valve and the global settings.

Install from the [web installer](https://daverage.github.io/yafx/) and select **v96 · build 996**. The packages are `PocketX_996.fwsc` and `BlackBox_996.fwsc`.

## OpenPocket v95 (build 995)

Build 995 brings the device-tested noise suppression and independent patch volume into the published v94 firmware, fixes the editor slider fill for Patch volume and Valve controls, and adds CROSS OSC as an experimental SFX.

## Noise suppression and patch balance

- The GATE block now offers **NOISE GATE** and **NOISE SUPPRESSOR**. The suppressor combines threshold and release with mains HUM reduction and per-preset HUSH.
- The old EQ HUM FILTER and global Smart Gate Hush are migrated into the new suppressor settings when presets are loaded. Existing preset data and global settings are preserved by the store migration.
- **Patch volume** is now independent of the gate and other effects. It ranges from −15 to +15 dB in 0.3 dB steps, and can be edited on the pedal or in the browser editor.

## Experimental SFX

**CROSS OSC** tracks the input note using the existing method and shapes a synthesized voice. Its WAVE control offers square, pulse, triangle, saw, brass, string and flute modes. This is an experiment; it does not replace the existing synth instruments or trackers.

The editor now paints the orange slider fill from the current value when Patch volume and Valve controls are rendered.

## Preserved features

Build 995 retains v94's stronger SIGNATURE settings and the shared Fuzz Face / Rangemaster exponential lookup and RAM placement optimizations. Valve, boosts, Fuzz Face, global settings, and synth tracking remain available.

Install from the [web installer](https://daverage.github.io/yafx/) and select **v95 · build 995**. Packages are `PocketX_995.fwsc` and `BlackBox_995.fwsc`.

## OpenPocket v94 (build 994)

Build 994 makes SIGNATURE's FOCUS, RICHNESS and PUNCH controls more pronounced on Donner Pocket X and M-VAVE BlackBox. It retains SIGNATURE from [v93](https://github.com/daverage/yafx/blob/archive/pre-gold/docs/WHATS-NEW-v93.md), the boost performance improvements, and independent Valve output Level.

## Wider SIGNATURE ranges

- **FOCUS** now reaches a −8 dB low shelf at 230 Hz and a +4.8 dB high shelf at 2.8 kHz, up from −5 / +2.4 dB. The shelf frequencies stay the same.
- **RICHNESS** adds three times the second-harmonic coloration. It keeps the same bounded shape, filtering and input-level dependence; quiet notes remain cleaner than strong notes.
- **PUNCH** has three times the gain coefficient and a 70 ms slow envelope instead of 45 ms. Picks receive a stronger, longer lift, returning to unity on sustain.
- **BODY** and **LEVEL** retain their ranges. BODY 50 is neutral; BODY 0 cuts the low mids by 4 dB. LEVEL 50 is 0 dB.

The default control values remain BODY 60, FOCUS 55, RICHNESS 25, PUNCH 30 and LEVEL 50 (0 dB). Existing presets retain their values and will sound stronger after updating; lower FOCUS, RICHNESS or PUNCH if needed. No preset format change is required.

## Measured response

These software measurements use the firmware's DSP and math library at 44.1 kHz, with a 440 Hz sine at 0.12 peak (−18.4 dBFS). All other controls are 0, and LEVEL is 50. BODY 0 therefore includes its low-mid cut. Punch is measured after a sudden note onset, relative to PUNCH 0.

| Control setting | 0 | 25 | 50 | 100 |
| --- | ---: | ---: | ---: | ---: |
| RICHNESS: second harmonic / fundamental | ≈0% | 1.85% | 3.70% | 7.40% |
| PUNCH: peak extra gain | 0 dB | +1.49 dB | +2.75 dB | +4.84 dB |

Pedal DSP load and listening tests still need hardware measurement. This change adjusts coefficients and retains the existing per-sample processing structure.

## Install

Open the [web installer](https://daverage.github.io/yafx/) in desktop Chrome or Edge and check **v94 · build 994** under Available firmware. Back up your presets with the editor, connect the powered pedal over USB and click **Install**. Keep power and USB connected until the installer verifies **PocketX_994** or **BlackBox_994** after restart.

Packages are `PocketX_994.fwsc` for Donner Pocket X and `BlackBox_994.fwsc` for M-VAVE BlackBox.

[Build and installation guide](BUILDING.md) · [SIGNATURE model guide](PEDALS.md#signature-bst) · [Preset editor](https://daverage.github.io/yafx/editor.html)

## OpenPocket v93 (build 993)

Build 993 adds **SIGNATURE** to PRE / BOOST on Donner Pocket X and M-VAVE BlackBox. It also includes the lower-cost Fuzz Face and Rangemaster processing and independent Valve output Level introduced in [v89](https://github.com/daverage/yafx/blob/archive/pre-gold/docs/WHATS-NEW-v89.md).

## SIGNATURE boost

- **BODY** shapes the low mids around 350 Hz.
- **FOCUS** tightens the bass and adds high-frequency definition.
- **RICHNESS** adds restrained, JFET-inspired second-harmonic coloration.
- **PUNCH** lifts the pick attack and returns to unity gain on sustain.
- **LEVEL** adjusts output from −12 to +12 dB independently of the coloration.

The default voicing is BODY 60, FOCUS 55, RICHNESS 25, PUNCH 30, and LEVEL 0 dB. Select SIGNATURE in PRE / BOOST on the pedal or in the editor. Valve remains independently switchable before PRE / BOOST, with its own Drive and Level controls.

The host-based DSP estimate for SIGNATURE is 5.9%. The under-5% target still needs measurement on BlackBox hardware. See the [model controls and design](PEDALS.md#signature-bst).

## Install

Open the [web installer](https://daverage.github.io/yafx/) in desktop Chrome or Edge. The normal installer now offers **v93 · build 993**, without a test-channel link. Connect the powered pedal over USB, click **Install**, and keep power and USB connected until the installer verifies **PocketX_993** or **BlackBox_993** after restart.

Packages are `PocketX_993.fwsc` for Donner Pocket X and `BlackBox_993.fwsc` for M-VAVE BlackBox. Back up your presets with the editor before updating.

## Verification

Both published model packages match their manifest sizes and SHA-256 checksums. The firmware builds successfully, and SIGNATURE DSP and editor checks pass. The host suite completes with the same two poly-octave sweep warnings and seven delay-tail flags as v89. Optional browser checks require Playwright; hardware DSP measurements remain pending.

[Build and installation guide](BUILDING.md) · [Pedal controls](SOUNDS-AND-CONTROLS.md) · [Preset editor](https://daverage.github.io/yafx/editor.html)

## OpenPocket v89 (build 989)

Build 989 reduces Fuzz Face DSP load, shares the transistor lookup table with Rangemaster, and adds independent Valve output Level to the public firmware. It supports Donner Pocket X and M-VAVE BlackBox.

## Boost DSP load

Fuzz Face and Rangemaster look up the transistor junction curves while their circuit solvers continue to update pickup and capacitor states from the input. Fuzz Face retains 2× oversampling, germanium and silicon settings, bias, and guitar-volume cleanup. Rangemaster retains PICKUP and BODY.

The table compares median total DSP load in the pre-release tests on one BlackBox running on one core. Settings were matched within each comparison. The readings used live input without a fixed playback signal.

| Setup | Before | With lookup table |
| --- | ---: | ---: |
| Fuzz Face alone, high-FUZZ silicon patch | 49% | 39% |
| Same Fuzz Face patch with Valve | 56% | 49% |
| Rangemaster alone, all controls at 50 | 14% | 13% |

The isolated Rangemaster block profiler read 11% with both builds, so its measured gain on the pedal was small. All effects off read 2%.

## Valve output Level

Set **Level** from −12 to +12 dB in 0.5 dB steps while keeping the same Drive. Tap **FX** from the Valve Drive page, then turn **PARA** to set Level. On a connected pedal, the preset editor shows the Level control under **Sound → Valve**. Older presets load at 0 dB Level.

## Install

Open the [web installer](https://daverage.github.io/yafx/) in desktop Chrome or Edge. Connect the powered pedal over USB and check that **Available firmware** shows **v89 · build 989**. Keep USB and power connected until the installer verifies the restart. The package names are `PocketX_989.fwsc` for Donner Pocket X and `BlackBox_989.fwsc` for M-VAVE BlackBox.

[Build and installation guide](BUILDING.md) · [Pedal controls](SOUNDS-AND-CONTROLS.md) · [Preset editor](https://daverage.github.io/yafx/editor.html)

## OpenPocket v81 (build 981)

Build 981 adds a per-preset Valve input stage, Valve footswitch assignments, and a Global settings menu on the pedal. It runs on the Donner Pocket X and M-VAVE BlackBox.

## Valve input stage

- Valve models a single 12AX7 stage ahead of the reorderable effects. It can run alongside any COMP model.
- **Drive** adds 0 to +24 dB inside the model. Automatic output compensation keeps the level closer to the bypassed signal. The default is off at +12 dB.
- Saved presets that used **COMP → VALVE** retain their Valve on/off state and Drive. Existing COMP footswitch assignments and gestures on those presets follow Valve to its new location. COMP opens as SQUASH, switched off, so you can choose a compressor when you want one.
- On the pedal, tap **FX** until **VALVE INPUT** appears. Turn **PARA** for Drive and press it to switch Valve on or off. Hold **PARA** to open SAVE and press it again to confirm.

### Valve Level in current source builds

Current source builds add independent **Level** after the valve stage, from −12 to +12 dB in 0.5 dB steps. Tap **FX** again from Drive to select Level and turn **PARA** to adjust it. Older presets load at 0 dB Level. In the editor, the Level slider appears when the connected firmware supports it (editor protocol 11 or later). Use `make package` and `make serve` to try a local firmware build, or `make sim` to try the controls and audio without a pedal.

## Footswitches and the editor

- Hold **CAB** to enter **STOMP** mode. Hold either footswitch and tap **FX** until **VLV** appears in its assignment. Save the preset to keep the assignment.
- Expand **Valve** in the editor’s **Sound** tab for on/off and Drive. Expand **Footswitches** to choose press, double-tap and hold actions. Valve is available for all three, and an assigned Valve switch shows its state in **Stage** view.

## Global settings on the pedal

Hold **HOME** for the tuner, release it, then hold it again to open **GLOBAL**. Turn **PARA** to select a row, press to edit, turn to adjust, and press again to confirm.

- **Output EQ** opens all five bands (80 Hz, 250 Hz, 1 kHz, 3.5 kHz and 9 kHz), with ±12 dB in half-dB steps.
- The main list includes **Input High-Pass**, **Smart Gate Hush**, **Limiter**, **Tails**, **Tuner Lights** and **Button Lights**. Smart Gate Hush works when the active preset uses Smart Gate.
- Changes apply live across presets. Press **HOME** from EQ to go back, then press **HOME** from the main list to save and exit. **Diagnostics** is the last item in Global. Adjust **reference A** by turning PARA in the tuner, and hold **FX** for MIDI and USB audio settings.

The web editor’s **Global** panel edits the same settings. The simulator supports the new screens and applies Global audio settings while playing a loop, file or audio input.

## Install or try it

Use the [browser installer](index.html) in desktop Chrome or Edge. Connect your powered pedal with a USB data cable, allow MIDI access, and click **Install** when the page shows **v81 · build 981**. Wait for the pedal to restart and the installer to report **PocketX_981** or **BlackBox_981**. For local builds, use `make package` followed by `make serve`. [Build and installation guide](BUILDING.md)

Run `make sim` to try the controls and audio on your computer. [Simulator guide](SIMULATOR.md)

## What's new in OpenPocket v76: boosts and fuzz you can play, acoustic tools, a better tuner

Changes since v73. What is measured on a pedal and what is only measured on the host is stated for each item; the pending hardware checks are at the end.

## A new BST (PRE / BOOST) block

Ten blocks now. BST sits right after the gate and holds the boosts:

- **RANGEMASTER, EP BOOST, MAXIMIZER** moved here from SPECIAL FX; saved presets are converted when read.
- **FIXED WAH** is new: a Vox-style wah parked at one position. Its Q follows published measurements of Vox-style wahs (not a V847 itself).
- **ENHANCE** moved here too (BETTER and a LOUDER 0 to +12 dB boost).
- **FUZZ FACE** is new: the Dallas Arbiter circuit solved sample by sample (two transistors, the feedback resistor, the pickup loading), germanium or silicon. It cleans up when you turn the guitar's volume down, which a clipper cannot do. Controls FUZZ, VOLUME, PICKUP, BIAS, TRANSISTOR. The germanium values were fitted to the published bias, not measured on a unit. On a BlackBox it takes about 30 to 40 % of the DSP time (read with no guitar plugged in, so it may be higher while playing).
- **ACOUSTIC PRE** is new, for a piezo pickup into a PA or a recorder: LOW CUT, DEQUACK (a quack dip, a treble shelf and an extra dip on the pick attack only), BODY, a feedback NOTCH, LEVEL.

BST can sit on a footswitch in STOMP mode and is reached with the FX button.

## SPECIAL FX: ACOUSTIC DRIVE

A drive voiced for a piezo: it takes the bass and fizz off before a soft clipper, runs the clipper at twice the sample rate (aliasing measured at -77 dB, against -38 dB without), and blends the dry guitar back, delay-aligned so the blend does not comb. DRIVE, BLEND, PIEZO, TONE, LEVEL.

The acoustic settings are starting points from the research (docs/research/ACOUSTIC-BOOSTS-RESEARCH.md), not tuned on a real piezo.

## Pitch and tuning

- **POLY SHIFTER** (OCTAVE block): a phase-vocoder shifter for chords. About 26 % of the DSP time on a BlackBox, 17 ms of delay.
- **A new tuner**: 25 Hz to 1.5 kHz (a 5-string bass's low B is 31 Hz), with a phase refinement that removes the small error a string's inharmonic partials cause; the A reference is on the knob. Lights: blink, needle or strobe, or off. Tested on synthetic strings only.
- **HUM FILTER** (EQ block): a true notch at 50 Hz, 60 Hz or AUTO.

## Staying inside the DSP budget

- **Load shedding**: when four or more blocks run over 85 %, the heaviest is switched off, up to three, then BYPASS. The screen says SHED; the editor shows the tile hatched with a Bring back button. Working on a BlackBox.
- **Tails**: a delay or reverb you switch off plays out (3 s and 6 s), if the TAILS setting is on.

## Global settings, gestures, editor

- **Global settings** (outside the presets): input high-pass, output EQ, limiter, TAILS, smart-gate HUSH, tuner lights.
- **Footswitch gestures** in STOMP mode: double tap and hold on each switch, per preset (blocks, BYPASS, tuner, next / previous preset, STOMP / PATCH).
- **Web editor** (protocol 9): a Stage view for a phone or tablet, the Global panel, a Footswitches row.
- **New factory bank**: 52 presets. The "RETIRED TYPE" messages are gone.
- **Levels**: every effect type now sits within about 1 dB of the plain guitar at noon settings. The synths are 6 to 17 dB quieter than before at the same knobs; raise their LEVEL if a pad should sit above the guitar.

## Before you update

- **The first save** on this firmware converts the preset store to format 7, which older firmware cannot read. Export your presets from the editor first.
- Update with the web installer or `node tools/op.mjs flash --dry-run` first; see the [recovery guide](RESCUE.md) if a pedal loops.

## Not yet checked on a pedal

The tuner with a real guitar and bass, the footswitch gestures and the tuner lights by hand, the Global panel by ear, the Stage view on a phone, a preset save (format 7), listening to FIXED WAH, POLY SHIFTER, FUZZ FACE and the two acoustic effects, and the DSP load of ACOUSTIC PRE and DRIVE. Everything above passes the host tests (`make test`).

## What's new in OpenPocket v49: a clean HQ octave, a new note tracker

The details and every measurement are in [NOTE-TRACKING.md](https://github.com/daverage/yafx/blob/archive/pre-gold/docs/archive/NOTE-TRACKING.md).

## The HQ octave without the gargle, at half the DSP

POLY OCTAVE HQ, STRINGS HQ, CHOIR HQ, ORGAN HQ, CHURCH ORGAN HQ and POLY OCT FUZZ share a new band bank: 29 bands from 60 Hz to 2 kHz, running at a quarter of the rate.

- **What was wrong:** v48's bands were wider than a guitar note's harmonic spacing above a few hundred Hz. Doubling several partials together made the octave gargle, warble and drop out.
- **Single notes:** now come out much cleaner. On the host, 91% of the octave's energy lands where it should, against 85%; at 440 Hz it's 99.7% against 93%.
- **Octave down:** chords and repicks are more even.
- **DSP:** the cost roughly halves. On the pedal, STRINGS HQ dropped from 59% to 34% of a core and POLY OCT FUZZ from 70% to 35%.
- **Levels:** the octave voices stay within about 1 dB of v48.

## Trumpet and cello follow your playing

TRUMPET, TRUMPET MODEL, CELLO and CELLO SECTION now find notes with a new tracker built on the same band bank. It pairs harmonic analysis with a check on the waveform itself for the low strings.

| Notes right | v48 | v49 |
| --- | ---: | ---: |
| GuitarSet solo takes (real guitar pickup, annotated) | 68% | 85% |
| Your M-VAVE recording | 54% | 78% |
| Your low-string riffs | 44% | 84% |

Half the notes reach the right pitch within about 8 ms of the pick, and 90% within about 41 ms. v48 needed 16 ms and 79 ms. One note at a time, as before. On the pedal the voices use 27–40% of a core.

## The cello answers sooner

CELLO's bow now starts faster, and the string is already moving when the bow catches it. CELLO SECTION skips most of each recording's slow bow-in. The first sound now comes 10–54 ms after the pick for CELLO, against 43–227 ms before, and 25–39 ms for CELLO SECTION, against 37–61 ms. The bowed note still swells to full level over a few hundred ms.

## Louder HQ octaves, a brighter trumpet

- **POLY OCTAVE HQ:** its octave voices were about 10 dB (up) and 3 dB (down) under the dry guitar, as they had been in v48. They now match the standard POLY OCTAVE.
- **TRUMPET:** now plays its loud (fortissimo) recordings for everything but the gentlest picks. The soft recordings are close to pure tones, which made it sound like a flute. TONE is fully open from the middle up.

## HQ synths that track, a steady 2'

- **BASS SYNTH HQ, PWM SYNTH HQ and SQUARE SYNTH HQ** now follow the new tracker. On the owner's low-string riffs, 84% of notes are right, against 61% with their old tracker. They use about 21% of a core, against about 10%. The standard BASS SYNTH, PWM SYNTH and SQUARE SYNTH stay the light options.
- **CHURCH ORGAN HQ's 2'** no longer warbles: it comes from the band bank, as the 4' and 16' do.

## Steadier under chords

- **Accidental chords:** a second note under TRUMPET, CELLO SECTION or the HQ synths makes them jump about 40% less (measured on GuitarSet's comping takes).
- **BASS SYNTH HQ:** its lower sub no longer drops below 35 Hz, where a low E's would be 20.6 Hz.

## No squeak on the cello's attack

A low note could speak for a moment on one of its high partials before its fundamental settled, which the bowed CELLO played as a squeak. The tracker now waits 7 ms before a high candidate may start a note, and lets the fundamental take over at once when it arrives.

## The octave bank rests when its voices are off

STRINGS HQ, CHOIR HQ, the HQ organs, POLY OCT FUZZ and the HQ PITCH octaves ran their band bank even with every octave level at zero. It now stops 64 samples after the last voice reaches zero and clears its state. A voice turned back up starts from silence and builds up with the bands over 10–17 ms, so it fades in instead of stepping in on stale filter state. On the pedal (BlackBox, AMP and CAB off), STRINGS HQ with OCT at 0 uses 14% of a core instead of 34%.

## A new TRUMPET

TRUMPET sounded more like a flute. Its VSCO recordings had about half a real trumpet's brightness. v49 rebuilds it from the University of Iowa's non-vibrato trumpet recordings (mf and ff, sounding E3, C4 and C5):

- **The attack is the recording.** Each note keeps its recorded attack, up to 20 ms past where the attack ends.
- **The sustain is synthesised.** Up to 64 harmonics are fitted to the recording just before the splice, so the 20 ms crossfade meets the same waveform. Their levels come from the recording's steady part. The result is one loop of a whole number of cycles, within 1 cent of the recording's pitch.

The existing sample player plays it, so TRUMPET still uses 20% of a core. The held tone's brightness is within 4% of the recordings' (1,290–1,490 Hz). The old trumpet's was 830–920 Hz. The trumpet data shrank from 95,057 to 24,628 bytes, so the firmware image is 70 KB smaller. Picks below a quarter strength use the mf take. That is 14–31% of the picks in the owner's recordings, mostly light or legato ones; normal picks use ff. Pick to trigger is 10–19 ms and trigger to sound 4–5 ms (host, plucked DI).

## TRUMPET MODEL plays above the 9th fret

The owner found that TRUMPET MODEL did not play past the 9th fret of the G string. The tracker had the right pitch on every fret; the brass model itself stopped oscillating. Above sounding C5 its lip needed more blowing pressure than expression gave, and above G♯5 it fell silent even at full expression (plucked level −19 dB at fret 8, −45 dB at fret 12, −62 dB at fret 15). As for a player, the blowing pressure now rises 1.5 times an octave above sounding E4 (`PXA_BR_P0`, `PXA_BR_PUP`), with the extra level taken back out. The pitch table was re-solved (`acoustic_test --calibrate`). Plucked notes from the open G string to fret 15 now come out at −19.5 to −20.5 dB and in tune. The voice's level against BRASS was matched again.

## Also in v49

STOMP mode and the four acoustic types from v48 are included (see [WHATS-NEW-v48.md](https://github.com/daverage/yafx/blob/archive/pre-gold/docs/WHATS-NEW-v48.md)).

## What's new in OpenPocket v48: STOMP mode, trumpet and cello played from the guitar

## STOMP mode: footswitches that switch effects

**Hold CAB** (0.8 s) to change between PATCH mode (the footswitches change presets, as before) and STOMP mode. In STOMP
mode each footswitch switches what the preset assigns it: a block on or off, or **BYPASS** (the dry guitar with the DSP
off; the footer turns red). Both footswitches together still open the tuner. Presets do not change in STOMP mode: hold
CAB again to go back to PATCH.

To assign a footswitch: in STOMP mode, hold it and press a block button (MOD, AMP, CAB, DLY, REV), or press FX to step
through DRV, SFX, SYN, PIT, CMP, GT, EQ, BYPASS and nothing. The footer on PLAY shows both (`STOMP   L: DRV   R: BYP`).
The assignment belongs to the preset: hold PUSH to save it with the preset. STOMP mode itself is kept in the flash with
the next save (switching modes never writes the flash, so it never mutes the sound). The web editor's protocol can read
and set both (`FOOTSWITCH`, protocol 5: [EDITOR-PROTOCOL.md](EDITOR-PROTOCOL.md)); the editor page has no control for it
yet.

A short CAB press still opens the CAB page, now at its release (as PUSH, HOME and FX do), since it can be held.

## Trumpet and cello played from the guitar

Four new SYN types play an instrument from your guitar instead of reshaping the guitar's sound. The pedal follows the
note you play (one note at a time), with its bends, slides and slurs, and turns your pick strength and the string's
level into the instrument's dynamics. The research, the host prototype and its measurements are in
[REALISTIC-INSTRUMENT-SYNTHESIS.md](https://github.com/daverage/yafx/blob/archive/pre-gold/docs/research/REALISTIC-INSTRUMENT-SYNTHESIS.md) and
[REALISTIC-INSTRUMENT-PROTOTYPE.md](https://github.com/daverage/yafx/blob/archive/pre-gold/docs/research/REALISTIC-INSTRUMENT-PROTOTYPE.md).

| Type | What it is | Register at OCTAVE 0 |
| --- | --- | --- |
| TRUMPET | recorded trumpet (VSCO 2 CE, CC0), soft and loud, 3 roots | an octave above the guitar |
| TRUMPET MODEL | physical model of lips and a brass bore (after STK Brass) | an octave above the guitar |
| CELLO | physical model of a bowed string and a cello body (after STK Bowed) | the guitar's pitch |
| CELLO SECTION | recorded cello section (VSCO 2 CE, CC0), soft and loud, 3 roots | the guitar's pitch |

Settings: OCTAVE (−1 / 0 / +1), then TONE or BRIGHT or BOW, DYNAMICS or VIBRATO, RELEASE, and DRY (clean guitar mixed in).
The full list is in [SOUNDS-AND-CONTROLS.md](SOUNDS-AND-CONTROLS.md).

## How it follows the guitar

- **The note** comes from the HQ tracker that BASS SYNTH HQ uses, run twice: on its own low band, and on 200 Hz to
  1 kHz for notes above about 300 Hz, where the low band's filters bury the note. On the host, the bundled lead loop
  came out 26 of 27 notes right against its transcription (the miss is a note that overlaps the one before).
- **A new pick** is heard in the attack's click, so a softer repick of a ringing string still starts a new note.
- **Latency:** the instrument starts once the pitch is locked, about 30 to 60 ms after the pick on the host (longer on
  the low E). Use DRY to keep the guitar's own attack under it.
- **Chords** are not followed: play single notes.

## What it costs

- Flash: 152 KB of samples (8-bit mu-law; trumpet at 22.05 kHz, cello section at 11.025 kHz).
- RAM: none added. The voices share the SYN block's existing buffers.
- DSP time has not yet been measured on the pedal. PING and the DSP load page show it. If a preset with one of these
  types and a heavy amp runs out of time, turn other blocks off.
- The Bluetooth test image has no room for the samples: there, TRUMPET and CELLO SECTION play the models.

Presets, other sounds and their indices are unchanged. The new types come after POLY OCT FUZZ.

# YAFX user manual

How to play, edit and look after a Yet Another FX pedal (Donner Pocket X or M-VAVE BlackBox running YAFX 0.19.15). It covers the buttons and what they do together, every page on the pedal, the web editor, MIDI and USB, and what to do when something goes wrong.

Contents: [1 The pedal](#1-the-pedal) · [2 Playing](#2-playing) · [3 Editing a sound](#3-editing-a-sound) · [4 Saving and presets](#4-saving-and-presets) · [5 Footswitches](#5-footswitches) · [6 Scenes, paths and patch volume](#6-scenes-paths-and-patch-volume) · [7 Valve input](#7-valve-input) · [8 Tuner](#8-tuner) · [9 Global settings](#9-global-settings) · [10 MIDI and USB](#10-midi-and-usb) · [11 Web editor](#11-web-editor) · [12 Installing and updating](#12-installing-and-updating) · [13 If something goes wrong](#13-if-something-goes-wrong) · [Effects reference](#effects-reference) · [Button cheat sheet](#button-cheat-sheet)

The screenshots are the pedal's real 240 x 240 screen, captured from the [simulator](SIMULATOR.md) running the firmware.

## 1 The pedal

| Control | Where | What it is |
|---|---|---|
| **Left / right footswitch** | bottom | previous / next preset (or stomp and scene actions, see [Footswitches](#5-footswitches)) |
| **PARA (knob and PUSH)** | beside the screen | turn to choose or change; press (PUSH) to open, edit or confirm |
| **HOME** | button | back to PLAY; on PLAY the patch list. Hold for the tuner, hold again for Global. With another button: a [shortcut](#shortcuts-with-home) |
| **FX, MOD, AMP, CAB, DLY, REV** | buttons | press to select an effect block, hold to edit it (table below) |
| **MASTER** | knob | output volume |

The six block buttons keep the names printed on the case, but they stand for YAFX's blocks. As delivered:

| Button | Its blocks |
|---|---|
| FX | Gate, Boost / Preamp, Dynamics, Special FX, EQ, Valve |
| MOD | Modulation |
| AMP | Synth |
| CAB | Pitch |
| DLY | Drive / Fuzz |
| REV | Filter |

- **Press**: selects the button's block on PLAY. Press again for the next block on the same button, along the chain, with Valve last. If an effect's page is open, the press opens the page of the next block instead.
- **Hold** (0.5 s): opens the page of the selected block.
- The button's light is on while any of its blocks is on.

To switch a block on or off, use a footswitch ([Footswitches](#5-footswitches)) or ON / OFF at the top of the block's page.

**Choosing the blocks of each button:** in the web editor, open **Global → Pedal buttons** and pick a button for each block. A button can have several blocks, or none. It is one setting for the whole pedal, not for each patch. A block on no button is still there: turn PARA to select it. Valve has no tile, so give it a button if you want to edit it on the pedal.

### Shortcuts with HOME

Press the two together, in either order:

| Buttons | What it does |
|---|---|
| HOME + PUSH | BYPASS: the dry guitar; again to come back |
| HOME + CAB | the footswitch mode: PATCH, STOMP, SCENE |
| HOME + FX | MIDI and USB audio page |

### The signal chain

The default order is **Gate → Boost / Preamp → Dynamics → Pitch → Synth → Filter → Drive / Fuzz → Special FX → EQ → Modulation**, with the [Valve input](#7-valve-input) stage ahead of everything. Every preset keeps its own order (you can [move blocks](#moving-a-block)). Each block holds one effect type, an on/off state and up to five settings.

### One rule for every menu

Turn PARA to move to a row, press it to edit the row or open its page. While editing, turn to change the value and press to keep it, or press HOME to put the old value back. HOME goes back from any page. Turning fast changes a value in steps of 5.

## 2 Playing

![PLAY page](manual/01-play.png)

The PLAY page shows the chain as ten tiles in signal order. A filled tile is on, a dark tile with coloured letters is off, and the outlined tile is selected. Under the tiles are the preset number and name and the type of the selected effect. Each effect has one colour, the same on the pedal and in the web editor.

Along the top: **DSP** is how much of the processor the preset uses, **Vol** is the MASTER volume, the middle shows the footswitch mode (for example Patch) and the right side shows the battery (or USB when 5 V power is connected). If the footer says **Hold to save**, the sound has been changed since it was loaded.

- **Turn PARA**: select a block.
- **Press PUSH**: open the selected block's edit page.
- **Footswitches**: next and previous preset. If you come back to a preset you edited but did not save, your edit comes back (one edit is kept).
- **HOME**: open the preset list.

![The preset list](manual/02-presets.png)

Turn PARA to browse the list and press it to load a preset. The factory presets are levelled against the dry guitar.

| Group | Slots |
|---|---|
| Clean, boost and dynamics | 01 Clean comp, 02 Studio clean, 03 Treble boost, 04 EP push, 05 Slow swell |
| Drive and fuzz | 06 Fuzz face, 07 Silicon fuzz, 08 Poly fuzz |
| Wah | 09 Env wah, 10 LFO wah, 11 Fuzz + wah |
| Modulation | 12 CE chorus, 13 Jet flanger, 14 Phase 90, 15 Uni-vibe, 16 Surf trem, 17 Rotary |
| Pitch | 18 Poly octaves, 19 Whammy +12, 20 -1 step |
| Synths | 21 Mono lead, 22 Jazz organ, 23 String pad, 24 Synth bass |
| Special effects and utility | 25 Slicer, 26 Noisy room |
| Parallel paths (0.19.0) | 27 Pad + clean, 28 Parallel fuzz, 29 Guitar + oct |
| Your own | 30 to 52: blank (gate only) for your sounds |

## 3 Editing a sound

Press PUSH on a block, or press its button (MOD, AMP, CAB, DLY, REV, or FX for the others).

![An edit page](manual/03-edit.png)

The edit page shows the effect's name, which block it is (here Drive, 7 of 10) and the DSP load. The first row is **ON / OFF**, then the **model** (which effect the block holds) and then the settings, each with its value and a bar. The page is filled with the effect's colour while the effect is on, with a red dot, and dark while it is off.

1. Turn PARA to the row you want.
2. Press PUSH to edit it. The value shows < and > arrows.
3. Turn PARA to change it. Fast turns move in steps of 5.
4. Press PUSH to keep the value, or HOME to put the old one back.

Choosing a different **model** changes which effect the block holds and how many settings it has. What each effect does is in the [effects reference](#effects-reference); the "?" beside every setting in the web editor explains it too.

### Moving a block

On PLAY, **double-click PUSH** to grab the selected block. Turn PARA to move it along the chain and press PUSH to drop it. HOME puts it back where it was. Save the preset to keep the new order.

![Moving a block](manual/04-move.png)

### The overload guard

If the preset asks too much of the processor (above about 85 % load, or three late audio blocks within about a second), the pedal switches off the heaviest effect so the sound does not click. The page shows the DSP load in red and a notice. Switch off or change an effect, or press PUSH in Diagnostics to try again. It restores a shed block by itself after about 2 seconds of calm load. The editor's DSP meter turns red when late blocks happened in the last 10 seconds, and its "may not fit" warning appears from 75 % load.

## 4 Saving and presets

**Hold PUSH for 0.8 s** on PLAY to open SAVE.

![The save page](manual/05-save.png)

Turn PARA to choose the slot (1 to 52; the current preset is offered first and the screen shows the name of the sound that will be replaced), press PUSH to save, HOME to cancel. A sound saved to another slot keeps its name; rename it in the web editor. At the very end of the list **RESTORE FACTORY** puts the current slot back to its factory sound.

- The pedal starts on the slot you saved last.
- Presets are stored in flash in two copies, so a power cut during a save keeps the previous version. They survive firmware updates.
- Saving mutes the sound for about 0.1 s.
- The block order, footswitch mode and assignments, scenes, paths and patch volume are saved with the preset.

## 5 Footswitches

![Footswitches](manual/09-footswitches.png) ![A footswitch's page](manual/15-footswitch-setting.png)

Press **HOME + CAB** together to cycle the footswitch mode: **PATCH → STOMP → SCENE** (SCENE only on a patch with scenes switched on). The footer of PLAY shows the mode, for example `STOMP   L: VLV   R: BYP`. The mode is saved with the preset.

| Mode | Left footswitch | Right footswitch |
|---|---|---|
| PATCH | previous preset | next preset |
| STOMP | what you assign to it: any setting, effect, Valve, path, bypass or scene | the same, with its own assignment |
| SCENE | previous scene | next scene (A to C, wrapping) |

- **Both footswitches** open the tuner (the first changes the preset at once, as always; the second, within about 0.15 s, changes it back and opens the tuner). Press any switch to leave. In SCENE mode use **hold HOME** instead.
- **Any setting on a footswitch:** open Patch settings → Footswitches → **LEFT** or **RIGHT**.
  - **CONTROL**: a block, VALVE, VOLUME (the patch volume), BYPASS, PATH A, PATH B or, on a patch with scenes, SCENE A, B or C.
  - **SETTING** (a block or Valve): ON / OFF or any of its settings.
  - **CHANGE TO**: the value the switch moves the setting to.
  - **ACTION**: **LATCH** changes it at a press and back at the next. **MOMENTARY** changes it only while you hold the switch.
  - The switch plays on top of the preset. The saved value stays as it is, and the preset does not become edited by playing it. If you turn that setting yourself, or change scene, a latched switch is off again. A momentary switch uses press and release, so it has no double tap or hold. Each switch controls one setting; to change several at once, put a scene on it.
  - Example: Drive, GAIN, CHANGE TO 85, MOMENTARY gives a push for a solo line that ends when you lift your foot.
- **Quick assignment:** in STOMP mode hold a footswitch and tap a block button. MOD, AMP, CAB, DLY and REV step through their own blocks. Tapping FX cycles through Valve, all ten blocks, BYPASS, momentary Whammy (WHM) and unassigned. Save the preset to keep the assignments.
- **BYPASS** (also HOME + PUSH, in any mode): the dry guitar with every block off. The footer turns red (BYPASSED). Press again to return.
- **Momentary Whammy:** switch on WHAMMY in the Pitch block, set SHIFT (for example +12) and GLIDE, and assign **WHM** to a footswitch in STOMP mode. Press to slide to the interval, hold to sustain it, release to glide back. In the editor choose **Whammy (momentary)** under Sound → Footswitches.
- **Momentary Feedback:** FEEDBACK in the Special block takes the same assignment.
- **Double tap and hold:** the Footswitches page (Patch settings → Footswitches) gives each switch a double-tap and a hold action, available in STOMP and SCENE mode. The choices are NEXT PATCH, PREV PATCH, TUNER, SWITCH MODE, BYPASS, VALVE, A/B SWAP, PATH A, PATH B, any block, and OFF. DEFAULT is NEXT PATCH for a double tap and OFF for a hold. Press PARA on a row, turn to choose, press to keep; hold to save.

## 6 Scenes, paths and patch volume

From PLAY press **HOME**, then **FX**: the Patch page.

![The Patch settings page](manual/08-patch.png)

- **Volume:** balances this preset against the others, -15 to +15 dB in 0.3 dB steps (50 = 0 dB). It is independent of any effect.
- **Scenes:** turn them on in the web editor's Sound page (it copies the current sound to A, B and C). A scene has its own on/off states, settings, Valve level and patch volume; models and routing are shared (a scene may change the effect type within a block since 0.19.0). Set **Scene Count** to 2 to use only A and B. A, B and C can always be recalled from the editor; on the pedal use SCENE mode.
- **Footswitches:** the double-tap and hold actions described above.
- **Paths (0.19.0):** parallel routing, described in the next section.

### Parallel paths

Normally the chain is one line: every effect feeds the next. With paths switched on, the chain **splits** in two after one effect, runs **path A** and **path B** side by side, and **merges** them again further on. Use it to blend a clean signal with a pad or a fuzz, or to run an octave beside the dry guitar. Factory presets **27 Pad + clean**, **28 Parallel fuzz** and **29 Guitar + oct** are ready-made examples to start from.

![The PATHS page](manual/13-paths.png)

**Setting it up on the pedal:**

1. From PLAY press **HOME**, then **FX** for the Patch page, turn PARA to **Paths** (the row shows ON or OFF) and press PARA. The PATHS page opens.
2. On **Routing**, press PARA to switch paths on. The pedal splits after the gate and merges at the end of the chain. When you switch routing off and on again, the last layout comes back. A red dot in the header shows that routing is on.
3. Turn to **Path A** or **Path B** and press PARA to edit its level: OFF to +6 dB (0 dB is unity). Press again to keep it, or HOME to undo.
4. Edit **Split** to choose the effect after which the chain divides (AFTER GT, AFTER DYN, ...). Edit **Merge** to choose where the paths join (BEFORE an effect, or BEFORE END). Effects before the split and after the merge stay in the single chain.
5. Open any effect between the split and the merge (its block button, or PUSH on the chain). The last row of its page is **Path**, showing A or B. Select it and press PARA to move the effect to the other path. Effects outside the paths have no Path row.
6. Hold PARA to save the preset. Routing, levels and each effect's path are saved with it.

![An effect's PATH row](manual/14-path-row.png)

**While playing:** on the Footswitches page, give a double tap or a hold the action **PATH A** or **PATH B** (mutes that path until you press again or change preset), or **A/B SWAP**. In the web editor, the Sound page draws the two paths as two rows of tiles. Drag the SPLIT and MERGE markers, and drag a tile into the other row (or press Alt+up / Alt+down) to move it to the other path.

![The web editor with parallel routing on: path A above, path B below, between SPLIT and MERGE](screenshots/editor-parallel.png)

The **Parallel routing** switch and the **Path A** and **Path B** levels (with each path's share of the DSP) are beside the chain, under Patch volume.

## 7 Valve input

![The Valve page](manual/07-valve.png)

A valve-style input stage ahead of the whole chain. Press **FX** until VALVE INPUT shows under the patch name, then press PARA to open its page (or hold FX). Press PARA on the first row to switch it on or off, then turn PARA to **Drive** (0 to +24 dB) and **Level** (-12 to +12 dB in 0.5 dB steps; 0 dB is unity). Hold PARA to save. In the web editor it is under Sound → Valve.

## 8 Tuner

![The tuner](manual/06-tuner.png)

Hold **HOME** for 0.7 s, or press **both footswitches**. The output is muted while the tuner is open. The page shows the note, how far off it is in cents and an arrow that points toward in tune. It reads from 25 Hz to 1.5 kHz (a 5-string bass's low B is 31 Hz). **Turn PARA to set the reference A** (415 to 466 Hz). Press any footswitch to leave, or hold HOME again to go to Global. Tuner lights can show the tuning on the button lights (Global settings).

## 9 Global settings

![The Global page](manual/10-global.png)

Open it by holding HOME for the tuner, releasing, and holding again. These settings apply to every preset and take effect live. Press HOME to save and return to PLAY.

| Setting | What it does |
|---|---|
| Output EQ | five bands (80 Hz, 250 Hz, 1 kHz, 3.5 kHz, 9 kHz), -12 to +12 dB each |
| PA output | for playing straight into a PA or desk: CAB IR (4x12 cabinet) and ROOM REVERB with mix, decay and tone |
| Input high-pass | off, or 20 to 140 Hz, cuts steady low rumble before every effect |
| Hum filter | off, 50 Hz, 60 Hz or AUTO: notches on the mains frequency and two harmonics |
| Limiter | off, TRAINED, or a fixed ceiling from -0.5 to -12 dB |
| Leveller | evens out presets and scenes: trained or AUTO, to a target of 0 to +12 dB over your dry guitar |
| Level training | START or RETRAIN: play loud for 4 seconds, then normally |
| Tuner reference A | 415 to 466 Hz |
| Tuner lights | BLINK, NEEDLE or STROBE on the button lights |
| Button lights | turn the lights off while you play (the editor calls it Lights off) |
| Diagnostics | at the bottom of the list: DSP load, which cores ran, input meters, battery |

![Output EQ](manual/12-output-eq.png)

Details of the leveller and level training are in [SOUNDS-AND-CONTROLS.md](SOUNDS-AND-CONTROLS.md#leveller-v107).

## 10 MIDI and USB

![The MIDI page](manual/11-midi.png)

Press **HOME + FX** together to open the MIDI page: **Channel** (OMNI or 1 to 16), **Send** (whether the pedal sends its own changes), **USB audio**, and **Reamp** with its in and out levels. Program Change 0 to 51 loads slots 1 to 52; Control Change sets the sound and MASTER is CC 7. The pedal also sends Program and Control Change for what you do on it. The full table of CC numbers, USB audio and reamping are in [MIDI.md](MIDI.md) and [USB-AUDIO.md](USB-AUDIO.md).

## 11 Web editor

Open [the editor](https://daverage.github.io/yafx/editor.html) in Chrome or Edge on a computer, or Chrome on an Android phone, and press **Connect**. It shows the pedal's sound live and everything you change appears on the pedal.

![The web editor: preset list, scenes, the signal chain and the Fuzz Face settings](screenshots/editor-scenes.png)

**Over USB** (the reference way): connect the pedal with a USB-C cable that carries data.

**Over Bluetooth** (alpha, since 0.19.7): set **BLUETOOTH** to ON on the pedal's MIDI page, save and power-cycle, then press **Connect over Bluetooth** in the editor and pick YAFX. On a Mac you can also pair the pedal in Audio MIDI Setup and use the ordinary Connect. Bluetooth has no pairing, so anyone in range could change your presets while it is on: turn it off when you are done. The firmware cannot be updated over Bluetooth, and the first read of the effects takes several seconds. Details: [MIDI.md](MIDI.md#web-editor-over-bluetooth-0197-untested-on-hardware).

**As an app:** Chrome and Edge offer **Install app** in the editor's header. Installed, the editor opens full screen from your home screen or Start menu, and loads without a network (it still needs the pedal to show anything).

**On a phone:** the editor has a bottom bar (Presets, Sound, MIDI). The signal chain, the preset list and the Stage view fit the screen; with parallel routing on, the chain scrolls sideways. Every control is at least 44 px high under a finger. Screen readers are supported: the tiles, switches and sliders are named, and the preset list works with the arrow keys (the Menu key or Shift+F10 opens the preset's actions).

![The editor on a phone](screenshots/editor-mobile.png)

- **Type a value:** click the number beside a slider and type, for example `400 ms`, `1.5 kHz` or `-6`.
- **Undo and redo:** the arrows beside Compare, or Ctrl / ⌘ + Z and Ctrl / ⌘ + Shift + Z (last 100 changes).
- **?** beside every setting explains it.
- **DSP meter:** the processor load, with a warning when a chain may not fit.
- **Scene dots:** mark settings that differ between scenes.
- **Stage:** a big second display for the pedalboard (preset, blocks, footswitches, tuner and screen lock).
- **Global:** the global settings from section 9; the on/off settings there are switches.
- Presets can be exported, imported and converted from 0.18.0 and later firmware.
- Import one sound to audition it, then save it to keep it. For a bank, review every replacement and factory reset before confirming. Each destination must appear once at most, from 1 to 52.
- The editor rejects the entire import if a sound has missing blocks, unknown effects or malformed settings, or if two entries target the same slot. Nothing is written. Correct the reported entry or export a fresh backup and try again.

## 12 Installing and updating

Open [the installer](https://daverage.github.io/yafx/install.html) in Chrome or Edge and follow it; updates keep your saved sounds (the update only writes the program area). Recovery and returning to the stock firmware are covered in [RESCUE.md](RESCUE.md) and [STOCK-FIRMWARE.md](STOCK-FIRMWARE.md). To build from source see [BUILDING.md](BUILDING.md).

## 13 If something goes wrong

| Symptom | What to try |
|---|---|
| Clicks or the page turns red | The overload guard acted. Switch off a heavy effect (check the DSP meter), or choose a lighter model |
| Sound is quiet or loud after loading a preset | Patch volume (Patch page), or the Leveller in Global |
| Hiss between notes | Gate block: NOISE SUPPRESSOR or TIGHT GATE; Global → Hum filter |
| The pedal does not appear in the editor or installer | Use Chrome or Edge, close other tabs using it, replug the USB-C cable |
| The editor does not find the pedal over Bluetooth | BLUETOOTH must be ON on the MIDI page and the pedal power-cycled; use Chrome or Edge (not Safari or an iPhone); the pedal may need to be unpaired in the computer's Bluetooth settings first |
| The pedal will not start after an update | Follow [RESCUE.md](RESCUE.md) |

## Effects reference

### Gate (GT)

| Effect | What it does |
|---|---|
| NOISE GATE | Silences the pedal when you stop playing. The simplest gate, and the lightest on the processor. |
| TIGHT GATE | Cuts muted strings at once but lets ringing notes fade. Good for tight, high-gain riffs. |
| NOISE SUPPRESSOR | Fades out noise between notes and softens hiss while you play quietly. Gentler than a gate. |

### Boost / Preamp (BST)

| Effect | What it does |
|---|---|
| EP BOOST | A simple boost in the style of the Xotic EP Booster, with three voices. |
| MAXIMIZER | Tightens the low end and adds treble detail, in the style of a BBE Sonic Maximizer. |
| ENHANCE | Two simple controls: one adds warmth, the other makes it louder. |
| ACOUSTIC PRE | A preamp for an acoustic guitar with a piezo pickup, going to a PA or a recorder. |
| SIGNATURE | An always-on preamp that adds body, warmth and punch to your basic tone. |
| RANGE MASTER | The sixties treble booster, for pushing an amp or a drive into a singing lead. |
| BMBOOST | A treble boost with separate volume and gain, from a clean lift to breaking up. |

### Dynamics (DYN)

| Effect | What it does |
|---|---|
| SQUASH | A punchy pedal compressor in the style of the Dyna Comp. Evens out picking and adds sustain. |
| STUDIO | A compressor you can blend with your untouched guitar, for sustain that keeps your pick attack. |
| OPTO LA-2 | A smooth, slow compressor in the style of the LA-2A studio unit. Good for clean parts and leads. |
| SLOW SWELL | Fades each note in, so the pick disappears and the guitar sounds bowed, like a violin. |

### Pitch (PIT)

| Effect | What it does |
|---|---|
| OCTAVER | An analog-style octave pedal with one and two octaves down and a buzzy octave up. For single notes. |
| WHAMMY | Bends everything you play up or down by as much as an octave. Put it on a footswitch for dives. |
| HARMONIZER | Adds a copy of your notes or chords at a fixed interval using the Pitch Shift engine. |
| SMART HARMONY | A harmonizer that knows the key: it follows your note and keeps the added 3rd, 6th or 7th in the scale. Single notes. |
| DETUNE | Adds two slightly out-of-tune copies for a wide, thick sound without a chorus's sweep. |
| POLY OCTAVE | Clean octaves above and below that work on chords. You can keep the low octave to your low notes. |
| LOWEST OCTAVE HQ | Adds a bass line under your chords by following only the lowest note you play. SHAPE takes out the sub rumble and the harsh top so it sits like a bass in a mix. |
| POG OCTAVE HQ | Octaves for chords in the style of the POG, up to two octaves above. Good for organ and 12-string sounds. |
| PITCH SHIFT | Retunes the whole guitar, chords too, without touching the strings. Good for drop tunings. |
| BASS SIM | Turns your guitar into an electric bass, an octave down, with a choice of three basses. |

### Synth (SYN)

| Effect | What it does |
|---|---|
| ARCADE | The square waves of an old game console, played from your guitar. Chords work. |
| ENSEMBLE | Strings, brass, two organs and bagpipes that follow your playing. Chords work. |
| CHOIR | A choir that sings the notes you play, on a vowel you choose. Chords work. |
| HAMMOND | A drawbar organ with the register's own percussion, valve drive and a rotating speaker. Chords work. |
| MONO SYNTH | A classic analog-style synth for leads and bass lines. It plays one note at a time. |

### Filter (FLT)

| Effect | What it does |
|---|---|
| FIXED WAH | A wah pedal parked in one place, for a nasal, cutting lead tone. |
| ENVELOPE WAH | A wah that opens with your picking, in the style of the Mu-Tron. Made for funk. |
| AUTO WAH | A wah that moves by itself at a steady speed. |
| TALK BOX | Makes the guitar say words, with a mouth that opens as you pick. Chords work. |

### Drive / Fuzz (DRV)

| Effect | What it does |
|---|---|
| FUZZ FACE | A model of the Fuzz Face circuit. It cleans up when you turn down your guitar's volume. |
| POLY OCT FUZZ | Adds octaves above and below, then drives them all into a fuzz. Huge on riffs. |
| ACOUSTIC DRIVE | A drive made for piezo pickups. It breaks up without the usual boom, fizz and quack. |
| CONTINUUM | One amp whose Gain runs from chiming to high gain. Use a cab after it: the pedal's PA output or your own. |

### Special FX (SFX)

| Effect | What it does |
|---|---|
| RING MOD | Multiplies your guitar with a steady tone for clangs, bells and robot sounds. |
| BITCRUSHER | Lowers the digital quality of the sound, from a little grit to broken-computer noise. |
| SLICER | Chops held chords into a rhythm, with eight patterns to choose from. |
| LO-FI RADIO | Makes the guitar sound as if it comes from a small, worn-out radio. |
| FEEDBACK | Amp-style feedback on the note you play: its own harmonic swells in and sings, and in AUTO may hop to another. Best on a momentary footswitch. |
| ACOUSTIC SIM | Makes an electric guitar sound like a steel-string acoustic. Best with Valve off and a full-range speaker. |

### EQ (EQ)

| Effect | What it does |
|---|---|
| 5 BAND | Five fixed bands for everyday tone shaping, from low bass to treble. |
| GRAPHIC 5 | Five bands in the style of a Mesa amp's graphic EQ. Known for its scooped V shape. |
| PARAMETRIC | Bass, treble and a middle band you can move and narrow, to find and fix one problem area. |

### Modulation (MOD)

| Effect | What it does |
|---|---|
| CE CHORUS | A warm, shimmering chorus in the style of the Boss CE pedals. |
| DIMENSION | Widens the sound with almost no audible wobble, in the style of the Dimension D. |
| FLANGER | A sweeping, metallic, jet-like sound. Lower settings give a hollow chorus. |
| PHASE 90 | A smooth, swirling phaser in the style of the MXR Phase 90. |
| SMALL STONE | A deeper, more vocal phaser in the style of the Electro-Harmonix Small Stone. |
| UNI-VIBE | The throbbing, watery swirl of late-sixties psychedelic rock. |
| OPTO TREMOLO | Pulses the volume, in the style of an amp tremolo with a lamp and a light sensor. |
| BIAS TREMOLO | Pulses the volume, in the style of a valve amp's bias tremolo, with a shape you can set. |
| HARMONIC TREM | Swaps between bass and treble instead of changing the volume, for a soft, phaser-like pulse. |
| ROTARY | A rotating Leslie speaker that takes time to speed up and slow down, as the real one does. |
| VIBRATO | Wavers the pitch of everything you play, without any of your straight guitar. |

More detail, including each setting, is in [SOUNDS-AND-CONTROLS.md](SOUNDS-AND-CONTROLS.md) and [PEDALS.md](PEDALS.md).

## Button cheat sheet

| Action | Result |
|---|---|
| Turn PARA | select block / row / change value |
| Press PUSH | open edit page, edit, confirm, toggle ON/OFF |
| Double-click PUSH (PLAY) | move the block |
| Hold PUSH 0.8 s | save |
| HOME | back to PLAY; on PLAY the patch list |
| Hold HOME 0.7 s | tuner |
| Hold HOME again from the tuner | Global |
| HOME + FX | MIDI and USB audio page |
| HOME + PUSH | BYPASS |
| HOME + CAB | footswitch mode: PATCH, STOMP, SCENE |
| FX, MOD, AMP, CAB, DLY, REV | select the button's block; again: its next one |
| Hold one of them 0.5 s | edit that block |
| HOME, then FX | Patch settings: volume, scenes, footswitches, paths |
| Right / left footswitch | next / previous preset (PATCH mode) |
| Both footswitches | tuner |
| Hold a footswitch + a block button (STOMP) | assign that block's on / off (any other setting: Patch settings → Footswitches) |
| MASTER | output volume |

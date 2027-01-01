# YAFX user manual

How to play, edit and look after a Yet Another FX pedal (Donner Pocket X or M-VAVE BlackBox running YAFX 0.28.0). It covers the buttons and what they do together, every page on the pedal, the web editor, MIDI and USB, and what to do when something goes wrong.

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
| AMP | Synth, Amp |
| CAB | Pitch, Cab |
| DLY | Drive / Fuzz, Delay |
| REV | Filter, Reverb |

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

The default order is **Gate → Boost / Preamp → Dynamics → Pitch → Synth → Filter → Drive / Fuzz → Special FX → Amp → Cab → EQ → Modulation → Delay → Reverb**, with the [Valve input](#7-valve-input) stage ahead of everything. Every preset keeps its own order (you can [move blocks](#moving-a-block)). Each block holds one effect type, an on/off state and up to five settings.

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
| Clean, boost, amp and dynamics | 01 Clean comp, 02 AC15 chime, 03 Treble boost, 04 Surf twin, 05 Shimmer swell |
| Drive and fuzz | 06 Fuzz face, 07 Metal rhythm, 08 Poly fuzz |
| Wah and talk box | 09 Env wah, 10 Talk box, 11 Fuzz + wah |
| Modulation, bass and acoustic | 12 80s clean, 13 Jet flanger, 14 Phase 90, 15 Uni-vibe, 16 Bass guitar, 17 Acoustic room |
| Pitch | 18 Smart thirds, 19 Whammy +12, 20 -1 step |
| Synths | 21 Mono lead, 22 Jazz organ, 23 Choir hall, 24 Synth bass |
| Special effects | 25 Slicer echo, 26 Feedback lead |
| Parallel paths | 27 Pad + clean, 28 Clean + Muff, 29 Guitar + oct |
| Amp captures | 30 NAM clean, 31 NAM lead |
| Your own | 32 to 52: blank (gate only) for your sounds |

## 3 Editing a sound

Press PUSH on a block, or press its button (MOD, AMP, CAB, DLY, REV, or FX for the others).

![An edit page](manual/03-edit.png)

The edit page shows the effect's name, which block it is (here Drive, 7 of 14) and the DSP load. The first row is **ON / OFF**, then the **model** (which effect the block holds) and then the settings, each with its value and a bar. The page is filled with the effect's colour while the effect is on, with a red dot, and dark while it is off.

1. Turn PARA to the row you want.
2. Press PUSH to edit it. The value shows < and > arrows.
3. Turn PARA to change it. Fast turns move in steps of 5.
4. Press PUSH to keep the value, or HOME to put the old one back.

Choosing a different **model** changes which effect the block holds and how many settings it has. What each effect does is in the [effects reference](#effects-reference); the "?" beside every setting in the web editor explains it too.

### Moving a block

On PLAY, **double-click PUSH** to grab the selected block. Turn PARA to move it along the chain and press PUSH to drop it. HOME puts it back where it was. Save the preset to keep the new order.

![Moving a block](manual/04-move.png)

### The overload guard

If the preset asks too much of the processor (above about 85 % load, or three late audio blocks within about a second), the pedal switches off the heaviest effect so the sound does not click. The page shows the DSP load in red and a notice. Switch off or change an effect, or press PUSH in Diagnostics to try again. Not every combination fits. An octave or a synth with a modelled amp, a Cab, a Delay and a Reverb does. Poly Octave or POG Octave HQ with a NAM amp and a Cab fits too, but not with a Delay as well: choose a modelled amp there. It restores a shed block by itself after about 2 seconds of calm load. The editor's DSP meter turns red when late blocks happened in the last 10 seconds, and its "may not fit" warning appears from an estimated 74 % load. The preset keeps about the loudness it had: a switched-off boost, drive or amp leaves its level behind, not its sound.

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
| SCENE | previous scene | next scene (through the scenes in use, wrapping) |

- **Both footswitches** open the tuner (the first changes the preset at once, as always; the second, within about 0.15 s, changes it back and opens the tuner). Press any switch to leave. In SCENE mode use **hold HOME** instead.
- **Any setting on a footswitch:** open Patch settings → Footswitches → **LEFT** or **RIGHT**.
  - **CONTROL**: a block, VALVE, VOLUME (the patch volume), BYPASS, PATH A, PATH B or, on a patch with scenes, SCENE A, B, C or D.
  - **SETTING** (a block or Valve): ON / OFF or any of its settings.
  - **CHANGE TO**: the value the switch moves the setting to.
  - **ACTION**: **LATCH** changes it at a press and back at the next. **MOMENTARY** changes it only while you hold the switch.
  - The switch plays on top of the preset. The saved value stays as it is, and the preset does not become edited by playing it. The effect's page and the web editor show the value the switch has set. If you turn that setting yourself it goes on from there, and a latched switch is off again, as it is when you change scene. A momentary switch uses press and release, so it has no double tap or hold. Each switch controls one setting; to change several at once, put a scene on it.
  - Example: Drive, GAIN, CHANGE TO 85, MOMENTARY gives a push for a solo line that ends when you lift your foot.
- **Quick assignment:** in STOMP mode hold a footswitch and tap a block button. MOD, AMP, CAB, DLY and REV step through their own blocks. Tapping FX cycles through Valve, all fourteen blocks, BYPASS, momentary Whammy (WHM) and unassigned. Save the preset to keep the assignments.
- **BYPASS** (also HOME + PUSH, in any mode): the dry guitar with every block off. The footer turns red (BYPASSED). Press again to return.
- **Momentary Whammy:** switch on WHAMMY in the Pitch block, set SHIFT (for example +12) and GLIDE, and assign **WHM** to a footswitch in STOMP mode. Press to slide to the interval, hold to sustain it, release to glide back. In the editor choose **Whammy (momentary)** under Sound → Footswitches.
- **Momentary Feedback:** FEEDBACK in the Special block takes the same assignment.
- **Foot wah:** switch on FOOT WAH in the Filter block. On the Footswitches page set a switch to CONTROL FLT, SETTING PEDAL, CHANGE TO 100, ACTION MOMENTARY, and choose STOMP mode. Press and the wah comes on and sweeps up to the toe; let go and it sweeps back to the heel. Let go early and it turns round where it is. Once it has rested at the heel for **AUTO OFF** (500 ms at 50, up to 2 s; OFF at 0 keeps the wah on) your guitar is dry again until the next press. **GLIDE** is the time from heel to toe: 300 ms at 50, at once at 0, up to 2.4 s. A MIDI expression pedal can move PEDAL instead: turn GLIDE down for that.
- **Double tap and hold:** the Footswitches page (Patch settings → Footswitches) gives each switch a double-tap and a hold action, available in STOMP and SCENE mode. The choices are NEXT PATCH, PREV PATCH, TUNER, SWITCH MODE, BYPASS, VALVE, A/B SWAP, PATH A, PATH B, any block, and OFF. DEFAULT is NEXT PATCH for a double tap and OFF for a hold. Press PARA on a row, turn to choose, press to keep; hold to save.

## 6 Scenes, paths and patch volume

From PLAY press **HOME**, then **FX**: the Patch page.

![The Patch settings page](manual/08-patch.png)

- **Volume:** balances this preset against the others, -15 to +15 dB in 0.3 dB steps (50 = 0 dB). It is independent of any effect.
- **Scenes:** turn them on in the web editor's Sound page (it copies the current sound to A, B and C). A scene has its own on/off states, settings, Valve level and patch volume; models and routing are shared (a scene may change the effect type within a block since 0.19.0). **Scene Count** says how many you use: 2 (A and B), 3 or 4 (A to D). A new D starts as the sound that is playing. A scene you hide keeps its sound and comes back when you raise the count. Recall any scene from the editor; on the pedal use SCENE mode, a footswitch set to a scene, or MIDI.
- **A MIDI button for each scene:** Control Change **116, 117, 118 and 119** select scene A, B, C and D, so a foot controller with four buttons can have one each. Set each button to send its number with the value 127, as a momentary switch or as one that always sends 127. A value under 64 does nothing, so a latching button that sends 127 and 0 in turn works only at every second press. [More about MIDI](MIDI.md#scenes)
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

Switching paths on costs almost nothing by itself; each effect you add costs its own load. The pedal's second core takes over the amp, cab, delay, reverb, modulation and EQ at the end of each path. An effect of another kind behind the amp on the same path, or after the merge, keeps that amp on the first core, so a heavy preset runs lighter with its drives and octaves in front of the amp.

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
| Input high-pass | off, or 20 to 140 Hz, cuts steady low rumble before every effect |
| Hum filter | off, 50 Hz, 60 Hz or AUTO: notches on the mains frequency and two harmonics |
| Limiter | off, TRAINED, or a fixed ceiling from -0.5 to -12 dB |
| Leveller | evens out presets and scenes, once the pedal has learned how you play, to a target of 0 to +12 dB over your dry guitar |
| Level training | START or RETRAIN: play loud for 4 seconds, then normally |
| Synth noise | LEARN: mute the strings for about 3 seconds, and MONO SYNTH ignores your guitar's hum and hiss. Push again to switch it off |
| Tuner reference A | 415 to 466 Hz |
| Tuner lights | BLINK, NEEDLE or STROBE on the button lights |
| Button lights | turn the lights off while you play (the editor calls it Lights off) |
| Clock speed | 396 MHz (as delivered on a BlackBox) or 360 MHz (as delivered on a Pocket X, where 396 has not been tested). 396 leaves about a tenth more room for effects. It changes when you switch the pedal off and on. If the pedal crashes at 396, it restarts at 360 and stays there until you choose 396 again |
| Diagnostics | at the bottom of the list: DSP load, which cores ran, input meters, battery |

![Output EQ](manual/12-output-eq.png)

Details of the leveller and level training are in [SOUNDS-AND-CONTROLS.md](SOUNDS-AND-CONTROLS.md#leveller-v107).

## 10 MIDI and USB

![The MIDI page](manual/11-midi.png)

In the web editor’s **MIDI → Controls**, choose **New switches → Momentary**, click a block’s **On / off**, then press the footswitch. Send the same CC with 127 on press and 0 on release. Keep the editor connected. You can also change an existing switch under **Learned controls**.

Press **HOME + FX** together to open the MIDI page: **Channel** (OMNI or 1 to 16), **Send** (whether the pedal sends its own changes), **USB audio**, and **Reamp** with its in and out levels. Program Change 0 to 51 loads slots 1 to 52; Control Change sets the sound and MASTER is CC 7. The pedal also sends Program and Control Change for what you do on it. The full table of CC numbers, USB audio and reamping are in [MIDI.md](MIDI.md) and [USB-AUDIO.md](USB-AUDIO.md).

## 11 Web editor

Open [the editor](https://daverage.github.io/yafx/editor.html) in Chrome or Edge on a computer, or Chrome on an Android phone, and press **Connect**. It shows the pedal's sound live and everything you change appears on the pedal.

![The web editor: preset list, scenes, the signal chain and the Fuzz Face settings](screenshots/editor-scenes.png)

**Over USB** (the reference way): connect the pedal with a USB-C cable that carries data.

**Over Bluetooth** (alpha, since 0.19.7): set **BLUETOOTH** to ON on the pedal's MIDI page, save and power-cycle, then press **Connect over Bluetooth** in the editor and pick YAFX. On a Mac you can also pair the pedal in Audio MIDI Setup and use the ordinary Connect. Bluetooth has no pairing, so anyone in range could change your presets while it is on: turn it off when you are done. The firmware cannot be updated over Bluetooth, and the first read of the effects takes several seconds. Details: [MIDI.md](MIDI.md#web-editor-over-bluetooth-0197).

**As an app:** Chrome and Edge offer **Install app** in the editor's header. Installed, the editor opens full screen from your home screen or Start menu, and loads without a network (it still needs the pedal to show anything).

**On a phone:** the editor has a bottom bar (Presets, Sound, MIDI). The signal chain, the preset list and the Stage view fit the screen; with parallel routing on, the chain scrolls sideways. Every control is at least 44 px high under a finger (the on/off dot of a tile: 36 px); a tap anywhere else on a tile opens its effect. Screen readers are supported: the tiles, switches and sliders are named, and the preset list works with the arrow keys (the Menu key or Shift+F10 opens the preset's actions).

![The editor on a phone](screenshots/editor-mobile.png)

- **Type a value:** click the number beside a slider and type, for example `400 ms`, `1.5 kHz` or `-6`.
- **Undo and redo:** the arrows beside Compare, or Ctrl / ⌘ + Z and Ctrl / ⌘ + Shift + Z (last 100 changes, parallel paths included).
- **?** beside every setting explains it.
- **DSP meter:** the processor load, with a warning when a chain may not fit.
- **Scene dots:** mark settings that differ between scenes.
- **Stage:** a big second display for the pedalboard (preset, blocks, footswitches, tuner and screen lock).
- **Global:** the global settings from section 9; the on/off settings there are switches.
- Presets can be exported, imported and converted from 0.18.0 and later firmware.
- Import one sound to audition it, then save it to keep it. For a bank, review every replacement and factory reset before confirming. Each destination must appear once at most, from 1 to 52.
- The editor rejects the entire import if a sound has missing blocks, unknown effects or malformed settings, or if two entries target the same slot. Nothing is written. Correct the reported entry or export a fresh backup and try again.

## 12 Installing and updating

Open [the installer](https://daverage.github.io/yafx/install.html) in Chrome or Edge and follow it; an update keeps your pedal as you had it. The installer first downloads a backup file with your presets, their footswitches, the global settings, the level training and USB AUDIO. After the update it converts what the new version needs, puts it all back and checks it. Leave the page open until it says so. If something could not be put back, it says which slots: import the backup file in the editor. Set these yourself if you changed them: the MIDI channel. This works from version 0.18.0 up; from an older one you only get the file. Recovery and returning to the stock firmware are covered in [RESCUE.md](RESCUE.md) and [STOCK-FIRMWARE.md](STOCK-FIRMWARE.md). To build from source see [BUILDING.md](BUILDING.md).

## 13 If something goes wrong

| Symptom | What to try |
|---|---|
| Clicks or the page turns red | The overload guard acted. Switch off a heavy effect (check the DSP meter), or choose a lighter model |
| Sound is quiet or loud after loading a preset | Patch volume (Patch page), or the Leveller in Global |
| A preset with an amp or a cab is much quieter after updating to 0.23.0 or later | Amps and cabs now keep the guitar's loudness. The web installer and the editor's import raise the Patch volume of your older presets to match (with the Leveller on they do not: play each sound for a few seconds and it is levelled again); after another kind of update, import your backup file in the editor or raise Patch volume yourself |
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
| FOOT WAH | A wah you play with a momentary footswitch: press to sweep up to the toe, let go to sweep back to the heel. Left at the heel it switches itself off. See [Foot wah](#5-footswitches). |
| ENVELOPE WAH | A wah that opens with your picking, in the style of the Mu-Tron. Made for funk. |
| AUTO WAH | A wah that moves by itself at a steady speed. |
| TALK BOX | Makes the guitar say words, with a mouth that opens as you pick. Chords work. |

### Drive / Fuzz (DRV)

| Effect | What it does |
|---|---|
| FUZZ FACE | A model of the Fuzz Face circuit. It cleans up when you turn down your guitar's volume. |
| POLY OCT FUZZ | Adds octaves above and below, then drives them all into a fuzz. Huge on riffs. |
| ACOUSTIC DRIVE | A drive made for piezo pickups. It breaks up without the usual boom, fizz and quack. |
| TS9 | The green overdrive with the mid hump, in the style of the Ibanez TS9. Tightens and pushes an amp. |
| KLON | A transparent overdrive in the style of the Klon Centaur, with your clean guitar mixed in at low Drive. |
| M77 OD | A hot boost and overdrive in the style of the MXR Custom Badass Modified OD. |
| SWEDE HM-2 | The Swedish buzz-saw distortion, in the style of the Boss HM-2. |
| RODENT | A thick, gritty distortion in the style of the ProCo RAT, from crunch to fuzz. FILTER is darker as you turn it up. DIODES: Silicon (the classic), LED (louder, more open) or Germanium (quieter, more squashed). |
| MUFF | A smooth, sustaining fuzz with scooped mids, in the style of the Electro-Harmonix Big Muff. MODEL chooses the Triangle, Ram's Head or Russian version; MIDS sets how deep the scoop is, 50 is the real pedal. |
| BRIT CRUNCH | A British stack in a box, in the style of the MI Audio Crunch Box. POWER changes how it clips: 25W is squashed and quieter, 50W the classic crunch, 100W the loudest and most open. AIR is a second treble control. |
| MONARCH | A clear, touch-sensitive overdrive in the style of the AnalogMan King of Tone. MODE: Boost (the loudest, clean until it is pushed hard), Drive (the classic soft overdrive) or Distort (tighter, much quieter). PRESENCE opens the very top; 0 is the pedal as it is shipped. |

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

### Amp (AMP)

| Effect | What it does |
|---|---|
| TWIN | A big, clean American amp in the style of the Fender Twin Reverb. Put a Cab after it. |
| AC15 TB | British chime that breaks up early, in the style of the Vox AC15 Top Boost. |
| JCM900 A | A bright British crunch, in the style of the Marshall JCM900's first channel. It was called JCM900 before 0.27.0. |
| JCM900 B | The lead channel of the Marshall JCM900, modelled from its circuit: more gain, and it stays loud as notes fade. Your picking and the guitar's volume change how hard it drives much more than how loud it is. |
| JCM2000 | A fuller British lead sound, in the style of the Marshall JCM2000. |
| MARK IV | A smooth, focused American lead sound, in the style of the Mesa Boogie Mark IV. |
| SHIRLEY | A touch-sensitive vintage crunch, in the style of the Friedman Dirty Shirley. |
| PRO MOD | Thick modern rock gain, in the style of the Splawn Pro Mod. |
| 5150 | Tight, aggressive high gain, in the style of the Peavey 5150. |
| NAM | Captures of real amps: four built in, 19 slots for yours. Heavy, and it shortens the delay. Put a Cab after it. |

An amp has no speaker in it: switch on a Cab after it, or use a real one. The built-in NAM models are TWIN, AC15, JCM900 and MARK IV. NAM is the heaviest effect in the pedal and shares memory with the Delay: while NAM is chosen, the delay goes no higher than about 0.3 seconds, though TIME still shows the longer figure.

**Your own NAM captures.** The pedal has 19 slots for captures you made or downloaded, for example from TONE3000. In MODEL they are U1 to U19: U12 to U19 sit between the built-in models, U1 to U11 after them. They stay through firmware updates.

1. Get the capture in NAM's **A2** format, made at 48 or 44.1 kHz. The older A1 files do not run on the pedal.
2. In the web editor, choose the **NAM** type in the AMP block. Under **Your captures**, press **Add .nam files** or drop the files there. The sound is interrupted for a moment while a capture is written.
3. One file plays at once. Later, press its name there, or pick it in MODEL.

If the capture has the cabinet in it, the editor offers to switch Cab off. A capture made at 48 kHz is **Fitted** to the pedal's 44.1 kHz; **As made** plays it without that, with its tone about 8 % lower, so that you can compare. **Rename** and this choice need the file, which the editor keeps in your browser on that computer. The pedal cannot send a capture back, and a preset backup does not have the captures in it: keep your .nam files. A preset whose capture was removed plays without an amp.

**Models that were built in before.** Up to 0.27.0 there were eight more: SUPER 59, SHIRL CL, SHIRLEY, JCM2000, JVM OD2, PRO MOD, 5150 and 6505 RED. They are files now, so that you choose which ones take up room. The web installer puts the ones your presets use into their own slots when it updates the pedal, so those presets sound as they did. On some pedals a few of those slots (U12 to U19) hold other data, which YAFX leaves alone: they cannot be used, and the model goes into another free slot and your presets are set to that one. To add one yourself, open **Models that were built in before** under **Your captures**. If a saved preset uses one that is missing, the editor says so there and offers to put it back. If every slot is in use, remove a capture first.

If the pedal finds something of the official firmware in one of the slots U12 to U19, it leaves it alone and that slot cannot be used. The editor then counts fewer slots.

**Freeze: a drive and its amp as one.** The web editor can turn the amp, with the Valve, boost, drive and EQ right in front of it, into one fitted amp. It takes less DSP, which leaves room for other effects, and it still cleans up when you turn the guitar's volume down.

1. Select the AMP block, with the amp on, and look at **Freeze this chain**. It lists what goes in and what stays live, with the pedal's DSP load now and an estimate of it frozen. Press **Freeze**.
2. Wait while your computer works it out: a couple of minutes on a fast one, longer on others. The pedal keeps playing, and you can cancel.
3. Compare **Original** and **Frozen** through a cab, at the same loudness. The page says how close the match is, and warns you when it is poor.
4. Press **Keep it in this patch**. The amp's type becomes **Frozen**, the blocks it replaces are switched off, and the cab and everything else stay as they were. Save the preset.

With scenes on, every scene that plays the same chain changes; a scene that plays another one keeps its own sound, and the page says which.

The frozen amp belongs to the patch. It takes no capture slot, and it is saved, copied, exported and backed up with the patch. The pedal holds 60 different ones; copies of a patch share one. On the pedal, Frozen is in the list of amps only while the patch has one: if you turn to another amp you can turn back until you load another preset.

**Unfreeze** brings the original blocks back, from any browser. The gate, the cab and anything after the amp stay live, and so does a Fuzz Face, because it does not freeze well. Parallel paths cannot be frozen. Changing Gain, Bass, Mid and Treble works on the frozen sound: Gain at 0 dB and the others at 50 are as it was frozen. If the original was one of your own captures, keep that capture on the pedal: Unfreeze goes back to its slot. Freezing needs firmware 0.23.0 or later. The frozen amps use the flash area where OpenPocket kept its cabinet IRs, so the first one you keep starts to overwrite any left there.

### Cab (CAB)

| Effect | What it does |
|---|---|
| 1x12 US OPEN | An open-backed American combo speaker: light, clear and airy. |
| 2x12 BLUE | Two chiming British speakers in an open cab. Made for the AC15. |
| 4x12 GREEN | A closed 4x12 with warm, woody sixties speakers. |
| 4x12 T75 | A closed 4x12 with a scooped middle and a crisp top. |
| 4x12 V30 | A closed 4x12 with a strong upper middle: the usual choice for high gain. |
| 1x12 CREAM | A warm, even 1x12 for leads and smooth crunch. |
| DI (NO CAB) | No cabinet: the amp as it is, for a real cab or another simulator after the pedal. |
| USER IR | Your own cabinet, from an impulse response (a WAV file). 21 slots. |

**Your own cabinet IRs.** An impulse response (IR) is a short recording of how a speaker and its microphone sound. The pedal has 21 slots for them. They stay through firmware updates.

1. In the web editor, choose the **USER IR** type in the CAB block. Under **Your cabinet IRs**, press **Add .wav files** or drop the files there. The sound is interrupted for a moment while an IR is written.
2. One file plays at once. Later, press its name there, or pick it in SLOT, in the editor or on the pedal.

| Setting | What it does |
|---|---|
| SLOT | Which IR plays. An empty slot changes nothing. The sound stops for a moment while another one loads. |
| LOW CUT | Takes away rumble below 20 to 400 Hz. At 0 it is off. |
| HIGH CUT | Takes away fizz above 20 kHz down to 2 kHz. At 0 it is off. |
| LEVEL | 12 dB down to 12 dB up. In the middle it is as loud as the other cabs. |

Any ordinary WAV works: 8 to 32 bits or float, at any usual sample rate. Of a stereo file the left side is used. The pedal plays the first 11.6 ms, which holds the speaker's tone; a longer room sound is cut, so add a Reverb if you miss it. All IRs are brought to about the same loudness.

**Rename** needs the file, which the editor keeps in your browser on that computer. The pedal cannot send an IR back, and a preset backup does not have the IRs in it: keep your WAV files. A preset whose IR was removed plays without a cabinet. With NAM and USER IR together the delay goes no higher than about 0.2 seconds, and about 0.1 with SHIMMER as well. USER IR needs firmware newer than 0.27.0.

### Delay (DLY)

| Effect | What it does |
|---|---|
| DIGITAL | Clean repeats, as clear as the first note. |
| ANALOG BBD | Dark, warm repeats that soften as they fade, in the style of old analog pedals. |
| MEMORY MAN | Analog repeats with a slow chorus on them, in the style of the Deluxe Memory Man. |
| TAPE EP-3 | Tape repeats that wobble a little, in the style of the Echoplex EP-3. |
| SPACE ECHO | A tape echo with three playback heads for rhythmic patterns, in the style of the Roland Space Echo. |
| REVERSE | Plays what you just played backwards. |
| LO-FI | Rough, worn-out repeats that get dirtier as they go. |
| DUAL TAP | Two repeats at once, a quarter note and a dotted eighth. |

### Reverb (REV)

| Effect | What it does |
|---|---|
| ROOM | A small, natural room. Puts air around a dry sound. |
| HALL | A concert hall with a smooth tail. |
| CATHEDRAL | A very large stone space with a long tail. |
| PLATE | The dense, bright studio plate. |
| SPRING | The springs of a guitar amp, with their splash. |
| SHIMMER | A long tail with an octave above rising out of it. |
| GATED | The eighties drum-room burst that stops short. |
| AMBIENT | An endless wash of up to 20 seconds, to play over. |

Delay and Reverb fade out when you switch them off or change the preset: their tails do not ring on.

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

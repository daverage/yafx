# YAFX MIDI over USB-C

YAFX answers MIDI Program Change and Control Change from a computer, a DAW or a controller over the USB-C cable,
and tells the computer when you change the sound on the pedal. This page is the design and the reference. The hardware
checklist for the first test is in the release notes.

**Status.** USB MIDI ships in the normal firmware and has run on real pedals. The standard firmware also includes opt-in Bluetooth MIDI in alpha: Program Change and Control Change in, and (since 0.19.7) the web editor.

## What the pedal does

**Receives** (USB, from the host):

| Message | What happens |
| --- | --- |
| Program Change 0 to 51 | Loads preset slot 1 to 52, as the footswitches do (unsaved changes are dropped). 52 and above are ignored |
| Control Change, the map below | Switches or flips a block on or off, picks a block's model, sets one of its 5 settings, selects a scene, or sets the MASTER volume |
| Everything else | Ignored: notes, pitch bend, bank select (0 and 32), modulation, sustain, "all notes off", MIDI clock and transport (they do not set the delay time), system messages |

**Sends** (when SEND is on and a host is connected):

| What you do on the pedal | What the computer receives |
| --- | --- |
| Change the preset (footswitch, knob, SAVE to another slot) | One Program Change with the slot number (0 to 51) |
| Turn a setting, switch a block, pick a model | One Control Change per change, with the value from the map |

A change made by the host is not sent back. Changes made from the web editor are sent like changes made on the pedal. The
sound the pedal starts on is not sent at power-on. Nothing is sent while no host is connected, and nothing old is sent
when one connects.

**Channel.** CHANNEL is OMNI (receive on any channel; send on channel 1) or 1 to 16 (receive and send on that channel only).

## The Control Change map

Value scaling: a setting is 0 to 100 on the pedal and 0 to 127 in MIDI (`v * 127 / 100`, rounded; the way back is exact).
On or off: 64 and above is on, below 64 is off; the pedal sends 127 or 0. A model number n of N models (a retired type is not counted: the SYNTH block lists only its live models, in id order) is the slice
`n * 128 / N` to `(n + 1) * 128 / N - 1` of 0 to 127; the pedal sends the middle of the slice. Send the highest value to get the
last model.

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
| AMP | 30 | 62 | 106 | 107 | 108 | 109 | 110 |
| CAB | 31 | 63 | 111 | 112 | 113 | 114 | 115 |

**FROZEN** (an amp the web editor's Freeze makes) is not among the models MIDI chooses, so it moves no other amp's number. JCM900 B (0.27.0) is one more: AMP has 10 models now, NAM is the ninth and JCM900 B the last, so a controller that sends fixed values to pick an amp needs new ones. Its GAIN, BASS, MID and TREBLE are the first four settings; the fifth number does nothing on it, and the pedal sends nothing for either. After 0.27.0 CAB has 8 types, USER IR the last (it was 7): a controller that sends fixed values to pick a cabinet needs new ones too. USER IR's SLOT is its first setting: 7 even steps over 0 to 127.

DELAY and REVERB have no numbers of their own: the free ones have run out. The web editor's MIDI page can still teach a controller to them.

**Toggles (footswitches).** CC 8 to 19 flip a block with **value 0** and ignore every other value, so a footswitch that sends
127 then 0 for a tap flips it once. The pedal holds the state, so a preset change cannot put the footswitch out of step, as
it can with the on/off numbers above.

**Any setting, momentary.** A controller that sends one value at the press and another at the release moves any setting in the tables above while it is
held: for example the Drive setting's CC with 110, then 40. The pedal's own footswitches do the same without MIDI ([manual](MANUAL.md#5-footswitches)).

| CC | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 | 17 | 18 | 19 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Block | GATE | DYNAMICS | PITCH | SYNTH | SFX | EQ | MOD | DRIVE | FILTER | BST | AMP | CAB |

### Scenes

| CC | 116 | 117 | 118 | 119 |
| --- | --- | --- | --- | --- |
| Scene | A | B | C | D |

A value of 64 or more selects the scene; a lower one does nothing. Give each button of a foot controller its own number, with 127 at the press.
A momentary button (127, then 0 when you let go) and a button that always sends 127 both work. A latching button that sends 127 and 0 in turn
does not: its 0 is ignored, so every second press does nothing. A scene the patch does not have, or has hidden with Scene Count, is ignored, and so
are all four on a patch without scenes. The pedal does not send these numbers: after a scene change on the pedal it sends the settings that changed.

The order of the toggles is the order of the blocks above: CC 8 + n flips what CC 20 + n switches. The pedal never sends these numbers: it reports a
block with its on/off number.

CC **7** (volume) sets the MASTER volume, 0 to 127 to 0 to 100, like the MASTER knob (turning the knob takes over again).

What the "setting" numbers mean depends on the model (the screen shows the names): for SYNTH they are the synth's own controls; CC 3 sets patch volume independently of GATE (0..100, 50 = 0 dB); GATE setting 3 is HUSH on NOISE SUPPRESSOR and RELEASE on TIGHT GATE; setting 1 of DRIVE's FUZZ FACE is FUZZ. Only the settings the model
has do anything; the others are stored and ignored. See [SOUNDS-AND-CONTROLS.md](SOUNDS-AND-CONTROLS.md) and
[EDITOR-PROTOCOL.md](EDITOR-PROTOCOL.md).

The numbers were chosen so that nothing special is touched: 0 and 32 (bank), 6 and 38 (data entry), 64 to 69 (pedals), 98 to 101
(NRPN and RPN) and 120 to 127 (channel mode, "all notes off") are never used, and 7 is the only standard one. A few settings
use 33 to 51, which are the low halves of controllers 1 to 19; a controller that sends 14-bit pairs on those would move them
by accident. Map them to one of the free numbers in your DAW instead.

The map is in one place in the source, `px_cc_param()` and its siblings in `firmware/px_midi.h`; a test checks that every
number is unique, reserved ones are free, and a value sent by one pedal is applied by another to the same sound.

## From the web editor

The editor's **MIDI** section ([`docs/editor.html`](editor.html), `docs/edmidi.js`, `docs/pxmidi.js`) does four things:

- **The map, named for the current preset.** The table above with each setting's name in the preset on the pedal
  (setting 1 of SYNTH is REGISTER for HAMMOND and VOICE for MONO SYNTH), and the settings a type does not have marked.
- **Learned controls.** For a controller plugged into the computer, not into the pedal: click a control in the table,
  then move a knob or press a switch on the controller. From then on the page passes that Control Change on to the
  pedal as an editor command (`SET`, `SELECT`), scaled as the pedal scales its own. A switch can flip on each press or
  follow the value; a control can work in every preset or only in one; a switch can step to the next or the previous
  preset; Program Change 0 to 51 loads preset 1 to 52. Learned controls are kept in the browser and work only while the
  page is open and connected: the pedal itself stores no mapping.
- **Momentary footswitches.** Choose **New switches → Momentary** before learning a block’s **On / off**, or change its mode under **Learned controls**. On the M-VAVE Chocolate Plus choose **Press Down – Release**. Use the same MIDI channel and CC in both banks, with value 127 in A (press) and 0 in B (release). The block turns on at 64 or above and off below 64. A switch that sends nothing on release cannot turn the block off when you lift your foot.
- **Scenes.** The table's first row has the four scene numbers. They can be learned too, for a controller plugged into the computer.
- **Monitor.** What the controllers send and what it did, and the pedal's own messages (with SEND on), each named. A
  setting turned on the pedal lights its cell in the table, which is the quick way to find its number.

CHANNEL and SEND stay on the pedal's MIDI page: the editor protocol has no command for them.

## Settings and the screen

Press **HOME and FX together** to open the **MIDI page**:

| Row | Values | Default |
| --- | --- | --- |
| CHANNEL | OMNI, 1 to 16 | OMNI |
| SEND | ON, OFF | ON |
| USB AUDIO | ON, OFF | OFF |
| REAMP (v110) | ON, OFF; needs USB AUDIO on; never saved | OFF |
| REAMP IN (v110) | -24 to +12 dB in 1 dB steps | 0 dB |
| REAMP OUT (v110) | -24 to +12 dB in 1 dB steps | 0 dB |

Turn the knob to a row and press PUSH to edit it, turn to change the value and press PUSH to keep it. HOME puts a value being edited back;
otherwise it leaves the page. The page also shows whether a
host is connected and the last Program or Control Change received ("LAST: CC 25 = 127"), which is what to look at first when
nothing happens. Leaving saves the settings only if you changed something (one flash write, about 0.3 s of silence, like SAVE).

**USB AUDIO** (v42) is not a MIDI setting; it lives on this page because it changes what the pedal is on USB. ON makes
the pedal a USB sound card as well as a MIDI device: see [USB-AUDIO.md](USB-AUDIO.md). The change is made when you leave
the page, and the pedal then leaves USB for a second. MIDI works the same with it on or off.

**REAMP, REAMP IN and REAMP OUT** (v110) are for testing effects on the pedal itself: [USB-AUDIO.md](USB-AUDIO.md#reamp-mode-v110). REAMP switches at once (not when you leave the page), only works with USB audio already on, and is never saved: a power cycle always starts a normal pedal. While it is on, PLAY's status reads `RMP` instead of `DSP`. The two levels are saved with the other settings.

The settings are one byte in the header of the preset store (`firmware/px_store.h`). Older copies have 0 there, which means the
defaults. A power cut while saving leaves the old or the new settings, never a broken store (tested).

While the SAVE page, the MIDI page, the tuner or the block mover is open, the host's Program Change and Control Change are read
and ignored, so a DAW cannot change the preset under a save in progress.

## How it is wired, and what stays separate

The USB device is felucca-bsp's `chip/usb.c` as before, **unchanged**: a class-compliant USB-MIDI interface (no driver on macOS,
Windows 10 and later, Linux, iOS or Android; the port is named "YAFX", "OpenPocket" before v113). It is polled at 2 kHz from a timer interrupt. This
work does not touch the descriptors, `ota.c`, the loader or the boot, update-entry and recovery paths.

There are two kinds of traffic on the one cable, and they never meet:

1. **SysEx** (`F0 ... F7`) belongs to the update and the editor only: the installer's update protocol (`ota.c`), the editor's
   frames `F0 7D 4F 50 ...` ([EDITOR-PROTOCOL.md](EDITOR-PROTOCOL.md)) and the rescue key. `usb.c` collects SysEx into one frame
   buffer for them. A SysEx that is not theirs (a General MIDI reset from a DAW, a patch dump) is taken out of that buffer and
   thrown away by `ota_take`; a SysEx longer than the buffer is dropped. A test sends a foreign SysEx to the simulated pedal
   before an update, and the update still works.
2. **Musical messages** (Program Change, Control Change, clock and transport) go into a 64-entry ring that `usb.c` fills and
   `firmware/px_midi_io.h` empties every pass of the main loop. Nothing sends SysEx into that ring and nothing in it is SysEx.

One fix came with this: until now nothing emptied that ring. `usb.c` leaves the host's USB packet unread while the ring is nearly
full, so a DAW sending clock or notes would, after a few dozen messages, also have stopped the editor's and the installer's SysEx,
which arrive in the same packets. The ring is now always drained (messages the pedal does not use are dropped), and the
overflow flag `usb.c` sets is cleared once the ring is empty. A test floods the ring and checks it recovers.

Code map: `firmware/px_midi.h` is the pure
logic (decoder, CC map, what to send, settings byte), with no hardware; `firmware/px_midi_io.h` is the glue to the rings
and the pedal's state; `firmware/ui.h` has the MIDI page; `firmware/px_store.h` keeps the settings byte.

## Cost and safety

- **CPU and audio.** The MIDI code runs on the main loop (CPU0), not in the audio interrupt and not on the DSP core. Per pass it
  reads the ring (usually empty) and compares the 70 on/model/setting bytes of the preset with the last values sent. The binary
  grows by about 3.3 KB. The DSP load was **not measured on a pedal** (no hardware here): the hardware checklist asks for the
  "DSP xx%" reading with and without MIDI traffic. Nothing was added to the audio path.
- **Flash.** The only new write is the settings save, in the preset store's own area, through the existing commit.
- **Update and recovery paths.** Unchanged. The tests of the installer, the update loader and the editor run as before.
- **Never flash from here.** The test package is built and checked on a PC; the captain installs it.

## Bluetooth MIDI alpha

1. On the pedal, open **MIDI**, set **BLUETOOTH** to **ON**, close the menu to save, and power-cycle.
2. On macOS, open Audio MIDI Setup, show MIDI Studio, and open Bluetooth Configuration. Connect to **YAFX-XXXX**. The suffix distinguishes pedals.
3. Select the Bluetooth MIDI output in your DAW or MIDI utility. Set the pedal to **OMNI** or match the sender's channel. Return to the preset screen and send Program Change or Control Change using the map above.

Program Change and Control Change reception was tested on a BlackBox with a Mac. The pedal advertises as a BLE MIDI peripheral. A foot controller that also acts as a peripheral requires a host to connect and route MIDI between them. Direct controller compatibility and Pocket X operation are unverified. Bluetooth audio and MIDI transmission to other devices are outside the alpha. The web editor also works over Bluetooth (below). USB MIDI, audio and firmware updates still use the USB connection.

### Web editor over Bluetooth (0.19.7)

1. Set **BLUETOOTH** to **ON** on the MIDI page, save and power-cycle, as above.
2. Open [the editor](https://daverage.github.io/yafx/editor.html) in Chrome or Edge on a computer or an Android phone and press **Connect over Bluetooth**; pick **YAFX-XXXX**. (On a Mac you can instead pair the pedal in Audio MIDI Setup and press **Connect**.)
3. It works as over USB, only slower to start (the first read of the effects takes several seconds, then they are remembered). Updating the firmware is not possible over Bluetooth.

There is no pairing: anyone in range can connect and change the presets while BLUETOOTH is ON. Turn it off when you do not need it. Safari and iPhone browsers cannot use it. See [the protocol](EDITOR-PROTOCOL.md#over-bluetooth).

Turn **BLUETOOTH** off, save and power-cycle to disable the radio. The alpha needs the pedal's factory radio calibration. If the MIDI menu reports missing calibration, the radio stays off.

## How it was checked (and what was not)

Run `node tools/op.mjs test` (see [BUILDING.md](BUILDING.md)):

- `tests/midisim.c`: the packet decoder (channel filter, bad status, bad data bytes, SysEx never decoded, cable number), the CC
  map (unique, reserved numbers free, exact inverse, value scaling round trips), what the pedal sends (Program Change, one
  Control Change per change, no echo, SEND off), the settings byte (v99: the clock is ignored), and
  that a sound sent by one pedal is applied unchanged by another.
- `tests/midiio.c`: the real glue code against the ring: Program Change and Control Change change the sound, are ignored while
  SAVE, tuner or the MIDI page is open, channel filtering, a flood is drained and recovers.
- `tests/test_store.c`: the settings survive a power cycle, a preset save and a power cut at every step.
- `tests/uisim.c`: the MIDI page is drawn completely, the channel wraps, leaving saves only if changed.
- `tests/test_installer.mjs`: an update still succeeds after a foreign SysEx.
- `tests/test_op.mjs`, `tests/browser/test_page.mjs`: the test package command and the installer's test channel.

**Not checked, because it needs the pedal:** the USB enumeration and the port name on each OS, a real DAW or app sending, the
timing of replies, the DSP load and any dropout with MIDI flowing, the real screen, the update path on the new build, power
cycles. Those need a hardware check.

## Licences and references

The USB code is felucca-bsp's (MPL-2.0, see [NOTICE.md](../NOTICE.md)); the MIDI code here is GPL-3.0-only like the rest of
OpenPocket. The CC map is OpenPocket's own. Facts about the official firmware come from a private analysis of the captain's
own device, used only to learn how it behaves, and no vendor code, bytes or tables are reproduced.

Patch volume uses CC **3** (0..127 mapped to 0..100, −15..+15 dB). CC **7** remains MASTER. The editor also offers Patch volume as a learnable target.

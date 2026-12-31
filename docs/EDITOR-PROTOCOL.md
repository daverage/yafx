# YAFX editor protocol (USB MIDI and Bluetooth MIDI)

The editor validates JSON files locally before sending preset changes. Bank destinations must be unique and in range. Exports include the source firmware version alongside the existing per-preset layout version. The wire format is unchanged.

The web editor (`docs/editor.html`, `docs/pxedit.js`) talks to the pedal with this protocol. The firmware side is
`firmware/px_editor.h`; `tests/edsim.c` runs the same code on a PC for the tests. Read the protocol version and block
count from `INFO` before decoding presets. Protocol 31 adds the user's cabinet IRs (below). Protocol 30 adds the synth noise to `TRAIN` and `GLOBAL`. Protocol 29 adds a fourth scene (below). Protocol 22 adds six bytes of parallel routing to the preset (below). Protocol 21 adds the hum filter to `GLOBAL`. Protocol 20 adds `LEVEL`. Protocol 19 adds `TRAIN` and the training's values in `GLOBAL`. Protocol 18 adds the reamp levels to `USB_AUDIO`. Protocol 11 adds Valve Level, protocol 10 adds per-preset Valve, and
protocols 7–9 use the ten-block preset layout without Valve fields.

## Framing

A request is `F0 7D 4F 50 <cmd> <args...> F7` (`7D` = the non-commercial SysEx ID, `4F 50` = "OP"). Every request
gets exactly one reply with the same header and the same `<cmd>`; a request the pedal does not understand gets no
reply. Every data byte is 7 bit. Send the next request only after the reply to the previous one (the pedal keeps
one incoming frame at a time). While the editor watches (`WATCH`), the pedal also sends `STATE` frames by itself.

| Item | Encoding |
| --- | --- |
| byte | one 7-bit byte |
| string | ASCII 32..126, ended by a 0 byte |
| color | an RGB565 color in 3 bytes: bits 0-6, 7-13, 14-15 |
| preset `P` | 97 bytes in protocol 11, 96 in protocol 10, 94 in protocols 7–9, 86 with the 9 blocks of protocol 6. The layout is `name` 14 (ASCII, 0-padded, at most 13 characters), `on` 10 (0/1), `type` 10, `p` 10 x 5 (0..100), `order` 10 (a permutation of 0..9), followed starting in protocol 10 by `valve_on` (0/1) and `valve_drive` (0..100, 71 for +12 dB). Protocol 11 appends `valve_level` (0..48, with 24 for 0 dB and 0.5 dB per step). Protocol 11 accepts 96- and 94-byte presets and defaults Level to 0 dB. The old COMP type 4 migrates into the Valve fields. Other 94-byte presets get Valve off at +12 dB Drive. |

**Protocol 26 has 14 blocks:** the ten below, then 10 AMP, 11 CAB, 12 DELAY, 13 REVERB. `P` is longer to match (every per-block field has 14 entries, `order` is a permutation of 0..13). `INFO` gives the count. Because 10 and 11 already mean Valve and the patch volume as actions, blocks 10..13 are **32..35** in `SET`, in `FOOTSWITCH`'s first two bytes and in the gestures; `CAT_BLOCK`, `CAT_TYPE`, `TEXTS`, `FOCUS`, `order` and `SHED`'s mask use the index itself.

The 10 blocks (protocol 7), by index: 0 GATE, 1 DYNAMICS, 2 PITCH, 3 SYNTH, 4 SFX, 5 EQ, 6 MOD, 7 DRIVE / FUZZ,
8 FILTER (v99: 7 and 8 were DELAY and REVERB), 9 BST, PRE / BOOST (`CAT_BLOCK` gives their labels and names; `INFO` gives the count, so read it: protocol 6 has 9). BST is last in the index and sits right after the gate in the default order. A preset sent with a RANGEMASTER, EP BOOST or MAXIMIZER in SFX (types 10..12, which are tombstones now) has it moved to BST. `order` is the processing and display order.

## Commands

Protocol 6 (v70, OpenPocket Synth) retires the NAM model and cabinet IR commands (19 to 22 and 24 to 27): the pedal gives
them no reply. The other numbers are unchanged. **Protocol 27** brings 19 to 22 back for the user's NAM captures, with another format:

| cmd | Request args | Reply args |
| --- | --- | --- |
| 19 NAM_LIST | — | built-in models (4; 12 before protocol 31), slots (19; 11), then per slot: used (0/1; protocol 31: 2 = not available), name string (11 characters at most), timing (1: made at 48 kHz and fitted to 44.1); protocol 31: then a byte for each place of MODEL: a built-in model (0 TWIN, 1 AC15, 2 JCM900, 3 MARK IV), or 64 + a slot |
| 20 NAM_WRITE | slot, piece (2 bytes: bits 0-6, 7-13), up to 112 bytes of the weights, packed | slot, result |
| 21 NAM_COMMIT | slot, the header's first 28 bytes, packed | slot, result |
| 22 NAM_ERASE | slot | slot, result |

Result: 0 done, 1 refused, 2 the flash could not be written, 3 the slot is not available (slots 11 to 18 only: it holds something YAFX did not write, `firmware/px_models.h` nm_usable). The 7484 bytes of weights (1871 floats, little endian, in the .nam file's order) go in 67 pieces; piece 0 erases the slot, and the later ones are refused while the slot holds a capture. NAM_COMMIT checks the weights in the flash against the header's CRC16 and for values that are not numbers, then writes the header, so an upload that is cut leaves the slot empty. Packed: groups of a byte of high bits, then 7 bytes. The header is in `firmware/px_models.h`; `docs/pxnam.js` makes both. MODEL's place = `value * 23 / 101`. Before protocol 31 the places are the 12 built-in models, then the 11 slots. From protocol 31 NAM_LIST says what each place is: the places of the eight models that are not built in any more hold slots 11 to 18 (`px_nam_at` in `engine/px_rig.h`; `docs/pxnamold.js` has the models as files), and the rest are where they were. `TEXTS` gives the names cut to 7 letters.

**Protocol 31** brings 24 to 27 back for the user's cabinet IRs (CAB type USER IR), also with another format:

| cmd | Request args | Reply args |
| --- | --- | --- |
| 24 IR_LIST | — | samples per IR / 64 (8), slots (21), then per slot: used (0/1), name string (11 characters at most) |
| 25 IR_WRITE | slot, piece (2 bytes: bits 0-6, 7-13), up to 112 bytes of the samples, packed | slot, result |
| 26 IR_COMMIT | slot, the header's first 28 bytes, packed | slot, result |
| 27 IR_ERASE | slot | slot, result |

Results, packing and the order of the pieces are those of the captures: piece 0 makes the slot blank, IR_COMMIT checks the samples against the header's CRC16 and writes the header last. The 1024 bytes of samples (512 of 16 bits at 44.1 kHz, little endian) go in 10 pieces. The header is in `firmware/px_irs.h`; `docs/pxir.js` makes both from a WAV file. The pedal does not send an IR back. SLOT's choice is `value * 21 / 101`.

**Frozen amps** (protocol 28). The AMP type FROZEN has four settings; the fifth value in the preset is the id of its numbers, 0..59, or 100 for none (the guitar passes through). SET, PUT and SLOT_PUT take it as any setting; MIDI and the footswitches cannot reach it. The pedal keeps the numbers by id (`firmware/px_frozen.h`), 184 bytes an entry: 36 little-endian floats (the stages, 3 or 4, then the 35 numbers of `engine/px_rig.h` frz_load) and 40 bytes the pedal does not read, what the amp was made from (`docs/pxfrozen.js`). An entry never changes under its id while a saved patch, a scene or the current sound names it. When no id is free, one that nothing names is given away, but not one of the last three handed out: so write a preset's numbers right before the preset. A preset file has them as `frozen`, up to 3 base64 texts, and the ids in the file count them (0, 1, 2).

| cmd | Request args | Reply args |
| --- | --- | --- |
| 1 INFO | — | protocol (21), firmware string (such as "v0.16.0"), identity string ("PocketX_0.16.0"), blocks (10), parameters per block (5), slots (52), name length (13) |
| 2 CAT_BLOCK | block | block, label string (such as "SYN"), name string (such as "SYNTH"), types, color |
| 3 CAT_TYPE | block, type | block, type, name string, parameters n, text mask (bit k: parameter k has its own value texts, see `TEXTS`), then n parameter-name strings |
| 4 TEXTS | block, type, k | block, type, k, then 101 strings: the text the pedal shows for values 0..100 ("" = the number itself) |
| 5 STATE | — | slot (0..51), flags (bit 0: the sound differs from the slot's, bit 1: the slot holds a saved preset), focused block, `P` (the current sound) |
| 6 SET | block, what, k, v | block, what, k, v (after clamping). what 0: parameter k = v (0..100); 1: on = v (0/1); 2: type = v. Starting in protocol 10, index 10 is Valve, with parameter k = 0 (Drive) and on/off. Protocol 11 adds k = 1 (Level, 0..48). |
| 7 ORDER | one byte per block (10) | rc (0 ok, 1 not a permutation) |
| 8 NAME | string | the name as stored (13 characters at most, other characters become "?") |
| 9 PUT | `P` | rc (0 ok, 1 invalid). Replaces the current sound (not saved) |
| 10 SELECT | slot | slot, rc. Loads the slot as the current sound (unsaved changes are dropped, as on the pedal) |
| 11 FOCUS | block | block. The pedal shows that block's page |
| 12 LIST | start, count (1..26) | start, count, then per slot: saved (0/1), name string |
| 13 SLOT_GET | slot | slot, saved, `P` (the factory preset when not saved) |
| 14 SLOT_PUT | slot, flags, [`P`] | slot, rc (0 ok, 1 invalid, 2 flash). flags bit 0: `P` follows and is stored as a saved preset (else the slot goes back to its factory preset); bit 1: write the flash now (else only in memory until `COMMIT`) |
| 15 COMMIT | — | rc (0 ok, 2 flash). Writes every slot to the flash (one write, about 0.3 s) |
| 16 SAVE | slot | slot, rc. Saves the current sound into the slot, writes the flash, the slot becomes the current one (as the pedal's SAVE) |
| 17 WATCH | on (0/1) | on. While on, the pedal pushes `STATE` (cmd 5) when the sound, the slot or the focused block changes on the pedal; it stops by itself 5 s after the last request |
| 18 PING | — | DSP load % (0..127), flags (bit 0: bypass, bit 1: second core, bit 2: a block is switched off for the load, protocol 8; bit 3: running at 396 MHz, protocol 27); since v40.1 also the peak load % since the preset was set and since boot (0..127 each), the late blocks and the blocks at the soft clipper since boot (2 bytes each: bits 0-6, 7-13, wrapping), the bytes of the main stack and of the interrupt stack never used since boot (2 bytes each, in units of 4 bytes); the Bluetooth test image adds the lowest free bytes of its heap and of its deepest task's stack (the same coding). Since v40.2 then a count n and n figures of 2 bytes each (bits 0-6, 7-13): v70 sends one per block, its share of an audio block's time over the last second in %, in the engine's block order, and since 0.11.0 three more after them, in tenths of a %: the output stage (leveller, PA cab IR and room, global EQ, limiter, soft clip), the input stage (the once-a-block set-up, DC filter, high-pass, hum filter, detectors) and the firmware's work around the engine (output conversion, load measurement) (the NAM, layer-split and LOADING figures of v40.2 to v67 are gone). `node tools/op.mjs dsp` reads them per preset. Since 0.18.0 four more figures follow in tenths of a %: the DSP block's time per audio block, p50, p99, p99.9 and the largest (px_timing.h); PING with the argument 1 reads them and then starts the histogram afresh (`node tools/timing.mjs`) |
| 23 DIAG | — | removed in v111 (only the Bluetooth test image answered it); no reply |
| 28 USB_AUDIO | nothing, or on (bit 0), reamp (bit 5, v102 prototype: the computer's playback is the input; not stored); protocol 18 (v110): with two more bytes, REAMP IN and REAMP OUT (each 0..36: 1 dB steps from -24 dB, 24 = 0 dB; stored) | on (0/1), rc (0 ok, 1 this firmware has no USB audio, 2 flash), state, n (20), then n counts of 4 bytes each (bits 0-6, 7-13, 14-20, 21-27), then (protocol 18) REAMP IN and REAMP OUT. Without an argument it only reads. With one it sets the USB AUDIO setting and, if it changed, writes it to the flash; see "USB audio" below |
| 29 FOOTSWITCH | nothing, or left, right, stomp (each 127: leave it) | left, right, stomp (0/1), bypass (0/1). In STOMP mode a press can toggle a block (0..9), Valve (10, protocol 10), or BYPASS (12). Protocol 17 adds momentary Whammy (13) as a STOMP assignment. It uses the press and release, and leaves the saved PITCH parameters intact. Protocol 24 adds, for parallel routing, 11 (path A on / off) and 14 (path B on / off) as STOMP assignments and gestures, and 20 (swap the paths: A alone, then B alone) as a gesture. A muted path is a run-time state, not part of the preset: it is not saved and a new preset clears it; with routing off the actions do nothing. Unassigned is 15. Protocol 9 adds four **gestures** to set and read in this order: left double tap, left hold, right double tap, right hold. Gestures support the same toggle actions as well as 16 tuner, 17 next preset, 18 previous preset and 19 STOMP/PATCH. Use 15 to turn a gesture off and 127 to leave it unchanged. Starting with v108, an unset double tap is reported as 17 and an unset hold as 15. In flash, 0xFF represents the default. The four gestures occupy slot bytes 95..98 in flash. `SAVE` stores the assignments with the preset. STOMP mode (hold CAB on the pedal) is written to flash with the next save. Protocol 25: see [Any setting on a footswitch](#any-setting-on-a-footswitch-protocol-25). |
| 30 SHED | nothing, or 1 (bring the blocks back) | block mask low 7 bits, block mask bits 7..13, count low 7 bits, count bits 7..13. The blocks the load safeguard switched off (bit b = block b; protocol 8, v75: it switches the heaviest block off for 4 blocks over 85 % in a row, up to 3 per preset, before it bypasses everything), and how many times it has since power-on. Request 1 sets them all to come back at the next audio block (they fade in). A change on the pedal that switches such a block or changes its type, or another preset, clears it too |
| 31 GLOBAL | nothing to read, or 11 values to set (16 with the PA output) | tuner A (0: 440, else 414 + n Hz), input high-pass Hz / 5, five output EQ gains (half-dB steps, 24 flat), limiter (0 off, else -n / 2 dB), one reserved (0; it was the delay tails), leveller (0 off, else its target is n - 1 dB over the guitar, 1..13; from 0.27.0 it stays 0 without the training's baseline), lights (bits 0..1: the tuner's lights, 0 blink 1 needle 2 strobe; bit 2: lights off; protocol 27, bit 3: CLOCK SPEED 360 MHz, 0 for 396, from the next start. To set bit 3, send bit 4 with it: without bit 4 the clock setting is kept). The global settings (protocol 9, v75), outside the presets. Set in the pedal's memory (the engine takes them at its next block); `COMMIT` writes them with the store (sector 0's spare 16 bytes). Then, on a pedal with the PA output, five more: cab IR (0/1), room reverb (0/1), reverb mix, decay, tone (0..100; past 100 the value is kept). Sent with 11 values, those are left as they are; an older pedal's reply ends after the 11th (sector 1's spare 16 bytes). Protocol 19 takes a 17th value, what uses the level training (bit 0: the leveller is the trained one, bit 1: the limiter is; refused without a baseline, and bit 1 needs the limiter at 1, -0.5 dB), and replies with four more: that value, then the baseline in half-dB steps under full scale: normal loudness, normal peak, loud peak (0: never trained). Protocol 21 takes an 18th value and replies with a 21st: the hum filter (0 off, 1 50 Hz, 2 60 Hz, 3 auto; past 3 it is kept) Protocol 25: eleven more bytes to set after the hum filter (29 in all) and at the end of the answer (32 in all): the face button of each block 0..9 and then of Valve, 0 FX, 1 MOD, 2 AMP, 3 CAB, 4 DLY, 5 REV, 6 none; a larger value leaves that one as it is. Protocol 26: four more, the buttons of blocks 10..13, after Valve's (33 to set, 36 in the answer). Three more to set after them (36): the training's baseline as the answer gives it (normal loudness, normal peak, loud peak), which an update puts back; one that is not a training clears it. Protocol 30: one more to set after those (37) and at the end of the answer (37): SYNTH NOISE, the level learned from the muted strings in half-dB steps under full scale (1..120, 0: off; past 120 it is kept). To set it without the baseline, send 127 as the first of the baseline's three: they are then kept. The PA output is not in this firmware: its five values are still sent and kept, and do nothing. |
| 32 TUNER | nothing, or 1 (open the pedal's tuner page: the output is muted) / 0 (close it) | frequency in 0.01 Hz (3 x 7 bits, 0: no note), 1 if the pedal's tuner page is open, the reference A (0: 440, else 414 + n). What the tuner hears now, steadied (the editor's stage view) |
| 35 TRAIN | nothing (read), 1 and what to switch on at the end (bit 0: the trained leveller, bit 1: the trained limiter) to start, 2 to learn SYNTH NOISE (protocol 30), or 0 to stop | state (0 off, 1 loud step, 2 normal step, 3 done, 4 loud was not 3 dB over normal; protocol 30: 5 listening to the muted strings, 6 learned, 7 not quiet enough), percent of this step, the guitar's level now (0..100), then the baseline measured (normal loudness, normal peak, loud peak). Protocol 19. When it is done the pedal sets the baseline and the controls itself: read `GLOBAL`, then `COMMIT`. In state 6 the first of the three is the noise, which the pedal has put in `GLOBAL`. A training the editor started stops after 5 s without a message |
| 36 LEVEL | nothing | 1 if a gate runs (0: the gate is off, or the pedal is in bypass), the level low 7 bits, level bits 7..13, 1 if the gate is open. The highest level the gate has heard since the last question, as a setting of its THRESH in half steps (0..200: 120 is THRESH 60): the gate opens where the level reaches THRESH. Protocol 20. Reading it changes nothing in the sound. The editor asks about 12 times a second while the gate's page is shown; `STATE` frames are still pushed in between |
| 37 FROZEN | 0, id: read; or 1, then an entry's 184 bytes packed as in NAM_WRITE: write | read: 0, id, 0 and the packed bytes, or 1 when there is none; write: 1, id (100 when it failed), result (0 done, 1 invalid, 2 flash, 3 all 60 ids are in use). The same bytes written again give the id they have. Protocol 28 |

### USB audio (protocol 4)

`USB_AUDIO` reads and sets the pedal's USB AUDIO setting ([USB-AUDIO.md](USB-AUDIO.md)), the same one as the fourth
row of the pedal's MIDI page. After a change the pedal sends this reply, and 150 ms later it leaves USB for one second
and comes back as another USB device, with or without the audio streams. The MIDI port goes away with it: the editor
must connect again (after about 3 s).

`state`: bit 0, the computer has the record stream open; bit 1, it is reading it; bit 2, it has the playback stream
open; bit 3, its playback is sounding.

The 20 counts, since the pedal started (they wrap at 2^28), in this order (a client reads `n` of them):

| # | Count |
| --- | --- |
| 1..3 | record stream: times started, packets sent, frames sent |
| 4 | record ring empty: a packet repeated its last frame. It rises when a change of type, order or model or a save holds the audio for a moment (the sound is silent then) |
| 5 | record ring full: a block was dropped because the computer was not reading |
| 6 | the computer asked for a packet and none was ready |
| 7 | the computer stopped reading for more than 20 ms with the stream still open |
| 8, 9 | packets one frame longer and one frame shorter than the pattern (how the pedal's clock is followed) |
| 10, 11 | the record ring's lowest and highest fill at a block's start, in frames, since the stream started |
| 12..14 | playback stream: times started, packets received, frames received |
| 15, 16 | playback ring empty (the playback starts over) and full (a packet dropped) |
| 17 | the time the last audio block spent on USB audio, in timer ticks (a block has 69,648) |
| 18 | record packets the computer took late: it left a USB frame or more without asking for one. Nothing the pedal can mend; macOS does it now and then in the first second of a stream |
| 19 | playback packets that came late: a USB frame or more without one |
| 20 | audio blocks whose output was asked for before their input (`firmware/px_aorder.h`). They are sent in the right order since v42; before, each was a block sent twice and one lost. It rises about twice a second while a stream is open, and with MIDI traffic, with or without USB audio |

The Bluetooth test image has no USB audio: it answers `0, 1, 0, 0`.

## Over Bluetooth

Since 0.19.7 the same frames also travel over Bluetooth LE MIDI (`firmware/px_ble_ed.h`, `docs/pxble.js`). There is no service of its own: a frame is a SysEx message on the pedal's standard BLE-MIDI characteristic (service `03B80E5A-EDE8-4B33-A751-6CE34EC4C700`, characteristic `7772E5DB-3868-4112-A1A9-F2669D106BF3`), cut into notifications and writes by the BLE-MIDI packet format. Rules:

- The pedal answers on the link a frame came in on: a frame from USB is answered on USB, one from Bluetooth on Bluetooth, and state pushes go the way of the last request. Nothing is sent over Bluetooth until a central is connected and has sent an editor frame.
- Only frames beginning `7D 4F 50` are taken. The update protocol (`ota-` frames) is dropped on the Bluetooth path: the firmware cannot be updated over the air.
- A frame is at most 640 bytes in. Replies wait in a ring of 1024 event packets (3 KB); a reply that does not fit is dropped whole and the editor asks again (its one retry).
- Web Bluetooth hides the ATT MTU, so `pxble.js` writes 20-byte notifications; the first catalogue read takes a few seconds longer than over USB, and the Editor waits up to 5 s for INFO and for replies on this link.
- There is no pairing (the stack runs without SMP): anyone in range can connect while BLUETOOTH is ON and edit the presets. Turn the setting off when done.
- Browsers: Chrome and Edge (computer, Android) through Web Bluetooth; on a Mac, pairing in Audio MIDI Setup also makes the pedal a Web MIDI port that the editor finds as it finds the USB one. Safari and iOS have neither.

## Preset files

The editor saves presets as JSON: `{"format": "openpocket-presets", "version": 1, "presets": [...]}`, each preset
`{"slot": 1..52, "name", "blocks": [{"block": "SYN", "on", "type": "type name", "params": [5 numbers]}...],
"order": ["GT", ...]}`. Blocks and types are written by name, so a file stays readable and survives a firmware
that adds types; a single preset is the same object with one preset in `presets`.

Protocol 12 uses the current 98-byte preset: the 94-byte block layout, Valve on/drive/level, then patch volume (0..100, 50 = 0 dB). Historical wire layouts are rejected rather than guessed.

Protocol 22 appends six routing bytes to the preset (104 bytes): `rt_split`, `rt_merge`, `rt_ga`, `rt_gb`, `rt_b0`, `rt_b1`. `rt_split` 0 means no routing (the serial chain). Otherwise the chain splits after `order[rt_split-1]` and merges before `order[rt_merge]` (`1 <= split < merge <= 10`). Between them a block whose bit is set in the mask (`rt_b0 | rt_b1 << 7`, bit = block id) runs on branch B and the others on branch A; a branch with no running block is the dry signal. The outputs add at their levels `rt_ga` and `rt_gb` (0..100, 80 = 0 dB, 100 = +6 dB). The GATE must come before the split. A preset that breaks these rules is refused by PUT (`rc` 1); one already stored that does so plays serially. In flash the routing rides in spare bits (`on[b]` bit 1 = branch B; the high nibbles of `order[0..5]` hold split, merge and the two levels), so the 112-byte slot and the store version are unchanged. Scenes do not carry routing.
SET block/action 11, operation 0, parameter 0 edits patch volume independently of the catalogue. It is not a footswitch action.
JSON presets carry `patchVolume` at patch level. GATE parameters are THRESH and RELEASE for NOISE GATE, THRESH, RELEASE and HUSH for NOISE SUPPRESSOR, THRESH, RANGE and RELEASE for TIGHT GATE. Files with `v` under 100 hold NOISE SUPPRESSOR with HUM as its third setting. GLOBAL's 9th value is reserved.

Flash formats 10 (no scenes) and 11 (with scenes) are the ones read and written since v99; they keep the layouts of formats 8 and 9 below with the DRIVE and FILTER blocks. Flash format 8 retains the 112-byte slots: the base preset and mark stay at 0..94, gestures at 95..98, Valve at 99..101, patch volume at 102, and footswitch assignment at 111. The transition build rewrites current format-7 slots once through the existing CRC-protected dual-copy commit. Unsupported older stores are retained read-only.

Protocol 26 stores 14 blocks in another place (see the [hardware handbook](HARDWARE-HANDBOOK.md)); it neither reads nor writes the ten-block store. A preset file with ten blocks is taken by the web editor: the four new blocks are off, at the end of the chain.

### Any setting on a footswitch (protocol 25)

FOOTSWITCH takes six more bytes after the four gestures, and its answer has seven more. Left, then right: **control, momentary (0/1), value**.

| Control | What | Value |
| --- | --- | --- |
| 0..49 | setting k of block b: `b * 5 + k` | 0..100 |
| 50..59 | block b on / off: `50 + b` | not used |
| 60, 61, 62 | Valve Drive, Level, on / off | 0..100, 0..48, not used |
| 63 | patch volume | 0..100 |
| 64, 65, 66 | path A, path B, BYPASS | not used |
| 67..69 | scene A, B, C | not used |
| 70..89 | protocol 26: setting k of block b, 10..13: `70 + (b - 10) * 5 + k` | 0..100 |
| 90..93 | protocol 26: block b on / off, 10..13: `90 + (b - 10)` | not used |
| 94 | protocol 29: scene D | not used |
| 126 (to set) | nothing | |
| 127 | to set: leave this footswitch as it is; in the answer: nothing, or the momentary Whammy (13 in the first two bytes) | |

The last byte of the answer says which are switched now (bit 0 left, bit 1 right); the state's hash covers it, so a watching editor hears of a press. The first two bytes and these are two views of one assignment: a latching on / off, Valve, path or BYPASS reads the same in both; any other reads 15 in the first two. Setting left or right the older way replaces it. A value past the end stops there; an unknown control changes nothing.

A switched setting, on / off or volume is laid over the preset on its way to the engine: `STATE` and `SET` go on speaking of the preset's own value.

In flash the assignments stand in the scene extension sectors, 0xE88 to 0xEF3 of each: 26 slots of four bytes (control with bit 7 for momentary, value; left, right; 0xFF none), `F`, 1, and a CRC16 of those 106 bytes. The header's CRC does not cover them, so 0.19.15 and earlier read the store as their own. The store is written in format 11 when a slot has scenes or such an assignment.

### Scenes in protocol 13

`STATE` appends the default scene plus one (zero when disabled), active scene (0–2), and Scene footswitch mode (0 or 1).
Enabled patches append three zero-terminated scene names. `SCENE` (33) takes one operation and its arguments.
Write replies contain a status byte (0 for success).

| Operation | Arguments |
|---|---|
| Enable or disable (1) | 1 or 0 |
| Select (2) | Scene index |
| Set default (3) | Scene index |
| Copy sound from the active scene (4) | Destination scene index |
| Name (5) | Scene index and up to nine printable ASCII bytes |
| Set Scene footswitch mode (6) | 1 or 0 |

With no arguments, `SCENE` returns status, the current patch encoded with its default scene active, and its scene record.
`SLOT_GET` appends the same record to its stored patch. `SLOT_PUT` and `PUT` can append it after the full preset.
The record starts with the default scene plus one. Zero represents a one-byte disabled record.
An enabled record has three 10-byte zero-padded names and two scene sounds in A-to-C order, skipping the default.
Each sound holds two 7-bit block-on masks, 50 block parameter bytes in block order, then Valve on, drive, level and patch volume.
Protocol 23 adds each scene's effect types: after the two sounds come 2 x 10 type bytes (block order, scene order as the sounds), 163 bytes in all. A scene either has all ten types of its own, or all ten bytes are 0x7F and it plays the patch's types (a record of 143 bytes, from an older firmware or file, is read as that). A mix of both, a retired type or one past the catalogue is refused (`rc` 1). Selecting a scene sets its types, with the short fade a type change already has. In flash the types ride in spare bits (bit 7 of the first five settings of each block, bit 7 of the first block-on mask for SYN's sixth bit, bit 7 of Valve on for "has own types"), so the stored scene record stays 143 bytes; on the wire every byte is below 128.
`PUT` without a scene record edits the active sound. `SAVE` persists the whole patch.

Scene-enabled stores use flash format 9. The ordinary slot holds the shared patch and the default scene's sound.
The matching flash copy holds the scene records in two extension sectors. The header CRC covers both the ordinary
slots and the extension, and the header is published after both have been written. Stores without scenes continue
to use format 8.

Protocol 14 retires Drop Tune from the catalogue while reserving its original type index. Older patches using that index open with the pitch block bypassed.

Protocol 16 appends scene count (0, 2 or 3) after the names in `STATE`. `SCENE` operation 7 takes 2 or 3.
In saved and exported scene records, bit 2 of the default-scene byte marks a two-scene patch.
The low two bits still encode the default plus one. Both alternate sounds and all three names stay in the record.

### The fourth scene (protocol 29)

`SCENE` operation 7 takes 2, 3 or 4, and scene indexes go to 3. The first time a patch goes to 4, D is a copy of the sound that plays.
In `STATE`, D's name follows the scene count (always there on a patch with scenes, empty without a D).
The first byte of a record is the default scene plus one, 1 to 3, with bit 2 set for two scenes in use, or 1 to 4 with bit 3 set (9 to 12) for four.
A patch that has a D, in use or hidden, has a longer record: after the record of protocol 23 (211 bytes with 14 blocks) come D's name (10 bytes),
the third sound that is not the default's, and its 14 types, 311 bytes in all. D's types are always its own, never 0x7F. A record without the last
100 bytes has no D, and the first byte may then not have bit 3.
The editor sends a pedal with protocol 28 or lower the record without D. If D was the default, the preset's own sound is D's; it becomes C, the default.

In flash D stands apart from the other scenes, in 0xF8000 (copy A) and 0xFA000 (copy B): two sectors a copy, 26 records of 90 bytes each, and at 0xE00
`D`, 1, the sequence number of the store's copy (4 bytes, little-endian) and a CRC16 of all that. They are written before the header, and only when a
patch has a D. The header's CRC does not cover them, so 0.23.0 reads the store as its own. What it saves has another sequence number, and D is then gone:
such a patch goes on with three scenes. `firmware/px_store.h` `st_d_read`.

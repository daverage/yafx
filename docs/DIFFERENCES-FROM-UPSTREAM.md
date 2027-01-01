# OpenPocket and Yet Another FX: a shared foundation, different intentions

Yet Another FX (YAFX) is an independent fork and evolution of [isod89/openpocket](https://github.com/isod89/openpocket), and thanks go to its author and
contributors for the chip research, the installer, the update path and the first editor. The two projects have since
gone in different directions. This page says exactly where, so you can choose which firmware you want.

**What was compared:** `isod89/openpocket` `main` at commit `995c84b` (v42, the latest at the time of writing) against this
repository at 0.28.0. Both projects share the original OpenPocket history; the comparison baseline is not necessarily the fork point.
Counts below come from the two source trees; where something is only read from source and not tested on a pedal, it
says so.

## In one paragraph

The original is a **guitar amp-and-effects multi-effects** (amps, cabinets, neural amp models, drives, delay, reverb).
YAFX puts **pitch shifting, octaves, waveform-following synths, boosts, scenes and live footswitch control** first. For a long
time it had no amps, cabinets, delay or reverb; now it has the original's back, in four blocks of their own. What it still
does not have is the original's pitch-tracking synths. Neither is intended to replace the other.

## At a glance

| | Original (v42) | YAFX (0.28.0) |
|---|---|---|
| Focus | Amps, cabinets, drives, delay, reverb, modulation, pitch | Pitch, synths, boosts, filters, modulation; amps, cabinets, delay and reverb beside them |
| Effect blocks | 12: gate, comp, pitch, special FX, synth, drive, amp, cab, EQ, mod, delay, reverb | 14 reorderable: gate, boost / preamp, dynamics, pitch, synth, filter, drive / fuzz, special FX, amp, cab, EQ, modulation, delay, reverb. A separate Valve input stage sits ahead of them |
| Amps and cabinets | 8 fitted amps, 7 cabinets, user cabinet IRs | The same 8 amps and JCM900 B, the same 7 cabinets, and 21 slots for your own cabinet IRs (new in 0.28.0) |
| Neural amp models (NAM A2) | 12 factory models, 16 user slots, TONE3000 download in the editor | 4 of those models built in and the other 8 as files in the editor (new in 0.28.0), and 19 user slots filled from .nam files; 48 kHz captures are fitted to 44.1 kHz |
| Delay and reverb | 8 delays, 8 reverbs | The same 8 delays and 8 reverbs; tails do not ring on after a preset change |
| Drive pedals | TS9, Klon, M77, HM-2, Fuzz Face | TS9, Klon, M77, HM-2, Fuzz Face, Poly Oct Fuzz, Acoustic Drive, and four ported from open source: Rodent (RAT style), Muff (Big Muff), Brit Crunch and Monarch (King of Tone) |
| Freeze | none | The editor turns a drive and its amp into one lighter fitted amp, kept with the preset |
| Pitch | Octaver, poly octave, Whammy (±24 st), harmonizer, detune | Poly Octave, POG Octave HQ, Lowest Octave HQ, Pitch Shift and Whammy (±12 st) on a low-latency time-domain engine, Bass Sim, Octaver, Smart Harmony, 13-interval Harmonizer and dual-voice Detune on the Pitch Shift engine |
| Synths | Pitch-tracking synths (organ, strings, choir, mono synth with ladder filter, PWM, bass synth, 12-string, sitar, and more) | The chord synths (organs, strings, choir, brass, pipe organ, arcade) never guess which note you play (v96): they follow picks, bends, slides and mutes. One pitch-tracking voice for single notes, Mono Synth |
| Boosts | none as a block | Boost / Preamp block: Range Master, EP Boost, Maximizer, Enhance, Acoustic Pre, Signature, BMBoost |
| Presets | 24 factory, 28 user | 31 factory, 21 initially blank (52 slots in both) |
| Footswitches | Patch mode only | Patch, Stomp and Scene modes, saved per patch, with hold and double-tap actions editable on the pedal |
| Scenes | none | Two, three or four per patch, each with a MIDI number of its own |
| Global settings | none | Leveller, five-band EQ, input high-pass, hum filter, limiter |
| Web editor | Presets, NAM and IR library, TONE3000 | Presets, scenes, footswitch actions, your NAM captures and cabinet IRs, global settings, Stage view with a large display and tuner, MIDI learn, JSON backup |
| USB | MIDI, USB audio | MIDI, USB audio, and a reamp mode for testing effects on the pedal itself |
| Overload | Pedal drops to bypass | Pedal sheds blocks and recovers when the load drops. **FX + PUSH** retries paused blocks |
| Simulator | Yes | Inherited from OpenPocket, updated for scenes, gestures and the new chain |

## What was removed

- **The editor's model and IR library** with its TONE3000 link. Your own captures and cabinet IRs are loaded from files.
- **Delay and reverb tails** that ring on after a preset change.
- **The pitch-tracking synths.** They were replaced by the filter-bank and waveform-following synths (v96). Mono Synth, a new one, tracks single notes again.

**Removed once, and back again:** the amp, cabinet, delay and reverb blocks, the NAM engine and the drives TS9, Klon, M77 and HM-2
(removed in the v70 and v99 reworks, `548ab03`). [NAM.md](NAM.md) describes the NAM engine.

## What was added

- **Pitch** (v49 to v106): Poly Octave, Lowest Octave HQ, Pitch Shift (-12 to +12 semitones, about 14 ms), Whammy
  with a momentary footswitch mode. Details: [PEDALS.md](PEDALS.md).
- **Synths** (v96 onward): [SOUNDS-AND-CONTROLS.md](SOUNDS-AND-CONTROLS.md#syn--waveform-following-synths).
- **Boost / Preamp block** (v75 onward) with BMBoost, Signature, Range Master, EP Boost, Maximizer and Acoustic Pre.
- **Special FX and drives:** Acoustic Sim (v101), Bass Sim, Talk Box, Fuzz Face fitted to its solved circuit, Poly Oct Fuzz, Acoustic Drive,
  Rodent, Muff, Brit Crunch, Monarch, wahs (one of them for a momentary footswitch), tremolos, rotary.
- **Valve input stage** (v81), independent patch volume (v95), noise suppressor (v95).
- **Scenes** (v97) and **per-patch footswitch modes** (v100). Footswitch gestures can be edited on the pedal (v108).
- **Leveller, global EQ, input high-pass and limiter** (v107), and a review of every effect's level.
- **Level training** for the leveller and limiter, and the Tight Gate.
- **New chord synths:** Ensemble, Choir and Hammond replace the earlier organ, string, choir, brass and pipe types.
- **Stage view and a better tuner** (v75 onward), USB **reamp** (v102).
- **Parallel paths:** the chain splits in two and merges again, over both cores.
- **Freeze:** a drive and its amp fitted as one amp in the browser, for less load.
- **Load handling:** shedding a block instead of dropping to bypass. The end of a heavy chain, and NAM, are shared with the second core.
- **396 MHz** on a BlackBox, with a return to 360 after a crash.

Release notes for every version are in [CHANGELOG.md](CHANGELOG.md).

## What stayed the same

The chip research and hardware handbook, the browser installer and the `.fwsc` update path, the SD-card and Mac
rescue routes, USB MIDI and USB audio, the host-side tests and the build in a pinned container.

## Before you switch from the original

- **Original OpenPocket presets are not compatible with YAFX.** Back up your presets from the original editor and rebuild your sounds in YAFX. The reverse direction is also incompatible.
- **Technical storage note:** upstream v42 stores presets in format 5; YAFX 0.28.0 reads formats 10 and 11 only. The current source leaves older stores unread and unwritten (`st_ok = 0`). Direct on-device migration and recovery of the old store have not been verified. This does not change the confirmed preset incompatibility.
- **Keep the official firmware file** for your pedal. The installer takes the pedal back to it. See
  [RESCUE.md](RESCUE.md) if a pedal will not boot.
- **Going back to the original** is also an install from the original's installer page. Your presets from this
  fork will not be read there either.

## Keeping up with the original

The comparison uses upstream v42 as its documented baseline, not a claim about the latest upstream release. Changes made there are not merged
automatically; this fork has diverged too far for that, so anything wanted from upstream is ported by hand.

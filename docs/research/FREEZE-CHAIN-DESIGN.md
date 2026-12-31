# Freeze a chain: design and results (in the editor on the branch `freeze`, not released)

Replace the drive-to-amp part of a preset with one fitted native amp, made in the web editor. (Not E2 "Freeze", the held chord, in WORK-PACKAGES.md.)

## Evidence (BlackBox, 360 MHz, test build 0.22.901, with a 4x12 V30)

| Chain | Load | Tone, rms | Loudness |
|---|---|---|---|
| KLON + JCM900 -> 3 stages | 44 -> 35 % | 0.44 dB | -0.5 dB |
| NAM 6505 -> 4 stages | 52 -> 39 % | 0.71 dB | -0.4 dB |
| RANGE MASTER + Valve + NAM SUPER 59 -> 3 stages | 57 -> 35 % | 0.83 dB | -0.3 dB |

- `tools/freeze/fit_fast.py`: 45 s with 14 processes; 32 s with 6, starting from JCM900, SHIRLEY and PRO MOD only (`--steps 4 8 4`), nearly the same scores.
- The engine in WebAssembly (Node, M5 Pro) renders 15.9 s through an amp in 49 to 55 ms, against 35 ms native. The scoring is not yet written or timed in JavaScript, nor is a slower laptop.

## Trial of 24 chains (2026-12-30, host only)

`tools/freeze/trial.py` fits many chains; `tools/freeze/volume.py` turns the guitar down from +6 to -30 dB and compares tone, loudness and dirt. Clips the fit never heard, behind the 4x12 V30.

**Requirement (owner): a frozen amp must follow the guitar's volume knob much as the original chain does.** So fit with `--levels=-27,-15,0,6`, and judge a freeze over that range, not at one level.

| Result | Chains | Tone error, +6 to -24 dB |
|---|---|---|
| Good (12) | EP BOOST > TWIN, Valve > TWIN, EQ > AC15, RANGE MASTER > AC15, KLON > EQ > AC15, SIGNATURE > JCM2000, TS9 > MARK IV, TS9 > 5150, TS9 > EQ > EP BOOST > JCM900, KLON > JCM900, NAM 6505 (4 stages), TS9 > NAM JCM900 | under 1 dB |
| Fair (8) | HM-2 > 5150, BMBOOST > M77 > EQ > PRO MOD, NAM TWIN, NAM MARK IV hot, NAM 5150 > EQ, Valve > MAXIMIZER > KLON > NAM JVM, EP BOOST > KLON > EQ > NAM SHIRLEY, RANGE MASTER > Valve > NAM SUPER 59 (4 stages) | about 1 to 1.7 dB |
| Poor (4) | all three with FUZZ FACE, NAM AC15 | 1.5 to 6 dB |

- A NAM clicks as the engine starts. The click skewed every NAM fit made before `LEAD` in `fit_chain.py` (the test build 0.22.901's too); the NAM rows above are refits without it (`build/freeze/*_wide2.json`). Native rows are from fits at -12, 0 and +6 dB, which hold down to -24.
- Listening clips: `tools/freeze/volume_clips.py`. Owner's verdict on the four NAM chains there (2026-12-30): no real difference to hear.
- FUZZ FACE must stay live: turned down, the frozen one is 3 to 8 dB off in loudness; a longer search does not help. Freezing only what follows it is not tried.
- A longer search (all starts, twice the steps) changed little; fitting at lower guitar volumes improved most NAM chains when turned down.
- Native chains gain little load: a frozen amp costs 24 (3 stages) or 28 % (4), so only the pedals' share is saved, and TWIN chains would cost more. NAM (42.5 %) is where it pays.

## On the pedal (BlackBox, 360 MHz, test build 0.22.902, frozen amps in NAM slots, 4x12 V30, Leveller off)

| Chain | Load | Tone, full / -18 dB | Loudness, full / -18 dB |
|---|---|---|---|
| KLON + JCM900 (3 stages) | 44 -> 35 % | 0.5 / 0.5 dB | -0.3 / 0.0 dB |
| NAM 6505 (4) | 52 -> 39 % | 0.9 / 1.0 dB | -0.3 / +0.1 dB |
| RANGE MASTER + Valve + NAM SUPER 59 (4) | 57 -> 40 % | 1.1 / 0.4 dB | -1.1 / +0.4 dB |
| TS9 + NAM JCM900 (4) | 55 -> 40 % | 0.4 / 0.5 dB | +0.1 / -0.2 dB |
| EP BOOST + KLON + EQ + NAM SHIRLEY (4) | 56 -> 39 % | 0.7 / 0.8 dB | 0.0 / +0.2 dB |

-18 dB: the guitar's volume turned down. Work steps 1 (engine) and the slot format of 2 are done on the branch `freeze`: a slot's level is under NAM's trim (`fz_slot`, tests/fit/freezelib.c), 36 floats, header version 2; GAIN is the level going in.

## EQ on the owner's tracks (2026-12-30, host; `tools/freeze/eq_compare.py`, `refit.py`, `eq_page.py`)

The owner heard the EQ differ on the pedal. Confirmed: the loops hid it. On Solo, Muting and Unmuting and Heavy fast riff at real level (a file's 0.5 at the input, 1.5 dB above the loudest fit level), loudness matched, the flashed fits miss by up to 4.5 to 5 dB, mostly at 80 to 150 Hz.

EQ error, rms dB, 75 Hz to 8.5 kHz, mean over three tracks and three guitar volumes (0, -9, -18 dB), on parts the refit never heard:

| | Flashed | Refitted | Largest loudness error, flashed / refitted |
|---|---|---|---|
| KLON900 | 1.22 | 0.64 | 0.6 / 0.6 dB |
| 6505 | 1.33 | 1.06 | 0.8 / 0.3 dB |
| SUPER59 | 1.21 | 1.04 | 1.0 / 0.4 dB |
| TS9 900 | 0.76 | 0.46 | 0.6 / 0.4 dB |
| KLNSHIR | 1.09 | 0.69 | 0.8 / 0.7 dB |

- Refit: real levels (-24 to +3 dB), low strings in the material, tone counted twice, loudness trimmed last. About a minute a chain.
- KLNSHIR needs the voice peak at 117 Hz, +18 dB; FRZ_LIM in engine/px_rig.h stops at 300 Hz, so its refit needs new firmware (limits only, no load). The other four fit 0.22.902 as it is. The wider limits did not help SUPER59 and hardly helped 6505.
- Still open: 6505 is 2.3 dB short at 105 Hz; SUPER59 is 1 to 2 dB bright from 1 kHz.
- Refits: build/freeze/best.json. Not on the pedal yet, not judged by ear.

## Which training audio, and is it the amp model (2026-12-30, host)

Judged on six new recordings of the owner's (assets/New, one with the guitar's volume really turned; **never to be trained on**), `NEW=1 eq_compare.py`, `table_new.py`. EQ error, rms dB, mean of five chains:

| Fit | Mean | Note |
|---|---|---|
| flashed (0.22.902) | 0.96 | |
| `best`: carried on from the flashed fits, hand-set | 0.72 | |
| `new`: from nothing, loops and 8 s of the owner's tracks | 0.77 | best for 6505 (0.63) |
| `pol`: NAM's v3_0_0.wav, polished on all its playing (120 s) | 0.93 | far more lows than a guitar |
| `mix`: `new`, polished on that and the real guitar | 0.78 | |
| `own` / `ownp`: YAFX's own file, 19 s / polished on 74 s | 0.75 / 0.74 | best for KLON900, KLNSHIR |
| `own2`: with a modelled volume knob, plucked notes, a sweep (113 s) | 0.73 | best for TS9 900 (0.37) |
| `srn`: 19 s and an 8 s siren | 0.84 | best for SUPER59 (0.98), harms KLON900 |
| **picked** from these on separate loops (`choose.py`) | **0.70** | picks well for four; for SUPER59 it keeps the flashed fit |

- The training audio is no longer the limit; which start and which audio suit a chain is. So: several attempts, the best kept.
- Two filters more before the first stage and one after the last (`EXT=1`) help nothing: 0.87 against 0.84 for a control with the same extra steps. On SUPER59 the richer model even fits its training audio worse, so the search gets stuck.
- SUPER59 turned down has up to 5 dB too much at 80 to 95 Hz; about right at full volume. The shape of the triode curve and the bias shift are fixed; changing them did not help (below).
- `mix` for 6505 and `own2` for KLNSHIR need the voice peak below 300 Hz and the bass above 500 Hz: FRZ_LIM widened for it.

On the pedal (BlackBox, test build 0.22.903; the picked fits, SUPER59 from `srn`), frozen against original:

| Chain | Load | Tone, full / -18 dB | Loudness, full / -18 dB |
|---|---|---|---|
| KLON900 | 42 -> 33 % | 0.5 / 0.5 dB | +0.2 / -0.2 dB |
| 6505 | 50 -> 37 % | 0.3 / 1.0 dB | +0.5 / +0.3 dB |
| SUPER59 | 56 -> 37 % | 1.6 / 0.7 dB | +0.2 / +0.5 dB |
| TS9 900 | 53 -> 37 % | 0.5 / 0.5 dB | +0.2 / -0.1 dB |
| KLNSHIR | 56 -> 37 % | 0.6 / 0.7 dB | +0.4 / +0.2 dB |

Loops at a hot level, tone by 21 bands. SUPER59 at full volume is worse than the fit before it (1.1 dB): 5 dB short at 8 kHz. Not judged by ear yet.

## In the editor (2026-12-30)

- `tools/freeze/best.py CHAIN NAME STAGES OUT`: the whole desktop process in one command. Starts on three kinds of audio, half the finalists dropped after 4 steps, the best two polished, the winner picked on playing no fit heard (second halves of the owner's three older tracks, three loops). About 5 minutes a chain.
- `docs/pxfreezerun.js`: a shorter recipe for the browser, on two kinds of audio (`docs/freeze_di.wav`, the owner's recordings in it with their leave). 96 to 155 s a chain with 14 workers on an M5 Pro; no slower computer timed.
- EQ error on the owner's test set, mean of five chains: hand-picked on the pedal 0.64, `best.py` 0.68, browser 0.74 dB. SUPER59: 0.98, 1.10, 1.20.
- The matrix J J' must be summed in double precision: in single it is 0.2 % off and the steps go wrong.
- The load shown for after (`edcost.js` frozenLoad) was 2.2 points above the pedal on average over 21 chains (2.9 at most). The cause was the Leveller, off in that test and worth 2 points: the estimate now counts what the pedal says its output stage takes, and is right with it on or off.
- Scenes: every scene that plays the very same chain changes, the others keep their own sound.

**The triode curve and the bias shift, tried (2026-12-31, host): no gain.** The three weakest NAM chains refitted (`freeze.py --halve`, from the loops) with the engine's curve changed for the fit only. EQ error on the owner's test set, rms dB:

| Variant | NAM AC15 | MARK IV hot | SUPER59 | Mean |
|---|---|---|---|---|
| as it is | 1.46 | 1.39 | 1.19 | 1.35 |
| symmetric | 1.51 | 1.49 | 1.20 | 1.40 |
| grid side limits harder (0.4) | 1.58 | 1.40 | 1.27 | 1.42 |
| softer knee | 1.42 | 1.42 | 1.06 | 1.30 |
| bias shift x 3 | 1.49 | 1.48 | 1.29 | 1.42 |
| no bias shift | 1.64 | 1.31 | 1.11 | 1.35 |

The softer knee's 0.05 dB is one fit a cell, no more than different starts give, and not worth an engine change. The limit on these captures is elsewhere.

## The editor's fits on the pedal (2026-12-30, BlackBox, 360 MHz, test build 0.22.903, 21 chains, 4x12 V30, Leveller off)

Original and frozen reamped over USB, four 1 s pieces of the owner's test set, full and -18 dB. Two takes of one sound differ by 0.03 to 0.12 dB. Tone: rms over 1/6-octave bands, 75 Hz to 8.5 kHz, level matched.

| Chains | Load | Tone, full / -18 dB |
|---|---|---|
| NAM with or without pedals (9) | 50 to 59 -> 36.5 to 37 % | 0.49 to 1.32 / 0.48 to 2.32 dB |
| Native with drives or boosts, EQ (9) | 38 to 49 -> 32 to 37 % | 0.17 to 1.00 / 0.23 to 0.79 dB |
| EP BOOST > TWIN, Valve > TWIN | 27, 29 -> 37 % (dearer) | 0.23, 0.36 / 0.23, 0.35 dB |
| EQ > AC15 | 34 -> 37 % (dearer) | 0.36 / 0.44 dB |

- Mean tone error 0.64 / 0.71 dB, the host engine says 0.70 / 0.64 for the same playing: the pedal does what the fit promised. Loudness within 0.5 dB on every chain. Nothing was shed or bypassed.
- Weakest: NAM AC15 1.32 / 2.32, SUPER59 1.04 / 1.49, Valve > MAXIMIZER > KLON > NAM JVM 1.03 / 1.41, NAM MARK IV hot 1.24 / 1.17.
- Measuring: takes must be put in step (the dry channel) and compared without a loudness gate; else the gate keeps different blocks and up to 1 dB of false error appears.
- The editor page itself, in Chromium against this pedal: TS9 > AC15 frozen in 138 s, kept in U8, played at 37 % (39 promised, before the correction), unfrozen; the pedal had its own sound back.

## For the player

1. **Freeze** in the editor's Sound page, on a preset with an AMP on. It says which blocks go in, the load now, and an estimate after.
2. It fits in the browser (Web Workers, cancel at any time; the pedal is not involved).
3. Listen: original and frozen, same loudness, on a bundled loop. It shows the match, played quietly, normally and hard, and warns when it is poor.
4. Keep it: the preset gets the frozen amp, the blocks it replaces go off, and **Unfreeze** reads from the pedal what they were.

## What can be frozen

- Yes: the Valve, BST, DRV (not FUZZ FACE), EQ and AMP (native or NAM), when they are next to each other in the chain and end at the AMP.
- Stay live: GATE (it needs the guitar), the CAB, and everything after the AMP.
- Refused: anything moving or remembering (DYN, PITCH, SYNTH, SFX, MOD, FILTER, DELAY, REVERB) between the frozen blocks; parallel paths through them; scenes or footswitches that change a frozen block.

## Storage: a frozen amp belongs to the patch (2026-12-31)

AMP type FROZEN, four settings; its fifth value is the id of its numbers in a pool in flash, 0xF4000..0xF8000 (`firmware/px_frozen.h`; the update loader already leaves it alone). 60 ids, 192 bytes each, with the original chain for Unfreeze. The preset format does not change, and each scene can have its own. A file and a backup carry the numbers (`docs/pxfrozen.js`). `tests/test_frozen.c` cuts the power at the steps of a write that also gives an id away and moves a sector.

When all 60 ids hold something, each new one costs a sector erase (294 erases for 300 writes in that test).

Before this (test builds up to 0.22.903) a frozen amp was a second kind of entry in the 11 NAM slots. That form was never released and is gone: such a slot now reads as empty.

## Work, in order

1. Engine: a type plays the fitted amp (`rc_frz` -> the amp path with its numbers, bit-identical for everything else); cost and two-core sharing (NAM adds 1.5 ms, a frozen amp should not); host tests.
2. Firmware and protocol: the pool, FROZEN (protocol 28), store tests.
3. Browser fitter: the engine with an entry for one amp's numbers, the solver and the scoring in workers, checked against `fit_fast.py`.
4. Editor: the dialog, A/B, Unfreeze, load estimate, manuals.

## Risks

- RAM: 572 bytes free in the main RAM of 0.22.0. The numbers must share the network's own weights buffer.
- SUPER 59 needs 4 stages; its largest error is now at full guitar volume (1.3 to 1.4 dB).
- 4 of the 24 chains tried freeze poorly: the editor must measure the match over guitar volumes and refuse or warn.
- Judged by ear on computer renders only; on the pedal measured, not yet judged.

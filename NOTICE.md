# Credits and licences

OpenPocket is GPL-3.0-only (`LICENSE`), except the parts below, which keep their own licences.
GPL-3.0 and AGPL-3.0 parts may be combined in one work (section 13 of both): the AGPL files stay under the AGPL, and a firmware, editor or simulator built with them carries both.

| Part | Origin | Licence |
| --- | --- | --- |
| `firmware/bsp/` (chip support: startup, interrupts, second core, flash, USB-MIDI device, M-UPGRADE update entry `ota.c`) | [felucca-bsp](https://github.com/hugelton/felucca-bsp), Leo Kuroshita / Hügelton Instruments and contributors. `chip/ota.c` changed for OpenPocket (identity read at run time). `chip/usb.c` changed for OpenPocket's USB audio (v42): the audio streams switched at run time (`FELUCCA_UAC_SWITCH`), the record stream's packet pacing of felucca-bsp `e79a1f8`, the playback mix in integers, fewer controller reads a poll. | MPL-2.0 (`LICENSES/MPL-2.0.txt`) |
| `loader/` (update loader) | felucca-bsp `loader/`, changed for the Pocket X flash layout | MPL-2.0 |
| `docs/pxota.js`, `docs/pxpkg.js`, `tools/pxpkg.py`, `tools/mkloader.py`, `tools/lz4blk.py` | adapted from [Felucca](https://github.com/hugelton/Felucca)'s web installer and build tools (as used by CLIPPER and SLOOP) | GPL-3.0 |
| `firmware/sdk/` (I2S and DAC drivers as LLVM bitcode, SPL, cfg files) | JieLi AC79 SDK V1.2.0 (fw-AC79_AIoT_SDK) | Apache-2.0 (`LICENSES/Apache-2.0.txt`) |
| `firmware/px_cacheram.h` (data-cache ways as RAM) | [melodee](https://github.com/keremimo/melodee) `firmware/hal/fm1_cache.h`, Kerem Kilic (Ellic Studio), after the AC79 SDK's cache way setup | GPL-3.0 |
| `firmware/fonts.h` (bitmaps generated from Barlow Condensed) | [Barlow](https://github.com/jpt/barlow), The Barlow Project Authors | SIL OFL 1.1 (`LICENSES/OFL-1.1-Barlow.txt`) |
| `firmware/fonts.h` (bitmaps generated from Inter) | [Inter](https://github.com/rsms/inter), The Inter Project Authors | SIL OFL 1.1 (`LICENSES/OFL-1.1-Inter.txt`) |
| `engine/px_pa_ir.h` (the PA output's cabinet IR) | resampled and shortened from [Guitarix](https://github.com/brummer10/guitarix)'s 4x12 cabinet (`cab_data_4x12` in `trunk/src/gx_head/engine/gx_cabinet_data.cc`), Copyright (C) 2009, 2010 Hermann Meyer, James Warden, Andreas Degert; (C) 2011 Pete Shorthose | GPL-2.0-or-later, used under GPL-3.0 |
| `engine/px_rodent.h` (the RODENT drive) and the reference in `tests/engine/rodent_test.c` | ported to C from [Rodent](https://github.com/accraze/rodent) 0.2.0, Copyright (C) accraze | GPL-3.0-or-later |
| `engine/px_muff.h`, `tools/gen_muff.py` (the MUFF drive) and the reference in `tests/engine/muff_test.c` | ported to C from [BYOD](https://github.com/Chowdhury-DSP/BYOD) (`big_muff`, `BigMuffTone`), Copyright (C) Jatin Chowdhury | GPL-3.0 |
| `engine/px_crunch.h` (the BRIT CRUNCH drive) and `tests/engine/crunch_test.c` | ported to C from [Timbrex](https://github.com/victorcosta/timbrex)'s Cruncher, Copyright (C) Victor Costa | AGPL-3.0 (`LICENSES/AGPL-3.0.txt`) |
| `engine/px_monarch.h` (the MONARCH drive) and `tests/engine/monarch_test.c` | ported to C from [Monarch of Tone](https://github.com/tehguitarist/Monarch-of-Tone) (`src/dsp`), Copyright (C) tehguitarist | AGPL-3.0 (`LICENSES/AGPL-3.0.txt`) |
| `assets/loops/*.wav` (guitar loops for the simulator) | cut from [Guitar-TECHS](https://zenodo.org/records/14963133), credits in `assets/loops/ATTRIBUTION.md` | CC BY 4.0 |
| (removed in Synth2; kept on the `synth` branch) `engine/px_acoustic.h` (v48: the CELLO and TRUMPET MODEL waveguides) | written for OpenPocket from the bowed-string and brass algorithms of the [Synthesis ToolKit (STK)](https://github.com/thestk/stk) `Bowed` and `Brass`, Copyright (c) 1995-2023 Perry R. Cook and Gary P. Scavone, with their structure and starting constants. STK's licence: "Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions: The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software." (The software is provided "as is", without warranty of any kind.) | MIT-style (STK), within GPL-3.0 |

The factory NAM models (`engine/px_nam_factory.h`, v37; removed from YAFX, still in its history) were A2-Lite networks trained by OpenPocket from Neural Amp
Modeler community captures ([pelennor2170/NAM_models](https://github.com/pelennor2170/NAM_models), GPL v3; authors
in `docs/NAM.md`) played with DI guitar from [Alec-Wright/Automated-GuitarAmpModelling](https://github.com/Alec-Wright/Automated-GuitarAmpModelling)
(GPL v3). The NAM A2 architecture is from Neural Amp Modeler (Steven Atkinson, MIT); `engine/px_nam.c`,
`tools/nam_a2.py` and `tools/train_a2.py` were written for OpenPocket from the published architecture.

Contributors: **Vince Speelman ([VinSpee](https://github.com/VinSpee))**: the simulator's WebAssembly engine and its sound, the
command-line flasher, MIDI, the Bluetooth test image (removed in v111, at the tag `archive/pre-gold`), and v41's two-core NAM work (the network split by layers, the `rdm` / `post4` / `post5` routines, 24 KB of RAM
freed, the faster preset switches with LOADING, PING's DSP health and `tools/dsp.mjs`, the pedal screen's quick wins;
pull request #22), and v42's web editor in four sections (#23), the pedal's reworked controls and diagnostics pages
(#24) and USB audio (#25).
**Ivan Shevchuk ([Testing7B](https://github.com/Testing7B))**: v42's check and restore of the BlackBox V21 factory
sounds (pull request #26).

Sound models: the names refer to the gear that inspired each voicing (circuit analyses published by ElectroSmash,
Electric Druid, R.G. Keen / GEOFEX, Rob Robinette, Duncan's Tone Stack Calculator; speaker data sheets; manufacturers'
manuals). All trademarks belong to their owners; OpenPocket is not affiliated with Donner, M-VAVE or any gear maker.

No part of the official Pocket X / BlackBox firmware is in this repository. The installer's way back to the official
firmware uses the file you download from the maker; it is checked in your browser and never uploaded.

## IDMT-SMT-Guitar V2 (research evaluation only, not distributed)
Fraunhofer IDMT, Zenodo 10.5281/zenodo.7544110, CC BY-NC-ND 4.0. Used locally for FastTrack tracker evaluation (tests/archive/fasttrack); audio is neither modified nor redistributed. C. Kehling, J. Abesser, C. Dittmar, G. Schuller, "Automatic tablature transcription of electric guitar recordings by estimation of score- and instrument-related parameters", DAFx 2014.

## Showdown (documentation renderer)

Showdown 2.1.0 is distributed under the MIT licence, copyright (c) 2018,2021 ShowdownJS. The unmodified browser distribution and licence are in `docs/vendor/`. Source: https://github.com/showdownjs/showdown/tree/2.1.0. It is used only for the website documentation, not the firmware.

## Optimist Bluetooth LE stack

YAFX uses the Optimist BLE stack by hdavid and the Optimist contributors, pinned at `c49054f57fe2` and used under GPL-3.0-only. The vendored radio tables retain their Apache-2.0 licence. See [provenance, licences and local changes](third_party/optimist_ble/README.md).

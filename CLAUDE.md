# CLAUDE.md
<!-- codebase-memory-mcp:start -->
For structural codebase exploration, use the installed `codebase-memory` skill.
<!-- codebase-memory-mcp:end -->
This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

OpenPocket is from-scratch guitar multi-effects firmware for the Donner Pocket X and M-VAVE BlackBox (JieLi AC791N, two cores, float FPU), plus a browser installer and preset editor (`docs/`, served on GitHub Pages). See also `AGENTS.md` and the project skills in `.claude/skills/` (`verify`, `openpocket-toolchain`, `openpocket-simulator`, `openpocket-flash`, `openpocket-rescue`).

## Current plan and memory

- The next-work plan, its design notes and its progress log are in [docs/WORK-PACKAGES.md](docs/WORK-PACKAGES.md); update its status table and log with each step. Tickets 1 to 41 are in [docs/RANKED-UPDATES.md](docs/RANKED-UPDATES.md). Ideas already declined or ruled out are listed in the plan's "Dropped or not pursued" section; do not re-propose them without new evidence.
- Auto-memory holds hardware findings and owner decisions; the unfinished-task handoff is `.agent-state/handoff.md` (git-ignored, overwrite it at milestones). The codebase-memory index follows git changes by itself; re-index only if `index_status` shows it stale.

## Commands

Every `make` target is a thin wrapper over `node tools/op.mjs <command>` (Node 18+); the Docker command lines live only in `tools/op.mjs`. Windows uses the `.bat` files, which call the same thing.

- `make doctor` — check Node, Docker, the build image
- `make build` / `make package` — firmware in the pinned `linux/amd64` container (JieLi clang exists only for x86-64 Linux; emulated on Apple silicon). Outputs `firmware/openpocket.bin`, `docs/firmware/{PocketX,BlackBox}_X.Y.Z.fwsc`, `manifest.json`; `package` adds `build/SHA256SUMS`. The build is deterministic — compare SHA256SUMS when changing pins.
- `make NATIVE=1 build` — skip Docker, use a toolchain from `firmware/setup.sh` (`~/.jieli`)
- `make test` — `tests/run_tests.sh`; runs on the host with only a C compiler, Node and Python 3 (no Docker, no pedal). Page tests need Playwright (`npm i playwright && npx playwright install chromium`) and are skipped otherwise. Pass an official `PocketX_016.fwsc` as the argument to also run the byte-for-byte package rebuild test.
- `make sim` — simulated pedal on `http://127.0.0.1:8766/` (real screen, editor protocol, preset store, HTTP API; see `docs/SIMULATOR.md`)
- `make wasm` — rebuild `tools/sim/px_engine.wasm` (committed). **Any change to `engine/px_dsp.c`, `engine/px_wasm.c` or `firmware/px_math.c` requires `make wasm`**, otherwise `tests/test_audio.mjs` fails on the stored source hash (`px_engine.wasm.sources`).
- `make render IN=guitar.wav [OUT=out.wav] [PRESET=1]` — a WAV through the engine on the host
- `tests/equiv.sh REF` — is this tree's engine bit-identical to commit REF's (852 hashed runs). Use for refactors/optimisations that must not change sound.

Running a single test: there is no test framework; each test is a standalone C program or Node/Python script. Copy its line from `tests/run_tests.sh`, e.g.
```
cc -O2 -Iengine tests/engine/sweep2.c engine/px_dsp.c firmware/px_math.c -lm -o build/sweep && build/sweep
node tests/test_editor.mjs        # needs build/edsim built first (see run_tests.sh)
python3 tests/test_pxpkg.py
```
Several Node tests depend on simulators compiled earlier in the script (`build/devsim`, `build/edsim`, `build/edsim_diag`).

Flashing real hardware (`make flash`, `make rescue-write`): always `--dry-run` first, and never write to a pedal without the user's explicit instruction — see `.claude/skills/openpocket-flash/SKILL.md`.

## Architecture

**Engine (`engine/`)** — portable float C, shared verbatim by the pedal, the host tests, `make render` and the WebAssembly simulator. `px_dsp.h` defines the preset model the UI and engine share: 14 blocks (`PX_B_*`, BST then AMP, CAB, DLY and REV appended last so older presets keep indices), each with a TYPE, ON/OFF and 5 params 0..100, plus a per-preset block `order[]`. Larger effects have a header of their own, included by `px_dsp.c` (`px_mono.h`, `px_banksyn.h`, `px_talkbox.h`, `px_bsim.h`, `px_acsim.h`, `px_rig.h` the amps, cabinets, delay and reverb, `px_nam.h` NAM, `px_tail.h` the end of the chain on the second core, …); `px_pedals.h` holds the circuit models. The octave and synth filter bank (`px_erb.h`) can run on both cores (`px_erb_par.h`; `tests/engine/wp4_erb_test.c`, `bs_par_test.c`). The amps, cabinets, delay, reverb and NAM of the original are back since 0.20.0, user cabinet IRs (`px_ir.h`, slots in `firmware/px_irs.h`) after 0.27.0.

Numerical rule: the pedal has no hardware sqrt and does not fuse multiply-add. The engine's libm is `firmware/px_math.c`, and bit-exact comparisons build with `-fno-builtin -ffp-contract=off`.

**Firmware (`firmware/`)** — a single translation unit: `openpocket.c` `#include`s the header-only modules (`px_audio.h` I2S + DSP scheduling and the overload-to-BYPASS safeguard, `ui.h` screen/pages, `px_store.h` power-cut-safe preset flash store, `px_editor.h` web-editor SysEx protocol, `px_midi.h`/`px_midi_io.h` MIDI, `px_usb.h` USB-MIDI + update entry, `px_uaudio.h` USB audio, `px_lights.h`/`px_leds.h` button LEDs). Because they are headers, the host tests compile the same headers directly against simulated flash/hardware (`tests/test_store.c`, `tests/edsim.c`, `tests/uisim.c`, `tests/midisim.c`, …). `bsp/` is felucca-bsp (MPL-2.0); `sdk/` holds JieLi SDK pieces (I2S driver from bitcode). `app.ld` lays out RAM-resident code (`.rt`), noinit boot guard and the stack-guard check; the build refuses to link if the guard is violated.

**Update path** — `loader/` is the update loader that runs from RAM and writes the app area (`ldr_core.c`). `tools/pxpkg.py` (and `docs/pxpkg.js` in the browser) packages app + loader into `.fwsc`. `docs/pxota.js` is the update protocol, shared by the web installer (`docs/install.html`) and the CLI flasher (`tools/flash.mjs`). Tests run these against `tests/devsim.c`, a simulated pedal executing the real `ota.c`/`ldr_core.c` on simulated flash.

**Web (`docs/`)** — plain JS, no bundler. Product pages: `index.html`, `sounds.html`, `compare.html`, `technology.html`, `history.html`, `guide.html` (shows the Markdown guides). Installer: `install.html` + `pxota.js`/`pxpkg.js`. Editor: `editor.html` + `ed*.js` UI modules over `pxedit.js` (protocol, `docs/EDITOR-PROTOCOL.md`), `pxmidi.js` (CC map, must match `docs/MIDI.md`), `pxcost.js` (each type's DSP share) `edabout.js` (the description of every type) and `edhelp.js` (the "?" text of every setting). A new or renamed type or setting needs an entry in the last three; `tests/test_editor.mjs` checks.

**Host tooling (`tools/`)** — `op.mjs` (entry point for everything), `sim.mjs` + `tools/sim/` (hosted simulator), `uboot_rescue.py` (BlackBox rescue over the chip's UBOOT mode), `cost_table.mjs` (writes `docs/pxcost.js` from a pedal), `reamp/`, and the generators `gen_triode.py`, `mk_pa_ir.py` and `mkfont.py`.

## Layout notes

- `exports/` holds the standalone single-header exports of single effects or engines (`lowest_octave_hq.h`, `lowest_note_2.h`, `mono_synth.h`, `bass_sim.h`, `virtual_bass.h`). They are not the firmware engine and are not compiled into it; only a few tests in `tests/engine/` include them.
- `docs/README.md` indexes the Markdown guides; `docs/research/` and `docs/archive/` hold research and superseded notes. Do not move the `docs/*.html|js` files (GitHub Pages).
- Test output (screens as .ppm) goes under `build/`, never the repository root.

## Documentation rule

Any change to an effect, a new effect, a new or changed menu item, page or setting, or any other user-facing feature must update the manuals in the same change:
- `docs/MANUAL.md` (the user manual; the website shows it at `guide.html?doc=MANUAL`) and `docs/SOUNDS-AND-CONTROLS.md`; also `docs/PEDALS.md`, `docs/MIDI.md` or `docs/EDITOR-PROTOCOL.md` when the change touches them.
- the web editor's `docs/edabout.js`, `docs/edhelp.js` and `docs/pxcost.js` for a new or renamed type or setting.
- the screenshots in `docs/manual/` when a page they show changes, taken from the simulator (`make sim`, `GET /api/screen.png?scale=2`; 480 x 480).

Use the name YAFX in everything a user sees (USB/MIDI port names, page titles, file names, messages). "OpenPocket" stays only in attribution, history and upstream comparisons, and in the fixed protocol identities (`ota-OpenPocket_900`, the preset file `format`, stored settings keys).

## Conventions

- Firmware versions (`vNN`) are documented in `docs/CHANGELOG.md`; code comments tag changes with the version that introduced them. User-facing model/control docs live in `docs/SOUNDS-AND-CONTROLS.md`; chip knowledge in `docs/HARDWARE-HANDBOOK.md`.
- No build outputs are committed, except `tools/sim/px_engine.wasm` (+ its `.sources` hash).
- `PUBLISH-*.bat` are the maintainer's Windows release tools; `main` on GitHub is overwritten from the local folder on publish.

## Version bump (do ALL of these; `node tests/test_version_sync.mjs` fails if one is missed)

Versions are major.minor.patch from 0.9.0 (it was v115 / build 1015). The pedal reports `PocketX_X.Y.Z` / `BlackBox_X.Y.Z`, the packages are `PocketX_X.Y.Z.fwsc`, and the manifest's `version` is the string `"X.Y.Z"`. The installer (`docs/pxota.js` `parseIdentity`, `IS_OPENPOCKET`) still accepts the older numeric identities (`PocketX_1015`, 900 + version) and tells the official firmware apart (a number under 900). When the version changes:
1. `firmware/openpocket.c`: `OP_VERSION_NUM` (e.g. "0.9.1"). There is no separate build number.
2. `docs/CHANGELOG.md`: a new top entry `## YAFX X.Y.Z`.
3. `docs/install.html`: the "What's new" card (`id="whatsnew" data-version="X.Y.Z"`, heading `What’s new in X.Y.Z`, bullets) and its gate `cmpVersion(m.version, "X.Y.Z") < 0`.
4. Baseline labels in `docs/compare.html`, `docs/sounds.html`, `docs/DIFFERENCES-FROM-UPSTREAM.md`, and the file name in `docs/firmware/README.md`.
5. `tests/browser/test_page.mjs`: the manifest fixture (`version: "X.Y.Z"`, `_X.Y.Z`, notes text).
6. `docs/sw.js`: `CACHE` = `yafx-editor-X.Y.Z` (`tests/test_pwa.mjs` checks).
7. Rebuild: `make package` regenerates `manifest.json` and the `.fwsc` names; publish to gh-pages and the release only when asked (the tag is `vX.Y.Z`).
Never change the loader identity `ota-OpenPocket_900` or the SysEx/VID/PID for a version bump.

## Build and verify

- Follow [docs/BUILDING.md](docs/BUILDING.md) for toolchain setup and packaging. `make doctor` checks prerequisites, and `make package` builds the firmware and installer packages.
- Run `make test` for host verification. The suite covers DSP, preset storage, and the installer and editor against a simulated pedal. See the [README test section](README.md#build-and-test) for the optional factory firmware input.
- Use `make sim` to exercise the pedal UI, web installer, preset editor, or audio interactively without hardware. See [docs/SIMULATOR.md](docs/SIMULATOR.md).
- Reamp for testing runs directly on the unit over USB (no interface, no cables): `node tools/reamp/usb_reamp.mjs DI.wav PREFIX` records wet (L) and dry (R) frame-aligned; compare with the host engine via `tools/reamp/compare_render.py`. Start the DI with ~30 s of silence; the dry channel, not the file, is the reference. See [docs/USB-AUDIO.md](docs/USB-AUDIO.md#reamp-mode-v110).

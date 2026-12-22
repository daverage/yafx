# YAFX

<!-- codebase-memory-mcp:start -->
For structural codebase exploration, use the installed `codebase-memory` skill.
<!-- codebase-memory-mcp:end -->

YAFX (Yet Another FX, a fork of OpenPocket) is firmware for the Donner Pocket X and M-VAVE BlackBox. See the [README layout](README.md#build-and-test) for the firmware, DSP engine, update loader, web installer, and host tools.

## Documentation rule

Any change to an effect, a new effect, a new or changed menu item, page or setting, or any other user-facing feature must update the manuals in the same change:
- `docs/MANUAL.md` (the user manual; the website shows it at `guide.html?doc=MANUAL`) and `docs/SOUNDS-AND-CONTROLS.md`; also `docs/PEDALS.md`, `docs/MIDI.md` or `docs/EDITOR-PROTOCOL.md` when the change touches them.
- the web editor's `docs/edabout.js`, `docs/edhelp.js` and `docs/pxcost.js` for a new or renamed type or setting.
- the screenshots in `docs/manual/` when a page they show changes, taken from the simulator (`make sim`, `GET /api/screen.png?scale=2`; 480 x 480).

Use the name YAFX in everything a user sees (USB/MIDI port names, page titles, file names, messages). "OpenPocket" stays only in attribution, history and upstream comparisons, and in the fixed protocol identities (`ota-OpenPocket_900`, the preset file `format`, stored settings keys).

## Build and verify

- Follow [docs/BUILDING.md](docs/BUILDING.md) for toolchain setup and packaging. `make doctor` checks prerequisites, and `make package` builds the firmware and installer packages.
- Run `make test` for host verification. The suite covers DSP, preset storage, and the installer and editor against a simulated pedal. See the [README test section](README.md#build-and-test) for the optional factory firmware input.
- Use `make sim` to exercise the pedal UI, web installer, preset editor, or audio interactively without hardware. See [docs/SIMULATOR.md](docs/SIMULATOR.md).
- Reamp for testing runs directly on the unit over USB (no interface, no cables): `node tools/reamp/usb_reamp.mjs DI.wav PREFIX` records wet (L) and dry (R) frame-aligned; compare with the host engine via `tools/reamp/compare_render.py`. Start the DI with ~30 s of silence; the dry channel, not the file, is the reference. See [docs/USB-AUDIO.md](docs/USB-AUDIO.md#reamp-mode-v110).

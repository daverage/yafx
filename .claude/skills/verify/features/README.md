# OpenPocket feature map

| File | Feature | Driver |
| --- | --- | --- |
| [build-and-packages.md](build-and-packages.md) | Firmware build, update loader, `.fwsc` packages, `manifest.json` | `op.mjs package` |
| [installer-page.md](installer-page.md) | Web installer `docs/install.html`: connect, detect, install, rescue | `pages.sh`; by hand: `op.mjs sim --update` |
| [editor-page.md](editor-page.md) | Web editor `docs/editor.html`: presets, sound, scenes, Stage, Global, MIDI controls | `pages.sh`; by hand: `op.mjs sim` |
| [screen-ui.md](screen-ui.md) | Pedal screen pages (play, edit, save, tuner) | `uisim` via `op.mjs test`; live: `op.mjs sim` |
| [midi-usb.md](midi-usb.md) | USB-MIDI: update and editor SysEx, Program and Control Change | simulators; hardware by the captain |

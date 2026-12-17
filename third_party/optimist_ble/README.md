# Optimist BLE stack (third-party)

**Upstream:** Optimist, <https://github.com/w0ts/optimist>, commit `c49054f57fe2` (2026-12-11, `main`).
**Authors:** the Bluetooth code was written for Optimist by hdavid; Optimist is copyright (C) 2026 Leo Kuroshita and the Optimist contributors.
**Licence:** each file carries its own `SPDX-License-Identifier`. The stack is `GPL-3.0-only OR MPL-2.0` (used here under GPL-3.0,
as the rest of this repository); `firmware/hal/ble_rf_tables_v15.h` (the radio's start-up program captured from M-VAVE's stock V15) is
`Apache-2.0`. Licence texts: `LICENSES/`.

Why this stack and not JieLi's library: [docs/research/BLUETOOTH-ROUTES.md](../../docs/research/BLUETOOTH-ROUTES.md).

## Rules for this directory

- **Do not edit these files.** The layout mirrors upstream's paths (`firmware/src/ble/`, `firmware/hal/`, `tests/`, `docs/`) so the tests'
  own `#include "../firmware/src/ble/..."` work unchanged and `diff -r` against the commit above is empty. Our glue lives outside.
  If a change here is ever unavoidable, mark it `/* YAFX-MOD: ... */` at the change and list it below.
- Copied: `firmware/src/ble/*`, `firmware/hal/{fm1_ble.h,fm1_ble_rf.h,ble_rf_tables_v15.h}`, `tests/ble_fake/`, the
  self-contained C tests (prim, stack, driver, scan, scan driver, central, central driver, BLE-MIDI), `docs/BLE-*.md`.
  Not copied: `ble_midi_in_test.c`, `ble_store_test.c`, `ble_vm_test.c` and the emulator tests (they need Optimist's host simulator,
  storage and boot guard).
- To update: copy the same files from a newer upstream commit, change the hash above, run `tests/run_tests.sh`.

## Local modifications

- `ble_att.c` and `ble_stack_test.c`: optional GATT Device Information service with a read-only manufacturer string. YAFX enables it without moving existing MIDI handles.

## Candidates from Pocket-Onyx (`28spawn/Pocket-Onyx`, `custom-fw/third_party/optimist_ble`, `PA-MOD`), not applied

- Late CONNECTION_UPDATE_IND / CHANNEL_MAP_IND instants (passed by fewer than 64 events) applied two events on instead of closing the link (Windows).
- Channel remap in software (Onyx measured 99.7 % of events heard against 6.7 % with the baseband's remap, Windows maps).
- A wider connection receive window; a fixed random static address derived from the unit's calibration.

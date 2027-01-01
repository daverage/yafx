# Bluetooth: which way to bring it back

Research snapshot, 2026-12-11. Why the earlier attempts stopped, what other open projects on the same chip (AC791N / WL82)
did and how far they got, and the plan that follows. Earlier notes: `archive/bluetooth:docs/research/BLUETOOTH-RADIO-FINDINGS.md`,
`archive/ur-research:docs/research/BLUETOOTH-EDITOR-REVIEW.md` (2026-11-23), [HARDWARE-HANDBOOK.md §11](../HARDWARE-HANDBOOK.md).

## Finding

Two ways exist. **Route A** links JieLi's Bluetooth library (`btctrler` / `btstack` bitcode) and imitates the RTOS it
expects (tasks, timers, locks, interrupt-context checks). **Route B** uses an independent LE stack with no vendor library, run
entirely inside the two radio interrupts. Every failure we hit sits in Route A's imitation layer. Route B has shipped in a
released firmware on the same chip. **We take Route B, by porting Optimist's stack.**

## Route A: JieLi's library

| Project | Result |
| --- | --- |
| OpenPocket `bluetooth` / `ble-v41` (ours) | BlackBox advertised and connected; a Mac and a Chocolate Plus controlled the pedal. With the radio on, most cold boots faulted or hung (v76); a Pocket X crackled under a CC stream; SysEx never answered. Removed in v111. |
| [VinSpee/undertone](https://github.com/VinSpee/undertone) | Carries the same `ble-v41` code plus a timer fix. Its `docs/BLUETOOTH.md`: taken out of the release after near-every preset went to `BYP` with the radio on. |
| Upstream PR #30, Ettorebox (`steponme82/openpocket` branch `bt-audio`) | Most features: A2DP music, BLE MIDI footswitch (pedal as central), editor over BLE. Took 50+ test builds. Its own "Known limits": the classic radio interrupts run **above** the audio; heavy presets may run late; 8 of 12 factory NAM models and delays over 780 ms removed for room. Open and unmerged since 2026-11-18. The `steponme82/ettorebox` repository now returns 404. [PR #30](https://github.com/isod89/openpocket/pull/30) |
| UltraRig (closed) | Bluetooth music and app work, on JieLi's full SDK with FreeRTOS: audio IRQ priority 6, radio 2, DSP task 28 above BT tasks 26-27 (our decode, `Ultrarig/research-private`). Proves coexistence; no reusable code. |

Problems that came from the imitation layer, not from the radio: the CRC mutex, `low_power_get`, the context switch's saved
registers, `cpu_in_irq`, timers serviced late from the main loop, the timer table lock, controller stacks against the stack
guard, RAM pressure (BLE image had 17 KB free). The cold-boot faults were never explained.

## Route B: an independent stack

| Project | Result |
| --- | --- |
| [w0ts/Optimist](https://github.com/w0ts/optimist) (FM-1) | Own LE stack from the Core spec and the BLE-MIDI spec; no vendor code, no `malloc`. Link layer, host, ATT/GATT, legacy pairing, central role. Both BLE IRQs (45, 29) at priority 2 on CPU0, below the audio and TIMER5, never nested; the baseband does the timing in hardware. Verified on an FM-1 (2026-10): Mac both ways, pairing, reconnect after power cycle. `docs/BLE-STACK.md`, `docs/BLE-HW-FACTS.md`. |
| [keremimo/Melodee](https://github.com/keremimo/melodee) (FM-1, most-used) | Ships Optimist's stack in its releases. Starts the radio only when audio is quiet (start-up briefly holds interrupts). Measures the unit's RF calibration when VM records 106/107/108/187 are missing (~160 ms), checked equal to JieLi's measurement on one unit. 27-octet PDUs; no editor SysEx over BLE. `docs/BLE_MIDI.md`. |
| [28spawn/Pocket-Onyx](https://github.com/28spawn/Pocket-Onyx) (M-VAVE/Donner pocket hardware, AC791N) | Optimist's stack as a pinned verbatim copy (`custom-fw/third_party/optimist_ble`, upstream `fcdc488`), every local change marked `PA-MOD`: late channel-map / connection-update instants tolerated (Windows), software channel remap (99.7 % of events heard vs 6.7 %), wider receive window, fixed address from calibration. Glue in `custom-fw/src/board/ble_radio.c`. Releases ship radio off; BLE is a user build. |

Licence: the stack is `GPL-3.0-only OR MPL-2.0`, the captured RF table Apache-2.0; compatible with our GPL-3.0.

## Rules taken from them

1. No vendor Bluetooth library, no imitated RTOS.
2. Radio interrupts at priority 2, below the audio (ALNK0, 3) and TIMER5 (4), as Optimist. TIMER5 stays above the audio: it carries the USB poll (USB audio packets every 1 ms), the input scan and the ms count, and a DSP interrupt of up to 2.9 ms above it would starve them; v42 already handles its one side effect (`px_aorder.h`).
3. Off by default; when off, no RF, BT or baseband register is written.
4. Start the radio only when audio is held or quiet; a boot guard skips the radio after a failed start.
5. Per-unit calibration: the unit's VM records, else measure; never the Pocket X fallback records alone.
6. Static memory only; the 24 KB `LOWRAM` window (`0x01C00000`, `app.ld`) is free.
7. Keep the stack verbatim and pinned; our changes live in glue.

## Open risks

- No Route B project has shown a BlackBox or Pocket X **under heavy DSP load** with the radio linked.
- The radio start-up table is the FM-1 V15 capture, the same as our failed attempt's.
- MIDI only: no A2DP; the editor over BLE needs SysEx both ways later.
- **The supplies.** We run at the boot loader's levels (v33: stock's levels slowed a Pocket X's DSP by ~25 %). The `ble-v41` work
  found those levels were not enough with the radio on (CPU1 misread its jobs, CPU0 bus errors: HARDWARE-HANDBOOK.md). Optimist's
  FM-1 build sets its own. If the radio-on image faults at boot, this is the first thing to test (stock's power set-up in the
  OP_BLE image only), before any other change.
- **The VM's place.** Optimist's VM candidates are the FM-1's; `firmware/px_ble.h` reads our pedals' stock VM at `0xA5000`
  through the first one. That the BlackBox's records are there and intact after an OpenPocket install is unmeasured: the
  boot screen's `BT OFF: NO RADIO CALIBRATION` says so. A Pocket X's were overwritten at install (`0xA1000`).

## Plan

1. **Pin the stack.** `third_party/optimist_ble/` from Optimist (Onyx's pinned `fcdc488` or current `main`, after a diff), with Onyx's `PA-MOD` fixes considered one by one. Host tests from the stack built in `run_tests.sh`.
2. ~~Audio priority above TIMER5~~: dropped (2026-12-11), see rule 2. UltraRig's order comes with an RTOS whose DSP runs in a task, not in the interrupt.
3. **Glue** `firmware/px_ble.h` behind `OP_BLE` (off): VM trims and calibration, start when quiet, boot guard, BLE-MIDI packets into the existing `px_midi.h` decoder (PC / CC map as USB), MIDI page row and status. Flag off: release image byte-identical (SHA256SUMS).
4. **Pedal gate (BlackBox, captain installs):** 20 cold starts with radio on; slots 18 / 27 / 28 held 10 min connected with 0 late blocks; Mac and a BLE footswitch; disconnect and reconnect; radio off = release behaviour.
5. Then Pocket X; then editor SysEx over BLE.

### 0.17.0 status

The standard package includes Bluetooth MIDI input in alpha. The radio starts off unless enabled in the MIDI menu and saved before reboot. Mac-to-BlackBox Program Change and Control Change worked on hardware.

### 0.19.7 status

The editor's SysEx now runs both ways over the BLE-MIDI link (`firmware/px_ble_ed.h`; web side `docs/pxble.js`, Web Bluetooth). Host tests cover the codec round trip and the editor against a simulated pedal; the owner has since confirmed it works on a pedal. The update protocol is excluded from the radio path by design.

### Step 3, as built (2026-12-11)

`OP_BLE=1 sh firmware/build.sh` (in the container) makes `firmware/openpocket-ble.bin` and `build/ble/*.fwsc`; the release
build is byte-identical to `main`'s (`openpocket.bin` and `BlackBox_0.11.0.fwsc` SHA-256 compared). `firmware/px_ble.h`: BLE MIDI
in only (Program and Control Change into `px_midi_in`, as USB), name `YAFX-XXXX`, no pairing, radio started once at boot
before the second core and before interrupts, off after a failed boot (`guard.failed`), off without calibration, BLE IRQs at
priority 2. The boot screen's line under STARTING says which. Always on in this image; no MIDI page row yet. +22 KB code,
32.8 KB main RAM left.

**Stop rule:** if step 4 fails and the cause is not found within the agreed number of pedal sessions, park Bluetooth and
document a USB-host bridge for Bluetooth footswitches.

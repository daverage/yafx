# Archived lowest-note experiments

Superseded by LOWEST OCTAVE HQ (0.19.x), which lives in `engine/px_dsp.c` and `engine/px_erb.h`; the standalone export is `../lowest_octave_hq.h`.
Kept for reference only; nothing builds or tests these.

- `lowest_note_2.h`: the standalone "Lowest Note 2" export.
- `engine_lowest_note_2.h`: its firmware-side copy.
- `engine_lowest_octave_hq.h`: the firmware-adapted copy of the HQ export (raw_down, lower-string release, faster tracking, no tanf).
- `lowest_firmware_test.c`: a test of the firmware dispatch against that copy; it expected an `e.lowest` member the engine no longer has and does not compile.

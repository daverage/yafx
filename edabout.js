// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket web editor: what each effect is, in a sentence or two (under its name in the block editor).
// Keyed by "BLOCK:TYPE" as the pedal's catalogue has them. Every live type has one (tests/test_editor.mjs checks it); an unknown
// one, of a newer pedal, simply shows none. What each setting does is in edhelp.js.

export const ABOUT = {
  // ---- gate ----
  "GT:NOISE GATE": "Silences the pedal when you stop playing. The simplest gate, and the lightest on the processor.",
  "GT:TIGHT GATE": "Cuts muted strings at once but lets ringing notes fade. Good for tight, high-gain riffs.",
  "GT:NOISE SUPPRESSOR": "Fades out noise between notes and softens hiss while you play quietly. Gentler than a gate.",

  // ---- dynamics ----
  "DYN:SQUASH": "A punchy pedal compressor in the style of the Dyna Comp. Evens out picking and adds sustain.",
  "DYN:STUDIO": "A compressor you can blend with your untouched guitar, for sustain that keeps your pick attack.",
  "DYN:OPTO LA-2": "A smooth, slow compressor in the style of the LA-2A studio unit. Good for clean parts and leads.",
  "DYN:SLOW SWELL": "Fades each note in, so the pick disappears and the guitar sounds bowed, like a violin.",

  // ---- pitch ----
  "PIT:OCTAVER": "An analog-style octave pedal with one and two octaves down and a buzzy octave up. For single notes.",
  "PIT:WHAMMY": "Bends everything you play up or down by as much as an octave. Put it on a footswitch for dives.",
  "PIT:HARMONIZER": "Adds a copy of your notes or chords at a fixed interval using the Pitch Shift engine.",
  "PIT:SMART HARMONY": "A harmonizer that knows the key: it follows your note and keeps the added 3rd, 6th or 7th in the scale. Single notes.",
  "PIT:DETUNE": "Adds two slightly out-of-tune copies for a wide, thick sound without a chorus's sweep.",
  "PIT:POLY OCTAVE": "Clean octaves above and below that work on chords. You can keep the low octave to your low notes.",
  "PIT:LOWEST OCTAVE HQ": "Adds a bass line under your chords by following only the lowest note you play.",
  "PIT:POG OCTAVE HQ": "Octaves for chords in the style of the POG, up to two octaves above. Good for organ and 12-string sounds.",
  "PIT:PITCH SHIFT": "Retunes the whole guitar, chords too, without touching the strings. Good for drop tunings.",
  "PIT:BASS SIM": "Turns your guitar into an electric bass, an octave down, with a choice of three basses.",

  // ---- synth ----
  "SYN:ARCADE": "The square waves of an old game console, played from your guitar. Chords work.",
  "SYN:ENSEMBLE": "Strings, brass, two organs and bagpipes that follow your playing. Chords work.",
  "SYN:CHOIR": "A choir that sings the notes you play, on a vowel you choose. Chords work.",
  "SYN:HAMMOND": "A drawbar organ with the register's own percussion, valve drive and a rotating speaker. Chords work.",
  "SYN:MONO SYNTH": "A classic analog-style synth for leads and bass lines. It plays one note at a time.",

  // ---- special effects ----
  "SFX:RING MOD": "Multiplies your guitar with a steady tone for clangs, bells and robot sounds.",
  "SFX:BITCRUSHER": "Lowers the digital quality of the sound, from a little grit to broken-computer noise.",
  "SFX:SLICER": "Chops held chords into a rhythm, with eight patterns to choose from.",
  "SFX:LO-FI RADIO": "Makes the guitar sound as if it comes from a small, worn-out radio.",
  "SFX:FEEDBACK": "Amp feedback on one note: the string's own harmonic swells and sings, hopping in Auto. Best on a momentary footswitch.",
  "SFX:ACOUSTIC SIM": "Makes an electric guitar sound like a steel-string acoustic. Best with Valve off and a full-range speaker.",

  // ---- EQ ----
  "EQ:5 BAND": "Five fixed bands for everyday tone shaping, from low bass to treble.",
  "EQ:GRAPHIC 5": "Five bands in the style of a Mesa amp's graphic EQ. Known for its scooped V shape.",
  "EQ:PARAMETRIC": "Bass, treble and a middle band you can move and narrow, to find and fix one problem area.",

  // ---- modulation ----
  "MOD:CE CHORUS": "A warm, shimmering chorus in the style of the Boss CE pedals.",
  "MOD:DIMENSION": "Widens the sound with almost no audible wobble, in the style of the Dimension D.",
  "MOD:FLANGER": "A sweeping, metallic, jet-like sound. Lower settings give a hollow chorus.",
  "MOD:PHASE 90": "A smooth, swirling phaser in the style of the MXR Phase 90.",
  "MOD:SMALL STONE": "A deeper, more vocal phaser in the style of the Electro-Harmonix Small Stone.",
  "MOD:UNI-VIBE": "The throbbing, watery swirl of late-sixties psychedelic rock.",
  "MOD:OPTO TREMOLO": "Pulses the volume, in the style of an amp tremolo with a lamp and a light sensor.",
  "MOD:BIAS TREMOLO": "Pulses the volume, in the style of a valve amp's bias tremolo, with a shape you can set.",
  "MOD:HARMONIC TREM": "Swaps between bass and treble instead of changing the volume, for a soft, phaser-like pulse.",
  "MOD:ROTARY": "A rotating Leslie speaker that takes time to speed up and slow down, as the real one does.",
  "MOD:VIBRATO": "Wavers the pitch of everything you play, without any of your straight guitar.",

  // ---- drive and fuzz ----
  "DRV:FUZZ FACE": "A model of the Fuzz Face circuit. It cleans up when you turn down your guitar's volume.",
  "DRV:POLY OCT FUZZ": "Adds octaves above and below, then drives them all into a fuzz. Huge on riffs.",
  "DRV:ACOUSTIC DRIVE": "A drive made for piezo pickups. It breaks up without the usual boom, fizz and quack.",
  "DRV:TS9": "The green overdrive with the mid hump, in the style of the Ibanez TS9. Tightens and pushes an amp.",
  "DRV:KLON": "A transparent overdrive in the style of the Klon Centaur, with your clean guitar mixed in at low Drive.",
  "DRV:M77 OD": "A hot boost and overdrive in the style of the MXR Custom Badass Modified OD.",
  "DRV:SWEDE HM-2": "The Swedish buzz-saw distortion, in the style of the Boss HM-2.",
  "DRV:RODENT": "A thick, gritty distortion in the style of the ProCo RAT, from crunch to fuzz. Choose between three kinds of diode.",
  "DRV:MUFF": "A smooth, sustaining fuzz with scooped mids, in the style of the Electro-Harmonix Big Muff. Three versions of the pedal.",
  "DRV:BRIT CRUNCH": "A British stack in a box, in the style of the MI Audio Crunch Box. Goes from tight crunch to high gain.",
  "DRV:MONARCH": "A clear, touch-sensitive overdrive in the style of the AnalogMan King of Tone. Also a boost and a distortion.",

  // ---- amps ----
  "AMP:TWIN": "A big, clean American amp in the style of the Fender Twin Reverb. Put a Cab after it.",
  "AMP:AC15 TB": "British chime that breaks up early, in the style of the Vox AC15 Top Boost.",
  "AMP:JCM900 A": "A bright British crunch, in the style of the Marshall JCM900's first channel.",
  "AMP:JCM900 B": "The lead channel of the Marshall JCM900, modelled from its circuit: more gain, and it stays loud as notes fade.",
  "AMP:JCM2000": "A fuller British lead sound, in the style of the Marshall JCM2000.",
  "AMP:MARK IV": "A smooth, focused American lead sound, in the style of the Mesa Boogie Mark IV.",
  "AMP:SHIRLEY": "A touch-sensitive vintage crunch, in the style of the Friedman Dirty Shirley.",
  "AMP:PRO MOD": "Thick modern rock gain, in the style of the Splawn Pro Mod.",
  "AMP:5150": "Tight, aggressive high gain, in the style of the Peavey 5150.",
  "AMP:NAM": "Captures of real amps: four built in, 19 slots for yours. Heavy, and it shortens the delay. Put a Cab after it.",
  "AMP:FROZEN": "A chain frozen into one amp, for less load. It is saved with the patch. Put a Cab after it.",

  // ---- cabs ----
  "CAB:1x12 US OPEN": "An open-backed American combo speaker: light, clear and airy.",
  "CAB:2x12 BLUE": "Two chiming British speakers in an open cab. Made for the AC15.",
  "CAB:4x12 GREEN": "A closed 4x12 with warm, woody sixties speakers.",
  "CAB:4x12 T75": "A closed 4x12 with a scooped middle and a crisp top.",
  "CAB:4x12 V30": "A closed 4x12 with a strong upper middle: the usual choice for high gain.",
  "CAB:1x12 CREAM": "A warm, even 1x12 for leads and smooth crunch.",
  "CAB:USER IR": "Your own cabinet, from an impulse response (a WAV file). 21 slots.",
  "CAB:DI (NO CAB)": "No cabinet: the amp as it is, for a real cab or another simulator after the pedal.",

  // ---- delay ----
  "DLY:DIGITAL": "Clean repeats, as clear as the first note.",
  "DLY:ANALOG BBD": "Dark, warm repeats that soften as they fade, in the style of old analog pedals.",
  "DLY:MEMORY MAN": "Analog repeats with a slow chorus on them, in the style of the Deluxe Memory Man.",
  "DLY:TAPE EP-3": "Tape repeats that wobble a little, in the style of the Echoplex EP-3.",
  "DLY:SPACE ECHO": "A tape echo with three playback heads for rhythmic patterns, in the style of the Roland Space Echo.",
  "DLY:REVERSE": "Plays what you just played backwards.",
  "DLY:LO-FI": "Rough, worn-out repeats that get dirtier as they go.",
  "DLY:DUAL TAP": "Two repeats at once, a quarter note and a dotted eighth.",

  // ---- reverb ----
  "REV:ROOM": "A small, natural room. Puts air around a dry sound.",
  "REV:HALL": "A concert hall with a smooth tail.",
  "REV:CATHEDRAL": "A very large stone space with a long tail.",
  "REV:PLATE": "The dense, bright studio plate.",
  "REV:SPRING": "The springs of a guitar amp, with their splash.",
  "REV:SHIMMER": "A long tail with an octave above rising out of it.",
  "REV:GATED": "The eighties drum-room burst that stops short.",
  "REV:AMBIENT": "An endless wash of up to 20 seconds, to play over.",

  // ---- filter ----
  "FLT:FIXED WAH": "A wah pedal parked in one place, for a nasal, cutting lead tone.",
  "FLT:FOOT WAH": "A wah for a momentary footswitch set to Pedal: press to sweep up, let go to sweep back and switch off.",
  "FLT:ENVELOPE WAH": "A wah that opens with your picking, in the style of the Mu-Tron. Made for funk.",
  "FLT:AUTO WAH": "A wah that moves by itself at a steady speed.",
  "FLT:TALK BOX": "Makes the guitar say words, with a mouth that opens as you pick. Chords work.",

  // ---- boost and preamp ----
  "BST:EP BOOST": "A simple boost in the style of the Xotic EP Booster, with three voices.",
  "BST:MAXIMIZER": "Tightens the low end and adds treble detail, in the style of a BBE Sonic Maximizer.",
  "BST:ENHANCE": "Two simple controls: one adds warmth, the other makes it louder.",
  "BST:ACOUSTIC PRE": "A preamp for an acoustic guitar with a piezo pickup, going to a PA or a recorder.",
  "BST:SIGNATURE": "An always-on preamp that adds body, warmth and punch to your basic tone.",
  "BST:RANGE MASTER": "The sixties treble booster, for pushing an amp or a drive into a singing lead.",
  "BST:BMBOOST": "A treble boost with separate volume and gain, from a clean lift to breaking up.",
};

// what an effect is, or "" when nothing is known about it
export const aboutFor = (block, type) => ABOUT[`${block}:${type}`] || "";

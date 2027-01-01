// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket web editor: what each setting does, in a sentence (the "?" beside it).
// Keyed by "BLOCK:TYPE", then by the setting's name, both as the pedal's catalogue has them. Every live type has every
// setting here (tests/test_editor.mjs checks it). An unknown one, of a newer pedal, simply shows no "?".

const LEVEL = "Output level. The middle leaves it as it is.";
const PICKUP = "Which pickup the pedal thinks is plugged in. A humbucker sounds darker than a single coil.";

const AMP_KNOBS = { GAIN: "From the amp's cleanest to its most driven. The volume stays about the same.", BASS: "Amount of low end.", MID: "Amount of middle. The part that is heard in a band.",
  TREBLE: "Amount of treble.", PRESENCE: "The highest treble, from the power amp." };
const CAB_KNOBS = { BODY: "The speaker's low resonance. Higher is bigger.", BRIGHT: "Amount of treble from the speaker.", MIC: "Where the microphone stands: 0 at the edge of the speaker, dark; 100 at its centre, bright." };
const DLY_KNOBS = { TIME: "Time between repeats, 20 ms to 2 seconds. With the NAM amp chosen it goes no higher than about 0.3 seconds, or 0.2 with your own cabinet IR as well.", FDBK: "How many times it repeats.", MIX: "Level of the repeats. Your guitar stays." };
const RUNAWAY = "How many times it repeats. Above about 90 it feeds itself and grows, as the real one does.";
const TONE = "Brightness of the repeats.", WOW = "How much the tape wobbles.";
const REV_KNOBS = { DECAY: "How long the tail lasts.", TONE: "Brightness of the tail.", MIX: "Level of the reverb. Your guitar stays." };

export const HELP = {
  // ---- gate ----
  "GT:NOISE GATE": {
    THRESH: "How loud you have to play to open the gate. Set it just above the noise you hear with the strings still.",
    RELEASE: "How slowly the sound fades when the gate closes. Higher keeps the tail of a note." },
  "GT:TIGHT GATE": {
    THRESH: "How loud you have to play to open the gate. 0 switches the gate off.",
    RANGE: "How far the gate turns the sound down. 0 does nothing, 50 is 40 dB, 100 is close to silence.",
    RELEASE: "How slowly a ringing note fades out, from 10 ms to 1 s. A string you mute is cut quickly at any setting." },
  "GT:NOISE SUPPRESSOR": {
    THRESH: "How loud you have to play to open the gate. 0 switches it off and leaves only Hush working.",
    RELEASE: "How slowly the noise is faded out after a note. Higher keeps long notes whole.",
    HUSH: "Softens hiss in the treble while you play quietly. Bright, loud notes pass." },

  // ---- dynamics ----
  "DYN:SQUASH": {
    SUSTAIN: "How hard the sound is squeezed. Higher evens out your picking and holds notes longer.",
    ATTACK: "How long the compressor waits before it acts, 1 to 50 ms. Higher lets more of the pick through.",
    LEVEL: "Output level after compression." },
  "DYN:STUDIO": {
    SUSTAIN: "How hard the sound is squeezed. Higher evens out your picking and holds notes longer.",
    ATTACK: "How long the compressor waits before it acts, 1 to 50 ms. Higher lets more of the pick through.",
    LEVEL: "Level of the compressed sound.",
    MIX: "Blends the compressed sound with your untouched guitar. 100 is compressed only." },
  "DYN:OPTO LA-2": {
    COMPRESS: "How hard the sound is squeezed. It lets go slowly, so it stays smooth.",
    LEVEL: "Level of the compressed sound.",
    MIX: "Blends the compressed sound with your untouched guitar. 100 is compressed only." },
  "DYN:SLOW SWELL": {
    RISE: "How long each note takes to swell in, from very short to about 2 seconds.",
    SENS: "How softly you can pick and still start a swell. Higher reacts to lighter picking.",
    LEVEL: "Output level of the swelled notes." },

  // ---- pitch ----
  "PIT:OCTAVER": {
    DRY: "Level of your own guitar.",
    "SUB -1": "Level of the note one octave down. Play single notes.",
    "SUB -2": "Level of the note two octaves down. Play single notes.",
    "UP +1": "Level of the buzzy note one octave up.",
    TONE: "Brightness of the two low octaves." },
  "PIT:WHAMMY": {
    SHIFT: "How far the pitch moves, from an octave down to an octave up, in semitones.",
    MIX: "Blends the shifted sound with your guitar. 100 is shifted only.",
    GLIDE: "How slowly the pitch slides when Shift changes. 0 jumps almost at once." },
  "PIT:HARMONIZER": {
    INTERVAL: "The fixed interval above or below every note in your playing.",
    MIX: "Level of the added note. Your guitar stays at full level." },
  "PIT:DETUNE": {
    CENTS: "How far to shift each copy, from 3 to 30 cents in opposite directions. Higher is a wider, more wavering sound.",
    MIX: "Level of the detuned copies against your guitar." },
  "PIT:POLY OCTAVE": {
    DRY: "Level of your own guitar.",
    "OCT -1": "Level of the octave below. Chords work.",
    "OCT +1": "Level of the octave above. Chords work.",
    RANGE: "The cutoff for OCT -1. Lower it to add bass under the low notes of a chord. 0 is every note.",
    "OCT -2": "Level of the sound two octaves below." },
  "PIT:LOWEST OCTAVE HQ": {
    DRY: "Level of your own guitar.",
    "OCT -1": "Level of the octave below. It follows the lowest note you play, like a bass player under your chord.",
    "OCT +1": "Level of the octave above.",
    RANGE: "The highest note that gets the octave below. Lower it to keep the bass to the low strings. 0 is every note.",
    SHAPE: "Tidies the added octaves. Up, it cuts the sub rumble and rolls off the top, so the bass is less heavy and muddy. 0 is off." },
  "PIT:POG OCTAVE HQ": {
    DRY: "Level of your own guitar.",
    "OCT -1": "Level of the octave below. Chords work.",
    "OCT +1": "Level of the octave above. Chords work.",
    "OCT +2": "Level of the sound two octaves above, for an organ tone.",
    CHARACTER: "How much of the POG pedal's own colour is added. 0 is plain, 50 is like the pedal, 100 is thicker and brighter." },
  "PIT:PITCH SHIFT": {
    SHIFT: "Moves everything you play, chords too, by up to an octave down or up, in semitones.",
    FINE: "Fine tuning of the shift, up to half a semitone either way.",
    MIX: "Blends the shifted sound with your guitar. 100 is shifted only." },
  "PIT:SMART HARMONY": {
    KEY: "The key of the song, C to B.",
    SCALE: "The scale in that key: Major, Minor, Dorian, Mixolydian or Harmonic minor. The added note stays in it.",
    INTERVAL: "How many scale steps away the added note is, from an octave down to an octave up, 7ths included. A 3rd is major or minor as the key needs.",
    MIX: "Level of the added note. Your guitar stays at full level.",
    GLIDE: "How slowly the added note slides to its next interval. 0 jumps at once." },
  "PIT:BASS SIM": {
    MODEL: "The kind of bass. Jazz is bright, Vintage is mellow, Flats is dark and thumpy.",
    TONE: "Lower settings sound darker. Above 50, a filter reduces hiss after the pick while letting brighter notes keep more treble.",
    ATTACK: "How the notes are struck, from soft fingers at 0 to a hard pick at 100. 50 is as you play.",
    SUSTAIN: "Holds long notes up as they die away.",
    LEVEL },

  // ---- synth ----
  "SYN:ARCADE": {
    WAVE: "The game console wave, from a full square to thin, nasal pulses.",
    ARP: "Flips each note up an octave and back, faster as you turn it up. 0 is off.",
    CRUSH: "Lowers the sound quality for a rougher, older console.",
    RELEASE: "How long notes ring on after you stop them, up to about a second.",
    LEVEL: "Output level of the synth." },
  "SYN:ENSEMBLE": {
    VOICE: "The instrument: Strings, Brass, Pipe, Mixture (a fuller organ) or Bagpipes.",
    ATTACK: "How slowly notes swell in.",
    RELEASE: "How long notes ring on after you stop them, up to about 2.5 seconds.",
    OCTAVE: "Level of the octaves below and above your note. On Bagpipes, the level of the drones, which always sound A.",
    LEVEL: "Output level of the synth." },
  "SYN:CHOIR": {
    VOWEL: "The vowel the choir sings, moving smoothly through oo, oh, ah, eh and ee.",
    ATTACK: "How slowly the voices swell in, up to about a second.",
    RELEASE: "How long the voices ring on after you stop, up to about 2.5 seconds.",
    OCTAVE: "Level of the voices an octave below and above your note.",
    LEVEL: "Output level of the choir." },
  "SYN:HAMMOND": {
    REGISTER: "The drawbar setting: Jimmy, Blues, Rock or Gospel. Later ones are fuller and brighter.",
    RELEASE: "How long the organ rings on after you stop playing, from a quick key-up to about a second and a half.",
    DRIVE: "Valve grit, from clean to growling.",
    LESLIE: "The rotating speaker. 0 is off, the lower half is slow, the upper half is fast.",
    LEVEL: "Output level of the organ." },
  "SYN:MONO SYNTH": {
    VOICE: "The sound: Lead, Square, Pulse, Bass (an octave down) or Flute. Play one note at a time.",
    TONE: "How far the filter opens. Higher is brighter. 55 gives the Classic tone.",
    SUB: "At 20, Square and Pulse have a quiet lower octave. Above 20, all voices gain more lower octave.",
    GLIDE: "How slowly the pitch slides from note to note. 0 changes at once.",
    LEVEL: "Output level of the synth." },

  // ---- special effects ----
  "SFX:RING MOD": {
    FREQ: "The tone your guitar is multiplied with, 20 Hz to 2 kHz. Low throbs, high clangs like a bell.",
    MIX: "Blends the effect with your guitar. 100 is effect only.",
    WOBBLE: "How far that tone drifts up and down by itself." },
  "SFX:BITCRUSHER": {
    BITS: "The number of bits in the sound. Fewer is grittier.",
    "SR DIV": "Divides the sample rate. Higher adds more ringing, metallic tones.",
    MIX: "Blends the crushed sound with your guitar. 100 is crushed only." },
  "SFX:SLICER": {
    RATE: "How fast the pattern runs.",
    DEPTH: "How far the sound drops in the gaps. 100 is silence.",
    PATTERN: "Which of the 8 chopping rhythms is played." },
  "SFX:LO-FI RADIO": {
    TONE: "Moves the narrow radio sound from dull to bright.",
    DRIVE: "How much the little speaker breaks up.",
    MIX: "Blends the radio sound with your guitar. 100 is radio only." },
  "SFX:FEEDBACK": {
    LEVEL: "Volume of the feedback. Your dry guitar stays at full level. With a momentary footswitch the effect is off until you hold it.",
    BLOOM: "How long the feedback takes to swell in once the note is held, from 50 ms to 4 seconds.",
    HARMONIC: "Which harmonic sings. Auto is natural: it picks one and may hop to another. Root is the note, 2nd the octave, 3rd the 12th, 4th two octaves.",
    TOLERANCE: "How wide the feedback's filter is. Low follows the string exactly and loses a bend. High forgives bends and vibrato.",
    RELEASE: "How long the feedback carries on after the string has gone quiet, from 0.3 to 6 seconds." },
  "SFX:ACOUSTIC SIM": {
    BLEND: "From the sound of a bridge pickup at 0 to a microphone in front of the body at 100.",
    MODEL: "The acoustic guitar's body: Dreadnought, Orchestra or Jumbo.",
    BODY: "How much the wooden body rings. 0 is none, 50 is natural, 100 is twice that.",
    TOP: "How much string attack and air there is.",
    LEVEL },

  // ---- EQ ----
  "EQ:5 BAND": {
    "100 HZ": "Cuts or boosts everything from the low bass down.",
    "400 HZ": "Cuts or boosts the low mids: warmth, or mud.",
    "1 KHZ": "Cuts or boosts the mids: how far the guitar stands out.",
    "2.5 KHZ": "Cuts or boosts the upper mids: bite and pick attack.",
    "6 KHZ": "Cuts or boosts everything from the treble up: sparkle, or fizz." },
  "EQ:GRAPHIC 5": {
    "80 HZ": "Cuts or boosts the low bass: thump.",
    "240 HZ": "Cuts or boosts the upper bass: fullness.",
    "750 HZ": "Cuts or boosts the mids. Cut it for a scooped metal tone.",
    "2.2 KHZ": "Cuts or boosts the upper mids: bite and pick attack.",
    "6.6 KHZ": "Cuts or boosts the treble: sparkle, or fizz." },
  "EQ:PARAMETRIC": {
    LOW: "Cuts or boosts the bass, around 100 Hz and below.",
    "MID FREQ": "Where the middle band sits, from 150 Hz to 5 kHz.",
    "MID GAIN": "Cuts or boosts the middle band.",
    "MID Q": "How narrow the middle band is. Higher touches fewer notes around it.",
    HIGH: "Cuts or boosts the treble, around 5 kHz and above." },

  // ---- modulation ----
  "MOD:CE CHORUS": {
    RATE: "How fast the chorus moves.",
    DEPTH: "How far it moves. Higher wavers more.",
    MIX: "How much chorus is added to your guitar. 100 is the richest." },
  "MOD:DIMENSION": {
    MODE: "The four buttons of the original, from subtle to strong.",
    MIX: "How much of the effect is added to your guitar. 100 is the widest." },
  "MOD:FLANGER": {
    RATE: "How fast the sweep moves.",
    DEPTH: "How wide the sweep is.",
    MANUAL: "Where the sweep sits. Low is thin and jet-like, high is hollower and closer to a chorus.",
    FDBK: "Feeds the effect back into itself for a sharper, more metallic sweep.",
    MIX: "How much of the effect is added to your guitar. 100 is the strongest sweep." },
  "MOD:PHASE 90": {
    SPEED: "How fast the sweep moves.",
    DEPTH: "How wide the sweep is." },
  "MOD:SMALL STONE": {
    RATE: "How fast the sweep moves.",
    COLOR: "Feeds the effect back into itself. Higher is sharper and more vocal.",
    DEPTH: "How high the sweep reaches." },
  "MOD:UNI-VIBE": {
    SPEED: "How fast the throb is.",
    INTENS: "How far the throb moves.",
    MIX: "50 is the classic chorus sound. 100 has none of your guitar and is a vibrato." },
  "MOD:OPTO TREMOLO": {
    RATE: "How fast the volume pulses.",
    DEPTH: "How far the volume drops on each pulse." },
  "MOD:BIAS TREMOLO": {
    RATE: "How fast the volume pulses.",
    DEPTH: "How far the volume drops on each pulse.",
    SHAPE: "The shape of the pulse. Higher stays longer at loud and at quiet, for a choppier feel." },
  "MOD:HARMONIC TREM": {
    RATE: "How fast it swaps between bass and treble.",
    DEPTH: "How far each half drops.",
    TONE: "Where the sound is split into bass and treble, from 300 Hz to 1.2 kHz." },
  "MOD:ROTARY": {
    SPEED: "The speed of the rotating speaker: slow below the middle, fast above. It takes a moment to change, as the real one does.",
    DEPTH: "How strongly the rotation is heard.",
    BALANCE: "Between the bass drum at 0 and the treble horn at 100." },
  "MOD:VIBRATO": {
    RATE: "How fast the pitch wavers.",
    DEPTH: "How far the pitch wavers." },

  // ---- drive and fuzz ----
  "DRV:FUZZ FACE": {
    FUZZ: "How much fuzz. Turn down your guitar's volume to clean it up.",
    VOLUME: "Output level of the pedal.",
    TONE: "50 leaves the fuzz as the circuit sounds; lower is darker, higher a little brighter (up to about 3 dB, with the hiss that comes with it).",
    BIAS: "How the transistor is set. Low is starved and spluttering, high is more open and cleaner.",
    TRANSISTOR: "Germanium, as in the first Fuzz Faces, or Silicon, as in the later ones." },
  "DRV:POLY OCT FUZZ": {
    DOWN: "Level of the octave below, going into the fuzz.",
    UP: "Level of the octave above, going into the fuzz.",
    FUZZ: "How much fuzz.",
    TONE: "50 leaves the fuzz as it is; lower is darker, higher a little brighter (up to about 3 dB, with the hiss that comes with it).",
    LEVEL: "Output level. 0 is silent, the middle is about as loud as your guitar." },
  "DRV:ACOUSTIC DRIVE": {
    DRIVE: "How much the sound breaks up.",
    BLEND: "From your clean guitar at 0 to the driven sound only at 100.",
    PIEZO: "Takes boom, fizz and quack out of a piezo pickup before the drive. Higher takes out more.",
    TONE: "Brightness of the driven sound.",
    LEVEL },

  // ---- filter ----
  "FLT:FIXED WAH": {
    POSITION: "Where the wah pedal is parked: heel (dark) at 0, toe (bright) at 100.",
    PEAK: "How strong and sharp the wah sound is.",
    LEVEL: "Adds up to 12 dB of volume. 0 is as loud as your guitar." },
  "FLT:FOOT WAH": {
    PEDAL: "Where the wah pedal is: Heel (dark) or Toe (bright). Put this on a momentary footswitch that changes it to 100, or on a MIDI pedal.",
    GLIDE: "How long the pedal takes from heel to toe, and back.",
    PEAK: "How strong and sharp the wah sound is.",
    LEVEL: "Adds up to 12 dB of volume. 0 is as loud as your guitar.",
    "AUTO OFF": "How long the pedal rests at the heel before the wah switches itself off. Off keeps the wah on." },
  "FLT:ENVELOPE WAH": {
    SENS: "How easily your picking opens the wah. Turn it up for a light touch.",
    RESO: "How sharp and vocal the wah sound is.",
    RANGE: "How high the wah can open.",
    DECAY: "How slowly the wah closes again after each note." },
  "FLT:AUTO WAH": {
    RATE: "How fast the wah moves by itself.",
    DEPTH: "How far it moves. 0 holds it still at Center.",
    RESO: "How sharp and vocal the wah sound is.",
    CENTER: "The middle of the movement, from dark to bright." },
  "FLT:TALK BOX": {
    WORD: "What each note says: Wow, Yeah, You or Why. Talk sings another vowel with each pick.",
    SENS: "How easily your picking opens the mouth. Turn it up for a light touch.",
    SPEED: "How fast the mouth moves.",
    BUZZ: "Adds buzz for the vowels to shape. More makes the words clearer.",
    LEVEL },

  // ---- boost and preamp ----
  "BST:EP BOOST": {
    GAIN: "How much boost, from none at 0 to 10 dB at 100.",
    VOICE: "The tone of the boost: Early is the brightest, Late is in between, Fat has the most bass." },
  "BST:MAXIMIZER": {
    "LO CONTOUR": "How much low end there is.",
    PROCESS: "Adds treble detail and takes back the mids. 0 on both controls switches the effect off." },
  "BST:ENHANCE": {
    BETTER: "Adds warmth alongside your untouched guitar.",
    LOUDER: "A clean boost of up to 12 dB." },
  "BST:ACOUSTIC PRE": {
    "LOW CUT": "Cuts the rumble and boom below this frequency.",
    DEQUACK: "Softens the hard, plastic sound of a piezo pickup, mostly on the pick attack.",
    BODY: "Below the middle takes out boxiness. Above it adds low end and some air.",
    NOTCH: "Cuts one narrow frequency to stop feedback. Turn it until the howl goes. 0 is off.",
    LEVEL },
  "BST:SIGNATURE": {
    BODY: "How full the low mids are.",
    FOCUS: "Tightens the bass, pushes the mids and adds some definition on top.",
    RICHNESS: "Adds the warm harmonics of a preamp. 0 is clean.",
    PUNCH: "Lifts the attack of each pick.",
    LEVEL },
  "BST:RANGE MASTER": {
    VOLUME: "Output level of the pedal. 0 is silent.",
    PICKUP,
    BODY: "How much low end passes: Treble is the original treble boost, Mid lets in more, Full the most.",
    GAIN: "How hard the transistor is driven. Higher is louder and breaks up sooner." },
  "BST:BMBOOST": {
    VOLUME: "Output level of the pedal. 0 is silent.",
    GAIN: "How hard the boost is driven. Higher breaks up sooner. 0 is silent." },

  // ---- the drives, amps, cabs, delays and reverbs of the original firmware ----
  "DRV:TS9": {
    DRIVE: "How hard it is driven. Low with a high Level pushes an amp; higher adds its own grit.",
    TONE: "Brightness. Higher is brighter.", LEVEL: "Output level. Higher drives an amp after it harder." },
  "DRV:KLON": {
    DRIVE: "How hard it is driven. Your clean guitar fades out of the mix as it rises.",
    TREBLE: "Amount of treble.", LEVEL: "Output level. Higher drives an amp after it harder." },
  "DRV:M77 OD": {
    DRIVE: "How hard it is driven, from a boost to a thick overdrive.",
    TONE: "Brightness. Higher is brighter.", LEVEL: "Output level. Higher drives an amp after it harder." },
  "DRV:SWEDE HM-2": {
    DIST: "Amount of distortion.",
    LOW: "The low growl. Everything at 100 is the Swedish death metal sound.",
    HIGH: "The buzz-saw upper middle.", LEVEL: "Output level." },
  "DRV:RODENT": {
    DIST: "Amount of distortion. High settings also get darker and thicker, as on the real pedal.",
    FILTER: "Takes treble off. Higher is darker: the opposite of a tone knob.",
    LEVEL: "Output level. Higher drives an amp after it harder.",
    DIODES: "What clips the sound: Silicon is the classic pedal, LED is much louder and more open, Germanium is quieter and more squashed." },
  "DRV:MUFF": {
    SUSTAIN: "Amount of fuzz and sustain.",
    TONE: "Low is dark and heavy, high is bright and cutting. The mids are scooped in between.",
    LEVEL: "Output level. Higher drives an amp after it harder.",
    MIDS: "How deep the scoop in the mids is. 50 is the real pedal; higher brings the mids up.",
    MODEL: "Which Big Muff: Triangle, Ram's Head or Russian." },
  "DRV:BRIT CRUNCH": {
    DRIVE: "How hard it is driven, from crunch to high gain.",
    TONE: "Brightness. Higher is brighter.", LEVEL: "Output level. Higher drives an amp after it harder.",
    AIR: "A second treble control, for the very top. Higher is more open.",
    POWER: "What clips the sound: 25W is squashed and quieter, 50W is the classic crunch, 100W is the loudest and most open." },
  "DRV:MONARCH": {
    DRIVE: "How hard it is driven. Low stays nearly clean, high adds gain and bass.",
    TONE: "Brightness. Higher is brighter.", LEVEL: "Output level. Higher drives an amp after it harder.",
    PRESENCE: "Opens the very top. 0 is the pedal as it is shipped.",
    MODE: "Boost is the loudest and cleanest, Drive is the classic soft overdrive, Distort is tighter and much quieter." },
  "AMP:TWIN": AMP_KNOBS,
  "AMP:AC15 TB": AMP_KNOBS,
  "AMP:JCM900 A": AMP_KNOBS,
  "AMP:JCM900 B": AMP_KNOBS,
  "AMP:JCM2000": AMP_KNOBS,
  "AMP:MARK IV": AMP_KNOBS,
  "AMP:SHIRLEY": AMP_KNOBS,
  "AMP:PRO MOD": AMP_KNOBS,
  "AMP:5150": AMP_KNOBS,
  "AMP:FROZEN": { GAIN: "How hard the frozen chain is driven, in dB, like your guitar's own volume knob. 0 is as it was frozen.", BASS: "Low end added or taken away. 50 is as it was frozen.", MID: "Middle added or taken away. 50 is as it was frozen.", TREBLE: "Treble added or taken away. 50 is as it was frozen." },
  "AMP:NAM": {
    MODEL: "Which amp was captured: the built-in ones, then your own (Your captures, below the settings). The sound stops for a moment while it loads.",
    GAIN: "How hot your guitar goes into the amp, 12 dB either way. The middle is as it was captured.",
    BASS: "Amount of low end, after the amp.", MID: "Amount of middle, after the amp.", TREBLE: "Amount of treble, after the amp." },
  "CAB:1x12 US OPEN": CAB_KNOBS,
  "CAB:2x12 BLUE": CAB_KNOBS,
  "CAB:4x12 GREEN": CAB_KNOBS,
  "CAB:4x12 T75": CAB_KNOBS,
  "CAB:4x12 V30": CAB_KNOBS,
  "CAB:1x12 CREAM": CAB_KNOBS,
  "CAB:DI (NO CAB)": {},
  "CAB:USER IR": {
    SLOT: "Which of your cabinets plays (Your cabinet IRs, below the settings). An empty slot changes nothing. The sound stops for a moment while it loads.",
    "LOW CUT": "Takes away rumble below this frequency, 20 to 400 Hz. At 0 it is off.",
    "HIGH CUT": "Takes away fizz above this frequency, 20 kHz down to 2 kHz. At 0 it is off.",
    LEVEL: "Volume of the cabinet, 12 dB up or down. In the middle it is as loud as the other cabinets." },
  "DLY:DIGITAL": { ...DLY_KNOBS, TONE },
  "DLY:ANALOG BBD": { ...DLY_KNOBS, FDBK: RUNAWAY, TONE },
  "DLY:MEMORY MAN": { ...DLY_KNOBS, FDBK: RUNAWAY, RATE: "Speed of the chorus on the repeats.", DEPTH: "Depth of the chorus on the repeats." },
  "DLY:TAPE EP-3": { ...DLY_KNOBS, FDBK: RUNAWAY, TONE, WOW },
  "DLY:SPACE ECHO": { ...DLY_KNOBS, FDBK: RUNAWAY, HEADS: "Which of the three playback heads sound. More heads make a rhythm.", WOW },
  "DLY:REVERSE": { ...DLY_KNOBS, TIME: "Length of the piece that is played backwards, 250 to 1000 ms." },
  "DLY:LO-FI": { ...DLY_KNOBS, FDBK: RUNAWAY, GRIT: "How rough the repeats are." },
  "DLY:DUAL TAP": { ...DLY_KNOBS, TONE },
  "REV:ROOM": REV_KNOBS,
  "REV:HALL": REV_KNOBS,
  "REV:CATHEDRAL": REV_KNOBS,
  "REV:PLATE": REV_KNOBS,
  "REV:AMBIENT": REV_KNOBS,
  "REV:SPRING": { ...REV_KNOBS, DRIP: "How much the springs splash when you pick hard." },
  "REV:SHIMMER": { ...REV_KNOBS, SHIMMER: "How much of the octave above goes into the tail." },
  "REV:GATED": { HOLD: "How long the burst lasts before it stops.", TONE: REV_KNOBS.TONE, MIX: REV_KNOBS.MIX },

  // ---- beside the blocks ----
  "VALVE": {
    DRIVE: "How hard your guitar hits the valve, up to 24 dB more. It comes before every block.",
    LEVEL: "Output level of the valve stage, 12 dB either way." },
  "PATCH": { VOLUME: "Balances this preset against the others, 15 dB either way. It changes no effect." },
};

// what a setting does, or "" when nothing is known about it
export const helpFor = (block, type, name) => HELP[`${block}:${type}`]?.[name] || "";

// ---- the "?" button and its one tip ----
// The tip is a popover, so no block or scrolling list can clip it. Pointing at a "?" or reaching it with Tab shows it; a click
// or a tap keeps it open until the next one, a click elsewhere, or Esc.
let tip = null, owner = null, pinned = false, leaving = 0;
function hide() {
  clearTimeout(leaving);
  if (tip?.matches(":popover-open")) tip.hidePopover();
  owner?.classList.remove("open");
  owner = null; pinned = false;
}
const leave = () => { clearTimeout(leaving); leaving = setTimeout(() => { if (!pinned && !owner?.matches(":focus-visible")) hide(); }, 120); };
function show(btn) {
  clearTimeout(leaving);
  if (owner === btn) return;
  hide();
  if (!tip) {
    tip = document.createElement("div");
    tip.id = "helptip"; tip.className = "helptip"; tip.popover = "manual"; tip.setAttribute("role", "tooltip");
    tip.addEventListener("pointerenter", () => clearTimeout(leaving));
    tip.addEventListener("pointerleave", leave);
    document.body.append(tip);
    document.addEventListener("pointerdown", (e) => { if (owner && !owner.contains(e.target) && !tip.contains(e.target)) hide(); }, true);
    document.addEventListener("keydown", (e) => { if (owner && e.key === "Escape") { e.preventDefault(); e.stopPropagation(); hide(); } }, true);
    document.addEventListener("scroll", hide, true);
    addEventListener("resize", hide);
  }
  owner = btn; btn.classList.add("open");
  tip.textContent = btn.dataset.help;
  tip.showPopover();
  const b = btn.getBoundingClientRect(), w = tip.offsetWidth, t = tip.offsetHeight, edge = 8;
  const left = Math.max(edge, Math.min(b.left + b.width / 2 - w / 2, document.documentElement.clientWidth - w - edge));
  const over = b.top - t - 6;
  tip.style.left = `${left}px`;
  tip.style.top = `${over >= edge ? over : b.bottom + 6}px`;
}
// (its name carries the whole sentence: a screen reader needs no tip)
export function helpButton(title, text) {
  const btn = document.createElement("button");
  btn.type = "button"; btn.className = "help"; btn.textContent = "?";
  btn.dataset.help = text; btn.setAttribute("aria-label", `About ${title}: ${text}`);
  btn.addEventListener("pointerenter", (e) => { if (e.pointerType !== "touch") show(btn); });
  btn.addEventListener("pointerleave", (e) => { if (e.pointerType !== "touch") leave(); });
  btn.addEventListener("focus", () => { if (btn.matches(":focus-visible")) show(btn); });
  btn.addEventListener("blur", hide);
  btn.addEventListener("click", () => { if (owner === btn && pinned) hide(); else { show(btn); pinned = true; } });
  return btn;
}
export const hideHelp = hide;

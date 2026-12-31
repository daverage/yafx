/* v107: the level controls' laws, measured; tools/levels/level_law.c prints the line of a type that has none: dB against the type's defaults with the
 * control at 0 25 50 75 100 (the others at the defaults; floored at -24). The leveller counts them as the player's own gain. */
typedef struct { uint8_t blk, type, k; float db[5]; } px_level_law;
static const px_level_law PX_LEVEL_LAW[] = {
    {PX_B_BST, 1, 0, {0.00f, 2.50f, 5.00f, 7.50f, 10.00f}},   /* EP BOOST GAIN */
    {PX_B_BST, 4, 1, {0.00f, 2.98f, 5.98f, 8.98f, 11.98f}},   /* ENHANCE LOUDER */
    {PX_B_BST, 6, 4, {-12.00f, -6.00f, 0.00f, 6.00f, 12.00f}},   /* ACOUSTIC PRE LEVEL */
    {PX_B_BST, 7, 4, {-12.00f, -6.00f, 0.00f, 6.00f, 12.00f}},   /* SIGNATURE LEVEL */
    {PX_B_BST, 8, 0, {-24.00f, -10.58f, 0.00f, 4.79f, 6.75f}},   /* RANGE MASTER VOLUME */
    {PX_B_BST, 8, 3, {-17.91f, -7.26f, 0.00f, 2.40f, 3.06f}},   /* RANGE MASTER GAIN */
    {PX_B_BST, 9, 0, {-24.00f, -8.17f, 0.00f, 4.80f, 6.76f}},   /* BMBOOST VOLUME */
    {PX_B_BST, 9, 1, {-24.00f, -4.86f, 0.00f, 1.02f, 1.24f}},   /* BMBOOST GAIN */
    {PX_B_DRIVE, 0, 1, {-24.00f, -19.97f, 0.00f, 5.98f, 11.98f}},   /* FUZZ FACE VOLUME */
    {PX_B_DRIVE, 1, 4, {-24.00f, -12.04f, 0.00f, 3.00f, 6.00f}},   /* POLY OCT FUZZ LEVEL */
    {PX_B_DRIVE, 2, 4, {-12.00f, -6.00f, 0.00f, 6.00f, 12.00f}},   /* ACOUSTIC DRIVE LEVEL */
    {PX_B_DRIVE, PX_DRV_TS9, 2, {-24.00f, -6.02f, 0.00f, 3.52f, 6.02f}},   /* TS9 LEVEL */
    {PX_B_DRIVE, PX_DRV_KLON, 2, {-24.00f, -6.02f, 0.00f, 3.52f, 6.02f}},   /* KLON LEVEL */
    {PX_B_DRIVE, PX_DRV_M77, 2, {-24.00f, -6.02f, 0.00f, 3.52f, 6.02f}},   /* M77 OD LEVEL */
    {PX_B_DRIVE, PX_DRV_HM2, 3, {-24.00f, -6.02f, 0.00f, 3.52f, 6.02f}},   /* SWEDE HM-2 LEVEL */
    {PX_B_DRIVE, PX_DRV_RODENT, 2, {-24.00f, -6.02f, 0.00f, 3.52f, 6.02f}},   /* RODENT LEVEL */
    {PX_B_DRIVE, PX_DRV_MUFF, 2, {-24.00f, -6.02f, 0.00f, 3.52f, 6.02f}},   /* MUFF LEVEL */
    {PX_B_DRIVE, PX_DRV_CRUNCH, 2, {-24.00f, -6.02f, 0.00f, 3.52f, 6.02f}},   /* BRIT CRUNCH LEVEL */
    {PX_B_DRIVE, PX_DRV_MONARCH, 2, {-24.00f, -6.02f, 0.00f, 3.52f, 6.02f}},   /* MONARCH LEVEL */
    {PX_B_COMP, 0, 2, {-9.00f, -4.50f, 0.00f, 4.48f, 8.98f}},   /* SQUASH LEVEL */
    {PX_B_COMP, 1, 2, {-4.26f, -2.41f, 0.00f, 2.98f, 6.42f}},   /* STUDIO LEVEL */
    {PX_B_COMP, 2, 1, {-4.15f, -2.36f, 0.00f, 2.92f, 6.31f}},   /* OPTO LA-2 LEVEL */
    {PX_B_COMP, 3, 2, {-2.85f, 1.62f, 6.12f, 10.62f, 15.09f}},   /* SLOW SWELL LEVEL */
    {PX_B_FILTER, 0, 2, {0.00f, 3.00f, 6.00f, 8.99f, 11.99f}},   /* FIXED WAH LEVEL */
    {PX_B_FILTER, 4, 3, {0.00f, 3.00f, 6.00f, 8.99f, 11.99f}},   /* FOOT WAH LEVEL (FIXED WAH's) */
    {PX_B_FILTER, 3, 4, {-12.00f, -6.00f, 0.00f, 6.00f, 12.00f}},   /* TALK BOX LEVEL */
    {PX_B_PITCH, 12, 4, {-12.00f, -6.00f, 0.00f, 6.00f, 12.00f}},   /* BASS SIM LEVEL */
    {PX_B_SFX, 21, 4, {-12.00f, -6.00f, 0.00f, 6.00f, 11.98f}},   /* ACOUSTIC SIM LEVEL */
    {PX_B_SYN, 34, 4, {-24.00f, -12.04f, 0.00f, 3.00f, 6.00f}},   /* BANK ORGAN LEVEL */
    {PX_B_SYN, 35, 4, {-24.00f, -12.04f, 0.00f, 3.00f, 6.00f}},   /* STRINGS LEVEL */
    {PX_B_SYN, 36, 4, {-24.00f, -12.04f, 0.00f, 3.00f, 6.00f}},   /* CHOIR PAD LEVEL */
    {PX_B_SYN, 37, 4, {-24.00f, -12.04f, 0.00f, 3.00f, 6.00f}},   /* BRASS LEVEL */
    {PX_B_SYN, 38, 4, {-24.00f, -12.00f, 0.00f, 3.00f, 6.00f}},   /* PIPE ORGAN LEVEL */
    {PX_B_SYN, 48, 4, {-24.00f, -12.04f, 0.00f, 3.00f, 6.00f}},   /* STRINGS OCTAVE LEVEL */
    {PX_B_SYN, 49, 4, {-24.00f, -12.04f, 0.00f, 3.00f, 6.00f}},   /* CHOIR OCTAVE LEVEL */
    {PX_B_SYN, 50, 4, {-24.00f, -12.04f, 0.00f, 3.00f, 6.00f}},   /* ARCADE LEVEL */
    {PX_B_SYN, 51, 4, {-24.00f, -12.04f, 0.00f, 3.00f, 6.00f}},   /* HAMMOND LEVEL */
    {PX_B_SYN, 53, 4, {-24.00f, -12.04f, 0.00f, 3.00f, 6.00f}},   /* ENSEMBLE LEVEL */
    {PX_B_SYN, 54, 4, {-24.00f, -12.04f, 0.00f, 3.00f, 6.00f}},   /* CHOIR LEVEL */
    {PX_B_SYN, 55, 4, {-24.00f, -12.04f, 0.00f, 3.00f, 6.00f}},   /* HAMMOND 2 LEVEL */
    {PX_B_SYN, 56, 4, {-24.00f, -12.04f, 0.00f, 3.00f, 6.00f}},   /* MONO SYNTH LEVEL */
};

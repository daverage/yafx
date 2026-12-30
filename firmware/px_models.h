/* SPDX-License-Identifier: GPL-3.0-only
 * YAFX: the user's NAM captures in flash.
 *
 * 11 slots of 8 KiB at 0xCA000..0xE0000: after the preset store, below the update loader's staging area. The update loader leaves
 * the range alone (loader/ldr_core.c LDR_NAM_LO/HI). A slot, as OpenPocket's (v37): a 64-byte header, then the 1871 float weights of an
 * A2-Lite network in the .nam file's order (engine/px_nam.h), 7548 bytes in all.
 * Header: "OPNM", version 1, 1871, name (11 characters + 0), level trim (0.01 dB), CRC16 of the weights, `timing`: 0 = the network's own
 * tap positions (made at 44.1 kHz), 1 = made at 48 kHz, its positions scaled by 147/160 when it is loaded and its weights fitted to them
 * by the web app (docs/pxnam.js).
 *
 * Version 2, `timing` 2: a frozen amp in place of a network (engine/px_rig.h frz_load): PX_FRZ_NW floats, and the CRC over those. It is sent in the same
 * pieces, the second one filled up. Older firmware takes such a slot for an empty one.
 *
 * The editor sends the weights in pieces straight into the slot (the first one erases it), then the header: it is written last, after the
 * weights have been read back and checked, so a cut upload leaves an empty slot. No copy in RAM. The audio is held for each write as for a
 * preset save. Names and levels are read once into RAM; the weights only when a preset picks the capture (px_engine_set, the audio held). */
#pragma once
#include "../engine/px_nam.h"

#define NM_BASE   0xCA000u
#define NM_SLOT   0x2000u
#define NM_END    (NM_BASE + PX_NAM_NUSER * NM_SLOT)
#define NM_MAGIC  0x4D4E504Fu                    /* "OPNM" */
#define NM_HDR    64u
#define NM_WBYTES (PXN_NW * 4u)                  /* 7484 */
#define NM_CHUNK  112u                           /* bytes per NAM_WRITE (7-bit packed: 128) */
#define NM_HDR_SENT 28u                          /* the header's bytes in NAM_COMMIT (the rest is 0) */

typedef struct {
    uint32_t magic;
    uint16_t ver, nw;
    char name[12];
    int16_t level_cdb;                           /* level trim, 0.01 dB */
    uint16_t crc;                                /* CRC16 (ota_crc16) of the weights */
    uint8_t timing, pad[NM_HDR - 25u];
} nm_hdr_t;
typedef char nm_hdr_check[sizeof(nm_hdr_t) == NM_HDR ? 1 : -1];
#ifndef NM_RAM
#define NM_RAM
#endif
static struct { char name[12]; int16_t level_cdb; uint8_t ok, timing; } nm_cache[PX_NAM_NUSER] NM_RAM;   /* (filled by nm_scan before use) */

static int nm_hdr_ok(const nm_hdr_t *h)
{
    if (h->magic != NM_MAGIC) return 0;
    return h->ver == 1u ? h->nw == PXN_NW && h->timing <= 1u : h->ver == 2u && h->nw == PX_FRZ_NW && h->timing == PX_FRZ;
}
static void nm_scan(void)                        /* boot, and after each write: the headers into nm_cache */
{
    nm_hdr_t h;
    for (uint32_t s = 0; s < PX_NAM_NUSER; s++) {
        nm_cache[s].ok = 0;
        if (ota_fread(NM_BASE + s * NM_SLOT, &h, sizeof h) || !nm_hdr_ok(&h)) continue;
        for (uint32_t i = 0, end = 0; i < 12u; i++) {
            if (i == 11u || !h.name[i]) end = 1;
            nm_cache[s].name[i] = end ? 0 : h.name[i] >= 32 && h.name[i] <= 126 ? h.name[i] : '?';
        }
        nm_cache[s].level_cdb = h.level_cdb;
        nm_cache[s].timing = h.timing;
        nm_cache[s].ok = 1;
    }
}
/* the engine's hook (engine/px_dsp.h): name, level and timing from the cache, the weights from the flash, checked */
int px_nam_user(int slot, char *name12, float *level_db, int *timing, float *w)
{
    if (slot < 0 || slot >= PX_NAM_NUSER || !nm_cache[slot].ok) return 0;
    memcpy(name12, nm_cache[slot].name, 12);
    *level_db = (float)nm_cache[slot].level_cdb * 0.01f;
    *timing = nm_cache[slot].timing;
    if (w) {
        nm_hdr_t h;
        const uint32_t off = NM_BASE + (uint32_t)slot * NM_SLOT;
        if (ota_fread(off, &h, sizeof h) || !nm_hdr_ok(&h) || ota_fread(off + NM_HDR, w, h.nw * 4u)) return 0;
        if ((uint16_t)ota_crc16((const uint8_t *)w, h.nw * 4u, 0) != h.crc) return 0;
        *timing = h.timing;
    }
    return 1;
}
/* 7-bit unpacking: groups of 8 bytes (a byte of high bits, then 7 bytes), as the editor packs them */
static uint32_t nm_unpack7(const uint8_t *s, uint32_t n, uint8_t *d, uint32_t max)
{
    uint32_t o = 0;
    for (uint32_t i = 0; i + 1u < n && o < max; i += 8u)
        for (uint32_t j = 0; j < 7u && i + 1u + j < n && o < max; j++) d[o++] = (uint8_t)(s[i + 1u + j] | (s[i] >> j & 1u) << 7);
    return o;
}
/* NAM_ERASE: slot s emptied. 0 ok, 1 invalid, 2 flash */
static int nm_erase(uint32_t s)
{
    uint32_t k;
    if (s >= PX_NAM_NUSER) return 1;
    nm_cache[s].ok = 0;
    st_audio_hold(1);
    const int rc = fl_erase4k(NM_BASE + s * NM_SLOT, &k) || fl_erase4k(NM_BASE + s * NM_SLOT + 0x1000u, &k) ? 2 : 0;
    st_audio_hold(0);
    return rc;
}
/* NAM_WRITE: piece idx (NM_CHUNK bytes each) of slot s's weights; piece 0 erases the slot first. 0 ok, 1 invalid, 2 flash */
static int nm_write_piece(uint32_t s, uint32_t idx, const uint8_t *packed, uint32_t n)
{
    uint8_t b[NM_CHUNK];
    const uint32_t off = idx * NM_CHUNK;
    if (s >= PX_NAM_NUSER || off >= NM_WBYTES || (idx && nm_cache[s].ok)) return 1;   /* (a capture still there: nothing is written over it) */
    const uint32_t want = NM_WBYTES - off < NM_CHUNK ? NM_WBYTES - off : NM_CHUNK;
    if (nm_unpack7(packed, n, b, want) != want) return 1;
    if (!idx) { const int rc = nm_erase(s); if (rc) return rc; }
    st_audio_hold(1);
    const int rc = fl_write(NM_BASE + s * NM_SLOT + NM_HDR + off, b, want) ? 2 : 0;
    st_audio_hold(0);
    return rc;
}
/* NAM_COMMIT: the weights in slot s read back and checked against the header, then the header written. 0 ok, 1 invalid, 2 flash */
static int nm_commit(uint32_t s, const uint8_t *packed, uint32_t n)
{
    nm_hdr_t h, back;
    uint32_t w[32], crc = 0;
    if (s >= PX_NAM_NUSER || nm_cache[s].ok) return 1;
    memset(&h, 0, sizeof h);
    if (nm_unpack7(packed, n, (uint8_t *)&h, NM_HDR_SENT) != NM_HDR_SENT || !nm_hdr_ok(&h)) return 1;
    const uint32_t base = NM_BASE + s * NM_SLOT, bytes = h.nw * 4u;
    int rc = 0;
    st_audio_hold(1);
    for (uint32_t o = 0; !rc && o < bytes; o += sizeof w) {
        const uint32_t m = bytes - o < sizeof w ? bytes - o : (uint32_t)sizeof w;
        if (ota_fread(base + NM_HDR + o, w, m)) { rc = 2; break; }
        for (uint32_t i = 0; i < m / 4u; i++) if ((w[i] & 0x7F800000u) == 0x7F800000u) rc = 1;   /* NaN / Inf */
        crc = ota_crc16((const uint8_t *)w, m, crc);
    }
    if (!rc && (uint16_t)crc != h.crc) rc = 1;
    if (!rc && (fl_write(base, (const uint8_t *)&h, sizeof h) || ota_fread(base, &back, sizeof back) || memcmp(&back, &h, sizeof h))) rc = 2;
    st_audio_hold(0);
    nm_scan();
    return rc;
}

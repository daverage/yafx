/* SPDX-License-Identifier: GPL-3.0-only
 * YAFX: the user's NAM captures in flash.
 *
 * 19 slots of 8 KiB. 0..10 at 0xCA000..0xE0000: after the preset store, below the update loader's staging area. The update loader leaves
 * the range alone (loader/ldr_core.c LDR_NAM_LO/HI). 11..18 at 0xAA000..0xBA000: see nm_usable. A slot, as OpenPocket's (v37): a 64-byte header, then the 1871 float weights of an
 * A2-Lite network in the .nam file's order (engine/px_nam.h), 7548 bytes in all.
 * Header: "OPNM", version 1, 1871, name (11 characters + 0), level trim (0.01 dB), CRC16 of the weights, `timing`: 0 = the network's own
 * tap positions (made at 44.1 kHz), 1 = made at 48 kHz, its positions scaled by 147/160 when it is loaded and its weights fitted to them
 * by the web app (docs/pxnam.js).
 *
 * The editor sends the weights in pieces straight into the slot (the first one erases it), then the header: it is written last, after the
 * weights have been read back and checked, so a cut upload leaves an empty slot. No copy in RAM. The audio is held for each write as for a
 * preset save. Names and levels are read once into RAM; the weights only when a preset picks the capture (px_engine_set, the audio held). */
#pragma once
#include "../engine/px_nam.h"

#define NM_NEAR   11u                            /* slots 0..10; the others are elsewhere */
#define NM_AT(s)  ((s) < NM_NEAR ? 0xCA000u + (s) * NM_SLOT : 0xAA000u + ((s) - NM_NEAR) * NM_SLOT)
#define NM_SLOT   0x2000u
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
    return h->magic == NM_MAGIC && h->ver == 1u && h->nw == PXN_NW && h->timing <= 1u;
}
static void nm_name(char *d, const char *n)      /* a stored name of 11 characters at most, printable, ended with 0s */
{
    for (uint32_t i = 0, end = 0; i < 12u; i++) {
        if (i == 11u || !n[i]) end = 1;
        d[i] = end ? 0 : n[i] >= 32 && n[i] <= 126 ? n[i] : '?';
    }
}
static void nm_scan(void)                        /* boot, and after each write: the headers into nm_cache */
{
    nm_hdr_t h;
    for (uint32_t s = 0; s < PX_NAM_NUSER; s++) {
        nm_cache[s].ok = 0;
        if (ota_fread(NM_AT(s), &h, sizeof h) || !nm_hdr_ok(&h)) continue;
        nm_name(nm_cache[s].name, h.name);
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
        const uint32_t off = NM_AT((uint32_t)slot);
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
/* Slots 11..18 lie where the official firmware keeps settings; on a Pocket X that may be its radio's calibration, which nothing could bring back. So one is
 * erased only when it is known to be ours or empty: a capture's header, one of our two marks, or 8 KiB of blank flash. There is a mark in each sector (in the
 * header's unused bytes, and after the weights), so that one of them is there while the other's sector is erased: a power cut never makes a slot unusable. */
#define NM_MARK   0x4D4E4659u                    /* "YFNM" */
#define NM_MARK0  0x30u
#define NM_MARK1  0x1DF0u
typedef char nm_mark_check[(NM_MARK0 >= NM_HDR_SENT && NM_MARK0 + 4u <= NM_HDR && NM_MARK1 >= NM_HDR + NM_WBYTES && NM_MARK1 + 4u <= NM_SLOT - 0x100u) ? 1 : -1];
static int nm_marked(uint32_t s, uint32_t at) { uint32_t m = 0; return !ota_fread(NM_AT(s) + at, &m, sizeof m) && m == NM_MARK; }
static int nm_usable(uint32_t s)
{
    static uint32_t yes, no;                     /* (looked at once: what is blank stays so until we write there, with a mark) */
    uint32_t w[32];
    if (s < NM_NEAR || nm_cache[s].ok || (yes >> s & 1u)) return 1;
    if (no >> s & 1u) return 0;
    int ok = nm_marked(s, NM_MARK0) || nm_marked(s, NM_MARK1);
    if (!ok) {
        uint32_t dirty = 0;
        for (uint32_t o = 0; !dirty && o < NM_SLOT; o += sizeof w) {
            if (ota_fread(NM_AT(s) + o, w, sizeof w)) return 0;
            for (uint32_t i = 0; i < 32u; i++) {
                const uint32_t at = o + i * 4u, may = at == NM_MARK0 || at == NM_MARK1 ? NM_MARK : 0xFFFFFFFFu;   /* (a mark that a power cut left half written) */
                dirty |= may & ~w[i];
            }
        }
        ok = !dirty;
    }
    *(ok ? &yes : &no) |= 1u << s;
    return ok;
}
/* NAM_ERASE: slot s emptied. 0 ok, 1 invalid, 2 flash, 3 not available (nm_usable) */
static int nm_erase(uint32_t s)
{
    uint32_t k;
    static const uint32_t AT[2] = {NM_MARK0, NM_MARK1};
    if (s >= PX_NAM_NUSER) return 1;
    if (!nm_usable(s)) return 3;
    nm_cache[s].ok = 0;
    int rc = 0;
    st_audio_hold(1);
    for (uint32_t i = 0; !rc && i < 2u; i++) {
        const uint32_t m = NM_MARK;              /* (from RAM) */
        if (fl_erase4k(NM_AT(s) + i * 0x1000u, &k) || (s >= NM_NEAR && fl_write(NM_AT(s) + AT[i], (const uint8_t *)&m, sizeof m))) rc = 2;
    }
    st_audio_hold(0);
    return rc;
}
/* NAM_WRITE: piece idx (NM_CHUNK bytes each) of slot s's weights; piece 0 erases the slot first. 0 ok, 1 invalid, 2 flash, 3 not available */
static int nm_write_piece(uint32_t s, uint32_t idx, const uint8_t *packed, uint32_t n)
{
    uint8_t b[NM_CHUNK];
    const uint32_t off = idx * NM_CHUNK;
    if (s >= PX_NAM_NUSER || off >= NM_WBYTES || (idx && (nm_cache[s].ok || (s >= NM_NEAR && !nm_marked(s, NM_MARK1))))) return 1;   /* (a capture still there: nothing is written over it) */
    const uint32_t want = NM_WBYTES - off < NM_CHUNK ? NM_WBYTES - off : NM_CHUNK;
    if (nm_unpack7(packed, n, b, want) != want) return 1;
    if (!idx) { const int rc = nm_erase(s); if (rc) return rc; }
    st_audio_hold(1);
    const int rc = fl_write(NM_AT(s) + NM_HDR + off, b, want) ? 2 : 0;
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
    const uint32_t base = NM_AT(s), bytes = h.nw * 4u;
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

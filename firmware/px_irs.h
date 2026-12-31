/* SPDX-License-Identifier: GPL-3.0-only
 * YAFX: the user's cabinet impulse responses in flash (CAB type USER IR, engine/px_ir.h).
 *
 * 21 slots, three to each of 7 sectors: 0xE5000..0xE8000 and 0xEC000..0xF0000, around the ten-block version's scenes. The update loader does not leave these
 * out: it erases a sector whose last 256 bytes begin like an update record (loader/ldr_core.c), so nothing is ever written there (the third place ends before).
 * A slot: a 64-byte header, then PX_IR_LEN 16-bit samples at 44.1 kHz. Header: "YFIR", version 1, PX_IR_LEN, name (11 characters + 0), scale (float: a
 * sample's value is s / 32767 x scale; the engine sets the level by itself), CRC16 of the samples.
 *
 * As the NAM captures (px_models.h): the samples come in pieces straight into the slot (the first one makes it blank), the header last, after they have been
 * read back and checked. The names are read once into RAM, the samples only when a preset picks the IR (px_engine_set, the audio held).
 *
 * REMOVING one overwrites its magic with 0: nothing is erased. WRITING into a place that is not blank erases the sector, which its neighbours share, so they
 * go through a scratch sector (the last of the update's staging area, which an update erases before it uses it): the neighbours copied there and compared, a
 * journal after them, the sector erased, the neighbours copied back, the journal overwritten with 0. After a power cut the next start finds the journal and
 * does the last steps again (ir_replay): a neighbour is never lost. */
#pragma once
#define IR_PER    3u                             /* slots in a sector */
#define IR_PLACE  0x500u
#define IR_NSEC   (PX_IR_N / IR_PER)
#define IR_SEC_AT(c) ((c) < 3u ? 0xE5000u + (c) * 0x1000u : 0xEC000u + ((c) - 3u) * 0x1000u)
#define IR_SLOT_AT(s) (IR_SEC_AT((s) / IR_PER) + (s) % IR_PER * IR_PLACE)
#define IR_SCRATCH 0xE4000u
#define IR_JRN_AT (IR_SCRATCH + 0x440u)          /* the journal: between the first two places of the scratch sector */
#define IR_JRN    0x4A494659u                    /* "YFIJ" */
#define IR_MAGIC  0x52494659u                    /* "YFIR" */
#define IR_HDR    64u
#define IR_SBYTES (PX_IR_LEN * 2u)
#define IR_HDR_SENT 28u                          /* the header's bytes in IR_COMMIT (the rest is 0) */
typedef struct {
    uint32_t magic;
    uint16_t ver, n;
    char name[12];
    float scale;
    uint16_t crc;
    uint8_t pad[IR_HDR - 26u];
} ir_hdr_t;
typedef char ir_hdr_check[sizeof(ir_hdr_t) == IR_HDR ? 1 : -1];
typedef struct { uint32_t magic, sec, nsec; } ir_jrn_t;   /* nsec: ~sec */
#define IR_BYTES (IR_HDR + IR_SBYTES)
typedef char ir_end_check[(IR_PLACE * IR_PER <= 0x1000u - 0x100u && IR_BYTES % 64u == 0u && IR_NSEC * IR_PER == PX_IR_N &&
                           IR_JRN_AT - IR_SCRATCH >= IR_BYTES && IR_JRN_AT - IR_SCRATCH + sizeof(ir_jrn_t) <= IR_PLACE) ? 1 : -1];
static struct { char name[12]; uint8_t ok; } ir_cache[PX_IR_N] NM_RAM;   /* (filled by ir_scan before use) */

static int ir_hdr_ok(const ir_hdr_t *h)
{
    return h->magic == IR_MAGIC && h->ver == 1u && h->n == PX_IR_LEN && h->scale > 0.0f && h->scale < 1000.0f;
}
static void ir_scan(void)                        /* boot, and after each write */
{
    ir_hdr_t h;
    for (uint32_t s = 0; s < PX_IR_N; s++) {
        ir_cache[s].ok = 0;
        if (ota_fread(IR_SLOT_AT(s), &h, sizeof h) || !ir_hdr_ok(&h)) continue;
        nm_name(ir_cache[s].name, h.name);
        ir_cache[s].ok = 1;
    }
}
/* the engine's hook (engine/px_dsp.h): the name from the cache, the taps from the flash, checked */
int px_ir_user(int slot, char *name12, float *h)
{
    if (slot < 0 || slot >= PX_IR_N || !ir_cache[slot].ok) return 0;
    memcpy(name12, ir_cache[slot].name, 12);
    if (h) {
        ir_hdr_t hd;
        const uint32_t off = IR_SLOT_AT((uint32_t)slot);
        int16_t *s = (int16_t *)(void *)(h + PX_IR_LEN / 2);   /* the samples in the upper half of h, then spread out */
        if (ota_fread(off, &hd, sizeof hd) || !ir_hdr_ok(&hd) || ota_fread(off + IR_HDR, s, IR_SBYTES)) return 0;
        if ((uint16_t)ota_crc16((const uint8_t *)s, IR_SBYTES, 0) != hd.crc) return 0;
        const float k = hd.scale / 32767.0f;
        for (uint32_t i = 0; i < PX_IR_LEN; i++) { int16_t v; memcpy(&v, s + i, 2); const float f = (float)v * k; memcpy(h + i, &f, 4); }   /* (h[i] ends at or before s[i + 1]: read before written) */
    }
    return 1;
}
/* the IRs of one sector copied to another, but for the one at place `skip`, and compared. 0 ok */
static int ir_copy(uint32_t from, uint32_t to, uint32_t skip)
{
    ir_hdr_t h;
    uint8_t b[64], c[64];
    for (uint32_t p = 0; p < IR_PER; p++) {
        const uint32_t f = from + p * IR_PLACE, t = to + p * IR_PLACE;
        if (ota_fread(f, &h, sizeof h)) return 2;
        if (p == skip || !ir_hdr_ok(&h)) continue;
        for (uint32_t o = 0; o < IR_BYTES; o += sizeof b)
            if (ota_fread(f + o, b, sizeof b) || fl_write(t + o, b, sizeof b) || ota_fread(t + o, c, sizeof c) || memcmp(b, c, sizeof b)) return 2;
    }
    return 0;
}
/* a journal there: its sector is made from the scratch sector's copies. At the start too: a rewrite the power cut. 0 ok, or nothing to do */
static int ir_replay(void)
{
    ir_jrn_t j;
    uint32_t k;
    if (ota_fread(IR_JRN_AT, &j, sizeof j)) return 2;
    if (j.magic != IR_JRN || j.sec >= IR_NSEC || j.nsec != ~j.sec) return 0;
    const uint32_t at = IR_SEC_AT(j.sec);
    if (fl_erase4k(at, &k) || ir_copy(IR_SCRATCH, at, IR_PER)) return 2;   /* (the journal stays: the next start tries again) */
    k = 0;
    return fl_write(IR_JRN_AT, (const uint8_t *)&k, sizeof k) ? 2 : 0;
}
/* slot s's place made blank, its neighbours kept (the audio held) */
static int ir_blank(uint32_t s)
{
    uint32_t w[16], k, c = s / IR_PER, dirty = 0, others = 0;
    if (ir_replay()) return 2;                   /* (one that failed: first of all) */
    for (uint32_t o = 0; o < IR_BYTES; o += sizeof w) {
        if (ota_fread(IR_SLOT_AT(s) + o, w, sizeof w)) return 2;
        for (uint32_t i = 0; i < 16u; i++) dirty |= ~w[i];
    }
    if (!dirty) return 0;
    for (uint32_t p = 0; p < IR_PER; p++) if (c * IR_PER + p != s) others |= ir_cache[c * IR_PER + p].ok;
    if (!others) return fl_erase4k(IR_SEC_AT(c), &k) ? 2 : 0;
    const ir_jrn_t j = {IR_JRN, c, ~c};
    if (fl_erase4k(IR_SCRATCH, &k) || ir_copy(IR_SEC_AT(c), IR_SCRATCH, s % IR_PER) || fl_write(IR_JRN_AT, (const uint8_t *)&j, sizeof j)) return 2;
    return ir_replay();
}
/* IR_ERASE: slot s emptied. 0 ok, 1 invalid, 2 flash */
static int ir_erase(uint32_t s)
{
    uint32_t m = 0;
    if (s >= PX_IR_N) return 1;
    ir_cache[s].ok = 0;
    st_audio_hold(1);
    int rc = ir_replay() || ota_fread(IR_SLOT_AT(s), &m, sizeof m) ? 2 : 0;
    if (!rc && m == IR_MAGIC) {
        m = 0;
        rc = fl_write(IR_SLOT_AT(s), (const uint8_t *)&m, sizeof m) || ota_fread(IR_SLOT_AT(s), &m, sizeof m) || m ? 2 : 0;
    }
    st_audio_hold(0);
    if (rc) ir_scan();                           /* (it may still be there) */
    return rc;
}
/* IR_WRITE: piece idx (NM_CHUNK bytes each) of slot s's samples; piece 0 makes the slot blank first. 0 ok, 1 invalid, 2 flash */
static int ir_write_piece(uint32_t s, uint32_t idx, const uint8_t *packed, uint32_t n)
{
    uint8_t b[NM_CHUNK];
    const uint32_t off = idx * NM_CHUNK;
    if (s >= PX_IR_N || off >= IR_SBYTES || (idx && ir_cache[s].ok)) return 1;   /* (an IR still there: nothing is written over it) */
    const uint32_t want = IR_SBYTES - off < NM_CHUNK ? IR_SBYTES - off : NM_CHUNK;
    if (nm_unpack7(packed, n, b, want) != want) return 1;
    ir_cache[s].ok = 0;
    st_audio_hold(1);
    int rc = idx ? 0 : ir_blank(s);
    if (!rc) rc = fl_write(IR_SLOT_AT(s) + IR_HDR + off, b, want) ? 2 : 0;
    st_audio_hold(0);
    if (rc) ir_scan();
    return rc;
}
/* IR_COMMIT: the samples in slot s read back and checked against the header, then the header written, its magic last. 0 ok, 1 invalid, 2 flash */
static int ir_commit(uint32_t s, const uint8_t *packed, uint32_t n)
{
    ir_hdr_t h, back;
    uint8_t b[128];
    uint32_t crc = 0;
    if (s >= PX_IR_N || ir_cache[s].ok) return 1;
    memset(&h, 0, sizeof h);
    if (nm_unpack7(packed, n, (uint8_t *)&h, IR_HDR_SENT) != IR_HDR_SENT || !ir_hdr_ok(&h)) return 1;
    const uint32_t base = IR_SLOT_AT(s);
    int rc = 0;
    st_audio_hold(1);
    for (uint32_t o = 0; !rc && o < IR_SBYTES; o += sizeof b) {
        if (ota_fread(base + IR_HDR + o, b, sizeof b)) rc = 2;
        else crc = ota_crc16(b, sizeof b, crc);
    }
    if (!rc && (uint16_t)crc != h.crc) rc = 1;
    if (!rc && (fl_write(base + 4u, (const uint8_t *)&h + 4, sizeof h - 4u) || fl_write(base, (const uint8_t *)&h, 4u) || ota_fread(base, &back, sizeof back) || memcmp(&back, &h, sizeof h))) rc = 2;
    st_audio_hold(0);
    ir_scan();
    return rc;
}
typedef char ir_read_check[IR_SBYTES % 128u ? -1 : 1];

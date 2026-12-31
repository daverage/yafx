/* SPDX-License-Identifier: GPL-3.0-only
 * YAFX: host test of the user's cabinet IRs in flash (firmware/px_irs.h) on a simulated NOR flash: three to a sector, removed without an erase, written
 * again beside their neighbours, a power cut at every step: a neighbour is never lost or changed.
 *   cc -O1 -Iengine tests/test_irs.c -o build/test_irs && build/test_irs */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "px_dsp.h"

static uint8_t nor[0x100000];
static int fails, ops, cut_at = -1, dead, erases, fail_erase;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)
static uint32_t ota_crc16(const uint8_t *p, uint32_t n, uint32_t c)
{
    while (n--) { c ^= (uint32_t)*p++ << 8; for (int i = 0; i < 8; i++) c = c & 0x8000u ? (c << 1) ^ 0x1021u : c << 1; c &= 0xFFFFu; }
    return c;
}
static int ota_fread(uint32_t off, void *p, uint32_t n) { memcpy(p, nor + off, n); return 0; }
static int ours(uint32_t off, uint32_t n) { return (off >= 0xE4000u && off + n <= 0xE8000u) || (off >= 0xEC000u && off + n <= 0xF0000u); }
static int fl_erase4k(uint32_t off, uint32_t *t)
{
    *t = 0;
    if (!ours(off, 0x1000) || (off & 0xFFF)) { printf("FAIL erase outside %x\n", off); fails++; return -1; }
    if (fail_erase && !--fail_erase) return -1;
    if (dead) return 0;
    if (cut_at >= 0 && ops++ >= cut_at) { dead = 1; for (uint32_t i = 0; i < 0x1000; i++) nor[off + i] |= (uint8_t)rand(); return 0; }   /* (half erased) */
    memset(nor + off, 0xFF, 0x1000); erases++;
    return 0;
}
static int fl_write(uint32_t off, const uint8_t *s, uint32_t n)
{
    if (!ours(off, n) || (off & 0xFFFu) + n > 0xF00u) { printf("FAIL write outside %x\n", off); fails++; return -1; }
    for (uint32_t i = 0; i < n; i++) {
        if (dead || (cut_at >= 0 && ops++ >= cut_at)) { dead = 1; return 0; }
        nor[off + i] &= s[i];
    }
    return 0;
}
static void st_audio_hold(int on) { (void)on; }
#include "../firmware/px_models.h"
#include "../firmware/px_irs.h"

static uint32_t pack(const uint8_t *d, uint32_t n, uint8_t *o)
{
    uint32_t w = 0;
    for (uint32_t i = 0; i < n; i += 7u) {
        const uint32_t h = w++; o[h] = 0;
        for (uint32_t k = 0; k < 7u && i + k < n; k++) { o[h] |= (uint8_t)((d[i + k] >> 7) << k); o[w++] = d[i + k] & 0x7Fu; }
    }
    return w;
}
static int16_t sample(int id, int i) { return (int16_t)((i * 7919 + id * 104729) * 31 % 32000); }
static int put(uint32_t s, int id)
{
    int16_t d[PX_IR_LEN]; uint8_t o[160]; ir_hdr_t h;
    for (int i = 0; i < PX_IR_LEN; i++) d[i] = sample(id, i);
    for (uint32_t i = 0; i * NM_CHUNK < IR_SBYTES; i++) {
        const uint32_t n = IR_SBYTES - i * NM_CHUNK < NM_CHUNK ? IR_SBYTES - i * NM_CHUNK : NM_CHUNK;
        const int rc = ir_write_piece(s, i, o, pack((const uint8_t *)d + i * NM_CHUNK, n, o));
        if (rc) return rc;
        if (dead) return 9;
    }
    memset(&h, 0, sizeof h); h.magic = IR_MAGIC; h.ver = 1; h.n = PX_IR_LEN; h.scale = 327.67f; snprintf(h.name, sizeof h.name, "IR %d", id);
    h.crc = (uint16_t)ota_crc16((const uint8_t *)d, IR_SBYTES, 0);
    return ir_commit(s, o, pack((const uint8_t *)&h, IR_HDR_SENT, o));
}
static int is(uint32_t s, int id)                      /* slot s holds that IR, whole (id -1: nothing) */
{
    char nm[12], want[12]; static float x[PX_IR_LEN];
    if (id < 0) return !px_ir_user((int)s, nm, 0);
    snprintf(want, sizeof want, "IR %d", id);
    if (!px_ir_user((int)s, nm, x) || strcmp(nm, want)) return 0;
    for (int i = 0; i < PX_IR_LEN; i++) if (x[i] < 0.01f * (float)sample(id, i) - 1e-3f || x[i] > 0.01f * (float)sample(id, i) + 1e-3f) return 0;
    return 1;
}
static void boot(void) { dead = 0; cut_at = -1; ops = 0; (void)ir_replay(); ir_scan(); }

int main(void)
{
    static uint8_t was[sizeof nor];
    memset(nor, 0xFF, sizeof nor);
    for (uint32_t i = 0xE5000u; i < 0xE5A00u; i++) nor[i] = (uint8_t)(i * 31u);   /* (what another firmware left there) */
    boot();
    for (uint32_t s = 0; s < PX_IR_N; s++) CHECK(put(s, (int)s) == 0, "slot %u written", s);
    CHECK(erases == 1, "one erase for all: the sector that was not blank (%d)", erases);
    boot();
    for (uint32_t s = 0; s < PX_IR_N; s++) CHECK(is(s, (int)s), "slot %u read", s);
    erases = 0;
    CHECK(ir_erase(4) == 0 && is(4, -1) && ir_erase(4) == 0 && !erases, "removed without an erase, twice is fine");
    boot(); CHECK(is(4, -1) && is(3, 3) && is(5, 5), "still gone after a start, the neighbours there");
    CHECK(put(4, 40) == 0 && is(4, 40) && is(3, 3) && is(5, 5) && erases == 2, "written again beside its neighbours (%d erases)", erases);
    CHECK(put(4, 41) == 0 && is(4, 41) && is(3, 3) && is(5, 5), "one there replaced");
    erases = 0; CHECK(!ir_erase(3) && !ir_erase(4) && !ir_erase(5) && put(4, 42) == 0 && erases == 1, "no neighbours: one erase, no copies");
    CHECK(ir_erase(PX_IR_N) == 1 && put(PX_IR_N, 1) == 1, "no such slot");
    CHECK(put(3, 3) == 0 && put(5, 5) == 0, "filled again");
    memcpy(was, nor, sizeof nor);
    /* an erase that fails: the first, the scratch sector's, then the slot's own sector's: nothing is lost, and the next write finishes it */
    for (int k = 1; k <= 2; k++) {
        memcpy(nor, was, sizeof nor); boot(); fail_erase = k;
        CHECK(put(4, 50) == 2 && !fail_erase, "failed erase %d reported", k);
        CHECK(put(4, 50) == 0 && is(4, 50) && is(3, 3) && is(5, 5), "then written, the neighbours there (%d)", k);
        boot(); CHECK(is(4, 50) && is(3, 3) && is(5, 5), "and after a start (%d)", k);
    }
    /* a power cut at every step of replacing slot 4, and one more in the repair */
    memcpy(nor, was, sizeof nor); boot(); cut_at = 1 << 30; CHECK(put(4, 60) == 0, "counted"); const int all = ops;
    int bad = 0, old = 0, gone = 0;
    for (int c = 0; c < all; c++) {
        memcpy(nor, was, sizeof nor); boot(); cut_at = c; (void)put(4, 60);
        dead = 0; ops = 0; cut_at = c * 7 % 2400; (void)ir_replay();
        boot();
        const int o = is(4, 42), g = is(4, -1);
        old += o; gone += g;
        if (!is(3, 3) || !is(5, 5) || !is(0, 0) || !is(6, 6) || !(o || g)) { if (!bad++) printf("  first at step %d: %d %d %d %d\n", c, is(3, 3), is(5, 5), o, g); }
        if (c % 97 == 0) { if (put(4, 61) || !is(4, 61) || !is(3, 3) || !is(5, 5)) bad++; boot(); if (!is(4, 61) || !is(3, 3) || !is(5, 5)) bad++; }
    }
    CHECK(!bad, "a power cut: %d of %d steps lost something", bad, all);
    /* and of removing one */
    for (int c = 0; c <= 4; c++) { memcpy(nor, was, sizeof nor); boot(); cut_at = c; (void)ir_erase(4); boot(); CHECK(is(3, 3) && is(5, 5) && (is(4, 42) || is(4, -1)), "removing, cut at %d", c); }
    for (uint32_t c = 0; c < IR_NSEC; c++) for (uint32_t i = 0xF00; i < 0x1000; i++) if (nor[IR_SEC_AT(c) + i] != 0xFF) { CHECK(0, "the end of sector %u is not erased", c); break; }
    printf("test_irs: %s (a power cut at each of %d steps: the old one still there after %d, the slot empty after %d)\n", fails ? "FAILED" : "ok", all, old, gone);
    return fails != 0;
}

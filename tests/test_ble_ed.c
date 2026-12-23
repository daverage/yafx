/* SPDX-License-Identifier: GPL-3.0-only
 * YAFX — firmware/px_ble_ed.h on the host: the editor's SysEx collected from event packets (only 7D 4F 50 frames kept), replies queued whole
 * or dropped whole, nothing half-sent after a disconnect.
 *   cc -O1 -Wall tests/test_ble_ed.c -o build/test_ble_ed */
#include <stdio.h>
#include <string.h>
#include "../third_party/optimist_ble/firmware/src/ble/ble_midi.c"
static uint8_t bed_conn = 1;
static uint32_t now_ms;
#define BED_NOW() (now_ms++)
#include "../firmware/px_ble_ed.h"

static int fails;
#define CHECK(c, what) do { int ok_ = !!(c); printf("%-72s %s\n", what, ok_ ? "ok" : "FAIL"); if (!ok_) fails++; } while (0)

static void feed(const uint8_t *m, uint32_t n)       /* a whole message in as event packets, as usb.c / the stack would cut it */
{
    for (uint32_t i = 0; i < n; ) {
        uint32_t k = n - i >= 3u ? 3u : n - i;
        uint32_t cin = k == 3u && i + 3u < n ? 4u : k == 3u ? 7u : 4u + k;
        bed_in(cin | (uint32_t)m[i] << 8 | (k > 1u ? (uint32_t)m[i + 1] << 16 : 0u) | (k > 2u ? (uint32_t)m[i + 2] << 24 : 0u));
        i += k;
    }
}
struct cap { uint8_t *o; uint32_t *l; };
static void snk(void *ctx, uint32_t p, uint16_t ts)
{
    static const uint8_t cnt[4] = {3, 1, 2, 3};
    struct cap *k = ctx;
    (void)ts;
    for (uint32_t i = 0; i < cnt[(p & 15u) - 4u]; i++) k->o[(*k->l)++] = (uint8_t)(p >> (8 + 8 * i));
}
static uint32_t drain(uint8_t *out)                  /* the ring through the stack's BLE-MIDI encoder, then back through its decoder: the bytes sent */
{
    struct ble_midi_enc e; uint8_t buf[64]; uint32_t pkt, t, len = 0;
    struct ble_midi_dec d; ble_midi_dec_reset(&d);
    struct cap c = { out, &len };
    ble_midi_enc_begin(&e, buf, 20);
    for (;;) {
        while (bed_peek(&pkt, &t)) {
            if (!ble_midi_enc_add(&e, pkt, t)) break;
            bed_pop();
        }
        uint16_t n = ble_midi_enc_len(&e);
        if (!n) break;
        ble_midi_dec(&d, buf, n, snk, &c);
        ble_midi_enc_begin(&e, buf, 20);
    }
    return len;
}

int main(void)
{
    const uint8_t *p; uint32_t n;
    uint8_t ed[] = { 0xF0, 0x7D, 0x4F, 0x50, 0x01, 0x02, 0xF7 };
    uint8_t ota[] = { 0xF0, 0x22, 0x24, 0x35, 0x7F, 0xF7 };
    uint8_t other[] = { 0xF0, 0x7D, 0x4F, 0x51, 0x00, 0xF7 };
    feed(ota, sizeof ota);
    CHECK(!bed_get(&p, &n), "the update loader's frame is dropped");
    feed(other, sizeof other);
    CHECK(!bed_get(&p, &n), "a frame with another header is dropped");
    feed(ed, sizeof ed);
    CHECK(bed_get(&p, &n) && n == 5 && p[0] == 0x7D && p[4] == 0x02, "an editor frame is kept without F0 / F7");
    feed(ota, sizeof ota);                          /* arrives while the last is unread: not collected, the editor frame stays */
    CHECK(bed_get(&p, &n) && n == 5 && p[3] == 0x01, "a frame waiting is not overwritten");
    bed_done();
    CHECK(!bed_get(&p, &n), "done frees it");
    { uint8_t big[700]; memset(big, 0x11, sizeof big); big[0] = 0xF0; big[1] = 0x7D; big[2] = 0x4F; big[3] = 0x50; big[699] = 0xF7;
      feed(big, sizeof big); CHECK(!bed_get(&p, &n), "a frame over 640 octets is dropped, not cut"); }
    feed(ed, sizeof ed); CHECK(bed_get(&p, &n), "the next frame is taken again"); bed_done();

    static uint8_t out[8192]; uint8_t msg[300];
    msg[0] = 0xF0; for (int i = 1; i < 299; i++) msg[i] = (uint8_t)(i & 0x7F); msg[299] = 0xF7;
    CHECK(bed_send(msg, 300) == 0, "a reply is queued");
    uint32_t got = drain(out);
    CHECK(got == 300 && !memcmp(out, msg, 300), "queued reply comes out of the BLE-MIDI codec byte for byte");
    int sent = 0; while (bed_send(msg, 300) == 0) sent++;
    CHECK(sent > 5 && bed_drop == 1, "a full ring drops the whole next reply and counts it");
    got = drain(out);
    CHECK(got == (uint32_t)sent * 300u, "everything queued before it is intact");
    bed_conn = 0; CHECK(bed_send(msg, 300) == -1, "no central: not queued"); bed_conn = 1;
    bed_send(msg, 300); bed_reset(); CHECK(drain(out) == 0, "a disconnect leaves nothing half-sent");
    printf(fails ? "FAILED\n" : "all ok\n");
    return fails != 0;
}

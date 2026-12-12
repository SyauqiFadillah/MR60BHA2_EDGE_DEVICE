// mr60_frame.c - lihat mr60_frame.h
#include "mr60_frame.h"

#include <string.h>

#define SOF 0x01
#define HDR 8
#define MAX_PAYLOAD 2048
#define TILE_BYTES 1024
#define TYPE_TILE_A 0x0A32
#define TYPE_TILE_C 0x0A34
#define ACC_SIZE 4096

const uint8_t MR60_CMD_VER[8] = {0x01, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFE};
const uint8_t MR60_CMD_ON[8] = {0x01, 0x00, 0x00, 0x00, 0x00, 0x0A, 0x14, 0xE0};
const uint8_t MR60_CMD_OFF[8] = {0x01, 0x00, 0x00, 0x00, 0x00, 0x0A, 0x15, 0xE1};

static mr60_pair_fn g_cb;
static uint8_t g_acc[ACC_SIZE];
static int g_len;
static mr60_stats g_st;
static rt_pair g_pa;                 // tile A yang menunggu pasangan C
static int g_have_a;
static uint16_t g_id_a;

static uint8_t cksum(const uint8_t *p, int n) {
    uint8_t x = 0;
    for (int i = 0; i < n; i++) x ^= p[i];
    return (uint8_t)~x;
}

static void col0(const uint8_t *pl, int16_t out[RT_ROWS][2]) {   // kolom 0 baris r ada di byte 128 r
    for (int r = 0; r < RT_ROWS; r++) {
        const uint8_t *q = pl + 128 * r;
        out[r][0] = (int16_t)(q[0] | (q[1] << 8));
        out[r][1] = (int16_t)(q[2] | (q[3] << 8));
    }
}

static void handle(uint16_t id, uint16_t type, const uint8_t *pl, int len, double t) {
    if ((type != TYPE_TILE_A && type != TYPE_TILE_C) || len != TILE_BYTES) return;
    g_st.tiles++;
    if (type == TYPE_TILE_A) {
        if (g_have_a) g_st.pair_drop++;
        g_pa.t = t;
        col0(pl, g_pa.a);
        g_id_a = id;
        g_have_a = 1;
        return;
    }
    // C harus tepat sesudah A (id berurutan) dan < 0,2 s, seperti studylib.load_tiles
    if (g_have_a && (uint16_t)(id - g_id_a) == 1 && t - g_pa.t < 0.2) {
        col0(pl, g_pa.c);
        g_st.pairs++;
        if (g_cb) g_cb(&g_pa);
    } else g_st.pair_drop++;
    g_have_a = 0;
}

void mr60_init(mr60_pair_fn on_pair) {
    g_cb = on_pair;
    g_len = 0;
    g_have_a = 0;
    memset(&g_st, 0, sizeof g_st);
}

void mr60_feed(const uint8_t *buf, int n, double t) {
    g_st.bytes += (uint32_t)n;
    while (n > 0) {
        int k = ACC_SIZE - g_len;
        if (k > n) k = n;
        memcpy(g_acc + g_len, buf, (size_t)k);
        g_len += k;
        buf += k;
        n -= k;
        int pos = 0;
        while (g_len - pos >= HDR) {
            const uint8_t *h = g_acc + pos;
            if (h[0] != SOF || h[7] != cksum(h, HDR - 1)) { pos++; continue; }
            uint16_t id = (uint16_t)(h[1] << 8 | h[2]), len = (uint16_t)(h[3] << 8 | h[4]), type = (uint16_t)(h[5] << 8 | h[6]);
            if (len > MAX_PAYLOAD) { pos++; continue; }
            int fs = HDR + len + 1;
            if (g_len - pos < fs) break;
            if (h[HDR + len] == cksum(h + HDR, len)) {
                g_st.frames_ok++;
                handle(id, type, h + HDR, len, t);
                pos += fs;
            } else {
                g_st.cksum_err++;
                pos++;
            }
        }
        if (pos == 0 && g_len == ACC_SIZE) pos = 1;        // buffer penuh tanpa frame valid: geser
        memmove(g_acc, g_acc + pos, (size_t)(g_len - pos));
        g_len -= pos;
    }
}

mr60_stats mr60_get_stats(void) { return g_st; }

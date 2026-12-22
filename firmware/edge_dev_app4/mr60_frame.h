// mr60_frame: parser frame UART MR60BHA2 dan pemasang tile collection mode A (0A32) + C (0A34) menjadi rt_pair.
// Format frame (sama dengan radar-h10-study/firmware/esp32/src/main.c):
//   SOF 0x01 | id (2 B, BE) | len (2 B, BE) | type (2 B, BE) | ~XOR(byte 0..6) | payload (len B) | ~XOR(payload)
// Tile: payload 1.024 B = 8 baris (jarak 8..15) x 32 kolom Doppler x (re, im) int16 little-endian. Dipakai kolom 0.
#pragma once
#include <stdint.h>

#include "rtrack.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t frames_ok, cksum_err, tiles, pairs, pair_drop, bytes;
} mr60_stats;

// Callback: satu pasang lengkap (t = detik dari jam ESP32).
typedef void (*mr60_pair_fn)(const rt_pair *p);

void mr60_init(mr60_pair_fn on_pair);
// Masukkan byte dari UART; t_s = waktu kedatangan (s). Frame lengkap diproses langsung.
void mr60_feed(const uint8_t *buf, int n, double t_s);
mr60_stats mr60_get_stats(void);

// Frame perintah ke radar (allowlist, sama dengan firmware studi)
extern const uint8_t MR60_CMD_ON[8];    // nyalakan collection mode (flag di RAM radar, kirim tiap boot)
extern const uint8_t MR60_CMD_OFF[8];
extern const uint8_t MR60_CMD_VER[8];

#ifdef __cplusplus
}
#endif

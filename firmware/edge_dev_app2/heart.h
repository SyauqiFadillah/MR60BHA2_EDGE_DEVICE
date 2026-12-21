// Dibuat oleh host/gen_heart.py. Sprite jantung berdetak untuk kartu HR (ui.c).
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
#define HEART_W 84
#define HEART_H 84
#define HEART_X 214          // posisi layar; dither terkunci ke posisi ini, ubah lewat gen_heart.py
#define HEART_Y 70
#define HEART_LEVELS 8      // frame 0..LEVELS-1: diam -> puncak detak
#define HEART_IDLE 8        // jantung redup tanpa halo (HR belum ada)
#define HEART_FRAMES 9
extern const uint16_t heart_frames[HEART_FRAMES][HEART_W * HEART_H];
#ifdef __cplusplus
}
#endif

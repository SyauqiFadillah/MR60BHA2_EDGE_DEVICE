// rtrack: HR track real-time radar MR60BHA2 (collection mode) - port C dari simulasi V2
// (radar-h10-study/rancangan_stres/scripts/uji_realtime_hr.py, fungsi hitung, bagian "V2").
//
// Alur per update (tiap 0,5 s):
//   buffer 60 s pasang tile A/C (16 sel kolom 0) -> fase per sel (rata-rata buffer dibuang, atan2, unwrap,
//   interpolasi ke grid 14,1 Hz) -> buang napas (least squares harmonik fase napas, window 12 s) -> band-pass
//   jantung 0,8-3,5 Hz -> PCA (komponen utama 1) = sinyal y -> spektrum 24 s terakhir (Hann, FFT 4096,
//   whitening median 1 Hz, + harmonik ke-2) -> satu langkah Viterbi maju (tanpa backtrack) -> HR.
//
// Kode C murni (tanpa ESP-IDF) supaya bisa diuji di laptop dengan replay rekaman (host/replay.c).
// RT_REAL = double untuk validasi bit-demi-bit terhadap Python; float untuk ESP32-C6 (tanpa FPU, soft-float).
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef RT_EXACT_PATH
#define RT_EXACT_PATH 0       // 1 = ikut kompilasi jalur numerik persis Python (validasi di laptop); firmware: 0
#endif
#ifndef RT_USE_DOUBLE
#define RT_USE_DOUBLE 0
#endif
#if RT_USE_DOUBLE
typedef double rt_real;
#else
typedef float rt_real;
#endif

#define RT_FS 14.1            // grid fase (Hz) = studylib.COLLECTION_FS
#define RT_ROWS 8             // baris jarak 8..15
#define RT_NSIG 16            // 8 baris x 2 kanal
#define RT_BUF_S 60.0         // buffer front-end (s)
#define RT_HOP_S 0.5          // langkah update (s)
#define RT_PAIR_CAP 900       // kapasitas ring pasang (>= 60 s x 14,2 pasang/s)
#define RT_NMAX 900           // panjang grid maksimum dalam buffer 60 s (14,1 x 60 = 846)
#define RT_WIN_N 338          // int(24 x 14,1): window spektrum
#define RT_NFFT 4096          // FFT spektrum (zero-padding, seperti RH.track_hr)
#define RT_K0 291             // bin pertama band tracker (f >= 1,0 Hz)
#define RT_NBIN 581           // bin 1,0-3,0 Hz (60-180 bpm), jarak 0,2065 bpm
#define RT_MED_W 291          // whitening: median bergerak 1 Hz

typedef struct {
    double t;                 // waktu pasang (s), monoton naik
    int16_t a[RT_ROWS][2];    // kanal A (0A32), baris 8..15, kolom 0: re, im
    int16_t c[RT_ROWS][2];    // kanal C (0A34)
} rt_pair;

typedef struct {
    int fe_every;             // front-end dihitung ulang tiap n langkah (1 = persis V2; >1 = hemat CPU, lihat README)
    int resp;                 // pembuangan napas: 0 = least squares harmonik persis V2, 1 = tanpa (hanya band-pass)
    int fast;                 // 0 = numerik persis Python (validasi); 1 = jalur cepat device (CORDIC atan2,
                              //     FFT radix-2 real, PCA power iteration, Viterbi distance transform)
} rt_config;

#define RT_CONFIG_DEVICE {1, 1, 1}   // firmware: front-end tiap 0,5 s, tanpa LS napas, fixed-point (README)

typedef struct {
    double tnow;              // waktu update (s)
    float hr;                 // bpm, NaN bila buffer belum cukup
    int bin;                  // indeks bin Viterbi (0..RT_NBIN-1), -1 bila belum ada
} rt_out;

// Profiling per tahap: di ESP32 menghitung siklus CPU per tahap (array didefinisikan di edge-dev-app.ino);
// di laptop/ISS boleh didefinisikan lewat -include.
enum { RT_ST_PHASE, RT_ST_RESP, RT_ST_CARD, RT_ST_PCA, RT_ST_SPEC, RT_ST_VIT, RT_ST_N };
#if defined(ESP_PLATFORM) && !defined(RT_PROF_BEGIN)
#include "esp_cpu.h"
extern uint32_t rt_prof_cyc[RT_ST_N], rt_prof_t0[RT_ST_N];
#define RT_PROF_BEGIN(st) (rt_prof_t0[st] = (uint32_t)esp_cpu_get_cycle_count())
#define RT_PROF_END(st) (rt_prof_cyc[st] += (uint32_t)esp_cpu_get_cycle_count() - rt_prof_t0[st])
#endif
#ifndef RT_PROF_BEGIN
#define RT_PROF_BEGIN(st)
#define RT_PROF_END(st)
#endif

void rt_init(const rt_config *cfg);
// Masukkan satu pasang. Update yang jatuh tempo (tnow < t pasang ini) dijalankan lebih dulu dan ditulis ke out
// (maks max_out). Kembalian: jumlah update yang ditulis.
int rt_push(const rt_pair *p, rt_out *out, int max_out);
// Ukuran memori statis modul ini (byte), untuk laporan.
uint32_t rt_static_bytes(void);

#ifdef __cplusplus
}
#endif

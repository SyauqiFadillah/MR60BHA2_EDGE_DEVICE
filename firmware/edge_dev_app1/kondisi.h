// kondisi: klasifikasi tugas vs pemulihan dari HR track real-time (aturan device, skripsi radar-h10-study).
//   IBI = 60000 / HR tiap langkah 0,5 s. Window 60 s, keluaran tiap 30 s.
//   Baseline: rata-rata IBI window 60 s yang mulai 10, 40, ..., 220 s setelah baseline dimulai (8 window, 5 menit).
//   Label: TUGAS bila IBI window - IBI baseline < -11,9 ms (regresi logistik 1 fitur, model final P01-P10),
//          selain itu PEMULIHAN; tidak ada label bila window punya < 50 nilai HR.
// Sumber angka: radar-h10-study/rancangan_stres/assets/realtime_semua_algoritma.json -> final -> "V0 60 s Δ".
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define KD_AMBANG_MS (-11.909195f)  // ambang ΔIBI (ms)
#define KD_WIN_S 60.0
#define KD_STEP_S 30.0
#define KD_SETTLE_S 10.0
#define KD_MIN_N 50
#define KD_RING 512                // nilai IBI tersimpan (256 s pada 2 Hz)

typedef enum { KD_ISI_BUFFER = 0, KD_PEMANASAN, KD_BASELINE, KD_MONITOR } kd_fase;
typedef enum { KD_LABEL_NONE = -1, KD_PEMULIHAN = 0, KD_TUGAS = 1 } kd_label;

typedef struct {
    double pemanasan_s;            // lama pemanasan sebelum baseline (protokol C8M: 180 s)
    double baseline_s;             // lama baseline (300 s)
} kd_config;

typedef struct {
    kd_fase fase;
    double t;                      // waktu terakhir (s sejak pasang pertama)
    double fase_mulai, fase_lama;  // untuk hitung mundur di layar
    float hr;                      // HR terakhir (bpm, NaN bila belum ada)
    float ibi_live;                // rata-rata IBI 60 s terakhir (ms, NaN bila < 50 nilai)
    float ibi_base;                // IBI baseline (ms, NaN sebelum selesai)
    int n_base;                    // window baseline valid
    kd_label label;                // keputusan terakhir
    float label_delta;             // ΔIBI keputusan terakhir (ms)
    double label_t;                // waktu keputusan terakhir
    double label_next;             // waktu keputusan berikutnya
    uint32_t n_label;              // jumlah keputusan sejak monitoring
} kd_status;

void kd_init(const kd_config *cfg);
// Masukkan satu keluaran HR track (tnow, hr). Kembalian 1 bila ada keputusan label baru.
int kd_push(double tnow, float hr);
const kd_status *kd_get(void);
// Ulangi baseline mulai waktu t (tombol / perintah serial).
void kd_restart_baseline(double t);

#ifdef __cplusplus
}
#endif

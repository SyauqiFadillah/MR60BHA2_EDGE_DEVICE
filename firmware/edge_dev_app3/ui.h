// ui: tampilan 320x480 potret (ST7796 4", dipasang berdiri di enclosure) untuk HR radar dan kondisi.
// Digambar per area yang berubah (dirty) dan per band 320x15 piksel; tidak ada framebuffer penuh.
// Kode C murni: firmware (st7796.c) dan simulator laptop (host/sim.c) memakai file ini apa adanya.
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define UI_W 320
#define UI_H 480
#define UI_BAND_H 15                     // tinggi band render (buffer 320 x 15 x 2 B = 9,4 KB)

// Tahan penggambaran (state grafik/jantung tetap diperbarui). 1 = menu sedang tampil.
void ui_suspend(int s);

// Kirim satu persegi piksel (urutan kabel RGB565, baris demi baris) ke layar. Harus selesai sebelum kembali,
// atau setidaknya sebelum buffer dipakai ulang (firmware: tunggu DMA).
typedef void (*ui_flush_fn)(int x, int y, int w, int h, const uint16_t *px);

typedef struct {
    int fase;                // kd_fase: 0 isi buffer, 1 pemanasan, 2 baseline, 3 monitoring
    double t;                // detik sejak pasang radar pertama
    double fase_sisa;        // detik tersisa fase pemanasan/baseline/isi buffer (< 0 bila tidak ada)
    double fase_lama;        // lama fase (s) untuk progress
    float hr;                // bpm terakhir (NaN bila belum ada)
    float ibi_live;          // rata-rata IBI 60 s terakhir (ms, NaN)
    float tren_live;         // tren IBI 60 s terakhir (ms/menit, NaN)
    float skor_live;         // skor = ΔIBI + bobot x tren, 60 s terakhir (ms, NaN)
    float ibi_base;          // IBI baseline (ms, NaN)
    int n_base;              // window baseline terkumpul (dari 8)
    int label;               // -1 belum ada, 0 pemulihan, 1 tugas
    float label_delta;       // ΔIBI keputusan terakhir (ms)
    double label_next;       // detik menuju keputusan berikutnya (< 0 bila tidak ada)
    float batas_ms;          // batas skor (ms): skor < batas = TUGAS
    float pairs_per_s;       // laju pasang tile radar
    float loss_pct;          // % frame hilang / checksum salah
    float cpu_pct;           // beban CPU (%)
    int heap_kb;             // SRAM bebas (KB)
    int radar_ok;            // 0 = tidak ada data radar > 2 s
} ui_data;

typedef struct {
    uint32_t flushes;        // jumlah persegi yang dikirim
    uint32_t pixels;         // jumlah piksel yang dikirim
    uint32_t rects;          // jumlah area dirty yang dirender
} ui_stats;

void ui_init(ui_flush_fn flush);
// Gambar ulang seluruh layar (sekali di awal).
void ui_full_redraw(const ui_data *d);
// Perbarui area yang teks/nilainya berubah. Panggil tiap 0,5-1 s.
void ui_update(const ui_data *d);
// Tambah satu titik HR ke grafik sweep (tiap update HR track, 0,5 s).
void ui_chart_point(float hr, int label, float ibi_base_ms);
// Ikon jantung berdetak: panggil tiap UI_HEART_MS (40 ms) dengan waktu sekarang (s) dan HR (NaN = belum ada / radar
// putus -> jantung redup diam). Laju detak = HR; bukan detak per beat yang sebenarnya (HR track tertunda ±16 s).
void ui_heart(double t, float hr);
// Statistik kiriman sejak panggilan terakhir (lalu direset).
ui_stats ui_take_stats(void);

#ifdef __cplusplus
}
#endif

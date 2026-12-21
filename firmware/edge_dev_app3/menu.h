// menu: menu navigasi 2 tombol (kiri/kanan). Digambar per band 320x15 seperti ui.c.
#pragma once
#include <stdint.h>

#include "ui.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { MEV_L = 1, MEV_R = 2, MEV_L_LONG = 3, MEV_R_LONG = 4 };

typedef enum {
    MA_NONE = 0,
    MA_START,         // mulai sesi baru (menu ditutup)
    MA_RESUME,        // kembali ke layar Monitor (menu ditutup)
    MA_BASELINE,      // ulangi baseline (menu ditutup)
    MA_STOP,          // hentikan sesi (menu tetap terbuka, mode belum membaca)
    MA_SLEEP,         // layar mati sekarang (menu tetap terbuka di belakang)
    MA_SETTINGS       // pengaturan berubah (simpan + terapkan)
} menu_action;

typedef struct {
    int bright;       // 10..100 (%)
    int sound;        // 0/1
    int long_ms;      // 500 / 700 / 1000
    int demo;         // 0/1 (tidak disimpan)
    int sleep_s;      // 0 = nonaktif; 30 / 60 / 120 / 300 detik
} menu_settings;

#define MENU_HIST_N 40
typedef struct { float t; float skor; int8_t label; } menu_hist_item;   // skor = ΔIBI + bobot x tren (ms)
typedef struct { int n; menu_hist_item it[MENU_HIST_N]; } menu_hist;   // it[0] tertua

typedef struct {
    const ui_data *d;
    const menu_hist *h;
    uint32_t uptime_s;
    float dsp_avg_ms, dsp_max_ms;
} menu_ctx;                       // hanya berlaku selama pemanggilan

void menu_init(ui_flush_fn flush, menu_settings *s);
int menu_active(void);
void menu_open(const menu_ctx *c, int running);   // running: 0 = menu awal, 1 = menu sesi
int menu_event(int ev, const menu_ctx *c);        // kembalian: menu_action
void menu_tick(const menu_ctx *c);                // panggil tiap ~250 ms (refresh layar Status)
void menu_redraw(const menu_ctx *c);              // gambar ulang menu apa adanya (setelah layar bangun)
#ifdef __cplusplus
}
#endif
// Program uji ISS untuk renderer UI: hitung instruksi CPU per jenis update (DMA SPI tidak dihitung: flush kosong).
#include <math.h>
#include <string.h>
#include "../../ui.h"
#define RT_MARK(v) (*(volatile unsigned int *)0x30000000u = (unsigned int)(v))
static void flush(int x, int y, int w, int h, const unsigned short *px) { (void)x; (void)y; (void)w; (void)h; (void)px; }
int main(void) {
    ui_init(flush);
    ui_data d; memset(&d, 0, sizeof d);
    d.fase = 3; d.t = 900; d.hr = 98; d.ibi_live = 612; d.ibi_base = 690; d.n_base = 8; d.label = 1; d.label_delta = -78;
    d.label_next = 12; d.batas_ms = -15.3f; d.tren_live = -20; d.skor_live = -79.2f; d.pairs_per_s = 14.1f; d.cpu_pct = 30; d.heap_kb = 115; d.radar_ok = 1;
    RT_MARK(0x100); ui_full_redraw(&d); RT_MARK(0x200);                     // tahap 0: gambar penuh
    for (int i = 0; i < 40; i++) {                                           // 40 update 0,5 s tipikal monitoring
        d.t += 0.5; d.hr = 95 + (i % 7); d.ibi_live = 600 + (i % 5); d.label_next = 30 - (i % 60) * 0.5;
        RT_MARK(0x101); ui_chart_point(d.hr, 1, 690); RT_MARK(0x201);         // tahap 1: kolom grafik
        RT_MARK(0x102); ui_update(&d); RT_MARK(0x202);                       // tahap 2: area teks yang berubah
    }
    d.label = 0; d.label_delta = 5; d.tren_live = 10; d.skor_live = 5.6f;
    RT_MARK(0x103); ui_update(&d); RT_MARK(0x203);                           // tahap 3: label berganti
    double th = 0;
    ui_take_stats();
    for (int i = 0; i < 250; i++) {                                          // tahap 4: 10 s ikon jantung, 98 bpm
        th += 0.04;
        RT_MARK(0x104); ui_heart(th, 98); RT_MARK(0x204);
    }
    ui_stats s = ui_take_stats();
    for (unsigned k = 0; k < s.rects; k++) { RT_MARK(0x105); RT_MARK(0x205); }   // "panggilan" tahap 5 = frame terkirim
    return 0;
}

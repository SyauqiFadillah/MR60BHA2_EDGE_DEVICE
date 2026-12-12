// shot.c - tangkapan layar headless (tanpa tkinter) dari modul C firmware yang sama dengan simulator viewer.py:
// ui.c (layar Monitor) + menu.c (Menu, Status sistem, Hasil sesi), digerakkan HR asli satu sesi (esp32_hr.csv).
// Pemakaian: shot <esp32_hr.csv> <t_monitor_s> <folder_out>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../kondisi.h"
#include "../menu.h"
#include "../ui.h"

static uint16_t g_gram[UI_H][UI_W];
static void flush(int x, int y, int w, int h, const uint16_t *px) {
    for (int r = 0; r < h; r++) memcpy(&g_gram[y + r][x], px + r * w, (size_t)w * 2);
}

static void dump(const char *dir, const char *name) {
    char p[512];
    snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    FILE *f = fopen(p, "wb");
    fprintf(f, "P6\n%d %d\n255\n", UI_W, UI_H);
    for (int y = 0; y < UI_H; y++)
        for (int x = 0; x < UI_W; x++) {
            uint16_t v = g_gram[y][x];
            v = (uint16_t)((v >> 8) | (v << 8));
            uint8_t r = (uint8_t)(((v >> 11) & 31) << 3), g = (uint8_t)(((v >> 5) & 63) << 2), b = (uint8_t)((v & 31) << 3);
            r |= r >> 5; g |= g >> 6; b |= b >> 5;
            fputc(r, f); fputc(g, f); fputc(b, f);
        }
    fclose(f);
    printf("tulis %s\n", p);
}

static menu_hist g_hist;
static double g_t;
static float g_hr = NAN;

static ui_data make_data(int running) {
    const kd_status *k = kd_get();
    ui_data d;
    memset(&d, 0, sizeof d);
    d.fase = k->fase;
    d.t = g_t;
    if (k->fase == KD_ISI_BUFFER) { d.fase_sisa = 60.0 - g_t; d.fase_lama = 60.0; }
    else if (k->fase == KD_PEMANASAN || k->fase == KD_BASELINE) {
        d.fase_sisa = k->fase_mulai + k->fase_lama - g_t;
        d.fase_lama = k->fase_lama;
    } else d.fase_sisa = -1;
    d.hr = g_hr;
    d.ibi_live = k->ibi_live;
    d.ibi_base = k->ibi_base;
    d.n_base = k->n_base;
    d.label = k->label;
    d.label_delta = k->label_delta;
    d.label_next = k->fase == KD_MONITOR ? k->label_next - g_t : -1;
    d.ambang_ms = KD_AMBANG_MS;
    d.pairs_per_s = 14.2f;       // rata-rata S01-S06 (Tabel 5.1)
    d.loss_pct = 0;
    d.cpu_pct = 81;              // rata-rata S01-S06 (Tabel 5.1)
    d.heap_kb = 172;             // rata-rata S01-S06 (Tabel 5.1)
    d.radar_ok = running;
    return d;
}

static menu_ctx make_ctx(const ui_data *d) {
    menu_ctx c;
    c.d = d;
    c.h = &g_hist;
    c.uptime_s = (uint32_t)(g_t + 42);   // boot ±42 s sebelum sesi dimulai
    c.dsp_avg_ms = 352.0f;               // Tabel 5.1
    c.dsp_max_ms = 366.2f;
    return c;
}

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "shot <hr.csv> <t_monitor> <out>\n"); return 1; }
    double t_shot = atof(argv[2]);
    const char *out = argv[3];
    FILE *f = fopen(argv[1], "r");
    if (!f) return 2;
    static double T[8000]; static float H[8000];
    int n = 0;
    char line[256];
    fgets(line, sizeof line, f);
    while (fgets(line, sizeof line, f) && n < 8000) {
        double ht, te, hr;
        if (sscanf(line, "%lf,%lf,%lf", &ht, &te, &hr) == 3) { T[n] = te; H[n] = (float)hr; n++; }
    }
    fclose(f);

    static menu_settings set = {100, 1, 700, 0, 120};
    ui_init(flush);
    menu_init(flush, &set);
    kd_config kc = {180.0, 300.0};
    kd_init(&kc);
    g_t = 0;
    ui_data d = make_data(1);
    ui_full_redraw(&d);
    double next_heart = 0;
    int shot_done = 0;
    for (int i = 0; i < n; i++) {
        g_t = T[i];
        if (!shot_done) while (next_heart <= g_t) { ui_heart(next_heart, g_hr); next_heart += 0.040; }
        g_hr = H[i];
        if (kd_push(g_t, g_hr)) {
            const kd_status *k = kd_get();
            menu_hist_item hi = {(float)k->label_t, k->label_delta, (int8_t)k->label};
            if (g_hist.n == MENU_HIST_N) { memmove(&g_hist.it[0], &g_hist.it[1], sizeof(menu_hist_item) * (MENU_HIST_N - 1)); g_hist.n--; }
            g_hist.it[g_hist.n++] = hi;
        }
        const kd_status *k = kd_get();
        if (isfinite(g_hr)) ui_chart_point(g_hr, k->fase == KD_MONITOR ? k->label : -1, k->ibi_base);
        d = make_data(1);
        ui_update(&d);
        if (!shot_done && g_t >= t_shot) {
            // jantung pada fase "mengembang" agar ikon terlihat penuh
            ui_heart(g_t + 0.02, g_hr);
            dump(out, "monitor");
            // Menu sesi -> Status sistem
            ui_suspend(1);
            menu_ctx mc = make_ctx(&d);
            menu_open(&mc, 1);
            dump(out, "menu_sesi");
            menu_event(MEV_R, &mc); menu_event(MEV_R, &mc); menu_event(MEV_R_LONG, &mc);
            dump(out, "status");
            menu_event(MEV_L_LONG, &mc);          // kembali ke daftar
            menu_event(MEV_L_LONG, &mc);          // Lanjutkan -> Monitor
            ui_suspend(0);
            ui_full_redraw(&d);
            shot_done = 1;
        }
    }
    // akhir sesi: Hentikan sesi (konfirmasi dua kali) -> Menu awal -> Hasil sesi terakhir
    ui_suspend(1);
    menu_ctx mc = make_ctx(&d);
    menu_open(&mc, 1);
    for (int i = 0; i < 5; i++) menu_event(MEV_R, &mc);   // ke "Hentikan sesi"
    menu_event(MEV_R_LONG, &mc);
    int a = menu_event(MEV_R_LONG, &mc);
    printf("aksi hentikan = %d\n", a);
    d = make_data(0);
    mc = make_ctx(&d);
    menu_redraw(&mc);
    dump(out, "menu_awal");
    menu_event(MEV_R, &mc); menu_event(MEV_R_LONG, &mc);  // "Hasil sesi terakhir"
    dump(out, "hasil");
    printf("riwayat %d keputusan, t akhir %.1f\n", g_hist.n, g_t);
    return 0;
}

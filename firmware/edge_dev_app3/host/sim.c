// sim.c - simulator layar ST7796 di laptop: menjalankan rtrack + kondisi + ui yang SAMA dengan firmware, dengan
// "driver" yang menulis ke salinan GRAM 480x320 dan menghitung lalu lintas SPI. Dipakai host/viewer.py lewat ctypes.
//
// Batasan modul yang ditiru:
//   - resolusi 480 x 320 (ST7796 320RGB x 480, landscape lewat MADCTL), GRAM menyimpan isi lama sampai ditimpa;
//   - warna RGB565 16 bit (COLMOD 0x55) persis seperti yang dikirim lewat SPI;
//   - hanya area yang dikirim (CASET/RASET/RAMWR) yang berubah; tidak ada framebuffer penuh di MCU;
//   - waktu kirim dihitung dari clock SPI: bit / f_spi + overhead per transaksi (lihat SPI_OVERHEAD_US).
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../kondisi.h"
#include "../rtrack.h"
#include "../ui.h"

#define SPI_OVERHEAD_US 45.0       // 3 transaksi perintah (CASET, RASET, RAMWR) x ~15 us di ESP-IDF
#define MAX_RECT 512

static uint16_t g_gram[UI_H][UI_W];  // salinan GRAM panel (urutan kabel)
static double g_spi_hz = 80e6 / 6;   // 13,33 MHz: kelipatan 80 MHz terdekat di bawah batas datasheet 15,15 MHz
static double g_t;                   // waktu simulasi (s sejak pasang pertama)
typedef struct { int x, y, w, h; } rect;
static rect g_rects[MAX_RECT];
static int g_nrect;
static double g_bytes_step, g_us_step, g_us_max_upd, g_us_last_upd;
static uint64_t g_bytes_total;
static double g_us_total;

// data rekaman
static uint32_t g_n, g_i;
static double *g_tt;
static int16_t (*g_A)[8][2], (*g_C)[8][2];
static int g_demo;
static double g_next_ui, g_last_hr_t;
static float g_last_hr = NAN;
static double g_pair_win[64];
static uint32_t g_npw;                 // jumlah pasang total (indeks tulis ring = g_npw % 64)
static char g_info[640];
static double g_next_heart, g_us_heart;   // tick jantung berikutnya (s), total waktu SPI jantung (us)
#define HEART_DT 0.040                    // = UI_HEART_MS firmware

static void flush(int x, int y, int w, int h, const uint16_t *px) {
    for (int r = 0; r < h; r++) memcpy(&g_gram[y + r][x], px + r * w, (size_t)w * 2);
    double bytes = (double)w * h * 2 + 11;                     // data + 11 byte perintah/parameter
    double us = bytes * 8 / g_spi_hz * 1e6 + SPI_OVERHEAD_US;
    g_bytes_step += bytes;
    g_us_step += us;
    g_bytes_total += (uint64_t)bytes;
    g_us_total += us;
    // gabungkan band yang bersebelahan menjadi satu persegi untuk overlay
    if (g_nrect > 0) {
        rect *l = &g_rects[g_nrect - 1];
        if (l->x == x && l->w == w && l->y + l->h == y) { l->h += h; return; }
    }
    if (g_nrect < MAX_RECT) g_rects[g_nrect++] = (rect){x, y, w, h};
}

static ui_data make_data(void) {
    const kd_status *k = kd_get();
    ui_data d;
    memset(&d, 0, sizeof d);
    d.fase = k->fase;
    d.t = g_t;
    if (k->fase == KD_ISI_BUFFER) { d.fase_sisa = RT_BUF_S - g_t; d.fase_lama = RT_BUF_S; }
    else if (k->fase == KD_PEMANASAN || k->fase == KD_BASELINE) {
        d.fase_sisa = k->fase_mulai + k->fase_lama - g_t;
        d.fase_lama = k->fase_lama;
    } else d.fase_sisa = -1;
    d.hr = g_last_hr;
    d.ibi_live = k->ibi_live;
    d.tren_live = k->tren_live;
    d.skor_live = k->skor_live;
    d.ibi_base = k->ibi_base;
    d.n_base = k->n_base;
    d.label = k->label;
    d.label_delta = k->label_delta;
    d.label_next = k->fase == KD_MONITOR ? k->label_next - g_t : -1;
    d.batas_ms = KD_BATAS_MS;
    int n = 0, m = g_npw < 64 ? (int)g_npw : 64;
    for (int i = 0; i < m; i++) if (g_pair_win[i] > g_t - 4) n++;
    d.pairs_per_s = g_demo ? 14.1f : (float)n / 4.0f;
    d.loss_pct = 0;
    d.cpu_pct = 33;                  // hasil ukur di board 2 Des 2026 (README §1)
    d.heap_kb = 182;                 // heap minimum di board 2 Des 2026 (README §1)
    d.radar_ok = 1;
    return d;
}

static void on_hr(double tn, float hr) {
    g_last_hr = hr;
    kd_push(tn, hr);
    const kd_status *k = kd_get();
    if (isfinite(hr)) ui_chart_point(hr, k->fase == KD_MONITOR ? k->label : -1, k->ibi_base);
}

// Tick ikon jantung sampai waktu t (seperti task UI firmware tiap 40 ms); lalu lintas SPI-nya dicatat terpisah.
static void heart_until(double t) {
    while (g_next_heart <= t) {
        double us0 = g_us_step;
        ui_heart(g_next_heart, g_last_hr);
        g_us_heart += g_us_step - us0;
        g_next_heart += HEART_DT;
    }
}

// HR sintetis untuk mode demo (tanpa data peserta): jadwal mirip C8M
static float demo_hr(double t) {
    double base = 78, add = 0;
    double blocks[][3] = {{480, 660, 9}, {780, 1080, 6}, {1200, 1500, 7}};
    for (int i = 0; i < 3; i++)
        if (t >= blocks[i][0] && t < blocks[i][1]) add = blocks[i][2] * (1 - exp(-(t - blocks[i][0]) / 20.0));
    double noise = 1.5 * sin(t * 0.21) + 1.0 * sin(t * 0.73 + 1) + ((rand() % 100) - 50) * 0.02;
    if (((int)(t / 37)) % 9 == 4 && fmod(t, 37) < 3) noise += 14;  // lompatan sesekali seperti Viterbi maju
    return (float)(base + add + noise);
}

// ------------------------------------------------------------------------------------------------ API (ctypes)
int sim_open(const char *path) {
    rt_config cfg = RT_CONFIG_DEVICE;
    rt_init(&cfg);
    kd_config kc = {180.0, 300.0};
    kd_init(&kc);
    ui_init(flush);
    memset(g_gram, 0, sizeof g_gram);
    g_t = 0; g_i = 0; g_npw = 0; g_next_ui = 0; g_last_hr = NAN; g_last_hr_t = 0;
    g_bytes_total = 0; g_us_total = 0; g_us_max_upd = 0; g_us_heart = 0; g_next_heart = 0;
    free(g_tt); free(g_A); free(g_C); g_tt = 0; g_A = 0; g_C = 0;
    g_demo = !(path && *path);
    srand(1);                          // demo deterministik: render ulang menghasilkan gambar yang sama
    if (!g_demo) {
        FILE *f = fopen(path, "rb");
        if (!f) return -1;
        char magic[4], sesi[64];
        uint32_t ver, nb;
        if (fread(magic, 1, 4, f) != 4 || memcmp(magic, "RTRP", 4)) { fclose(f); return -2; }
        if (fread(&ver, 4, 1, f) != 1 || fread(&g_n, 4, 1, f) != 1 || fread(&nb, 4, 1, f) != 1 || fread(sesi, 1, 64, f) != 64) { fclose(f); return -2; }
        g_tt = malloc(g_n * sizeof *g_tt);
        g_A = malloc(g_n * sizeof *g_A);
        g_C = malloc(g_n * sizeof *g_C);
        size_t ok = fread(g_tt, sizeof *g_tt, g_n, f) + fread(g_A, sizeof *g_A, g_n, f) + fread(g_C, sizeof *g_C, g_n, f);
        fclose(f);
        if (ok != 3 * (size_t)g_n) return -3;
    }
    ui_data d = make_data();
    ui_full_redraw(&d);
    return 0;
}

void sim_set_spi_hz(double hz) { g_spi_hz = hz; }

// Majukan waktu simulasi dt detik. Kembalian: jumlah persegi yang dikirim ke layar.
int sim_advance(double dt) {
    g_nrect = 0;
    g_bytes_step = 0;
    g_us_step = 0;
    double t_end = g_t + dt;
    rt_out out[16];
    while (1) {
        double tn;
        if (g_demo) {
            // demo: detak 0,5 s; HR sintetis mulai detik ke-60 (seperti buffer 60 s di device)
            tn = g_last_hr_t ? g_last_hr_t + 0.5 : 0.5;
            if (tn > t_end) break;
            heart_until(tn);
            g_last_hr_t = tn;
            g_t = tn;
            double us0 = g_us_step;
            if (tn >= 60.0) on_hr(tn, demo_hr(tn));
            ui_data d = make_data();
            ui_update(&d);
            g_us_last_upd = g_us_step - us0;
        } else {
            if (g_i >= g_n || g_tt[g_i] - g_tt[0] > t_end) break;
            rt_pair p;
            p.t = g_tt[g_i];
            memcpy(p.a, g_A[g_i], sizeof p.a);
            memcpy(p.c, g_C[g_i], sizeof p.c);
            g_pair_win[g_npw++ % 64] = p.t - g_tt[0];
            g_i++;
            heart_until(p.t - g_tt[0]);
            g_t = p.t - g_tt[0];
            int k = rt_push(&p, out, 16);
            for (int j = 0; j < k; j++) {
                double us0 = g_us_step;
                on_hr(out[j].tnow - g_tt[0], out[j].hr);
                ui_data d = make_data();
                ui_update(&d);
                g_next_ui = g_t + 0.5;
                g_us_last_upd = g_us_step - us0;
                if (g_us_last_upd > g_us_max_upd) g_us_max_upd = g_us_last_upd;
            }
            if (g_t >= g_next_ui) { ui_data d = make_data(); ui_update(&d); g_next_ui = g_t + 0.5; }
        }
        if (g_us_last_upd > g_us_max_upd) g_us_max_upd = g_us_last_upd;
    }
    heart_until(t_end);
    g_t = t_end;
    if (!g_demo && g_i >= g_n) return -1;
    return g_nrect;
}

// PPM (P6) dari GRAM, skala bulat (nearest neighbour), opsional garis tepi area yang baru dikirim.
static uint8_t *g_ppm;
static int g_ppm_len;
const uint8_t *sim_ppm(int scale, int overlay, int *len) {
    if (scale < 1) scale = 1;
    int W = UI_W * scale, H = UI_H * scale;
    char hdr[32];
    int hl = snprintf(hdr, sizeof hdr, "P6\n%d %d\n255\n", W, H);
    int need = hl + W * H * 3;
    if (need > g_ppm_len) { g_ppm = realloc(g_ppm, need); g_ppm_len = need; }
    memcpy(g_ppm, hdr, hl);
    uint8_t *o = g_ppm + hl;
    for (int y = 0; y < UI_H; y++) {
        uint8_t *row = o + (size_t)y * scale * W * 3;
        for (int x = 0; x < UI_W; x++) {
            uint16_t v = g_gram[y][x];
            v = (uint16_t)((v >> 8) | (v << 8));                // urutan kabel -> RGB565
            uint8_t r = (uint8_t)(((v >> 11) & 31) << 3), g = (uint8_t)(((v >> 5) & 63) << 2), b = (uint8_t)((v & 31) << 3);
            r |= r >> 5; g |= g >> 6; b |= b >> 5;              // ekspansi 5/6 bit -> 8 bit seperti panel
            for (int s = 0; s < scale; s++) { uint8_t *p = row + ((size_t)x * scale + s) * 3; p[0] = r; p[1] = g; p[2] = b; }
        }
        for (int s = 1; s < scale; s++) memcpy(row + (size_t)s * W * 3, row, (size_t)W * 3);
    }
    if (overlay) {
        for (int i = 0; i < g_nrect; i++) {
            rect r = g_rects[i];
            for (int e = 0; e < 2; e++)
                for (int x = r.x * scale; x < (r.x + r.w) * scale; x++) {
                    int y = e ? (r.y + r.h) * scale - 1 : r.y * scale;
                    uint8_t *p = o + ((size_t)y * W + x) * 3; p[0] = 255; p[1] = 0; p[2] = 255;
                }
            for (int e = 0; e < 2; e++)
                for (int y = r.y * scale; y < (r.y + r.h) * scale; y++) {
                    int x = e ? (r.x + r.w) * scale - 1 : r.x * scale;
                    uint8_t *p = o + ((size_t)y * W + x) * 3; p[0] = 255; p[1] = 0; p[2] = 255;
                }
        }
    }
    *len = need;
    return g_ppm;
}

const char *sim_info(void) {
    const kd_status *k = kd_get();
    snprintf(g_info, sizeof g_info,
             "t = %.1f s | fase %d | HR %.1f | label: ΔIBI %.1f ms, tren %.1f ms/menit, skor %.1f ms\n"
             "langkah ini: %d persegi, %.1f KB, %.1f ms SPI | update HR terberat: %.1f ms dari anggaran 500 ms\n"
             "rata-rata lalu lintas SPI: %.1f KB/s, %.1f%% waktu bus @ %.2f MHz (ikon jantung: %.1f%%)",
             g_t, k->fase, (double)g_last_hr, (double)k->label_delta, (double)k->label_tren, (double)k->label_skor, g_nrect, g_bytes_step / 1024, g_us_step / 1000,
             g_us_max_upd / 1000, g_t > 0 ? g_bytes_total / 1024.0 / g_t : 0, g_t > 0 ? g_us_total / 1e4 / g_t : 0,
             g_spi_hz / 1e6, g_t > 0 ? g_us_heart / 1e4 / g_t : 0);
    return g_info;
}

double sim_time(void) { return g_t; }

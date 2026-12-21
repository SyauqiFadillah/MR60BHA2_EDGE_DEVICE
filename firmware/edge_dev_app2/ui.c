// ui.c - lihat ui.h. Tata letak potret 320 x 480 (layar berdiri di enclosure): tiap komponen satu kartu putih
// bersudut bulat di atas latar abu sangat muda.
//   header 0-60 (judul, pill jam, pill fase) | kartu HR 64-164 (angka + jantung) | kartu grafik 172-298 (2 menit) |
//   kartu IBI + kartu ΔIBI 306-370 | kartu kondisi 378-454 | footer 458-480
// Warna: latar #EFEFEF, kartu putih tanpa garis, teks hampir hitam + abu, satu aksen merah (jantung, garis HR, TUGAS).
// Tipografi (host/gen_font.py): angka HR 72 px Bold spasi -3, judul kartu 14 SemiBold tinta, keterangan 11 Medium abu,
// LABEL KAPITAL 11 Bold spasi +1, nilai 18 SemiBold digit tabular, satuan Regular abu.
// Ikon jantung berdetak di kanan atas kartu HR: sprite host/gen_heart.py, frame dikirim hanya saat berganti.
#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fonts.h"
#include "gfx.h"
#include "heart.h"

// ------------------------------------------------------------------------------------------------ warna (RGB565)
// Abu terang dipilih di level yang netral di RGB565 (231/239/247/255): G 6 bit dan R/B 5 bit dibulatkan berbeda,
// jadi abu lain (mis. #F0F0F3) tampil keunguan di panel.
#define C_BG GFX_RGB(0xEF, 0xEF, 0xEF)          // latar abu sangat muda (tampil 239,239,239)
#define C_CARD GFX_RGB(0xFF, 0xFF, 0xFF)        // kartu putih (tanpa garis tepi)
#define C_SOFT GFX_RGB(0xEF, 0xEF, 0xEF)        // isian lembut di dalam kartu (pill PEMULIHAN / progress)
#define C_INK GFX_RGB(0x18, 0x18, 0x18)         // teks utama (18:1 di putih)
#define C_MUTED GFX_RGB(0x6E, 0x6E, 0x73)       // teks sekunder (5,1:1 di putih, 4,6:1 di latar)
#define C_FAINT GFX_RGB(0xC7, 0xC7, 0xCC)       // garis bantu, titik
#define C_LINE GFX_RGB(0xE7, 0xE7, 0xE7)        // track gauge (tampil 231)
#define C_ACC GFX_RGB(0xE5, 0x48, 0x4D)         // aksen merah
#define C_ACC_TXT GFX_RGB(0xCE, 0x2C, 0x31)     // teks aksen (4,9:1)
#define C_TUGAS_BG GFX_RGB(0xFC, 0xE9, 0xEA)    // aksen 12% di atas putih (kolom grafik saat TUGAS)
#define C_PULIH_BG GFX_RGB(0xF7, 0xF7, 0xF7)    // kolom grafik saat PEMULIHAN (tampil 247)
#define C_ZONA GFX_RGB(0xF8, 0xC9, 0xCB)        // wilayah TUGAS di track gauge
#define C_PROG GFX_RGB(0xE7, 0xE7, 0xE7)        // isian progress di dalam pill (tampil 231)

// ------------------------------------------------------------------------------------------------ area
typedef struct { int x, y, w, h; } rect;
enum { W_HDR_TITLE, W_HDR_JAM, W_HDR_FASE, W_HR_BIG, W_CHART, W_IBI, W_DIBI, W_KONDISI, W_FOOT, W_HEART, W_N };
static const rect R[W_N] = {
    {0, 0, 200, 34},      // judul
    {200, 0, 120, 34},    // pill jam sesi
    {0, 34, 320, 28},     // pill fase + teks kanan
    {10, 64, 300, 100},   // kartu HR: angka + jantung
    {10, 172, 300, 126},  // kartu grafik HR
    {10, 306, 146, 64},   // kartu IBI
    {164, 306, 146, 64},  // kartu ΔIBI + gauge mini
    {10, 378, 300, 76},   // kartu kondisi
    {0, 458, 320, 22},    // footer
    {HEART_X, HEART_Y, HEART_W, HEART_H},   // jantung (kanan atas kartu HR)
};
#define CARD_R 16
#define PAD 12                                // jarak isi dari tepi kartu
// Grafik bergulir: titik terbaru di kanan, 1 piksel = 1 update HR (0,5 s), 254 piksel = 2,1 menit.
#define CH_X0 44
#define CH_X1 298
#define CH_Y0 204
#define CH_Y1 274
#define CH_DEC 1                          // update per piksel
#define CH_N ((CH_X1 - CH_X0) * CH_DEC)   // titik tersimpan
#define CH_HALF 12.0f                     // sumbu y: pusat ± 12 bpm (garis bantu tiap 5 bpm)
#define CH_GRID 5
#define CH_RECENTER 10.0f                 // pusat baru bila median 30 s terakhir bergeser > 10 bpm
#define CH_MED_N 60                       // 30 s

static ui_flush_fn g_flush;
static uint16_t g_band[UI_W * UI_BAND_H];
static ui_data g_d;
static char g_last[W_N][96];              // tanda tangan teks terakhir per area (deteksi perubahan)
static ui_stats g_st;
static int g_susp;
static float g_hr[CH_N];                  // ring titik HR
static int8_t g_lab[CH_N];
static int16_t g_py[CH_N];                // y piksel tiap titik (-1 = kosong); dihitung sekali, tanpa float saat render
static int g_head, g_npt;                 // indeks titik terbaru, jumlah titik
static uint32_t g_tot;                    // total titik sejak mulai
static float g_yc = NAN;                  // pusat sumbu y (bpm)
static float g_base_hr = NAN;             // HR baseline (bpm)
static int g_heart = HEART_IDLE;          // frame jantung yang sedang tampil
static double g_heart_t = -1;             // waktu tick jantung terakhir (s)
static float g_heart_ph;                  // fase detak 0..1 (diintegrasikan, tidak lompat saat HR berubah)

static void draw_widget(int w, gfx_canvas *c);

// ------------------------------------------------------------------------------------------------ util
static void fmt1(char *b, int n, float v, int dec, char sep) {
    if (!isfinite(v)) { snprintf(b, n, "--"); return; }
    if (lrintf(v * (dec == 0 ? 1.f : dec == 1 ? 10.f : 100.f)) == 0) v = 0.f;   // -0,4 -> "0", bukan "-0"
    snprintf(b, n, "%.*f", dec, (double)v);
    for (char *p = b; *p; p++) if (*p == '.') *p = sep;
    if (b[0] == '-' && (int)strlen(b) + 3 < n) {           // tanda minus tipografis (U+2212), bukan hyphen
        memmove(b + 3, b + 1, strlen(b));
        memcpy(b, "\xE2\x88\x92", 3);
    }
}
static void fmt_mmss(char *b, int n, double s) {
    if (s < 0) s = 0;
    int t = (int)s;
    snprintf(b, n, "%d:%02d", t / 60, t % 60);
}
static int hr_to_y(float hr) {
    float lo = g_yc - CH_HALF, f = (hr - lo) / (2 * CH_HALF);
    if (f < 0) f = 0;
    if (f > 1) f = 1;
    return CH_Y1 - 1 - (int)lrintf(f * (CH_Y1 - CH_Y0 - 1));
}
static float pt_hr(int age) { return age < g_npt ? g_hr[(g_head - age + CH_N) % CH_N] : NAN; }
static int pt_y(int age) { return age < g_npt ? g_py[(g_head - age + CH_N) % CH_N] : -1; }
static int pt_lab(int age) { return age < g_npt ? g_lab[(g_head - age + CH_N) % CH_N] : -1; }

// Latar abu + kartu putih bersudut bulat (terpotong ke band). Area widget = kartunya sendiri.
static void card(gfx_canvas *c, const rect *k) {
    gfx_fill(c, k->x, c->y0, k->w, c->h, C_BG);
    gfx_round_rect(c, k->x, k->y, k->w, k->h, CARD_R, C_CARD);
}

// Render persegi (absolut) per band: minta widget menggambar, kirim.
static void render(int w, int x, int y, int ww, int hh) {
    if (g_susp) return;
    for (int by = y; by < y + hh; by += UI_BAND_H) {
        int bh = (y + hh - by) < UI_BAND_H ? (y + hh - by) : UI_BAND_H;
        gfx_canvas c = {g_band, x, by, ww, bh};
        draw_widget(w, &c);
        g_flush(x, by, ww, bh, g_band);
        g_st.flushes++;
        g_st.pixels += (uint32_t)(ww * bh);
    }
    g_st.rects++;
}
static void render_w(int w) { render(w, R[w].x, R[w].y, R[w].w, R[w].h); }

// ------------------------------------------------------------------------------------------------ widget
// Teks pill fase dan gayanya: 0 netral, 1 monitoring, 2 peringatan.
static const char *fase_teks(const ui_data *d, int *gaya) {
    *gaya = 0;
    if (!d->radar_ok) { *gaya = 2; return "RADAR TIDAK ADA DATA"; }
    switch (d->fase) {
    case 0: return "MENGISI BUFFER";
    case 1: return "PEMANASAN";
    case 2: return "BASELINE";
    default: *gaya = 1; return "MONITORING";
    }
}

static void draw_chart(gfx_canvas *c) {
    int x0 = c->x0 > CH_X0 ? c->x0 : CH_X0, x1 = (c->x0 + c->w) < CH_X1 ? (c->x0 + c->w) : CH_X1;
    int have = isfinite(g_yc);
    if (have) {                                            // label sumbu y (kelipatan 5 bpm)
        for (int v = (int)ceilf((g_yc - CH_HALF) / CH_GRID) * CH_GRID; v <= g_yc + CH_HALF; v += CH_GRID) {
            char b[8];
            snprintf(b, sizeof b, "%d", v);
            gfx_text_right(c, &font_xs, CH_X0 - 7, hr_to_y((float)v) + 4, b, C_MUTED);
        }
    }
    static const char *xl[] = {"−120 s", "−90 s", "−60 s", "−30 s"};   // garis tiap 30 s = 60 titik
    for (int k = 0; k < 4; k++) gfx_text_center(c, &font_xs, CH_X1 - 1 - 60 * (4 - k), 290, xl[k], C_MUTED);
    gfx_text_right(c, &font_xs, CH_X1, 290, "now", C_MUTED);
    int ybase = have && isfinite(g_base_hr) ? hr_to_y(g_base_hr) : -1;
    int gy[8], ng = 0;                                     // garis bantu: dihitung sekali per band
    if (have)
        for (int v = (int)ceilf((g_yc - CH_HALF) / CH_GRID) * CH_GRID; v <= g_yc + CH_HALF && ng < 8; v += CH_GRID)
            gy[ng++] = hr_to_y((float)v);
    for (int x = x0; x < x1; x++) {
        int age = (CH_X1 - 1 - x) * CH_DEC;               // umur titik (update) untuk kolom ini
        int lab = pt_lab(age);
        uint16_t bg = lab == 1 ? C_TUGAS_BG : (lab == 0 ? C_PULIH_BG : C_CARD);
        gfx_fill(c, x, CH_Y0, 1, CH_Y1 - CH_Y0, bg);
        if (age % 60 == 0 && age > 0)                                      // garis waktu tiap 30 s
            for (int y = CH_Y0; y < CH_Y1; y += 4) gfx_fill(c, x, y, 1, 1, C_FAINT);
        if (!have) continue;
        if ((x & 1) == 0)
            for (int i = 0; i < ng; i++) gfx_fill(c, x, gy[i], 1, 1, C_FAINT);
        if (ybase >= 0 && (x % 6) < 3) gfx_fill(c, x, ybase, 1, 1, C_MUTED);  // HR baseline, putus-putus
        int b = pt_y(age), a = pt_y(age + CH_DEC);
        if (b >= 0) {
            if (a < 0) a = b;
            int lo = a < b ? a : b, hi = a < b ? b : a;
            gfx_fill(c, x, lo, 1, hi - lo + 2, C_ACC);                     // garis 2 px
        }
    }
}

// Gauge mini skor = ΔIBI + bobot x tren (-60..+60 ms): track tipis, wilayah TUGAS di kiri threshold, knob
// bercincin putih. Skor yang dipakai, bukan ΔIBI saja, supaya posisi knob selalu cocok dengan keputusan.
static void draw_gauge(gfx_canvas *c, int x, int y, int w, float v, float amb) {
    const float lo = -60.f, hi = 60.f;
    int xa = x + (int)((amb - lo) / (hi - lo) * w);
    int x0 = x + (int)((0 - lo) / (hi - lo) * w);
    gfx_round_rect(c, x, y, w, 4, 2, C_LINE);
    gfx_round_rect(c, x, y, xa - x + 2, 4, 2, C_ZONA);
    gfx_fill(c, x0, y - 3, 1, 10, C_FAINT);                // nol
    gfx_fill(c, xa, y - 4, 2, 12, C_ACC);                  // garis threshold
    if (isfinite(v)) {
        float f = (v - lo) / (hi - lo);
        if (f < 0) f = 0;
        if (f > 1) f = 1;
        int xv = x + (int)(f * w);
        gfx_circle(c, xv, y + 2, 7, C_CARD);
        gfx_circle(c, xv, y + 2, 5, v < amb ? C_ACC : C_INK);
    }
}

static void draw_widget(int w, gfx_canvas *c) {
    const ui_data *d = &g_d;
    char b[96], b2[32];
    const rect *r = w >= 0 ? &R[w] : 0;
    switch (w) {
    case W_HDR_TITLE:
        gfx_fill(c, r->x, c->y0, r->w, c->h, C_BG);
        gfx_text(c, &font_m, 12, 25, "Radar MR60BHA2", C_INK);
        break;
    case W_HDR_JAM: {                                      // pill putih: ikon jam + waktu sesi
        gfx_fill(c, r->x, c->y0, r->w, c->h, C_BG);
        fmt_mmss(b, sizeof b, d->t);
        int tw = gfx_text_width(&font_t, b), pw = tw + 40, px = 310 - pw;
        gfx_round_rect(c, px, 6, pw, 26, 13, C_CARD);
        gfx_circle(c, px + 17, 19, 6, C_INK);              // ikon jam: cincin + jarum
        gfx_circle(c, px + 17, 19, 4, C_CARD);
        gfx_fill(c, px + 17, 16, 1, 4, C_INK);
        gfx_fill(c, px + 17, 19, 3, 1, C_INK);
        gfx_text(c, &font_t, px + 29, 24, b, C_INK);
        break;
    }
    case W_HDR_FASE: {
        gfx_fill(c, r->x, c->y0, r->w, c->h, C_BG);
        int gaya;
        const char *t = fase_teks(d, &gaya);
        if (d->radar_ok && d->fase < 3 && d->fase_sisa >= 0) {
            fmt_mmss(b2, sizeof b2, d->fase_sisa);
            snprintf(b, sizeof b, "%s %s", t, b2);
        } else snprintf(b, sizeof b, "%s", t);
        uint16_t bg = gaya == 2 ? C_ACC : C_CARD;
        uint16_t fg = gaya == 2 ? C_CARD : (gaya == 1 ? C_ACC_TXT : C_INK);
        uint16_t dot = gaya == 2 ? C_CARD : (gaya == 1 ? C_ACC : C_MUTED);
        gfx_round_rect(c, 10, r->y + 3, gfx_text_width(&font_cap, b) + 32, 22, 11, bg);
        gfx_circle(c, 21, r->y + 14, 3, dot);
        gfx_text(c, &font_cap, 30, r->y + 18, b, fg);
        if (d->fase == 3 && d->label_next >= 0) {
            snprintf(b, sizeof b, "label berikut %d s", (int)ceil(d->label_next));
            gfx_text_right(c, &font_s, 310, r->y + 19, b, C_MUTED);
        } else if (d->radar_ok && (d->fase == 1 || d->fase == 2))
            gfx_text_right(c, &font_s, 310, r->y + 19, "duduk diam", C_MUTED);
        break;
    }
    case W_HR_BIG: {
        card(c, r);
        int x = r->x + PAD;
        int tw = gfx_text(c, &font_t, x, r->y + 24, "HR radar", C_INK);
        gfx_text(c, &font_xs, x + tw + 8, r->y + 24, "delay ±16 s", C_MUTED);
        fmt1(b, sizeof b, d->hr, 0, ',');
        tw = gfx_text(c, &font_xl, x - 2, r->y + 88, b, isfinite(d->hr) ? C_INK : C_LINE);
        gfx_text(c, &font_mr, x - 2 + tw + 8, r->y + 88, "bpm", C_MUTED);
        gfx_blit(c, HEART_X, HEART_Y, HEART_W, HEART_H, heart_frames[g_heart]);
        break;
    }
    case W_HEART:                                          // sprite menutup seluruh area (sudah dikomposit)
        gfx_blit(c, HEART_X, HEART_Y, HEART_W, HEART_H, heart_frames[g_heart]);
        break;
    case W_CHART:
        card(c, r);
        gfx_text(c, &font_t, r->x + PAD, r->y + 22, "Tren HR", C_INK);
        gfx_text_right(c, &font_xs, r->x + r->w - PAD, r->y + 22, "2 menit · bpm", C_MUTED);
        draw_chart(c);
        break;
    case W_IBI: {
        card(c, r);
        int x = r->x + PAD, xr = r->x + r->w - PAD;
        gfx_text(c, &font_cap, x, r->y + 22, "IBI", C_MUTED);
        if (isfinite(d->ibi_base)) {
            fmt1(b2, sizeof b2, d->ibi_base, 0, ',');
            snprintf(b, sizeof b, "base %s", b2);
            gfx_text_right(c, &font_xs, xr, r->y + 22, b, C_MUTED);
        }
        if (d->fase == 0 && d->fase_sisa >= 0) {
            gfx_text(c, &font_s, x, r->y + 48, "tunggu HR pertama", C_MUTED);
        } else {
            fmt1(b2, sizeof b2, isfinite(d->hr) ? 60000.f / d->hr : NAN, 0, ',');
            int tw = gfx_text(c, &font_m, x, r->y + 48, b2, C_INK);
            gfx_text(c, &font_s, x + tw, r->y + 48, " ms", C_MUTED);
        }
        break;
    }
    case W_DIBI: {
        card(c, r);
        int x = r->x + PAD, xr = r->x + r->w - PAD;
        gfx_text(c, &font_cap, x, r->y + 22, "ΔIBI", C_MUTED);
        int on = d->fase == 3 && isfinite(d->ibi_base);
        fmt1(b2, sizeof b2, on ? d->tren_live : NAN, 0, ',');
        snprintf(b, sizeof b, "tren %s/mnt", b2);
        gfx_text_right(c, &font_xs, xr, r->y + 22, b, C_MUTED);
        float dl = on && isfinite(d->ibi_live) ? d->ibi_live - d->ibi_base : NAN;
        fmt1(b2, sizeof b2, dl, 0, ',');
        int tw = gfx_text(c, &font_m, x, r->y + 43, b2, isfinite(dl) ? C_INK : C_LINE);
        gfx_text(c, &font_s, x + tw, r->y + 43, " ms", C_MUTED);
        draw_gauge(c, x, r->y + 51, xr - x, on ? d->skor_live : NAN, d->batas_ms);
        break;
    }
    case W_KONDISI: {
        card(c, r);
        int x = r->x + PAD, xr = r->x + r->w - PAD;
        int tw = gfx_text(c, &font_t, x, r->y + 22, "Kondisi", C_INK);
        gfx_text(c, &font_xs, x + tw + 8, r->y + 22, "60 s terakhir", C_MUTED);
        int py = r->y + 32, ph = 36, pw = xr - x;
        if (d->fase == 3 && d->label >= 0) {
            int tg = d->label == 1;
            gfx_round_rect(c, x, py, pw, ph, ph / 2, tg ? C_ACC : C_SOFT);
            gfx_text_center(c, &font_l, 160, py + 27, tg ? "TUGAS" : "PEMULIHAN", tg ? C_CARD : C_INK);
        } else {                                           // pill = progress fase
            float f = d->fase_lama > 0 && d->fase_sisa >= 0 ? (float)(1.0 - d->fase_sisa / d->fase_lama) : 0.f;
            if (f < 0) f = 0;
            if (f > 1) f = 1;
            gfx_round_rect(c, x, py, pw, ph, ph / 2, C_SOFT);
            if (d->fase < 3 && f > 0) gfx_round_rect(c, x, py, ph + (int)((pw - ph) * f), ph, ph / 2, C_PROG);
            if (d->fase == 2) snprintf(b, sizeof b, "baseline · duduk diam · %d/8", d->n_base);
            else snprintf(b, sizeof b, "%s", d->fase == 3 ? "menunggu window 60 s" :
                          (d->fase == 1 ? "pemanasan · duduk diam" : "radar mengisi buffer"));
            gfx_text_center(c, &font_m, 160, py + 24, b, C_MUTED);
        }
        break;
    }
    case W_FOOT: {
        gfx_fill(c, r->x, c->y0, r->w, c->h, C_BG);
        char a1[16], a2[16], a3[16];
        fmt1(a1, sizeof a1, d->pairs_per_s, 1, '.');
        fmt1(a2, sizeof a2, d->loss_pct, 1, '.');
        fmt1(a3, sizeof a3, d->cpu_pct, 0, '.');
        snprintf(b, sizeof b, "%s pairs/s · loss %s%% · CPU %s%% · free heap %d KB", a1, a2, a3, d->heap_kb);
        gfx_text_center(c, &font_xs, 160, r->y + 14, b, C_MUTED);
        break;
    }
    default:                                               // latar polos (sela antar kartu)
        gfx_fill(c, c->x0, c->y0, c->w, c->h, C_BG);
        break;
    }
}
void ui_suspend(int s) { g_susp = s; }
// ------------------------------------------------------------------------------------------------ API
void ui_init(ui_flush_fn flush) {
    g_flush = flush;
    memset(g_last, 0, sizeof g_last);
    g_head = 0;
    g_npt = 0;
    g_tot = 0;
    g_yc = NAN;
    g_base_hr = NAN;
    g_heart = HEART_IDLE;
    g_heart_t = -1;
    g_heart_ph = 0;
}

// Tanda tangan isi tiap area: area digambar ulang hanya bila tanda tangannya berubah.
static void signature(int w, const ui_data *d, char *s, int n) {
    int prog = d->fase < 3 && d->fase_lama > 0 ? (int)(100 * (1 - d->fase_sisa / d->fase_lama)) : 0;
    switch (w) {
    case W_HDR_FASE: snprintf(s, n, "%d %d %d %d", d->fase, d->radar_ok, d->fase < 3 ? (int)d->fase_sisa : -1,
                              d->fase == 3 && d->label_next >= 0 ? (int)ceil(d->label_next) : -1); break;
    case W_HDR_JAM: snprintf(s, n, "%d", (int)d->t); break;
    case W_HR_BIG: snprintf(s, n, "%.0f", isfinite(d->hr) ? (double)d->hr : -1.0); break;
    case W_IBI: snprintf(s, n, "%d %.0f %.0f", d->fase == 0, isfinite(d->hr) ? 60000.0 / d->hr : -1.0,
                         isfinite(d->ibi_base) ? (double)d->ibi_base : -1.0); break;
    case W_DIBI:
        snprintf(s, n, "%d %.0f %.0f %.0f %d", d->fase == 3 && isfinite(d->ibi_base),
                 isfinite(d->ibi_live) && isfinite(d->ibi_base) ? (double)(d->ibi_live - d->ibi_base) : 9999.0,
                 isfinite(d->tren_live) ? (double)d->tren_live : 9999.0,
                 isfinite(d->skor_live) ? (double)d->skor_live : 9999.0, d->skor_live < d->batas_ms);
        break;
    case W_KONDISI: snprintf(s, n, "%d %d %d %d", d->fase, d->label, d->n_base, prog); break;
    case W_FOOT: snprintf(s, n, "%.1f %.1f %.0f %d", (double)d->pairs_per_s, (double)d->loss_pct, (double)d->cpu_pct,
                          d->heap_kb); break;
    default: snprintf(s, n, "statis"); break;
    }
}

void ui_full_redraw(const ui_data *d) {
    g_d = *d;
    render(-1, 0, 0, UI_W, UI_H);                         // latar seluruh layar (sekali)
    for (int w = 0; w < W_N; w++) {
        signature(w, d, g_last[w], sizeof g_last[w]);
        render_w(w);
    }
}

void ui_update(const ui_data *d) {
    g_d = *d;
    char s[96];
    for (int w = 0; w < W_N; w++) {
        if (w == W_HDR_TITLE || w == W_CHART || w == W_HEART) continue;
        signature(w, d, s, sizeof s);
        if (strcmp(s, g_last[w])) {
            memcpy(g_last[w], s, sizeof s);
            render_w(w);
        }
    }
}

static int cmp_f(const void *a, const void *b) {
    float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}

void ui_chart_point(float hr, int label, float ibi_base_ms) {
    g_head = (g_head + 1) % CH_N;
    g_hr[g_head] = hr;
    g_lab[g_head] = (int8_t)label;
    if (g_npt < CH_N) g_npt++;
    g_tot++;
    g_base_hr = isfinite(ibi_base_ms) && ibi_base_ms > 0 ? 60000.f / ibi_base_ms : NAN;
    // sumbu y adaptif: pusat = median 30 s terakhir; diganti hanya bila bergeser > 10 bpm
    float m[CH_MED_N];
    int k = 0;
    for (int a = 0; a < CH_MED_N && a < g_npt; a++) if (isfinite(pt_hr(a))) m[k++] = pt_hr(a);
    int axis = 0;
    if (k) {
        qsort(m, (size_t)k, sizeof m[0], cmp_f);
        float med = m[k / 2];
        if (!isfinite(g_yc) || fabsf(med - g_yc) > CH_RECENTER) { g_yc = roundf(med); axis = 1; }
    }
    if (axis)                                              // skala baru: hitung ulang y semua titik
        for (int i = 0; i < CH_N; i++) g_py[i] = (int16_t)(isfinite(g_hr[i]) && isfinite(g_yc) ? hr_to_y(g_hr[i]) : -1);
    else g_py[g_head] = (int16_t)(isfinite(hr) && isfinite(g_yc) ? hr_to_y(hr) : -1);
    if (axis) render_w(W_CHART);                           // skala berubah: gambar ulang grafik + label sumbu
    else if (g_tot % CH_DEC == 0)                         // geser plot 1 piksel ke kiri
        render(W_CHART, CH_X0, CH_Y0, CH_X1 - CH_X0, CH_Y1 - CH_Y0);
}

// Envelope detak 0..1 dalam satu periode: "lub" kuat lalu "dub" lebih lemah, sisanya diam.
static float smooth(float u) { return u * u * (3 - 2 * u); }
static float pulse(float x, float naik, float turun) {
    if (x < 0) return 0;
    if (x < naik) return smooth(x / naik);
    x -= naik;
    return x < turun ? smooth(1 - x / turun) : 0;
}
static float beat_env(float ph) {
    float a = pulse(ph, 0.07f, 0.20f), b = 0.55f * pulse(ph - 0.27f, 0.06f, 0.18f);
    return a > b ? a : b;
}

void ui_heart(double t, float hr) {
    int f = HEART_IDLE;
    if (isfinite(hr) && hr > 0) {
        if (hr < 30) hr = 30;
        if (hr > 220) hr = 220;
        double dt = g_heart_t >= 0 && t > g_heart_t ? t - g_heart_t : 0;
        if (dt > 1) dt = 1;                                // jeda panjang (mis. task tertahan): jangan loncat jauh
        g_heart_ph += (float)(dt * hr / 60.0);
        g_heart_ph -= floorf(g_heart_ph);
        f = (int)lrintf(beat_env(g_heart_ph) * (HEART_LEVELS - 1));
    }
    g_heart_t = t;
    if (f != g_heart) {                                    // kirim hanya bila frame berubah (diam = 0 byte SPI)
        g_heart = f;
        render_w(W_HEART);
    }
}

ui_stats ui_take_stats(void) {
    ui_stats s = g_st;
    memset(&g_st, 0, sizeof g_st);
    return s;
}

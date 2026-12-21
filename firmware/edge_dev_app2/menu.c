// menu.c - lihat menu.h. Hanya memakai fungsi gfx/font yang sudah dipakai ui.c.
#include "menu.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "fonts.h"
#include "gfx.h"
#include "kondisi.h"

#define C_BG GFX_RGB(0xEF, 0xEF, 0xEF)
#define C_CARD GFX_RGB(0xFF, 0xFF, 0xFF)
#define C_INK GFX_RGB(0x18, 0x18, 0x18)
#define C_MUTED GFX_RGB(0x6E, 0x6E, 0x73)
#define C_LINE GFX_RGB(0xE7, 0xE7, 0xE7)
#define C_ACC GFX_RGB(0xE5, 0x48, 0x4D)
#define C_ACC_TXT GFX_RGB(0xCE, 0x2C, 0x31)
#define C_ACC_SUB GFX_RGB(0xFC, 0xE9, 0xEA)

enum { SC_MAIN = 0, SC_RIWAYAT, SC_STATUS, SC_SET, SC_ABOUT };
enum { E_START, E_RESUME, E_BASE, E_HIST, E_STATUS, E_SET, E_ABOUT, E_STOP, E_SLEEP };
#define N_MAIN 6
#define N_SET 5
#define HIST_ROWS 10

static const char *const E_T[] = {"Mulai pembacaan", "Lanjutkan", "Ulangi baseline", "Hasil sesi terakhir",
                                  "Status sistem", "Pengaturan", "Tentang", "Hentikan sesi", "Layar mati"};
static const char *const E_S[] = {"sesi baru, radar dinyalakan", "kembali ke layar HR", "mulai baseline lagi",
                                  "label 30 s sesi terakhir", "radar, CPU, memori",
                                  "layar, buzzer, layar mati, demo", "versi, batas skor, pin",
                                  "berhenti; mulai lagi = sesi baru", ""};   // E_SLEEP: teks dinamis di draw_main
static const uint8_t L_IDLE[N_MAIN] = {E_START, E_HIST, E_STATUS, E_SET, E_SLEEP, E_ABOUT};
static const uint8_t L_RUN[N_MAIN] = {E_RESUME, E_BASE, E_STATUS, E_SET, E_SLEEP, E_STOP};
static const char *const SET_T[N_SET] = {"Kecerahan", "Buzzer", "Waktu tahan tombol", "Layar mati otomatis",
                                         "Mode demo"};

static ui_flush_fn g_flush;
static menu_settings *g_set;
static const menu_ctx *g_cx;
static uint16_t g_mb[UI_W * UI_BAND_H];
static int g_active, g_mode, g_sc, g_sel, g_sub, g_hoff, g_confirm = -1;
static uint32_t g_last_tick;

static const uint8_t *list(void) { return g_mode ? L_RUN : L_IDLE; }

// ------------------------------------------------------------------------------------------------ util
static void fnum(char *b, int n, float v, int dec) {          // koma desimal, minus tipografis
    if (!isfinite(v)) { snprintf(b, n, "--"); return; }
    float p = dec == 0 ? 1.f : (dec == 1 ? 10.f : 100.f);
    if (fabsf(v * p) < 0.5f) v = 0.f;
    char t[24];
    snprintf(t, sizeof t, "%.*f", dec, (double)v);
    for (char *q = t; *q; q++) if (*q == '.') *q = ',';
    if (t[0] == '-') snprintf(b, n, "\xE2\x88\x92%s", t + 1);
    else snprintf(b, n, "%s", t);
}
static void fmt_t(char *b, int n, double s) {
    if (s < 0) s = 0;
    int t = (int)s;
    if (t >= 3600) snprintf(b, n, "%d:%02d:%02d", t / 3600, (t / 60) % 60, t % 60);
    else snprintf(b, n, "%d:%02d", t / 60, t % 60);
}
static int vis(const gfx_canvas *c, int y, int h) { return y < c->y0 + c->h && y + h > c->y0; }

static void draw_title(gfx_canvas *c, const char *t) { gfx_text(c, &font_m, 12, 25, t, C_INK); }

static void draw_footer(gfx_canvas *c, const char *a, const char *b) {
    if (!vis(c, 444, 36)) return;
    if (a) gfx_text_center(c, &font_xs, 160, 458, a, C_MUTED);
    if (b) gfx_text_center(c, &font_xs, 160, 473, b, C_MUTED);
}

static void row(gfx_canvas *c, int y, const char *k, const char *v, uint16_t vc) {
    gfx_text(c, &font_s, 24, y + 20, k, C_MUTED);
    gfx_text_right(c, &font_t, 296, y + 20, v, vc);
}

static void draw_item(gfx_canvas *c, int y, int h, int sel, const char *t, const char *sub, const char *val) {
    if (!vis(c, y, h)) return;
    gfx_round_rect(c, 10, y, 300, h, 16, sel ? C_ACC : C_CARD);
    uint16_t fg = sel ? C_CARD : C_INK, fs = sel ? C_ACC_SUB : C_MUTED;
    gfx_text(c, &font_m, 24, y + (sub ? 24 : 34), t, fg);
    if (sub) gfx_text(c, &font_xs, 24, y + 43, sub, fs);
    if (val) gfx_text_right(c, &font_m, 296, y + 34, val, fg);
}

// ------------------------------------------------------------------------------------------------ layar
static void draw_main(gfx_canvas *c) {
    const uint8_t *L = list();
    draw_title(c, g_mode ? "Sesi berjalan" : "Menu");
    for (int i = 0; i < N_MAIN; i++) {
        const char *sub;
        if (g_confirm == i) sub = "Tahan KANAN lagi untuk konfirmasi";
        else if (L[i] == E_SLEEP) sub = g_mode ? "layar dan radar mati, sesi berhenti" : "bangun dengan tombol apa pun";
        else sub = E_S[L[i]];
        draw_item(c, 64 + i * 62, 56, g_sel == i, E_T[L[i]], sub, 0);
    }
    draw_footer(c, "Kiri/Kanan: pilih", g_mode ? "Kanan tahan: OK · Kiri tahan: lanjutkan" : "Kanan tahan: OK");
}

static void draw_riwayat(gfx_canvas *c) {
    const menu_hist *h = g_cx->h;
    char b[64], t[24];
    draw_title(c, "Hasil sesi terakhir");
    int nt = 0, np = 0, nn = 0;
    for (int i = 0; i < h->n; i++) {
        if (h->it[i].label == 1) nt++;
        else if (h->it[i].label == 0) np++;
        else nn++;
    }
    if (vis(c, 64, 52)) {
        gfx_round_rect(c, 10, 64, 300, 52, 16, C_CARD);
        snprintf(b, sizeof b, "Tugas %d · Pemulihan %d · Kosong %d", nt, np, nn);
        gfx_text_center(c, &font_t, 160, 96, b, C_INK);
    }
    if (vis(c, 124, 312)) {
        gfx_round_rect(c, 10, 124, 300, 312, 16, C_CARD);
        if (h->n == 0) {
            gfx_text_center(c, &font_m, 160, 270, "Belum ada keputusan", C_MUTED);
            gfx_text_center(c, &font_xs, 160, 292, "label pertama muncul setelah baseline selesai", C_MUTED);
        } else {
            for (int i = 0; i < HIST_ROWS; i++) {
                int idx = h->n - 1 - (g_hoff + i);
                if (idx < 0) break;
                const menu_hist_item *it = &h->it[idx];
                int y = 132 + i * 30;
                fmt_t(t, sizeof t, it->t);
                gfx_text(c, &font_s, 24, y + 19, t, C_INK);
                const char *lb = it->label == 1 ? "TUGAS" : (it->label == 0 ? "PEMULIHAN" : "KOSONG");
                uint16_t lc = it->label == 1 ? C_ACC_TXT : (it->label == 0 ? C_INK : C_MUTED);
                gfx_text(c, &font_cap, 100, y + 18, lb, lc);
                fnum(t, sizeof t, it->skor, 1);
                snprintf(b, sizeof b, "%s ms", t);
                gfx_text_right(c, &font_s, 296, y + 19, b, C_MUTED);
                if (i < HIST_ROWS - 1 && idx > 0) gfx_fill(c, 24, y + 28, 272, 1, C_LINE);
            }
        }
    }
    draw_footer(c, "Kiri: ke atas · Kanan: ke bawah", "Kiri tahan: kembali");
}

static void draw_status(gfx_canvas *c) {
    const ui_data *d = g_cx->d;
    char b[48], t[24];
    draw_title(c, "Status sistem");
    if (vis(c, 64, 286)) {
        gfx_round_rect(c, 10, 64, 300, 286, 16, C_CARD);
        int y = 70;
        if (!g_mode) row(c, y, "Radar", "MATI", C_MUTED);
        else row(c, y, "Radar", d->radar_ok ? "OK" : "TIDAK ADA DATA", d->radar_ok ? C_INK : C_ACC_TXT);
        y += 34;
        fnum(t, sizeof t, g_mode ? d->pairs_per_s : 0.f, 1); snprintf(b, sizeof b, "%s /s", t);
        row(c, y, "Laju pasang tile", b, C_INK); y += 34;
        fnum(t, sizeof t, g_mode ? d->loss_pct : 0.f, 1); snprintf(b, sizeof b, "%s %%", t);
        row(c, y, "Data hilang", b, C_INK); y += 34;
        fnum(t, sizeof t, d->cpu_pct, 0); snprintf(b, sizeof b, "%s %%", t);
        row(c, y, "CPU", b, C_INK); y += 34;
        snprintf(b, sizeof b, "%d KB", d->heap_kb);
        row(c, y, "Heap bebas", b, C_INK); y += 34;
        snprintf(b, sizeof b, "%d / %d ms", (int)(g_cx->dsp_avg_ms + 0.5f), (int)(g_cx->dsp_max_ms + 0.5f));
        row(c, y, "Update pipeline rata/maks", b, C_INK); y += 34;
        fmt_t(t, sizeof t, g_cx->uptime_s);
        row(c, y, "Uptime", t, C_INK); y += 34;
        fmt_t(t, sizeof t, g_mode ? d->t : 0);
        row(c, y, "Waktu sesi", t, C_INK);
    }
    if (vis(c, 358, 60)) {
        gfx_text(c, &font_xs, 14, 376, "Ukur CPU dengan menu tertutup:", C_MUTED);
        gfx_text(c, &font_xs, 14, 391, "menggambar menu ikut memakai CPU.", C_MUTED);
    }
    draw_footer(c, 0, "Kiri tahan: kembali");
}

static void draw_set(gfx_canvas *c) {
    char v[N_SET][16];
    draw_title(c, "Pengaturan");
    snprintf(v[0], sizeof v[0], "%d%%", g_set->bright);
    snprintf(v[1], sizeof v[1], "%s", g_set->sound ? "ON" : "OFF");
    snprintf(v[2], sizeof v[2], "%d ms", g_set->long_ms);
    if (g_set->sleep_s == 0) snprintf(v[3], sizeof v[3], "OFF");
    else if (g_set->sleep_s < 60) snprintf(v[3], sizeof v[3], "%d dtk", g_set->sleep_s);
    else snprintf(v[3], sizeof v[3], "%d mnt", g_set->sleep_s / 60);
    snprintf(v[4], sizeof v[4], "%s", g_set->demo ? "ON" : "OFF");
    for (int i = 0; i < N_SET; i++) {
        const char *sub = i == 3 ? "hanya saat tidak membaca"
                        : (i == 4 ? (g_mode ? "terkunci saat membaca" : "baseline singkat, bukan data penelitian")
                                  : "Kanan tahan: ubah");
        draw_item(c, 64 + i * 62, 56, g_sub == i, SET_T[i], sub, v[i]);
    }
    if (g_set->demo && vis(c, 388, 40)) {
        gfx_text_center(c, &font_xs, 160, 402, "MODE DEMO: pemanasan 60 s, baseline 170 s.", C_ACC_TXT);
        gfx_text_center(c, &font_xs, 160, 417, "Jangan dipakai untuk merekam data penelitian.", C_ACC_TXT);
    }
    draw_footer(c, "Kiri/Kanan: pilih · Kanan tahan: ubah", "Kiri tahan: kembali");
}

static void draw_about(gfx_canvas *c) {
    char b[48], t[24];
    draw_title(c, "Tentang");
    if (vis(c, 64, 240)) {
        gfx_round_rect(c, 10, 64, 300, 240, 16, C_CARD);
        int y = 70;
        fnum(t, sizeof t, KD_BATAS_MS, 1); snprintf(b, sizeof b, "%s ms", t);
        row(c, y, "Batas skor tugas", b, C_INK); y += 32;
        snprintf(b, sizeof b, "%d s · %d s", (int)KD_WIN_S, (int)KD_STEP_S);
        row(c, y, "Window · langkah", b, C_INK); y += 32;
        snprintf(b, sizeof b, "%d s · %d s", (int)KD_PEMANASAN_S, (int)KD_BASELINE_S);
        row(c, y, "Pemanasan · baseline", b, C_INK); y += 32;
        snprintf(b, sizeof b, "%d / %d / %d", LCD_SCK_PIN, LCD_MOSI_PIN, LCD_CS_PIN);
        row(c, y, "Layar SCK/MOSI/CS", b, C_INK); y += 32;
        snprintf(b, sizeof b, "%d / %d / %d", LCD_DC_PIN, LCD_RST_PIN, LCD_BL_PIN);
        row(c, y, "Layar DC/RST/BL", b, C_INK); y += 32;
        snprintf(b, sizeof b, "%d / %d", BTN_LEFT_PIN, BTN_RIGHT_PIN);
        row(c, y, "Tombol kiri/kanan", b, C_INK); y += 32;
        snprintf(b, sizeof b, "%d", BUZZER_PIN);
        row(c, y, "Buzzer", b, C_INK);
    }
    if (vis(c, 312, 20)) gfx_text(c, &font_xs, 14, 326, "Build " __DATE__ " " __TIME__, C_MUTED);
    draw_footer(c, 0, "Kiri tahan: kembali");
}

static void draw_screen(gfx_canvas *c) {
    gfx_fill(c, 0, c->y0, UI_W, c->h, C_BG);
    switch (g_sc) {
    case SC_RIWAYAT: draw_riwayat(c); break;
    case SC_STATUS: draw_status(c); break;
    case SC_SET: draw_set(c); break;
    case SC_ABOUT: draw_about(c); break;
    default: draw_main(c); break;
    }
}

static void render_region(int y0, int h) {
    for (int by = y0; by < y0 + h; by += UI_BAND_H) {
        int bh = (y0 + h - by) < UI_BAND_H ? (y0 + h - by) : UI_BAND_H;
        gfx_canvas c = {g_mb, 0, by, UI_W, bh};
        draw_screen(&c);
        g_flush(0, by, UI_W, bh, g_mb);
    }
}

// ------------------------------------------------------------------------------------------------ API
void menu_init(ui_flush_fn flush, menu_settings *s) {
    g_flush = flush;
    g_set = s;
    g_active = 0;
}

int menu_active(void) { return g_active; }

void menu_open(const menu_ctx *c, int running) {
    g_cx = c;
    g_mode = running ? 1 : 0;
    g_active = 1;
    g_sc = SC_MAIN;
    g_sel = 0;
    g_confirm = -1;
    g_last_tick = c->uptime_s;
    render_region(0, UI_H);
}

void menu_redraw(const menu_ctx *cx) {
    if (!g_active) return;
    g_cx = cx;
    render_region(0, UI_H);
}

static int long_next(int v) { return v == 500 ? 700 : (v == 700 ? 1000 : 500); }
static int sleep_next(int v) { return v == 0 ? 30 : (v == 30 ? 60 : (v == 60 ? 120 : (v == 120 ? 300 : 0))); }

int menu_event(int ev, const menu_ctx *cx) {
    g_cx = cx;
    int act = MA_NONE, redraw = 1;
    switch (g_sc) {
    case SC_MAIN: {
        const uint8_t *L = list();
        if (ev == MEV_L) { g_sel = (g_sel + N_MAIN - 1) % N_MAIN; g_confirm = -1; }
        else if (ev == MEV_R) { g_sel = (g_sel + 1) % N_MAIN; g_confirm = -1; }
        else if (ev == MEV_L_LONG) {
            if (g_mode) { g_active = 0; act = MA_RESUME; }
            else redraw = 0;
        } else if (ev == MEV_R_LONG) {
            switch (L[g_sel]) {
            case E_START: g_active = 0; act = MA_START; break;
            case E_RESUME: g_active = 0; act = MA_RESUME; break;
            case E_BASE:
                if (g_confirm != g_sel) g_confirm = g_sel;
                else { g_confirm = -1; g_active = 0; act = MA_BASELINE; }
                break;
            case E_STOP:
                if (g_confirm != g_sel) g_confirm = g_sel;
                else { g_confirm = -1; g_mode = 0; g_sel = 0; act = MA_STOP; }
                break;
            case E_SLEEP:
                if (g_mode && g_confirm != g_sel) g_confirm = g_sel;   // saat membaca: minta konfirmasi
                else {
                    g_confirm = -1;
                    if (g_mode) { g_mode = 0; g_sel = 0; }             // sesi akan berhenti: menu jadi mode awal
                    act = MA_SLEEP;
                    redraw = 0;
                }
                break;
            case E_HIST: g_sc = SC_RIWAYAT; g_hoff = 0; break;
            case E_STATUS: g_sc = SC_STATUS; break;
            case E_SET: g_sc = SC_SET; g_sub = 0; break;
            default: g_sc = SC_ABOUT; break;
            }
        }
        break;
    }
    case SC_RIWAYAT:
        if (ev == MEV_L) { if (g_hoff > 0) g_hoff--; }
        else if (ev == MEV_R) { if (g_hoff + HIST_ROWS < cx->h->n) g_hoff++; }
        else if (ev == MEV_L_LONG) g_sc = SC_MAIN;
        else redraw = 0;
        break;
    case SC_SET:
        if (ev == MEV_L) g_sub = (g_sub + N_SET - 1) % N_SET;
        else if (ev == MEV_R) g_sub = (g_sub + 1) % N_SET;
        else if (ev == MEV_L_LONG) g_sc = SC_MAIN;
        else if (ev == MEV_R_LONG) {
            if (g_sub == 0) { g_set->bright += 10; if (g_set->bright > 100) g_set->bright = 10; act = MA_SETTINGS; }
            else if (g_sub == 1) { g_set->sound = !g_set->sound; act = MA_SETTINGS; }
            else if (g_sub == 2) { g_set->long_ms = long_next(g_set->long_ms); act = MA_SETTINGS; }
            else if (g_sub == 3) { g_set->sleep_s = sleep_next(g_set->sleep_s); act = MA_SETTINGS; }
            else if (!g_mode) { g_set->demo = !g_set->demo; act = MA_SETTINGS; }
            else redraw = 0;
        }
        break;
    default:                                        // status, tentang
        if (ev == MEV_L_LONG) g_sc = SC_MAIN;
        else redraw = 0;
        break;
    }
    if (g_active && redraw) render_region(0, UI_H);
    return act;
}

void menu_tick(const menu_ctx *cx) {
    if (!g_active || g_sc != SC_STATUS) return;
    if (cx->uptime_s - g_last_tick < 2u) return;
    g_last_tick = cx->uptime_s;
    g_cx = cx;
    render_region(64, 290);
}
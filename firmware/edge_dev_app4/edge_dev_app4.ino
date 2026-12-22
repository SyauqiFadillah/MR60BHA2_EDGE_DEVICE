// edge-dev-app (edge_dev_app4 = edge_dev_app3 + rekam log ke RAM tanpa Serial Monitor):
//
// KENAPA: selama Serial Monitor terbuka, host terus mengirim token IN ke USB Serial/JTAG. Core esp32 4.0.0 (HWCDC)
// melayani tiap token dengan interrupt, sehingga waktu CPU dan siklus yang terukur ikut membengkak (±82% vs ±37%).
// Di versi ini, selama sesi berjalan semua log (ST, PROF, LAT, LBL, SESI, MODE) disimpan di RAM, bukan dicetak.
// Setelah REKAM_DUR_S detik (atau sesi dihentikan), rekaman disimpan ke flash (LittleFS /rekam.bin) dan buzzer
// berbunyi. Buka Serial Monitor lalu ketik d untuk mencetak rekaman dengan format baris yang sama seperti app3.
// Rekaman di flash tetap ada walau board ter-reset atau dicabut; ditimpa saat sesi berikutnya selesai direkam.
// Mode layar diam otomatis pada detik sesi DIAM_MULAI_S..DIAM_SELESAI_S. Buzzer ALERT berbunyi pada TUGAS_MULAI_S
// dan TUGAS_SELESAI_S sebagai penanda mulai/selesai mengerjakan tugas. Baris HR tidak direkam (LAT memuat waktu tiap
// pembaruan HR). heap_bebas/heap_min di ST sudah termasuk buffer rekaman (ukurannya dicetak di baris # rekam).
//
// Basis: edge_dev_app3 = edge_dev_app2 + log latensi per tahap + mode layar diam untuk pengujian kinerja:
// klasifikasi tugas vs pemulihan real-time di kit MR60BHA2 (XIAO ESP32-C6) + layar ST7796 4".
//
// Boot -> Menu (radar mati, tanpa pembacaan). "Mulai pembacaan" = sesi baru: radar ON, buffer/baseline/riwayat
// direset. "Hentikan sesi" = radar OFF dan kembali ke Menu; mulai lagi = sesi baru.
// "Layar mati" = layar tidur; bila sedang membaca, sesi dihentikan dan radar dimatikan lebih dulu.
// Layar mati otomatis (Pengaturan) hanya berlaku saat tidak membaca.
//
// Alur: radar (collection mode, tile 0A32/0A34 via UART 460800) -> mr60_frame (pasang A/C) -> rtrack (HR track
// real-time, fixed-point) -> kondisi (ΔIBI + tren IBI 60 s, regresi logistik) -> ui (layar) + log serial.
// Task FreeRTOS (C6 single core): radar (6), dsp (4), btn (3), ui (2), snd (2), loop Arduino (1).
//
// Tombol: kiri/kanan pendek = pindah, KANAN tahan = OK, KIRI tahan = kembali.
// Di layar Monitor: tahan kiri atau kanan = buka Menu sesi. Saat layar mati, tombol pertama hanya membangunkan.
// Perintah serial (USB, 115200): b = ulangi baseline, r = gambar ulang layar, s = statistik sekarang,
//   l = mode layar diam ON/OFF (saat membaca: layar tetap menyala dengan gambar terakhir, tidak ada render/SPI;
//       radar, HR, klasifikasi, dan log tetap jalan).
// Tombol BOOT (GPIO9): ulangi baseline (hanya saat membaca).
// Log serial (CSV per baris):
//   HR,<t_s>,<bpm>                         tiap update HR track (0,5 s)
//   LBL,<t_s>,<label>,<dIBI_ms>,<IBIbase_ms>,<tren_ms_per_menit>,<skor_ms> tiap keputusan (30 s); label 1 = tugas, 0 = pemulihan, -1 = kurang data
//   SESI,MULAI,<jam_esp_s>,demo=<0|1> / SESI,STOP,<jam_esp_s>   awal/akhir sesi (sinkronisasi dengan ECG)
//   LAYAR,MATI,<jam_esp_s> / LAYAR,NYALA,<jam_esp_s>
//   ST,... / PROF,...                       statistik dan profil tiap 5 s (hanya saat membaca); ST diakhiri diam=<0|1>
//   LAT,<t_s>,<antri_ms>,<hr_ms>,<kls_us>,<tunggu_layar_ms>,<gambar_ms>,<total_ms>,<diam>   tiap update HR (0,5 s):
//       antri = frame radar diterima -> dsp mulai, hr = rt_push (HR track), kls = kd_push (fitur + regresi logistik),
//       tunggu_layar = klasifikasi selesai -> task ui mulai menggambar (siklus 250 ms), gambar = render + SPI,
//       total = frame radar diterima -> layar selesai digambar. Saat diam=1: tunggu_layar/gambar = -1,
//       total = frame radar diterima -> klasifikasi selesai.
//   MODE,DIAM,<0|1>,<t_s>                   mode layar diam berubah
#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <stdarg.h>

#include "config.h"
#include "driver/uart.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "kondisi.h"
#include "menu.h"
#include "mr60_frame.h"
#include "rtrack.h"
#include "st7796.h"
#include "ui.h"

extern "C" {
uint32_t rt_prof_cyc[RT_ST_N], rt_prof_t0[RT_ST_N];
}

struct hr_pt {
    float hr; int8_t label; float base;
    float t;                                  // waktu sesi (s)
    int64_t t_rx_us, t_kls_us;                // frame radar diterima, klasifikasi selesai (jam ESP, us)
    int32_t antri_us, hr_us, kls_us;          // durasi tiap tahap di task dsp
};

static QueueHandle_t q_pair, q_hr, q_btn, q_snd;
static portMUX_TYPE g_mux = portMUX_INITIALIZER_UNLOCKED;
static ui_data g_ui;                          // snapshot dsp -> ui (lindungi dengan g_mux)
static menu_hist g_hist;                      // riwayat label (lindungi dengan g_mux)
static menu_hist g_hs;                        // salinan untuk ui_task
static menu_settings g_set = {100, 1, 700, 0, 120};   // bright, sound, long_ms, demo, sleep_s
static Preferences g_prefs;
static volatile int g_run;                    // 1 = sesi pembacaan berjalan
static volatile uint32_t g_epoch;             // naik tiap sesi baru; task me-reset state bila berubah
static volatile int g_cmd_baseline, g_cmd_redraw;
static volatile int g_screen_off;             // 1 = panel tidur
static volatile int g_wake_req;               // 1 = minta layar bangun
static volatile int g_ui_diam;                // 1 = mode layar diam (uji kinerja tanpa render)
static volatile int g_cmd_diam;               // 1 = minta ganti mode layar diam (perintah serial l)
static int64_t g_last_act_us;                 // tombol terakhir ditekan (us, jam ESP)
static volatile double g_t0 = -1;             // waktu pasang pertama (s, jam ESP32)
static volatile uint32_t g_qdrop, g_parse_cyc, g_ui_cyc, g_dsp_cyc, g_dsp_max, g_dsp_n;
static volatile float g_st_dsp_avg, g_st_dsp_max;
static volatile int64_t g_last_rx_us;
static TaskHandle_t h_radar, h_dsp, h_ui;

// ------------------------------------------------------------------------------------------------ rekam RAM
#define REKAM_DUR_S 1200.0        // panjang rekaman (detik sesi)
#define DIAM_MULAI_S 720.0        // mode layar diam otomatis
#define DIAM_SELESAI_S 1020.0
#define TUGAS_MULAI_S 720.0       // buzzer penanda tugas
#define TUGAS_SELESAI_S 960.0
#define REK_LAT_N 2500
#define REK_ST_N 250
#define REK_TXT_N 8192
#define REK_MAGIC 0x524B3034u     // "RK04"
struct rek_lat {                  // satu pembaruan HR; durasi dalam 0,01 ms (0xFFFF = tidak ada)
    uint32_t t_cs; uint16_t antri, hr, kls_us, tunggu, gambar, total; uint8_t diam, pad;
};
struct rek_st {
    float t, cpu, dsp, parse, ui, avg_ms, max_ms, pps, loss;
    uint32_t ckerr, qdrop, heap_bebas, heap_min, blok, s_radar, s_dsp, s_ui, spi_ms;
    float prof[6]; uint8_t diam, has_prof, pad[2];
};
struct rek_hdr { uint32_t magic, n_lat, n_st, n_txt, buf_bytes; };
static rek_lat *g_rl; static rek_st *g_rs; static char *g_rt;
static volatile uint32_t g_nl, g_ns, g_nt;
static volatile int g_rek_on;                 // 1 = sesi sedang direkam ke RAM
static volatile int g_rek_simpan;             // 1 = minta simpan ke flash (dikerjakan di loop)
static volatile int g_rek_ada;                // 1 = RAM berisi rekaman lengkap
static int g_fs_ok;
static SemaphoreHandle_t g_rek_mtx;
static const uint32_t REK_BYTES = sizeof(rek_lat) * REK_LAT_N + sizeof(rek_st) * REK_ST_N + REK_TXT_N;

static uint16_t u16_10us(double ms) {         // ms -> 0,01 ms, dibatasi
    if (ms < 0) return 0xFFFF;
    double v = ms * 100.0 + 0.5;
    return v > 65534 ? 65534 : (uint16_t)v;
}

// log: saat merekam masuk ke buffer teks RAM, selain itu dicetak ke serial
static void lg(const char *fmt, ...) {
    char b[200];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    if (n <= 0) return;
    if (n >= (int)sizeof b) n = sizeof b - 1;
    if (g_rek_on && g_rt) {
        xSemaphoreTake(g_rek_mtx, portMAX_DELAY);
        if (g_nt + n < REK_TXT_N) { memcpy(g_rt + g_nt, b, n); g_nt = g_nt + n; }
        xSemaphoreGive(g_rek_mtx);
    } else Serial.write((const uint8_t *)b, n);
}

static inline uint32_t cyc() { return (uint32_t)esp_cpu_get_cycle_count(); }
static inline double now_s() { return esp_timer_get_time() * 1e-6; }

// ------------------------------------------------------------------------------------------------ buzzer
enum { SND_MOVE = 1, SND_OK, SND_BACK, SND_SAVE, SND_UP, SND_DOWN, SND_ALERT };

static void snd(uint8_t id) { if (q_snd) xQueueSend(q_snd, &id, 0); }

static void note(int f, int ms, int gap = 20) {
    ledcWriteTone(BUZZER_PIN, f);
    vTaskDelay(pdMS_TO_TICKS(ms));
    ledcWriteTone(BUZZER_PIN, 0);
    if (gap) vTaskDelay(pdMS_TO_TICKS(gap));
}

static void snd_task(void *) {
    uint8_t id;
    for (;;) {
        if (xQueueReceive(q_snd, &id, portMAX_DELAY) != pdTRUE || !g_set.sound) continue;
        switch (id) {
        case SND_MOVE: note(2000, 40, 0); break;
        case SND_OK: note(2500, 70); note(3200, 90, 0); break;
        case SND_BACK: note(1000, 120, 0); break;
        case SND_SAVE: note(2000, 80); note(2600, 80); note(3200, 140, 0); break;
        case SND_UP: note(1800, 80); note(2400, 120, 0); break;
        case SND_DOWN: note(2400, 80); note(1800, 120, 0); break;
        case SND_ALERT: note(900, 300, 0); break;
        }
    }
}

// ------------------------------------------------------------------------------------------------ tombol + pengaturan
static void btn_task(void *) {
    struct B { uint8_t pin; bool last; uint32_t t; bool lf; };
    B b[2] = {{BTN_LEFT_PIN, true, 0, false}, {BTN_RIGHT_PIN, true, 0, false}};
    for (;;) {
        uint32_t now = millis();
        for (int i = 0; i < 2; i++) {
            bool n = digitalRead(b[i].pin);
            uint8_t ev = 0;
            if (b[i].last && !n) { b[i].t = now; b[i].lf = false; }
            if (!n && !b[i].lf && now - b[i].t >= (uint32_t)g_set.long_ms) { b[i].lf = true; ev = i ? MEV_R_LONG : MEV_L_LONG; }
            if (!b[i].last && n && !b[i].lf && now - b[i].t > 30) ev = i ? MEV_R : MEV_L;
            b[i].last = n;
            if (ev) xQueueSend(q_btn, &ev, 0);
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static void load_settings() {
    g_prefs.begin("edge", false);
    int b = g_prefs.getInt("bright", 100);
    g_set.bright = (b < 10 || b > 100) ? 100 : b;
    g_set.sound = g_prefs.getBool("sound", true);
    int l = g_prefs.getUShort("long", 700);
    g_set.long_ms = (l == 500 || l == 700 || l == 1000) ? l : 700;
    int s = g_prefs.getUShort("slp", 120);
    g_set.sleep_s = (s == 0 || s == 30 || s == 60 || s == 120 || s == 300) ? s : 120;
    g_set.demo = 0;                           // sengaja tidak disimpan
}

static void save_settings() {
    g_prefs.putInt("bright", g_set.bright);
    g_prefs.putBool("sound", g_set.sound);
    g_prefs.putUShort("long", (uint16_t)g_set.long_ms);
    g_prefs.putUShort("slp", (uint16_t)g_set.sleep_s);
}

static void apply_backlight() {
    if (LCD_BL_PIN >= 0) ledcWrite(LCD_BL_PIN, g_screen_off ? 0 : (uint32_t)(g_set.bright * 255 / 100));
}

// ------------------------------------------------------------------------------------------------ radar
static void on_pair(const rt_pair *p) {
    if (xQueueSend(q_pair, p, 0) != pdTRUE) g_qdrop = g_qdrop + 1;
}

static void radar_off() { uart_write_bytes((uart_port_t)RADAR_UART_NUM, (const char *)MR60_CMD_OFF, sizeof MR60_CMD_OFF); }

static void radar_task(void *) {
    uart_config_t cfg = {};
    cfg.baud_rate = RADAR_BAUD;
    cfg.data_bits = UART_DATA_8_BITS;
    cfg.parity = UART_PARITY_DISABLE;
    cfg.stop_bits = UART_STOP_BITS_1;
    cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    cfg.source_clk = UART_SCLK_DEFAULT;
    uart_driver_install((uart_port_t)RADAR_UART_NUM, RADAR_RX_BUF, 0, 0, NULL, 0);
    uart_param_config((uart_port_t)RADAR_UART_NUM, &cfg);
    uart_set_pin((uart_port_t)RADAR_UART_NUM, RADAR_TX_PIN, RADAR_RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    mr60_init(on_pair);
    static uint8_t buf[128];                  // baca kecil supaya cap waktu frame < ~3 ms
    radar_off();                              // boot: pastikan radar tidak mengirim tile sebelum sesi dimulai
    int64_t t_off = esp_timer_get_time();
    int64_t t_cek = 0;
    uint32_t tiles_prev = 0, ep = 0;
    int was_run = 0;
    for (;;) {
        if (!g_run) {
            if (was_run) { radar_off(); was_run = 0; t_off = esp_timer_get_time(); lg("TX,%.3f,OFF\n", now_s()); }
            int n = uart_read_bytes((uart_port_t)RADAR_UART_NUM, buf, sizeof buf, pdMS_TO_TICKS(50));
            if (n > 0 && esp_timer_get_time() - t_off > 3000000) { radar_off(); t_off = esp_timer_get_time(); }  // radar masih mengirim
            continue;
        }
        if (!was_run || ep != g_epoch) {      // sesi baru: parser dan penghitung dari nol
            mr60_init(on_pair);
            uart_flush_input((uart_port_t)RADAR_UART_NUM);
            t_cek = 0;
            tiles_prev = 0;
            ep = g_epoch;
            was_run = 1;
        }
        int64_t now = esp_timer_get_time();
        // nyalakan collection mode saat sesi mulai, lalu ulangi bila tidak ada tile baru selama 3 s (radar reset/boot
        // lambat). Flag ON hanya tersimpan di RAM radar.
        if (t_cek == 0 || now - t_cek > 3000000) {
            uint32_t tiles = mr60_get_stats().tiles;
            if (t_cek == 0 || tiles == tiles_prev) {
                uart_write_bytes((uart_port_t)RADAR_UART_NUM, (const char *)MR60_CMD_ON, sizeof MR60_CMD_ON);
                lg("TX,%.3f,ON\n", now * 1e-6);
            }
            tiles_prev = tiles;
            t_cek = now;
        }
        int n = uart_read_bytes((uart_port_t)RADAR_UART_NUM, buf, sizeof buf, 1);
        if (n > 0) {
            uint32_t c0 = cyc();
            mr60_feed(buf, n, now_s());
            g_parse_cyc += cyc() - c0;
            g_last_rx_us = esp_timer_get_time();
        }
    }
}

// ------------------------------------------------------------------------------------------------ dsp
static void fill_ui(double t_now) {
    const kd_status *k = kd_get();
    ui_data d;
    memset(&d, 0, sizeof d);
    d.fase = k->fase;
    d.t = t_now;
    if (k->fase == KD_ISI_BUFFER) { d.fase_sisa = RT_BUF_S - t_now; d.fase_lama = RT_BUF_S; }
    else if (k->fase == KD_PEMANASAN || k->fase == KD_BASELINE) {
        d.fase_sisa = k->fase_mulai + k->fase_lama - t_now;
        d.fase_lama = k->fase_lama;
    } else d.fase_sisa = -1;
    d.hr = k->hr;
    d.ibi_live = k->ibi_live;
    d.tren_live = k->tren_live;
    d.skor_live = k->skor_live;
    d.ibi_base = k->ibi_base;
    d.n_base = k->n_base;
    d.label = k->label;
    d.label_delta = k->label_delta;
    d.label_next = k->fase == KD_MONITOR ? k->label_next - t_now : -1;
    d.batas_ms = KD_BATAS_MS;
    portENTER_CRITICAL(&g_mux);
    d.pairs_per_s = g_ui.pairs_per_s;
    d.loss_pct = g_ui.loss_pct;
    d.cpu_pct = g_ui.cpu_pct;
    d.heap_kb = g_ui.heap_kb;
    d.radar_ok = g_ui.radar_ok;
    g_ui = d;
    portEXIT_CRITICAL(&g_mux);
}

static void dsp_task(void *) {
    rt_config rc = RT_CONFIG_DEVICE;
    static rt_out out[16];
    rt_pair p;
    uint32_t ep = 0;
    int8_t prev_label = -2;
    int prev_fase = -1;
    for (;;) {
        if (!g_run) { vTaskDelay(pdMS_TO_TICKS(100)); continue; }
        if (ep != g_epoch) {                                   // sesi baru: pipeline dan klasifikasi dari nol
            ep = g_epoch;
            rt_init(&rc);
            kd_config kc = {g_set.demo ? 60.0 : KD_PEMANASAN_S, g_set.demo ? 170.0 : KD_BASELINE_S};
            kd_init(&kc);
            xQueueReset(q_pair);
            prev_label = -2;
            prev_fase = -1;
        }
        if (xQueueReceive(q_pair, &p, pdMS_TO_TICKS(500)) != pdTRUE) {
            if (g_run && g_t0 >= 0) fill_ui(now_s() - g_t0);   // jam tetap jalan walau radar diam
            continue;
        }
        if (!g_run || ep != g_epoch) continue;                 // sesi berhenti/berganti saat menunggu
        if (g_t0 < 0) g_t0 = p.t;
        int64_t t_dsp_us = esp_timer_get_time();
        uint32_t c0 = cyc();
        int k = rt_push(&p, out, 16);
        uint32_t dc = cyc() - c0;
        int64_t t_hr_us = esp_timer_get_time();
        g_dsp_cyc += dc;
        if (k) { g_dsp_n = g_dsp_n + 1; if (dc > g_dsp_max) g_dsp_max = dc; }
        for (int j = 0; j < k; j++) {
            double t = out[j].tnow - g_t0;
            if (g_cmd_baseline) { kd_restart_baseline(t); g_cmd_baseline = 0; lg("BASELINE,%.1f,ulang\n", t); }
            int64_t t_k0 = esp_timer_get_time();
            int baru = kd_push(t, out[j].hr);
            int64_t t_kls_us = esp_timer_get_time();
            const kd_status *s = kd_get();
            if (!g_rek_on) Serial.printf("HR,%.2f,%.2f\n", t, out[j].hr);   // saat merekam: tidak dicatat (LAT memuat t)
            if (baru) {
                lg("LBL,%.1f,%d,%.2f,%.2f,%.2f,%.2f\n", s->label_t, (int)s->label, s->label_delta, s->ibi_base,
                              s->label_tren, s->label_skor);
                menu_hist_item hi = {(float)s->label_t, s->label_skor, (int8_t)s->label};
                portENTER_CRITICAL(&g_mux);
                if (g_hist.n == MENU_HIST_N) {
                    memmove(&g_hist.it[0], &g_hist.it[1], sizeof(menu_hist_item) * (MENU_HIST_N - 1));
                    g_hist.n--;
                }
                g_hist.it[g_hist.n++] = hi;
                portEXIT_CRITICAL(&g_mux);
                if ((int8_t)s->label != prev_label && s->label >= 0) snd(s->label == KD_TUGAS ? SND_UP : SND_DOWN);
                prev_label = (int8_t)s->label;
            }
            if (s->fase == KD_MONITOR && prev_fase != KD_MONITOR) snd(SND_SAVE);   // baseline selesai
            prev_fase = s->fase;
            if (isfinite(out[j].hr)) {
                hr_pt pt = {out[j].hr, (int8_t)(s->fase == KD_MONITOR ? s->label : -1), s->ibi_base, (float)t,
                            (int64_t)(p.t * 1e6), t_kls_us, (int32_t)(t_dsp_us - (int64_t)(p.t * 1e6)),
                            (int32_t)(t_hr_us - t_dsp_us), (int32_t)(t_kls_us - t_k0)};
                xQueueSend(q_hr, &pt, 0);
            }
        }
        fill_ui(p.t - g_t0);
    }
}

// ------------------------------------------------------------------------------------------------ sesi
static void init_ui_state() {                                  // keadaan layar awal sesi (fase isi buffer)
    portENTER_CRITICAL(&g_mux);
    float cpu = g_ui.cpu_pct;
    int heap = g_ui.heap_kb;
    memset(&g_ui, 0, sizeof g_ui);
    g_ui.fase = 0;
    g_ui.fase_sisa = RT_BUF_S;
    g_ui.fase_lama = RT_BUF_S;
    g_ui.hr = g_ui.ibi_live = g_ui.tren_live = g_ui.skor_live = g_ui.ibi_base = g_ui.label_delta = NAN;
    g_ui.label = -1;
    g_ui.label_next = -1;
    g_ui.batas_ms = KD_BATAS_MS;
    g_ui.radar_ok = 1;
    g_ui.cpu_pct = cpu;
    g_ui.heap_kb = heap;
    portEXIT_CRITICAL(&g_mux);
}

static void start_session(ui_data *d) {
    xQueueReset(q_hr);
    portENTER_CRITICAL(&g_mux);
    g_hist.n = 0;
    portEXIT_CRITICAL(&g_mux);
    init_ui_state();
    g_t0 = -1;
    g_last_rx_us = esp_timer_get_time();                       // masa tenggang 2 s sebelum "radar tidak ada data"
    g_qdrop = 0;
    g_dsp_cyc = g_dsp_max = g_dsp_n = g_parse_cyc = g_ui_cyc = 0;
    memset(rt_prof_cyc, 0, sizeof rt_prof_cyc);
    g_cmd_baseline = 0;
    g_ui_diam = 0;
    g_cmd_diam = 0;
    g_epoch = g_epoch + 1;
    if (g_rl) {                                                // rekaman baru dari nol
        xSemaphoreTake(g_rek_mtx, portMAX_DELAY);
        g_nl = 0; g_ns = 0; g_nt = 0;
        g_rek_ada = 0;
        g_rek_on = 1;
        xSemaphoreGive(g_rek_mtx);
    }
    g_run = 1;
    lg("# rekam,buffer=%u,dur=%.0f,diam=%.0f-%.0f,tugas=%.0f-%.0f\n", (unsigned)REK_BYTES, REKAM_DUR_S, DIAM_MULAI_S,
         DIAM_SELESAI_S, TUGAS_MULAI_S, TUGAS_SELESAI_S);
    lg("SESI,MULAI,%.3f,demo=%d\n", now_s(), g_set.demo);
    ui_suspend(0);
    ui_init(st7796_flush);                                     // grafik, jantung, dan penanda area dari nol
    portENTER_CRITICAL(&g_mux);
    *d = g_ui;
    portEXIT_CRITICAL(&g_mux);
    ui_full_redraw(d);
}

static void rek_selesai() {                                    // tutup rekaman; simpan dikerjakan loop()
    if (!g_rek_on) return;
    g_rek_on = 0;
    g_rek_ada = 1;
    g_rek_simpan = 1;
}

static void stop_session() {
    g_run = 0;                                                 // radar_task mengirim OFF
    lg("SESI,STOP,%.3f\n", now_s());
    rek_selesai();
}

// ------------------------------------------------------------------------------------------------ ui
static menu_ctx make_ctx(const ui_data *d) {
    portENTER_CRITICAL(&g_mux);
    g_hs = g_hist;
    portEXIT_CRITICAL(&g_mux);
    menu_ctx c;
    c.d = d;
    c.h = &g_hs;
    c.uptime_s = (uint32_t)(esp_timer_get_time() / 1000000);
    c.dsp_avg_ms = g_st_dsp_avg;
    c.dsp_max_ms = g_st_dsp_max;
    return c;
}

static void screen_sleep() {
    if (g_screen_off) return;
    g_screen_off = 1;
    apply_backlight();                                         // duty 0
    st7796_sleep(1);
    ui_suspend(1);                                             // tidak ada gambar ke panel yang tidur
    lg("LAYAR,MATI,%.3f\n", now_s());
}

static void screen_wake(ui_data *d) {
    if (!g_screen_off) return;
    st7796_sleep(0);
    if (menu_active()) { menu_ctx mc = make_ctx(d); menu_redraw(&mc); }
    else { ui_suspend(0); ui_full_redraw(d); }
    g_screen_off = 0;
    apply_backlight();                                         // backlight terakhir, supaya tidak berkedip
    lg("LAYAR,NYALA,%.3f\n", now_s());
}

static void handle_button(uint8_t ev, ui_data *d) {
    if (!menu_active()) {                                      // layar Monitor (menu tertutup berarti sedang membaca)
        if (ev == MEV_R_LONG || ev == MEV_L_LONG) {
            ui_suspend(1);
            menu_ctx mc = make_ctx(d);
            menu_open(&mc, 1);
            snd(SND_OK);
        }
        return;
    }
    menu_ctx mc = make_ctx(d);
    int a = menu_event(ev, &mc);
    switch (a) {
    case MA_START: snd(SND_SAVE); start_session(d); return;
    case MA_STOP: snd(SND_DOWN); stop_session(); return;       // menu tetap terbuka (mode belum membaca)
    case MA_SLEEP:
        snd(SND_DOWN);
        if (g_run) stop_session();                             // radar OFF lewat radar_task, cetak SESI,STOP
        screen_sleep();                                        // menu tetap terbuka di belakang layar
        return;
    case MA_RESUME: snd(SND_BACK); break;
    case MA_BASELINE: g_cmd_baseline = 1; snd(SND_SAVE); break;
    case MA_SETTINGS: save_settings(); apply_backlight(); snd(SND_OK); break;
    default: snd(ev == MEV_L || ev == MEV_R ? SND_MOVE : (ev == MEV_R_LONG ? SND_OK : SND_BACK)); break;
    }
    if (!menu_active()) {                                      // kembali ke Monitor
        if (g_ui_diam) { g_ui_diam = 0; lg("MODE,DIAM,0,%.1f\n", g_t0 >= 0 ? now_s() - g_t0 : 0.0); }
        ui_suspend(0);
        portENTER_CRITICAL(&g_mux);
        *d = g_ui;
        portEXIT_CRITICAL(&g_mux);
        ui_full_redraw(d);
    }
}

static void ui_task(void *) {
    if (st7796_init() != 0) Serial.println("ERR,layar ST7796 gagal diinisialisasi");
    ui_init(st7796_flush);
    menu_init(st7796_flush, &g_set);
    ui_data d;
    portENTER_CRITICAL(&g_mux);
    d = g_ui;
    portEXIT_CRITICAL(&g_mux);
    ui_suspend(1);                                             // boot: langsung Menu, layar HR belum digambar
    { menu_ctx mc = make_ctx(&d); menu_open(&mc, 0); }
    if (LCD_BL_PIN >= 0) ledcAttachChannel(LCD_BL_PIN, 5000, 8, 0);   // setelah st7796_init (gpio_config)
    apply_backlight();
    g_last_act_us = esp_timer_get_time();
    TickType_t wake = xTaskGetTickCount();
    int64_t t_upd = 0;
    for (;;) {
        uint32_t busy0 = st7796_busy_us(), c0 = cyc();
        portENTER_CRITICAL(&g_mux);
        d = g_ui;
        portEXIT_CRITICAL(&g_mux);
        int64_t now_us = esp_timer_get_time();
        uint8_t ev;
        while (xQueueReceive(q_btn, &ev, 0) == pdTRUE) {
            g_last_act_us = now_us;
            if (g_screen_off) { screen_wake(&d); snd(SND_MOVE); }      // tombol pertama hanya membangunkan
            else handle_button(ev, &d);
        }
        if (g_wake_req) {                                      // mis. radar berhenti kirim data
            g_wake_req = 0;
            g_last_act_us = now_us;
            if (g_screen_off) screen_wake(&d);
        }
        if (!g_screen_off && !g_run && g_set.sleep_s > 0 &&    // mati otomatis hanya saat tidak membaca
            now_us - g_last_act_us > (int64_t)g_set.sleep_s * 1000000LL)
            screen_sleep();
        if (g_run && g_rek_on && g_t0 >= 0) {                  // jadwal otomatis selama rekaman
            static uint32_t ep_j = 0;
            static uint8_t sudah = 0;                          // bit: 1 diam on, 2 diam off, 4 tugas mulai, 8 tugas selesai
            if (ep_j != g_epoch) { ep_j = g_epoch; sudah = 0; }
            double ts = now_s() - g_t0;
            if (!(sudah & 4) && ts >= TUGAS_MULAI_S) { sudah |= 4; snd(SND_ALERT); lg("TUGAS,MULAI,%.1f\n", ts); }
            if (!(sudah & 8) && ts >= TUGAS_SELESAI_S) { sudah |= 8; snd(SND_ALERT); lg("TUGAS,SELESAI,%.1f\n", ts); }
            if (!(sudah & 1) && ts >= DIAM_MULAI_S && !g_ui_diam) { sudah |= 1; g_cmd_diam = 1; }
            if ((sudah & 1) && !(sudah & 2) && ts >= DIAM_SELESAI_S) { sudah |= 2; if (g_ui_diam) g_cmd_diam = 1; }
            if (ts >= REKAM_DUR_S) rek_selesai();
        }
        if (g_cmd_diam) {                                      // perintah serial l / jadwal otomatis
            g_cmd_diam = 0;
            if (g_run && !menu_active() && !g_screen_off) {
                g_ui_diam = !g_ui_diam;
                if (g_ui_diam) ui_suspend(1);                  // gambar terakhir tetap di panel, tanpa render/SPI
                else { ui_suspend(0); ui_full_redraw(&d); }
                lg("MODE,DIAM,%d,%.1f\n", (int)g_ui_diam, g_t0 >= 0 ? now_s() - g_t0 : 0.0);
            } else Serial.println("MODE,DIAM,ditolak (hanya saat membaca di layar Monitor)");
        }
        if (now_us - t_upd >= UI_PERIOD_MS * 1000LL) {         // teks, grafik: tiap 250 ms
            t_upd = now_us;
            if (g_run) {
                static hr_pt lat[16];
                int nlat = 0;
                int64_t t_ui0 = esp_timer_get_time();
                hr_pt pt;
                while (xQueueReceive(q_hr, &pt, 0) == pdTRUE) {
                    ui_chart_point(pt.hr, pt.label, pt.base);
                    if (nlat < 16) lat[nlat++] = pt;
                }
                if (g_t0 >= 0 && d.fase < 3) {                 // hitung mundur halus di antara update dsp
                    double dt = (now_s() - g_t0) - d.t;
                    d.t += dt;
                    d.fase_sisa -= dt;
                }
                int tampil = !menu_active() && !g_screen_off && !g_ui_diam;
                if (tampil) {
                    if (g_cmd_redraw) { ui_full_redraw(&d); g_cmd_redraw = 0; }
                    else ui_update(&d);
                }
                int64_t t_ui1 = esp_timer_get_time();
                for (int i = 0; i < nlat; i++) {               // log latensi per update HR
                    const hr_pt *q = &lat[i];
                    if (g_rek_on) {                            // rekam ke RAM (format sama dengan baris LAT)
                        if (g_nl < REK_LAT_N) {
                            rek_lat *r = &g_rl[g_nl];
                            r->t_cs = (uint32_t)(q->t * 100.0 + 0.5);
                            r->antri = u16_10us(q->antri_us / 1e3);
                            r->hr = u16_10us(q->hr_us / 1e3);
                            r->kls_us = q->kls_us > 65534 ? 65534 : (uint16_t)q->kls_us;
                            r->tunggu = tampil ? u16_10us(t_ui0 > q->t_kls_us ? (t_ui0 - q->t_kls_us) / 1e3 : 0.0) : 0xFFFF;
                            r->gambar = tampil ? u16_10us((t_ui1 - t_ui0) / 1e3) : 0xFFFF;
                            r->total = u16_10us(tampil ? (t_ui1 - q->t_rx_us) / 1e3 : (q->t_kls_us - q->t_rx_us) / 1e3);
                            r->diam = tampil ? 0 : (uint8_t)g_ui_diam;
                            g_nl = g_nl + 1;
                        }
                    } else if (tampil)
                        Serial.printf("LAT,%.2f,%.2f,%.2f,%d,%.2f,%.2f,%.2f,0\n", q->t, q->antri_us / 1e3, q->hr_us / 1e3,
                                      (int)q->kls_us, (t_ui0 - q->t_kls_us) / 1e3, (t_ui1 - t_ui0) / 1e3,
                                      (t_ui1 - q->t_rx_us) / 1e3);
                    else
                        Serial.printf("LAT,%.2f,%.2f,%.2f,%d,-1,-1,%.2f,%d\n", q->t, q->antri_us / 1e3, q->hr_us / 1e3,
                                      (int)q->kls_us, (q->t_kls_us - q->t_rx_us) / 1e3, (int)g_ui_diam);
                }
            }
            if (menu_active() && !g_screen_off) {
                g_cmd_redraw = 0;
                menu_ctx mc = make_ctx(&d);
                menu_tick(&mc);
            }
        }
        // jantung: tiap 40 ms; frame baru dikirim hanya saat tingkat detak berubah
        if (g_run && !menu_active() && !g_screen_off && !g_ui_diam) ui_heart(now_s(), d.radar_ok ? d.hr : NAN);
        // waktu CPU UI = waktu total dikurangi menunggu DMA SPI
        uint32_t total = cyc() - c0, wait = (st7796_busy_us() - busy0) * 160u;
        g_ui_cyc += total > wait ? total - wait : 0;
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(UI_HEART_MS));
    }
}

// ------------------------------------------------------------------------------------------------ statistik
static uint32_t idle_prev, total_prev;
static mr60_stats st_prev;

static void print_stats(bool force = false) {
    static TaskStatus_t ts[16];
    uint32_t total = 0, idle = 0;
    UBaseType_t n = uxTaskGetSystemState(ts, 16, &total);
    for (UBaseType_t i = 0; i < n; i++)
        if (!strncmp(ts[i].pcTaskName, "IDLE", 4)) idle += ts[i].ulRunTimeCounter;
    float cpu = total != total_prev ? 100.f * (1.f - (float)(idle - idle_prev) / (float)(total - total_prev)) : 0;
    idle_prev = idle;
    total_prev = total;
    mr60_stats s = mr60_get_stats();
    if (s.tiles < st_prev.tiles || s.pairs < st_prev.pairs) memset(&st_prev, 0, sizeof st_prev);   // sesi baru
    float dt = STAT_PERIOD_MS / 1000.f;
    float pps = (s.pairs - st_prev.pairs) / dt;
    uint32_t lost = (s.cksum_err - st_prev.cksum_err) + (s.pair_drop - st_prev.pair_drop);
    float loss = (s.tiles - st_prev.tiles) ? 100.f * lost / (float)(s.tiles - st_prev.tiles + lost) : 0;
    st_prev = s;
    size_t freeh = heap_caps_get_free_size(MALLOC_CAP_8BIT), minh = heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT);
    size_t big = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    int ok = g_last_rx_us && (esp_timer_get_time() - g_last_rx_us) < 2000000;
    static int ok_prev = 1;
    if (g_run && !ok && ok_prev && g_t0 >= 0) { snd(SND_ALERT); g_wake_req = 1; }   // radar berhenti kirim data
    ok_prev = ok;
    portENTER_CRITICAL(&g_mux);
    g_ui.pairs_per_s = pps;
    g_ui.loss_pct = loss;
    g_ui.cpu_pct = cpu;
    g_ui.heap_kb = (int)(freeh / 1024);
    if (g_run) g_ui.radar_ok = ok;
    portEXIT_CRITICAL(&g_mux);
    if (g_dsp_n) { g_st_dsp_avg = (float)(g_dsp_cyc / 160e3 / g_dsp_n); g_st_dsp_max = (float)(g_dsp_max / 160e3); }
    if (g_run && g_rek_on) {                                   // rekam ke RAM
        double cyc_s = 160e6 * dt;
        if (g_ns < REK_ST_N) {
            rek_st *r = &g_rs[g_ns];
            r->t = g_t0 >= 0 ? now_s() - g_t0 : 0.0;
            r->cpu = cpu; r->dsp = 100.0 * g_dsp_cyc / cyc_s; r->parse = 100.0 * g_parse_cyc / cyc_s;
            r->ui = 100.0 * g_ui_cyc / cyc_s;
            r->avg_ms = g_dsp_n ? g_dsp_cyc / 160e3 / g_dsp_n : 0.0; r->max_ms = g_dsp_max / 160e3;
            r->pps = pps; r->loss = loss; r->ckerr = s.cksum_err; r->qdrop = g_qdrop;
            r->heap_bebas = freeh; r->heap_min = minh; r->blok = big;
            r->s_radar = uxTaskGetStackHighWaterMark(h_radar); r->s_dsp = uxTaskGetStackHighWaterMark(h_dsp);
            r->s_ui = uxTaskGetStackHighWaterMark(h_ui); r->spi_ms = st7796_busy_us() / 1000;
            r->diam = g_ui_diam; r->has_prof = g_dsp_n ? 1 : 0;
            static const int stg[6] = {RT_ST_PHASE, RT_ST_RESP, RT_ST_CARD, RT_ST_PCA, RT_ST_SPEC, RT_ST_VIT};
            for (int i = 0; i < 6; i++) r->prof[i] = g_dsp_n ? rt_prof_cyc[stg[i]] / 1e6 / g_dsp_n : 0;
            g_ns = g_ns + 1;
        }
    } else if (g_run || force) {
        double cyc_s = 160e6 * dt;
        Serial.printf("ST,t=%.0f,cpu=%.1f%%,dsp=%.1f%%,parse=%.1f%%,ui=%.1f%%,dsp_upd_avg_ms=%.1f,dsp_upd_max_ms=%.1f,"
                      "pasang_s=%.2f,hilang=%.2f%%,ckerr=%u,qdrop=%u,heap_bebas=%u,heap_min=%u,blok_terbesar=%u,"
                      "stack_radar=%u,stack_dsp=%u,stack_ui=%u,spi_busy_ms=%u,diam=%d\n",
                      g_t0 >= 0 ? now_s() - g_t0 : 0.0, cpu, 100.0 * g_dsp_cyc / cyc_s, 100.0 * g_parse_cyc / cyc_s,
                      100.0 * g_ui_cyc / cyc_s, g_dsp_n ? g_dsp_cyc / 160e3 / g_dsp_n : 0.0, g_dsp_max / 160e3, pps, loss,
                      (unsigned)s.cksum_err, (unsigned)g_qdrop, (unsigned)freeh, (unsigned)minh, (unsigned)big,
                      (unsigned)uxTaskGetStackHighWaterMark(h_radar), (unsigned)uxTaskGetStackHighWaterMark(h_dsp),
                      (unsigned)uxTaskGetStackHighWaterMark(h_ui), (unsigned)(st7796_busy_us() / 1000), (int)g_ui_diam);
        if (g_dsp_n) {
            Serial.printf("PROF,per_update_Mcyc,fase=%.2f,hp=%.2f,jantung=%.2f,pca=%.2f,spektrum=%.2f,viterbi=%.2f\n",
                          rt_prof_cyc[RT_ST_PHASE] / 1e6 / g_dsp_n, rt_prof_cyc[RT_ST_RESP] / 1e6 / g_dsp_n,
                          rt_prof_cyc[RT_ST_CARD] / 1e6 / g_dsp_n, rt_prof_cyc[RT_ST_PCA] / 1e6 / g_dsp_n,
                          rt_prof_cyc[RT_ST_SPEC] / 1e6 / g_dsp_n, rt_prof_cyc[RT_ST_VIT] / 1e6 / g_dsp_n);
        }
    }
    memset(rt_prof_cyc, 0, sizeof rt_prof_cyc);
    g_dsp_cyc = 0; g_dsp_max = 0; g_dsp_n = 0; g_parse_cyc = 0; g_ui_cyc = 0;
}

// ------------------------------------------------------------------------------------------------ simpan / cetak
static void rek_simpan_flash() {
    if (!g_fs_ok) { Serial.println("# rekam: LittleFS tidak tersedia, rekaman hanya di RAM (jangan reset board)"); return; }
    File f = LittleFS.open("/rekam.bin", "w");
    if (!f) { Serial.println("# rekam: gagal membuka /rekam.bin"); return; }
    rek_hdr h = {REK_MAGIC, g_nl, g_ns, g_nt, REK_BYTES};
    f.write((const uint8_t *)&h, sizeof h);
    f.write((const uint8_t *)g_rl, sizeof(rek_lat) * g_nl);
    f.write((const uint8_t *)g_rs, sizeof(rek_st) * g_ns);
    f.write((const uint8_t *)g_rt, g_nt);
    f.close();
}

static void cetak_lat(const rek_lat *r) {
    if (r->tunggu == 0xFFFF)
        Serial.printf("LAT,%.2f,%.2f,%.2f,%u,-1,-1,%.2f,%u\n", r->t_cs / 100.0, r->antri / 100.0, r->hr / 100.0,
                      (unsigned)r->kls_us, r->total / 100.0, (unsigned)r->diam);
    else
        Serial.printf("LAT,%.2f,%.2f,%.2f,%u,%.2f,%.2f,%.2f,0\n", r->t_cs / 100.0, r->antri / 100.0, r->hr / 100.0,
                      (unsigned)r->kls_us, r->tunggu / 100.0, r->gambar / 100.0, r->total / 100.0);
}

static void cetak_st(const rek_st *r) {
    Serial.printf("ST,t=%.0f,cpu=%.1f%%,dsp=%.1f%%,parse=%.1f%%,ui=%.1f%%,dsp_upd_avg_ms=%.1f,dsp_upd_max_ms=%.1f,"
                  "pasang_s=%.2f,hilang=%.2f%%,ckerr=%u,qdrop=%u,heap_bebas=%u,heap_min=%u,blok_terbesar=%u,"
                  "stack_radar=%u,stack_dsp=%u,stack_ui=%u,spi_busy_ms=%u,diam=%d\n",
                  r->t, r->cpu, r->dsp, r->parse, r->ui, r->avg_ms, r->max_ms, r->pps, r->loss, (unsigned)r->ckerr,
                  (unsigned)r->qdrop, (unsigned)r->heap_bebas, (unsigned)r->heap_min, (unsigned)r->blok,
                  (unsigned)r->s_radar, (unsigned)r->s_dsp, (unsigned)r->s_ui, (unsigned)r->spi_ms, (int)r->diam);
    if (r->has_prof)
        Serial.printf("PROF,per_update_Mcyc,fase=%.2f,hp=%.2f,jantung=%.2f,pca=%.2f,spektrum=%.2f,viterbi=%.2f\n",
                      r->prof[0], r->prof[1], r->prof[2], r->prof[3], r->prof[4], r->prof[5]);
}

// cetak rekaman: baris teks (SESI, LBL, MODE, ...) lebih dulu, lalu ST/PROF dan LAT berurutan menurut waktu
static void rek_cetak(const rek_lat *rl, uint32_t nl, const rek_st *rs, uint32_t ns, const char *rt, uint32_t nt) {
    Serial.printf("# REKAM MULAI,lat=%u,st=%u,teks=%u\n", (unsigned)nl, (unsigned)ns, (unsigned)nt);
    Serial.write((const uint8_t *)rt, nt);
    uint32_t i = 0, j = 0;
    while (i < nl || j < ns) {
        if (j >= ns || (i < nl && rl[i].t_cs / 100.0 <= rs[j].t)) cetak_lat(&rl[i++]);
        else cetak_st(&rs[j++]);
        if (((i + j) & 63) == 0) delay(5);                     // beri waktu host membaca
    }
    Serial.println("# REKAM SELESAI");
}

static void rek_dump() {
    if (g_rek_on) { Serial.println("# rekam: masih merekam, tunggu bunyi simpan"); return; }
    if (g_rek_ada) { rek_cetak(g_rl, g_nl, g_rs, g_ns, g_rt, g_nt); return; }
    if (!g_fs_ok || !LittleFS.exists("/rekam.bin")) { Serial.println("# rekam: belum ada rekaman"); return; }
    File f = LittleFS.open("/rekam.bin", "r");
    rek_hdr h;
    if (!f || f.read((uint8_t *)&h, sizeof h) != sizeof h || h.magic != REK_MAGIC || h.n_lat > REK_LAT_N ||
        h.n_st > REK_ST_N || h.n_txt > REK_TXT_N || !g_rl) {
        Serial.println("# rekam: /rekam.bin tidak sah");
        if (f) f.close();
        return;
    }
    f.read((uint8_t *)g_rl, sizeof(rek_lat) * h.n_lat);       // pakai buffer RAM (tidak sedang merekam)
    f.read((uint8_t *)g_rs, sizeof(rek_st) * h.n_st);
    f.read((uint8_t *)g_rt, h.n_txt);
    f.close();
    g_nl = h.n_lat; g_ns = h.n_st; g_nt = h.n_txt; g_rek_ada = 1;
    rek_cetak(g_rl, g_nl, g_rs, g_ns, g_rt, g_nt);
}

// ------------------------------------------------------------------------------------------------ Arduino
void setup() {
    Serial.begin(115200);
    esp_log_level_set("*", ESP_LOG_WARN);
    pinMode(TOMBOL_BOOT_PIN, INPUT_PULLUP);
    pinMode(BTN_LEFT_PIN, INPUT_PULLUP);
    pinMode(BTN_RIGHT_PIN, INPUT_PULLUP);
    load_settings();
    ledcAttachChannel(BUZZER_PIN, 2000, 8, 4);                 // kanal 4 = timer LEDC lain dari backlight (kanal 0)
    ledcWriteTone(BUZZER_PIN, 0);
    delay(300);
    Serial.printf("# edge-dev-app: rtrack statis %u B, heap bebas %u B, terbesar %u B\n", (unsigned)rt_static_bytes(),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    g_rek_mtx = xSemaphoreCreateMutex();
    g_rl = (rek_lat *)malloc(sizeof(rek_lat) * REK_LAT_N);
    g_rs = (rek_st *)malloc(sizeof(rek_st) * REK_ST_N);
    g_rt = (char *)malloc(REK_TXT_N);
    if (!g_rl || !g_rs || !g_rt) { free(g_rl); free(g_rs); free(g_rt); g_rl = 0; g_rs = 0; g_rt = 0;
        Serial.println("# rekam: buffer RAM gagal dialokasikan, log langsung ke serial"); }
    g_fs_ok = LittleFS.begin(true);
    Serial.printf("# rekam: buffer %u B, LittleFS %s, rekaman tersimpan: %s (ketik d untuk mencetak)\n", (unsigned)REK_BYTES,
                  g_fs_ok ? "OK" : "GAGAL", g_fs_ok && LittleFS.exists("/rekam.bin") ? "ada" : "tidak");
    q_pair = xQueueCreate(32, sizeof(rt_pair));
    q_hr = xQueueCreate(16, sizeof(hr_pt));
    q_btn = xQueueCreate(8, sizeof(uint8_t));
    q_snd = xQueueCreate(8, sizeof(uint8_t));
    init_ui_state();
    g_ui.heap_kb = (int)(heap_caps_get_free_size(MALLOC_CAP_8BIT) / 1024);
    xTaskCreate(radar_task, "radar", 4096, NULL, 6, &h_radar);
    xTaskCreate(dsp_task, "dsp", 6144, NULL, 4, &h_dsp);
    xTaskCreate(ui_task, "ui", 8192, NULL, 2, &h_ui);
    xTaskCreate(btn_task, "btn", 2048, NULL, 3, NULL);
    xTaskCreate(snd_task, "snd", 2048, NULL, 2, NULL);
    snd(SND_OK);
}

void loop() {
    static uint32_t t_stat = 0;
    static int boot_prev = 1;
    if (millis() - t_stat >= STAT_PERIOD_MS) { t_stat = millis(); print_stats(); }
    if (g_rek_simpan) {                                        // setelah rekaman ditutup: simpan ke flash, lalu bunyi
        g_rek_simpan = 0;
        rek_simpan_flash();
        snd(SND_SAVE);
    }
    while (Serial.available()) {
        int c = Serial.read();
        if (c == 'b') { if (g_run) g_cmd_baseline = 1; }
        else if (c == 'r') g_cmd_redraw = 1;
        else if (c == 's') print_stats(true);
        else if (c == 'l') g_cmd_diam = 1;
        else if (c == 'd') rek_dump();
    }
    int b = digitalRead(TOMBOL_BOOT_PIN);
    if (!b && boot_prev && g_run) g_cmd_baseline = 1;
    boot_prev = b;
    delay(20);
}
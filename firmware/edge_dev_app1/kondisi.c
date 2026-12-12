// kondisi.c - lihat kondisi.h. Aturan window sama dengan realtime_semua_algoritma.py (rows_rt) dan host/validate.py.
#include "kondisi.h"

#include <math.h>
#include <string.h>

static kd_config g_c;
static kd_status g_s;
static double g_rt[KD_RING];      // waktu nilai IBI
static float g_ri[KD_RING];       // IBI (ms)
static int g_rn, g_rh;            // jumlah, indeks tertua
static double g_base_mulai;
static int g_base_k;              // window baseline berikutnya (0..7)
static double g_base_sum;

static float mean_ibi(double a, double b, int *n_out) {   // rata-rata IBI dengan waktu di [a, b)
    double s = 0;
    int n = 0;
    for (int i = 0; i < g_rn; i++) {
        int k = (g_rh + i) % KD_RING;
        if (g_rt[k] >= a && g_rt[k] < b) { s += g_ri[k]; n++; }
    }
    *n_out = n;
    return n ? (float)(s / n) : NAN;
}

void kd_init(const kd_config *cfg) {
    g_c = *cfg;
    memset(&g_s, 0, sizeof g_s);
    g_s.fase = KD_ISI_BUFFER;
    g_s.hr = g_s.ibi_live = g_s.ibi_base = g_s.label_delta = NAN;
    g_s.label = KD_LABEL_NONE;
    g_rn = g_rh = 0;
    g_base_mulai = g_c.pemanasan_s;
    g_base_k = 0;
    g_base_sum = 0;
}

void kd_restart_baseline(double t) {
    g_base_mulai = t;
    g_base_k = 0;
    g_base_sum = 0;
    g_s.n_base = 0;
    g_s.ibi_base = NAN;
    g_s.label = KD_LABEL_NONE;
    g_s.label_delta = NAN;
    g_s.n_label = 0;
}

int kd_push(double t, float hr) {
    g_s.t = t;
    g_s.hr = hr;
    if (isfinite(hr) && hr > 0) {
        int k;
        if (g_rn < KD_RING) k = (g_rh + g_rn++) % KD_RING;
        else { k = g_rh; g_rh = (g_rh + 1) % KD_RING; }
        g_rt[k] = t;
        g_ri[k] = 60000.0f / hr;
    }
    int n;
    float live = mean_ibi(t - KD_WIN_S, t + 1e-9, &n);
    g_s.ibi_live = n >= KD_MIN_N ? live : NAN;
    if (!isfinite(hr) && g_s.fase == KD_ISI_BUFFER) return 0;

    double base_akhir = g_base_mulai + g_c.baseline_s;
    if (t < g_base_mulai) {
        g_s.fase = KD_PEMANASAN;
        g_s.fase_mulai = 0;
        g_s.fase_lama = g_base_mulai;
        return 0;
    }
    if (!isfinite(g_s.ibi_base)) {
        g_s.fase = KD_BASELINE;
        g_s.fase_mulai = g_base_mulai;
        g_s.fase_lama = g_c.baseline_s;
        // window baseline k = [mulai + 10 + 30k, +60); dinilai begitu window lewat
        while (g_base_k < 8) {
            double w0 = g_base_mulai + KD_SETTLE_S + KD_STEP_S * g_base_k, w1 = w0 + KD_WIN_S;
            if (w1 > base_akhir + 1e-9) { g_base_k = 8; break; }
            if (t < w1) break;
            float m = mean_ibi(w0, w1, &n);
            if (n >= KD_MIN_N) { g_base_sum += m; g_s.n_base++; }
            g_base_k++;
        }
        if (t < base_akhir) return 0;
        if (g_s.n_base < 4) {                       // terlalu banyak data hilang: ulangi baseline
            kd_restart_baseline(t);
            return 0;
        }
        g_s.ibi_base = (float)(g_base_sum / g_s.n_base);
        g_s.label_next = base_akhir + KD_WIN_S;     // keputusan pertama: window 60 s penuh sesudah baseline
    }
    g_s.fase = KD_MONITOR;
    g_s.fase_mulai = base_akhir;
    g_s.fase_lama = 0;
    if (t + 1e-9 < g_s.label_next) return 0;
    float m = mean_ibi(g_s.label_next - KD_WIN_S, g_s.label_next, &n);
    g_s.label_t = g_s.label_next;
    g_s.label_next += KD_STEP_S;
    g_s.n_label++;
    if (n < KD_MIN_N) {
        g_s.label = KD_LABEL_NONE;
        g_s.label_delta = NAN;
    } else {
        g_s.label_delta = m - g_s.ibi_base;
        g_s.label = g_s.label_delta < KD_AMBANG_MS ? KD_TUGAS : KD_PEMULIHAN;
    }
    return 1;
}

const kd_status *kd_get(void) { return &g_s; }

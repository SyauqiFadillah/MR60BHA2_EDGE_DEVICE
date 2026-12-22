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

// Nilai HR jatuh tepat di batas window (grid 0,5 s), jadi batas digeser 1 ms supaya nilai di t = a selalu ikut dan
// nilai di t = b selalu tidak ikut, apa pun pembulatan float-nya.
#define KD_TOL_S 1e-3

// Rata-rata IBI (ms) dan tren (ms/menit) dari nilai dengan waktu di [a, b). tren boleh NULL.
// Tren = kemiringan least squares, sama dengan np.polyfit((t - t[0]) / 60, ibi, 1)[0] di Python.
static float mean_ibi(double a, double b, int *n_out, float *tren) {
    double s = 0, sx = 0, sxx = 0, sxy = 0, y0 = 0;
    int n = 0;
    for (int i = 0; i < g_rn; i++) {
        int k = (g_rh + i) % KD_RING;
        if (g_rt[k] < a - KD_TOL_S || g_rt[k] >= b - KD_TOL_S) continue;
        if (!n) y0 = g_ri[k];
        double y = g_ri[k] - y0;                    // relatif ke nilai pertama supaya jumlah kuadrat tetap kecil
        s += y;
        if (tren) {
            double x = (g_rt[k] - a) / 60.0;        // menit sejak awal window
            sx += x;
            sxx += x * x;
            sxy += x * y;
        }
        n++;
    }
    *n_out = n;
    if (tren) {
        double d = n * sxx - sx * sx;
        *tren = n >= 2 && d > 0 ? (float)((n * sxy - sx * s) / d) : NAN;
    }
    return n ? (float)(y0 + s / n) : NAN;
}

void kd_init(const kd_config *cfg) {
    g_c = *cfg;
    memset(&g_s, 0, sizeof g_s);
    g_s.fase = KD_ISI_BUFFER;
    g_s.hr = g_s.ibi_live = g_s.tren_live = g_s.skor_live = g_s.ibi_base = NAN;
    g_s.label_delta = g_s.label_tren = g_s.label_skor = NAN;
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
    g_s.skor_live = NAN;
    g_s.label = KD_LABEL_NONE;
    g_s.label_delta = g_s.label_tren = g_s.label_skor = NAN;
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
    float tren, live = mean_ibi(t - KD_WIN_S, t + 0.25, &n, &tren);
    g_s.ibi_live = n >= KD_MIN_N ? live : NAN;
    g_s.tren_live = n >= KD_MIN_N ? tren : NAN;
    g_s.skor_live = kd_skor(g_s.ibi_live - g_s.ibi_base, g_s.tren_live);    // NaN sebelum baseline selesai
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
            float m = mean_ibi(w0, w1, &n, NULL);
            if (n >= KD_MIN_N) { g_base_sum += m; g_s.n_base++; }
            g_base_k++;
        }
        if (t < base_akhir) return 0;
        if (g_s.n_base < 4) {                       // terlalu banyak data hilang: ulangi baseline
            kd_restart_baseline(t);
            return 0;
        }
        g_s.ibi_base = (float)(g_base_sum / g_s.n_base);
        g_s.skor_live = kd_skor(g_s.ibi_live - g_s.ibi_base, g_s.tren_live);
        g_s.label_next = base_akhir + KD_WIN_S;     // keputusan pertama: window 60 s penuh sesudah baseline
    }
    g_s.fase = KD_MONITOR;
    g_s.fase_mulai = base_akhir;
    g_s.fase_lama = 0;
    if (t + 1e-9 < g_s.label_next) return 0;
    float m = mean_ibi(g_s.label_next - KD_WIN_S, g_s.label_next, &n, &tren);
    g_s.label_t = g_s.label_next;
    g_s.label_next += KD_STEP_S;
    g_s.n_label++;
    if (n < KD_MIN_N) {
        g_s.label = KD_LABEL_NONE;
        g_s.label_delta = g_s.label_tren = g_s.label_skor = NAN;
    } else {
        g_s.label_delta = m - g_s.ibi_base;
        g_s.label_tren = tren;
        g_s.label_skor = kd_skor(g_s.label_delta, tren);
        g_s.label = g_s.label_skor < KD_BATAS_MS ? KD_TUGAS : KD_PEMULIHAN;
    }
    return 1;
}

const kd_status *kd_get(void) { return &g_s; }

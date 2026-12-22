// rtrack.c - jalur DEVICE untuk ESP32-C6 (RV32IMAC tanpa FPU): HR track real-time dengan aritmetika integer.
// Algoritma = V2 (uji_realtime_hr.py) dengan satu penyederhanaan yang diuji di host (README §Validasi):
//   pembuangan napas least squares tidak dipakai (cfg.resp = 1); sisanya sama: buffer 60 s, fase 16 sel (rata-rata
//   buffer dibuang), unwrap, interpolasi ke grid 14,1 Hz, buang tren linear, band-pass 0,05-6,35 Hz lalu 0,8-3,5 Hz
//   (sosfiltfilt), standarisasi, PCA komponen 1, spektrum 24 s (Hann, FFT 4096, whitening median 1 Hz, + harmonik 2),
//   satu langkah Viterbi maju.
// Numerik (beda dari Python hanya di pembulatan):
//   fase Q20 rad (CORDIC integer), filter biquad direct form I koefisien Q29 + akumulator 64 bit, sinyal terstandar
//   int16 Q12, kovarians int64, FFT radix-2 integer (twiddle Q30), daya uint32 + median bergerak, log tabel,
//   Viterbi float dengan distance transform O(N) (maks-plus kuadrat, sama dengan Viterbi penuh).
// Implementasi acuan persis Python ada di host/rtrack_ref.c (hanya untuk validasi di laptop).
#include "rtrack.h"
#include "rtrack_coef.h"

#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define NB (RT_NFFT / 2 + 1)      // 2049 bin
#define FH (RT_NFFT / 2)          // FFT kompleks 2048 untuk FFT real 4096
#define PADLEN 15                 // RT_PADLEN_HP = RT_PADLEN_CARD
#define MAX_PEND 16
#define Q_CO 29

// ------------------------------------------------------------------------------------------------ state statis
static rt_config g_cfg;
static rt_pair g_ring[RT_PAIR_CAP];
static int g_head, g_count;
static double g_t_first, g_next_tn;
static int g_started, g_step;
static double g_pend_t[MAX_PEND], g_pend_tl[MAX_PEND];
static int g_npend;
static double g_t0buf;

static double g_tp[RT_PAIR_CAP];            // waktu pasang di buffer
static int32_t g_ph[RT_PAIR_CAP];           // fase unwrapped satu sel (Q20 rad)
static int16_t g_ij[RT_NMAX];               // interpolasi: indeks pasang kiri
static int32_t g_ia[RT_NMAX];               //   dan bobot Q15
static int32_t g_w[3][RT_NMAX + 2 * PADLEN];// kerja: sinyal, hasil HP, ekstensi filtfilt
static int16_t g_z[RT_NSIG][RT_NMAX];       // band jantung terstandar (Q12: 1 SD = 4096)
static int16_t g_y[RT_NMAX];                // komponen utama 1 (Q12)
static float g_u[RT_NSIG];                  // vektor PCA (warm start)
static int g_have_u;
static int32_t g_sos[2][2][5];              // [HP, CARD][seksi][b0 b1 b2 a1 a2] Q29
static int32_t g_dcg[2][2];                 // gain DC per seksi Q29 (keadaan tunak awal filtfilt)
static int16_t g_hann[RT_WIN_N];            // Q15
static int32_t g_fre[FH], g_fim[FH];        // FFT
static int32_t g_cos[FH / 2 + 1];           // cos(2 pi k / 4096), k = 0..1024, Q30
static uint32_t g_pow[NB];                  // daya (digeser ke 32 bit)
static uint32_t g_med[NB];
static uint32_t g_medwin[RT_MED_W];
static int32_t g_log2tab[257];              // log2(1 + i/256), Q24
static float g_logp[RT_NBIN], g_score[RT_NBIN], g_score2[RT_NBIN];
static double g_bpm[RT_NBIN];
static int g_have_score;

uint32_t rt_static_bytes(void) {
    return (uint32_t)(sizeof g_ring + sizeof g_tp + sizeof g_ph + sizeof g_ij + sizeof g_ia + sizeof g_w + sizeof g_z +
                      sizeof g_y + sizeof g_u + sizeof g_sos + sizeof g_dcg + sizeof g_hann + sizeof g_fre +
                      sizeof g_fim + sizeof g_cos + sizeof g_pow + sizeof g_med + sizeof g_medwin + sizeof g_log2tab +
                      sizeof g_logp + sizeof g_score + sizeof g_score2 + sizeof g_bpm + sizeof g_pend_t +
                      sizeof g_pend_tl);
}

static inline int32_t sat32(int64_t v) { return v > INT32_MAX ? INT32_MAX : (v < INT32_MIN ? INT32_MIN : (int32_t)v); }
static inline int16_t sat16(int32_t v) { return v > 32767 ? 32767 : (v < -32767 ? -32767 : (int16_t)v); }

// ------------------------------------------------------------------------------------------------ CORDIC atan2
static const int32_t CORDIC_TAB[26] = {
    210828714, 124459457, 65760959, 33381290, 16755422, 8385879, 4193963, 2097109, 1048571, 524287, 262144, 131072,
    65536, 32768, 16384, 8192, 4096, 2048, 1024, 512, 256, 128, 64, 32, 16, 8};   // atan(2^-i) * 2^28
#define CORDIC_PI 843314857                                                      // pi * 2^28
static int32_t cordic_atan2_q28(int32_t y, int32_t x) {
    if (x == 0 && y == 0) return 0;
    int32_t ang = 0;
    if (x < 0) { ang = (y >= 0) ? CORDIC_PI : -CORDIC_PI; x = -x; y = -y; }
    uint32_t ay = (uint32_t)(y < 0 ? -y : y), m = (uint32_t)x > ay ? (uint32_t)x : ay;
    int sh = __builtin_clz(m) - 3;                       // maks(|x|,|y|) ke ~2^28 (aman dari overflow, gain 1,65)
    if (sh > 0) { x <<= sh; y <<= sh; } else if (sh < 0) { x >>= -sh; y >>= -sh; }
    for (int i = 0; i < 20; i++) {                         // 20 iterasi: resolusi atan(2^-19) = 1,9e-6 rad
        int32_t xs = x >> i, ys = y >> i;
        if (y > 0) { x += ys; y -= xs; ang += CORDIC_TAB[i]; }
        else { x -= ys; y += xs; ang -= CORDIC_TAB[i]; }
    }
    return ang;
}

// ------------------------------------------------------------------------------------------------ unwrap (Q20)
#define PI_Q20 3294199                    // round(pi * 2^20)
#define TWOPI_Q20 6588397                 // round(2 pi * 2^20)
static void unwrap_q20(int32_t *p, int n) {          // np.unwrap, aritmetika integer
    int64_t corr = 0;
    int32_t prev = p[0];
    for (int i = 1; i < n; i++) {
        int32_t cur = p[i], dd = cur - prev;
        prev = cur;
        if (dd >= PI_Q20 || dd <= -PI_Q20) {
            int32_t a = dd + PI_Q20, md = a % TWOPI_Q20;
            if (md < 0) md += TWOPI_Q20;
            int32_t ddmod = md - PI_Q20;
            if (ddmod == -PI_Q20 && dd > 0) ddmod = PI_Q20;
            corr += (int64_t)ddmod - dd;
        }
        p[i] = sat32((int64_t)cur + corr);
    }
}

// ------------------------------------------------------------------------------------------------ filter (Q29)
// sosfiltfilt (padtype odd, padlen 15) dengan biquad direct form I; keadaan awal = keadaan tunak untuk nilai
// pertama (setara scipy sosfilt_zi * x0). x dan out boleh sama.
static void biquad_pass(int f, int32_t *e, int ne) {
    int32_t x1[2], x2[2], y1[2], y2[2];
    int32_t v = e[0];
    for (int s = 0; s < 2; s++) {                         // keadaan tunak untuk input konstan v
        int32_t yss = (int32_t)(((int64_t)g_dcg[f][s] * v) >> Q_CO);
        x1[s] = x2[s] = v;
        y1[s] = y2[s] = yss;
        v = yss;
    }
    const int32_t *c0 = g_sos[f][0], *c1 = g_sos[f][1];
    for (int i = 0; i < ne; i++) {
        int32_t xin = e[i];
        int64_t acc = (int64_t)c0[0] * xin + (int64_t)c0[1] * x1[0] + (int64_t)c0[2] * x2[0] -
                      (int64_t)c0[3] * y1[0] - (int64_t)c0[4] * y2[0];
        int32_t ya = sat32((acc + (1LL << (Q_CO - 1))) >> Q_CO);
        x2[0] = x1[0]; x1[0] = xin; y2[0] = y1[0]; y1[0] = ya;
        acc = (int64_t)c1[0] * ya + (int64_t)c1[1] * x1[1] + (int64_t)c1[2] * x2[1] -
              (int64_t)c1[3] * y1[1] - (int64_t)c1[4] * y2[1];
        int32_t yb = sat32((acc + (1LL << (Q_CO - 1))) >> Q_CO);
        x2[1] = x1[1]; x1[1] = ya; y2[1] = y1[1]; y1[1] = yb;
        e[i] = yb;
    }
}

static void filtfilt_q(int f, const int32_t *x, int32_t *out, int n) {
    int32_t *e = g_w[2];
    int ne = n + 2 * PADLEN;
    for (int i = 0; i < PADLEN; i++) e[i] = 2 * x[0] - x[PADLEN - i];
    for (int i = 0; i < n; i++) e[PADLEN + i] = x[i];
    for (int i = 0; i < PADLEN; i++) e[PADLEN + n + i] = 2 * x[n - 1] - x[n - 2 - i];
    biquad_pass(f, e, ne);
    for (int i = 0; i < ne / 2; i++) { int32_t t = e[i]; e[i] = e[ne - 1 - i]; e[ne - 1 - i] = t; }
    biquad_pass(f, e, ne);
    for (int i = 0; i < n; i++) out[i] = e[ne - 1 - PADLEN - i];
}

// ------------------------------------------------------------------------------------------------ front-end
// Satu sinyal x (Q20, panjang n): buang tren linear, HP 0,05-6,35 Hz, band jantung 0,8-3,5 Hz, standarkan -> z (Q12)
static void clean_to_z(int32_t *x, int16_t *z, int n) {
    int64_t sx = 0, six = 0;
    for (int i = 0; i < n; i++) { sx += x[i]; six += (int64_t)i * x[i]; }
    double s1 = 0.5 * (double)n * (n - 1), s2 = (double)(n - 1) * n * (2.0 * n - 1) / 6.0;
    double sl = ((double)n * (double)six - s1 * (double)sx) / ((double)n * s2 - s1 * s1);
    double ic = ((double)sx - sl * s1) / n;
    int64_t tq = (int64_t)llround(ic * 65536.0), dq = (int64_t)llround(sl * 65536.0);
    for (int i = 0; i < n; i++, tq += dq) {
        int64_t v = (int64_t)x[i] - ((tq + 32768) >> 16);
        x[i] = sat32(v > (1 << 28) ? (1 << 28) : (v < -(1 << 28) ? -(1 << 28) : v));
    }
    RT_PROF_BEGIN(RT_ST_RESP);
    filtfilt_q(0, x, g_w[1], n);
    RT_PROF_END(RT_ST_RESP);
    RT_PROF_BEGIN(RT_ST_CARD);
    filtfilt_q(1, g_w[1], x, n);
    RT_PROF_END(RT_ST_CARD);
    int64_t s = 0;
    for (int i = 0; i < n; i++) s += x[i];
    int32_t m = (int32_t)(s / n);
    int64_t v = 0;
    for (int i = 0; i < n; i++) { int64_t d = ((int64_t)x[i] - m) >> 4; v += d * d; }
    double sd = sqrt((double)v / n) * 16.0;               // SD dalam unit Q20
    int64_t k = sd >= 1.0 ? (int64_t)llround(4096.0 * 65536.0 / sd) : 0;   // sinyal datar -> nol
    for (int i = 0; i < n; i++) z[i] = sat16((int32_t)((((int64_t)x[i] - m) * k) >> 16));
}

// CH.phases + CH.fuse_pca untuk pasang di ring. Kembalian: panjang grid n (0 bila kurang).
static int frontend(void) {
    int np_ = g_count;
    if (np_ < 2) return 0;
    for (int j = 0; j < np_; j++) g_tp[j] = g_ring[(g_head + j) % RT_PAIR_CAP].t;
    double t0 = g_tp[0], tl = g_tp[np_ - 1], step = 1.0 / RT_FS;
    int n = (int)ceil((tl - t0) / step);                  // np.arange(t0, tl, 1/fs)
    if (n > RT_NMAX) n = RT_NMAX;
    if (n < RT_WIN_N) return 0;
    double d2 = (t0 + step) - t0;
    g_t0buf = t0;
    RT_PROF_BEGIN(RT_ST_PHASE);
    int j = 0;                                            // bobot interpolasi, sama untuk 16 sinyal
    for (int i = 0; i < n; i++) {
        double tg = (i == 0) ? t0 : (i == 1 ? t0 + step : t0 + i * d2);
        while (j < np_ - 2 && g_tp[j + 1] <= tg) j++;
        g_ij[i] = (int16_t)j;
        g_ia[i] = (int32_t)lround(32768.0 * (tg - g_tp[j]) / (g_tp[j + 1] - g_tp[j]));
    }
    RT_PROF_END(RT_ST_PHASE);
    for (int s = 0; s < RT_NSIG; s++) {
        RT_PROF_BEGIN(RT_ST_PHASE);
        int row = s / 2, ch = s % 2;
        int32_t sr = 0, si = 0;
        for (int q = 0; q < np_; q++) {
            const int16_t *zz = ch == 0 ? g_ring[(g_head + q) % RT_PAIR_CAP].a[row] : g_ring[(g_head + q) % RT_PAIR_CAP].c[row];
            sr += zz[0];
            si += zz[1];
        }
        int32_t mr16 = (int32_t)lround(16.0 * sr / np_), mi16 = (int32_t)lround(16.0 * si / np_);
        for (int q = 0; q < np_; q++) {
            const int16_t *zz = ch == 0 ? g_ring[(g_head + q) % RT_PAIR_CAP].a[row] : g_ring[(g_head + q) % RT_PAIR_CAP].c[row];
            g_ph[q] = cordic_atan2_q28(16 * (int32_t)zz[1] - mi16, 16 * (int32_t)zz[0] - mr16) >> 8;   // Q20
        }
        unwrap_q20(g_ph, np_);
        int32_t *x = g_w[0];
        for (int i = 0; i < n; i++) {
            int k = g_ij[i];
            x[i] = g_ph[k] + (int32_t)((((int64_t)g_ph[k + 1] - g_ph[k]) * g_ia[i]) >> 15);
        }
        RT_PROF_END(RT_ST_PHASE);
        clean_to_z(x, g_z[s], n);
    }
    RT_PROF_BEGIN(RT_ST_PCA);
    float C[RT_NSIG][RT_NSIG];
    for (int a = 0; a < RT_NSIG; a++)
        for (int b = a; b < RT_NSIG; b++) {
            int64_t acc = 0;
            const int16_t *za = g_z[a], *zb = g_z[b];
            for (int i = 0; i < n; i++) acc += (int32_t)za[i] * zb[i];
            C[a][b] = C[b][a] = (float)acc * (1.0f / 16777216.0f);
        }
    // vektor eigen terbesar (= arah SVD komponen 1) dengan power iteration, warm start dari update sebelumnya
    int iters = g_have_u ? 12 : 60;
    if (!g_have_u) { for (int k = 0; k < RT_NSIG; k++) g_u[k] = 0.25f; g_have_u = 1; }
    for (int it = 0; it < iters; it++) {
        float w[RT_NSIG], nn = 0;
        for (int a = 0; a < RT_NSIG; a++) {
            float acc = 0;
            for (int b = 0; b < RT_NSIG; b++) acc += C[a][b] * g_u[b];
            w[a] = acc;
            nn += acc * acc;
        }
        nn = 1.0f / sqrtf(nn);
        for (int a = 0; a < RT_NSIG; a++) g_u[a] = w[a] * nn;
    }
    int32_t uq[RT_NSIG];
    for (int k = 0; k < RT_NSIG; k++) uq[k] = (int32_t)lrintf(g_u[k] * 16384.0f);
    int32_t *yy = g_w[1];
    int64_t s2 = 0;
    for (int i = 0; i < n; i++) {
        int64_t acc = 0;
        for (int s = 0; s < RT_NSIG; s++) acc += (int64_t)uq[s] * g_z[s][i];
        yy[i] = (int32_t)(acc >> 14);                     // Q12
        int64_t d = yy[i] >> 2;
        s2 += d * d;
    }
    double ysd = sqrt((double)s2 / n) * 4.0;
    int64_t k = ysd >= 1.0 ? (int64_t)llround(4096.0 * 65536.0 / ysd) : 0;
    for (int i = 0; i < n; i++) g_y[i] = sat16((int32_t)(((int64_t)yy[i] * k) >> 16));
    RT_PROF_END(RT_ST_PCA);
    return n;
}

// ------------------------------------------------------------------------------------------------ spektrum
static inline void twiddle(int k, int32_t *c, int32_t *s) {   // W_4096^k = c - i s, k in [0, 2048), Q30
    if (k <= 1024) { *c = g_cos[k]; *s = g_cos[1024 - k]; }
    else { *c = -g_cos[2048 - k]; *s = g_cos[k - 1024]; }
}

static void fft2048(void) {                                     // DIT radix-2 in-place, integer
    for (int i = 1, j = 0; i < FH; i++) {
        int bit = FH >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            int32_t t = g_fre[i]; g_fre[i] = g_fre[j]; g_fre[j] = t;
            t = g_fim[i]; g_fim[i] = g_fim[j]; g_fim[j] = t;
        }
    }
    for (int len = 2; len <= FH; len <<= 1) {
        int half = len >> 1, ts = (FH / len) * 2;              // W_len^k = W_4096^(k * 4096 / len)
        for (int k = 0; k < half; k++) {
            int32_t c, s;
            twiddle(k * ts, &c, &s);
            for (int i = k; i < FH; i += len) {
                int a = i, b = i + half;
                int32_t tr = (int32_t)(((int64_t)g_fre[b] * c + (int64_t)g_fim[b] * s) >> 30);
                int32_t ti = (int32_t)(((int64_t)g_fim[b] * c - (int64_t)g_fre[b] * s) >> 30);
                g_fre[b] = g_fre[a] - tr; g_fim[b] = g_fim[a] - ti;
                g_fre[a] += tr; g_fim[a] += ti;
            }
        }
    }
}

static void spec_bin(int k, int32_t *xr, int32_t *xi) {         // X[k] dari FFT kompleks 2048 (k = 1..2047)
    int32_t ar = g_fre[k], ai = g_fim[k], br = g_fre[FH - k], bi = g_fim[FH - k];
    int32_t er = (ar + br) >> 1, ei = (ai - bi) >> 1, orr = (ai + bi) >> 1, oi = (br - ar) >> 1;
    int32_t c, s;
    twiddle(k, &c, &s);
    *xr = er + (int32_t)(((int64_t)c * orr + (int64_t)s * oi) >> 30);
    *xi = ei + (int32_t)(((int64_t)c * oi - (int64_t)s * orr) >> 30);
}

static int lower_bound(const uint32_t *w, int len, uint32_t v) {
    int lo = 0, hi = len;
    while (lo < hi) { int mid = (lo + hi) >> 1; if (w[mid] < v) lo = mid + 1; else hi = mid; }
    return lo;
}
static void win_insert(uint32_t *w, int len, uint32_t v) {   // sisipkan ke array terurut
    int p = lower_bound(w, len, v);
    for (int i = len; i > p; i--) w[i] = w[i - 1];
    w[p] = v;
}
// ganti nilai lama `old` dengan `v` di window terurut: hanya elemen di antara kedua posisi yang digeser
static void win_replace(uint32_t *w, int len, uint32_t old, uint32_t v) {
    int r = lower_bound(w, len, old);
    if (v >= old) {
        int i = r;
        while (i + 1 < len && w[i + 1] < v) { w[i] = w[i + 1]; i++; }
        w[i] = v;
    } else {
        int i = r;
        while (i > 0 && w[i - 1] > v) { w[i] = w[i - 1]; i--; }
        w[i] = v;
    }
}
static inline uint32_t pclamp(int i) { return g_pow[i < 0 ? 0 : (i >= NB ? NB - 1 : i)]; }

static int32_t log2_q24(uint64_t x) {                           // log2(x), Q24; x > 0
    int e = 63 - __builtin_clzll(x);
    uint64_t m = e >= 31 ? x >> (e - 31) : x << (31 - e);     // [2^31, 2^32)
    uint32_t f = (uint32_t)(m - (1ULL << 31));                  // pecahan Q31
    int idx = f >> 23, fr = (f >> 7) & 0xFFFF;                  // 256 segmen, interpolasi Q16
    int32_t a = g_log2tab[idx], b = g_log2tab[idx + 1];
    return (int32_t)(e * (1 << 24)) + a + (int32_t)(((int64_t)(b - a) * fr) >> 16);
}

// Skor.logp(y[end-338:end]) - uji_realtime_hr.py
static void spectrum(const int16_t *seg) {
    RT_PROF_BEGIN(RT_ST_SPEC);
    int32_t sm = 0;
    for (int i = 0; i < RT_WIN_N; i++) sm += seg[i];
    int32_t m = sm / RT_WIN_N;
    for (int i = 0; i < FH; i++) {                              // z[n] = w[2n] + i w[2n+1], sisanya nol
        int i0 = 2 * i, i1 = 2 * i + 1;
        g_fre[i] = i0 < RT_WIN_N ? (((int32_t)seg[i0] - m) * g_hann[i0]) >> 13 : 0;   // Q14
        g_fim[i] = i1 < RT_WIN_N ? (((int32_t)seg[i1] - m) * g_hann[i1]) >> 13 : 0;
    }
    fft2048();
    // daya |X[k]|^2 ke uint32 dengan geser dinamis (urutan & rasio tetap); dua lintasan supaya tanpa buffer 64 bit
    uint64_t pmax = 0;
    int64_t r0 = (int64_t)g_fre[0] + g_fim[0], r1 = (int64_t)g_fre[0] - g_fim[0];
    uint64_t p0 = (uint64_t)(r0 * r0), pn = (uint64_t)(r1 * r1);
    pmax = p0 > pn ? p0 : pn;
    for (int k = 1; k < FH; k++) {
        int32_t xr, xi;
        spec_bin(k, &xr, &xi);
        uint64_t p = (uint64_t)((int64_t)xr * xr) + (uint64_t)((int64_t)xi * xi);
        if (p > pmax) pmax = p;
    }
    int sh = pmax ? (64 - __builtin_clzll(pmax)) - 32 : 0;
    if (sh < 0) sh = 0;
    g_pow[0] = (uint32_t)(p0 >> sh);
    g_pow[FH] = (uint32_t)(pn >> sh);
    for (int k = 1; k < FH; k++) {
        int32_t xr, xi;
        spec_bin(k, &xr, &xi);
        g_pow[k] = (uint32_t)(((uint64_t)((int64_t)xr * xr) + (uint64_t)((int64_t)xi * xi)) >> sh);
    }
    // scipy.ndimage.median_filter(p, size=291, mode="nearest")
    int h = RT_MED_W / 2, len = 0;
    for (int q = -h; q <= h; q++) win_insert(g_medwin, len++, pclamp(q));
    for (int i = 0; i < NB; i++) {
        g_med[i] = g_medwin[h];
        if (i + 1 < NB) win_replace(g_medwin, len, pclamp(i - h), pclamp(i + h + 1));
    }
    // P = p/med + p2/med2 (Q16), lalu log(P / sum P)
    static uint64_t P[RT_NBIN];
    uint64_t tot = 0;
    for (int i = 0; i < RT_NBIN; i++) {
        int k = RT_K0 + i, k2 = 2 * k;
        uint64_t r1 = ((uint64_t)g_pow[k] << 16) / ((uint64_t)g_med[k] + 1);
        uint64_t r2 = k2 < NB ? ((uint64_t)g_pow[k2] << 16) / ((uint64_t)g_med[k2] + 1) : 0;
        P[i] = r1 + r2 + 1;
        tot += P[i];
    }
    int32_t ltot = log2_q24(tot);
    const float k_ln = 0.69314718f / 16777216.0f;               // Q24 log2 -> ln
    for (int i = 0; i < RT_NBIN; i++) g_logp[i] = (float)(log2_q24(P[i]) - ltot) * k_ln;
    RT_PROF_END(RT_ST_SPEC);
}

// out[j] = max_i (s[i] - c (i - j)^2), O(N) (Felzenszwalb & Huttenlocher 2012, Theory of Computing 8:415)
static void maxplus_quadratic(const float *s, float *out, int n, float c) {
    static int v[RT_NBIN];
    static float z[RT_NBIN + 1], f[RT_NBIN];
    float ic = 1.0f / c;
    for (int i = 0; i < n; i++) f[i] = -s[i] * ic;
    int k = 0;
    v[0] = 0; z[0] = -1e30f; z[1] = 1e30f;
    for (int q = 1; q < n; q++) {
        float sq;
        for (;;) {
            int p = v[k];
            sq = ((f[q] + (float)q * q) - (f[p] + (float)p * p)) / (float)(2 * (q - p));
            if (sq <= z[k]) k--; else break;
        }
        k++;
        v[k] = q; z[k] = sq; z[k + 1] = 1e30f;
    }
    k = 0;
    for (int q = 0; q < n; q++) {
        while (z[k + 1] < q) k++;
        float d = (float)(q - v[k]);
        out[q] = -c * (d * d + f[v[k]]);
    }
}

static int viterbi_step(void) {                                 // ViterbiForward.step
    RT_PROF_BEGIN(RT_ST_VIT);
    if (!g_have_score) {
        memcpy(g_score, g_logp, sizeof g_score);
        g_have_score = 1;
    } else {
        double d = g_bpm[1] - g_bpm[0];
        maxplus_quadratic(g_score, g_score2, RT_NBIN, (float)(0.5 * d * d));
        for (int j = 0; j < RT_NBIN; j++) g_score[j] = g_score2[j] + g_logp[j];
    }
    float mx = g_score[0];
    int arg = 0;
    for (int i = 1; i < RT_NBIN; i++)
        if (g_score[i] > mx) { mx = g_score[i]; arg = i; }
    for (int i = 0; i < RT_NBIN; i++) g_score[i] -= mx;
    RT_PROF_END(RT_ST_VIT);
    return arg;
}

// ------------------------------------------------------------------------------------------------ API
void rt_init(const rt_config *cfg) {
    g_cfg = *cfg;
    if (g_cfg.fe_every < 1) g_cfg.fe_every = 1;
    if (g_cfg.fe_every > MAX_PEND) g_cfg.fe_every = MAX_PEND;
    g_head = g_count = 0;
    g_started = g_have_score = g_have_u = g_step = g_npend = 0;
    const double (*sos[2])[6] = {RT_SOS_HP, RT_SOS_CARD};
    for (int f = 0; f < 2; f++)
        for (int s = 0; s < 2; s++) {
            const double *c = sos[f][s];
            int idx[5] = {0, 1, 2, 4, 5};
            for (int q = 0; q < 5; q++) g_sos[f][s][q] = (int32_t)llround(c[idx[q]] * (double)(1 << Q_CO));
            g_dcg[f][s] = (int32_t)llround((c[0] + c[1] + c[2]) / (c[3] + c[4] + c[5]) * (double)(1 << Q_CO));
        }
    for (int i = 0; i < RT_WIN_N; i++)                          // np.hanning(338), Q15
        g_hann[i] = (int16_t)lround(32767.0 * (0.5 - 0.5 * cos(2.0 * M_PI * i / (RT_WIN_N - 1))));
    for (int k = 0; k <= FH / 2; k++) g_cos[k] = (int32_t)llround(cos(2.0 * M_PI * k / RT_NFFT) * 1073741823.0);
    for (int i = 0; i <= 256; i++) g_log2tab[i] = (int32_t)llround(log2(1.0 + i / 256.0) * 16777216.0);
    double val = 1.0 / (RT_NFFT * (1.0 / RT_FS));               // np.fft.rfftfreq(4096, 1/fs)
    for (int i = 0; i < RT_NBIN; i++) g_bpm[i] = 60.0 * ((RT_K0 + i) * val);
}

static int step_due(double tn, rt_out *out, int max_out) {
    while (g_count > 0 && g_ring[g_head].t < tn - RT_BUF_S) {  // uji_realtime_hr: while t[j0] < tn - BUF_S
        g_head = (g_head + 1) % RT_PAIR_CAP;
        g_count--;
    }
    double tl = g_count ? g_ring[(g_head + g_count - 1) % RT_PAIR_CAP].t : tn;
    g_pend_t[g_npend] = tn;
    g_pend_tl[g_npend] = tl;
    g_npend++;
    if (g_npend < g_cfg.fe_every) return 0;
    int n = frontend();
    double step = 1.0 / RT_FS;
    int k = 0;
    for (int j = 0; j < g_npend; j++) {
        rt_out o = {g_pend_t[j], NAN, -1};
        int e = n ? (int)ceil((g_pend_tl[j] - g_t0buf) / step) : 0;
        if (e > n) e = n;
        if (e >= RT_WIN_N) {
            spectrum(g_y + e - RT_WIN_N);
            int b = viterbi_step();
            o.bin = b;
            o.hr = (float)g_bpm[b];
        }
        if (k < max_out) out[k++] = o;
    }
    g_npend = 0;
    return k;
}

int rt_push(const rt_pair *p, rt_out *out, int max_out) {
    int k = 0;
    if (!g_started) {
        g_started = 1;
        g_t_first = p->t;
        g_next_tn = p->t + RT_BUF_S;
        g_step = 0;
    }
    while (g_next_tn < p->t) {                                  // tnow = t0 + 60 + 0,5 k, dan tnow < t pasang terbaru
        k += step_due(g_next_tn, out + k, max_out - k);
        g_step++;
        g_next_tn = (g_t_first + RT_BUF_S) + g_step * RT_HOP_S;
    }
    if (g_count == RT_PAIR_CAP) {                               // penuh: buang tertua (seharusnya tidak terjadi)
        g_head = (g_head + 1) % RT_PAIR_CAP;
        g_count--;
    }
    g_ring[(g_head + g_count) % RT_PAIR_CAP] = *p;
    g_count++;
    return k;
}

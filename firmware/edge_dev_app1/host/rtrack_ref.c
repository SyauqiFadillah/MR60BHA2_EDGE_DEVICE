// rtrack_ref.c (HANYA host): implementasi acuan rtrack.h - jalur persis Python V2 (fast=0) dan jalur float cepat.
// Jalur persis (cfg.fast = 0): setiap langkah mengikuti kode Python V2 baris demi baris (lib/sigcorr/collection_hrv.py,
// lib/sigcorr/radar_hrv.py, lib/hrv/dsp.py, uji_realtime_hr.py); terbukti identik di P01-P10 (host/validate.py).
// Jalur cepat (cfg.fast = 1): algoritma sama, numerik lebih murah untuk ESP32-C6 tanpa FPU:
//   atan2 CORDIC integer, bobot interpolasi dihitung sekali untuk 16 sinyal, FFT radix-2 real, PCA power iteration,
//   Viterbi distance transform (maks-plus kuadrat, O(N), hasil sama dengan Viterbi penuh).
#include "../rtrack.h"
#include "../rtrack_coef.h"

#include <math.h>
#include <string.h>

#if RT_USE_DOUBLE
#define RSIN sin
#define RCOS cos
#define RATAN2 atan2
#define RLOG log
#define RSQRT sqrt
#define RFLOOR floor
#define RFABS fabs
#else
#define RSIN sinf
#define RCOS cosf
#define RATAN2 atan2f
#define RLOG logf
#define RSQRT sqrtf
#define RFLOOR floorf
#define RFABS fabsf
#endif

#define PI_D 3.14159265358979323846
#define RESP_N 169            // int(12 x 14,1)
#define RESP_HOP 42           // RESP_N // 4
#define RESP_K 8              // harmonik napas
#define RESP_P (1 + 2 * RESP_K)
#define NB (RT_NFFT / 2 + 1)
#define PADMAX 15
#define MAX_PEND 16

typedef struct { rt_real re, im; } cpx;

// ------------------------------------------------------------------------------------------------ state statis
static rt_config g_cfg;
static rt_pair g_ring[RT_PAIR_CAP];
static int g_head, g_count;                 // ring: indeks pasang tertua, jumlah pasang
static double g_t_first, g_next_tn;
static int g_started, g_step;
static double g_pend_t[MAX_PEND], g_pend_tl[MAX_PEND];
static int g_npend;

static rt_real g_x[RT_NSIG][RT_NMAX];       // 16 sinyal di grid (fase -> bersih -> band jantung)
static rt_real g_y[RT_NMAX];                // komponen utama 1
static double g_t0buf;                      // waktu pasang pertama di buffer front-end terakhir
static rt_real g_tmp[6][RT_NMAX + 2 * PADMAX];
static double g_tp[RT_PAIR_CAP];            // waktu pasang di buffer
static rt_real g_ph[RT_PAIR_CAP];           // fase satu sel di buffer
static int16_t g_ij[RT_NMAX];               // jalur cepat: indeks interpolasi per titik grid
static rt_real g_ia[RT_NMAX];               //   dan bobotnya
static rt_real g_u[RT_NSIG];                // jalur cepat: vektor PCA (warm start)
static int g_have_u;
static rt_real g_pow[NB];                   // daya spektrum
static rt_real g_med[NB];                   // median bergerak
static rt_real g_medwin[RT_MED_W];          // window terurut untuk median
static rt_real g_hann_spec[RT_WIN_N];
static rt_real g_hann_resp[RESP_N];
static rt_real g_logp[RT_NBIN];
static rt_real g_score[RT_NBIN], g_score2[RT_NBIN];
static double g_bpm[RT_NBIN];
static int g_have_score;

#if RT_EXACT_PATH
// Hanya untuk validasi di laptop (jalur persis): FFT panjang bebas, least squares napas, Viterbi penuh.
static cpx g_hil[RT_NMAX], g_hil_tw[RT_NMAX], g_hil_in[RT_NMAX];
static int g_hil_tw_n;
static cpx g_fft[RT_NFFT], g_fft_tw[RT_NFFT], g_fft_in[RT_NFFT];
static rt_real g_H[RESP_N][RESP_P];
static rt_real g_qr[RESP_N][RESP_P];
#endif
// Jalur cepat: FFT real 4096 lewat FFT kompleks 2048 in-place + twiddle W_4096^k, k < 2048.
static cpx g_rf[RT_NFFT / 2];
static cpx g_rf_tw[RT_NFFT / 2];

uint32_t rt_static_bytes(void) {
    uint32_t s = (uint32_t)(sizeof g_ring + sizeof g_x + sizeof g_y + sizeof g_tmp + sizeof g_tp + sizeof g_ph +
                            sizeof g_ij + sizeof g_ia + sizeof g_pow + sizeof g_med + sizeof g_medwin +
                            sizeof g_hann_spec + sizeof g_hann_resp + sizeof g_logp + sizeof g_score + sizeof g_score2 +
                            sizeof g_bpm + sizeof g_rf + sizeof g_rf_tw + sizeof g_pend_t + sizeof g_pend_tl);
#if RT_EXACT_PATH
    s += sizeof g_hil + sizeof g_hil_tw + sizeof g_hil_in + sizeof g_fft + sizeof g_fft_tw + sizeof g_fft_in +
         sizeof g_H + sizeof g_qr;
#endif
    return s;
}

// ------------------------------------------------------------------------------------------------ util numpy
static void hanning(rt_real *w, int m) {     // np.hanning
    for (int i = 0; i < m; i++) w[i] = (rt_real)(0.5 - 0.5 * cos(2.0 * PI_D * i / (m - 1)));
}

static void unwrap(rt_real *p, int n) {      // np.unwrap(p), discont = pi, period = 2 pi
    const rt_real pi = (rt_real)PI_D, tpi = (rt_real)(2.0 * PI_D);
    rt_real corr = 0, prev = p[0];
    for (int i = 1; i < n; i++) {
        rt_real cur = p[i];
        rt_real dd = cur - prev;
        prev = cur;
        if (RFABS(dd) >= pi) {               // koreksi hanya bila |dd| >= pi (ph_correct[abs(dd) < pi] = 0)
            rt_real a = dd + pi;
            rt_real md = a - RFLOOR(a / tpi) * tpi;      // np.mod -> [0, 2 pi)
            if (md < 0) md += tpi;
            if (md >= tpi) md -= tpi;
            rt_real ddmod = md - pi;
            if (ddmod == -pi && dd > 0) ddmod = pi;
            corr += ddmod - dd;
        }
        p[i] = cur + corr;
    }
}

// scipy.signal.sosfilt dengan zi (direct form II transposed), in-place
static void sosfilt(const double sos[2][6], rt_real z[2][2], rt_real *x, int n) {
    rt_real c[2][5];
    for (int s = 0; s < 2; s++) {
        c[s][0] = (rt_real)sos[s][0]; c[s][1] = (rt_real)sos[s][1]; c[s][2] = (rt_real)sos[s][2];
        c[s][3] = (rt_real)sos[s][4]; c[s][4] = (rt_real)sos[s][5];
    }
    for (int i = 0; i < n; i++) {
        rt_real v = x[i];
        for (int s = 0; s < 2; s++) {
            rt_real y = c[s][0] * v + z[s][0];
            z[s][0] = c[s][1] * v - c[s][3] * y + z[s][1];
            z[s][1] = c[s][2] * v - c[s][4] * y;
            v = y;
        }
        x[i] = v;
    }
}

// scipy.signal.sosfiltfilt(sos, x), padtype 'odd', padlen = RT_PADLEN_* (dsp.bandpass). out boleh == x.
static void sosfiltfilt(const double sos[2][6], const double zi[2][2], int padlen, const rt_real *x, rt_real *out, int n) {
    rt_real *e = g_tmp[5];
    int ne = n + 2 * padlen;
    for (int i = 0; i < padlen; i++) e[i] = 2 * x[0] - x[padlen - i];
    for (int i = 0; i < n; i++) e[padlen + i] = x[i];
    for (int i = 0; i < padlen; i++) e[padlen + n + i] = 2 * x[n - 1] - x[n - 2 - i];
    rt_real z[2][2];
    for (int s = 0; s < 2; s++)
        for (int k = 0; k < 2; k++) z[s][k] = (rt_real)zi[s][k] * e[0];
    sosfilt(sos, z, e, ne);
    rt_real y0 = e[ne - 1];
    for (int i = 0; i < ne / 2; i++) { rt_real t = e[i]; e[i] = e[ne - 1 - i]; e[ne - 1 - i] = t; }
    for (int s = 0; s < 2; s++)
        for (int k = 0; k < 2; k++) z[s][k] = (rt_real)zi[s][k] * y0;
    sosfilt(sos, z, e, ne);
    for (int i = 0; i < n; i++) out[i] = e[ne - 1 - padlen - i];
}

// ------------------------------------------------------------------------------------------------ CORDIC atan2
// atan2(y, x) untuk input integer, hasil radian (galat < 1e-6 rad setelah normalisasi). ~60 instruksi integer.
static const int32_t CORDIC_TAB[26] = {
    210828714, 124459457, 65760959, 33381290, 16755422, 8385879, 4193963, 2097109, 1048571, 524287, 262144, 131072,
    65536, 32768, 16384, 8192, 4096, 2048, 1024, 512, 256, 128, 64, 32, 16, 8};   // atan(2^-i) * 2^28
#define CORDIC_PI 843314857                                                      // pi * 2^28
static rt_real cordic_atan2(int32_t y, int32_t x) {
    if (x == 0 && y == 0) return 0;
    int32_t ang = 0;
    if (x < 0) { ang = (y >= 0) ? CORDIC_PI : -CORDIC_PI; x = -x; y = -y; }
    uint32_t m = (uint32_t)(x > (y < 0 ? -y : y) ? x : (y < 0 ? -y : y));
    int sh = __builtin_clz(m) - 3;                       // maks(|x|,|y|) ke ~2^28: aman dari overflow (gain 1,65)
    if (sh > 0) { x <<= sh; y <<= sh; } else if (sh < 0) { x >>= -sh; y >>= -sh; }
    for (int i = 0; i < 26; i++) {
        int32_t xs = x >> i, ys = y >> i;
        if (y > 0) { x += ys; y -= xs; ang += CORDIC_TAB[i]; }
        else { x -= ys; y += xs; ang -= CORDIC_TAB[i]; }
    }
    return (rt_real)ang * (rt_real)(1.0 / 268435456.0);
}

// ------------------------------------------------------------------------------------------------ FFT radix-2
// FFT kompleks in-place panjang n (pangkat 2), twiddle tw[k] = exp(-2 pi i k / (n * tstride)), dipakai dengan stride.
static void fft_r2(cpx *a, int n, const cpx *tw, int tstride) {
    for (int i = 1, j = 0; i < n; i++) {                 // bit reversal
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { cpx t = a[i]; a[i] = a[j]; a[j] = t; }
    }
    for (int len = 2; len <= n; len <<= 1) {
        int half = len >> 1, ts = (n / len) * tstride;
        for (int i = 0; i < n; i += len) {
            for (int k = 0; k < half; k++) {
                cpx w = tw[k * ts], u = a[i + k], v = a[i + k + half];
                rt_real vr = v.re * w.re - v.im * w.im, vi = v.re * w.im + v.im * w.re;
                a[i + k].re = u.re + vr; a[i + k].im = u.im + vi;
                a[i + k + half].re = u.re - vr; a[i + k + half].im = u.im - vi;
            }
        }
    }
}

// Daya |rfft(x, 4096)|^2 untuk x[0..m) (sisanya nol) -> g_pow[0..2048]
static void rfft_power(const rt_real *x, int m) {
    const int H = RT_NFFT / 2;
    for (int i = 0; i < H; i++) {
        g_rf[i].re = (2 * i < m) ? x[2 * i] : 0;
        g_rf[i].im = (2 * i + 1 < m) ? x[2 * i + 1] : 0;
    }
    fft_r2(g_rf, H, g_rf_tw, 2);                          // W_2048^k = W_4096^(2k)
    g_pow[0] = (g_rf[0].re + g_rf[0].im) * (g_rf[0].re + g_rf[0].im);
    g_pow[H] = (g_rf[0].re - g_rf[0].im) * (g_rf[0].re - g_rf[0].im);
    for (int k = 1; k < H; k++) {
        cpx a = g_rf[k], b = g_rf[H - k];                 // X[k] = (Z[k] + conj Z[H-k])/2 - i W^k (Z[k] - conj Z[H-k])/2
        rt_real er = (a.re + b.re) * (rt_real)0.5, ei = (a.im - b.im) * (rt_real)0.5;
        rt_real orr = (a.im + b.im) * (rt_real)0.5, oi = (b.re - a.re) * (rt_real)0.5;
        cpx w = g_rf_tw[k];
        rt_real xr = er + w.re * orr - w.im * oi, xi = ei + w.re * oi + w.im * orr;
        g_pow[k] = xr * xr + xi * xi;
    }
}

#if RT_EXACT_PATH
// ------------------------------------------------------------------------------------------------ FFT panjang bebas
// Mixed-radix DIT rekursif untuk N sembarang (Hilbert memakai N = panjang buffer, seperti scipy.signal.hilbert).
static int factorize(int n, int *f) {
    int k = 0;
    while (n % 4 == 0) { f[k++] = 4; n /= 4; }
    while (n % 2 == 0) { f[k++] = 2; n /= 2; }
    for (int p = 3; p * p <= n; p += 2)
        while (n % p == 0) { f[k++] = p; n /= p; }
    if (n > 1) f[k++] = n;
    return k;
}

static void make_tw(cpx *tw, int n) {
    for (int i = 0; i < n; i++) {
        double a = -2.0 * PI_D * i / n;
        tw[i].re = (rt_real)cos(a);
        tw[i].im = (rt_real)sin(a);
    }
}

static cpx g_bfly[64];   // radix terbesar yang didukung (faktor prima <= 63)

static void fft_rec(cpx *out, const cpx *in, int n, int s, const int *fac, const cpx *tw, int ntot) {
    if (n == 1) { out[0] = in[0]; return; }
    int p = fac[0], m = n / p;
    for (int q = 0; q < p; q++) fft_rec(out + q * m, in + q * s, m, s * p, fac + 1, tw, ntot);
    int step = ntot / n;                     // W_n^x = tw[x * step]
    for (int k = 0; k < m; k++) {
        for (int q = 0; q < p; q++) {        // t_q = out[q m + k] * W_n^(q k)
            cpx a = out[q * m + k];
            cpx w = tw[(q * k * step) % ntot];
            g_bfly[q].re = a.re * w.re - a.im * w.im;
            g_bfly[q].im = a.re * w.im + a.im * w.re;
        }
        for (int r = 0; r < p; r++) {        // out[k + m r] = sum_q t_q W_p^(q r)
            rt_real sr = 0, si = 0;
            for (int q = 0; q < p; q++) {
                cpx w = tw[((q * r) % p) * (ntot / p)];
                sr += g_bfly[q].re * w.re - g_bfly[q].im * w.im;
                si += g_bfly[q].re * w.im + g_bfly[q].im * w.re;
            }
            out[k + m * r].re = sr;
            out[k + m * r].im = si;
        }
    }
}

static void fft(cpx *out, const cpx *in, int n, const cpx *tw) {
    int fac[32];
    factorize(n, fac);
    fft_rec(out, in, n, 1, fac, tw, n);
}

// Selesaikan min ||H c - b|| (m x p) dengan QR Householder, kembalikan residual b - H c ke res.
static void lstsq_resid(int m, int p, const rt_real *b, rt_real *res) {
    static rt_real v[RESP_N], c[RESP_P];
    rt_real (*A)[RESP_P] = g_qr;
    memcpy(A, g_H, sizeof(rt_real) * RESP_N * RESP_P);
    for (int i = 0; i < m; i++) res[i] = b[i];
    rt_real diag[RESP_P];
    for (int k = 0; k < p; k++) {
        rt_real nrm = 0;
        for (int i = k; i < m; i++) nrm += A[i][k] * A[i][k];
        nrm = RSQRT(nrm);
        rt_real alpha = A[k][k] > 0 ? -nrm : nrm;
        rt_real vnorm2 = 0;
        for (int i = k; i < m; i++) { v[i] = A[i][k]; }
        v[k] -= alpha;
        for (int i = k; i < m; i++) vnorm2 += v[i] * v[i];
        diag[k] = alpha;
        if (vnorm2 == 0) continue;
        for (int j = k + 1; j < p; j++) {             // A <- (I - 2 v v^T / |v|^2) A
            rt_real d = 0;
            for (int i = k; i < m; i++) d += v[i] * A[i][j];
            d = 2 * d / vnorm2;
            for (int i = k; i < m; i++) A[i][j] -= d * v[i];
        }
        rt_real d = 0;                                 // Q^T b
        for (int i = k; i < m; i++) d += v[i] * res[i];
        d = 2 * d / vnorm2;
        for (int i = k; i < m; i++) res[i] -= d * v[i];
        for (int i = k + 1; i < m; i++) A[i][k] = 0;
        A[k][k] = alpha;
    }
    for (int k = p - 1; k >= 0; k--) {                // c = R^-1 (Q^T b)[0:p]
        rt_real s = res[k];
        for (int j = k + 1; j < p; j++) s -= A[k][j] * c[j];
        c[k] = (diag[k] != 0) ? s / A[k][k] : 0;
    }
    for (int i = 0; i < m; i++) {                     // residual = b - H c
        rt_real s = 0;
        for (int j = 0; j < p; j++) s += g_H[i][j] * c[j];
        res[i] = b[i] - s;
    }
}

// RH.cancel_respiration (sesudah HP): fase napas Hilbert + least squares harmonik, window 12 s, overlap-add
static void cancel_resp_exact(const rt_real *hp, rt_real *out, int n) {
    rt_real *resp = g_tmp[2], *th = g_tmp[3], *acc = g_tmp[4];
    sosfiltfilt(RT_SOS_RESP, RT_ZI_RESP, RT_PADLEN_RESP, hp, resp, n);
    if (g_hil_tw_n != n) { make_tw(g_hil_tw, n); g_hil_tw_n = n; }
    for (int i = 0; i < n; i++) { g_hil_in[i].re = resp[i]; g_hil_in[i].im = 0; }
    fft(g_hil, g_hil_in, n, g_hil_tw);
    for (int i = 0; i < n; i++) {                     // h: 1, 2..., 1 (N genap) / 1, 2... (N ganjil)
        rt_real h;
        if (i == 0) h = 1;
        else if (n % 2 == 0) h = (i < n / 2) ? 2 : (i == n / 2 ? 1 : 0);
        else h = (i < (n + 1) / 2) ? 2 : 0;
        g_hil_in[i].re = g_hil[i].re * h;
        g_hil_in[i].im = -g_hil[i].im * h;            // IFFT via konjugat
    }
    fft(g_hil, g_hil_in, n, g_hil_tw);
    for (int i = 0; i < n; i++) th[i] = RATAN2(-g_hil[i].im / n, g_hil[i].re / n);
    unwrap(th, n);
    for (int i = 0; i < n; i++) { acc[i] = 0; out[i] = 0; }
    int starts[64], ns = 0;
    int last = (n - RESP_N + 1 > 1) ? n - RESP_N + 1 : 1;
    for (int s = 0; s < last; s += RESP_HOP) starts[ns++] = s;
    if (starts[ns - 1] + RESP_N < n) starts[ns++] = n - RESP_N;
    static rt_real res[RESP_N];
    for (int w = 0; w < ns; w++) {
        int s0 = starts[w], m = (s0 + RESP_N <= n) ? RESP_N : n - s0;
        for (int i = 0; i < m; i++) {
            rt_real t = th[s0 + i];
            g_H[i][0] = 1;
            for (int k = 1; k <= RESP_K; k++) {
                g_H[i][2 * k - 1] = RCOS(k * t);
                g_H[i][2 * k] = RSIN(k * t);
            }
        }
        lstsq_resid(m, RESP_P, hp + s0, res);
        for (int i = 0; i < m; i++) {
            out[s0 + i] += g_hann_resp[i] * res[i];
            acc[s0 + i] += g_hann_resp[i];
        }
    }
    for (int i = 0; i < n; i++) out[i] = out[i] / (acc[i] > (rt_real)1e-9 ? acc[i] : (rt_real)1e-9);
}

// Vektor eigen terbesar matriks simetris 16x16 (Jacobi), untuk PCA = SVD komponen 1
static void top_eigvec(double C[RT_NSIG][RT_NSIG], double *u) {
    double V[RT_NSIG][RT_NSIG];
    double scale = 0;
    for (int i = 0; i < RT_NSIG; i++)
        for (int j = 0; j < RT_NSIG; j++) { V[i][j] = (i == j); scale += C[i][j] * C[i][j]; }
    for (int sweep = 0; sweep < 30; sweep++) {
        double off = 0;
        for (int p = 0; p < RT_NSIG; p++)
            for (int q = p + 1; q < RT_NSIG; q++) off += C[p][q] * C[p][q];
        if (off <= 1e-28 * scale) break;
        for (int p = 0; p < RT_NSIG; p++)
            for (int q = p + 1; q < RT_NSIG; q++) {
                if (fabs(C[p][q]) < 1e-300) continue;
                double th = (C[q][q] - C[p][p]) / (2 * C[p][q]);
                double t = (th >= 0 ? 1.0 : -1.0) / (fabs(th) + sqrt(th * th + 1));
                double c = 1 / sqrt(t * t + 1), s = t * c;
                for (int k = 0; k < RT_NSIG; k++) {
                    double ckp = C[k][p], ckq = C[k][q];
                    C[k][p] = c * ckp - s * ckq;
                    C[k][q] = s * ckp + c * ckq;
                }
                for (int k = 0; k < RT_NSIG; k++) {
                    double cpk = C[p][k], cqk = C[q][k];
                    C[p][k] = c * cpk - s * cqk;
                    C[q][k] = s * cpk + c * cqk;
                }
                for (int k = 0; k < RT_NSIG; k++) {
                    double vkp = V[k][p], vkq = V[k][q];
                    V[k][p] = c * vkp - s * vkq;
                    V[k][q] = s * vkp + c * vkq;
                }
            }
    }
    int best = 0;
    for (int i = 1; i < RT_NSIG; i++)
        if (C[i][i] > C[best][best]) best = i;
    for (int k = 0; k < RT_NSIG; k++) u[k] = V[k][best];
}
#endif  // RT_EXACT_PATH

// ------------------------------------------------------------------------------------------------ front-end
// RH.cancel_respiration + CH.cardiac_band untuk satu sinyal x (panjang n), hasil ke out (boleh == x0)
static void clean_signal(const rt_real *x0, rt_real *out, int n) {
    rt_real *x = g_tmp[0], *hp = g_tmp[1];
    double sx = 0, sy = 0, sxx = 0, sxy = 0;             // buang tren linear (np.polyfit derajat 1)
    for (int i = 0; i < n; i++) { sx += i; sy += x0[i]; }
    double mx = sx / n, my = sy / n;
    for (int i = 0; i < n; i++) { sxx += (i - mx) * (i - mx); sxy += (i - mx) * (x0[i] - my); }
    double sl = sxy / sxx, ic = my - sl * mx;
    for (int i = 0; i < n; i++) x[i] = (rt_real)(x0[i] - (sl * i + ic));
    RT_PROF_BEGIN(RT_ST_RESP);
    sosfiltfilt(RT_SOS_HP, RT_ZI_HP, RT_PADLEN_HP, x, hp, n);
    const rt_real *src = hp;
#if RT_EXACT_PATH
    if (g_cfg.resp == 0) { cancel_resp_exact(hp, out, n); src = out; }
#endif
    RT_PROF_END(RT_ST_RESP);
    RT_PROF_BEGIN(RT_ST_CARD);
    sosfiltfilt(RT_SOS_CARD, RT_ZI_CARD, RT_PADLEN_CARD, src, out, n);
    RT_PROF_END(RT_ST_CARD);
}

// CH.phases + CH.fuse_pca untuk semua pasang di ring. Kembalian: panjang grid n (0 bila kurang).
static int frontend(void) {
    int np_ = g_count;
    if (np_ < 2) return 0;
    for (int j = 0; j < np_; j++) g_tp[j] = g_ring[(g_head + j) % RT_PAIR_CAP].t;
    double t0 = g_tp[0], tl = g_tp[np_ - 1];
    double step = 1.0 / RT_FS;
    int n = (int)ceil((tl - t0) / step);                 // np.arange(t0, tl, 1/fs)
    if (n > RT_NMAX) n = RT_NMAX;
    if (n < RESP_N + 2 * PADMAX) return 0;
    double d2 = (t0 + step) - t0;
    g_t0buf = t0;
    RT_PROF_BEGIN(RT_ST_PHASE);
    if (g_cfg.fast) {                                    // bobot interpolasi sama untuk 16 sinyal
        int j = 0;
        for (int i = 0; i < n; i++) {
            double tg = (i == 0) ? t0 : (i == 1 ? t0 + step : t0 + i * d2);
            while (j < np_ - 2 && g_tp[j + 1] <= tg) j++;
            g_ij[i] = (int16_t)j;
            g_ia[i] = (rt_real)((tg - g_tp[j]) / (g_tp[j + 1] - g_tp[j]));
        }
    }
    for (int s = 0; s < RT_NSIG; s++) {
        int row = s / 2, ch = s % 2;                     // urutan (baris, kanal) seperti sorted(sigs)
        int32_t sr = 0, si = 0;
        for (int j = 0; j < np_; j++) {
            const rt_pair *p = &g_ring[(g_head + j) % RT_PAIR_CAP];
            const int16_t *z = ch == 0 ? p->a[row] : p->c[row];
            sr += z[0];
            si += z[1];
        }
        if (g_cfg.fast) {
            // z - mean dalam fixed point Q4, lalu CORDIC
            int32_t mr16 = (int32_t)lround(16.0 * sr / np_), mi16 = (int32_t)lround(16.0 * si / np_);
            for (int j = 0; j < np_; j++) {
                const rt_pair *p = &g_ring[(g_head + j) % RT_PAIR_CAP];
                const int16_t *z = ch == 0 ? p->a[row] : p->c[row];
                g_ph[j] = cordic_atan2(16 * (int32_t)z[1] - mi16, 16 * (int32_t)z[0] - mr16);
            }
            unwrap(g_ph, np_);
            for (int i = 0; i < n; i++) {
                int j = g_ij[i];
                g_x[s][i] = g_ph[j] + g_ia[i] * (g_ph[j + 1] - g_ph[j]);
            }
        } else {
            double mr = (double)sr / np_, mi = (double)si / np_;
            for (int j = 0; j < np_; j++) {
                const rt_pair *p = &g_ring[(g_head + j) % RT_PAIR_CAP];
                const int16_t *z = ch == 0 ? p->a[row] : p->c[row];
                g_ph[j] = RATAN2((rt_real)(z[1] - mi), (rt_real)(z[0] - mr));
            }
            unwrap(g_ph, np_);
            int j = 0;                                   // np.interp(tg, t, ph)
            for (int i = 0; i < n; i++) {
                double tg = (i == 0) ? t0 : (i == 1 ? t0 + step : t0 + i * d2);
                while (j < np_ - 2 && g_tp[j + 1] <= tg) j++;
                double sl = (g_ph[j + 1] - g_ph[j]) / (g_tp[j + 1] - g_tp[j]);
                g_x[s][i] = (rt_real)(sl * (tg - g_tp[j]) + g_ph[j]);
            }
        }
    }
    RT_PROF_END(RT_ST_PHASE);
    for (int s = 0; s < RT_NSIG; s++) clean_signal(g_x[s], g_x[s], n);
    RT_PROF_BEGIN(RT_ST_PCA);
    for (int s = 0; s < RT_NSIG; s++) {                  // standarkan (ddof 0)
        rt_real m = 0, v = 0;
        for (int i = 0; i < n; i++) m += g_x[s][i];
        m /= n;
        for (int i = 0; i < n; i++) v += (g_x[s][i] - m) * (g_x[s][i] - m);
        rt_real sd = RSQRT(v / n) + (rt_real)1e-12, inv = (rt_real)1 / sd;
        if (g_cfg.fast) for (int i = 0; i < n; i++) g_x[s][i] = (g_x[s][i] - m) * inv;
        else for (int i = 0; i < n; i++) g_x[s][i] = (g_x[s][i] - m) / sd;
    }
    rt_real C[RT_NSIG][RT_NSIG], u[RT_NSIG];
    for (int a = 0; a < RT_NSIG; a++)
        for (int b = a; b < RT_NSIG; b++) {
            rt_real acc = 0;
            for (int i = 0; i < n; i++) acc += g_x[a][i] * g_x[b][i];
            C[a][b] = C[b][a] = acc;
        }
    if (g_cfg.fast) {
        // power iteration, warm start dari vektor sebelumnya (vektor eigen terbesar = arah SVD komponen 1)
        if (!g_have_u) { for (int k = 0; k < RT_NSIG; k++) g_u[k] = (rt_real)0.25; g_have_u = 1; }
        for (int it = 0; it < 40; it++) {
            rt_real w[RT_NSIG], nn = 0;
            for (int a = 0; a < RT_NSIG; a++) {
                rt_real acc = 0;
                for (int b = 0; b < RT_NSIG; b++) acc += C[a][b] * g_u[b];
                w[a] = acc;
                nn += acc * acc;
            }
            nn = (rt_real)1 / RSQRT(nn);
            for (int a = 0; a < RT_NSIG; a++) g_u[a] = w[a] * nn;
        }
        for (int k = 0; k < RT_NSIG; k++) u[k] = g_u[k];
    } else {
#if RT_EXACT_PATH
        double Cd[RT_NSIG][RT_NSIG], ud[RT_NSIG];
        for (int a = 0; a < RT_NSIG; a++) {
            for (int b = 0; b < RT_NSIG; b++) {
                double acc = 0;
                for (int i = 0; i < n; i++) acc += (double)g_x[a][i] * g_x[b][i];
                Cd[a][b] = acc;
            }
        }
        top_eigvec(Cd, ud);
        for (int k = 0; k < RT_NSIG; k++) u[k] = (rt_real)ud[k];
#endif
    }
    rt_real ym = 0, yv = 0;
    for (int i = 0; i < n; i++) {
        rt_real acc = 0;
        for (int s = 0; s < RT_NSIG; s++) acc += u[s] * g_x[s][i];
        g_y[i] = acc;
        ym += acc;
    }
    ym /= n;
    for (int i = 0; i < n; i++) yv += (g_y[i] - ym) * (g_y[i] - ym);
    rt_real ysd = RSQRT(yv / n) + (rt_real)1e-12, yinv = (rt_real)1 / ysd;
    if (g_cfg.fast) for (int i = 0; i < n; i++) g_y[i] *= yinv;
    else for (int i = 0; i < n; i++) g_y[i] /= ysd;
    RT_PROF_END(RT_ST_PCA);
    return n;
}

// ------------------------------------------------------------------------------------------------ spektrum
// Daya selalu >= 0, jadi urutan float = urutan pola bit integer (perbandingan murah di CPU tanpa FPU).
static inline uint32_t fbits(rt_real v) {
#if RT_USE_DOUBLE
    float f = (float)v;
#else
    float f = v;
#endif
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}
static void win_insert(rt_real *w, int len, rt_real v) {   // sisipkan v ke array terurut w[0..len)
    int lo = 0, hi = len;
    if (g_cfg.fast) {
        uint32_t bv = fbits(v);
        while (lo < hi) { int mid = (lo + hi) / 2; if (fbits(w[mid]) < bv) lo = mid + 1; else hi = mid; }
    } else {
        while (lo < hi) { int mid = (lo + hi) / 2; if (w[mid] < v) lo = mid + 1; else hi = mid; }
    }
    memmove(w + lo + 1, w + lo, sizeof(rt_real) * (len - lo));
    w[lo] = v;
}
static void win_remove(rt_real *w, int len, rt_real v) {
    int lo = 0, hi = len;
    if (g_cfg.fast) {
        uint32_t bv = fbits(v);
        while (lo < hi) { int mid = (lo + hi) / 2; if (fbits(w[mid]) < bv) lo = mid + 1; else hi = mid; }
    } else {
        while (lo < hi) { int mid = (lo + hi) / 2; if (w[mid] < v) lo = mid + 1; else hi = mid; }
    }
    memmove(w + lo, w + lo + 1, sizeof(rt_real) * (len - lo - 1));
}

static inline rt_real pclamp(int i) { return g_pow[i < 0 ? 0 : (i >= NB ? NB - 1 : i)]; }

// Skor.logp(y[end-338:end]) dari uji_realtime_hr.py
static void spectrum(const rt_real *seg) {
    RT_PROF_BEGIN(RT_ST_SPEC);
    rt_real m = 0;
    for (int i = 0; i < RT_WIN_N; i++) m += seg[i];
    m /= RT_WIN_N;
    static rt_real wseg[RT_WIN_N];
    for (int i = 0; i < RT_WIN_N; i++) wseg[i] = (seg[i] - m) * g_hann_spec[i];
    if (g_cfg.fast) {
        rfft_power(wseg, RT_WIN_N);
    } else {
#if RT_EXACT_PATH
        for (int i = 0; i < RT_NFFT; i++) { g_fft_in[i].re = i < RT_WIN_N ? wseg[i] : 0; g_fft_in[i].im = 0; }
        fft(g_fft, g_fft_in, RT_NFFT, g_fft_tw);
        for (int k = 0; k < NB; k++) g_pow[k] = g_fft[k].re * g_fft[k].re + g_fft[k].im * g_fft[k].im;
#endif
    }
    // scipy.ndimage.median_filter(p, size=291, mode="nearest")
    int h = RT_MED_W / 2, len = 0;
    for (int j = -h; j <= h; j++) win_insert(g_medwin, len++, pclamp(j));
    for (int i = 0; i < NB; i++) {
        g_med[i] = g_medwin[h];
        if (i + 1 < NB) {
            win_remove(g_medwin, len--, pclamp(i - h));
            win_insert(g_medwin, len++, pclamp(i + h + 1));
        }
    }
    rt_real tot = 0;
    static rt_real P[RT_NBIN];
    for (int i = 0; i < RT_NBIN; i++) {
        int k = RT_K0 + i, k2 = 2 * k;
        rt_real p1 = g_pow[k] / (g_med[k] + (rt_real)1e-20);
        rt_real p2 = k2 < NB ? g_pow[k2] / (g_med[k2] + (rt_real)1e-20) : 0;
        P[i] = p1 + p2;
        tot += P[i];
    }
    rt_real den = tot + (rt_real)1e-20, inv = (rt_real)1 / den;
    if (g_cfg.fast) for (int i = 0; i < RT_NBIN; i++) g_logp[i] = RLOG(P[i] * inv + (rt_real)1e-12);
    else for (int i = 0; i < RT_NBIN; i++) g_logp[i] = RLOG(P[i] / den + (rt_real)1e-12);
    RT_PROF_END(RT_ST_SPEC);
}

// Maks-plus dengan penalti kuadrat: out[j] = max_i (s[i] - c (i - j)^2), O(N) (Felzenszwalb & Huttenlocher 2012).
static void maxplus_quadratic(const rt_real *s, rt_real *out, int n, rt_real c) {
    static int v[RT_NBIN];
    static rt_real z[RT_NBIN + 1], f[RT_NBIN];
    rt_real ic = (rt_real)1 / c;
    for (int i = 0; i < n; i++) f[i] = -s[i] * ic;          // min_i f[i] + (j - i)^2
    int k = 0;
    v[0] = 0; z[0] = (rt_real)-1e30; z[1] = (rt_real)1e30;
    for (int q = 1; q < n; q++) {
        rt_real sq;
        for (;;) {
            int p = v[k];
            sq = ((f[q] + (rt_real)q * q) - (f[p] + (rt_real)p * p)) / (rt_real)(2 * (q - p));
            if (sq <= z[k]) k--; else break;
        }
        k++;
        v[k] = q; z[k] = sq; z[k + 1] = (rt_real)1e30;
    }
    k = 0;
    for (int q = 0; q < n; q++) {
        while (z[k + 1] < q) k++;
        rt_real d = (rt_real)(q - v[k]);
        out[q] = -c * (d * d + f[v[k]]);
    }
}

// ViterbiForward.step
static int viterbi_step(void) {
    RT_PROF_BEGIN(RT_ST_VIT);
    if (!g_have_score) {
        memcpy(g_score, g_logp, sizeof g_score);
        g_have_score = 1;
    } else if (g_cfg.fast) {
        double d = g_bpm[1] - g_bpm[0];                      // jarak bin seragam (bpm)
        maxplus_quadratic(g_score, g_score2, RT_NBIN, (rt_real)(0.5 * d * d));
        for (int j = 0; j < RT_NBIN; j++) g_score[j] = g_score2[j] + g_logp[j];
    } else {
        for (int j = 0; j < RT_NBIN; j++) {
            rt_real best = (rt_real)-1e30;
            for (int i = 0; i < RT_NBIN; i++) {
                double d = g_bpm[i] - g_bpm[j];
                rt_real v = g_score[i] + (rt_real)(-0.5 * d * d);
                if (v > best) best = v;
            }
            g_score2[j] = best + g_logp[j];
        }
        memcpy(g_score, g_score2, sizeof g_score);
    }
    rt_real mx = g_score[0];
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
#if !RT_EXACT_PATH
    g_cfg.fast = 1;                                          // firmware: hanya jalur cepat yang dikompilasi
    g_cfg.resp = 1;
#endif
    g_head = g_count = 0;
    g_started = 0;
    g_have_score = 0;
    g_have_u = 0;
    g_step = 0;
    g_npend = 0;
    hanning(g_hann_spec, RT_WIN_N);
    hanning(g_hann_resp, RESP_N);
    for (int k = 0; k < RT_NFFT / 2; k++) {
        double a = -2.0 * PI_D * k / RT_NFFT;
        g_rf_tw[k].re = (rt_real)cos(a);
        g_rf_tw[k].im = (rt_real)sin(a);
    }
#if RT_EXACT_PATH
    g_hil_tw_n = 0;
    make_tw(g_fft_tw, RT_NFFT);
#endif
    double val = 1.0 / (RT_NFFT * (1.0 / RT_FS));            // np.fft.rfftfreq(4096, 1/fs)
    for (int i = 0; i < RT_NBIN; i++) g_bpm[i] = 60.0 * ((RT_K0 + i) * val);
}

// Langkah tn jatuh tempo: catat, dan jalankan front-end + spektrum + Viterbi bila sudah fe_every langkah terkumpul.
static int step_due(double tn, rt_out *out, int max_out) {
    while (g_count > 0 && g_ring[g_head].t < tn - RT_BUF_S) {      // uji_realtime_hr: while t[j0] < tn - BUF_S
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
        // akhir window langkah j = titik grid terakhir sebelum pasang terakhir yang ada pada waktu langkah j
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
    while (g_next_tn < p->t) {                          // tnow = t0 + 60 + 0,5 k, dan tnow < t pasang terbaru
        k += step_due(g_next_tn, out + k, max_out - k);
        g_step++;
        g_next_tn = (g_t_first + RT_BUF_S) + g_step * RT_HOP_S;
    }
    if (g_count == RT_PAIR_CAP) {                       // penuh: buang tertua (seharusnya tidak terjadi)
        g_head = (g_head + 1) % RT_PAIR_CAP;
        g_count--;
    }
    g_ring[(g_head + g_count) % RT_PAIR_CAP] = *p;
    g_count++;
    return k;
}

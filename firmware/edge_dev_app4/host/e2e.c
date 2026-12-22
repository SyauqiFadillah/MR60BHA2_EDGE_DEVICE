// Uji ujung-ke-ujung logika firmware di laptop: replay Pxx.bin -> rtrack (device, fixed-point) -> kondisi
// (jadwal device: pemanasan 180 s, baseline 300 s sejak pasang pertama) -> keputusan label tiap 30 s.
//   host/build/e2e <Pxx.bin>    keluaran CSV ke stdout: t_abs_akhir_window,label,delta_ms,ibi_base_ms,tren_ms_menit,skor_ms
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../kondisi.h"
#include "../rtrack.h"
int main(int argc, char **argv) {
    if (argc < 2) return 2;
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 1;
    char m[4], s[64]; unsigned v, n, nb;
    if (fread(m, 1, 4, f) != 4 || fread(&v, 4, 1, f) != 1 || fread(&n, 4, 1, f) != 1 || fread(&nb, 4, 1, f) != 1 || fread(s, 1, 64, f) != 64) return 3;
    double *t = malloc(n * sizeof *t);
    short (*A)[8][2] = malloc(n * sizeof *A), (*C)[8][2] = malloc(n * sizeof *C);
    if (fread(t, 8, n, f) != n || fread(A, 32, n, f) != n || fread(C, 32, n, f) != n) return 4;
    fclose(f);
    rt_config rc = RT_CONFIG_DEVICE; rt_init(&rc);
    kd_config kc = {180.0, 300.0}; kd_init(&kc);
    rt_out o[16];
    printf("t_akhir,label,delta,ibi_base,tren,skor\n");
    for (unsigned i = 0; i < n; i++) {
        rt_pair p; p.t = t[i]; memcpy(p.a, A[i], 32); memcpy(p.c, C[i], 32);
        int k = rt_push(&p, o, 16);
        for (int j = 0; j < k; j++)
            if (kd_push(o[j].tnow - t[0], o[j].hr)) {
                const kd_status *ks = kd_get();
                printf("%.3f,%d,%.3f,%.3f,%.3f,%.3f\n", ks->label_t + t[0], ks->label, ks->label_delta, ks->ibi_base,
                       ks->label_tren, ks->label_skor);
            }
    }
    return 0;
}

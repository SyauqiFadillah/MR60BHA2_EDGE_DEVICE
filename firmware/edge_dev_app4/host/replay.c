// Replay rekaman (Pxx.bin dari export_sessions.py) melalui rtrack, tulis HR per update ke CSV.
//   make -C host replay && host/replay <Pxx.bin> <out.csv> [fe_every]
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../rtrack.h"

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "pakai: replay <Pxx.bin> <out.csv> [fe_every] [resp] [fast]\n"); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 1; }
    char magic[4];
    uint32_t ver, n, nb;
    char sesi[64];
    if (fread(magic, 1, 4, f) != 4 || memcmp(magic, "RTRP", 4)) { fprintf(stderr, "bukan RTRP\n"); return 1; }
    fread(&ver, 4, 1, f); fread(&n, 4, 1, f); fread(&nb, 4, 1, f); fread(sesi, 1, 64, f);
    double *t = malloc(n * sizeof *t);
    int16_t (*A)[8][2] = malloc(n * sizeof *A), (*C)[8][2] = malloc(n * sizeof *C);
    fread(t, sizeof *t, n, f);
    fread(A, sizeof *A, n, f);
    fread(C, sizeof *C, n, f);
    fclose(f);
    rt_config cfg = {.fe_every = argc > 3 ? atoi(argv[3]) : 1, .resp = argc > 4 ? atoi(argv[4]) : 0, .fast = argc > 5 ? atoi(argv[5]) : 0};
    rt_init(&cfg);
    FILE *o = fopen(argv[2], "w");
    fprintf(o, "tnow,hr,bin\n");
    rt_out out[16];
    clock_t c0 = clock();
    long nupd = 0;
    for (uint32_t i = 0; i < n; i++) {
        rt_pair p;
        p.t = t[i];
        memcpy(p.a, A[i], sizeof p.a);
        memcpy(p.c, C[i], sizeof p.c);
        int k = rt_push(&p, out, 16);
        for (int j = 0; j < k; j++, nupd++) fprintf(o, "%.6f,%.6f,%d\n", out[j].tnow, out[j].hr, out[j].bin);
    }
    fclose(o);
    double sec = (double)(clock() - c0) / CLOCKS_PER_SEC;
    fprintf(stderr, "%s: %u pasang, %ld update, %.1f s CPU laptop (%.2f ms/update), memori statis rtrack %u B\n",
            sesi, n, nupd, sec, 1000 * sec / (nupd ? nupd : 1), rt_static_bytes());
    return 0;
}

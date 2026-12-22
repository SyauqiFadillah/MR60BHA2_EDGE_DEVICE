// Program uji untuk iss_rv32: memutar pasang dari blob Pxx.bin melalui rtrack (float, sama dengan firmware).
// param0 = jumlah pasang yang diputar, param1 = fe_every.
#include <stdint.h>
#include <string.h>
#include "../../rtrack.h"
#define RT_MARK(v) (*(volatile unsigned int *)0x30000000u = (unsigned int)(v))
int main(void) {
    const uint8_t *b = (const uint8_t *)0x40800000u;
    const uint32_t *prm = (const uint32_t *)0x407FFF00u;
    uint32_t n, lim = prm[0];
    memcpy(&n, b + 8, 4);
    if (lim && lim < n) n = lim;
    uint32_t n_all;
    memcpy(&n_all, b + 8, 4);
    const uint8_t *tp = b + 16 + 64;
    const uint8_t *ap = tp + 8 * n_all, *cp = ap + 32 * n_all;
    rt_config cfg = {.fe_every = (int)prm[1]};
    rt_init(&cfg);
    rt_out out[16];
    for (uint32_t i = 0; i < n; i++) {
        rt_pair p;
        memcpy(&p.t, tp + 8 * i, 8);
        memcpy(p.a, ap + 32 * i, 32);
        memcpy(p.c, cp + 32 * i, 32);
        RT_MARK(0x300);
        int k = rt_push(&p, out, 16);
        if (k > 0) RT_MARK(0x400);
    }
    return 0;
}

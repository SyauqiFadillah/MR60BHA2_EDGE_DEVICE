// gfx.c - lihat gfx.h
#include "gfx.h"

static inline int imax(int a, int b) { return a > b ? a : b; }
static inline int imin(int a, int b) { return a < b ? a : b; }

void gfx_fill(gfx_canvas *c, int x, int y, int w, int h, uint16_t col) {
    int x0 = imax(x, c->x0), y0 = imax(y, c->y0);
    int x1 = imin(x + w, c->x0 + c->w), y1 = imin(y + h, c->y0 + c->h);
    for (int yy = y0; yy < y1; yy++) {
        uint16_t *p = c->px + (yy - c->y0) * c->w + (x0 - c->x0);
        for (int xx = x0; xx < x1; xx++) *p++ = col;
    }
}

void gfx_blit(gfx_canvas *c, int x, int y, int w, int h, const uint16_t *src) {
    int x0 = imax(x, c->x0), y0 = imax(y, c->y0);
    int x1 = imin(x + w, c->x0 + c->w), y1 = imin(y + h, c->y0 + c->h);
    for (int yy = y0; yy < y1; yy++) {
        const uint16_t *s = src + (yy - y) * w + (x0 - x);
        uint16_t *p = c->px + (yy - c->y0) * c->w + (x0 - c->x0);
        for (int xx = x0; xx < x1; xx++) *p++ = *s++;
    }
}

static uint32_t isqrt32(uint32_t v) {                    // akar bulat (tanpa FPU)
    uint32_t r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1;
        b >>= 2;
    }
    return r;
}

// Cakupan 0..16 piksel (pusat piksel) terhadap lingkaran berjari-jari r; dx2, dy2 = jarak dalam setengah piksel.
static inline int cover16(int dx2, int dy2, int r) {
    int d16 = (int)isqrt32((uint32_t)(dx2 * dx2 + dy2 * dy2) * 64u);   // jarak x16
    int a = r * 16 - d16 + 8;
    return a < 0 ? 0 : (a > 16 ? 16 : a);
}

static inline void blend_px(gfx_canvas *c, int x, int y, uint16_t col, int a) {
    if (a <= 0 || x < c->x0 || x >= c->x0 + c->w || y < c->y0 || y >= c->y0 + c->h) return;
    uint16_t *p = c->px + (y - c->y0) * c->w + (x - c->x0);
    *p = gfx_blend(col, *p, a);
}

void gfx_round_rect(gfx_canvas *c, int x, int y, int w, int h, int r, uint16_t col) {
    // sudut anti-alias: piksel di kotak sudut dicampur dengan isi canvas sesuai cakupannya (aritmetika bulat)
    if (2 * r > h) r = h / 2;
    if (2 * r > w) r = w / 2;
    gfx_fill(c, x, y + r, w, h - 2 * r, col);
    for (int i = 0; i < r; i++) {
        for (int e = 0; e < 2; e++) {
            int yy = e ? y + h - 1 - i : y + i;
            if (yy < c->y0 || yy >= c->y0 + c->h) continue;
            gfx_fill(c, x + r, yy, w - 2 * r, 1, col);
            int dy2 = 2 * (r - i) - 1;
            for (int j = 0; j < r; j++) {
                int a = cover16(2 * (r - j) - 1, dy2, r);
                if (a >= 16) { gfx_fill(c, x + j, yy, r - j, 1, col); gfx_fill(c, x + w - r, yy, r - j, 1, col); break; }
                blend_px(c, x + j, yy, col, a);
                blend_px(c, x + w - 1 - j, yy, col, a);
            }
        }
    }
}

void gfx_circle(gfx_canvas *c, int cx, int cy, int r, uint16_t col) {
    if (cy + r < c->y0 || cy - r >= c->y0 + c->h) return;
    for (int y = cy - r; y <= cy + r; y++)
        for (int x = cx - r; x <= cx + r; x++)
            blend_px(c, x, y, col, cover16(2 * (x - cx), 2 * (y - cy), r) );
}

void gfx_hline_dash(gfx_canvas *c, int x, int y, int w, int on, int off, uint16_t col) {
    for (int i = 0; i < w; i += on + off) gfx_fill(c, x + i, y, imin(on, w - i), 1, col);
}

uint16_t gfx_blend(uint16_t fg, uint16_t bg, int a) {   // fg, bg urutan kabel; a 0..16
    if (a >= 16) return fg;
    if (a <= 0) return bg;
    uint16_t f = GFX_SWAP(fg), b = GFX_SWAP(bg);
    int fr = f >> 11, fgc = (f >> 5) & 63, fb = f & 31, br = b >> 11, bgc = (b >> 5) & 63, bb = b & 31;
    int r = (fr * a + br * (16 - a) + 8) >> 4, g = (fgc * a + bgc * (16 - a) + 8) >> 4, bl = (fb * a + bb * (16 - a) + 8) >> 4;
    return GFX_SWAP((uint16_t)((r << 11) | (g << 5) | bl));
}

static uint32_t utf8_next(const char **s) {
    const unsigned char *p = (const unsigned char *)*s;
    uint32_t c = p[0];
    int n = 1;
    if (c >= 0xF0) { c = ((c & 7) << 18) | ((p[1] & 63) << 12) | ((p[2] & 63) << 6) | (p[3] & 63); n = 4; }
    else if (c >= 0xE0) { c = ((c & 15) << 12) | ((p[1] & 63) << 6) | (p[2] & 63); n = 3; }
    else if (c >= 0xC0) { c = ((c & 31) << 6) | (p[1] & 63); n = 2; }
    *s += n;
    return c;
}

static const gfx_glyph *find(const gfx_font *f, uint32_t cp) {
    int lo = 0, hi = f->n - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (f->codes[m] == cp) return &f->g[m];
        if (f->codes[m] < cp) lo = m + 1; else hi = m - 1;
    }
    return 0;
}

int gfx_text_width(const gfx_font *f, const char *s) {
    int w = 0;
    while (*s) {
        const gfx_glyph *g = find(f, utf8_next(&s));
        if (g) w += g->adv;
    }
    return w;
}

int gfx_text(gfx_canvas *c, const gfx_font *f, int x, int y, const char *s, uint16_t col) {
    int x_start = x;
    int top = y - f->ascent - 2, bot = y + f->descent + 2;
    if (bot <= c->y0 || top >= c->y0 + c->h) return gfx_text_width(f, s);   // baris di luar band: lewati
    while (*s) {
        const gfx_glyph *g = find(f, utf8_next(&s));
        if (!g) continue;
        int gx = x + g->xo, gy = y + g->yo;
        for (int j = 0; j < g->h; j++) {
            int yy = gy + j;
            if (yy < c->y0 || yy >= c->y0 + c->h) continue;
            uint16_t *row = c->px + (yy - c->y0) * c->w;
            for (int i = 0; i < g->w; i++) {
                int xx = gx + i;
                if (xx < c->x0 || xx >= c->x0 + c->w) continue;
                uint32_t k = (uint32_t)j * g->w + i;
                uint8_t b = f->bits[g->off + k / 2];
                int a = (k & 1) ? (b & 15) : (b >> 4);
                if (!a) continue;
                uint16_t *p = row + (xx - c->x0);
                *p = gfx_blend(col, *p, a + (a >> 3));          // 0..15 -> 0..16
            }
        }
        x += g->adv;
    }
    return x - x_start;
}

int gfx_text_right(gfx_canvas *c, const gfx_font *f, int xr, int y, const char *s, uint16_t col) {
    return gfx_text(c, f, xr - gfx_text_width(f, s), y, s, col);
}

int gfx_text_center(gfx_canvas *c, const gfx_font *f, int xc, int y, const char *s, uint16_t col) {
    return gfx_text(c, f, xc - gfx_text_width(f, s) / 2, y, s, col);
}

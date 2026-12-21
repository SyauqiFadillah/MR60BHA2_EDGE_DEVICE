// gfx: primitif gambar RGB565 ke "canvas" = potongan kecil layar (band), bukan framebuffer penuh.
// Layar ST7796 480x320 x 16 bit = 300 KB, terlalu besar untuk SRAM ESP32-C6 bersama pipeline radar, jadi layar
// digambar per band (mis. 480 x 10 piksel = 9,4 KB) lalu dikirim lewat SPI. Kode C murni: dipakai firmware dan
// simulator laptop (host/sim.c) tanpa perubahan.
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Piksel disimpan dalam urutan kabel SPI (byte tinggi dulu), supaya DMA bisa langsung mengirim buffer.
#define GFX_SWAP(c) ((uint16_t)(((c) >> 8) | ((c) << 8)))
#define GFX_RGB(r, g, b) GFX_SWAP((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

typedef struct {
    uint16_t *px;          // buffer w x h, urutan kabel
    int x0, y0, w, h;      // area layar yang diwakili
} gfx_canvas;

typedef struct { uint32_t off; uint8_t w, h; int8_t xo, yo; uint8_t adv; } gfx_glyph;
typedef struct {
    const uint8_t *bits;   // alpha 4 bit, 2 piksel per byte
    const gfx_glyph *g;
    const uint16_t *codes; // codepoint Unicode terurut
    uint16_t n;
    uint8_t ascent, descent;
} gfx_font;

void gfx_fill(gfx_canvas *c, int x, int y, int w, int h, uint16_t col);
// Persegi bersudut bulat, tepi sudut anti-alias (dicampur dengan isi canvas: gambar latar dulu).
void gfx_round_rect(gfx_canvas *c, int x, int y, int w, int h, int r, uint16_t col);
// Lingkaran anti-alias berpusat di piksel (cx, cy).
void gfx_circle(gfx_canvas *c, int cx, int cy, int r, uint16_t col);
// Salin gambar w x h (urutan kabel, mis. sprite const di flash) ke canvas, terpotong ke batas canvas.
void gfx_blit(gfx_canvas *c, int x, int y, int w, int h, const uint16_t *src);
void gfx_hline_dash(gfx_canvas *c, int x, int y, int w, int on, int off, uint16_t col);
// Teks UTF-8 dengan alpha blending ke isi canvas. y = baseline. Kembalian: lebar (px).
int gfx_text(gfx_canvas *c, const gfx_font *f, int x, int y, const char *s, uint16_t col);
int gfx_text_width(const gfx_font *f, const char *s);
// Rata kanan / tengah terhadap x
int gfx_text_right(gfx_canvas *c, const gfx_font *f, int xr, int y, const char *s, uint16_t col);
int gfx_text_center(gfx_canvas *c, const gfx_font *f, int xc, int y, const char *s, uint16_t col);
uint16_t gfx_blend(uint16_t fg, uint16_t bg, int a16);   // a16: 0..16

#ifdef __cplusplus
}
#endif

// st7796: driver minimal layar TFT ST7796S lewat SPI 4 kabel (ESP-IDF spi_master + DMA), RGB565.
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int st7796_init(void);                                         // 0 = OK
// Tulis persegi piksel (urutan kabel RGB565). Menunggu DMA selesai sebelum kembali (task lain tetap jalan).
void st7796_flush(int x, int y, int w, int h, const uint16_t *px);
void st7796_backlight(int on);
uint32_t st7796_busy_us(void);                                 // total waktu menunggu SPI sejak boot (us)
void st7796_sleep(int on);                                     // 1 = DISPOFF + SLPIN, 0 = SLPOUT + DISPON
#ifdef __cplusplus
}
#endif

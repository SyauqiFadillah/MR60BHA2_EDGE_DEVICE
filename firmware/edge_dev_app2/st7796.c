// st7796.c - lihat st7796.h. Urutan inisialisasi: urutan umum ST7796S (perintah ekstensi F0h, gamma E0h/E1h)
// seperti yang dipakai pustaka TFT populer; nilai gamma/VCOM bergantung panel, sesuaikan bila warna tidak pas.
#include "st7796.h"

#include <string.h>

#include "config.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ui.h"

static spi_device_handle_t g_dev;
static uint32_t g_busy_us;

static void IRAM_ATTR pre_cb(spi_transaction_t *t) { gpio_set_level(LCD_DC_PIN, (int)(intptr_t)t->user); }

static void send(int dc, const uint8_t *d, int n) {
    if (n <= 0) return;
    spi_transaction_t t;
    memset(&t, 0, sizeof t);
    t.length = (size_t)n * 8;
    t.user = (void *)(intptr_t)dc;
    if (n <= 4) { t.flags = SPI_TRANS_USE_TXDATA; memcpy(t.tx_data, d, (size_t)n); }
    else t.tx_buffer = d;
    spi_device_polling_transmit(g_dev, &t);
}

static void cmd(uint8_t c, const uint8_t *d, int n) {
    send(0, &c, 1);
    send(1, d, n);
}

typedef struct { uint8_t c, n; uint8_t d[14]; uint16_t delay_ms; } init_cmd;
static const init_cmd INIT[] = {
    {0x01, 0, {0}, 120},                                        // SWRESET
    {0x11, 0, {0}, 120},                                        // SLPOUT
    {0xF0, 1, {0xC3}, 0},                                       // command set control: buka ekstensi
    {0xF0, 1, {0x96}, 0},
    {0x36, 1, {LCD_MADCTL}, 0},                                 // MADCTL: orientasi + urutan BGR
    {0x3A, 1, {0x55}, 0},                                       // COLMOD: 16 bit/piksel (RGB565)
    {0xB4, 1, {0x01}, 0},                                       // inversi 1-dot
    {0xB6, 3, {0x80, 0x02, 0x3B}, 0},                           // display function control
    {0xE8, 8, {0x40, 0x8A, 0x00, 0x00, 0x29, 0x19, 0xA5, 0x33}, 0},
    {0xC1, 1, {0x06}, 0},
    {0xC2, 1, {0xA7}, 0},
    {0xC5, 1, {0x18}, 0},                                       // VCOM
    {0xE0, 14, {0xF0, 0x09, 0x0B, 0x06, 0x04, 0x15, 0x2F, 0x54, 0x42, 0x3C, 0x17, 0x14, 0x18, 0x1B}, 0},
    {0xE1, 14, {0xE0, 0x09, 0x0B, 0x06, 0x04, 0x03, 0x2B, 0x43, 0x42, 0x3B, 0x16, 0x14, 0x17, 0x1B}, 0},
    {0xF0, 1, {0x3C}, 0},                                       // tutup ekstensi
    {0xF0, 1, {0x69}, 0},
};

int st7796_init(void) {
    gpio_config_t io = {0};
    io.mode = GPIO_MODE_OUTPUT;
    io.pin_bit_mask = 1ULL << LCD_DC_PIN;
    if (LCD_RST_PIN >= 0) io.pin_bit_mask |= 1ULL << LCD_RST_PIN;
    if (LCD_BL_PIN >= 0) io.pin_bit_mask |= 1ULL << LCD_BL_PIN;
    gpio_config(&io);
    st7796_backlight(0);
    spi_bus_config_t bus = {0};
    bus.mosi_io_num = LCD_MOSI_PIN;
    bus.miso_io_num = -1;
    bus.sclk_io_num = LCD_SCK_PIN;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = UI_W * UI_BAND_H * 2 + 16;
    if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) return -1;
    spi_device_interface_config_t dev = {0};
    dev.clock_speed_hz = LCD_SPI_HZ;
    dev.mode = 0;
    dev.spics_io_num = LCD_CS_PIN;
    dev.queue_size = 4;
    dev.pre_cb = pre_cb;
    if (spi_bus_add_device(SPI2_HOST, &dev, &g_dev) != ESP_OK) return -2;
    if (LCD_RST_PIN >= 0) {
        gpio_set_level(LCD_RST_PIN, 0);
        vTaskDelay(pdMS_TO_TICKS(10));
        gpio_set_level(LCD_RST_PIN, 1);
        vTaskDelay(pdMS_TO_TICKS(120));
    }
    for (unsigned i = 0; i < sizeof INIT / sizeof INIT[0]; i++) {
        cmd(INIT[i].c, INIT[i].d, INIT[i].n);
        if (INIT[i].delay_ms) vTaskDelay(pdMS_TO_TICKS(INIT[i].delay_ms));
    }
    if (LCD_INVERT) cmd(0x21, 0, 0);                            // INVON
    cmd(0x29, 0, 0);                                            // DISPON
    vTaskDelay(pdMS_TO_TICKS(20));
    return 0;
}

void st7796_flush(int x, int y, int w, int h, const uint16_t *px) {
    int64_t t0 = esp_timer_get_time();
    uint8_t ca[4] = {(uint8_t)(x >> 8), (uint8_t)x, (uint8_t)((x + w - 1) >> 8), (uint8_t)(x + w - 1)};
    uint8_t ra[4] = {(uint8_t)(y >> 8), (uint8_t)y, (uint8_t)((y + h - 1) >> 8), (uint8_t)(y + h - 1)};
    cmd(0x2A, ca, 4);                                           // CASET
    cmd(0x2B, ra, 4);                                           // RASET
    uint8_t c = 0x2C;                                           // RAMWR
    send(0, &c, 1);
    spi_transaction_t t;
    memset(&t, 0, sizeof t);
    t.length = (size_t)w * h * 16;
    t.tx_buffer = px;
    t.user = (void *)1;
    spi_device_transmit(g_dev, &t);                             // DMA; task menunggu di semaphore (CPU bebas)
    g_busy_us += (uint32_t)(esp_timer_get_time() - t0);
}

void st7796_backlight(int on) {
    if (LCD_BL_PIN >= 0) gpio_set_level(LCD_BL_PIN, on ? 1 : 0);
}

uint32_t st7796_busy_us(void) { return g_busy_us; }

void st7796_sleep(int on) {
    if (on) {
        cmd(0x28, 0, 0);                                        // DISPOFF
        cmd(0x10, 0, 0);                                        // SLPIN
        vTaskDelay(pdMS_TO_TICKS(120));                         // SLPOUT tidak boleh < 120 ms sesudah SLPIN
    } else {
        cmd(0x11, 0, 0);                                        // SLPOUT
        vTaskDelay(pdMS_TO_TICKS(120));
        cmd(0x29, 0, 0);                                        // DISPON
    }
}

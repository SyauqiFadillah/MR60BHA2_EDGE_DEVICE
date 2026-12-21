// config.h - pengaturan firmware edge-dev-app (kit MR60BHA2 + XIAO ESP32-C6 + layar ST7796 4" SPI)
#pragma once

// ------------------------------------------------------------------------------------------------ radar
// Radar di kit: XIAO D6 (GPIO16, TX ke radar RX) dan D7 (GPIO17, RX dari radar TX).
// Aplikasi radar HARUS versi yang di-patch ke 460800 baud (seperti kit studi radar-h10-study, patch
// akkauppi/mr60bha2-internals). Aplikasi resmi Seeed (115200) terlalu lambat untuk tile collection mode.
// Konfigurasi UART1 Radar MR60BHA2 (dialihkan ke GPIO16/GPIO17 via GPIO matrix)
#define RADAR_UART_NUM      1
#define RADAR_TX_PIN        16      // D6 pada XIAO ESP32-C6
#define RADAR_RX_PIN        17      // D7 pada XIAO ESP32-C6
#define RADAR_BAUD          460800
#define RADAR_RX_BUF        16384   // Kapasitas buffer ~0,55 s (2 x 1.033 B x 14,1 pasang/s)
#define RADAR_PAIR_DT_MAX   0.2     // Batas selisih waktu pasangan frame A dan C (< 0,2 s)

// Konfigurasi Antarmuka Layar TFT ST7796S (SPI), Tombol Fisik, dan Buzzer
#define LCD_SCK_PIN         19      // D8 (SPI SCK)
#define LCD_MOSI_PIN        18      // D10 (SPI MOSI)
#define LCD_CS_PIN          2       // D2 (SPI CS)
#define LCD_DC_PIN          22      // D4 (Data/Command)
#define LCD_RST_PIN         21      // D3 (Reset)
#define LCD_BL_PIN          23      // D5 (Backlight PWM)
#define BTN_LEFT_PIN        0       // D0 (Tombol Kiri)
#define BTN_RIGHT_PIN       1       // D1 (Tombol Kanan)
#define BUZZER_PIN          20      // D9 (Buzzer Indikator)
// Clock SPI tulis: datasheet ST7796S tSCYCW >= 66 ns -> maks 15,15 MHz. ESP32-C6 membagi 80 MHz dengan bilangan
// bulat, jadi nilai terdekat yang tidak melebihi batas adalah 80/6 = 13,33 MHz. Banyak modul tetap jalan di
// 26,7-40 MHz, tetapi itu di luar spesifikasi: naikkan hanya setelah diuji (lihat README).
#define LCD_SPI_HZ 13333333
#define LCD_MADCTL 0x88           // MX | BGR: potret 320 x 480 (layar berdiri). Coba 0x88 bila terbalik,
                                  // 0x08 / 0xC8 bila cermin. Landscape lama: 0x28.
#define LCD_INVERT 0              // 1 = kirim INVON (beberapa panel IPS butuh inversi warna)

// ------------------------------------------------------------------------------------------------ protokol device
#define KD_PEMANASAN_S 180.0      // duduk diam sebelum baseline (protokol C8M: adaptasi 3 menit)
#define KD_BASELINE_S 300.0       // baseline 5 menit
#define UI_PERIOD_MS 250          // task layar memeriksa perubahan teks/grafik tiap 250 ms
#define UI_HEART_MS 40            // tick ikon jantung (25 fps); frame 84x84 = 8,7 ms SPI, dikirim hanya bila berubah
#define STAT_PERIOD_MS 5000       // statistik serial tiap 5 s
#define TOMBOL_BOOT_PIN 9         // tombol BOOT XIAO (GPIO9): tekan = ulangi baseline

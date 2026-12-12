# Perangkat *Edge* Pemantau HR Nirsentuh Radar MR60BHA2

Repositori lampiran skripsi **"Implementasi dan Analisis Kinerja Perangkat *Edge* Mandiri Berbasis XIAO ESP32-C6 dan Radar MR60BHA2 untuk Membedakan Kondisi Mengerjakan Tugas Komputer dan Pemulihan"** (Muhammad Syauqi Fadillah, Teknik Komputer, Fakultas Ilmu Komputer, Universitas Brawijaya, 2026).

Perangkat terdiri atas Seeed Studio XIAO ESP32-C6 (RISC-V tanpa FPU), modul radar FMCW 60 GHz Seeed MR60BHA2, layar TFT 4" ST7796S, dua tombol, dan buzzer. Seluruh pengolahan (estimasi HR *fixed-point*, aturan ambang ΔIBI −11,9 ms, layar, dan menu) berjalan di mikrokontroler tanpa laptop.

Isi repositori ini mendukung Bab III–V: kode firmware, alat bantu di laptop, perangkat lunak perekaman dan pengolahan pengujian, data mentah pengujian (ID peserta anonim), serta skrip pembuat gambar.

## Struktur

```text
.
├── firmware/
│   └── edge_dev_app1/          # Firmware Arduino XIAO ESP32-C6 (Bab IV)
│       ├── edge_dev_app1.ino   # task FreeRTOS: radar, dsp, ui, tombol, buzzer
│       ├── config.h            # pin, baud radar, clock SPI, durasi pemanasan/baseline
│       ├── mr60_frame.c/.h     # parser frame radar (tile 0A32/0A34)
│       ├── rtrack.c/.h, rtrack_coef.h   # pipeline HR fixed-point
│       ├── kondisi.c/.h        # baseline IBI dan aturan ambang ΔIBI
│       ├── ui.c/.h, menu.c/.h  # layar Monitor dan menu 2 tombol
│       ├── st7796.c/.h, gfx.c/.h        # driver layar dan primitif grafis
│       ├── fonts.c/.h, heart.c/.h       # aset font dan sprite ikon jantung
│       ├── host/               # alat laptop: simulator layar, simulator instruksi RV32, replay, perekam log board
│       └── radar_patch/        # panduan patch aplikasi radar ke 460800 baud
├── pengujian/
│   ├── uji_langsung/           # uji langsung protokol C8M, 6 peserta (S01–S06) (Bab III–V)
│   ├── uji_daya/               # uji daya per mode dan uji pengosongan powerbank (Bab V)
│   └── uji_kegunaan/           # kuesioner SUS, pertanyaan khusus perangkat, uji tugas T1–T5 (Bab V)
└── gambar/
    ├── bab2/ … bab5/           # skrip Python pembuat gambar + hasil PNG/SVG
    └── bab4/tangkapan_simulator/   # tangkapan layar simulator untuk Gambar 4.6 dan 4.7
```

Penjelasan rinci ada di README tiap folder:
- [`firmware/edge_dev_app1/README.md`](firmware/edge_dev_app1/README.md): perangkat keras, pengkabelan, build/flash, format log serial, alat `host/`.
- [`pengujian/uji_langsung/README.md`](pengujian/uji_langsung/README.md)
- [`pengujian/uji_daya/README.md`](pengujian/uji_daya/README.md)
- [`pengujian/uji_kegunaan/README.md`](pengujian/uji_kegunaan/README.md)
- [`gambar/README.md`](gambar/README.md)

## Replikasi singkat

1. **Perangkat keras dan firmware:** rakit sesuai tabel pin di README firmware, patch radar ke 460800 baud (sekali per kit), lalu compile dan upload `firmware/edge_dev_app1` dengan Arduino IDE (core esp32 3.3.x, board XIAO_ESP32C6).
2. **Uji langsung:** jalankan `pengujian/uji_langsung/rekam_uji_live.py` per peserta, lalu `olah_uji_live.py` untuk tabel ringkasan.
3. **Gambar:** jalankan skrip di `gambar/bab*/` (perintah di `gambar/README.md`).

Kebutuhan Python (3.10+): `pyserial`, `matplotlib`, `numpy`, `pillow`; `scipy` hanya untuk membuat ulang koefisien filter/sprite; `bleak` hanya bila memakai sabuk ECG Polar H10 pada perekaman.

## Data dan privasi

- Peserta hanya dikodekan **S01–S12**. Tidak ada nama, kontak, atau data identitas lain di repositori ini.
- Rekaman peserta penelitian sebelumnya (P01–P10) **tidak** disertakan. Skrip `host/` yang memakai rekaman tersebut (replay, `export_sessions.py`, `validate.py`) dicantumkan agar langkahnya bisa ditelusuri, tetapi memerlukan data dari penelitian sebelumnya.
- Foto layar USB power meter yang menjadi sumber CSV uji daya tidak disertakan karena ukurannya besar; nama file foto tetap tercatat di CSV.

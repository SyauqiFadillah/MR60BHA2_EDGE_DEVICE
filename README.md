# Sistem Tertanam Portabel Radar MR60BHA2 untuk Klasifikasi Beban Kognitif

Repositori lampiran skripsi **"Implementasi Sistem Tertanam Portabel Berbasis Radar Gelombang Milimeter untuk Klasifikasi Beban Kognitif Menggunakan Algoritma Regresi Logistik"** (Muhammad Syauqi Fadillah, Teknik Komputer, Fakultas Ilmu Komputer, Universitas Brawijaya, 2026).

Perangkat terdiri atas Seeed Studio XIAO ESP32-C6 (RISC-V tanpa FPU), modul radar FMCW 60 GHz Seeed MR60BHA2, layar TFT 4" ST7796, dua tombol, dan buzzer. Seluruh pengolahan (estimasi HR *fixed-point*, regresi logistik dua fitur: TUGAS bila ΔIBI + 0,0584 × tren IBI < −15,35 ms, layar, dan menu) berjalan di mikrokontroler tanpa laptop.

Isi repositori ini mendukung Bab III–V: kode firmware, alat bantu di laptop, perangkat lunak perekaman dan pengolahan pengujian, data mentah pengujian (ID peserta anonim), serta skrip pembuat gambar.

## Struktur

```text
.
├── firmware/
│   ├── edge_dev_app2/          # Firmware yang dipakai di skripsi (model 2 fitur) (Bab IV–V)
│   └── edge_dev_app1/          # versi lama (model 1 fitur ΔIBI), tidak dipakai di skripsi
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
│   ├── uji_langsung/           # log serial sesi pengujian edge_dev_app2 di data_live/edge_dev_app2/ (Bab V); S01–S06 = data versi lama
│   └── uji_daya/               # uji daya per mode dan uji pengosongan powerbank (Bab V)
└── gambar/
    ├── bab2/ … bab5/           # skrip Python pembuat gambar + hasil PNG/SVG (sama dengan naskah final)
    └── bab4/foto_layar/        # foto layar asli edge_dev_app2 untuk Gambar 4.6 dan 4.7
```

Penjelasan rinci ada di README tiap folder:
- [`firmware/edge_dev_app2/README.md`](firmware/edge_dev_app2/README.md): perangkat keras, pengkabelan, build/flash, format log serial, alat `host/`.
- [`pengujian/uji_langsung/README.md`](pengujian/uji_langsung/README.md)
- [`pengujian/uji_daya/README.md`](pengujian/uji_daya/README.md)
- [`gambar/README.md`](gambar/README.md)

## Replikasi singkat

1. **Perangkat keras dan firmware:** rakit sesuai tabel pin di README firmware, patch radar ke 460800 baud (sekali per kit), lalu compile dan upload `firmware/edge_dev_app2` dengan Arduino IDE (core esp32 4.0.0, board XIAO_ESP32C6).
2. **Uji kinerja:** buka Serial Monitor Arduino IDE (115200 baud, timestamp aktif), mulai sesi dari menu perangkat, lalu salin seluruh log ke berkas teks seperti `pengujian/uji_langsung/data_live/edge_dev_app2/serial_monitor.txt`.
3. **Gambar:** jalankan skrip di `gambar/bab*/` (perintah di `gambar/README.md`).

Kebutuhan Python (3.10+): `pyserial`, `matplotlib`, `numpy`, `pillow`; `scipy` hanya untuk membuat ulang koefisien filter/sprite; `bleak` hanya bila memakai sabuk ECG Polar H10 pada perekaman.

## Data dan privasi

- Peserta hanya dikodekan **S01–S12**. Tidak ada nama, kontak, atau data identitas lain di repositori ini.
- Rekaman radar P01–P10 dari penelitian penulis bersama Phasya Vigo Khalil Nugroho **tidak** disertakan. Skrip `host/` yang memakai rekaman tersebut (replay, `export_sessions.py`, `validate.py`) dicantumkan agar langkahnya bisa ditelusuri, tetapi memerlukan data dari penelitian bersama tersebut.
- Foto layar USB power meter yang menjadi sumber CSV uji daya tidak disertakan karena ukurannya besar; nama file foto tetap tercatat di CSV.

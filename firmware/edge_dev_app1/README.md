# Firmware `edge_dev_app1`

Firmware Arduino (ESP-IDF/FreeRTOS di bawahnya) untuk **XIAO ESP32-C6** pada kit Seeed MR60BHA2 dengan layar TFT 4" ST7796S. Firmware ini:

- menyalakan *collection mode* radar dan menerima tile 0A32/0A34 lewat UART 460800 baud (±14,1 pasang/s);
- menghitung HR setiap 0,5 s dengan pipeline *fixed-point* (tanpa FPU);
- menghitung baseline IBI pribadi lalu setiap 30 s memberi label **TUGAS** bila ΔIBI 60 s < −11,9 ms, selain itu **PEMULIHAN**;
- menampilkan hasil di layar 320×480 potret, dengan menu 2 tombol dan buzzer;
- mencetak log terstruktur di serial USB 115200 baud.

## Struktur kode

| File | Isi |
|---|---|
| `edge_dev_app1.ino` | `setup()`, task FreeRTOS `radar` (UART + parser), `dsp` (pipeline + klasifikasi), `ui` (layar), `btn` (tombol), `snd` (buzzer), log serial, pengaturan NVS |
| `config.h` | pin, baud radar, clock SPI layar, durasi pemanasan (180 s) dan baseline (300 s) |
| `mr60_frame.c/.h` | parser frame radar dan pemasang pasangan tile |
| `rtrack.c/.h`, `rtrack_coef.h` | pipeline HR: fase (atan2 CORDIC) → buang tren → band-pass biquad Q29 → standarisasi → PCA → spektrum FFT 4096 → Viterbi |
| `kondisi.c/.h` | IBI = 60000/HR, baseline 8 window 60 s, label tiap 30 s |
| `ui.c/.h` | layar Monitor (HR, tren HR ±2 menit, IBI, ΔIBI, kondisi) |
| `menu.c/.h` | Menu awal, Menu sesi, Status sistem, Hasil sesi terakhir, Pengaturan, Tentang |
| `st7796.c/.h`, `gfx.c/.h` | driver SPI ST7796S dan primitif grafis anti-alias (digambar per band 320×15) |
| `fonts.c/.h`, `heart.c/.h` | font bitmap Plus Jakarta Sans dan 9 frame sprite ikon jantung (dibuat oleh `host/gen_font.py` dan `host/gen_heart.py`) |

## Perangkat keras dan pengkabelan

| Komponen | Keterangan |
|---|---|
| XIAO ESP32-C6 | RISC-V RV32IMAC 160 MHz, tanpa FPU, SRAM 512 KB, flash 4 MB |
| Kit MR60BHA2 | radar 60 GHz di D6/D7 (UART); aplikasi radar harus versi 460800 baud (lihat [`radar_patch/`](radar_patch/README.md)) |
| Layar ST7796S 4" | 320×480, SPI 4-line, RGB565, clock tulis 13,33 MHz (batas datasheet 15,15 MHz) |
| 2 tombol | ke GND, `INPUT_PULLUP`, debounce 30 ms |
| Buzzer pasif | PWM LEDC |

| Perangkat | Pin XIAO | GPIO |
|---|---|---|
| Radar TX→RX / RX←TX | D6 / D7 | 16 / 17 |
| Layar SCK | D8 | 19 |
| Layar MOSI | D10 | 18 |
| Layar CS | D2 | 2 |
| Layar DC | D4 | 22 |
| Layar RST | D3 | 21 |
| Layar BL (PWM) | D5 | 23 |
| Tombol KIRI | D0 | 0 |
| Tombol KANAN | D1 | 1 |
| Buzzer (+) | D9 | 20 |
| Tombol BOOT bawaan (ulangi baseline) | – | 9 |

Semua pin bisa diubah di [`config.h`](config.h). MISO dan pin *touch* layar tidak disambung.

## Build dan flash

Kebutuhan: Arduino IDE 2.x (atau `arduino-cli`), **core esp32 by Espressif 3.3.x** (dipakai 3.3.11), board **XIAO_ESP32C6** dengan *USB CDC On Boot: Enabled*.

Arduino IDE: buka `edge_dev_app1/edge_dev_app1.ino`, pilih board XIAO_ESP32C6 dan port, klik **Upload**, buka Serial Monitor 115200.

Terminal (dari folder `firmware/`):

```bash
arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32C6 edge_dev_app1
arduino-cli upload  --fqbn esp32:esp32:XIAO_ESP32C6 -p <PORT> edge_dev_app1
arduino-cli monitor -p <PORT> -c baudrate=115200
```

Bila port tidak ditemukan: tahan **BOOT**, tekan **RESET**, lepas BOOT.

### Cadangkan flash XIAO

Sebelum mem-flash kit lain, cadangkan isi flash (hanya membaca):

```bash
esptool --chip esp32c6 --port <PORT> read-flash 0 0x400000 cadangan_xiao.bin
# mengembalikan:
esptool --chip esp32c6 --port <PORT> write-flash 0 cadangan_xiao.bin
```

## Alur pemakaian

Boot langsung ke **Menu awal** dengan radar OFF. Pilih *Mulai pembacaan* (tahan KANAN), lalu perangkat melewati fase: isi buffer 60 s → pemanasan 3 menit → baseline 5 menit → monitoring (label tiap 30 s).

| Aksi | Di menu | Di layar Monitor |
|---|---|---|
| KIRI / KANAN pendek | pindah pilihan | – |
| KANAN tahan | OK / ubah nilai | buka Menu sesi |
| KIRI tahan | kembali | buka Menu sesi |

- **Menu awal:** Mulai pembacaan · Hasil sesi terakhir · Status sistem · Pengaturan · Layar mati · Tentang.
- **Menu sesi:** Lanjutkan · Ulangi baseline · Status sistem · Pengaturan · Layar mati · Hentikan sesi (aksi penting butuh konfirmasi).
- **Pengaturan** (tersimpan di NVS): kecerahan 10–100%, buzzer ON/OFF, waktu tahan tombol 500/700/1000 ms, layar mati otomatis, mode demo (tidak disimpan; jangan dipakai untuk data penelitian).

## Format log serial (115200 baud)

| Baris | Format | Kapan |
|---|---|---|
| `SESI` | `SESI,MULAI,<jam_esp_s>,demo=<0/1>` / `SESI,STOP,<jam_esp_s>` | mulai/hentikan sesi |
| `HR` | `HR,<t_s>,<hr_bpm>` | tiap 0,5 s mulai detik ke-60 |
| `LBL` | `LBL,<t_s>,<label>,<ΔIBI_ms>,<IBI_base_ms>` (1 = tugas, 0 = pemulihan, −1 = kurang data) | tiap 30 s saat monitoring |
| `ST` | `ST,t=..,cpu=..%,dsp=..%,parse=..%,ui=..%,dsp_upd_avg_ms=..,dsp_upd_max_ms=..,pasang_s=..,hilang=..%,ckerr=..,qdrop=..,heap_bebas=..,heap_min=..,blok_terbesar=..,stack_radar=..,stack_dsp=..,stack_ui=..,spi_busy_ms=..` | tiap 5 s saat membaca |
| `PROF` | `PROF,per_update_Mcyc,fase=..,hp=..,jantung=..,pca=..,spektrum=..,viterbi=..` (juta siklus per update) | tiap 5 s saat membaca |
| lain | `TX,<t>,ON/OFF`, `BASELINE,<t>,ulang`, `LAYAR,MATI/NYALA,<t>` | saat kejadian |

Perintah serial: `b` ulangi baseline, `r` gambar ulang layar, `s` cetak statistik.

## Alat laptop (`host/`)

| File | Fungsi |
|---|---|
| `Makefile` | `make -C host sim` (simulator layar), `make -C host replay`, `make -C host iss` (butuh toolchain `riscv32-esp-elf` dari core esp32) |
| `sim.c`, `viewer.py` | simulator layar: menjalankan `ui.c`, `gfx.c`, `fonts.c`, `heart.c`, `rtrack.c`, `kondisi.c` yang sama dengan firmware; `python3 host/viewer.py` (HR sintetis) |
| `shot.c` | tangkapan layar tanpa GUI (Monitor, Menu, Status, Hasil) dari HR satu sesi uji langsung; sumber Gambar 4.6–4.7 |
| `iss/` | simulator set instruksi RV32IMAC untuk menghitung instruksi per update pipeline (`bench_rv32.c`) dan UI (`bench_ui.c`) |
| `ukur_board.py` | merekam log serial board dan meringkas CPU, heap, stack, waktu update, laju radar (`--port <PORT> --menit 10`) |
| `gen_coef.py`, `gen_font.py`, `gen_heart.py` | membuat ulang `rtrack_coef.h`, `fonts.c/.h`, `heart.c/.h` |
| `rtrack_ref.c`, `replay.c`, `run_variants.sh`, `validate.py`, `e2e.c`, `export_sessions.py` | replay rekaman penelitian sebelumnya (P01–P10) lewat pipeline device untuk menghitung MAE HR terhadap ECG dan BA. **Rekaman tersebut tidak disertakan**; `validate.py` dan `export_sessions.py` juga memerlukan modul dari repositori penelitian sebelumnya |

Contoh membuat tangkapan layar simulator (dari folder `firmware/edge_dev_app1/host`):

```bash
mkdir -p build
cc -O2 -I.. -o build/shot shot.c ../ui.c ../menu.c ../gfx.c ../fonts.c ../heart.c ../kondisi.c -lm
./build/shot ../../../pengujian/uji_langsung/data_live/S01/esp32_hr.csv 1500 build/shot_out
# hasil .ppm; ubah ke PNG, misalnya: python3 -c "from PIL import Image; import sys; [Image.open(f).save(f[:-4]+'.png') for f in sys.argv[1:]]" build/shot_out/*.ppm
```

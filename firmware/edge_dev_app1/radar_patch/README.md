# Patch modul radar MR60BHA2 ke 460800 baud (sekali per kit)

Kit Seeed MR60BHA2 punya **dua prosesor dengan flash terpisah**:

| Prosesor | Firmware | Cara flash |
|---|---|---|
| XIAO ESP32-C6 | edge-dev-app | Arduino IDE / `arduino-cli` (README firmware bagian "Build dan flash") |
| Modul radar (ADT6101P, Cortex-M3) | aplikasi Seeed v1.6.12, **di-patch ke 460800 baud** | panduan ini |

Mem-flash XIAO tidak mengubah radar, dan sebaliknya. Panduan ini hanya perlu dijalankan **sekali per kit**.

## Kenapa perlu

edge-dev-app membaca tile collection mode radar di 460800 baud. Aplikasi resmi Seeed berjalan di 115200 baud dan hanya memberi ±4,9 tile/s, sedangkan pipeline HR butuh ±14 pasang/s. Patch-nya cuma **1 instruksi** (`mov.w r1, #115200` → `#460800`), dari [akkauppi/mr60bha2-internals](https://github.com/akkauppi/mr60bha2-internals) (commit `b4c42a8`, `docs/BAUD_RATE.md`).

## Perlu patch atau tidak?

Flash edge-dev-app dulu (README firmware bagian "Build dan flash"), lalu buka Serial Monitor:
- **Sudah di-patch:** baris `ST,...` menunjukkan `pasang_s` ±14 dan HR muncul mulai detik ke-60. Selesai, panduan ini tidak perlu.
- **Belum di-patch:** `TX,...,ON` berulang tiap 3 s, `pasang_s=0.00`, dan layar menampilkan `RADAR TIDAK ADA DATA`.

Query versi tidak bisa membedakan keduanya: radar yang sudah di-patch tetap melapor `04 01 06 0C`.

## Sebelum mulai

> ⚠️ **Ini menulis flash radar.** Kalau transfer terputus, radar bisa dipulihkan lewat bootloader UART (sudah terbukti). Kalau bootloader-nya sendiri rusak, hanya J-Link (SWD) yang bisa memulihkan. Pakai daya stabil dan jangan cabut USB selama transfer. Lakukan hanya dengan izin pemilik kit.

- **OS:** Linux atau macOS. Tool updater memakai modul `termios`. Di Windows, pakai WSL2 + `usbipd-win` untuk meneruskan port USB XIAO, atau minta orang dengan Linux/macOS mem-patch kitnya sekali.
- **Port:** macOS `/dev/cu.usbmodem…`, Linux `/dev/ttyACM0`. Cek dengan `python3 -m serial.tools.list_ports -v` (XIAO = vendor ID `303A`).
- **arduino-cli:** sudah ada di dalam Arduino IDE (`/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli` di macOS), atau pasang sendiri. Core esp32 3.3.x: sketch passthrough di bawah ter-compile di 3.3.11 (versi edge-dev-app) dan di 3.3.3. Transfer yang sudah terbukti memakai build 3.3.3.
- **Cadangkan flash XIAO** (hanya membaca), supaya firmware lama kit bisa dikembalikan. Perintahnya ada di README firmware bagian "Cadangkan flash XIAO".

## Langkah

Semua dari folder ini (`firmware/edge_dev_app1/radar_patch`). Ganti `PORT` dengan port kit.

```bash
cd firmware/edge_dev_app1/radar_patch
```

**0. Alat.** venv khusus berisi versi yang sama dengan uji di kit studi (xmodem harus persis 0.4.5; tool menolak versi lain):

```bash
python3 -m venv .venv && .venv/bin/pip install pyserial==3.5 xmodem==0.4.5 esptool==5.6.0
```

```bash
git clone https://github.com/akkauppi/mr60bha2-internals && git -C mr60bha2-internals checkout b4c42a8
```

```bash
PORT=/dev/cu.usbmodem101; R=mr60bha2-internals; CLI=arduino-cli
```

(Kalau `arduino-cli` belum ada di PATH, isi `CLI` dengan path di dalam Arduino IDE di atas.)

**1. Unduh image resmi Seeed dan cek hash-nya.** Hasilnya harus `10906046…ec3d`:

```bash
mkdir -p $R/vendor/experimental && curl -L -o $R/vendor/MR60BHA2_eeprom_1.6.12.bin https://files.seeedstudio.com/wiki/mmwave-for-xiao/mr60/firmware/MR60BHA2_eeprom_1.6.12.bin
```

```bash
shasum -a 256 $R/vendor/MR60BHA2_eeprom_1.6.12.bin
```

(Di Linux: `sha256sum`.)

**2. Buat image patch dan manifest** dengan builder akkauppi, lalu cek silang dengan `make_baud460800.py` di folder ini. Kedua hash harus `023cb696…f79ff`:

```bash
.venv/bin/python $R/tools/build_baud_firmware.py $R/vendor/MR60BHA2_eeprom_1.6.12.bin --baud 460800 --output $R/vendor/experimental/baud460800.bin
```

```bash
.venv/bin/python make_baud460800.py $R/vendor/MR60BHA2_eeprom_1.6.12.bin cek_460800.bin
```

```bash
shasum -a 256 $R/vendor/experimental/baud460800.bin cek_460800.bin
```

`make_baud460800.py` hanya mau membuat file dari image resmi yang hash-nya cocok, dan menolak kalau hasilnya tidak sama dengan hash yang dipublikasikan.

**3. Pasang bridge sementara di XIAO** (meneruskan USB ke UART radar):

```bash
"$CLI" compile --fqbn 'esp32:esp32:XIAO_ESP32C6:CDCOnBoot=cdc,EraseFlash=none' --build-path build/ota-passthrough $R/firmware/ota_passthrough
```

```bash
"$CLI" upload -p $PORT --fqbn 'esp32:esp32:XIAO_ESP32C6:CDCOnBoot=cdc,EraseFlash=none' --input-dir build/ota-passthrough
```

**4. Transfer ke radar.** Tool mengecek versi, mengirim perintah masuk bootloader (`0x3000`), lalu mengirim 331 blok XMODEM. Jangan cabut USB sampai selesai:

```bash
.venv/bin/python $R/tools/update_radar_experimental.py --port $PORT --firmware $R/vendor/experimental/baud460800.bin --manifest $R/vendor/experimental/baud460800.bin.json --running-application-baud 115200 --output-dir update-$(date +%Y%m%d-%H%M%S) --session radar-update
```

Transkrip transfer tersimpan di folder `update-…`. Di kit studi hasilnya 331/331 blok, 0 error.

**5. Flash edge-dev-app kembali ke XIAO** (README firmware bagian "Build dan flash") dan cek: `pasang_s` di baris `ST` harus ±14, dan HR muncul mulai detik ke-60.

## Kembali ke aplikasi resmi (115200)

Compile `$R/firmware/baud_transition_passthrough` dengan `--build-property compiler.cpp.extra_flags=-DMR60_APPLICATION_BAUD=460800UL`, upload ke XIAO, lalu jalankan `$R/tools/update_radar_official.py --firmware $R/vendor/MR60BHA2_eeprom_1.6.12.bin --force-reinstall-target …` (lihat `--help` dan `docs/FIRMWARE_UPDATE.md` di repo akkauppi). Setelah itu edge-dev-app tidak bisa membaca radar lagi, karena firmware ini hanya memakai 460800.

## Yang tidak ikut di repo

Image Seeed, image hasil patch, clone akkauppi, venv, build passthrough, dan transkrip transfer diunduh atau dibuat saat langkah di atas dijalankan. Semuanya ada di `.gitignore` folder ini.

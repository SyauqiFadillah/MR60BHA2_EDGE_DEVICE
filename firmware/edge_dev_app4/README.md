# edge_dev_app4: pengujian kinerja tanpa Serial Monitor (rekam ke RAM)

**edge_dev_app4 (22 Desember 2026) = salinan `edge_dev_app3` + rekaman log di RAM.** Logika HR, klasifikasi, layar, dan menu tidak berubah; yang beda cuma `edge_dev_app4.ino`.

**Kenapa:** selama Serial Monitor terbuka, laptop terus mengirim token IN ke USB Serial/JTAG ESP32-C6. Core esp32 4.0.0 (`HWCDC.cpp`, interrupt `TOKEN_REC_IN_EP1`) melayani tiap token dengan interrupt, sehingga CPU dan siklus yang terukur ikut membengkak (±82% saat Serial Monitor terbuka vs ±37% tanpa). Di versi ini log tidak dicetak selama sesi, jadi pengukuran bebas beban itu.

Cara kerja:
- Saat sesi dimulai, semua log (`ST`, `PROF`, `LAT`, `LBL`, `SESI`, `MODE`, `TUGAS`) disimpan di RAM (buffer ±83 KB dari heap), bukan dicetak. Baris `HR` tidak direkam (`LAT` sudah memuat waktu tiap pembaruan HR).
- Jadwal otomatis (detik sesi): buzzer ALERT di **720 s** (mulai tugas) dan **960 s** (selesai tugas); mode layar diam otomatis **720–1020 s**.
- Di **1200 s** (atau saat sesi dihentikan lebih awal), rekaman ditutup, disimpan ke flash (`LittleFS /rekam.bin`), lalu buzzer bunyi "simpan". Rekaman di flash tetap ada walau board ter-reset/dicabut, dan ditimpa saat rekaman berikutnya selesai.
- Ketik **`d`** di Serial Monitor untuk mencetak rekaman dengan format baris yang sama seperti app3 (diawali `# REKAM MULAI`, diakhiri `# REKAM SELESAI`).
- `heap_bebas`/`heap_min` di `ST` sudah termasuk buffer rekaman; ukurannya dicetak di baris `# rekam,buffer=...`.

Langkah rekam (±22 menit):
1. Upload firmware ini. Partition scheme harus punya SPIFFS/LittleFS (bawaan "Default 4MB with spiffs"). Setelah upload, **tutup Serial Monitor**.
2. Colok ke laptop (atau powerbank), Serial Monitor tetap **tertutup**. Mulai pembacaan dari menu, duduk santai di depan radar.
3. Bunyi pertama (menit 12) = mulai kerjakan tugas, layar otomatis diam. Bunyi kedua (menit 16) = selesai tugas, duduk santai lagi. Layar kembali normal di menit 17.
4. Bunyi "simpan" di menit 20 = selesai. Baru buka Serial Monitor (115200), ketik `d`, salin seluruh isinya ke `serial_monitor.txt`.
5. Ringkasan: `python3 pengujian/uji_langsung/data_live/edge_dev_app4/analisis.py serial_monitor.txt`.

---

# edge_dev_app2: klasifikasi tugas vs pemulihan real-time (regresi logistik 2 fitur) di kit MR60BHA2 + layar ST7796

**edge_dev_app3 (21 Desember 2026) = salinan `edge_dev_app2` + alat ukur untuk pengujian kinerja.** Logika HR dan klasifikasi tidak berubah; yang beda cuma `edge_dev_app3.ino`:
- **Log latensi per tahap** tiap update HR (0,5 s): `LAT,<t_s>,<antri_ms>,<hr_ms>,<kls_us>,<tunggu_layar_ms>,<gambar_ms>,<total_ms>,<diam>`
  - antri = frame radar diterima → task dsp mulai; hr = `rt_push` (HR track); kls = `kd_push` (fitur + regresi logistik, dalam µs);
  - tunggu_layar = klasifikasi selesai → task ui mulai menggambar (siklus 250 ms); gambar = render + SPI;
  - total = frame radar diterima → layar selesai digambar (saat layar diam: sampai klasifikasi selesai).
- **Mode layar diam**: kirim `l` lewat Serial Monitor saat membaca. Layar tetap menyala dengan gambar terakhir, tetapi tidak ada render/SPI; radar, HR, klasifikasi, dan log tetap jalan. Kirim `l` lagi untuk kembali normal. Pergantian mode tercatat `MODE,DIAM,<0|1>,<t_s>`, dan baris `ST` diakhiri `diam=<0|1>`. Dipakai untuk menguji apakah selisih siklus per update (PROF) antara versi tanpa antarmuka dan versi lengkap disebabkan oleh task ui.

Protokol uji yang disarankan (satu sesi ±20 menit, Serial Monitor 115200, simpan seluruh isinya):
1. 0–12 menit: layar normal, duduk santai (keputusan pertama di detik 540).
2. 12–16 menit: kirim `l` (layar diam), tetap duduk santai.
3. 16–20 menit: kirim `l` lagi (layar normal), kerjakan tugas kognitif (misalnya hitung mundur 7 dari 1000).


Firmware Arduino (ESP-IDF di bawahnya) untuk **XIAO ESP32-C6** di kit Seeed MR60BHA2 (layar dipasang potret di enclosure). Firmware ini:
- menyalakan **collection mode** radar dan menerima tile 0A32/0A34 lewat UART 460800 baud;
- menghitung **HR track real-time** setiap 0,5 s;
- mengklasifikasikan **tugas vs pemulihan** dari dua fitur IBI 60 s, yaitu **ΔIBI** terhadap baseline pribadi dan **tren IBI**, dengan regresi logistik 2 fitur (§3);
- menampilkan hasilnya di layar **TFT 4" ST7796 (320×480 potret, SPI)** dan mencatatnya di serial USB;
- punya **menu dengan 2 tombol** (kiri/kanan) dan **buzzer** untuk umpan balik; sesi pembacaan dimulai dan dihentikan dari menu (§2.1).

**Beda dengan `edge_dev_app1` (20 Desember 2026):** folder ini salinan `edge_dev_app1` yang aturan keputusannya diganti ke model 2 fitur dari Phasya (repo `xiao-display-monitor`, `edge-dev-app`, 19 Des 2026).
- Lama: TUGAS bila ΔIBI < −11,9 ms (regresi logistik 1 fitur).
- Baru: TUGAS bila **skor = ΔIBI + 0,0584 × tren < −15,35 ms** (regresi logistik 2 fitur, peluang tugas > 0,5).
- File yang berubah:
  - `kondisi.c/h`: diambil persis dari repo Phasya. Konstanta `KD_BOBOT_TREN` dan `KD_BATAS_MS` menggantikan `KD_AMBANG_MS`;
  - `ui.c/h`: gauge kartu ΔIBI menampilkan skor dengan garis di −15,35; teks "thr −11,9" diganti "tren N/mnt"; field `tren_live`, `skor_live`, `batas_ms`;
  - `edge_dev_app2.ino`: baris `LBL` bertambah 2 kolom (tren, skor); 5 kolom pertama tetap;
  - `menu.c/h`: riwayat *Hasil sesi terakhir* menampilkan skor (bukan ΔIBI); layar *Tentang* menampilkan "Batas skor tugas";
  - `host/sim.c`, `host/iss/bench_ui.c`, `host/e2e.c`: disesuaikan dengan field baru.
- Yang **tidak** berubah: pipeline HR (`rtrack.c` dan seterusnya), jadwal fase, label PEMULIHAN, menu, tombol, buzzer, pin, dan layar lain.
- Sudah dicek: `kondisi.c`, `ui.c`, `menu.c` lolos cek syntax gcc; simulator layar dan `e2e` bisa di-build; tes HR sintetis memberi keputusan pertama di detik ke-540.
- **Belum:** compile Arduino untuk ESP32-C6 dan dijalankan di board. Semua angka di §1 masih dari firmware lama (`edge_dev_app1`/2 Des).

Status 12 Desember 2026 (warisan `edge_dev_app1`):
- **Sudah:**
  - dikompilasi untuk XIAO ESP32-C6;
  - diuji di laptop dengan replay rekaman P01–P10;
  - **dijalankan 11 menit di kit MR60BHA2 asli** (2 Des), dengan radar 460800 baud dan tanpa layar terpasang (SPI tetap mengirim); hasilnya di §1;
  - ditambah menu, 2 tombol, buzzer, layar mati (sleep), pengaturan tersimpan di NVS, dan mode demo.
- **Belum:**
  - diuji live bersama ECG;
  - **angka §1 diukur sebelum menu/tombol/buzzer ditambahkan** (stack task ui sekarang 8 KB, ada task `btn` dan `snd`). Ukur ulang dengan `host/ukur_board.py`.

  Lihat [Langkah berikut](#langkah-berikut).

## 1. Jawaban singkat: bisakah dijalankan di ESP32-C6?

**Bisa, dengan satu penyederhanaan algoritma.** V2 persis seperti Python tidak bisa jalan real-time di C6.

| Versi | Instruksi RISC-V per update 0,5 s | Kebutuhan vs 160 MHz | Hasil |
|---|---|---|---|
| V2 persis, float (soft-float) | ±14.900 juta | ±190× terlalu berat | tidak mungkin |
| V2 tanpa least squares napas, float | ±204 juta | ±2,6× terlalu berat | tidak mungkin |
| **Device: tanpa least squares napas, fixed-point** | **±20,0 juta (maks 21,7)** | **diukur di board: 33% CPU** | **dipakai** |

Penyebab utamanya: **ESP32-C6 tidak punya FPU** (RV32IMAC, terlihat dari flag build `-march=rv32imac`). Setiap operasi float dikerjakan software, ±100 instruksi per operasi. Karena itu:
- pembuangan napas dengan least squares (16 sinyal × 18 window × 17 regresor) dibuang;
- filter, PCA, dan FFT diganti aritmetika integer.

### Hasil ukur di board (kit MR60BHA2, 2 Des 2026, 11 menit, `host/ukur_board.py`)

| Ukuran | Taksiran sebelum di board | **Diukur di board** |
|---|---|---|
| CPU total (100% − task IDLE FreeRTOS) | 27–44% | **33,3% rata-rata, maks 36,0%** |
| — task dsp (pipeline) | – | 30,0% |
| — parse UART | – | 0,3% |
| — render UI | ±1,6% | 0,3% (layar belum terpasang) |
| Waktu satu update pipeline (jatah 500 ms) | 136–204 ms | **149,6 ms rata-rata, maks 152,8 ms** |
| Siklus per update per tahap (juta) | instruksi ISS: 5,5 / 2,9 / 2,9 / 2,3 / 4,2 / 0,9 | fase 7,22 · HP 3,39 · band jantung 3,40 · PCA 2,35 · spektrum 4,66 · Viterbi 1,04 (total ±23,9 juta siklus, CPI efektif ±1,2) |
| Heap bebas | ±115 KB | **186,3 KB** (minimum sejak boot 181,7 KB; blok terbesar 167,9 KB) |
| Sisa stack (dari ukuran task) | – | radar 2.116 / 4.096 B · dsp 3.892 / 6.144 B · ui 3.848 / 6.144 B |
| Laju tile radar | 14,1 pasang/s | **14,21 pasang/s, 0% hilang, 0 antrian penuh** (1 checksum error saat boot) |
| Waktu bus SPI layar | 4–7% | ±6% |
| Keluaran | – | 1.258 update HR (0,5 s) dan 5 label (mulai detik ke-540) |

Heap ternyata lebih lega dari taksiran, karena ESP-IDF menambahkan region SRAM lain di luar `sram_seg` ke heap saat boot. Label pada uji ini hanya menunjukkan bahwa alurnya jalan; tidak ada acuan ECG.

### Perkiraan pemakaian resource saat berjalan (sebelum diukur)

| Resource | Kapasitas | Dipakai | Sisa |
|---|---|---|---|
| Flash (partisi app, flash 4 MB) | 1.310.720 B | **513.464 B (39%)**, termasuk sprite jantung 124 KB dan font 62 KB | ±779 KB |
| SRAM segmen aplikasi (`sram_seg` 0x40800000–0x4086E610) | 452.112 B (441,5 KB) | **statis 279.488 B (272,9 KB)**: kode di RAM 51,8 KB, data 8,0 KB, bss 213,1 KB | **heap awal 172.624 B (168,6 KB)** |
| Heap saat berjalan (taksiran; diukur: 186,3 KB bebas) | 168,6 KB | ±54 KB: stack task ±30 KB (radar 4, dsp 6, ui 6, loop 8, idle + esp_timer ±5), buffer UART RX 16 KB, queue 2,5 KB, driver SPI/USB ±5 KB. **Versi menu menambah ±6 KB stack** (ui 8 KB = +2, btn 2, snd 2) **dan 9,4 KB SRAM statis** (buffer band menu `g_mb`) | **±115 KB bebas** (sebelum menu) |
| CPU 160 MHz | 160 juta siklus/s | ±44–47 juta instruksi/s: pipeline 40–43, UI ±2,6, UART + log ±1 | **±27–44%** (CPI 1,0–1,5; build Arduino `-Os` bisa menambah 10–20%) |
| Update terberat pipeline | 500 ms per langkah | 21,7 juta instruksi = 136–204 ms | muat |
| Bus SPI layar @ 13,33 MHz | 1,67 MB/s | rata-rata 62–74 KB/s (4–5% waktu bus); update tipikal 13 KB = 8,7 ms; terberat (ganti fase) ±95 ms | muat |

Asal angka:
- **Flash/SRAM** dari ELF hasil build (`riscv32-esp-elf-nm`: `_iram_end`, `_data_end`, `_heap_start`) dan `ld/memory.ld` ESP32-C6 di Arduino core 3.3.11.
- **CPU** dari simulator instruksi `host/iss`. Simulator menghitung instruksi, bukan siklus; siklus sebenarnya bergantung CPI dan cache flash.
- **SPI** dari simulator layar `host/sim.c`.

Angka pasti di board tercetak otomatis di log serial:
- `# edge-dev-app: ... heap bebas`;
- baris `ST`: `cpu=`, `heap_bebas=`, `heap_min=`, `stack_*`, `dsp_upd_max_ms=`;
- baris `PROF`: siklus per tahap.

Penyumbang SRAM statis terbesar:

| Simbol | Ukuran | Isi |
|---|---|---|
| `g_ring` | 64,8 KB | 900 pasang tile, buffer 60 s |
| `g_z` | 28,8 KB | 16 sinyal band jantung, int16 |
| `g_fre`/`g_fim` | 16 KB | FFT |
| `g_w` | 10,9 KB | buffer kerja filter |
| `g_band` | 9,4 KB | band layar |
| `g_pow`/`g_med` | 16 KB | spektrum dan median |

## 2. Perangkat keras

| Komponen | Spesifikasi yang dipakai | Sumber |
|---|---|---|
| XIAO ESP32-C6 | Core HP RISC-V 160 MHz, single core, RV32IMAC (tanpa FPU); core LP 20 MHz (tidak dipakai); SRAM 512 KB; flash 4 MB; 1× SPI | [Seeed wiki XIAO ESP32C6](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/), flag build Arduino core (`esp32c6-libs/flags`) |
| Kit MR60BHA2 | Radar 60 GHz di D6/D7 (UART); LED WS2812 di D1; sensor cahaya BH1750 (I2C); port Grove D0/D10; catu 5 V/1 A, ±0,8 W aktif | [Seeed wiki kit MR60BHA2](https://wiki.seeedstudio.com/getting_started_with_mr60bha2_mmwave_kit/) |
| Aplikasi radar | Versi yang di-patch ke **460800 baud** (patch akkauppi/mr60bha2-internals, sama dengan kit studi radar-h10-study). Aplikasi resmi berjalan di 115200, terlalu lambat untuk tile (±29 KB/s) | `radar-h10-study/firmware/radar/` |
| Layar ST7796S 4" | 320RGB×480; GRAM 18 bit; antarmuka 4-line SPI; warna 16 bit (RGB565, COLMOD 0x55) atau 18 bit; siklus clock tulis ≥ 66 ns (**maks 15,15 MHz**), baca ≥ 150 ns; refresh panel bawaan ±60 Hz (FRMCTR1) | [Datasheet ST7796S V1.0](https://dl.espressif.com/dl/schematics/ST7796S_SPEC_V1.0.pdf) §7.4.3, §9.2.32, §9.3.2 |
| 2 push button | tombol biasa ke GND, pull-up internal (`INPUT_PULLUP`), debounce 30 ms di software | – |
| Buzzer | buzzer **pasif** (nada dibuat PWM LEDC `ledcWriteTone`); buzzer aktif hanya akan berbunyi satu nada | – |

### Kabel (BELUM diverifikasi di papan kit)

Semua pin ada di [`config.h`](config.h). Yang sudah dipakai kit: D1 (WS2812), D4/D5 (I2C BH1750), D6/D7 (radar).

| Perangkat | XIAO | GPIO | Catatan |
|---|---|---|---|
| Layar SCK | D8 | 19 | SPI clock |
| Layar MOSI (SDI) | D10 | 18 | juga ada di port Grove kit |
| Layar CS | D2 | 2 | |
| Layar DC (RS) | D4 | 22 | berbagi jalur dengan SDA BH1750 kit (sensor tidak dipakai) |
| Layar RST | D3 | 21 | `LCD_RST_PIN -1` bila diikat ke 3V3 |
| Layar BL (LED) | D5 | 23 | PWM 5 kHz 8 bit (kecerahan dari menu); berbagi jalur dengan SCL BH1750 kit (sensor tidak dipakai); `-1` bila diikat ke 3V3 |
| Tombol KIRI | D0 | 0 | ke GND; port Grove kit |
| Tombol KANAN | D1 | 1 | ke GND; juga data LED WS2812 kit (firmware tidak memakai LED) |
| Buzzer (+) | D9 | 20 | kaki lain ke GND; PWM LEDC kanal 4 (backlight kanal 0, timer berbeda) |
| Tombol BOOT (bawaan XIAO) | – | 9 | ulangi baseline saat membaca |
| Layar VCC, GND | 5V atau 3V3, GND | – | ikuti modul: banyak modul 4" punya regulator 3,3 V sendiri dan backlight menarik puluhan mA |
| Layar MISO, T_* (touch) | tidak disambung | – | firmware tidak membaca layar maupun touch |

Sebelum menyolder:
- cek di papan kit apakah D2, D3, D4, D5, D8, dan D9 memang bisa dijangkau;
- D4/D5 juga tersambung ke BH1750 di kit; aman karena firmware ini tidak memakai sensor cahaya;
- semua sinyal 3,3 V.

### 2.1 Menu, tombol, dan buzzer (`menu.c`, `edge_dev_app2.ino`)

Boot langsung ke **Menu**, radar dalam keadaan **OFF** (perintah OFF dikirim saat boot dan diulang tiap 3 s bila radar masih mengirim). Pembacaan hanya berjalan setelah *Mulai pembacaan* dipilih.

**Tombol** (waktu tahan 500/700/1000 ms, bawaan 700 ms, diatur di Pengaturan):

| Aksi | Di menu | Di layar Monitor (HR) |
|---|---|---|
| KIRI / KANAN pendek | pindah pilihan (atau gulir di Hasil sesi) | – |
| KANAN tahan | OK / ubah nilai | buka Menu sesi |
| KIRI tahan | kembali; di Menu sesi = kembali ke Monitor | buka Menu sesi |
| Tombol apa pun saat layar mati | hanya membangunkan layar | hanya membangunkan layar |

**Menu awal** (tidak membaca): Mulai pembacaan · Hasil sesi terakhir · Status sistem · Pengaturan · Layar mati · Tentang.

**Menu sesi** (sedang membaca): Lanjutkan · Ulangi baseline · Status sistem · Pengaturan · Layar mati · Hentikan sesi.
- *Ulangi baseline*, *Hentikan sesi*, dan *Layar mati* saat membaca butuh **konfirmasi** (tahan KANAN dua kali).
- *Mulai pembacaan* = sesi baru: pipeline, baseline, grafik, dan riwayat direset; radar ON.
- *Hentikan sesi* = radar OFF, kembali ke menu awal. Mulai lagi = sesi baru (tidak bisa dilanjutkan).
- *Layar mati* saat membaca **menghentikan sesi** lebih dulu (radar OFF).

**Layar:**

| Layar | Isi |
|---|---|
| Hasil sesi terakhir | 40 keputusan terakhir (RAM, hilang saat reset): jam sesi, TUGAS/PEMULIHAN/KOSONG, skor (ms); ringkasan jumlah per label; 10 baris per halaman |
| Status sistem | radar, laju pasang tile, data hilang, CPU, heap bebas, update pipeline rata/maks, uptime, waktu sesi; refresh tiap 2 s. Menggambar menu ikut memakai CPU, jadi ukur CPU dengan menu tertutup |
| Pengaturan | Kecerahan 10–100% (langkah 10) · Buzzer ON/OFF · Waktu tahan tombol 500/700/1000 ms · Layar mati otomatis OFF/30 s/1/2/5 menit · Mode demo |
| Tentang | batas skor, window/langkah, pemanasan/baseline, pin layar/tombol/buzzer, tanggal build |

**Pengaturan** disimpan di NVS (`Preferences`, namespace `edge`: `bright`, `sound`, `long`, `slp`) dan tetap ada setelah reset. **Mode demo** sengaja tidak disimpan dan terkunci saat membaca: pemanasan 60 s dan baseline 170 s (bukan 180/300 s). **Jangan dipakai untuk data penelitian.**

**Layar mati:** backlight 0 + `DISPOFF`/`SLPIN`; penggambaran ditahan (`ui_suspend`). Mati otomatis hanya berlaku saat **tidak** membaca. Layar menyala sendiri bila radar berhenti mengirim data saat sesi berjalan.

**Buzzer** (task `snd`, antrian, tidak memblokir UI; dimatikan lewat Pengaturan):

| Bunyi | Kapan |
|---|---|
| bip pendek 2 kHz | pindah pilihan, layar dibangunkan |
| dua nada naik | OK, buka menu, pengaturan berubah, boot |
| nada rendah 1 kHz | kembali / Lanjutkan |
| tiga nada naik | mulai sesi, ulangi baseline, baseline selesai (masuk monitoring) |
| dua nada naik (1,8 → 2,4 kHz) | label berubah ke **TUGAS** |
| dua nada turun (2,4 → 1,8 kHz) | label berubah ke **PEMULIHAN**, hentikan sesi, layar mati |
| nada panjang 900 Hz | radar berhenti mengirim data > 2 s saat sesi berjalan |

## 3. Algoritma di device dan bedanya dari V2

Algoritma acuannya adalah V2 dari `radar-h10-study/rancangan_stres/scripts/uji_realtime_hr.py`, dengan spesifikasi di `radar-h10-study/rancangan_stres/SPESIFIKASI_REALTIME_ESP32.md`. Device melakukan setiap 0,5 s:

1. **Buffer dan fase:** buffer 60 s pasang tile → fase 16 sel kolom 0 (rata-rata buffer dibuang; atan2 CORDIC integer) → unwrap → interpolasi ke grid 14,1 Hz.
2. **Pembersihan:** buang tren linear → band-pass 0,05–6,35 Hz lalu 0,8–3,5 Hz (sosfiltfilt; biquad fixed-point Q29, akumulator 64 bit) → standarisasi (int16 Q12).
3. **Gabung sinyal:** PCA komponen 1 (kovarians int64, power iteration).
4. **Spektrum 24 s:** Hann, FFT real 4096 integer, whitening median bergerak 1 Hz, ditambah harmonik ke-2, lalu log.
5. **Viterbi:** satu langkah maju dengan σ 1 bpm. Dipakai distance transform O(N), yang hasilnya sama dengan Viterbi penuh.
6. **Klasifikasi** (`kondisi.c`):
   - IBI = 60000/HR;
   - baseline = rata-rata 8 window 60 s di menit 3–8 sesudah radar mulai;
   - **ΔIBI** = rata-rata IBI 60 s terakhir − baseline (ms);
   - **tren** = kemiringan garis regresi linear (least squares) IBI terhadap waktu di 60 s yang sama (ms/menit; negatif = IBI memendek), tidak dikurangi baseline;
   - setiap 30 s: **tugas** bila skor = ΔIBI + 0,0584 × tren < −15,35 ms, selain itu **pemulihan**; tidak ada label bila window punya < 50 nilai HR;
   - skor ini adalah batas keputusan regresi logistik 2 fitur pada peluang 0,5: `KD_BOBOT_TREN` = w_tren / w_ΔIBI, `KD_BATAS_MS` = −b / w_ΔIBI (dilatih di P01–P10, sumber `radar-h10-study/rancangan_stres/assets/angka_klasifikasi_final.json`). Kalau model dilatih ulang, cukup ganti dua angka itu di `kondisi.h`;
   - masih memakai float/double (soft-float); biaya ±0,20 juta instruksi per update (model lama ±0,05 juta), di bawah 1% dari pipeline HR (angka ISS dari repo Phasya, belum diukur di board).

**Satu-satunya beda algoritmik dari V2:** least squares harmonik napas (`RH.cancel_respiration`) tidak dipakai. Sisanya hanya beda pembulatan.

### Validasi di laptop (replay P01–P10, 37.360 update; angka dari repo Phasya)

Kelas: tugas = `chimp1` + `chimp2`, istirahat = `pemulihan`. Blok `motorik` adalah blok kontrol, jadi tidak dilatih dan tidak dinilai.

| Versi | HR identik dengan V2 Python | MAE HR vs ECG (wakil) | BA LOSO regresi logistik ΔIBI + tren | BA aturan device* |
|---|---|---|---|---|
| Python V2 (acuan) | – | 3,72 bpm | 0,597 (7/10) | 0,610 (8/10) |
| C double, jalur persis | **100,0%** | 3,72 | 0,597 (7/10) | 0,610 (8/10) |
| C float, jalur persis | 99,6% | 3,72 | 0,597 (7/10) | 0,610 (8/10) |
| C float, tanpa least squares napas | 33,2% | 3,80 | 0,594 (7/10) | 0,576 (7/10) |
| **C device, fixed-point** (firmware ini) | 33,2% | **3,80** | **0,591 (7/10)** | **0,576 (7/10)** |
| Varian front-end tiap 3 s (ditolak) | 30,8% | 3,83 | 0,524 (6/10) | 0,568 (6/10) |

*\*Aturan device dilatih di 10 orang yang sama, jadi untuk performa di orang baru pakai kolom BA LOSO.*

Kriteria T1 dari spesifikasi (MAE ≤ 3,8 bpm dan BA LOSO ≥ 0,56): **lolos tipis** (MAE 3,797; BA LOSO 0,591).

**Uji ujung-ke-ujung** (`host/e2e.c`): rtrack device + `kondisi.c` dengan jadwal firmware (pemanasan 180 s, baseline 300 s sejak radar mulai), keputusan tiap 30 s, dinilai pada window yang seluruhnya di dalam blok tugas atau pemulihan.
- `kondisi.c` sama dengan Python di 470 keputusan (selisih ΔIBI dan tren ≤ 0,0005).
- Hasil: **BA 0,591, 8 dari 10 orang > 0,5**; sign-flip satu sisi p = 0,033, tetapi tidak signifikan setelah koreksi Holm atas 18 kombinasi (p = 0,37).

Catatan jujur:
- **"HR identik 33%" bukan berarti 67% salah.** Bin Viterbi bergeser 1–2 bin (0,2–0,4 bpm). Yang menentukan adalah MAE terhadap ECG dan BA.
- **Varian front-end tiap 3 s** lebih hemat CPU, tetapi BA LOSO-nya turun ke 0,524, jadi tetap ditolak.
- **Semua angka di atas dari 10 orang yang sama** dengan yang dipakai melatih dan memilih model. Performa di orang baru belum diketahui.

## 4. Flash ke ESP32 (deploy)

Yang dibutuhkan:
- **Arduino IDE 2.x**, atau `arduino-cli` (sudah ada di dalam Arduino IDE).
- **Core esp32 by Espressif 3.3.x.** Dipakai 3.3.11: *Boards Manager → esp32*.
- **Board XIAO_ESP32C6**, dengan *USB CDC On Boot: Enabled* (bawaan board ini).
- **Radar di kit memakai aplikasi 460800 baud** (patch sekali per kit: [`radar_patch/README.md`](radar_patch/README.md)). Firmware ini **tidak** menulis flash radar; ia hanya mengirim perintah ON/OFF/VER yang ada di allowlist. Kalau radar masih memakai aplikasi resmi 115200, tile tidak akan cukup cepat dan layar akan menampilkan `RADAR TIDAK ADA DATA`.

Lewat Arduino IDE:
1. Buka `edge_dev_app2/edge_dev_app2.ino` (nama folder harus sama dengan nama `.ino`).
2. Pilih board *XIAO_ESP32C6* dan port USB kit.
3. Klik **Upload**.
4. Buka *Serial Monitor* di 115200.

Lewat terminal (dari folder induk `edge_dev_app2`):

```bash
CLI="/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli"
```

```bash
"$CLI" compile --fqbn esp32:esp32:XIAO_ESP32C6 edge_dev_app2
```

```bash
"$CLI" upload --fqbn esp32:esp32:XIAO_ESP32C6 -p /dev/cu.usbmodemXXXX edge_dev_app2
```

```bash
"$CLI" monitor -p /dev/cu.usbmodemXXXX -c baudrate=115200
```

Kalau upload gagal menemukan port, masuk mode bootloader: tahan **BOOT**, tekan **RESET**, lalu lepas BOOT.

Yang terlihat setelah boot:
- **Serial:** baris `# edge-dev-app: rtrack statis ... heap bebas ...`, lalu diam sampai sesi dimulai.
- **Layar:** Menu (radar OFF). Pilih *Mulai pembacaan* (tahan KANAN) untuk mulai.

Setelah *Mulai pembacaan*:
- **Serial:**
  - `SESI,MULAI,<jam_esp_s>,demo=<0|1>`;
  - `TX,...,ON` (collection mode dinyalakan; diulang tiap 3 s bila tile belum masuk);
  - `HR,...` setiap 0,5 s mulai detik ke-60;
  - `LBL,<t>,<label>,<ΔIBI_ms>,<IBI_base_ms>,<tren_ms/menit>,<skor_ms>` setiap 30 s mulai menit ke-9 (label 1 = tugas, 0 = pemulihan, −1 = kurang data);
  - `ST`/`PROF` setiap 5 s (hanya saat membaca).
- **Layar:** mengisi buffer (60 s) → pemanasan (3 menit, duduk diam) → baseline (5 menit, duduk diam) → monitoring (label setiap 30 s).

Baris log lain: `SESI,STOP,<jam_esp_s>` dan `TX,...,OFF` saat sesi dihentikan; `LAYAR,MATI`/`LAYAR,NYALA`; `BASELINE,<t>,ulang`. Cap waktu `SESI` memakai jam ESP (detik sejak boot) untuk menyinkronkan dengan rekaman ECG.

Perintah serial dan tombol:
- `b` atau tombol **BOOT**: ulangi baseline (hanya saat membaca, tanpa konfirmasi);
- `r`: gambar ulang layar Monitor;
- `s`: cetak statistik sekarang (juga saat tidak membaca);
- 2 tombol: lihat §2.1. Tidak ada perintah serial untuk memulai sesi: sesi hanya dimulai dari menu.

**Kembali ke firmware studi** (rekam mentah untuk radar-h10-study): tulis balik cadangan flash (lihat §4.1), atau flash ulang `radar-h10-study/firmware/esp32/prebuilt`. Firmware ini dan firmware studi sama-sama memakai radar 460800 baud.

### 4.1 Deploy di kit lain (misalnya kit rekan)

1. **Cadangkan isi flash ESP32 dulu** (4 MB, ±15 s). Ini hanya membaca, dan bisa dikembalikan bit demi bit:

   ```bash
   ET=~/Library/Arduino15/packages/esp32/tools/esptool_py/5.3.1/esptool
   ```

   ```bash
   "$ET" --chip esp32c6 --port /dev/cu.usbmodemXXXX read-flash 0 0x400000 cadangan_xiao.bin
   ```

   Untuk mengembalikan:

   ```bash
   "$ET" --chip esp32c6 --port /dev/cu.usbmodemXXXX write-flash 0 cadangan_xiao.bin
   ```

2. **Pastikan aplikasi radar 460800 baud.** Kit baru dari Seeed memakai aplikasi resmi v1.6.12 di 115200 baud. Di baud itu tile collection mode tidak bisa mencapai 14,1 pasang/s, jadi pipeline tidak akan jalan.
   - Query versi tidak bisa membedakan aplikasi resmi dan yang di-patch. Satu-satunya cara: lihat apakah tile masuk di 460800.
   - **Gejala aplikasi masih resmi** (setelah *Mulai pembacaan*):
     - log `TX,...,ON` berulang tiap 3 s;
     - `pasang_s=0.00` di baris `ST`;
     - layar menampilkan `RADAR TIDAK ADA DATA`.
   - **Cara patch:** ikuti [`radar_patch/README.md`](radar_patch/README.md). Isinya patch 1 byte dari akkauppi/mr60bha2-internals; `radar_patch/make_baud460800.py` hanya mau membuat file dari image resmi yang hash-nya cocok. Hanya jalan di Linux/macOS (atau Windows lewat WSL2).
   - Ini **menulis flash radar**: lakukan hanya dengan izin pemilik kit. Patch bisa dikembalikan ke aplikasi resmi dengan prosedur di panduan yang sama.
   - Proses patch menimpa XIAO dengan sketch passthrough sementara, jadi **flash edge-dev-app paling akhir** (langkah 3).

3. **Flash edge-dev-app** (§4), lalu **ukur**:

   ```bash
   .venv/bin/python edge_dev_app2/host/ukur_board.py --menit 10
   ```

   Jalankan script dulu, lalu pilih *Mulai pembacaan* di menu: firmware tidak membaca radar sebelum sesi dimulai, jadi tanpa itu tidak ada baris `ST`. Tutup menu selama pengukuran.

4. **Pasang layar, tombol, dan buzzer** sesuai §2. Pin di kit belum diverifikasi; sesuaikan `config.h` dengan kabel yang benar-benar terpasang.

## 5. Simulator layar di laptop

Simulator ini menjalankan **kode C yang sama dengan firmware**: `ui.c`, `gfx.c`, `fonts.c`, `heart.c`, `rtrack.c`, `kondisi.c`. Bedanya hanya pada "driver" yang menulis ke salinan GRAM, bukan ke SPI. **Menu (`menu.c`), tombol, buzzer, dan layar mati belum ada di simulator**: simulator hanya menampilkan layar Monitor.

Dari folder `edge_dev_app2`:

```bash
make -C host sim
```

```bash
python3 host/viewer.py
```

```bash
python3 host/viewer.py --sesi P03
```

- Tanpa argumen, viewer memakai **HR sintetis** (mode demo, tanpa data peserta).
- `--sesi P03` memutar ulang rekaman radar P03 lewat pipeline device. Ini butuh `radar-h10-study/results/edge_replay/` dari `host/export_sessions.py`.
- Viewer maju tiap 40 ms, sama dengan tick ikon jantung di firmware. Kecepatan bawaan 1×, jadi detak jantung terlihat seperti di panel; di 2–30× detaknya ikut dipercepat.
- Pilihan di jendela: sumber data, kecepatan (1–30×), clock SPI, "tandai area yang dikirim" (garis magenta pada area yang ditulis ke panel di langkah terakhir), dan lompat 60 s.

Batasan modul yang ditiru:

| Batasan | Di simulator |
|---|---|
| Resolusi | 320×480 piksel potret, ditampilkan nearest-neighbour 2× |
| Warna | RGB565 16 bit, persis nilai yang dikirim (diekspansi ke 8 bit seperti panel) |
| Memori layar | GRAM menyimpan isi lama; hanya area yang dikirim yang berubah. MCU tidak punya framebuffer penuh (300 KB tidak muat), jadi digambar per band 320×15 (9,4 KB) |
| Clock SPI | 13,33 MHz (kelipatan 80 MHz terdekat di bawah 15,15 MHz datasheet). Pilihan 26,7/40 MHz untuk membandingkan, tetapi di luar spesifikasi |
| Frame rate | Tidak ada frame rate tetap. Teks dan grafik ditulis saat data berubah (≤ 2 Hz); ikon jantung dicek tiap 40 ms (25 fps) dan dikirim hanya saat frame-nya berganti. Gambar penuh butuh 184 ms (≈5 fps maksimum) di 13,33 MHz; statistik menunjukkan waktu SPI per langkah terhadap anggaran 500 ms |
| Font | Bitmap anti-alias 4 bit dari Plus Jakarta Sans (8 gaya 11–80 px, 60,6 KB di flash), dirender pada piksel asli |
| Gradasi halus | Halo jantung beropasitas 7–20% hanya berbeda 1–3 tingkat RGB565 dari warna kartu, jadi sprite di-dither (Bayer 4×4, terkunci ke koordinat layar agar pola tidak berkedip antar frame) |
| Refresh panel | 60 Hz internal (FRMCTR1 bawaan) tidak memengaruhi isi. Pin TE tidak dipakai, jadi tearing mungkin terlihat sesaat saat area besar ditulis atau saat frame jantung berganti; ini tidak disimulasikan |
| Tidak disimulasikan | Gamma dan sudut pandang panel, kecerahan backlight, urutan BGR/inversi tiap modul (diatur `LCD_MADCTL`/`LCD_INVERT`) |

Tata letak saat ini (**potret 320×480**, layar berdiri di enclosure; `LCD_MADCTL 0x88` di `config.h`): **tiap komponen satu kartu putih bersudut bulat (radius 16 px) di atas latar abu sangat muda**, mengikuti pola dashboard kesehatan di referensi (Pinterest). Satu aksen warna.

| Peran | Warna |
|---|---|
| Latar | #EFEFEF |
| Kartu (tanpa garis) | #FFFFFF |
| Isian lembut di kartu (pill PEMULIHAN, progress) | #EFEFEF / #E7E7E7 |
| Teks utama | #181818 (18:1 di putih) |
| Teks sekunder | #6E6E73 (5,1:1 di putih) |
| Garis bantu, track | #C7C7CC, #E7E7E7 |
| Aksen (jantung, garis HR, TUGAS, threshold) | #E5484D; teks aksen #CE2C31 |

Abu terang hanya netral di RGB565 pada level 231/239/247/255: kanal hijau 6 bit dan merah/biru 5 bit dibulatkan berbeda, sehingga abu lain (mis. #F0F0F3) tampil keunguan di panel. Karena itu latar dan isian memakai #EFEFEF, #E7E7E7, #F7F7F7.

Dari atas ke bawah:
- **Header (di latar):** judul "Radar MR60BHA2", pill putih jam sesi (dengan ikon jam), pill fase (titik + LABEL KAPITAL; teks merah saat MONITORING, pill merah penuh saat RADAR TIDAK ADA DATA), dan teks kanan "label berikut N s" atau "duduk diam".
- **Kartu HR (64–164):** judul "HR radar" + keterangan "delay ±16 s", angka HR besar + "bpm", dan **ikon jantung berdetak** di kanan atas.
- **Kartu Tren HR (172–298):** grafik bergulir **±2 menit** (1 piksel = 1 update HR = 0,5 s; label −120 s … −30 s, now; garis bantu tiap 30 s). Area plot 254×70 px; sumbu y adaptif ±12 bpm dengan garis bantu tiap 5 bpm, pusat baru hanya bila median 30 s terakhir bergeser > 10 bpm. Garis HR merah 2 px, putus-putus = HR baseline, latar kolom merah muda saat TUGAS dan abu saat PEMULIHAN.
- **Kartu IBI dan kartu ΔIBI (306–370, berdampingan):** IBI sekarang + "base" (IBI baseline); ΔIBI 60 s + "tren N/mnt" + gauge mini −60…+60 ms. Gauge menampilkan **skor** (ΔIBI + 0,0584 × tren), bukan ΔIBI saja, dengan garis batas di −15,35, jadi knob di kiri garis selalu berarti TUGAS (wilayah kiri merah muda, knob bercincin putih).
- **Kartu Kondisi (378–454):** pill besar TUGAS (merah penuh, teks putih) atau PEMULIHAN (abu, teks hitam). Sebelum monitoring, pill yang sama menjadi progress fase ("baseline · duduk diam · 6/8").
- **Footer (di latar, English):** `14.1 pairs/s · loss 0.0% · CPU 33% · free heap 182 KB`.
- **Ikon jantung:**
  - jantung solid bergradasi (#D6373D di tengah → #F28285 di tepi) dengan 2 halo berbentuk sama di belakangnya: halo dalam 1,4× (opasitas 15–20%) dan halo luar 1,7–1,9× (7–10%), keduanya blur;
  - laju detak = HR track; bentuk detak "lub-dub" (puncak kuat lalu puncak 55%). Ini indikator laju, bukan detak per beat yang sebenarnya;
  - saat HR belum ada atau radar putus, jantung abu tanpa halo dan tidak berdetak;
  - 9 frame 84×84 RGB565 (124 KB flash) dibuat oleh `host/gen_heart.py`; ESP hanya menyalin frame. Kotak sprite di (214, 70) sengaja di luar sudut bulat kartu, karena latar sprite = putih kartu.
- **Tipografi** (Plus Jakarta Sans, `host/gen_font.py`):

| Peran | Ukuran / bobot | Letter spacing | Catatan |
|---|---|---|---|
| Angka HR | 72 px Bold | −3 px (−0,04 em) | rapat seperti angka display |
| Satuan "bpm" | 18 px Regular, abu | 0 | |
| Judul layar, jam, nilai ΔIBI | 18 px SemiBold | 0 | digit tabular (jam tidak bergeser) |
| Label TUGAS / PEMULIHAN | 24 px Bold, kapital | +1 px | |
| Judul kartu ("HR radar", "Tren HR", "Kondisi"), jam | 14 px SemiBold, tinta | 0 | sentence case |
| Teks bantu | 13 px Medium, abu | 0 | |
| Nilai di chip | 13 px Bold | 0 | |
| LABEL KAPITAL kecil (pill fase, IBI, ΔIBI) | 11 px Bold, abu | +1 px (+0,09 em) | kapital kecil perlu spasi lebih lebar |
| Keterangan judul, sumbu grafik, footer | 11 px Medium, abu | 0 | |

  - Tanda negatif memakai minus tipografis (−, U+2212), bukan hyphen.
  - Advance FreeType sudah dibulatkan ke piksel, jadi letter spacing hanya bisa bilangan bulat piksel.
- **Sudut dan lingkaran anti-alias** (`gfx_round_rect`, `gfx_circle`): piksel tepi dicampur sesuai cakupannya, dihitung dengan akar bulat (tanpa FPU).
- **Font:** 10 varian berlisensi bebas bisa dibandingkan dengan `make -C host fonts` lalu `python3 host/viewer.py --font N`: 1 DejaVu Sans, 2 DejaVu Serif, 3 Baloo + DejaVu Sans, 4 JetBrains Mono, 5 STIX, 6 Montserrat, 7 Plus Jakarta Sans (dipakai firmware), 8 Poppins, 9 Lora Bold, 10 Space Mono. Ganti font firmware lewat `PILIHAN` di `host/gen_font.py`, lalu jalankan ulang skrip itu.
  - File TTF varian 6–10 tidak ikut di repo. Unduh dari [github.com/google/fonts](https://github.com/google/fonts) (folder `ofl/<nama>`, SIL OFL) ke `host/ttf/<nama>/` dengan nama file seperti di `VARIAN`. Lora hanya ada sebagai variable font `Lora[wght].ttf`; bobotnya dipilih lewat akhiran `@Bold`.
  - Huruf yang tidak ada di font (mis. Δ) diambil dari DejaVu Sans. Spasi minimal 0,3 × ukuran font agar font berspasi sempit (Plus Jakarta Sans) tetap terbaca.
  - `fonts.c` di folder sketch adalah satu-satunya yang dibutuhkan untuk flash; TTF hanya perlu untuk membuat ulang.
- **Biaya layar** (simulator 13,33 MHz, demo 15 menit): rata-rata 365 KB/s = 22,9% waktu bus, termasuk ikon jantung 10,0% dan geser grafik tiap 0,5 s; update HR terberat 137 ms dari jatah 500 ms. CPU (ISS `bench_ui.c`): ±2,0 juta instruksi per update 0,5 s (grafik + teks). Posisi y tiap titik grafik dihitung sekali saat titik masuk (dan ulang hanya saat skala berubah), jadi geser grafik hanya memakai integer; tanpa ini geser tiap 0,5 s butuh ±4,3 juta instruksi karena float di ESP32-C6 adalah soft-float.
- **Biaya ikon jantung:**
  - SPI: 13,8 KB = 8,8 ms per frame. Pada 88–98 bpm frame berganti ±12 kali/s, jadi ±11–13% waktu bus; batas atas 25 fps = 22%. Total layar saat monitoring ±20–24% waktu bus.
  - CPU (ISS, `bench_ui.c` tahap 4): 0,59 juta instruksi/s untuk 250 tick (10 s, 98 bpm, 124 frame terkirim), ±0,4% CPU.
  - Belum diukur di board: sprite dibaca dari flash lewat cache, jadi bisa menggeser kode pipeline dari cache. Cek `cpu=` dan `dsp_upd_avg_ms` di log `ST,` setelah flash.

Nilai CPU dan SRAM di footer simulator adalah taksiran tetap. Di board, nilainya diukur.

## 6. Alat validasi di laptop (`host/`)

| File | Fungsi |
|---|---|
| `export_sessions.py` | Rekaman P01–P10 → `radar-h10-study/results/edge_replay/Pxx.bin` (pasang tile kolom 0). **Data peserta: jangan disalin ke repo ini** |
| `gen_coef.py`, `gen_font.py`, `gen_heart.py` | Membuat `rtrack_coef.h` (SOS scipy), `fonts.c/.h`, dan sprite jantung `heart.c/.h` |
| `rtrack_ref.c` | Implementasi acuan: jalur persis Python (double/float) dan jalur float cepat |
| `replay.c`, `validate.py`, `run_variants.sh` | Replay varian → bandingkan dengan Python V2, MAE vs ECG, BA LOSO/aturan (kriteria T1) |
| `e2e.c` | Uji ujung-ke-ujung rtrack + kondisi dengan jadwal firmware; CSV `t_akhir,label,delta,ibi_base,tren,skor` |
| `iss/` | Simulator instruksi RV32IMAC + program uji pipeline (`bench_rv32.c`) dan UI (`bench_ui.c`) |
| `sim.c`, `viewer.py` | Simulator layar |
| `ukur_board.py` | Rekam log serial board dan ringkas CPU, heap, stack, waktu update, laju radar (T3) |
| `Makefile` | `make -C host sim replay iss` |

Contoh:

```bash
make -C host replay iss && sh host/run_variants.sh
```

```bash
host/build/iss_rv32 host/build/bench_dev.elf ~/Skripsi/radar-h10-study/results/edge_replay/P03.bin 1300 1
```

## Langkah berikut

0. **Compile dan jalankan `edge_dev_app2` di board**, lalu ukur ulang CPU, memori, dan latensi (`host/ukur_board.py --menit 10`). Cek baris `LBL` punya 7 kolom dan gauge di layar mengikuti skor.
1. **Ukur di board (T3 di spesifikasi): sudah, 2 Des 2026 (§1).** Ulangi di kit lain dengan
   `.venv/bin/python edge_dev_app2/host/ukur_board.py --menit 10`, lalu *Mulai pembacaan* di menu dan tutup menu. Script itu
   menyimpan log dan meringkas:
   - `cpu`, `heap_min`, `stack_*`, `dsp_upd_max_ms`;
   - `pasang_s` ±14,1 dan `hilang` ±0%;
   - `PROF`.

   Bandingkan dengan taksiran di §1.
2. **Pasang layar, tombol, dan buzzer** sesuai §2 dan periksa orientasi/warna (`LCD_MADCTL`, `LCD_INVERT`). Baru setelah stabil di 13,33 MHz, boleh coba clock SPI yang lebih tinggi.
3. **Uji live dengan Polar H10 (T4):** jalankan protokol C8M lengkap (mode demo OFF) dan bandingkan `HR`/`LBL` serial dengan ECG; pakai `SESI,MULAI` untuk sinkronisasi waktu.
4. **Opsional bila CPU ternyata ketat:**
   - pindahkan fungsi panas ke IRAM (`IRAM_ATTR`);
   - kurangi `RT_PAIR_CAP`;
   - atau front-end tiap 1 s.

   Setiap perubahan harus divalidasi ulang dengan `run_variants.sh` sebelum dipakai.

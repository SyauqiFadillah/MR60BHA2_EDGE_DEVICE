> **Catatan:** data yang dipakai di skripsi sekarang hanya log `data_live/edge_dev_app2/serial_monitor.txt` (lihat README di folder itu). Folder S01–S06 dan skrip perekamannya berasal dari firmware versi lama (`edge_dev_app1`) dan tidak dipakai lagi.

# Uji langsung (protokol C8M)

Perangkat lunak perekaman, skrip pengolahan, dan data mentah uji langsung pada **6 peserta (S01–S06)**. Klasifikasi seluruhnya dijalankan perangkat; laptop hanya menjalankan aplikasi protokol dan merekam log serial. Jarak radar 40 cm, tanpa ECG pembanding.

## Isi

```text
uji_langsung/
├── rekam_uji_live.py    # GUI protokol C8M (tkinter) + papan tugas 8×5 + perekam serial perangkat
├── olah_uji_live.py     # QC akuisisi, beban board, evaluasi label per blok, tabel ringkasan
└── data_live/
    ├── S01/ … S06/      # satu folder per peserta
    └── ringkasan_bab4.md   # keluaran olah_uji_live.py
```

Isi folder peserta:

| File | Isi |
|---|---|
| `meta.json` | kode peserta, varian protokol, jarak radar, opsi perekaman (tanpa identitas) |
| `events.csv` | `host_t,kind,value`: awal/akhir sesi dan tiap blok protokol |
| `chimp_log.csv` | `host_t,block,stage,n_nums,event,expected,clicked,score`: setiap klik pada blok tugas |
| `esp32_raw.csv` | `host_t,line`: semua baris serial perangkat apa adanya |
| `esp32_hr.csv` | `host_t,t_esp_s,hr_bpm`: baris `HR` (tiap 0,5 s) |
| `esp32_lbl.csv` | `host_t,t_esp_s,label,d_ibi_ms,ibi_base_ms`: baris `LBL` (tiap 30 s; 1 = tugas, 0 = pemulihan) |
| `esp32_st.csv` | `host_t,line`: baris `ST` dan `PROF` (CPU, heap, stack, laju radar, siklus per tahap) |
| `h10_ecg.csv`, `h10_rr.csv` (S01) | hanya header; tidak ada data ECG, semua sesi dianalisis tanpa ECG |

`host_t` adalah jam laptop yang sama untuk semua file, sehingga label perangkat bisa dicocokkan dengan blok protokol.

## Protokol C8M (1.920 s)

| No | `motorik_awal` (S01–S03) | `motorik_akhir` (S04–S06) |
|---|---|---|
| 1 | adaptasi 180 | adaptasi 180 |
| 2 | baseline 300 | baseline 300 |
| 3 | arahan 20 + motorik 180 | arahan 20 + chimp1 300 |
| 4 | jeda 120 | jeda skor 120 |
| 5 | arahan 20 + chimp1 300 | arahan 20 + chimp2 300 |
| 6 | jeda skor 120 | pemulihan 360 |
| 7 | arahan 20 + chimp2 300 | arahan 20 + motorik 180 |
| 8 | pemulihan 360 | jeda 120 |

Durasi dalam detik. Blok motorik, chimp1, dan chimp2 = kelas tugas; pemulihan = kelas pemulihan.

Susunan pasti ada di fungsi `buat_jadwal_c8m()` pada `rekam_uji_live.py`.

## Menjalankan

```bash
pip install pyserial matplotlib
# rekam satu peserta (perangkat tersambung USB, sesi dimulai dari menu perangkat)
python rekam_uji_live.py --pid S01 --port <PORT> --varian motorik_awal --no-ecg
# olah semua peserta -> data_live/ringkasan_bab4.md
python olah_uji_live.py --data-dir data_live
```

Opsi `--test-cepat` memperpendek durasi tiap blok untuk latihan alur (jangan dipakai untuk data).

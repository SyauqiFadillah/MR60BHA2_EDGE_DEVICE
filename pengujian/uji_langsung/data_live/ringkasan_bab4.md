### Tabel 4.6 Profil Subjek dan Kualitas Akuisisi Data pada Pengujian Langsung (T4)

| Kode Subjek | Kategori Subjek | Varian Protokol C8M | Laju Radar (pasang/s) | Data Hilang (%) | Jumlah *Update* HR | Jumlah Label (`LBL`) | Status QC |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `S01` | Subjek | `motorik_awal` | 14,22 | 0,00 | 3833 | 48 | OK |
| `S02` | Subjek | `motorik_awal` | 14,23 | 0,00 | 3753 | 47 | OK |
| `S03` | Subjek | `motorik_awal` | 14,24 | 0,00 | 3739 | 47 | OK |
| `S04` | Subjek | `motorik_akhir` | 14,22 | 0,00 | 3730 | 47 | OK |
| `S05` | Subjek | `motorik_akhir` | 14,24 | 0,00 | 3730 | 47 | OK |
| `S06` | Subjek | `motorik_akhir` | 14,23 | 0,00 | 3752 | 47 | OK |
| **Rata-rata** | **6 Subjek** | — | **14,23** | **0,00** | **3756,2** | **47,2** | — |

#### Ringkasan Beban *Board* Saat Layar Fisik Aktif (dari log `ST`)

| Kode Subjek | CPU Rata-rata (%) | CPU Maks (%) | DSP Rata-rata (ms) | DSP Maks (ms) | *Heap* Min (KB) |
| :---: | :---: | :---: | :---: | :---: | :---: |
| `S01` | 77,0 | 82,5 | 333,1 | 353,8 | 172,3 |
| `S02` | 78,3 | 86,2 | 338,2 | 364,1 | 172,3 |
| `S03` | 79,6 | 86,2 | 343,2 | 365,9 | 172,3 |
| `S04` | 79,3 | 85,2 | 342,7 | 363,4 | 172,2 |
| `S05` | 79,0 | 84,3 | 342,1 | 365,4 | 172,3 |
| `S06` | 79,3 | 85,4 | 343,0 | 366,2 | 172,3 |
| **Rata-rata / Ekstrem** | **78,8** | **86,2** | **340,4** | **366,2** | **172,2** |

### Tabel 4.7 Akurasi Estimasi HR *Real-Time* Perangkat *Edge* terhadap ECG Polar H10

> *Catatan: Seluruh sesi direkam dalam mode tanpa ECG (`--no-ecg`), sehingga Tabel 4.7 dilewati.*


### Tabel 4.8 Kinerja Klasifikasi Tugas vs Pemulihan Perangkat *Edge*

| Kode Subjek | Kategori | $\overline{\text{IBI}}_{\text{base}}$ (ms) | TP / FN (Tugas) | TN / FP (Pemulihan) | *Recall* Tugas | *Recall* Pemulihan | *Balanced Accuracy* (BA) |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `S01` | Subjek | 734,0 | 21 / 0 | 0 / 11 | 1,000 | 0,000 | 0,500 |
| `S02` | Subjek | 749,6 | 2 / 19 | 4 / 7 | 0,095 | 0,364 | 0,229 |
| `S03` | Subjek | 690,5 | 5 / 16 | 4 / 7 | 0,238 | 0,364 | 0,301 |
| `S04` | Subjek | 837,2 | 21 / 0 | 5 / 5 | 1,000 | 0,500 | 0,750 |
| `S05` | Subjek | 703,2 | 7 / 14 | 2 / 8 | 0,333 | 0,200 | 0,267 |
| `S06` | Subjek | 700,3 | 15 / 6 | 4 / 6 | 0,714 | 0,400 | 0,557 |
| **Total / Rata-rata** | **6 Orang** | **735,8** | **71 / 55** | **19 / 44** | **0,563** | **0,305** | **0,434** |

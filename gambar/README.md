# Skrip gambar

Skrip Python (matplotlib) pembuat gambar skripsi beserta hasilnya (PNG 300 dpi + SVG). Penomoran mengikuti naskah.

| Folder | Skrip | Gambar |
|---|---|---|
| `bab2/` | `bab2.py` | 2.1 alur estimasi HR, 2.2 CORDIC atan2, 2.3 SPI ESP32-C6–ST7796S, 2.4 aliran energi powerbank |
| `bab3/` | `bab3_1.py` | 3.1 diagram alur penelitian |
| `bab4/` | `bab4.py` | 4.1 diagram blok, 4.2 skema pengkabelan, 4.4 task FreeRTOS dan alur data, 4.5 state fase sesi, 4.8 state menu |
| `bab4/` | `bab4_layar.py` | 4.6 layar Monitor beranotasi, 4.7 layar Menu/Status/Hasil (dari `tangkapan_simulator/`, dibuat dengan `firmware/edge_dev_app1/host/shot.c`) |
| `bab5/` | `bab5.py` | 5.1 CPU dan waktu update, 5.2 siklus CPU per tahap, 5.3 garis waktu label pertama, 5.4 daya vs kecerahan, 5.6 HR dan ΔIBI per peserta, 5.7 skor SUS |
| `bab5/` | `gambar_5_5.py` | 5.5 pengosongan parsial powerbank |

Menjalankan (butuh `matplotlib`, `numpy`, `pillow`; jalankan dari folder skripnya karena memakai `common.py` di folder yang sama):

```bash
cd gambar/bab2 && python bab2.py out
cd gambar/bab3 && python bab3_1.py out
cd gambar/bab4 && python bab4.py out && python bab4_layar.py tangkapan_simulator out
cd gambar/bab5 && python bab5.py out ../../pengujian/uji_langsung/data_live ../../pengujian/uji_daya/uji_daya1_ringkasan.csv
cd gambar/bab5 && python gambar_5_5.py out ../../pengujian/uji_daya/uji_daya3_pengosongan.csv
```

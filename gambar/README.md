# Skrip gambar

Skrip Python (matplotlib) pembuat gambar skripsi beserta hasilnya (PNG 300 dpi + SVG). Penomoran dan isi gambar sama dengan naskah final.

| Folder | Skrip | Gambar |
|---|---|---|
| `bab2/` | `bab2.py` | 2.1 alur estimasi HR, 2.2 CORDIC atan2, 2.3 SPI ESP32-C6–ST7796, 2.4 aliran energi powerbank |
| `bab3/` | `bab3_1.py`, `bab3_2.py` | 3.1 diagram alur penelitian, 3.2 rangkaian pengukuran daya |
| `bab4/` | `bab4.py` | 4.1 diagram blok, 4.2 skema pengkabelan, 4.4 task FreeRTOS dan alur data, 4.5 state fase sesi, 4.8 state menu |
| `bab4/` | – | 4.3 foto perangkat dan *enclosure* (foto, bukan hasil skrip) |
| `bab4/` | `potong_foto.py`, `bab4_layar_foto.py` | 4.6 layar Monitor dan 4.7 layar Menu/Status/Hasil, dari foto layar asli `edge_dev_app2` di `foto_layar/` |
| `bab5/` | `bab5_sesi2.py` | 5.1 CPU dan waktu pembaruan, 5.2 siklus CPU per tahap (layar normal vs diam), 5.3 skor dan keputusan klasifikasi (dari log Sesi 2, edge_dev_app3). `bab5_app2.py` dan `gambar_5_3_garis_waktu_keputusan_pertama` = versi lama dari log Sesi 1 |
| `bab5/` | `bab5_daya.py` | 5.4 daya terhadap kecerahan, 5.5 uji pengosongan M3b |

Menjalankan (butuh `matplotlib`, `numpy`, `pillow`; jalankan dari folder skripnya karena memakai `common.py` di folder yang sama):

```bash
cd gambar/bab2 && python bab2.py out
cd gambar/bab3 && python bab3_1.py out && python bab3_2.py out
cd gambar/bab4 && python bab4.py out
cd gambar/bab4 && python potong_foto.py foto_layar && python bab4_layar_foto.py foto_layar out
cd gambar/bab5 && python bab5_sesi2.py out ../../pengujian/uji_langsung/data_live/edge_dev_app3/serial_monitor.txt
cd gambar/bab5 && python bab5_daya.py out ../../pengujian/uji_daya/uji_daya1_ringkasan.csv
```

`potong_foto.py` membaca `foto_layar/asli_*.png` (foto ponsel) lalu menulis `monitor.png`, `status.png`, `hasil.png`, dan `menu.png` yang sudah diluruskan.

# Uji daya

USB power meter **KWS-2302C** dipasang di antara powerbank 5000 mAh dan perangkat. Nilai dibaca dari foto layar meter.

| File | Isi |
|---|---|
| `uji_daya1_kws2302c.csv` | Uji daya per mode (M1–M4), foto tiap 10 s, 30 sampel per mode: `mode,kondisi,foto,tegangan_V,arus_A,daya_W,energi_kumulatif_mWh,ditaksir` |
| `uji_daya1_ringkasan.csv` | Rata-rata ± SD tegangan, arus, daya per mode, daya dari energi kumulatif, dan perkiraan umur baterai pada efisiensi 80% dan 85% |
| `uji_daya3_pengosongan.csv` | Uji pengosongan pada mode M3b (membaca, kecerahan 50%), foto tiap 30 menit selama ±8 jam: `foto,waktu_meter,waktu_jam,tegangan_V,arus_A,daya_W,muatan_mAh,energi_mWh,ditaksir` |

Mode operasi:

| Mode | Kondisi |
|---|---|
| M1 | Menu awal, radar OFF, kecerahan 100% |
| M2 | Layar mati, radar OFF, backlight 0 |
| M3a / M3b / M3c | Membaca, kecerahan 10% / 50% / 100% |
| M4 | Membaca, buzzer OFF, kecerahan 50% (pembanding M3b) |

Kolom `ditaksir` = 1 bila angka pada foto tidak terbaca jelas dan nilainya ditaksir. Foto meter tidak disertakan karena ukurannya besar; nama file tiap foto tetap tercatat di kolom `foto`.

Gambar 5.4 dan 5.5 dibuat dari file ini (lihat `gambar/README.md`).

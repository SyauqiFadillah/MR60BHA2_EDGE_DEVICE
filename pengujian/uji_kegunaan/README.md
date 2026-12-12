# Uji kegunaan

Uji kegunaan pada **12 peserta (S01–S12)**: 6 peserta uji langsung (S01–S06) dan 6 peserta yang hanya mengikuti uji kegunaan (S07–S12).

| File | Isi |
|---|---|
| `kuesioner_ux.py` | Aplikasi kuesioner (tkinter): 10 butir SUS, 7 pertanyaan khusus perangkat (Likert 1–5), pencatatan uji tugas T1–T5 |
| `data/hasil_kuesioner.csv` | Jawaban mentah per peserta: `kode`, `sus1`–`sus10`, `sus_skor`, `dev1`–`dev7`, `t1_ok`–`t5_ok` (1 = berhasil), `t*_detik`, `komentar`. Kolom waktu pengisian dibuang |
| `rekap_ux.md` | Rekap skor SUS per peserta, rata-rata pertanyaan khusus perangkat, dan keberhasilan uji tugas |

Skor SUS (Brooke, 1996): butir ganjil = skor − 1, butir genap = 5 − skor, jumlah × 2,5 → 0–100.

```bash
python kuesioner_ux.py          # isi form per peserta -> data/hasil_kuesioner.csv
python kuesioner_ux.py --rekap  # ringkas semua hasil -> rekap_ux.md
```

# Log sesi pengujian `edge_dev_app2`

Sumber data CPU, memori, dan latensi pada Bab V (Lampiran A dan B skripsi).

- `serial_monitor.txt`: seluruh log serial satu sesi pembacaan (±11,4 menit, 21 Desember 2026), disalin apa adanya dari Serial Monitor Arduino IDE (115200 baud) dengan *timestamp* laptop di awal tiap baris (`jj:mm:dd.ddd -> `).
- Firmware: `firmware/edge_dev_app2` (Arduino core esp32 4.0.0), seluruh fungsi aktif, kecerahan bawaan.
- Isi: 135 baris ST, 123 baris PROF, 1.243 baris HR, 5 baris LBL, serta baris SESI dan TX. Format tiap baris dijelaskan di Lampiran B skripsi dan README firmware.
- Format LBL: `LBL,<t_s>,<kondisi>,<ΔIBI_ms>,<IBI_base_ms>,<tren_ms/menit>,<skor_ms>`; kondisi 1 = TUGAS, 0 = PEMULIHAN, −1 = kurang data.

Log tidak memuat nama, kontak, atau data identitas lain.

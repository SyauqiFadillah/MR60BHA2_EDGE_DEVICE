# Sesi 3: edge_dev_app4 (22 Des 2026), tanpa Serial Monitor

- Firmware: `firmware/edge_dev_app4` (log disimpan di RAM selama sesi, dicetak dengan `d` setelah sesi).
- Durasi 1.198 s; layar diam otomatis 720–1.020,7 s; bunyi buzzer tugas 720 s dan 960 s (baris TUGAS); tugas sebenarnya berhenti di menit 17 (±1.020 s).
- `serial_monitor.txt`: rekaman saja (antara `# REKAM MULAI` dan `# REKAM SELESAI`), cap waktu laptop sama untuk semua baris (waktu pakai kolom `t`).
- `serial_monitor_lengkap.txt`: salinan utuh Serial Monitor saat mencetak rekaman.
- Jumlah baris: ST 240, PROF 228, LAT 2.280, LBL 22, MODE 2, TUGAS 2 (tanpa baris HR).
- `heap_bebas`/`heap_min` sudah termasuk buffer rekaman 83.192 B (tambahkan untuk nilai sebenarnya).
- Ringkasan: `python3 analisis.py serial_monitor.txt`. Gambar 5.1–5.3: `gambar/bab5/bab5_sesi3.py`.

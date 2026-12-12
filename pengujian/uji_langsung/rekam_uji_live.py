#!/usr/bin/env python3
"""Perekam Uji Live 6 Subjek (T4) Terintegrasi GUI Protokol C8M + Chimp Game.

Fitur:
- GUI Protokol C8M penuh (adaptasi, baseline, arahan, motorik, chimp1, jeda, chimp2, pemulihan)
  dengan papan Chimp Game 8 x 5 sel (mulai 4 angka).
- Perekam serial XIAO ESP32-C6 (USB 115200 baud: SESI, HR, LBL, ST, PROF).
- Perekam ECG 130 Hz & RR Polar H10 via BLE (opsional; matikan dengan --no-ecg).
- Semua berkas memakai satu jam monotonic laptop yang sama (host_t).
"""
import argparse
import asyncio
import csv
import json
import os
import random
import struct
import sys
import threading
import time
import tkinter as tk
from tkinter import messagebox

# UUID standar Heart Rate & Polar PMD (ECG 130 Hz)
HR_CHAR_UUID = "00002a37-0000-1000-8000-00805f9b34fb"
PMD_CP_UUID = "fb005c81-02e7-f387-1cad-8acd2d8df0c8"
PMD_DATA_UUID = "fb005c82-02e7-f387-1cad-8acd2d8df0c8"
PMD_START_ECG = bytes([0x02, 0x00, 0x00, 0x01, 0x82, 0x00, 0x01, 0x01, 0x0E, 0x00])
PMD_STOP_ECG = bytes([0x03, 0x00])


def buat_jadwal_c8m(varian, arahan_s, test_cepat=False):
    """Susunan blok protokol C8M sesuai varian motorik_awal / motorik_akhir."""
    if test_cepat:
        d_adp, d_base, d_mot, d_jeda, d_ch, d_pem, d_arh = 8, 10, 15, 6, 20, 10, 5
    else:
        d_adp, d_base, d_mot, d_jeda, d_ch, d_pem, d_arh = 180, 300, 180, 120, 300, 360, arahan_s

    def tugas(nama, dur):
        return ([("arahan_" + nama, d_arh)] if d_arh > 0 else []) + [(nama, dur)]

    if varian == "motorik_awal":
        return (
            [("adaptasi", d_adp), ("baseline", d_base)]
            + tugas("motorik", d_mot)
            + [("jeda", d_jeda)]
            + tugas("chimp1", d_ch)
            + [("jeda_skor", d_jeda)]
            + tugas("chimp2", d_ch)
            + [("pemulihan", d_pem)]
        )
    return (
        [("adaptasi", d_adp), ("baseline", d_base)]
        + tugas("chimp1", d_ch)
        + [("jeda_skor", d_jeda)]
        + tugas("chimp2", d_ch)
        + [("pemulihan", d_pem)]
        + tugas("motorik", d_mot)
        + [("jeda", d_jeda)]
    )


class SerialRecorder(threading.Thread):
    """Membaca log CSV dari XIAO ESP32-C6 pada thread terpisah."""

    def __init__(self, port, baud, out_dir, start_event, stop_event):
        super().__init__(daemon=True)
        self.port = port
        self.baud = baud
        self.out_dir = out_dir
        self.start_event = start_event
        self.stop_event = stop_event
        self.sesi_mulai_host_t = None
        self.n_hr = 0
        self.n_lbl = 0
        self.connected = False
        self.err = None

    def run(self):
        import serial

        try:
            ser = serial.Serial(self.port, self.baud, timeout=0.3)
        except Exception as exc:
            self.err = exc
            return

        self.connected = True
        print(f"[SERIAL] Terhubung ke {self.port} ({self.baud} baud).", flush=True)

        f_raw = open(os.path.join(self.out_dir, "esp32_raw.csv"), "w", newline="")
        f_hr = open(os.path.join(self.out_dir, "esp32_hr.csv"), "w", newline="")
        f_lbl = open(os.path.join(self.out_dir, "esp32_lbl.csv"), "w", newline="")
        f_st = open(os.path.join(self.out_dir, "esp32_st.csv"), "w", newline="")

        w_raw = csv.writer(f_raw); w_raw.writerow(["host_t", "line"])
        w_hr = csv.writer(f_hr); w_hr.writerow(["host_t", "t_esp_s", "hr_bpm"])
        w_lbl = csv.writer(f_lbl); w_lbl.writerow(["host_t", "t_esp_s", "label", "d_ibi_ms", "ibi_base_ms"])
        w_st = csv.writer(f_st); w_st.writerow(["host_t", "line"])

        try:
            with ser:
                while not self.stop_event.is_set():
                    raw = ser.readline()
                    if not raw:
                        continue
                    ht = time.monotonic()
                    line = raw.decode("utf-8", errors="ignore").strip()
                    if not line:
                        continue

                    w_raw.writerow([f"{ht:.6f}", line])
                    parts = line.split(",")
                    tag = parts[0]

                    if tag == "SESI" and len(parts) >= 3 and parts[1] == "MULAI":
                        if not self.start_event.is_set():
                            self.sesi_mulai_host_t = ht
                            self.start_event.set()
                            print(f"[ESP32] {line} -> protokol C8M dimulai otomatis!", flush=True)
                    elif tag == "HR" and len(parts) >= 3:
                        w_hr.writerow([f"{ht:.6f}", parts[1], parts[2]])
                        self.n_hr += 1
                    elif tag == "LBL" and len(parts) >= 5:
                        w_lbl.writerow([f"{ht:.6f}", parts[1], parts[2], parts[3], parts[4]])
                        self.n_lbl += 1
                        nama_lbl = {"1": "TUGAS", "0": "PEMULIHAN", "-1": "KURANG_DATA"}.get(parts[2], parts[2])
                        print(f"[ESP32 LBL] t={parts[1]}s | {nama_lbl} | dIBI={parts[3]} ms | base={parts[4]} ms", flush=True)
                    elif tag in ("ST", "PROF"):
                        w_st.writerow([f"{ht:.6f}", line])
                        if tag == "ST":
                            print(f"[ESP32 {line}]", flush=True)

                    if (self.n_hr % 10) == 0:
                        f_raw.flush(); f_hr.flush(); f_lbl.flush(); f_st.flush()
        finally:
            for f in (f_raw, f_hr, f_lbl, f_st):
                f.flush()
                f.close()


class PolarRecorder(threading.Thread):
    """Merekam ECG 130 Hz dan interval RR Polar H10 via BLE pada thread asyncio terpisah."""

    def __init__(self, polar_prefix, out_dir, stop_event):
        super().__init__(daemon=True)
        self.polar_prefix = polar_prefix
        self.out_dir = out_dir
        self.stop_event = stop_event
        self.ready = threading.Event()
        self.err = None
        self.status_text = "Memindai Polar H10..."
        self.ecg_frames = 0
        self.rr_count = 0

    def run(self):
        loop = asyncio.new_event_loop()
        asyncio.set_event_loop(loop)
        try:
            loop.run_until_complete(self._main())
        except Exception as exc:
            self.err = exc
            self.status_text = f"Gagal BLE: {exc}"
            self.ready.set()
        finally:
            loop.close()

    async def _main(self):
        from bleak import BleakClient, BleakScanner

        print(f"[BLE] Memindai '{self.polar_prefix}' (pastikan sabuk lembap & terpasang)...", flush=True)
        dev = await BleakScanner.find_device_by_filter(
            lambda d, _ad: d.name and d.name.startswith(self.polar_prefix), timeout=20.0
        )
        if dev is None:
            raise RuntimeError(f"Perangkat BLE '{self.polar_prefix}' tidak ditemukan dalam 20 detik.")

        self.status_text = f"Menyambung ke {dev.name}..."
        print(f"[BLE] Menyambung ke {dev.name} ({dev.address})...", flush=True)

        f_ecg = open(os.path.join(self.out_dir, "h10_ecg.csv"), "w", newline="")
        f_rr = open(os.path.join(self.out_dir, "h10_rr.csv"), "w", newline="")
        w_ecg = csv.writer(f_ecg); w_ecg.writerow(["host_t", "frame_ts_ns", "n", "j", "uv"])
        w_rr = csv.writer(f_rr); w_rr.writerow(["host_t", "hr_bpm", "rr_ms"])

        def on_hr(_sender, data: bytearray):
            ht = time.monotonic()
            flags = data[0]
            idx = 1
            if flags & 0x01:
                hr = struct.unpack_from("<H", data, idx)[0]; idx += 2
            else:
                hr = data[idx]; idx += 1
            if flags & 0x08:
                idx += 2
            if flags & 0x10:
                while idx + 1 < len(data):
                    rr_raw = struct.unpack_from("<H", data, idx)[0]
                    idx += 2
                    w_rr.writerow([f"{ht:.6f}", hr, f"{rr_raw * 1000.0 / 1024.0:.3f}"])
                    self.rr_count += 1
                f_rr.flush()

        def on_ecg(_sender, data: bytearray):
            if len(data) < 10 or data[0] != 0x00:
                return
            ht = time.monotonic()
            ts_ns = struct.unpack_from("<Q", data, 1)[0]
            payload = data[10:]
            n = len(payload) // 3
            for j in range(n):
                uv = int.from_bytes(payload[j * 3 : j * 3 + 3], "little", signed=True)
                w_ecg.writerow([f"{ht:.6f}", ts_ns, n, j, uv])
            self.ecg_frames += 1
            if (self.ecg_frames % 20) == 0:
                f_ecg.flush()

        client = BleakClient(dev)
        try:
            await client.connect()
            await client.start_notify(HR_CHAR_UUID, on_hr)
            await client.start_notify(PMD_DATA_UUID, on_ecg)
            await client.write_gatt_char(PMD_CP_UUID, PMD_START_ECG, response=True)
            self.status_text = f"Polar H10 terhubung ({dev.name})"
            print(f"[BLE] {self.status_text} - merekam ECG 130 Hz & RR.", flush=True)
            self.ready.set()

            while not self.stop_event.is_set():
                await asyncio.sleep(0.2)
        finally:
            try:
                if client.is_connected:
                    await client.write_gatt_char(PMD_CP_UUID, PMD_STOP_ECG, response=True)
                    await client.disconnect()
            except Exception:
                pass
            f_ecg.flush(); f_ecg.close()
            f_rr.flush(); f_rr.close()


class C8MApp:
    """GUI Protokol C8M + Chimp Game (papan 8 x 5 sel) pada main thread tkinter."""

    COLS = 8
    ROWS = 5
    BG_MAIN = "#121417"
    BG_CARD = "#1D2127"
    BG_TILE_EMPTY = "#181B20"
    BG_TILE_NUM = "#263241"
    BG_TILE_MASK = "#E5E7EB"
    BG_TILE_OK = "#1E7E4F"
    BG_TILE_ERR = "#C63637"
    FG_TEXT = "#F3F4F6"
    FG_SUB = "#9CA3AF"
    ACCENT = "#38BDF8"

    def __init__(self, root, args, out_dir, serial_rec, polar_rec, start_event, stop_event):
        self.root = root
        self.args = args
        self.out_dir = out_dir
        self.serial_rec = serial_rec
        self.polar_rec = polar_rec
        self.start_event = start_event
        self.stop_event = stop_event

        self.jadwal = buat_jadwal_c8m(args.varian, args.arahan_s, args.test_cepat)
        self.started = False
        self.finished = False
        self.block_idx = -1
        self.block_name = ""
        self.block_end_t = 0.0
        self.session_t0 = None

        # File log events & game
        self.f_ev = open(os.path.join(out_dir, "events.csv"), "w", newline="")
        self.w_ev = csv.writer(self.f_ev)
        self.w_ev.writerow(["host_t", "kind", "value"])

        self.f_game = open(os.path.join(out_dir, "chimp_log.csv"), "w", newline="")
        self.w_game = csv.writer(self.f_game)
        self.w_game.writerow(["host_t", "block", "stage", "n_nums", "event", "expected", "clicked", "score"])

        # State Chimp Game
        self.game_active = False
        self.game_hide_after_1 = False
        self.game_locked = False
        self.n_nums = 4
        self.stage_num = 0
        self.next_expected = 1
        self.masked = False
        self.cell_val = {}       # (r, c) -> angka 1..n_nums
        self.block_score = 0     # jumlah tahap berhasil di blok aktif
        self.block_max_n = 0     # jumlah angka tertinggi yang berhasil diselesaikan
        self.chimp1_score = 0
        self.chimp1_max_n = 0
        self.chimp2_score = 0
        self.chimp2_max_n = 0

        self._setup_window()
        self._build_wait_screen()
        self.root.after(100, self._tick)

    def _setup_window(self):
        self.root.title(f"Protokol C8M - {self.args.pid} ({self.args.varian})")
        self.root.configure(bg=self.BG_MAIN)
        if not self.args.windowed:
            self.root.attributes("-fullscreen", True)
        else:
            self.root.geometry("1120x720")
        self.root.bind("<Escape>", self._on_escape)
        self.root.protocol("WM_DELETE_WINDOW", self._on_close)

        # Header bar
        self.hdr = tk.Frame(self.root, bg=self.BG_CARD, height=64)
        self.hdr.pack(fill="x", side="top")
        self.hdr.pack_propagate(False)

        self.lbl_phase = tk.Label(
            self.hdr, text="MENUNGGU MULAI SESI", font=("Helvetica", 18, "bold"),
            bg=self.BG_CARD, fg=self.FG_TEXT
        )
        self.lbl_phase.pack(side="left", padx=24)

        self.lbl_timer = tk.Label(
            self.hdr, text="--:--", font=("Helvetica", 22, "bold"),
            bg=self.BG_CARD, fg=self.ACCENT
        )
        self.lbl_timer.pack(side="right", padx=24)

        self.lbl_score = tk.Label(
            self.hdr, text="", font=("Helvetica", 15, "bold"),
            bg=self.BG_CARD, fg="#FBBF24"
        )
        self.lbl_score.pack(side="right", padx=24)

        # Container isi utama
        self.body = tk.Frame(self.root, bg=self.BG_MAIN)
        self.body.pack(fill="both", expand=True, padx=24, pady=20)

    def _clear_body(self):
        for w in self.body.winfo_children():
            w.destroy()

    def _build_wait_screen(self):
        self._clear_body()
        box = tk.Frame(self.body, bg=self.BG_CARD, padx=40, pady=36)
        box.place(relx=0.5, rely=0.5, anchor="center")

        tk.Label(
            box, text=f"Persiapan Pengujian C8M ({self.args.pid})",
            font=("Helvetica", 26, "bold"), bg=self.BG_CARD, fg=self.FG_TEXT
        ).pack(pady=(0, 14))

        tk.Label(
            box,
            text=(
                "1. Pastikan jarak radar MR60BHA2 40 cm tepat di depan dada.\n"
                "2. Letakkan lengan bertumpu di meja; gerakkan mouse di belakang garis batas.\n"
                "3. Pilih 'Mulai pembacaan' di menu XIAO ESP32-C6 untuk memulai otomatis,\n"
                "   atau klik tombol di bawah untuk memulai secara manual."
            ),
            font=("Helvetica", 15), bg=self.BG_CARD, fg=self.FG_SUB, justify="left"
        ).pack(pady=(0, 20))

        self.lbl_wait_status = tk.Label(
            box, text="Memeriksa koneksi perangkat...", font=("Helvetica", 14, "bold"),
            bg=self.BG_CARD, fg=self.ACCENT
        )
        self.lbl_wait_status.pack(pady=(0, 20))

        self.btn_manual = tk.Button(
            box, text="Mulai Sesi Manual (Enter)", font=("Helvetica", 16, "bold"),
            bg="#2563EB", fg="white", activebackground="#1D4ED8", activeforeground="white",
            relief="flat", padx=24, pady=12, cursor="hand2",
            command=lambda: self.start_event.set()
        )
        self.btn_manual.pack()
        self.root.bind("<Return>", lambda _e: self.start_event.set() if not self.started else None)

    def _show_message_screen(self, judul, deskripsi, catatan="", warna_judul=None):
        self._clear_body()
        box = tk.Frame(self.body, bg=self.BG_CARD, padx=56, pady=48)
        box.place(relx=0.5, rely=0.5, anchor="center")

        tk.Label(
            box, text=judul, font=("Helvetica", 34, "bold"),
            bg=self.BG_CARD, fg=warna_judul or self.FG_TEXT
        ).pack(pady=(0, 18))

        tk.Label(
            box, text=deskripsi, font=("Helvetica", 19),
            bg=self.BG_CARD, fg="#E5E7EB", justify="center", wraplength=820
        ).pack(pady=(0, 18))

        if catatan:
            tk.Label(
                box, text=catatan, font=("Helvetica", 16, "bold"),
                bg=self.BG_CARD, fg="#FBBF24", justify="center", wraplength=820
            ).pack(pady=(6, 0))

    def _build_game_board(self):
        self._clear_body()
        self.lbl_game_hint = tk.Label(
            self.body, text="", font=("Helvetica", 15),
            bg=self.BG_MAIN, fg=self.FG_SUB
        )
        self.lbl_game_hint.pack(pady=(0, 12))

        grid_frame = tk.Frame(self.body, bg=self.BG_MAIN)
        grid_frame.pack(expand=True, fill="both")

        self.btns = {}
        for r in range(self.ROWS):
            grid_frame.rowconfigure(r, weight=1, uniform="row")
        for c in range(self.COLS):
            grid_frame.columnconfigure(c, weight=1, uniform="col")

        for r in range(self.ROWS):
            for c in range(self.COLS):
                b = tk.Button(
                    grid_frame, text="", font=("Helvetica", 28, "bold"),
                    bg=self.BG_TILE_EMPTY, fg=self.FG_TEXT,
                    activebackground=self.BG_TILE_EMPTY, activeforeground=self.FG_TEXT,
                    relief="flat", bd=0, highlightthickness=2, highlightbackground="#252A32",
                    command=lambda rr=r, cc=c: self._on_tile_click(rr, cc)
                )
                b.grid(row=r, column=c, sticky="nsew", padx=6, pady=6)
                self.btns[(r, c)] = b

    def _start_new_stage(self, increment=False):
        if not self.game_active:
            return
        if increment:
            self.n_nums = min(self.ROWS * self.COLS, self.n_nums + 1)
        self.stage_num += 1
        self.next_expected = 1
        self.masked = False
        self.game_locked = False
        self.cell_val.clear()

        all_cells = [(r, c) for r in range(self.ROWS) for c in range(self.COLS)]
        chosen = random.sample(all_cells, self.n_nums)
        for num, pos in enumerate(chosen, 1):
            self.cell_val[pos] = num

        for pos, btn in self.btns.items():
            if pos in self.cell_val:
                btn.configure(
                    text=str(self.cell_val[pos]), bg=self.BG_TILE_NUM, fg=self.FG_TEXT,
                    activebackground="#334155", cursor="hand2", state="normal"
                )
            else:
                btn.configure(
                    text="", bg=self.BG_TILE_EMPTY, fg=self.FG_TEXT,
                    activebackground=self.BG_TILE_EMPTY, cursor="arrow", state="disabled"
                )

        self._update_game_labels()
        self.w_game.writerow([
            f"{time.monotonic():.6f}", self.block_name, self.stage_num, self.n_nums,
            "stage_start", 1, "", self.block_score
        ])
        self.f_game.flush()

    def _update_game_labels(self):
        if self.block_name == "motorik":
            self.lbl_score.configure(text=f"Tahap selesai: {self.block_score} | Angka: {self.n_nums}")
            self.lbl_game_hint.configure(text="Klik kotak sesuai urutan angka 1, 2, 3, ... (angka selalu terlihat).")
        elif self.block_name == "chimp1":
            latihan = "  [TAHAP 1: LATIHAN]" if self.stage_num == 1 else ""
            self.lbl_score.configure(text=f"Skor: {self.block_score} (Maks {self.block_max_n} angka)")
            self.lbl_game_hint.configure(
                text=f"Klik angka 1, lalu ingat posisi angka lainnya saat kotak tertutup!{latihan}"
            )
        elif self.block_name == "chimp2":
            self.lbl_score.configure(
                text=f"Skor: {self.block_score} (Maks {self.block_max_n}) | Target > {self.chimp1_score} (Maks {self.chimp1_max_n})"
            )
            self.lbl_game_hint.configure(
                text=f"Kalahkan skor Chimp 1 ({self.chimp1_score} tahap, maks {self.chimp1_max_n} angka)!"
            )

    def _on_tile_click(self, r, c):
        if not self.game_active or self.game_locked or (r, c) not in self.cell_val:
            return
        ht = time.monotonic()
        val = self.cell_val[(r, c)]

        if val == self.next_expected:
            self.btns[(r, c)].configure(text="", bg=self.BG_TILE_OK, state="disabled", cursor="arrow")
            self.w_game.writerow([
                f"{ht:.6f}", self.block_name, self.stage_num, self.n_nums,
                "click_ok", self.next_expected, val, self.block_score
            ])

            # Pada chimp1 & chimp2, setelah angka 1 diklik semua angka lain ditutup
            if self.game_hide_after_1 and val == 1 and not self.masked:
                self.masked = True
                for pos, num in self.cell_val.items():
                    if num > 1:
                        self.btns[pos].configure(
                            text="", bg=self.BG_TILE_MASK, fg=self.BG_TILE_MASK,
                            activebackground="#CBD5E1"
                        )

            self.next_expected += 1
            if self.next_expected > self.n_nums:
                # Tahap berhasil
                self.game_locked = True
                is_practice = (self.block_name == "chimp1" and self.stage_num == 1)
                if not is_practice:
                    self.block_score += 1
                    self.block_max_n = max(self.block_max_n, self.n_nums)
                self.w_game.writerow([
                    f"{ht:.6f}", self.block_name, self.stage_num, self.n_nums,
                    "stage_win", "", "", self.block_score
                ])
                self.f_game.flush()
                self._update_game_labels()
                self.root.after(400, lambda: self._start_new_stage(increment=not is_practice))
        else:
            # Salah klik: tampilkan semua angka sesaat, lalu ulang jumlah angka yang sama pada posisi baru
            self.game_locked = True
            for pos, num in self.cell_val.items():
                if num >= self.next_expected:
                    bg = self.BG_TILE_ERR if pos == (r, c) else self.BG_TILE_NUM
                    self.btns[pos].configure(text=str(num), bg=bg, fg=self.FG_TEXT, state="disabled")
            self.w_game.writerow([
                f"{ht:.6f}", self.block_name, self.stage_num, self.n_nums,
                "click_err", self.next_expected, val, self.block_score
            ])
            self.f_game.flush()
            self.root.bell()
            self.root.after(700, lambda: self._start_new_stage(increment=False))

    def _begin_session(self):
        self.started = True
        self.session_t0 = (
            self.serial_rec.sesi_mulai_host_t
            if (self.serial_rec and self.serial_rec.sesi_mulai_host_t is not None)
            else time.monotonic()
        )
        meta = dict(
            pid=self.args.pid,
            varian=self.args.varian,
            start_host_t=self.session_t0,
            with_ecg=not self.args.no_ecg,
            with_serial=not self.args.no_serial,
            radar_distance_cm=40.0,
            serial_port=self.args.port or "",
            test_cepat=self.args.test_cepat,
        )
        with open(os.path.join(self.out_dir, "meta.json"), "w") as fh:
            json.dump(meta, fh, indent=2)

        self.w_ev.writerow([f"{self.session_t0:.6f}", "session_start", self.args.varian])
        self.f_ev.flush()
        self._advance_block()

    def _advance_block(self):
        now = time.monotonic()
        if self.block_idx >= 0:
            prev_name = self.block_name
            ev_name = "jeda" if prev_name == "jeda_skor" else prev_name
            self.w_ev.writerow([f"{now:.6f}", "block_end", ev_name])
            self.f_ev.flush()
            if prev_name == "chimp1":
                self.chimp1_score = self.block_score
                self.chimp1_max_n = self.block_max_n
            elif prev_name == "chimp2":
                self.chimp2_score = self.block_score
                self.chimp2_max_n = self.block_max_n

        self.block_idx += 1
        if self.block_idx >= len(self.jadwal):
            self._finish_session()
            return

        self.block_name, dur = self.jadwal[self.block_idx]
        self.block_end_t = now + dur
        ev_name = "jeda" if self.block_name == "jeda_skor" else self.block_name
        self.w_ev.writerow([f"{now:.6f}", "block_start", ev_name])
        self.f_ev.flush()
        self.root.bell()

        print(f"\n=== [{self.block_idx + 1}/{len(self.jadwal)}] BLOK: {ev_name.upper()} ({dur} s) ===", flush=True)

        self.game_active = False
        self.lbl_score.configure(text="")

        if self.block_name == "adaptasi":
            self.lbl_phase.configure(text="ADAPTASI")
            self._show_message_screen(
                "Adaptasi — Duduk Diam",
                "Silakan duduk santai, diam, dan bernapas biasa menghadap layar.\n"
                "Jaga posisi tubuh tetap stabil di depan radar.",
                "Lengan bertumpu di meja dan tidak perlu menyentuh mouse."
            )
        elif self.block_name == "baseline":
            self.lbl_phase.configure(text="BASELINE")
            self._show_message_screen(
                "Kalibrasi Baseline — Duduk Diam",
                "Tetap duduk diam dan bernapas tenang selama 5 menit.\n"
                "Sistem sedang mengukur detak jantung acuan pribadi Anda.",
                "Hindari berbicara atau menggerakkan bahu/tangan."
            )
        elif self.block_name == "arahan_motorik":
            self.lbl_phase.configure(text="ARAHAN: MOTORIK")
            self._show_message_screen(
                "Arahan Tugas Motorik",
                "Kotak bernomor akan muncul acak pada papan 8 × 5.\n"
                "Klik kotak sesuai urutan angka (1, 2, 3, ...).\n"
                "Pada blok ini, angka TIDAK PERNAH ditutup.",
                "Gerakkan mouse hanya di belakang garis batas dengan lengan bertumpu di meja.",
                warna_judul=self.ACCENT
            )
        elif self.block_name == "arahan_chimp1":
            self.lbl_phase.configure(text="ARAHAN: CHIMP 1")
            self._show_message_screen(
                "Arahan Tes Memori Kerja (Chimp 1)",
                "Klik kotak sesuai urutan angka mulai dari 1.\n"
                "Setelah angka 1 diklik, angka lainnya akan DITUTUP sehingga Anda harus mengingat posisinya.\n"
                "Dimulai dari 4 angka dan bertambah 1 tiap berhasil; tahap pertama adalah latihan.",
                "Bila salah klik, tahap diulang dengan jumlah angka sama pada posisi baru.",
                warna_judul=self.ACCENT
            )
        elif self.block_name == "arahan_chimp2":
            self.lbl_phase.configure(text="ARAHAN: CHIMP 2")
            self._show_message_screen(
                "Arahan Tes Memori Kerja (Chimp 2)",
                "Aturan sama seperti Chimp 1: setelah angka 1 diklik, angka lainnya ditutup.\n"
                "Berusahalah secepat dan seakurat mungkin untuk mengalahkan skor Anda sebelumnya!",
                f"TARGET SKOR: Kalahkan hasil Chimp 1 ({self.chimp1_score} tahap selesai, maks {self.chimp1_max_n} angka).",
                warna_judul="#FBBF24"
            )
        elif self.block_name == "jeda":
            self.lbl_phase.configure(text="JEDA")
            self._show_message_screen(
                "Jeda — Duduk Diam",
                "Silakan istirahat sejenak, duduk diam, dan bernapas biasa.",
                "Lepaskan tangan dari mouse hingga blok berikutnya dimulai."
            )
        elif self.block_name == "jeda_skor":
            self.lbl_phase.configure(text="JEDA")
            self._show_message_screen(
                "Jeda — Duduk Diam",
                "Silakan istirahat sejenak dan bernapas biasa sebelum babak berikutnya.",
                f"Skor Chimp 1 Anda: {self.chimp1_score} tahap selesai (maksimal {self.chimp1_max_n} angka).\n"
                "Pada babak Chimp 2 nanti, target Anda adalah mengalahkan skor ini."
            )
        elif self.block_name == "pemulihan":
            self.lbl_phase.configure(text="PEMULIHAN")
            self._show_message_screen(
                "Pemulihan — Duduk Diam",
                "Rangkaian tes memori telah selesai.\n"
                "Silakan duduk rileks, diam, dan bernapas tenang selama 6 menit.",
                "Biarkan tubuh dan detak jantung kembali rileks.",
                warna_judul="#34D399"
            )
        elif self.block_name in ("motorik", "chimp1", "chimp2"):
            self.lbl_phase.configure(text=self.block_name.upper())
            self.game_active = True
            self.game_hide_after_1 = (self.block_name != "motorik")
            self.n_nums = 4
            self.stage_num = 0
            self.block_score = 0
            self.block_max_n = 0
            self._build_game_board()
            self._start_new_stage(increment=False)

    def _finish_session(self):
        self.finished = True
        self.game_active = False
        self.w_ev.writerow([f"{time.monotonic():.6f}", "session_end", "ok"])
        self.f_ev.flush()
        self.lbl_phase.configure(text="SESI SELESAI")
        self.lbl_timer.configure(text="00:00")
        self.lbl_score.configure(text="")
        self._show_message_screen(
            "Protokol C8M Selesai",
            f"Terima kasih telah berpartisipasi!\n"
            f"Chimp 1: {self.chimp1_score} tahap (maks {self.chimp1_max_n} angka)  |  "
            f"Chimp 2: {self.chimp2_score} tahap (maks {self.chimp2_max_n} angka)",
            "Penguji: hentikan sesi di menu XIAO ESP32-C6, lalu tekan ESC atau tutup jendela ini.",
            warna_judul="#34D399"
        )
        self.root.bell()
        print(f"\n[SELESAI] Protokol C8M selesai. Data tersimpan di: {self.out_dir}", flush=True)

    def _tick(self):
        if self.stop_event.is_set():
            return

        if not self.started:
            # Cek error koneksi serial/BLE dan update status di layar tunggu
            status_parts = []
            if self.serial_rec:
                if self.serial_rec.err:
                    status_parts.append(f"Serial ERR: {self.serial_rec.err}")
                elif self.serial_rec.connected:
                    status_parts.append(f"ESP32-C6 siap ({self.args.port})")
                else:
                    status_parts.append("Menghubungkan ESP32-C6...")
            else:
                status_parts.append("Mode tanpa Serial ESP32")

            if self.polar_rec:
                status_parts.append(self.polar_rec.status_text)
            else:
                status_parts.append("Mode tanpa ECG (--no-ecg)")

            self.lbl_wait_status.configure(text="  |  ".join(status_parts))

            if self.start_event.is_set():
                self._begin_session()
        elif not self.finished:
            sisa = max(0.0, self.block_end_t - time.monotonic())
            mm, ss = divmod(int(sisa + 0.999), 60)
            self.lbl_timer.configure(text=f"{mm:02d}:{ss:02d}")
            if sisa <= 0.0:
                self._advance_block()

        self.root.after(100, self._tick)

    def _on_escape(self, _event=None):
        if self.root.attributes("-fullscreen"):
            self.root.attributes("-fullscreen", False)
            self.root.geometry("1120x720")
        elif self.finished:
            self._on_close()

    def _on_close(self):
        if self.started and not self.finished:
            if not messagebox.askyesno("Konfirmasi", "Sesi C8M masih berjalan. Yakin ingin menghentikan dan menyimpan log?"):
                return
            self.w_ev.writerow([f"{time.monotonic():.6f}", "session_abort", "user_close"])
            self.f_ev.flush()
        self.stop_event.set()
        self.f_ev.flush(); self.f_ev.close()
        self.f_game.flush(); self.f_game.close()
        self.root.destroy()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--pid", required=True, help="Kode subjek, misal S01..S06")
    ap.add_argument("--port", help="Port USB ESP32-C6, misal COM5 atau /dev/cu.usbmodemXXXX")
    ap.add_argument("--varian", choices=["motorik_awal", "motorik_akhir"], default="motorik_awal")
    ap.add_argument("--no-ecg", action="store_true", help="Jalankan tanpa Polar H10 BLE")
    ap.add_argument("--no-serial", action="store_true", help="Jalankan tanpa koneksi serial ESP32 (untuk uji GUI saja)")
    ap.add_argument("--polar-name", default="Polar H10", help="Awalan nama BLE Polar H10")
    ap.add_argument("--arahan-s", type=int, default=20, help="Durasi layar arahan sebelum tugas (detik, 15-30)")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--out-dir", default="data_live")
    ap.add_argument("--windowed", action="store_true", help="Buka dalam jendela biasa (tidak fullscreen)")
    ap.add_argument("--test-cepat", action="store_true", help="Durasi diperpendek (5-20 s/blok) untuk simulasi/latihan alur")
    args = ap.parse_args()

    if not args.no_serial and not args.port:
        sys.exit("Error: tentukan --port (misal COM5 atau /dev/cu.usbmodemXXXX), atau pakai --no-serial untuk uji GUI.")

    out_dir = os.path.join(args.out_dir, args.pid)
    os.makedirs(out_dir, exist_ok=True)

    start_event = threading.Event()
    stop_event = threading.Event()

    serial_rec = None
    if not args.no_serial:
        serial_rec = SerialRecorder(args.port, args.baud, out_dir, start_event, stop_event)
        serial_rec.start()

    polar_rec = None
    if not args.no_ecg:
        polar_rec = PolarRecorder(args.polar_name, out_dir, stop_event)
        polar_rec.start()

    root = tk.Tk()
    C8MApp(root, args, out_dir, serial_rec, polar_rec, start_event, stop_event)
    try:
        root.mainloop()
    finally:
        stop_event.set()
        if serial_rec:
            serial_rec.join(timeout=2.0)
        if polar_rec:
            polar_rec.join(timeout=3.0)
        print(f"[DONE] Semua berkas log ditutup dan disimpan di: {out_dir}", flush=True)


if __name__ == "__main__":
    main()
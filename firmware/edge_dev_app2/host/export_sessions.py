#!/usr/bin/env python3
"""Ekspor rekaman radar P01-P10 (pasang tile A/C, kolom 0) ke file biner kecil untuk replay pipeline C di laptop.

    cd ~/Skripsi/radar-h10-study && .venv/bin/python \
        ~/Skripsi/esp-monitor/esp_src/edge-dev-app/host/export_sessions.py [--pid P01 ...]

Memakai studylib.load_tiles (sama persis dengan uji_realtime_hr.py), jadi waktu pasang t identik dengan simulasi V2.
Keluaran: radar-h10-study/results/edge_replay/Pxx.bin (data peserta: jangan disalin ke repo esp-monitor).
Format little-endian:
  char[4] "RTRP", u32 versi=1, u32 n_pasang, u32 n_blok, char[64] nama session
  f64 t[n]                 waktu pasang (s sejak awal session, jam ESP32 dipetakan ke jam host)
  i16 A[n][8][2]           kanal A (0A32), baris 8..15, kolom 0, (re, im)
  i16 C[n][8][2]           kanal C (0A34), sama
  blok: char[16] nama, f64 awal, f64 akhir (s)
"""
import argparse
import os
import struct
import sys

import numpy as np

ROOT = os.path.expanduser("~/Skripsi/radar-h10-study")
sys.path[:0] = [os.path.join(ROOT, "lib"), ROOT, os.path.join(ROOT, "rancangan_stres", "scripts")]
import studylib as SL  # noqa: E402
from hrv.session import session_start  # noqa: E402
import riset_label_kondisi as RL  # noqa: E402

OUT = os.path.join(ROOT, "results", "edge_replay")


def ekspor(pid):
    d = RL.main_session(pid)
    t0 = session_start(d)
    t, A, C = SL.load_tiles(d, t0)
    blocks = SL.blocks_from_events(SL.load_events(d, t0))

    def kolom0(Z):
        z = Z[:, :, 0]
        v = np.stack([z.real, z.imag], -1)
        assert np.all(v == np.round(v)) and np.abs(v).max() < 32768
        return v.astype("<i2")

    os.makedirs(OUT, exist_ok=True)
    p = os.path.join(OUT, pid + ".bin")
    with open(p, "wb") as fh:
        fh.write(b"RTRP" + struct.pack("<III", 1, len(t), len(blocks)))
        fh.write(os.path.basename(d).encode()[:63].ljust(64, b"\0"))
        fh.write(np.asarray(t, "<f8").tobytes())
        fh.write(kolom0(A).tobytes())
        fh.write(kolom0(C).tobytes())
        for name, b0, b1 in blocks:
            fh.write(name.encode()[:15].ljust(16, b"\0") + struct.pack("<dd", b0, b1))
    print("%s: %d pasang, %.1f menit, %d blok -> %s" % (pid, len(t), (t[-1] - t[0]) / 60, len(blocks), p), flush=True)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--pid", nargs="*", default=["P%02d" % i for i in range(1, 11)])
    for pid in ap.parse_args().pid:
        ekspor(pid)

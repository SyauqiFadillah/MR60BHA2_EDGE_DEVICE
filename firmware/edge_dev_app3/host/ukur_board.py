#!/usr/bin/env python3
"""Rekam log serial edge-dev-app dari board lalu ringkas pemakaian resource (langkah T3 di README).

    cd ~/Skripsi/esp-monitor && .venv/bin/python esp_src/edge-dev-app/host/ukur_board.py [--port /dev/cu.usbmodemXXXX] [--menit 10]

Port dicari otomatis (usbmodem pertama) bila --port tidak diisi. Log mentah disimpan ke host/build/board_<waktu>.log.
Ringkasan: CPU (dari waktu task IDLE FreeRTOS), heap bebas dan minimum, sisa stack per task, waktu update pipeline
(rata-rata dan maks), siklus per tahap (PROF), laju pasang radar dan % hilang, jumlah HR dan label.
"""
import argparse
import glob
import os
import re
import statistics as st
import sys
import time

import serial

HERE = os.path.dirname(os.path.abspath(__file__))


def cari_port():
    p = sorted(glob.glob("/dev/cu.usbmodem*")) + sorted(glob.glob("/dev/ttyACM*"))
    if not p:
        sys.exit("tidak ada port usbmodem: sambungkan kit (USB-C XIAO) lalu ulangi")
    return p[0]


def kv(line):
    return dict(re.findall(r"(\w+)=([-\d.]+)", line))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port")
    ap.add_argument("--menit", type=float, default=10.0)
    a = ap.parse_args()
    port = a.port or cari_port()
    os.makedirs(os.path.join(HERE, "build"), exist_ok=True)
    out = os.path.join(HERE, "build", time.strftime("board_%Y%m%d-%H%M%S.log"))
    print("rekam %s selama %.1f menit -> %s" % (port, a.menit, out), flush=True)
    lines = []
    with serial.Serial(port, 115200, timeout=0.5) as s, open(out, "w") as f:
        t_end = time.time() + 60 * a.menit
        while time.time() < t_end:
            b = s.readline()
            if not b:
                continue
            ln = b.decode(errors="replace").rstrip()
            f.write(ln + "\n")
            lines.append(ln)
            if ln.startswith(("#", "ST,", "LBL,", "TX,", "ERR", "BASELINE")):
                print(ln, flush=True)
    ringkas(lines)


def ringkas(lines):
    stl = [kv(l) for l in lines if l.startswith("ST,")]
    stl = [d for d in stl if float(d.get("t", 0)) > 70]             # buang masa isi buffer (pipeline belum jalan)
    prof = [kv(l.replace("PROF,per_update_Mcyc,", "")) for l in lines if l.startswith("PROF,")]
    hr = [l for l in lines if l.startswith("HR,")]
    lbl = [l for l in lines if l.startswith("LBL,")]
    head = [l for l in lines if l.startswith("# edge-dev-app")]
    print("\n==== RINGKASAN ====")
    if head:
        print(head[-1])
    if not stl:
        print("belum ada baris ST sesudah t > 70 s (radar belum mengirim tile? cek TX,ON dan laju pasang)")
        return
    f = lambda k: [float(d[k]) for d in stl if k in d]
    def row(nama, k, satuan="", agg=st.mean):
        v = f(k)
        if v:
            print("%-28s rata %8.2f  min %8.2f  maks %8.2f %s" % (nama, agg(v), min(v), max(v), satuan))
    row("CPU total (100 - IDLE)", "cpu", "%")
    row("  task dsp", "dsp", "%")
    row("  parse UART", "parse", "%")
    row("  render UI", "ui", "%")
    row("update pipeline rata", "dsp_upd_avg_ms", "ms")
    row("update pipeline maks", "dsp_upd_max_ms", "ms")
    row("laju pasang radar", "pasang_s", "/s")
    row("frame hilang", "hilang", "%")
    row("heap bebas", "heap_bebas", "B")
    v = f("heap_min")
    if v:
        print("%-28s %d B (titik terendah sejak boot)" % ("heap minimum", min(v)))
    for t in ("stack_radar", "stack_dsp", "stack_ui"):
        v = f(t)
        if v:
            print("%-28s %d byte" % ("sisa stack " + t.replace("stack_", ""), min(v)))
    if prof:
        print("siklus per update (juta): " + ", ".join(
            "%s %.2f" % (k, st.mean(float(p[k]) for p in prof if k in p)) for k in prof[-1]))
    print("baris HR: %d, keputusan LBL: %d" % (len(hr), len(lbl)))


if __name__ == "__main__":
    main()

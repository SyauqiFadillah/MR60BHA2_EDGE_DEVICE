"""Gambar 4.6 dan 4.7 dari foto layar asli edge_dev_app2 (sudah dipotong oleh potong_foto.py).
Pemakaian: python3 bab4_layar_foto.py <folder_foto_layar> <folder_output>
"""
import os, sys
from PIL import Image
import numpy as np
from common import *

FOTO, OUT = sys.argv[1], sys.argv[2]
AR = 480 / 320


def screen(ax, name, x0, y0, w):
    h = w * AR
    ax.add_patch(FancyBboxPatch((x0 - 0.04, y0 - 0.04), w + 0.08, h + 0.08,
                                boxstyle="round,pad=0,rounding_size=0.05", fc="#1E1E1E", ec="none", zorder=1))
    im = np.asarray(Image.open(os.path.join(FOTO, name + ".png")).convert("RGB").resize((640, 960), Image.LANCZOS))
    ax.imshow(im, extent=(x0, x0 + w, y0, y0 + h), zorder=2, interpolation="lanczos")
    return h


def gambar_4_6():
    W = 2.5; H = W * AR
    fig, ax = canvas(6.3, H + 0.3)
    xa, y0 = 0.15, 0.12
    screen(ax, "monitor", xa, y0, W)
    Y = lambda py: y0 + H - py / 480 * H
    key = [(30, "Header: jam sesi, penanda fase sesi,\ndan hitung mundur keputusan berikutnya"),
           (112, "Kartu HR: angka bpm dan ikon jantung"),
           (234, "Kartu tren HR: garis HR ±2 menit,\nHR baseline putus-putus, latar kolom kondisi"),
           (338, "Kartu IBI dan ΔIBI: IBI baseline, ΔIBI,\ntren IBI (ms/menit), dan penunjuk skor\nΔIBI + 0,0584 × tren terhadap batas −15,35 ms"),
           (418, "Kartu kondisi: TUGAS / PEMULIHAN\n(saat baseline: progres window)"),
           (466, "Footer: laju pasangan frame, data hilang,\nCPU, heap bebas")]
    xm, xt = xa + W + 0.35, xa + W + 0.55
    for i, (py, t) in enumerate(key):
        yy = Y(py)
        ax.plot([xa + W + 0.02, xm - 0.10], [yy, yy], color=ACC, lw=0.8, zorder=4)
        ax.add_patch(plt.Circle((xm, yy), 0.10, fc=ACC, ec="none", zorder=5))
        ax.text(xm, yy, str(i + 1), ha="center", va="center", fontsize=7, color="white", weight="bold", zorder=6)
        ax.text(xt, yy, t, ha="left", va="center", fontsize=6.6, linespacing=1.2)
    ax.set_xlim(0, 6.3); ax.set_ylim(0, H + 0.3); ax.set_aspect("auto")
    save(fig, OUT, "gambar_4_6_layar_monitor_foto")


def gambar_4_7():
    W = 1.85; H = W * AR
    fig, ax = canvas(6.3, H + 0.45)
    y0, g = 0.32, 0.22
    xs = [0.1 + i * (W + g) for i in range(3)]
    for x, (n, t) in zip(xs, [("menu", "(a) Menu awal"), ("status", "(b) Status sistem"), ("hasil", "(c) Hasil sesi")]):
        screen(ax, n, x, y0, W)
        ax.text(x + W / 2, 0.12, t, ha="center", va="center", fontsize=7)
    ax.set_xlim(0, 6.3); ax.set_ylim(0, H + 0.45); ax.set_aspect("auto")
    save(fig, OUT, "gambar_4_7_layar_menu_status_hasil_foto")


if __name__ == "__main__":
    gambar_4_6(); gambar_4_7()
    print("ok")

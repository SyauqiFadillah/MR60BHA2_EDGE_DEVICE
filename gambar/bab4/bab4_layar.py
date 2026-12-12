"""Gambar 4.6 (layar Monitor beranotasi) dan 4.7 (Menu awal, Status sistem, Hasil sesi) dari tangkapan simulator.
Pemakaian: python3 bab4_layar.py <folder_png_tangkapan> <folder_output>
"""
import os, sys
from PIL import Image
import numpy as np
from common import *

SHOTS, OUT = sys.argv[1], sys.argv[2]


def img(name, scale=3):
    im = Image.open(os.path.join(SHOTS, name + ".png")).convert("RGB")
    return np.asarray(im.resize((im.width * scale, im.height * scale), Image.NEAREST))


def frame(ax, x0, y0, w, h):
    """Bingkai tipis seperti bezel panel."""
    ax.add_patch(FancyBboxPatch((x0 - 0.05, y0 - 0.05), w + 0.10, h + 0.10,
                                boxstyle="round,pad=0,rounding_size=0.06", fc="#1E1E1E", ec="none", zorder=1))


def gambar_4_6():
    W_IMG = 2.9                       # lebar tangkapan (inci) ≈ setengah lebar halaman
    H_IMG = W_IMG * 480 / 320
    fig, ax = canvas(6.0, H_IMG + 0.2)
    x0, y0 = 0.25, 0.1
    frame(ax, x0, y0, W_IMG, H_IMG)
    ax.imshow(img("monitor"), extent=(x0, x0 + W_IMG, y0, y0 + H_IMG), zorder=2, interpolation="nearest")
    s = H_IMG / 480
    Y = lambda py: y0 + H_IMG - py * s       # piksel layar -> koordinat gambar
    X = lambda px: x0 + px * s
    notes = [
        (1, 30, 300, "Header: jam sesi dan pill fase\nMONITORING"),
        (2, 112, 300, "Kartu HR: angka bpm dan ikon\njantung berdetak"),
        (3, 234, 300, "Kartu Tren HR: garis HR merah,\nbaseline putus-putus, latar kolom\nmerah muda (TUGAS) / abu"),
        (4, 338, 300, "Kartu IBI dan ΔIBI dengan\ngauge ambang −11,9 ms"),
        (5, 418, 300, "Kartu Kondisi: pill TUGAS\n(merah) atau PEMULIHAN (abu)"),
        (6, 468, 316, "Footer statistik: laju tile,\ndata hilang, CPU, heap bebas"),
    ]
    xl = x0 + W_IMG + 0.30
    for n, py, px, txt in notes:
        yy = Y(py)
        ax.plot([X(px), xl - 0.11], [yy, yy], color=ACC, lw=0.8, zorder=4)
        ax.plot([X(px)], [yy], "o", ms=2.5, color=ACC, zorder=5)
        ax.add_patch(plt.Circle((xl, yy), 0.10, fc=ACC, ec="none", zorder=5))
        ax.text(xl, yy, str(n), ha="center", va="center", fontsize=7, color="white", weight="bold", zorder=6)
        ax.text(xl + 0.17, yy, txt, ha="left", va="center", fontsize=6.6, linespacing=1.2)
    ax.set_xlim(0, 6.0); ax.set_ylim(0, H_IMG + 0.2); ax.set_aspect("auto")
    save(fig, OUT, "gambar_4_6_layar_monitor")


def gambar_4_7():
    W_IMG = 1.86
    H_IMG = W_IMG * 480 / 320
    fig, ax = canvas(6.3, H_IMG + 0.45)
    gap = (6.3 - 3 * W_IMG) / 3
    for i, (name, lab) in enumerate((("menu_awal", "(a) Menu awal"), ("status", "(b) Status sistem"),
                                     ("hasil", "(c) Hasil sesi"))):
        x0 = gap / 2 + i * (W_IMG + gap)
        y0 = 0.38
        frame(ax, x0, y0, W_IMG, H_IMG)
        ax.imshow(img(name), extent=(x0, x0 + W_IMG, y0, y0 + H_IMG), zorder=2, interpolation="nearest")
        ax.text(x0 + W_IMG / 2, 0.16, lab, ha="center", va="center", fontsize=7.5)
    ax.set_xlim(0, 6.3); ax.set_ylim(0, H_IMG + 0.45); ax.set_aspect("auto")
    save(fig, OUT, "gambar_4_7_layar_menu_status_hasil")


if __name__ == "__main__":
    gambar_4_6(); gambar_4_7()
    print("ok")

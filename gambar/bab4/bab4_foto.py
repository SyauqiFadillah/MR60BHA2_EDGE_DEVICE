"""Gambar 4.3 Foto perangkat dan enclosure (anotasi bernomor).
Pemakaian: python3 bab4_foto.py . foto/foto_depan.png foto/foto_dalam.png
"""
import sys
from PIL import Image
from common import *

OUT, FA, FB = sys.argv[1], sys.argv[2], sys.argv[3]
CA = (90, 300, 640, 1130)                       # crop foto depan (x0, y0, x1, y1)

# (nomor, target x, target y, marker x, marker y) dalam piksel foto asli
ANN_A = [(1, 275, 788, 275, 900), (2, 455, 690, 455, 830), (3, 545, 688, 545, 830),
         (4, 525, 468, 560, 385)]
ANN_B = [(1, 800, 150, 800, 150), (4, 435, 725, 435, 725), (5, 265, 800, 265, 800), (6, 615, 500, 615, 500),
         (7, 1400, 640, 1400, 640), (8, 320, 840, 335, 945)]
KEY = ["Layar TFT ST7796 4 inci", "Tombol kiri", "Tombol kanan",
       "Radar MR60BHA2 (pada (a) di balik ikon)", "XIAO ESP32-C6", "Buzzer", "Powerbank Goojodoq 5000 mAh",
       "Port USB-C XIAO"]
NUMS = [1, 2, 3, 4, 5, 6, 7, 8]


def mark(ax, n, tx, ty, mx, my, r):
    if (tx, ty) != (mx, my):
        ax.plot([mx, tx], [my, ty], color="white", lw=2.6, zorder=4, solid_capstyle="round")
        ax.plot([mx, tx], [my, ty], color=ACC, lw=1.1, zorder=5)
        ax.plot([tx], [ty], marker="o", ms=3.2, mfc=ACC, mec="white", mew=0.7, zorder=6)
    ax.add_patch(plt.Circle((mx, my), r, fc="white", ec=ACC, lw=1.2, zorder=7))
    ax.text(mx, my, str(n), ha="center", va="center", fontsize=6.8, weight="bold", color=ACC, zorder=8)


def panel(fig, rect, img, anns, ox, oy, label):
    ax = fig.add_axes(rect)
    ax.imshow(img, interpolation="lanczos")
    ax.set_xticks([]); ax.set_yticks([])
    for s in ax.spines.values():
        s.set_color("#999999"); s.set_linewidth(0.6)
    r = 0.078 / (rect[2] * fig.get_figwidth()) * img.size[0]          # radius 0,078 in
    for n, tx, ty, mx, my in anns:
        mark(ax, n, tx - ox, ty - oy, mx - ox, my - oy, r)
    ax.set_xlim(0, img.size[0]); ax.set_ylim(img.size[1], 0)
    fig.text(rect[0] + rect[2] / 2, rect[1] - 0.012, label, ha="center", va="top", fontsize=7)


def main():
    a = Image.open(FA).convert("RGB").crop(CA)
    b = Image.open(FB).convert("RGB")
    W, H = 6.3, 3.55
    h = 2.62
    wa = h * a.size[0] / a.size[1]; wb = h * b.size[0] / b.size[1]
    gap = (W - wa - wb) / 3
    fig = plt.figure(figsize=(W, H))
    y0 = (H - h - 0.05) / H
    panel(fig, [gap / W, y0, wa / W, h / H], a, ANN_A, CA[0], CA[1], "(a) Tampak depan")
    panel(fig, [(2 * gap + wa) / W, y0, wb / W, h / H], b, ANN_B, 0, 0,
          "(b) Bagian dalam, penutup belakang dibuka")
    # kunci nomor, 3 kolom (sumbu dalam satuan inci)
    k = fig.add_axes([0, 0, 1, 0.62 / H]); k.set_xlim(0, W); k.set_ylim(0, 0.62); k.axis("off")
    for i, (n, t) in enumerate(zip(NUMS, KEY)):
        c, rr = i // 3, i % 3
        x, y = gap + 0.07 + c * 2.1, 0.50 - rr * 0.17
        k.add_patch(plt.Circle((x, y), 0.062, fc="white", ec=ACC, lw=1.0))
        k.text(x, y, str(n), ha="center", va="center", fontsize=5.8, weight="bold", color=ACC)
        k.text(x + 0.12, y, t, ha="left", va="center", fontsize=6.3)
    k.set_aspect("equal")
    save(fig, OUT, "gambar_4_3_foto_perangkat_enclosure")


main()

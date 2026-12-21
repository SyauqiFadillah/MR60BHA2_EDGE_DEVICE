"""Gambar 3.2 Rangkaian pengukuran daya. Output PNG (300 dpi) + SVG.
Pemakaian: python3 bab3_2.py <folder_output>
"""
import math, sys
from common import *

OUT = sys.argv[1] if len(sys.argv) > 1 else "."
TBL = 0.55                      # garis meja
CY = 0.90                       # ketinggian kabel


def cable(ax, x0, x1, label, dx=0.0):
    wire(ax, [(x0, CY), (x1, CY)], lw=2.2, halo=True, z=6)
    xm = (x0 + x1) / 2
    arrow(ax, (xm - 0.09, CY), (xm + 0.11, CY), color=ACC, lw=0, ms=11, z=7)
    ax.text(xm + dx, CY + 0.09, label, ha="center", va="bottom", fontsize=6, color=INK, zorder=7,
            path_effects=HALO)


def main():
    fig, ax = canvas(6.3, 3.05, y0=0.05)
    ax.plot([0.05, 6.25], [TBL, TBL], color=GREY, lw=0.8, zorder=1)

    # ---------------- powerbank
    box(ax, 0.75, 0.90, 1.20, 0.70, fc=FILL, r=0.08, z=4)
    ax.text(0.68, 0.98, "Powerbank\n5000 mAh", ha="center", va="center", fontsize=6.8, linespacing=1.2, zorder=5)
    for k in range(4):                                          # indikator baterai
        ax.add_patch(Rectangle((0.38 + k * 0.13, 0.66), 0.09, 0.07, fc=INK if k < 4 else "white", ec=INK,
                               lw=0.5, zorder=5))
    ax.add_patch(Rectangle((1.35, 0.84), 0.07, 0.12, fc="white", ec=INK, lw=0.8, zorder=5))   # port USB
    ax.text(0.75, TBL - 0.07, "Powerbank Goojodoq\n5000 mAh", ha="center", va="top", fontsize=6.3,
            linespacing=1.2)

    # ---------------- meter KWS-2302C
    MX0, MX1 = 2.00, 3.05
    # kaki stand handphone: bertemu di kepala tepat di bawah ponsel, lewat di belakang meter
    TX, TY = 2.525, 2.205
    for bx in (1.70, 3.35):
        ax.plot([TX, bx], [TY, TBL], color=GREY, lw=1.2, zorder=2)
    box(ax, (MX0 + MX1) / 2, 0.93, MX1 - MX0, 0.76, fc="white", r=0.06, z=4)
    ax.add_patch(Rectangle((MX0 + 0.09, 0.66), MX1 - MX0 - 0.18, 0.52, fc="#24302A", ec=INK, lw=0.6, zorder=5))
    for i, (v, u) in enumerate((("5,080", "V"), ("0,121", "A"), ("0,614", "W"), ("0,104", "Wh"))):
        y = 1.115 - i * 0.12
        ax.text(MX0 + 0.62, y, v, ha="right", va="center", fontsize=5.6, family="DejaVu Sans Mono",
                color="#B8F2C8", zorder=6)
        ax.text(MX0 + 0.66, y, u, ha="left", va="center", fontsize=5.6, family="DejaVu Sans Mono",
                color="#B8F2C8", zorder=6)
    ax.text((MX0 + MX1) / 2, TBL - 0.07, "USB power meter\nKWS-2302C", ha="center", va="top", fontsize=6.3,
            linespacing=1.2)

    # ---------------- ponsel di stand handphone, lensa menghadap ke bawah
    box(ax, TX, 2.30, 0.92, 0.14, fc="#DDDDDD", r=0.03, lw=0.9, z=4)
    ax.add_patch(Rectangle((TX - 0.05, TY - 0.02), 0.10, 0.025, fc=INK, ec="none", zorder=5))   # lensa
    for cx in (MX0 + 0.09, MX1 - 0.09):
        ax.plot([TX, cx], [TY - 0.02, 1.18], color=ACC, lw=0.7, ls=(0, (3, 2)), zorder=3)
    ax.text(TX - 0.56, 2.38, "Kamera ponsel pada stand handphone", ha="right", va="center", fontsize=6.5)
    ax.text(TX - 0.56, 2.15, "foto setiap 10 s (uji per mode)\nfoto setiap 30 menit (uji pengosongan)",
            ha="right", va="center", fontsize=6.0, linespacing=1.25, color="#444444")

    # ---------------- perangkat
    PX0, PX1 = 3.80, 6.20
    box(ax, (PX0 + PX1) / 2, 1.43, PX1 - PX0, 1.76, fc=FILL, r=0.08, z=4)
    ax.add_patch(Rectangle((PX0 + 0.15, 0.73), 0.94, 1.40, fc="#1B1B1B", ec=INK, lw=0.8, zorder=5))
    ax.text(PX0 + 0.62, 1.43, "Layar TFT\nST7796", ha="center", va="center", fontsize=6.3, color="white",
            linespacing=1.25, zorder=6)
    sx, sw = PX0 + 1.70, 0.86
    for cy, t in ((1.95, "Radar\nMR60BHA2"), (1.50, "XIAO\nESP32-C6"), (1.13, "Tombol"), (0.85, "Buzzer")):
        h = 0.34 if "\n" in t else 0.22
        box(ax, sx, cy, sw, h, t, fc="white", r=0.04, fs=6, lw=0.8, z=5)
    ax.text((PX0 + PX1) / 2, TBL - 0.07, "Perangkat (sistem tertanam)", ha="center", va="top", fontsize=6.3)

    # ---------------- kabel + arah daya
    cable(ax, 1.42, MX0, "kabel USB", dx=-0.12)
    cable(ax, MX1, PX0, "kabel USB-C", dx=0.06)

    # legenda
    arrow(ax, (0.12, 2.80), (0.36, 2.80), color=ACC, lw=0, ms=11, z=7)
    ax.text(0.42, 2.80, "arah aliran daya (5 V)", ha="left", va="center", fontsize=6.2)
    ax.plot([0.12, 0.36], [2.62, 2.62], color=ACC, lw=0.7, ls=(0, (3, 2)))
    ax.text(0.42, 2.62, "arah pandang kamera", ha="left", va="center", fontsize=6.2)

    save(fig, OUT, "gambar_3_2_rangkaian_pengukuran_daya")


main()

"""Gambar 5.5: energi terpakai terhadap waktu pada uji pengosongan parsial (M3b).
Pemakaian: python3 gambar_5_5.py <folder_output> <uji_daya3_pengosongan.csv>
"""
import csv, sys
from common import *
import matplotlib.pyplot as plt

OUT, CSV = sys.argv[1], sys.argv[2]
plt.rcParams.update({"axes.spines.top": False, "axes.linewidth": 0.7, "axes.edgecolor": "#555555",
                     "xtick.labelsize": 6.5, "ytick.labelsize": 6.5, "axes.labelsize": 7,
                     "legend.fontsize": 6.3, "legend.frameon": False})
def koma(x, nd=1): return f"{x:.{nd}f}".replace(".", ",")
R = list(csv.DictReader(open(CSV)))
t = [float(r["waktu_jam"]) for r in R]; E = [float(r["energi_mWh"]) / 1000 for r in R]
P = [float(r["daya_W"]) for r in R]
Pm = E[-1] / t[-1]
fig, ax = plt.subplots(figsize=(5.4, 3.2))
ax2 = ax.twinx()
ax2.plot(t, P, color="#9A9A9A", lw=0.8, marker=".", ms=3, zorder=2, label="Daya sesaat (foto tiap 30 menit)")
ax2.set_ylabel("Daya (W)", color="#666666"); ax2.set_ylim(0, 3.0)
ax2.tick_params(axis="y", colors="#666666")
ax2.yaxis.set_major_formatter(plt.FuncFormatter(lambda v, _: koma(v, 1)))
ax.set_zorder(ax2.get_zorder() + 1); ax.patch.set_visible(False)
ax.plot([0] + t, [0] + E, color=ACC, lw=1.6, marker="o", ms=3.2, zorder=4, label="Energi terpakai (terukur)")
tx = [t[-1], 28]
ax.plot(tx, [E[-1], Pm * 28], color=ACC, lw=1.0, ls=(0, (2, 2)), zorder=3, label=f"Ekstrapolasi {koma(Pm, 3)} W")
for y, lab in ((18.5, "energi sel 18,5 Wh"), (15.725, "energi efektif η = 85% (15,7 Wh)"),
               (14.8, "energi efektif η = 80% (14,8 Wh)")):
    ax.axhline(y, color="#777777", lw=0.8, ls=(0, (4, 3)), zorder=1)
    ax.text(9.0, y - 0.25 if y == 14.8 else y + 0.2, lab, fontsize=5.8, color="#444444",
            va="top" if y == 14.8 else "bottom")
for y in (14.8, 15.725):
    x = y / Pm
    ax.plot([x, x], [0, y], color="#555555", lw=0.6, ls=":", zorder=1)
ax.text(14.8 / Pm - 0.3, 1.0, f"{koma(14.8 / Pm)}–{koma(15.725 / Pm)} jam", fontsize=5.8, ha="right", color="#444444")
ax.axvline(t[-1], color=INK, lw=0.9, zorder=2)
ax.text(t[-1] + 0.3, E[-1] - 0.4, f"uji dihentikan\n{koma(t[-1], 2)} jam; {koma(E[-1], 3)} Wh\n(962 mAh)",
        fontsize=5.8, va="top", ha="left", linespacing=1.15)
ax.set_xlim(0, 28); ax.set_ylim(0, 20); ax.set_yticks(range(0, 21, 4))
ax.set_xlabel("Waktu (jam)"); ax.set_ylabel("Energi terpakai (Wh)")
ax.yaxis.set_major_formatter(plt.FuncFormatter(lambda v, _: koma(v, 0)))
ax.yaxis.grid(True, color="#E6E6E6", lw=0.5)
h1, l1 = ax.get_legend_handles_labels(); h2, l2 = ax2.get_legend_handles_labels()
ax.legend(h1 + h2, l1 + l2, loc="upper left", bbox_to_anchor=(0.0, 0.62), handlelength=1.8, frameon=True, facecolor="white", edgecolor="none", framealpha=1).set_zorder(10)
save(fig, OUT, "gambar_5_5_pengosongan_parsial")

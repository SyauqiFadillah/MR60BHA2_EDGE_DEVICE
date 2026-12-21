"""Gambar Bab 5: 5.4 daya terhadap kecerahan dan 5.5 uji pengosongan M3b.
Pemakaian: python3 bab5_daya.py <folder_output> <uji_daya1_ringkasan.csv>
(uji_daya3_pengosongan.csv dibaca dari folder yang sama dengan ringkasan)
"""
import csv, os, sys
from common import *
import matplotlib.pyplot as plt

OUT, DAYA = sys.argv[1], sys.argv[2]
plt.rcParams.update({"axes.spines.top": False, "axes.spines.right": False, "axes.linewidth": 0.7,
                     "axes.edgecolor": "#555555", "xtick.color": "#333333", "ytick.color": "#333333",
                     "xtick.labelsize": 6.5, "ytick.labelsize": 6.5, "axes.labelsize": 7,
                     "xtick.major.width": 0.6, "ytick.major.width": 0.6, "legend.fontsize": 6.3,
                     "legend.frameon": False, "axes.formatter.use_locale": False})


def koma(x, nd=1):
    return f"{x:.{nd}f}".replace(".", ",")


# =============================================================== Gambar 5.4 daya vs kecerahan
def gambar_5_4():
    R = {r["mode"]: r for r in csv.DictReader(open(DAYA))}
    P = lambda m: float(R[m]["P_W_mean"]); SD = lambda m: float(R[m]["P_W_sd"])
    fig, ax = plt.subplots(figsize=(5.0, 3.1))
    xs = [10, 50, 100]; ms = ["M3a", "M3b", "M3c"]
    ax.errorbar(xs, [P(m) for m in ms], yerr=[SD(m) for m in ms], color=ACC, lw=1.4, marker="o", ms=6,
                capsize=3, elinewidth=0.9, zorder=3, label="Membaca, buzzer ON (M3a–M3c)")
    ax.errorbar([54], [P("M4")], yerr=[SD("M4")], color="#555555", lw=0, marker="^", ms=6.5, capsize=3,
                elinewidth=0.9, zorder=3, label="Membaca, buzzer OFF (M4)")
    for x, m in zip(xs, ms):
        if x == 10:
            ax.text(x + 2.5, P(m) - 0.04, f"{m}\n{koma(P(m), 3)} W", ha="left", va="top", fontsize=6, linespacing=1.1)
        elif x == 50:
            ax.text(x - 2.5, P(m) + 0.04, f"{m}\n{koma(P(m), 3)} W", ha="right", va="bottom", fontsize=6,
                    linespacing=1.1)
        else:
            ax.text(x - 2.5, P(m) - 0.07, f"{m}\n{koma(P(m), 3)} W", ha="right", va="top", fontsize=6,
                    linespacing=1.1)
    ax.text(58, P("M4") - 0.03, f"M4\n{koma(P('M4'), 3)} W", ha="left", va="top", fontsize=6, color="#444444",
            linespacing=1.1)
    for m, lab in (("M1", "M1 menu awal"), ("M2", "M2 layar mati")):
        ax.axhline(P(m), color="#777777", lw=0.9, ls=(0, (4, 3)), zorder=2)
        ax.text(108, P(m), f"{lab}\n{koma(P(m), 3)} W", ha="left", va="center", fontsize=6, color="#444444",
                linespacing=1.1)
    ax.set_xlim(0, 106); ax.set_ylim(0, 1.2)
    ax.set_xticks([0, 10, 25, 50, 75, 100])
    ax.set_xlabel("Kecerahan layar (%)"); ax.set_ylabel("Daya (W)")
    ax.yaxis.set_major_formatter(plt.FuncFormatter(lambda v, _: koma(v, 1)))
    ax.yaxis.grid(True, color="#E6E6E6", lw=0.5); ax.set_axisbelow(True)
    ax.legend(loc="upper left", handlelength=1.6)
    ax.text(0.0, -0.20, "Batang galat = ± SD 30 sampel dalam satu kali pengukuran.", transform=ax.transAxes,
            fontsize=5.6, color="#555555", va="top")
    save(fig, OUT, "gambar_5_4_daya_vs_kecerahan")


# =============================================================== Gambar 5.5 uji pengosongan parsial (M3b)
def gambar_5_5():
    import numpy as np
    rows = list(csv.DictReader(open(os.path.join(os.path.dirname(DAYA), "uji_daya3_pengosongan.csv"))))
    t = np.array([float(r["waktu_jam"]) for r in rows])
    E = np.array([float(r["energi_mWh"]) for r in rows]) / 1000
    P = np.array([float(r["daya_W"]) for r in rows])
    mah = int(rows[-1]["muatan_mAh"])
    tend, Eend = t[-1], E[-1]
    pav = Eend / tend                                   # 0,596 W
    a, b = np.polyfit(t, E, 1)
    r2 = 1 - ((E - (a * t + b)) ** 2).sum() / ((E - E.mean()) ** 2).sum()
    ESEL = 18.5; EFF = (ESEL * 0.85, ESEL * 0.80)           # 15,725 dan 14,8 Wh
    tx = [e / pav for e in EFF]                          # 26,3 dan 24,8 jam
    XMAX = 28
    fig, ae = plt.subplots(figsize=(5.8, 3.4))
    ap = ae.twinx()
    ap.spines["right"].set_visible(True)
    ae.axvspan(tend, XMAX, color="#F4F4F4", lw=0, zorder=0)
    ae.axvline(tend, color=INK, lw=0.9, zorder=2)
    ae.set_xlim(0, XMAX)
    ae.yaxis.grid(True, color="#E6E6E6", lw=0.5); ae.set_axisbelow(True)
    ae.set_zorder(ap.get_zorder() + 1); ae.patch.set_visible(False)
    # --- panel energi
    for e, lab, va, dy in ((ESEL, f"energi sel {koma(ESEL)} Wh", "bottom", 0.25),
                           (EFF[0], f"energi efektif η = 85%: {koma(EFF[0])} Wh", "bottom", 0.25),
                           (EFF[1], f"energi efektif η = 80%: {koma(EFF[1])} Wh", "top", -0.25)):
        ae.axhline(e, color="#777777", lw=0.8, ls=(0, (4, 3)), zorder=2)
        ae.text(tend + 0.35, e + dy, lab, ha="left", va=va, fontsize=6, color="#444444")
    xe = np.array([tend, XMAX])
    ae.plot(xe, pav * xe, color=ACC, lw=1.3, ls=(0, (4, 2.5)), zorder=3,
            label=f"Ekstrapolasi, daya tetap {koma(pav, 3)} W")
    ae.plot(t, E, color=ACC, lw=1.8, marker="o", ms=3.6, mec="white", mew=0.5, zorder=4,
            label="Energi terukur (17 foto meter, tiap 30 menit)")
    for x, e in zip(tx, EFF):
        ae.plot([x, x], [0, e], color=INK, lw=0.8, ls=(0, (1, 1.6)), zorder=2)
        ae.plot([x], [e], marker="o", ms=4, mfc="white", mec=ACC, mew=1.0, zorder=5)
    ae.text(sum(tx) / 2, 0.5, f"{koma(min(tx))}–{koma(max(tx))} jam", ha="center", va="bottom", fontsize=6,
            bbox=dict(fc="#F4F4F4", ec="none", pad=0.6), zorder=6)
    ae.text(tend + 0.35, 2.9, f"uji dihentikan, {koma(tend, 2)} jam\n{koma(Eend, 3)} Wh ({mah} mAh)",
            ha="left", va="top", fontsize=6, linespacing=1.15, zorder=6)
    ae.text(XMAX - 0.3, 19.6, "ekstrapolasi", ha="right", va="top", fontsize=6, color="#777777", style="italic")
    ae.set_ylim(0, 20); ae.set_yticks(range(0, 21, 4))
    ae.set_ylabel("Energi terpakai (Wh)")
    ap.plot(t, P, color="#9A9A9A", lw=0.8, marker="o", ms=2.4, zorder=3, label="Daya sesaat tiap foto (sumbu kanan)")
    ap.set_ylim(0, 3); ap.set_yticks([0, 0.5, 1, 1.5, 2, 2.5, 3])
    ap.yaxis.set_major_formatter(plt.FuncFormatter(lambda v, _: koma(v, 1)))
    ap.set_ylabel("Daya (W)")
    h_, l_ = ae.get_legend_handles_labels(); h2, l2 = ap.get_legend_handles_labels()
    ae.legend(h_[::-1] + h2, l_[::-1] + l2, loc="lower left", bbox_to_anchor=(0.0, 1.01), ncol=2, handlelength=2.2,
              columnspacing=1.6, borderaxespad=0.2)
    ae.set_xticks(range(0, XMAX + 1, 4))
    ae.set_xlabel("Waktu (jam)")
    fig.text(0.125, -0.02, "Mode M3b (membaca, kecerahan 50%, buzzer aktif). Regresi linear energi terukur: "
             "R² > 0,9999.", fontsize=5.6, color="#555555", va="top")
    save(fig, OUT, "gambar_5_5_uji_pengosongan_m3b")
    print("5.5: P_rata", round(pav, 4), "W; I_rata", round(mah / tend, 1), "mA; R2", round(r2, 6),
          "; t_habis", [round(x, 2) for x in tx], "; P min/max", P.min(), P.max(), "; slope", round(a, 4))



if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    gambar_5_4()
    gambar_5_5()
    print("ok")

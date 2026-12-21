"""Gambar Bab 5 (5.1-5.3) dari log serial edge_dev_app2 (1 sesi, ±11 menit).
Pemakaian: python3 bab5_app2.py <folder_output> <serial.txt>
"""
import os, sys, statistics as stt
from common import *
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle

OUT, LOG = sys.argv[1], sys.argv[2]
PH = [("isi buffer", 0, 1, "#E9E9E9"), ("pemanasan", 1, 3, "#E3EFFA"), ("baseline", 3, 8, "#FFF5D6"),
      ("pemantauan", 8, 40, "#FCEDEB")]
plt.rcParams.update({"axes.spines.top": False, "axes.spines.right": False, "axes.linewidth": 0.7,
                     "axes.edgecolor": "#555555", "xtick.color": "#333333", "ytick.color": "#333333",
                     "xtick.labelsize": 6.5, "ytick.labelsize": 6.5, "axes.labelsize": 7,
                     "xtick.major.width": 0.6, "ytick.major.width": 0.6, "legend.fontsize": 6.3,
                     "legend.frameon": False, "axes.formatter.use_locale": False})


def koma(x, nd=1):
    return f"{x:.{nd}f}".replace(".", ",")


def baca(p):
    st, prof, hr, lbl, sesi = [], [], [], [], {}
    for raw in open(p, encoding="utf-8"):
        jam, _, line = raw.strip().partition(" -> ")
        h, m, s = jam.split(":"); tw = int(h) * 3600 + int(m) * 60 + float(s)
        f = line.split(",")
        if f[0] == "ST":
            st.append({k: float(v.rstrip("%")) for k, v in (x.split("=") for x in f[1:])})
        elif f[0] == "PROF":
            prof.append({k: float(v) for k, v in (x.split("=") for x in f[2:])})
        elif f[0] == "HR":
            hr.append((float(f[1]), float(f[2]), tw))
        elif f[0] == "LBL":
            lbl.append((float(f[1]), int(f[2]), tw))
        elif f[0] == "SESI":
            sesi[f[1]] = tw
    return st, prof, hr, lbl, sesi


ST, PROF, HR, LBL, SESI = baca(LOG)
RUN = [r for r in ST if r["dsp_upd_avg_ms"] > 0]
TAHAP = ["fase", "hp", "jantung", "pca", "spektrum", "viterbi"]
A = [7.22, 3.39, 3.40, 2.35, 4.66, 1.04]                     # versi tanpa antarmuka (2 Des 2026)
B = [stt.mean(p[k] for p in PROF) for k in TAHAP]


def shade(ax, label=False, xmax=12):
    for name, a, b, c in PH:
        ax.axvspan(a, b, color=c, lw=0, zorder=0)
        if label:
            ax.text((a + min(b, xmax)) / 2, 1.01, name, transform=ax.get_xaxis_transform(), ha="center",
                    va="bottom", fontsize=5.6, color="#666666")


def gambar_5_1():
    fig, (a1, a2) = plt.subplots(2, 1, figsize=(6.3, 4.4), sharex=True, gridspec_kw=dict(hspace=0.14))
    xmax = 11.5
    for ax in (a1, a2):
        shade(ax, label=(ax is a1), xmax=xmax); ax.set_xlim(0, xmax)
        ax.yaxis.grid(True, color="#E2E2E2", lw=0.5, zorder=0.5)
    a1.plot([r["t"] / 60 for r in ST], [r["cpu"] for r in ST], color=ACC, lw=0.9, zorder=3)
    a1.axhline(100, color=ACC, lw=0.7, zorder=2)
    a1.axhline(33.3, color="#777777", lw=0.9, ls=(0, (4, 3)), zorder=2)
    a1.text(xmax - 0.1, 35.5, "versi tanpa antarmuka (33,3%)", ha="right", va="bottom", fontsize=5.8, color="#555555")
    a1.set_ylim(0, 105); a1.set_ylabel("CPU total (%)")
    a2.plot([r["t"] / 60 for r in RUN], [r["dsp_upd_avg_ms"] for r in RUN], color=ACC, lw=0.9, zorder=3,
            label="rata-rata per 5 s")
    a2.plot([r["t"] / 60 for r in RUN], [r["dsp_upd_max_ms"] for r in RUN], color=INK, lw=0.6, ls=":", zorder=3,
            label="maksimum per 5 s")
    a2.axhline(500, color=ACC, lw=1.6, zorder=2)
    a2.text(xmax - 0.1, 507, "tenggat 0,5 s (500 ms)", ha="right", va="bottom", fontsize=5.8, color=ACC)
    a2.axhline(149.6, color="#777777", lw=0.9, ls=(0, (4, 3)), zorder=2)
    a2.text(xmax - 0.1, 156, "versi tanpa antarmuka (149,6 ms)", ha="right", va="bottom", fontsize=5.8, color="#555555")
    a2.set_ylim(0, 550); a2.set_ylabel("Waktu pembaruan HR (ms)")
    a2.set_xlabel("Waktu sesi (menit)"); a2.set_xticks(range(0, 12, 1))
    a2.legend(loc="lower right", bbox_to_anchor=(1.0, 0.36), ncol=2, handlelength=1.6)
    save(fig, OUT, "gambar_5_1_cpu_dan_waktu_pembaruan")


def gambar_5_2():
    cats = ["Fase", "Band-pass\nlebar", "Band-pass\njantung", "PCA", "Spektrum", "Viterbi"]
    fig, ax = plt.subplots(figsize=(6.3, 3.0))
    x = range(len(cats)); w = 0.36
    ax.bar([i - w / 2 - 0.01 for i in x], A, w, color="#C9C9C9", label="Versi tanpa antarmuka", zorder=3)
    ax.bar([i + w / 2 + 0.01 for i in x], B, w, color=ACC, label="Versi lengkap (rata-rata sesi uji)", zorder=3)
    for i in x:
        ax.text(i - w / 2 - 0.01, A[i] + 0.25, koma(A[i], 2), ha="center", va="bottom", fontsize=5.8)
        ax.text(i + w / 2 + 0.01, B[i] + 0.25, koma(B[i], 2), ha="center", va="bottom", fontsize=5.8)
        ax.text(i, max(A[i], B[i]) + 1.55, f"×{koma(B[i] / A[i], 2)}", ha="center", va="bottom", fontsize=6.3,
                weight="bold", color=INK)
    ax.set_xticks(list(x)); ax.set_xticklabels(cats, fontsize=6.6)
    ax.set_ylabel("Siklus CPU per pembaruan (juta)")
    ax.set_ylim(0, 21); ax.set_xlim(-0.6, 5.6); ax.set_yticks([0, 5, 10, 15, 20])
    ax.yaxis.grid(True, color="#E6E6E6", lw=0.6, zorder=0); ax.set_axisbelow(True)
    ax.tick_params(axis="x", length=0)
    ax.legend(loc="upper center", bbox_to_anchor=(0.43, 1.0), ncol=1, handlelength=1.2)
    ta, tb = sum(A), sum(B)
    ax.text(0.985, 0.97, f"Total enam tahap:\n{koma(ta, 2)} → {koma(tb, 2)} juta siklus (×{koma(tb / ta, 2)})",
            transform=ax.transAxes, ha="right", va="top", fontsize=6.3,
            bbox=dict(fc="white", ec="#AAAAAA", lw=0.6, boxstyle="round,pad=0.35"))
    save(fig, OUT, "gambar_5_2_siklus_cpu_per_tahap")


def gambar_5_3():
    hr1 = HR[0][2] - SESI["MULAI"]
    fig, ax = canvas(6.3, 1.72)
    x0, x1 = 0.35, 6.05
    sc = (x1 - x0) / 600
    X = lambda t: x0 + t * sc
    yl = 1.30
    cols = ["#E3E3E3", "#D6E9F8", "#FFF1C1", ACC_L]
    segs = [("Isi buffer\n0–60 s", 0, 60), ("Pemanasan\n60–180 s", 60, 180), ("Baseline\n180–480 s", 180, 480),
            ("Pemantauan\n≥ 480 s", 480, 600)]
    for (t, a, b), c in zip(segs, cols):
        ax.add_patch(Rectangle((X(a), yl), (b - a) * sc, 0.30, fc=c, ec=INK, lw=0.6))
        ax.text(X((a + b) / 2), yl + 0.15, t, ha="center", va="center", fontsize=6, linespacing=1.15)
    ax.plot([x0, x1], [yl, yl], color=INK, lw=0.8)
    for t in range(0, 601, 60):
        ax.plot([X(t)] * 2, [yl, yl - 0.04], color=INK, lw=0.6)
        ax.text(X(t), yl - 0.05, str(t), ha="center", va="top", fontsize=5.4)
    ax.text(x0 - 0.06, yl - 0.05, "t (s)", ha="right", va="top", fontsize=5.4)
    yw = 0.98
    for k in range(8):
        ax.add_patch(Rectangle((X(190 + 30 * k), yw - k * 0.045), 60 * sc, 0.028, fc="#D4A900", ec="none"))
    ax.text(X(330), yw - 8 * 0.045 - 0.02, "8 window baseline", ha="center", va="top", fontsize=5.6, color="#7A6200")
    ax.add_patch(Rectangle((X(480), yw - 0.10), 60 * sc, 0.05, fc=ACC, ec="none"))
    ax.text(X(510), yw - 0.13, "window ΔIBI + tren\npertama", ha="center", va="top", fontsize=5.4, color=ACC,
            linespacing=1.1)
    for t in (540, 570, 600):
        ax.plot([X(t)] * 2, [yl - 0.20, yl - 0.12], color=ACC if t == 540 else GREY, lw=0.9)
    ax.text(X(585), yl - 0.22, "keputusan tiap 30 s", ha="center", va="top", fontsize=5.2, color=GREY)
    ym = 0.30
    for t, lab in [(0, "Radar ON\n(0 s)"), (hr1, f"HR pertama\n({koma(hr1)} s, terukur)"),
                   (180, "Mulai baseline\n(180 s)"), (480, "Baseline selesai\n(480 s)")]:
        ax.plot([X(t)], [ym + 0.18], marker="^", ms=5, color=INK)
        ax.text(X(t), ym + 0.10, lab, ha="center", va="top", fontsize=5.6, linespacing=1.1)
    ax.plot([X(540)], [ym + 0.18], marker="*", ms=10, color=ACC)
    ax.text(X(540) + 0.12, ym + 0.18, f"Keputusan pertama\n({koma(LBL[0][0])} s, terukur)", ha="left",
            va="center", fontsize=5.6, color=ACC, weight="bold", linespacing=1.1)
    save(fig, OUT, "gambar_5_3_garis_waktu_keputusan_pertama")


if __name__ == "__main__":
    gambar_5_1(); gambar_5_2(); gambar_5_3()
    print("PROF", [round(b, 2) for b in B], round(sum(B), 2), "HR1", round(HR[0][2] - SESI["MULAI"], 2))

"""Gambar Bab 5 (5.1-5.3) dari rekaman Sesi 3 (edge_dev_app4, 22 Des 2026, ±20 menit, tanpa Serial Monitor).
Sesi 3: mode layar diam otomatis 720-1.020,7 s; tugas kognitif 720-±1.020 s (mulai di buzzer 720 s; buzzer selesai 960 s, tugas baru berhenti menit 17).
Pemakaian: python3 bab5_sesi3.py <folder_output> <serial_monitor.txt>
"""
import sys, statistics as stt
from common import *
import matplotlib.pyplot as plt

OUT, LOG = sys.argv[1], sys.argv[2]
DIAM = (720.0, 1020.7)
TUGAS = (720.0, 1020.0)  # buzzer selesai 960 s, tugas sebenarnya berhenti ±1.020 s (menit 17)
BATAS = -15.35
PH = [("buffer", 0, 60, "#E9E9E9"), ("pemanasan", 60, 180, "#E3EFFA"), ("baseline", 180, 480, "#FFF5D6"),
      ("pemantauan", 480, 1220, "#FFFFFF")]
plt.rcParams.update({"axes.spines.top": False, "axes.spines.right": False, "axes.linewidth": 0.7,
                     "axes.edgecolor": "#555555", "xtick.color": "#333333", "ytick.color": "#333333",
                     "xtick.labelsize": 6.5, "ytick.labelsize": 6.5, "axes.labelsize": 7,
                     "xtick.major.width": 0.6, "ytick.major.width": 0.6, "legend.fontsize": 6.3,
                     "legend.frameon": False, "axes.formatter.use_locale": False})
DIAM_C, TUGAS_C = "#DDE7F0", "#F6D5D0"


def koma(x, nd=1):
    return f"{x:.{nd}f}".replace(".", ",")


def baca(p):
    st, prof, lbl = [], [], []
    for raw in open(p, encoding="utf-8", errors="replace"):
        line = raw.strip().split(" -> ")[-1]
        f = line.split(",")
        if f[0] == "ST":
            st.append({k: float(v.rstrip("%")) for k, v in (x.split("=") for x in f[1:])})
        elif f[0] == "PROF" and st:
            d = {k: float(v) for k, v in (x.split("=") for x in f[2:])}
            d["t"] = st[-1]["t"]; prof.append(d)
        elif f[0] == "LBL":
            lbl.append((float(f[1]), int(f[2]), float(f[6])))
    return st, prof, lbl


ST, PROF, LBL = baca(LOG)
RUN = [r for r in ST if r["dsp_upd_avg_ms"] > 0]
TAHAP = ["fase", "hp", "jantung", "pca", "spektrum", "viterbi"]
A = [7.22, 3.39, 3.40, 2.35, 4.66, 1.04]                     # versi tanpa antarmuka (2 Des 2026)


def mode(t):
    if t < 60 or abs(t - DIAM[0]) < 6 or abs(t - DIAM[1]) < 6:
        return None
    return "diam" if DIAM[0] < t < DIAM[1] else "normal"


N = [stt.mean(p[k] for p in PROF if mode(p["t"]) == "normal") for k in TAHAP]
Dm = [stt.mean(p[k] for p in PROF if mode(p["t"]) == "diam") for k in TAHAP]


def shade(ax, label=False):
    for name, a, b, c in PH:
        ax.axvspan(a / 60, b / 60, color=c, lw=0, zorder=0)
        if label and name != "pemantauan":
            ax.text((a + b) / 120, 1.01, name, transform=ax.get_xaxis_transform(), ha="center", va="bottom",
                    fontsize=5.6, color="#666666")
    ax.axvspan(DIAM[0] / 60, DIAM[1] / 60, color=DIAM_C, lw=0, zorder=0.2)
    if label:
        ax.text((DIAM[0] + DIAM[1]) / 120, 1.01, "mode layar diam", transform=ax.get_xaxis_transform(),
                ha="center", va="bottom", fontsize=5.6, color="#2F5C85")


def gambar_5_1():
    fig, (a1, a2) = plt.subplots(2, 1, figsize=(6.3, 4.4), sharex=True, gridspec_kw=dict(hspace=0.14))
    xmax = 20.4
    for ax in (a1, a2):
        shade(ax, label=(ax is a1)); ax.set_xlim(0, xmax)
        ax.yaxis.grid(True, color="#E2E2E2", lw=0.5, zorder=0.5)
    a1.plot([r["t"] / 60 for r in ST], [r["cpu"] for r in ST], color=ACC, lw=0.9, zorder=3, label="CPU total")
    a1.plot([r["t"] / 60 for r in ST], [r["ui"] for r in ST], color="#2F5C85", lw=0.7, zorder=3, label="task ui")
    a1.axhline(33.3, color="#777777", lw=0.9, ls=(0, (4, 3)), zorder=2)
    a1.text(1.2, 30.5, "versi tanpa antarmuka (33,3%)", ha="left", va="top", fontsize=5.8, color="#555555")
    a1.text((DIAM[0] + DIAM[1]) / 120, 25, "CPU 31,8%\nui 0,1%", ha="center", va="top", fontsize=5.8, color="#2F5C85")
    a1.text(18.6, 25, "CPU 37,1%\nui 0,7%", ha="center", va="top", fontsize=5.8, color=INK)
    a1.set_ylim(0, 50); a1.set_ylabel("Pemakaian CPU (%)")
    a1.legend(loc="center left", bbox_to_anchor=(0.0, 0.36), ncol=1, handlelength=1.6)
    a2.plot([r["t"] / 60 for r in RUN], [r["dsp_upd_avg_ms"] for r in RUN], color=ACC, lw=0.9, zorder=3,
            label="rata-rata per 5 s")
    a2.plot([r["t"] / 60 for r in RUN], [r["dsp_upd_max_ms"] for r in RUN], color=INK, lw=0.6, ls=":", zorder=3,
            label="maksimum per 5 s")
    a2.axhline(500, color=ACC, lw=1.6, zorder=2)
    a2.text(xmax - 0.1, 507, "tenggat 0,5 s (500 ms)", ha="right", va="bottom", fontsize=5.8, color=ACC)
    a2.axhline(149.6, color="#777777", lw=0.9, ls=(0, (4, 3)), zorder=2)
    a2.text(xmax - 0.1, 140, "versi tanpa antarmuka (149,6 ms)", ha="right", va="top", fontsize=5.8,
            color="#555555")
    a2.set_ylim(0, 550); a2.set_ylabel("Waktu pembaruan HR (ms)")
    a2.set_xlabel("Waktu sesi (menit)"); a2.set_xticks(range(0, 21, 1))
    a2.legend(loc="lower right", bbox_to_anchor=(1.0, 0.45), ncol=2, handlelength=1.6)
    save(fig, OUT, "gambar_5_1_cpu_dan_waktu_pembaruan")


def gambar_5_2():
    cats = ["Fase", "Band-pass\nlebar", "Band-pass\njantung", "PCA", "Spektrum", "Viterbi"]
    fig, ax = plt.subplots(figsize=(6.3, 3.0))
    x = list(range(len(cats))); w = 0.26
    S = [(A, "#C9C9C9", "Versi tanpa antarmuka"), (N, ACC, "Sesi 3, layar normal"),
         (Dm, "#2F5C85", "Sesi 3, layar diam")]
    for j, (v, c, lab) in enumerate(S):
        off = (j - 1) * (w + 0.01)
        ax.bar([i + off for i in x], v, w, color=c, label=lab, zorder=3)
        for i in x:
            ax.text(i + off, v[i] + 0.15, koma(v[i], 2), ha="center", va="bottom", fontsize=5.0, rotation=90)
    ax.set_xticks(x); ax.set_xticklabels(cats, fontsize=6.6)
    ax.set_ylabel("Siklus CPU per pembaruan (juta)")
    ax.set_ylim(0, 12); ax.set_xlim(-0.6, 5.6); ax.set_yticks([0, 2, 4, 6, 8, 10])
    ax.yaxis.grid(True, color="#E6E6E6", lw=0.6, zorder=0); ax.set_axisbelow(True)
    ax.tick_params(axis="x", length=0)
    ax.legend(loc="upper center", bbox_to_anchor=(0.55, 1.0), ncol=1, handlelength=1.2)
    ta, tn, td = sum(A), sum(N), sum(Dm)
    ax.text(0.985, 0.97, f"Total enam tahap (juta siklus):\ntanpa antarmuka {koma(ta, 2)}\n"
            f"layar normal {koma(tn, 2)} (×{koma(tn / ta, 2)})\nlayar diam {koma(td, 2)} (×{koma(td / ta, 2)})",
            transform=ax.transAxes, ha="right", va="top", fontsize=6.0, linespacing=1.3,
            bbox=dict(fc="white", ec="#AAAAAA", lw=0.6, boxstyle="round,pad=0.35"))
    save(fig, OUT, "gambar_5_2_siklus_cpu_per_tahap")


def gambar_5_3():
    fig, ax = plt.subplots(figsize=(6.3, 3.1))
    for name, a, b, c in PH:
        ax.axvspan(a / 60, b / 60, color=c, lw=0, zorder=0)
        if name != "pemantauan":
            ax.text((a + b) / 120, 1.01, name, transform=ax.get_xaxis_transform(), ha="center", va="bottom",
                    fontsize=5.6, color="#666666")
    ax.axvspan(TUGAS[0] / 60, TUGAS[1] / 60, color=TUGAS_C, lw=0, zorder=0.2)
    ax.text((TUGAS[0] + TUGAS[1]) / 120, 1.01, "mengerjakan tugas kognitif (detik 720–±1.020)", transform=ax.get_xaxis_transform(),
            ha="center", va="bottom", fontsize=5.8, color=ACC)
    ax.axhline(BATAS, color=INK, lw=0.9, ls=(0, (4, 3)), zorder=2)
    ax.text(0.3, BATAS - 8, "batas keputusan −15,35 ms", ha="left", va="top", fontsize=5.8, color=INK)
    xs = [t / 60 for t, _, _ in LBL]; ys = [s for _, _, s in LBL]
    ax.plot(xs, ys, color="#777777", lw=0.7, zorder=3)
    for t, lab, s in LBL:
        ax.plot(t / 60, s, marker="o", ms=4.2, mfc=ACC if lab == 1 else "white", mec=ACC if lab == 1 else INK,
                mew=0.8, zorder=4)
    ax.plot([], [], marker="o", ls="", ms=4.2, mfc=ACC, mec=ACC, label="keputusan TUGAS")
    ax.plot([], [], marker="o", ls="", ms=4.2, mfc="white", mec=INK, label="keputusan PEMULIHAN")
    t0 = LBL[0][0]
    ax.annotate(f"keputusan pertama\n({koma(t0)} s)", xy=(t0 / 60, LBL[0][2]), xytext=(6.6, 175), fontsize=5.8,
                ha="center", arrowprops=dict(arrowstyle="-|>", lw=0.6, color=INK, mutation_scale=6))
    t_on = next(t for t, l, _ in LBL if l == 1 and t > TUGAS[0])
    t_off = next(t for t, l, _ in LBL if l == 0 and t > TUGAS[1])
    y = -120
    for a, b, txt in [(TUGAS[0], t_on, f"{t_on - TUGAS[0]:.0f} s"), (TUGAS[1], t_off, f"{t_off - TUGAS[1]:.0f} s")]:
        ax.annotate("", xy=(b / 60, y), xytext=(a / 60, y),
                    arrowprops=dict(arrowstyle="<|-|>", lw=0.7, color=ACC, mutation_scale=6, shrinkA=0, shrinkB=0))
        ax.plot([a / 60] * 2, [y - 12, y + 12], color=ACC, lw=0.7); ax.plot([b / 60] * 2, [y - 12, y + 12], color=ACC, lw=0.7)
        ax.text((a + b) / 120, y - 16, txt, ha="center", va="top", fontsize=6.0, color=ACC, weight="bold")
    ax.set_xlim(0, 20.4); ax.set_xticks(range(0, 21, 1)); ax.set_ylim(-170, 240)
    ax.set_xlabel("Waktu sesi (menit)"); ax.set_ylabel("Skor ΔIBI + 0,0584 × tren (ms)")
    ax.yaxis.grid(True, color="#E6E6E6", lw=0.5, zorder=0.5)
    ax.legend(loc="upper left", bbox_to_anchor=(0.0, 0.93), handlelength=1.0)
    save(fig, OUT, "gambar_5_3_garis_waktu_keputusan")


if __name__ == "__main__":
    gambar_5_1(); gambar_5_2(); gambar_5_3()
    print("normal", [round(v, 2) for v in N], round(sum(N), 2), "diam", [round(v, 2) for v in Dm], round(sum(Dm), 2))

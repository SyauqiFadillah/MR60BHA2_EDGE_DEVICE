"""Gambar Bab 5: 5.1, 5.2, 5.3, 5.4, 5.6, 5.7 (penomoran sesuai file gabungan).
Pemakaian: python3 bab5.py <folder_output> <folder data_live> <ringkasan uji daya csv> [5_1 5_2 ...]
"""
import csv, json, os, sys, statistics as stt
from common import *
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D
from matplotlib.patches import Patch

OUT, DATA, DAYA = sys.argv[1], sys.argv[2], sys.argv[3]
SES = ["S01", "S02", "S03", "S04", "S05", "S06"]
# palet kategorikal tervalidasi (slot 1-6)
SCOL = ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17"]
PH = [("isi buffer", 0, 1, "#E9E9E9"), ("pemanasan", 1, 3, "#E3EFFA"), ("baseline", 3, 8, "#FFF5D6"),
      ("monitoring", 8, 40, "#FCEDEB")]
plt.rcParams.update({"axes.spines.top": False, "axes.spines.right": False, "axes.linewidth": 0.7,
                     "axes.edgecolor": "#555555", "xtick.color": "#333333", "ytick.color": "#333333",
                     "xtick.labelsize": 6.5, "ytick.labelsize": 6.5, "axes.labelsize": 7,
                     "xtick.major.width": 0.6, "ytick.major.width": 0.6, "legend.fontsize": 6.3,
                     "legend.frameon": False, "axes.formatter.use_locale": False})


def koma(x, nd=1):
    return f"{x:.{nd}f}".replace(".", ",")


def kv(line):
    d = {}
    for part in line.split(",")[1:]:
        if "=" in part:
            k, v = part.split("=", 1)
            try:
                d[k] = float(v.rstrip("%"))
            except ValueError:
                pass
    return d


def load(s):
    p = os.path.join(DATA, s)
    st = [d for d in (kv(r["line"]) for r in csv.DictReader(open(f"{p}/esp32_st.csv"))) if "t" in d and "cpu" in d]
    hr = [(float(r["t_esp_s"]), float(r["hr_bpm"]), float(r["host_t"])) for r in csv.DictReader(open(f"{p}/esp32_hr.csv"))]
    lbl = [(float(r["t_esp_s"]), int(r["label"]), float(r["d_ibi_ms"]), float(r["ibi_base_ms"]))
           for r in csv.DictReader(open(f"{p}/esp32_lbl.csv"))]
    ev = [(float(r["host_t"]), r["kind"], r["value"]) for r in csv.DictReader(open(f"{p}/events.csv"))]
    meta = json.load(open(f"{p}/meta.json"))
    off = stt.median(h - t for t, _, h in hr)          # host_t - t_esp
    blocks, cur = [], None
    for h, k, v in ev:
        if k == "block_start":
            cur = (v, h - off)
        elif k == "block_end" and cur:
            blocks.append((cur[0], cur[1], h - off)); cur = None
    return dict(st=st, hr=hr, lbl=lbl, blocks=blocks, meta=meta)


def shade_phases(ax, label=False):
    for name, a, b, c in PH:
        ax.axvspan(a, b, color=c, lw=0, zorder=0)
        if label:
            xm, yy, ha = ((a + min(b, 33)) / 2, 1.01, "center")
            if name == "isi buffer":
                xm, yy, ha = (0.05, 1.075, "left")
            ax.text(xm, yy, name, transform=ax.get_xaxis_transform(), ha=ha, va="bottom", fontsize=5.6,
                    color="#666666")


# =============================================================== Gambar 5.2 siklus per tahap (dulu 5.1)
def gambar_5_1():
    cats = ["Fase", "Band-pass\nlebar", "Band-pass\njantung", "PCA", "Spektrum", "Viterbi"]
    a = [7.22, 3.39, 3.40, 2.35, 4.66, 1.04]
    b = [17.28, 7.94, 7.92, 5.31, 11.14, 2.52]
    fig, ax = plt.subplots(figsize=(6.3, 3.0))
    x = range(len(cats))
    w = 0.36
    ax.bar([i - w / 2 - 0.01 for i in x], a, w, color="#C9C9C9", label="Versi tanpa antarmuka", zorder=3)
    ax.bar([i + w / 2 + 0.01 for i in x], b, w, color=ACC, label="Versi lengkap, rata-rata S01–S06", zorder=3)
    for i in x:
        ax.text(i - w / 2 - 0.01, a[i] + 0.25, koma(a[i], 2), ha="center", va="bottom", fontsize=5.8)
        ax.text(i + w / 2 + 0.01, b[i] + 0.25, koma(b[i], 2), ha="center", va="bottom", fontsize=5.8)
        ax.text(i, max(a[i], b[i]) + 1.55, f"×{koma(b[i] / a[i], 2)}", ha="center", va="bottom",
                fontsize=6.3, weight="bold", color=INK)
    ax.set_xticks(list(x)); ax.set_xticklabels(cats, fontsize=6.6)
    ax.set_ylabel("Siklus CPU per update (juta)")
    ax.set_ylim(0, 21); ax.set_xlim(-0.6, 5.6)
    ax.yaxis.grid(True, color="#E6E6E6", lw=0.6, zorder=0); ax.set_axisbelow(True)
    ax.tick_params(axis="x", length=0)
    ax.legend(loc="upper center", bbox_to_anchor=(0.43, 1.0), ncol=1, handlelength=1.2)
    ax.set_yticks([0, 5, 10, 15, 20])
    ax.text(0.985, 0.97, "Total enam tahap:\n22,06 → 52,10 juta siklus (×2,36)", transform=ax.transAxes,
            ha="right", va="top", fontsize=6.3, bbox=dict(fc="white", ec="#AAAAAA", lw=0.6,
                                                          boxstyle="round,pad=0.35"))
    save(fig, OUT, "gambar_5_2_siklus_cpu_per_tahap")


# =============================================================== Gambar 5.1 CPU & waktu update (dulu 5.2)
def gambar_5_2(S):
    fig, (a1, a2) = plt.subplots(2, 1, figsize=(6.3, 4.4), sharex=True,
                                 gridspec_kw=dict(hspace=0.14, height_ratios=[1, 1]))
    for ax in (a1, a2):
        shade_phases(ax, label=(ax is a1))
        ax.set_xlim(0, 33)
        ax.yaxis.grid(True, color="#E2E2E2", lw=0.5, zorder=0.5)
    for s, c in zip(SES, SCOL):
        st = S[s]["st"]
        t = [r["t"] / 60 for r in st]
        a1.plot(t, [r["cpu"] for r in st], color=c, lw=0.8, label=s, zorder=3)
        tt = [r["t"] / 60 for r in st if r["dsp_upd_avg_ms"] > 0]
        a2.plot(tt, [r["dsp_upd_avg_ms"] for r in st if r["dsp_upd_avg_ms"] > 0], color=c, lw=0.8, zorder=3)
    a1.axhline(100, color=ACC, lw=0.7, zorder=2)
    a1.axhline(33.3, color="#777777", lw=0.9, ls=(0, (4, 3)), zorder=2)
    a1.text(32.8, 35.5, "versi tanpa antarmuka (33,3%)", ha="right", va="bottom", fontsize=5.8, color="#555555")
    a1.set_ylim(0, 105); a1.set_ylabel("CPU total (%)")
    a2.axhline(500, color=ACC, lw=1.6, zorder=2)
    a2.text(32.8, 507, "jatah 0,5 s (500 ms)", ha="right", va="bottom", fontsize=5.8, color=ACC)
    a2.axhline(149.6, color="#777777", lw=0.9, ls=(0, (4, 3)), zorder=2)
    a2.text(32.8, 156, "versi tanpa antarmuka (149,6 ms)", ha="right", va="bottom", fontsize=5.8,
            color="#555555")
    a2.set_ylim(0, 560); a2.set_ylabel("Waktu update pipeline (ms)")
    a2.set_xlabel("Waktu sesi (menit)")
    a2.set_xticks(range(0, 34, 3))
    a1.legend(loc="lower right", bbox_to_anchor=(1.0, 0.06), ncol=6, handlelength=1.4, columnspacing=1.0)
    save(fig, OUT, "gambar_5_1_cpu_dan_waktu_update")


# =============================================================== Gambar 5.3 garis waktu
def gambar_5_3(S):
    hr_first = [S[s]["hr"][0][2] - float(S[s]["meta"]["start_host_t"]) for s in SES]
    fig, ax = canvas(6.3, 2.02)
    x0, x1 = 0.35, 6.05
    sc = (x1 - x0) / 600
    X = lambda t: x0 + t * sc
    yl = 1.30
    cols = ["#E3E3E3", "#D6E9F8", "#FFF1C1", ACC_L]
    segs = [("Isi buffer\n0–60 s", 0, 60), ("Pemanasan\n60–180 s", 60, 180), ("Baseline\n180–480 s", 180, 480),
            ("Monitoring\n≥ 480 s", 480, 600)]
    for (t, a, b), c in zip(segs, cols):
        ax.add_patch(Rectangle((X(a), yl), (b - a) * sc, 0.30, fc=c, ec=INK, lw=0.6))
        ax.text(X((a + b) / 2), yl + 0.15, t, ha="center", va="center", fontsize=6, linespacing=1.15)
    ax.text(x0 - 0.05, yl + 0.15, "Perangkat", ha="right", va="center", fontsize=6, weight="bold")
    # baris protokol
    yp = yl + 0.42
    for t, a, b in (("Adaptasi 0–180 s", 0, 180), ("Baseline 180–480 s", 180, 480)):
        ax.add_patch(Rectangle((X(a), yp), (b - a) * sc, 0.20, fc="white", ec=GREY, lw=0.6))
        ax.text(X((a + b) / 2), yp + 0.10, t, ha="center", va="center", fontsize=5.8, color="#444444")
    ax.text(x0 - 0.05, yp + 0.10, "Protokol", ha="right", va="center", fontsize=6, weight="bold", color="#444444")
    # sumbu
    ax.plot([x0, x1], [yl, yl], color=INK, lw=0.8)
    for t in range(0, 601, 60):
        ax.plot([X(t)] * 2, [yl, yl - 0.04], color=INK, lw=0.6)
        ax.text(X(t), yl - 0.05, str(t), ha="center", va="top", fontsize=5.4)
    ax.text(x0 - 0.06, yl - 0.05, "t (s)", ha="right", va="top", fontsize=5.4)
    # window baseline (di bawah sumbu)
    yw = 0.98
    for k in range(8):
        t0 = 190 + 30 * k
        ax.add_patch(Rectangle((X(t0), yw - k * 0.045), 60 * sc, 0.028, fc="#D4A900", ec="none"))
    ax.text(X(330), yw - 8 * 0.045 - 0.02, "8 window baseline", ha="center", va="top", fontsize=5.6, color="#7A6200")
    # window delta IBI pertama + keputusan
    ax.add_patch(Rectangle((X(480), yw - 0.10), 60 * sc, 0.05, fc=ACC, ec="none"))
    ax.text(X(510), yw - 0.13, "window ΔIBI\npertama", ha="center", va="top", fontsize=5.4, color=ACC, linespacing=1.1)
    for t in (540, 570, 600):
        ax.plot([X(t)] * 2, [yl - 0.20, yl - 0.12], color=ACC if t == 540 else GREY, lw=0.9)
    ax.text(X(585), yl - 0.22, "keputusan tiap 30 s", ha="center", va="top", fontsize=5.2, color=GREY)
    # penanda kejadian
    ym = 0.30
    marks = [(0, "Radar ON\n(0 s)", INK), (sum(hr_first) / 6, "HR pertama\n(60,5 s, terukur)", INK),
             (180, "Mulai baseline\n(180 s)", INK), (480, "Baseline selesai\n(480 s)", INK)]
    for t, lab, c in marks:
        ax.plot([X(t)], [ym + 0.18], marker="^", ms=5, color=c)
        ax.text(X(t), ym + 0.10, lab, ha="center", va="top", fontsize=5.6, linespacing=1.1)
    ax.plot([X(540)], [ym + 0.18], marker="*", ms=10, color=ACC)
    ax.text(X(540) + 0.12, ym + 0.18, "Label pertama\n(540 s, terukur\ndi 6 sesi)", ha="left", va="center",
            fontsize=5.6, color=ACC, weight="bold", linespacing=1.1)
    save(fig, OUT, "gambar_5_3_garis_waktu_label_pertama")
    return hr_first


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


# =============================================================== Gambar 5.6 HR & ΔIBI per peserta
BLK_COL = {"motorik": "#FFF3C4", "chimp1": "#FADADD", "chimp2": "#FADADD", "jeda": "#F1F1F1",
           "arahan_motorik": "#F1F1F1", "arahan_chimp1": "#F1F1F1", "arahan_chimp2": "#F1F1F1",
           "pemulihan": "#DDF0DD"}
BA = {"S01": 0.500, "S02": 0.229, "S03": 0.301, "S04": 0.750, "S05": 0.267, "S06": 0.557}


def gambar_5_6(S):
    import matplotlib.gridspec as gs
    fig = plt.figure(figsize=(6.3, 8.4))
    outer = gs.GridSpec(3, 2, figure=fig, hspace=0.24, wspace=0.16, left=0.085, right=0.99, top=0.975,
                        bottom=0.115)
    order = [["S01", "S04"], ["S02", "S05"], ["S03", "S06"]]
    for r in range(3):
        for c in range(2):
            s = order[r][c]
            D = S[s]
            inner = gs.GridSpecFromSubplotSpec(2, 1, subplot_spec=outer[r, c], height_ratios=[1.35, 1], hspace=0.06)
            ah = fig.add_subplot(inner[0]); ad = fig.add_subplot(inner[1], sharex=ah)
            for ax in (ah, ad):
                for name, a, b in D["blocks"]:
                    if name in BLK_COL:
                        ax.axvspan(a / 60, b / 60, color=BLK_COL[name], lw=0, zorder=0)
                ax.set_xlim(0, 33)
            t = [h[0] / 60 for h in D["hr"]]
            ah.plot(t, [h[1] for h in D["hr"]], color=ACC, lw=0.45, zorder=3)
            base = D["lbl"][0][3]
            ah.axhline(60000 / base, color="#666666", lw=0.8, ls=(0, (4, 3)), zorder=2)
            ah.set_ylim(55, 155); ah.set_yticks([60, 80, 100, 120, 140])
            ah.tick_params(labelbottom=False)
            lt = [l[0] / 60 for l in D["lbl"]]
            cols = [ACC if l[1] == 1 else ("#555555" if l[1] == 0 else "white") for l in D["lbl"]]
            ad.axhline(-11.909, color=INK, lw=0.7, ls=(0, (3, 2)), zorder=2)
            ad.axhline(0, color="#BBBBBB", lw=0.5, zorder=1)
            ad.scatter(lt, [l[2] for l in D["lbl"]], s=9, c=cols, edgecolors="white", linewidths=0.4, zorder=4)
            ad.set_ylim(-250, 250); ad.set_yticks([-200, -100, 0, 100, 200])
            ad.set_xticks(range(0, 34, 6))
            if c == 0:
                ah.set_ylabel("HR (bpm)", fontsize=6.5)
                ad.set_ylabel("ΔIBI (ms)", fontsize=6.5)
            if r == 2:
                ad.set_xlabel("Waktu sesi (menit)", fontsize=6.5)
            var = "motorik awal" if c == 0 else "motorik akhir"
            ah.text(0.012, 0.95, f"{s} · {var} · BA {koma(BA[s], 3)}", transform=ah.transAxes, fontsize=6.3,
                    weight="bold", va="top", ha="left", bbox=dict(fc="white", ec="none", pad=0.8, alpha=0.85),
                    zorder=6)
            for ax in (ah, ad):
                ax.tick_params(labelsize=5.8)
    handles = [Line2D([], [], color=ACC, lw=0.9, label="HR perangkat (tiap 0,5 s)"),
               Line2D([], [], color="#666666", lw=0.9, ls=(0, (4, 3)), label="HR baseline (60.000 / IBI baseline)"),
               Line2D([], [], color=INK, lw=0.8, ls=(0, (3, 2)), label="ambang ΔIBI −11,9 ms"),
               Line2D([], [], marker="o", lw=0, color=ACC, ms=4, label="keputusan TUGAS"),
               Line2D([], [], marker="o", lw=0, color="#555555", ms=4, label="keputusan PEMULIHAN"),
               Patch(fc="#FFF3C4", label="motorik"), Patch(fc="#FADADD", label="CHIMP 1 / CHIMP 2"),
               Patch(fc="#F1F1F1", label="jeda / arahan"), Patch(fc="#DDF0DD", label="pemulihan"),
               Patch(fc="white", ec="#BBBBBB", lw=0.5, label="adaptasi / baseline")]
    fig.legend(handles=handles, loc="lower center", ncol=4, fontsize=5.9, bbox_to_anchor=(0.53, 0.0),
               handlelength=1.6, columnspacing=1.2)
    save(fig, OUT, "gambar_5_6_hr_dibi_per_peserta")


# =============================================================== Gambar 5.7 SUS
def gambar_5_7():
    sus = {"S01": 90.0, "S02": 82.5, "S03": 92.5, "S04": 77.5, "S05": 90.0, "S06": 85.0, "S07": 97.5,
           "S08": 80.0, "S09": 92.5, "S10": 85.0, "S11": 85.0, "S12": 92.5}
    items = sorted(sus.items(), key=lambda kv: (-kv[1], kv[0]))
    fig, (ax, ab) = plt.subplots(2, 1, figsize=(6.3, 4.1), sharex=True,
                                 gridspec_kw=dict(height_ratios=[1, 0.13], hspace=0.08))
    G_EX, G_GD = "#1E7B34", "#9ED3A6"
    ys = list(range(len(items)))[::-1]
    for y, (s, v) in zip(ys, items):
        ex = v >= 85
        ax.barh(y, v, height=0.62, color=G_EX if ex else G_GD, zorder=3)
        ax.text(v - 1.0, y, koma(v), va="center", ha="right", fontsize=6.2, color="white" if ex else INK,
                weight="bold", zorder=5)
    ax.set_yticks(ys); ax.set_yticklabels([s for s, _ in items], fontsize=6.5)
    ax.set_ylim(-0.6, len(items) - 0.4)
    ax.tick_params(axis="y", length=0)
    ax.set_xlim(0, 100)
    ax.xaxis.grid(True, color="#E8E8E8", lw=0.5, zorder=0)
    lines = [(68, "#8A8A8A", "rata-rata umum (68)"), (85.5, "#E67E22", "Excellent, Bangor dkk. (85,5)"),
             (87.5, INK, "rata-rata perangkat (87,5)")]
    hl = [Patch(fc=G_EX, label="Excellent (≥ 85)"), Patch(fc=G_GD, label="Good (73–< 85)")]
    for x, c, lab in lines:
        ax.axvline(x, color=c, lw=1.0, ls=(0, (4, 3)), zorder=4)
        hl.append(Line2D([], [], color=c, lw=1.0, ls=(0, (4, 3)), label=lab))
    ax.legend(handles=hl, loc="lower center", bbox_to_anchor=(0.5, 1.0), ncol=3, fontsize=6.2,
              handlelength=1.8, columnspacing=1.4)
    # pita skala adjektiva Bangor dkk. (2009); garis tegak = nilai rata-rata tiap adjektiva
    adj = [("Awful", 20.3), ("Poor", 35.7), ("OK", 50.9), ("Good", 71.4), ("Excellent", 85.5),
           ("Best\nImaginable", 90.9)]
    edges = [0] + [(adj[i][1] + adj[i + 1][1]) / 2 for i in range(len(adj) - 1)] + [100]
    shades = ["#EFD3CF", "#F3DDD9", "#F6E7C8", "#E6F0D2", "#C9E6CF", "#A9D8B1"]
    for i, (name, m) in enumerate(adj):
        ab.axvspan(edges[i], edges[i + 1], color=shades[i], lw=0)
        ab.plot([m, m], [0.78, 1.0], color=INK, lw=1.0)
        ab.text((edges[i] + edges[i + 1]) / 2, 0.40, name, ha="center", va="center", fontsize=5.5, linespacing=0.95)
    ab.set_ylim(0, 1); ab.set_yticks([])
    ab.spines["left"].set_visible(False)
    ab.set_xlabel("Skor SUS")
    ab.text(-1, 0.5, "Skala\nBangor", ha="right", va="center", fontsize=5.6, color="#555555", linespacing=1.0)
    ab.set_xticks(range(0, 101, 10))
    save(fig, OUT, "gambar_5_7_skor_sus")


if __name__ == "__main__":
    which = sys.argv[4:] or ["5_1", "5_2", "5_3", "5_4", "5_6", "5_7"]
    S = {s: load(s) for s in SES} if any(w in ("5_2", "5_3", "5_6") for w in which) else None
    for w in which:
        f = globals()[f"gambar_{w}"]
        r = f(S) if w in ("5_2", "5_3", "5_6") else f()
        if w == "5_3":
            print("HR pertama setelah radar ON (s):", [round(x, 2) for x in r])
    if S:
        for s in SES:
            st = [r for r in S[s]["st"] if r["t"] >= 60]
            print(s, "cpu", round(stt.mean(r["cpu"] for r in st), 1), "upd", round(stt.mean(r["dsp_upd_avg_ms"] for r in st), 1),
                  "blocks", len(S[s]["blocks"]))
    print("ok")

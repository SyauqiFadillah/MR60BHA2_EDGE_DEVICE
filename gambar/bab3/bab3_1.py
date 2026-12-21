"""Gambar 3.1 Diagram alur penelitian. Output PNG (300 dpi) + SVG."""
import os, sys
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch, FancyArrowPatch, Polygon

OUT = sys.argv[1] if len(sys.argv) > 1 else "out"
os.makedirs(OUT, exist_ok=True)
plt.rcParams.update({"font.family": "DejaVu Sans", "font.size": 8, "svg.fonttype": "none"})

INK, FILL, ACC, ACC_L, GREY = "#222222", "#F2F2F2", "#C0392B", "#FBE3E0", "#8A8A8A"


def box(ax, cx, cy, w, h, text, fc=FILL, ec=INK, r=0.06, fs=8, lw=1.0):
    ax.add_patch(FancyBboxPatch((cx - w / 2, cy - h / 2), w, h,
                                boxstyle=f"round,pad=0,rounding_size={r}", fc=fc, ec=ec, lw=lw))
    ax.text(cx, cy, text, ha="center", va="center", fontsize=fs, linespacing=1.3, color=INK)


def terminal(ax, cx, cy, w, h, text):
    box(ax, cx, cy, w, h, text, fc="white", r=h / 2, fs=8)


def diamond(ax, cx, cy, w, h, text):
    ax.add_patch(Polygon([(cx, cy + h / 2), (cx + w / 2, cy), (cx, cy - h / 2), (cx - w / 2, cy)],
                         closed=True, fc=ACC_L, ec=ACC, lw=1.0))
    ax.text(cx, cy, text, ha="center", va="center", fontsize=7.5, linespacing=1.25)


def arrow(ax, p0, p1, color=INK, lw=1.0):
    ax.add_patch(FancyArrowPatch(p0, p1, arrowstyle="-|>", mutation_scale=9, lw=lw, color=color,
                                 shrinkA=0, shrinkB=0))


def line(ax, xs, ys, color=INK, lw=1.0):
    ax.plot(xs, ys, color=color, lw=lw, solid_capstyle="butt")


fig, ax = plt.subplots(figsize=(5.8, 9.6))
W_, H_ = 5.8, 9.6
ax.set_xlim(0, W_); ax.set_ylim(0, H_); ax.axis("off")

cx = 2.9
BW, BH = 2.9, 0.46        # kotak proses
GAP = 0.30                # panjang panah antar-kotak

y = H_ - 0.25
TH = 0.36
terminal(ax, cx, y - TH / 2, 1.2, TH, "Mulai")
y_prev_bottom = y - TH

steps = {}


def proc(key, text, h=BH, w=BW):
    global y_prev_bottom
    top = y_prev_bottom - GAP
    arrow(ax, (cx, y_prev_bottom), (cx, top))
    c = top - h / 2
    box(ax, cx, c, w, h, text)
    y_prev_bottom = top - h
    steps[key] = (c, h, w)
    return c


def decision(text, back_key, back_label):
    global y_prev_bottom
    DW, DH = 2.5, 0.80
    top = y_prev_bottom - GAP
    arrow(ax, (cx, y_prev_bottom), (cx, top))
    yd = top - DH / 2
    diamond(ax, cx, yd, DW, DH, text)
    y_prev_bottom = top - DH
    cb, hb, wb = steps[back_key]
    xl = cx - DW / 2
    xloop = cx - BW / 2 - 0.45
    line(ax, [xl, xloop], [yd, yd], color=ACC)
    line(ax, [xloop, xloop], [yd, cb], color=ACC)
    arrow(ax, (xloop, cb), (cx - BW / 2, cb), color=ACC)
    ax.text(xl - 0.05, yd + 0.04, "Tidak", ha="right", va="bottom", fontsize=7.5, weight="bold", color=ACC)
    ax.text(xloop - 0.06, (yd + cb) / 2, back_label, ha="right", va="center", fontsize=7,
            style="italic", color=ACC)
    ax.text(cx + 0.06, y_prev_bottom - 0.04, "Ya", ha="left", va="top", fontsize=7.5, weight="bold")


def brace(y_top, y_bot, label, x=cx + BW / 2 + 0.25):
    d = 0.10
    ym = (y_top + y_bot) / 2
    line(ax, [x, x + d, x + d, x + 2 * d, x + d, x + d, x], [y_top, y_top, ym + 0.05, ym, ym - 0.05, y_bot, y_bot],
         color=GREY, lw=1.0)
    ax.text(x + 2 * d + 0.06, ym, label, ha="left", va="center", fontsize=8.5, weight="bold", color=ACC)


proc(1, "(1) Studi literatur dan\nkajian algoritma", h=0.58)
proc(2, "(2) Perancangan perangkat keras")
proc(3, "(3) Porting algoritma ke fixed-point")
decision("Instruksi per\npembaruan\n< 80 juta?", 3, "sederhanakan\nalgoritma")
proc(4, "(4) Pengembangan firmware\ndan antarmuka", h=0.58)
proc(5, "(5) Integrasi sistem")
decision("Semua fungsi\nberjalan?", 4, "perbaiki\nfirmware")
proc(6, "(6) Pengujian kinerja")

# cabang 3 uji
c6, h6, _ = steps[6]
uji = ["Beban komputasi\ndan memori", "Latensi", "Daya"]
SW, SH = 1.30, 0.52
n = len(uji)
span = 4.3
xs = [cx - span / 2 + SW / 2 + i * (span - SW) / (n - 1) for i in range(n)]
yb1 = y_prev_bottom - 0.16           # garis cabang
ys_top = yb1 - 0.22
ys = ys_top - SH / 2
line(ax, [cx, cx], [y_prev_bottom, yb1])
line(ax, [xs[0], xs[-1]], [yb1, yb1])
for x, t in zip(xs, uji):
    arrow(ax, (x, yb1), (x, ys_top))
    box(ax, x, ys, SW, SH, t, fc="white", fs=7)
yb2 = ys - SH / 2 - 0.20             # garis gabung
for x in xs:
    line(ax, [x, x], [ys - SH / 2, yb2])
line(ax, [xs[0], xs[-1]], [yb2, yb2])
y_prev_bottom = yb2

proc(7, "(7) Analisis dan kesimpulan")

c2, h2, _ = steps[2]; c5, h5, _ = steps[5]; c6, h6, _ = steps[6]; c7, h7, _ = steps[7]
brace(c2 + h2 / 2, c5 - h5 / 2, "RM1", x=cx + 2.35)
brace(c6 + h6 / 2, c7 - h7 / 2, "RM2", x=cx + 2.35)

top = y_prev_bottom - GAP
arrow(ax, (cx, y_prev_bottom), (cx, top))
terminal(ax, cx, top - TH / 2, 1.2, TH, "Selesai")
ybottom = top - TH

ax.set_ylim(ybottom - 0.08, H_)
ax.set_xlim(0, W_ + 0.6)
fig.set_size_inches(6.4, 6.4 * (H_ - ybottom + 0.08) / (W_ + 0.6))

for ext in ("png", "svg"):
    fig.savefig(os.path.join(OUT, f"gambar_3_1_diagram_alur_penelitian.{ext}"), dpi=300,
                bbox_inches="tight", pad_inches=0.04, facecolor="white")
print("ok")

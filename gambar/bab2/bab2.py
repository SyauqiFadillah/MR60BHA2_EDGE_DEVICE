"""Gambar Bab 2 skripsi: 2.1-2.4. Output PNG (300 dpi) + SVG."""
import math, os, sys
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch, FancyArrowPatch, Arc, Polygon, Rectangle

OUT = sys.argv[1] if len(sys.argv) > 1 else "out"
os.makedirs(OUT, exist_ok=True)

plt.rcParams.update({
    "font.family": "DejaVu Sans",
    "font.size": 8,
    "svg.fonttype": "none",
    "mathtext.fontset": "dejavusans",
})

INK = "#222222"
FILL = "#F2F2F2"
ACC = "#C0392B"      # aksen merah (sama dengan UI perangkat)
ACC_L = "#FBE3E0"
GREY = "#8A8A8A"


def box(ax, x, y, w, h, text, fc=FILL, ec=INK, lw=1.0, ls="-", fs=8, bold_first=False, r=0.06):
    p = FancyBboxPatch((x, y), w, h, boxstyle=f"round,pad=0,rounding_size={r}",
                       fc=fc, ec=ec, lw=lw, ls=ls)
    ax.add_patch(p)
    ax.text(x + w / 2, y + h / 2, text, ha="center", va="center", fontsize=fs,
            linespacing=1.3, color=INK)
    return p


def arrow(ax, p0, p1, lw=1.0, color=INK, ms=9, style="-|>", ls="-", cs=None):
    a = FancyArrowPatch(p0, p1, arrowstyle=style, mutation_scale=ms, lw=lw,
                        color=color, ls=ls, shrinkA=0, shrinkB=0,
                        connectionstyle=cs or "arc3")
    ax.add_patch(a)
    return a


def save(fig, name):
    for ext in ("png", "svg"):
        fig.savefig(os.path.join(OUT, f"{name}.{ext}"), dpi=300, bbox_inches="tight",
                    pad_inches=0.04, facecolor="white")
    plt.close(fig)


# ---------------------------------------------------------------- Gambar 2.1
def gambar_2_1():
    fig, ax = plt.subplots(figsize=(6.3, 2.9))
    ax.set_xlim(0, 6.3); ax.set_ylim(0, 2.9); ax.axis("off")

    W, H, G = 1.36, 0.92, 0.26
    x0 = 0.04
    xs = [x0 + i * (W + G) for i in range(4)]
    y1, y2 = 1.90, 0.38

    row1 = [
        "Pasangan frame\nradar 0x0A32 /\n0x0A34\n(±14,1 pasang/s)",
        "Buffer 60 s,\n16 sel\n(8 baris jarak\n× 2 kanal)",
        "Fase per sel\n(atan2, unwrap,\ninterpolasi\n14,1 Hz)",
        "Band-pass\n0,8–3,5 Hz",
    ]
    row2 = [
        "PCA,\nkomponen utama\npertama",
        "Spektrum 24 s\n(window Hann)",
        "Viterbi maju,\nmenghasilkan HR",
    ]
    for i, t in enumerate(row1):
        box(ax, xs[i], y1, W, H, t, fs=6.8)
        ax.text(xs[i] + 0.06, y1 + H - 0.05, str(i + 1), fontsize=6, color=GREY, va="top")
    for i, t in enumerate(row2):
        box(ax, xs[i], y2, W, H, t, fs=6.8)
        ax.text(xs[i] + 0.06, y2 + H - 0.05, str(i + 5), fontsize=6, color=GREY, va="top")
    box(ax, xs[3], y2, W, H, "HR → IBI → ΔIBI\n+ tren → status", fc=ACC_L, ec=ACC, ls=(0, (3, 2)), fs=6.8)

    ym1, ym2 = y1 + H / 2, y2 + H / 2
    for i in range(3):
        arrow(ax, (xs[i] + W, ym1), (xs[i + 1], ym1))
    for i in range(3):
        arrow(ax, (xs[i] + W, ym2), (xs[i + 1], ym2), color=ACC if i == 2 else INK,
              ls=(0, (3, 2)) if i == 2 else "-")
    yc = (y1 + y2 + H) / 2
    xr = xs[3] + W / 2
    ax.plot([xr, xr], [y1, yc], color=INK, lw=1.0)
    ax.plot([xr, xs[0] + W / 2], [yc, yc], color=INK, lw=1.0)
    arrow(ax, (xs[0] + W / 2, yc), (xs[0] + W / 2, y2 + H))

    # label di bawah panah 2 -> 3: alur HR dijalankan tiap 0,5 s
    xm = xs[1] + W + G / 2
    ax.plot([xm, xm], [ym1 - 0.03, y1 - 0.04], color=ACC, lw=0.6, ls=(0, (1.5, 1.5)))
    ax.text(xm, y1 - 0.05, "diperbarui tiap 0,5 s", ha="center", va="top", fontsize=6,
            color=ACC, style="italic",
            bbox=dict(fc="white", ec="none", pad=0.6))
    ax.text(xs[3] + W / 2, y2 - 0.06, "ke Subbab 2.3", ha="center", va="top", fontsize=6,
            color=ACC, style="italic")
    save(fig, "gambar_2_1_alur_estimasi_hr")


# ---------------------------------------------------------------- Gambar 2.2
def gambar_2_2():
    theta0 = 88.0
    r0 = 1.0
    # iterasi CORDIC mode vectoring: d_i = sign(y_i)
    x, y = r0 * math.cos(math.radians(theta0)), r0 * math.sin(math.radians(theta0))
    pts = [(x, y)]
    ds = []
    for i in range(3):
        d = 1 if y >= 0 else -1
        ds.append(d)
        x, y = x + d * y * 2 ** -i, y - d * x * 2 ** -i
        pts.append((x, y))
    angs = [math.degrees(math.atan2(py, px)) for px, py in pts]

    fig, ax = plt.subplots(figsize=(5.6, 3.9))
    lim = 1.85
    ax.set_xlim(-0.75, lim); ax.set_ylim(-0.32, 1.62)
    ax.set_aspect("equal"); ax.axis("off")
    arrow(ax, (-0.15, 0), (lim, 0), lw=0.9, ms=8)
    arrow(ax, (0, -0.15), (0, 1.28), lw=0.9, ms=8)
    ax.text(lim, -0.05, "x", ha="right", va="top", fontsize=9, style="italic")
    ax.text(-0.04, 1.28, "y", ha="right", va="top", fontsize=9, style="italic")
    ax.text(-0.04, -0.03, "0", ha="right", va="top", fontsize=8)

    cols = [INK, "#555555", "#777777", ACC]
    labels = ["(x₀, y₀)", "(x₁, y₁)", "(x₂, y₂)", "(x₃, y₃)"]
    for k, (px, py) in enumerate(pts):
        arrow(ax, (0, 0), (px, py), lw=1.6 if k in (0, 3) else 1.1, color=cols[k], ms=10)
        ax.text(px + 0.03, py + 0.03, labels[k], fontsize=8, color=cols[k], ha="left", va="bottom",
                style="italic")

    step_deg = ["45°", "26,6°", "14,0°"]
    radii = [0.62, 0.80, 0.98]
    for i in range(3):
        a1, a0 = angs[i + 1], angs[i]
        R = radii[i]
        ax.add_patch(Arc((0, 0), 2 * R, 2 * R, theta1=a1, theta2=a0, color=GREY, lw=0.9))
        ta, tb = math.radians(a1 + 3.0), math.radians(a1)
        arrow(ax, (R * math.cos(ta), R * math.sin(ta)), (R * math.cos(tb), R * math.sin(tb)),
              lw=0.9, color=GREY, ms=6)
        am = math.radians((a0 + a1) / 2)
        ax.text((R + 0.03) * math.cos(am), (R + 0.03) * math.sin(am), f"{i+1}",
                fontsize=6.5, color="white", ha="center", va="center", weight="bold",
                bbox=dict(boxstyle="circle,pad=0.18", fc=GREY, ec="none"))

    # tabel iterasi (pojok kanan atas)
    tx, ty = 0.80, 1.60
    ax.text(tx, ty, "Putaran tiap iterasi", fontsize=7, weight="bold", va="top")
    rows = [f"{i+1}   i = {i},  d{'₀₁₂'[i]} = +1,  arctan(2{['⁰','⁻¹','⁻²'][i]}) = {step_deg[i]}"
            for i in range(3)]
    for k, r in enumerate(rows):
        ax.text(tx, ty - 0.11 - k * 0.095, r, fontsize=6.5, va="top")

    # sudut total theta
    R = 0.26
    ax.add_patch(Arc((0, 0), 2 * R, 2 * R, theta1=0, theta2=angs[0], color=ACC, lw=1.4))
    ax.annotate("θ = atan2(y₀, x₀)", xy=(R * math.cos(math.radians(60)), R * math.sin(math.radians(60))),
                xytext=(-0.08, 0.34), fontsize=8, color=ACC, ha="right", va="center",
                arrowprops=dict(arrowstyle="-", color=ACC, lw=0.7))

    ax.text(lim, -0.17,
            "z₃ = 45° + 26,6° + 14,0° = 85,6°  (θ = 88°); iterasi berikutnya membawa y₃ → 0 dan z → θ",
            fontsize=6.5, ha="right", va="top", color=INK)
    save(fig, "gambar_2_2_cordic_atan2")


# ---------------------------------------------------------------- Gambar 2.3
def gambar_2_3():
    fig = plt.figure(figsize=(6.3, 4.4))
    # --- panel atas: diagram blok
    ax = fig.add_axes([0, 0.47, 1, 0.53])
    ax.set_xlim(0, 6.3); ax.set_ylim(0, 2.2); ax.axis("off")
    bx_w, bx_h = 1.75, 1.9
    box(ax, 0.15, 0.15, bx_w, bx_h, "", r=0.08)
    ax.text(0.15 + bx_w / 2, 0.15 + bx_h - 0.15, "XIAO ESP32-C6\n(master)", ha="center", va="top",
            fontsize=8.5, weight="bold", linespacing=1.3)
    box(ax, 6.3 - 0.15 - bx_w, 0.15, bx_w, bx_h, "", r=0.08)
    ax.text(6.3 - 0.15 - bx_w / 2, 0.15 + bx_h - 0.15, "Modul TFT ST7796\n(slave)", ha="center",
            va="top", fontsize=8.5, weight="bold", linespacing=1.3)
    sig = [("SCLK", "GPIO19 (D8)", "clock 13,33 MHz"),
           ("MOSI", "GPIO18 (D10)", "data master → layar"),
           ("CS", "GPIO2 (D2)", "pilih perangkat (aktif rendah)"),
           ("D/C", "GPIO22 (D4)", "0 = perintah, 1 = data"),
           ("RST", "GPIO21 (D3)", "reset pengendali")]
    xl, xr = 0.15 + bx_w, 6.3 - 0.15 - bx_w
    ys = [1.45 - k * 0.27 for k in range(5)]
    for (name, pin, desc), yy in zip(sig, ys):
        arrow(ax, (xl, yy), (xr, yy), lw=1.0, ms=8, color=ACC if name in ("SCLK", "MOSI") else INK)
        ax.text(xl - 0.06, yy, pin, ha="right", va="center", fontsize=7)
        ax.text(xr + 0.06, yy, name, ha="left", va="center", fontsize=7.5, weight="bold")
        ax.text((xl + xr) / 2, yy + 0.035, f"{name}  ·  {desc}", ha="center", va="bottom", fontsize=6.3)
    ax.text((xl + xr) / 2, 0.08, "MISO tidak dipakai (layar hanya ditulis)", ha="center", va="bottom",
            fontsize=6, color=GREY, style="italic")

    # --- panel bawah: diagram waktu satu byte
    ax = fig.add_axes([0.0, 0.0, 1, 0.45])
    ax.set_xlim(-1.3, 10.6); ax.set_ylim(-0.4, 4.6); ax.axis("off")
    ax.text(-1.3, 4.5, "Diagram waktu satu byte (contoh: perintah 0x2A, SPI mode 0, MSB dulu)",
            fontsize=7, va="top", weight="bold")
    lvl = {"CS": 3.3, "D/C": 2.35, "SCLK": 1.4, "MOSI": 0.45}
    hgt = 0.55
    t0, t1 = 0.6, 8.6         # transfer: 8 bit, satu periode = 1 satuan
    tend = 9.6
    for k, yb in lvl.items():
        ax.text(-0.15, yb + hgt / 2, k, ha="right", va="center", fontsize=7.5, weight="bold")
    # CS: tinggi, turun di t0-0.3, naik di t1+0.3
    def wave(ax, xs, ys, yb, c=INK):
        ax.step(xs, [yb + v * hgt for v in ys], where="post", color=c, lw=1.1)
    wave(ax, [0, t0 - 0.3, t1 + 0.3, tend], [1, 0, 1, 1], lvl["CS"])
    # D/C: rendah (perintah) selama transfer
    wave(ax, [0, t0 - 0.45, t1 + 0.45, tend], [1, 0, 1, 1], lvl["D/C"])
    ax.text((t0 + t1) / 2, lvl["D/C"] + hgt + 0.05, "D/C = 0 → byte ini perintah", ha="center",
            va="bottom", fontsize=6.3, color=INK)
    # SCLK: 8 pulsa, idle rendah
    xs_c, ys_c = [0], [0]
    for i in range(8):
        xs_c += [t0 + i + 0.5, t0 + i + 1.0]
        ys_c += [1, 0]
    xs_c += [tend]; ys_c += [0]
    wave(ax, xs_c, ys_c, lvl["SCLK"], c=ACC)
    for i in range(8):
        ax.text(t0 + i + 0.75, lvl["SCLK"] - 0.08, str(i + 1), ha="center", va="top", fontsize=5.5,
                color=GREY)
    # MOSI: bit 0x2A = 0010 1010
    bits = [int(b) for b in format(0x2A, "08b")]
    yb = lvl["MOSI"]
    for i, b in enumerate(bits):
        xa, xb = t0 + i, t0 + i + 1
        ax.add_patch(Polygon([(xa + 0.08, yb + hgt / 2), (xa + 0.18, yb + hgt), (xb - 0.0, yb + hgt),
                              (xb + 0.08, yb + hgt / 2), (xb - 0.0, yb), (xa + 0.18, yb)],
                             closed=True, fc=ACC_L if b else "white", ec=INK, lw=0.9))
        ax.text(xa + 0.80, yb + hgt / 2, str(b), ha="center", va="center", fontsize=7)
    ax.plot([0, t0 + 0.08], [yb + hgt / 2] * 2, color=GREY, lw=0.9)
    ax.plot([t1 + 0.08, tend], [yb + hgt / 2] * 2, color=GREY, lw=0.9)
    # garis bantu sampling di tepi naik
    for i in range(8):
        xx = t0 + i + 0.5
        ax.plot([xx, xx], [yb - 0.05, lvl["SCLK"] + hgt], color=GREY, lw=0.5, ls=(0, (2, 2)))
    ax.text(t0 + 4, -0.12, "bit dibaca layar pada tiap tepi naik SCLK", ha="center", va="top",
            fontsize=6, color=GREY, style="italic")
    ax.text(t1 + 0.35, lvl["CS"] + hgt / 2 - 0.05, "", fontsize=6)
    ax.text((t0 + t1) / 2, lvl["CS"] + hgt + 0.05, "CS rendah selama transfer", ha="center",
            va="bottom", fontsize=6.3)
    save(fig, "gambar_2_3_spi_esp32c6_st7796")


# ---------------------------------------------------------------- Gambar 2.4
def gambar_2_4():
    fig, ax = plt.subplots(figsize=(6.3, 2.5))
    ax.set_xlim(0, 6.3); ax.set_ylim(0, 2.5); ax.axis("off")
    yc = 1.50
    H = 0.95
    blocks = [
        (0.05, 0.90, "Sel litium\n3,7 V\n5000 mAh\n(18,5 Wh)", FILL, INK),
        (1.30, 1.00, "Boost\nconverter\nη ≈ 80–85%", FILL, INK),
        (2.80, 0.70, "Port USB\n5 V", FILL, INK),
        (3.80, 0.95, "USB power\nmeter\nKWS-2302C", "white", INK),
        (5.05, 1.22, "Perangkat\n(radar, ESP32-C6,\nlayar, buzzer)", ACC_L, ACC),
    ]
    for x, w, t, fc, ec in blocks:
        box(ax, x, yc - H / 2, w, H, t, fc=fc, ec=ec, fs=7)

    def flow(xa, xb, frac):
        h = 0.20 * frac
        ax.add_patch(Polygon([(xa, yc - h / 2), (xb - 0.09, yc - h / 2), (xb - 0.09, yc - h / 2 - 0.05),
                              (xb, yc), (xb - 0.09, yc + h / 2 + 0.05), (xb - 0.09, yc + h / 2),
                              (xa, yc + h / 2)], closed=True, fc=ACC, ec="none", alpha=0.85))
    flow(0.95, 1.30, 1.0)
    flow(2.30, 2.80, 0.82)
    flow(3.50, 3.80, 0.82)
    flow(4.75, 5.05, 0.82)
    ax.text(1.125, yc - 0.17, "100%", ha="center", va="top", fontsize=6.3)
    ax.text(2.55, yc - 0.17, "80–85%", ha="center", va="top", fontsize=6.3)
    xh = 1.30 + 1.00 / 2
    ax.add_patch(Polygon([(xh - 0.05, yc - H / 2), (xh + 0.05, yc - H / 2), (xh + 0.05, 0.40),
                          (xh + 0.11, 0.40), (xh, 0.26), (xh - 0.11, 0.40), (xh - 0.05, 0.40)],
                         closed=True, fc=GREY, ec="none"))
    ax.text(xh + 0.16, 0.42, "panas\n(15–20%)", ha="left", va="center", fontsize=6.5, color=INK)
    yb = yc + H / 2 + 0.12
    ax.plot([0.05, 0.05, 3.50, 3.50], [yb, yb + 0.08, yb + 0.08, yb], color=GREY, lw=0.8)
    ax.text((0.05 + 3.50) / 2, yb + 0.12, "Powerbank 5000 mAh", ha="center", va="bottom",
            fontsize=6.8, color=INK)
    ax.text(3.80 + 0.475, yc - H / 2 - 0.08, "mengukur V, A, W, Wh\npada sisi 5 V", ha="center",
            va="top", fontsize=6, color=GREY, style="italic")
    save(fig, "gambar_2_4_aliran_energi_powerbank")


if __name__ == "__main__":
    gambar_2_1(); gambar_2_2(); gambar_2_3(); gambar_2_4()
    print("ok", OUT)

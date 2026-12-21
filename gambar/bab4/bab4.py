"""Gambar Bab 4: 4.1, 4.2, 4.4, 4.5, 4.8. Output PNG (300 dpi) + SVG."""
import sys
from common import *
from matplotlib.patches import Arc

OUT = sys.argv[1] if len(sys.argv) > 1 else "out"


# =============================================================== Gambar 4.1
def gambar_4_1():
    fig, ax = canvas(6.3, 3.98)
    # radar
    box(ax, 0.525, 3.15, 0.95, 0.80, "Radar\nMR60BHA2\n(60 GHz,\nmode collection)", fs=6.6)
    # kotak besar XIAO
    box(ax, 3.225, 2.35, 2.95, 3.10, fc="white", r=0.08, lw=1.3)
    ax.text(3.225, 3.80, "XIAO ESP32-C6", ha="center", va="top", fontsize=8, weight="bold")
    ax.text(3.225, 3.62, "RISC-V 160 MHz, tanpa FPU", ha="center", va="top", fontsize=6.3, color=INK)
    ax.text(4.64, 3.83, "tanpa WiFi/Bluetooth", ha="right", va="top", fontsize=5.6, color=ACC, style="italic")
    subs = ["Pengurai frame",
            "Alur HR fixed-point (tiap 0,5 s)",
            "Klasifikasi beban kognitif\n(regresi logistik ΔIBI + tren, tiap 30 s)",
            "Antarmuka (layar, menu, buzzer)"]
    ys = [3.15, 2.62, 2.09, 1.56]
    for t, y in zip(subs, ys):
        box(ax, 3.225, y, 2.3, 0.36, t, fs=6.5)
    for a, b in zip(ys[:-1], ys[1:]):
        arrow(ax, (3.225, a - 0.18), (3.225, b + 0.18))
    # NVS
    box(ax, 3.225, 1.02, 1.0, 0.22, "NVS (pengaturan)", fc="white", fs=6.0, ls=(0, (3, 2)))
    arrow(ax, (3.225, 1.13), (3.225, 1.38), style="<|-|>", ms=6, lw=0.8)
    # radar -> parser
    arrow(ax, (1.0, 3.15), (2.075, 3.15), lw=1.1)
    ax.text(1.375, 3.20, "UART\n460.800 baud\npasangan frame\n0x0A32/0x0A34\n±14,1 pasang/s", ha="center", va="bottom",
            fontsize=5.4, linespacing=1.2)
    # keluaran
    outs = [(3.15, 0.55, "Laptop\nperekam log", "white", (0, (3, 2))),
            (2.30, 0.45, "Buzzer\npasif", FILL, "-"),
            (1.35, 0.80, "Layar TFT\nST7796 4\"\n320×480", FILL, "-")]
    for y, h, t, fc, ls in outs:
        box(ax, 5.74, y, 1.08, h, t, fc=fc, ls=ls, fs=6.5)
    # USB serial dari alur HR & pembedaan kondisi
    wire(ax, [(4.375, 2.09), (4.48, 2.09), (4.48, 3.15), (5.20, 3.15)], ls=(0, (3, 2)), end_arrow=True)
    wire(ax, [(4.375, 2.62), (4.48, 2.62)], ls=(0, (3, 2)))
    ax.plot([4.48], [2.62], "o", ms=2.5, color=INK)
    ax.text(4.95, 3.19, "USB serial\n(hanya saat\npengujian)", ha="center", va="bottom", fontsize=5.4, linespacing=1.15)
    # PWM ke buzzer
    wire(ax, [(4.375, 1.64), (4.60, 1.64), (4.60, 2.30), (5.20, 2.30)], end_arrow=True)
    ax.text(4.95, 2.34, "PWM", ha="center", va="bottom", fontsize=5.4)
    # SPI ke layar
    wire(ax, [(4.375, 1.48), (4.52, 1.48), (4.52, 1.35), (5.20, 1.35)], end_arrow=True, lw=1.1)
    ax.text(4.95, 1.39, "SPI\n13,33 MHz", ha="center", va="bottom", fontsize=5.4, linespacing=1.15)
    # tombol
    box(ax, 2.30, 0.44, 0.92, 0.30, "2 tombol +\ntombol BOOT", fs=6.0)
    arrow(ax, (2.30, 0.59), (2.30, 1.38))
    # powerbank & jalur catu
    box(ax, 4.05, 0.19, 1.0, 0.32, "Powerbank 5 V", fs=6.5, fc="white")
    P = dict(color=GREY, lw=1.0)
    arrow(ax, (4.05, 0.35), (4.05, 0.80), **P)
    ax.text(4.10, 0.58, "USB 5 V", ha="left", va="center", fontsize=5.6, color=GREY)
    wire(ax, [(3.55, 0.19), (0.525, 0.19), (0.525, 2.75)], end_arrow=True, **P)
    wire(ax, [(4.55, 0.19), (5.74, 0.19), (5.74, 0.95)], end_arrow=True, **P)
    ax.text(0.57, 1.4, "5 V", ha="left", va="center", fontsize=5.6, color=GREY)
    ax.text(5.79, 0.6, "5 V", ha="left", va="center", fontsize=5.6, color=GREY)
    save(fig, OUT, "gambar_4_1_diagram_blok_perangkat")


# =============================================================== Gambar 4.2
def push_button(ax, x_right, y, label, w=0.40):
    """Tombol horizontal: terminal kanan di x_right, terminal kiri di x_right-w (ke GND)."""
    xl = x_right - w
    ax.plot([xl, xl + 0.10], [y, y], color=INK, lw=1.0)
    ax.plot([x_right - 0.10, x_right], [y, y], color=INK, lw=1.0)
    for xx in (xl + 0.10, x_right - 0.10):
        ax.plot([xx], [y], "o", ms=3, mfc="white", mec=INK, mew=0.9, zorder=5)
    ax.plot([xl + 0.08, x_right - 0.08], [y + 0.07, y + 0.07], color=INK, lw=1.1)
    ax.plot([(xl + x_right) / 2] * 2, [y + 0.07, y + 0.14], color=INK, lw=1.1)
    ax.plot([(xl + x_right) / 2 - 0.05, (xl + x_right) / 2 + 0.05], [y + 0.14] * 2, color=INK, lw=1.1)
    gnd(ax, xl, y)
    ax.text((xl + x_right) / 2, y + 0.19, label, ha="center", va="bottom", fontsize=6.2)


def gambar_4_2():
    fig, ax = canvas(6.3, 4.45, y0=0.12)
    C = dict(VCC="#D62728", GND=INK, SDI="#1F77B4", SCK="#C9A000", BL="#17A589", DC="#8E44AD",
             RST="#A0522D", CS="#2CA02C", BTN="#555555", BZ="#C2185B", RAD="#E67E22")
    W = 1.5
    # ---- XIAO
    xL, xR, yB, yT = 2.30, 3.50, 1.40, 3.40
    ax.add_patch(FancyBboxPatch((xL, yB), xR - xL, yT - yB, boxstyle="round,pad=0,rounding_size=0.08",
                                fc="#2F3B4C", ec=INK, lw=1.0, zorder=2))
    ax.add_patch(FancyBboxPatch((2.74, 3.30), 0.32, 0.18, boxstyle="round,pad=0,rounding_size=0.04",
                                fc="#B0B0B0", ec=INK, lw=0.8, zorder=3))
    ax.text(2.90, 3.39, "USB-C", ha="center", va="center", fontsize=4.6, zorder=4)
    ax.text(2.90, 2.30, "XIAO ESP32-C6", rotation=90, ha="center", va="center", fontsize=7.5,
            color="white", weight="bold", zorder=4)
    pys = [3.08, 2.82, 2.56, 2.30, 2.04, 1.78, 1.52]
    left = ["D0", "D1★", "D2", "D3", "D4★", "D5★", "D6"]
    right = ["5V", "GND", "3V3", "D10", "D9", "D8", "D7"]
    for y, l, r in zip(pys, left, right):
        for x, lab, ha, dx in ((xL, l, "left", 0.07), (xR, r, "right", -0.07)):
            rad = lab in ("D6", "D7")
            ax.add_patch(Rectangle((x - 0.04, y - 0.04), 0.08, 0.08, fc=C["RAD"] if rad else "#D4AF37",
                                   ec=INK, lw=0.6, zorder=5))
            ax.text(x + dx, y, lab, ha=ha, va="center", fontsize=6, zorder=5,
                    color=C["RAD"] if rad else "white", weight="bold" if rad else "normal")
    # ---- layar
    LX0, LX1, LY0, LY1 = 4.90, 6.22, 0.70, 2.68
    box(ax, (LX0 + LX1) / 2, (LY0 + LY1) / 2, LX1 - LX0, LY1 - LY0, fc=FILL, r=0.06)
    rows = {"VCC": 2.44, "GND": 2.22, "SDI": 2.00, "SCK": 1.78, "BL": 1.56, "DC": 1.34, "RST": 1.12, "CS": 0.90}
    rlab = {"VCC": "VCC", "GND": "GND", "SDI": "SDI (MOSI)", "SCK": "SCK", "BL": "LED (BL)", "DC": "DC/RS",
            "RST": "RESET", "CS": "CS"}
    for k, y in rows.items():
        ax.add_patch(Rectangle((LX0 - 0.035, y - 0.035), 0.07, 0.07, fc="#D4AF37", ec=INK, lw=0.6, zorder=5))
        ax.text(LX0 + 0.07, y, rlab[k], ha="left", va="center", fontsize=6)
    ax.text(5.88, 1.69, "Layar TFT\nST7796\n4\" 320×480\nSPI", ha="center", va="center", fontsize=6.4,
            weight="bold", linespacing=1.3)
    # ---- kabel layar dari sisi kanan XIAO
    wire(ax, [(xR, 3.08), (4.80, 3.08), (4.80, rows["VCC"]), (LX0, rows["VCC"])], color=C["VCC"], lw=W)
    wire(ax, [(xR, 2.30), (4.70, 2.30), (4.70, rows["SDI"]), (LX0, rows["SDI"])], color=C["SDI"], lw=W)
    wire(ax, [(xR, 1.78), (LX0, rows["SCK"])], color=C["SCK"], lw=W)
    ax.plot([LX0, 4.83], [rows["GND"]] * 2, color=INK, lw=1.0)
    gnd(ax, 4.83, rows["GND"])
    # ---- kabel layar dari sisi kiri XIAO (lewat bawah)
    route = [("D2", 2.56, 1.60, 0.74, 4.36, "CS"), ("D3", 2.30, 1.75, 0.91, 4.24, "RST"),
             ("D4", 2.04, 1.90, 1.08, 4.12, "DC"), ("D5", 1.78, 2.05, 1.25, 4.00, "BL")]
    for _, py, xs, yb, xv, key in route:
        wire(ax, [(xL, py), (xs, py), (xs, yb), (xv, yb), (xv, rows[key]), (LX0, rows[key])],
             color=C[key], lw=W)
    # GND XIAO
    ax.plot([xR, 3.66], [2.82, 2.82], color=INK, lw=1.0)
    gnd(ax, 3.66, 2.82)
    # ---- buzzer D9
    ax.plot([xR, 3.74], [2.04, 2.04], color=C["BZ"], lw=W)
    ax.add_patch(plt.Circle((3.90, 2.04), 0.12, fc="white", ec=C["BZ"], lw=1.2, zorder=5))
    ax.text(3.90, 2.04, "BZ", ha="center", va="center", fontsize=5, color=C["BZ"], weight="bold", zorder=6)
    ax.text(3.83, 2.035 + 0.035, "+", ha="center", va="center", fontsize=4.5, color=C["BZ"], zorder=6)
    ax.plot([4.02, 4.20], [2.04, 2.04], color=INK, lw=1.0)
    gnd(ax, 4.20, 2.04)
    ax.text(3.92, 2.18, "Buzzer pasif", ha="center", va="bottom", fontsize=5.6)
    # ---- tombol D0, D1
    wire(ax, [(xL, 3.08), (1.15, 3.08), (1.15, 1.30), (0.95, 1.30)], color=C["BTN"], lw=W)
    push_button(ax, 0.95, 1.30, "Tombol kiri")
    wire(ax, [(xL, 2.82), (1.35, 2.82), (1.35, 0.62), (0.95, 0.62)], color=C["BTN"], lw=W)
    push_button(ax, 0.95, 0.62, "Tombol kanan")
    ax.text(0.75, 0.30, "INPUT_PULLUP", ha="center", va="center", fontsize=5.6, family="DejaVu Sans Mono")
    # ---- radar (terhubung lewat jalur PCB kit)
    box(ax, 1.15, 3.98, 1.70, 0.62, "", fc=FILL, r=0.06)
    ax.text(1.15, 4.17, "Radar MR60BHA2 (60 GHz)", ha="center", va="center", fontsize=6.8, weight="bold")
    ax.text(1.15, 3.97, "RX ← D6 (GPIO16, TX)\nTX → D7 (GPIO17, RX)", ha="center", va="center", fontsize=5.8,
            color=C["RAD"], linespacing=1.25)
    ax.text(1.15, 3.74, "UART1 460.800 baud", ha="center", va="center", fontsize=5.6)
    wire(ax, [(2.00, 3.80), (2.30, 3.80), (2.30, 3.42)], color=C["RAD"], lw=1.2, ls=(0, (3, 2)), end_arrow=True,
         ms=6)
    ax.text(2.34, 3.60, "jalur PCB kit", ha="left", va="center", fontsize=5.4, color=C["RAD"], style="italic")
    # ---- powerbank
    box(ax, 4.30, 4.00, 1.30, 0.44, "Powerbank 5 V", fc="white", fs=6.8)
    wire(ax, [(3.65, 4.00), (2.90, 4.00), (2.90, 3.48)], color=C["VCC"], lw=W, end_arrow=True, ms=7)
    ax.text(3.27, 4.05, "catu USB-C 5 V", ha="center", va="bottom", fontsize=5.6)
    # ---- legenda
    ax.text(1.60, 0.42, "★  pin dipakai bersama komponen kit: D1 = LED WS2812, D4/D5 = sensor BH1750 "
                        "(keduanya tidak dipakai firmware)", fontsize=5.6, va="center")
    ax.add_patch(Rectangle((1.565, 0.215), 0.07, 0.07, fc=C["RAD"], ec=INK, lw=0.6))
    ax.text(1.70, 0.25, "pin UART radar, tersambung lewat jalur PCB kit MR60BHA2", fontsize=5.6, va="center")
    save(fig, OUT, "gambar_4_2_skema_pengkabelan")


# =============================================================== Gambar 4.4
def gambar_4_4():
    fig, ax = canvas(6.3, 4.45)
    TW, TH = 0.80, 0.42
    def task(cx, cy, name, pr):
        box(ax, cx, cy, TW, TH, "", fc=FILL, r=0.08)
        ax.text(cx, cy + 0.06, name, ha="center", va="center", fontsize=7.5, weight="bold",
                family="DejaVu Sans Mono")
        ax.text(cx, cy - 0.10, f"prioritas {pr}", ha="center", va="center", fontsize=5.6, color=INK)
    def io(cx, cy, text, w=0.95, h=0.42, ls="-"):
        box(ax, cx, cy, w, h, text, fc="white", ec=GREY, fs=5.9, r=0.03, ls=ls)

    c0, c1, cq, c2, cout = 0.50, 1.62, 2.50, 3.40, 5.60
    r1, r2, r3 = 4.05, 2.85, 1.72
    # tugas
    task(c1, r1, "radar", 6); task(c2, r1, "dsp", 4)
    task(c1, r2, "btn", 3);   task(c2, r2, "ui", 2)
    task(c1, r3, "loop", 1);  task(c2, r3, "snd", 2)
    # masukan
    io(c0, r1, "UART1 ←\nRadar")
    io(c0, r2, "Tombol kiri/\nkanan (GPIO0/1)")
    io(c0, r3 + 0.24, "Tombol BOOT\n(GPIO9)", h=0.36)
    io(c0, r3 - 0.22, "Perintah\nserial", h=0.36)
    arrow(ax, (c0 + 0.475, r1), (c1 - TW / 2, r1))
    arrow(ax, (c0 + 0.475, r2), (c1 - TW / 2, r2))
    arrow(ax, (c0 + 0.475, r3 + 0.24), (c1 - TW / 2, r3 + 0.10))
    arrow(ax, (c0 + 0.475, r3 - 0.22), (c1 - TW / 2, r3 - 0.10))
    # antrean horizontal
    for r, lab in ((r1, "q_pair (32)"), (r2, "q_btn (8)"), (r3, "q_snd (8)")):
        wire(ax, [(c1 + TW / 2, r), (cq - 0.23, r)])
        queue(ax, cq, r, lab)
        arrow(ax, (cq + 0.23, r), (c2 - TW / 2, r))
    # q_hr dsp -> ui (vertikal)
    wire(ax, [(c2, r1 - TH / 2), (c2, 3.62)])
    queue(ax, c2, 3.45, "", vertical=True, label_side="left")
    ax.text(c2 - 0.14, 3.45, "q_hr (16)", rotation=90, ha="center", va="center", fontsize=5.8,
            family="DejaVu Sans Mono")
    arrow(ax, (c2, 3.22), (c2, r2 + TH / 2))
    # dsp & ui -> q_snd
    wire(ax, [(c2 - TW / 2, r1 - 0.12), (2.85, r1 - 0.12), (2.85, 3.70)])
    wire(ax, [(2.85, 3.70), (2.85, 2.22)], halo=True)
    wire(ax, [(3.12, r2 - TH / 2), (3.12, 2.22), (cq, 2.22), (cq, r3 + 0.09)], end_arrow=True)
    ax.plot([2.85], [2.22], "o", ms=2.6, color=INK, zorder=6)
    # data tampilan bersama
    SX, SY, SW, SH = 4.22, 3.45, 1.10, 0.38
    box(ax, SX, SY, SW, SH, "data tampilan bersama\n(critical section)", fc="white", ls=(0, (3, 2)), fs=5.8)
    arrow(ax, (3.72, r1 - TH / 2), (3.72, SY + SH / 2))
    ax.text(3.76, (r1 - TH / 2 + SY + SH / 2) / 2, "tulis", fontsize=5.2, color=GREY, va="center")
    arrow(ax, (3.72, SY - SH / 2), (3.72, r2 + TH / 2))
    ax.text(3.76, (SY - SH / 2 + r2 + TH / 2) / 2, "baca", fontsize=5.2, color=GREY, va="center")
    # keluaran
    io(cout, r1, "USB serial\n(HR, LBL, ST, PROF)", w=1.25, h=0.50)
    io(cout, r2, "SPI DMA →\nLayar ST7796", w=1.25, h=0.42)
    io(cout, r3, "PWM LEDC →\nBuzzer", w=1.25, h=0.42)
    xo = cout - 0.625
    arrow(ax, (c2 + TW / 2, r1 + 0.10), (xo, r1 + 0.10))
    ax.text(4.45, r1 + 0.13, "HR, LBL", ha="center", va="bottom", fontsize=5.2, color=GREY)
    wire(ax, [(c2 + TW / 2, r2), (xo, r2)], end_arrow=True, halo=False, lw=1.0)
    wire(ax, [(c2 + TW / 2, r3), (xo, r3)], end_arrow=True)
    # loop -> data bersama & USB serial (jalur kanan)
    XC = 4.82
    wire(ax, [(c1, r3 - TH / 2), (c1, 1.30), (XC, 1.30)])
    wire(ax, [(XC, 1.30), (XC, r1 - 0.12)], halo=True)
    wire(ax, [(XC, r1 - 0.12), (xo, r1 - 0.12)], end_arrow=True)
    wire(ax, [(XC, SY), (SX + SW / 2, SY)], end_arrow=True)
    ax.plot([XC], [SY], "o", ms=2.6, color=INK, zorder=6)
    ax.text(XC - 0.04, r1 - 0.15, "ST, PROF", ha="right", va="center", fontsize=5.2, color=GREY)
    ax.text(XC + 0.04, SY, "tulis", ha="left", va="center", fontsize=5.2, color=GREY)
    # redraw crossings: garis yang dilewati jalur kanan / jalur q_snd digambar ulang di bawah halo
    # ---- panel garis waktu satu periode 0,5 s
    x0, x1 = 0.95, 6.15
    sc = (x1 - x0) / 500.0
    ys = {"radar": 0.86, "dsp": 0.64, "ui": 0.42}
    ax.text(0.05, 1.12, "Satu periode pembaruan 0,5 s (rata-rata S01–S06)", fontsize=6.3, weight="bold",
            va="center")
    for k, y in ys.items():
        ax.text(x0 - 0.06, y, k, ha="right", va="center", fontsize=6, family="DejaVu Sans Mono")
        ax.plot([x0, x1], [y, y], color="#E5E5E5", lw=0.5, zorder=1)
    bh = 0.14
    def bar(t0, t1, y, fc, ec="none"):
        ax.add_patch(Rectangle((x0 + t0 * sc, y - bh / 2), (t1 - t0) * sc, bh, fc=fc, ec=ec, lw=0.5, zorder=3))
    bar(0, 353, ys["dsp"], ACC)
    for k in range(8):
        t = k * 71
        if t < 500:
            bar(t, t + 2.5, ys["radar"], INK)
    bar(356, 396, ys["ui"], "#7F8C8D")
    ax.add_patch(Rectangle((x0 + 405 * sc, 0.33), 95 * sc, 0.62, fc="none", ec=GREY, lw=0.6,
                           hatch="////", zorder=2))
    ax.text(x0 + 452 * sc, 0.98, "idle ±19%", ha="center", va="bottom", fontsize=5.4, color=GREY)
    ax.text(x0 + 176 * sc, ys["dsp"], "dsp ±353 ms (70,6%)", ha="center", va="center", fontsize=5.6,
            color="white", weight="bold", zorder=5)
    ax.text(x0 + 300 * sc, ys["radar"] + 0.1, "radar: singkat, tiap pasangan frame (±71 ms), 0,8%",
            ha="center", va="bottom", fontsize=5.4)
    ax.text(x0 + 352 * sc, ys["ui"], "ui ±40 ms (8,1%)  ", ha="right", va="center", fontsize=5.4)
    ax.plot([x0, x1], [0.28, 0.28], color=INK, lw=0.7)
    for t in range(0, 501, 100):
        ax.plot([x0 + t * sc] * 2, [0.28, 0.24], color=INK, lw=0.7)
        ax.text(x0 + t * sc, 0.21, f"{t}", ha="center", va="top", fontsize=5.4)
    ax.text(x1, 0.08, "waktu (ms)", ha="right", va="top", fontsize=5.4)
    ax.plot([0.05, 6.25], [1.22, 1.22], color="#CCCCCC", lw=0.6)
    save(fig, OUT, "gambar_4_4_task_freertos_alur_data")


# =============================================================== Gambar 4.5
PH_COL = ["#E3E3E3", "#D6E9F8", "#FFF1C1", ACC_L]


def gambar_4_5():
    fig, ax = canvas(6.3, 3.55)
    names = ["Isi buffer", "Pemanasan", "Baseline", "Pemantauan"]
    times = ["0–60 s", "60–180 s", "180–480 s", "≥ 480 s"]
    cxs = [0.58, 2.18, 3.78, 5.52]
    ws = [1.05, 1.05, 1.05, 1.45]
    cy, h = 2.62, 0.55
    for i in range(3):
        box(ax, cxs[i], cy, ws[i], h, names[i], fc=PH_COL[i], fs=7.5, weight="bold", r=0.12)
    # monitoring: lebih tinggi, ada kotak aturan
    box(ax, cxs[3], cy, ws[3], 0.95, "", fc=PH_COL[3], ec=ACC, r=0.12)
    ax.text(cxs[3], cy + 0.32, "Pemantauan", ha="center", va="center", fontsize=7.5, weight="bold")
    box(ax, cxs[3], cy - 0.10, 1.30, 0.50,
        "tiap 30 s: ΔIBI + 0,0584 × tren\n< −15,35 ms → beban\nkognitif tinggi; selain itu\n→ beban kognitif rendah", fc="white", ec=ACC, fs=5.6, r=0.04)
    for i in range(4):
        yt = cy - (0.95 if i == 3 else h) / 2 - 0.05
        ax.text(cxs[i], yt, times[i], ha="center", va="top", fontsize=6.5)
    # transisi
    lbls = ["buffer 60 s\npenuh\n(HR pertama)", "t = 180 s", "t = 480 s\ndan ≥ 4\nwindow sah"]
    for i in range(3):
        xa = cxs[i] + ws[i] / 2
        xb = cxs[i + 1] - ws[i + 1] / 2
        arrow(ax, (xa, cy), (xb, cy), lw=1.1)
        ax.text((xa + xb) / 2, cy + 0.06, lbls[i], ha="center", va="bottom", fontsize=5.2, linespacing=1.12)
    # self-loop baseline
    bx = cxs[2]
    arrow(ax, (bx + 0.25, cy + h / 2), (bx - 0.25, cy + h / 2), cs="arc3,rad=1.25", lw=1.0, color=ACC)
    ax.text(bx, cy + h / 2 + 0.36, "< 4 window sah → ulang baseline", ha="center", va="bottom",
            fontsize=5.6, color=ACC)
    # monitoring -> baseline (putus-putus)
    arrow(ax, (cxs[3] - 0.45, cy - 0.475), (bx + 0.30, cy - h / 2), cs="arc3,rad=-0.45", ls=(0, (3, 2)),
          lw=1.0)
    ax.text((cxs[3] + bx) / 2 + 0.05, 1.97, "Ulangi baseline (menu / BOOT / serial)", ha="center",
            va="top", fontsize=5.6)
    # ---- garis waktu 0-600 s
    x0, x1 = 0.55, 6.10
    sc = (x1 - x0) / 600.0
    X = lambda t: x0 + t * sc
    yb = 1.40
    segs = [(0, 60), (60, 180), (180, 480), (480, 600)]
    for (a, b), c in zip(segs, PH_COL):
        ax.add_patch(Rectangle((X(a), yb), (b - a) * sc, 0.12, fc=c, ec=INK, lw=0.5))
    for t in range(0, 601, 60):
        ax.plot([X(t)] * 2, [yb, yb - 0.04], color=INK, lw=0.6)
        ax.text(X(t), yb - 0.05, f"{t}", ha="center", va="top", fontsize=5.4)
    ax.text(x0 - 0.08, yb - 0.05, "t (s)", ha="right", va="top", fontsize=5.4)
    # 8 window baseline
    for k in range(8):
        t0 = 190 + 30 * k
        y = 1.12 - k * 0.075
        ax.add_patch(Rectangle((X(t0), y), 60 * sc, 0.05, fc="#E0B800", ec="none"))
    ax.text(X(185), 0.86, "8 window baseline\n(60 s, mulai detik ke-190, 220, …, 400)", ha="right",
            va="center", fontsize=5.6, linespacing=1.15)
    # window ΔIBI pertama & keputusan
    ax.add_patch(Rectangle((X(480), 0.62), 60 * sc, 0.07, fc=ACC, ec="none"))
    ax.text(X(532), 0.59, "window ΔIBI\n+ tren pertama", ha="right", va="top", fontsize=5.4, color=ACC, linespacing=1.1)
    for t in (540, 570, 600):
        ax.plot([X(t)] * 2, [0.48, yb], color=ACC if t == 540 else GREY, lw=0.6, ls=(0, (2, 2)), zorder=1)
        ax.plot([X(t)], [0.48], marker="v", ms=4, color=ACC if t == 540 else GREY)
    ax.plot([X(540)], [0.30], marker="*", ms=8, color=ACC)
    ax.text(X(540) - 0.08, 0.30, "keputusan pertama, t = 540 s", ha="right", va="center", fontsize=6,
            color=ACC, weight="bold")
    ax.text(X(600), 0.40, "keputusan\ntiap 30 s", ha="center", va="top", fontsize=5.4, color=GREY)
    save(fig, OUT, "gambar_4_5_diagram_state_fase_sesi")


# =============================================================== Gambar 4.8
def gambar_4_8():
    fig, ax = canvas(6.3, 3.85)
    BOLD = 2.0
    # state
    MA = (1.65, 2.25); MO = (4.85, 2.25); MS = (4.85, 0.55); LM = (1.65, 0.55)
    SW, SH = 1.60, 0.50
    box(ax, *MA, SW, SH, "Menu awal\n(radar OFF)", fc=FILL, fs=7, weight="bold", r=0.1)
    box(ax, *MO, SW, SH, "Monitor\n(sesi berjalan, radar ON)", fc=ACC_L, ec=ACC, fs=7, weight="bold", r=0.1)
    box(ax, *MS, SW, SH, "", fc=FILL, r=0.1)
    ax.text(MS[0], MS[1] + 0.07, "Menu sesi", ha="center", va="center", fontsize=7, weight="bold")
    ax.text(MS[0], MS[1] - 0.12, "(+ Status sistem, Pengaturan)", ha="center", va="center", fontsize=5.4)
    box(ax, *LM, SW, SH, "Layar mati\n(panel tidur)", fc="#3A3A3A", ec=INK, fs=7, weight="bold", color="white",
        r=0.1)
    # keadaan awal
    ax.plot([0.12], [MA[1]], "o", ms=6, color=INK)
    arrow(ax, (0.17, MA[1]), (MA[0] - SW / 2, MA[1]))
    ax.text(0.14, MA[1] + 0.08, "daya ON", fontsize=5.4, va="bottom")
    # sub-state menu awal
    ax.add_patch(FancyBboxPatch((0.10, 3.06), 3.10, 0.66, boxstyle="round,pad=0,rounding_size=0.06",
                                fc="none", ec=GREY, lw=0.8, ls=(0, (3, 2))))
    ax.text(0.16, 3.69, "Sub-layar Menu awal", fontsize=5.4, color=GREY, va="top")
    for i, t in enumerate(["Hasil sesi", "Status\nsistem", "Pengaturan", "Tentang"]):
        box(ax, 0.52 + i * 0.75, 3.27, 0.66, 0.30, t, fc="white", fs=5.8)
    arrow(ax, (1.40, MA[1] + SH / 2), (1.40, 3.06))
    ax.text(1.36, 2.78, "tahan\nKANAN", ha="right", va="center", fontsize=5.6, linespacing=1.1)
    arrow(ax, (1.90, 3.06), (1.90, MA[1] + SH / 2))
    ax.text(1.94, 2.78, "tahan\nKIRI", ha="left", va="center", fontsize=5.6, linespacing=1.1)
    # menu awal -> monitor
    arrow(ax, (MA[0] + SW / 2, 2.33), (MO[0] - SW / 2, 2.33), lw=1.1)
    ax.text(3.25, 2.38, "Mulai pembacaan (tahan KANAN)\n→ radar ON, sesi baru", ha="center", va="bottom",
            fontsize=5.6, linespacing=1.15)
    # monitor <-> menu sesi
    arrow(ax, (4.35, MO[1] - SH / 2), (4.35, MS[1] + SH / 2))
    ax.text(4.31, 1.40, "tahan\nKIRI/KANAN", ha="right", va="center", fontsize=5.6, linespacing=1.1)
    arrow(ax, (4.85, MS[1] + SH / 2), (4.85, MO[1] - SH / 2))
    ax.text(4.89, 1.40, "Lanjutkan /\ntahan KIRI", ha="left", va="center", fontsize=5.6, linespacing=1.1)
    arrow(ax, (5.50, MS[1] + SH / 2), (5.50, MO[1] - SH / 2), lw=BOLD)
    ax.text(5.55, 1.40, "Ulangi baseline\n(konfirmasi)", ha="left", va="center", fontsize=5.6, linespacing=1.1,
            weight="bold")
    # menu sesi -> menu awal (hentikan)
    arrow(ax, (MS[0] - SW / 2 + 0.10, MS[1] + SH / 2), (MA[0] + SW / 2 - 0.10, MA[1] - SH / 2), lw=BOLD)
    ax.text(3.05, 1.42, "Hentikan sesi (konfirmasi)\n→ radar OFF", ha="center", va="center", fontsize=5.6,
            weight="bold", linespacing=1.15, bbox=dict(fc="white", ec="none", pad=1.0))
    # menu awal <-> layar mati
    arrow(ax, (1.30, MA[1] - SH / 2), (1.30, LM[1] + SH / 2))
    ax.text(1.26, 1.40, "Layar mati /\nmati otomatis", ha="right", va="center", fontsize=5.6, linespacing=1.1)
    arrow(ax, (2.00, LM[1] + SH / 2), (2.00, MA[1] - SH / 2))
    ax.text(2.04, 1.15, "tombol apa pun\n(bangun)", ha="left", va="center", fontsize=5.6, linespacing=1.1)
    # menu sesi -> layar mati
    arrow(ax, (MS[0] - SW / 2, MS[1]), (LM[0] + SW / 2, LM[1]), lw=BOLD)
    ax.text(3.25, 0.49, "Layar mati (konfirmasi)\n→ sesi dihentikan", ha="center", va="top", fontsize=5.6,
            weight="bold", linespacing=1.15)
    # legenda
    ax.plot([3.55, 3.85], [3.55, 3.55], color=INK, lw=BOLD)
    ax.text(3.92, 3.55, "perlu konfirmasi (tahan KANAN dua kali)", fontsize=5.6, va="center")
    save(fig, OUT, "gambar_4_8_diagram_state_menu")


if __name__ == "__main__":
    which = sys.argv[2:] or ["4_1", "4_2", "4_4", "4_5", "4_8"]
    for w in which:
        globals()[f"gambar_{w}"]()
    print("ok")

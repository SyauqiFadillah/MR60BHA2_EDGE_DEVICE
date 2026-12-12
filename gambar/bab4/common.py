"""Helper gambar skripsi (gaya seragam Bab 2-4)."""
import os
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import matplotlib.patheffects as pe
from matplotlib.patches import FancyBboxPatch, FancyArrowPatch, Polygon, Rectangle

plt.rcParams.update({"font.family": "DejaVu Sans", "font.size": 8, "svg.fonttype": "none"})

INK, FILL, ACC, ACC_L, GREY = "#222222", "#F2F2F2", "#C0392B", "#FBE3E0", "#8A8A8A"
HALO = [pe.withStroke(linewidth=4.0, foreground="white")]


def canvas(w, h, y0=0.0):
    fig, ax = plt.subplots(figsize=(w, h - y0))
    ax.set_xlim(0, w); ax.set_ylim(y0, h); ax.axis("off")
    ax.set_position([0, 0, 1, 1])
    return fig, ax


def box(ax, cx, cy, w, h, text="", fc=FILL, ec=INK, r=0.05, fs=7, lw=1.0, ls="-", weight="normal",
        color=INK, z=2):
    ax.add_patch(FancyBboxPatch((cx - w / 2, cy - h / 2), w, h, boxstyle=f"round,pad=0,rounding_size={r}",
                                fc=fc, ec=ec, lw=lw, ls=ls, zorder=z))
    if text:
        ax.text(cx, cy, text, ha="center", va="center", fontsize=fs, linespacing=1.25, color=color,
                weight=weight, zorder=z + 1)


def wire(ax, pts, color=INK, lw=1.0, ls="-", end_arrow=False, start_arrow=False, halo=False, z=3, ms=8):
    xs, ys = zip(*pts)
    ln, = ax.plot(xs, ys, color=color, lw=lw, ls=ls, solid_capstyle="butt", solid_joinstyle="miter",
                  zorder=z)
    if halo:
        ln.set_path_effects([pe.Stroke(linewidth=lw + 3.5, foreground="white"), pe.Normal()])
    if end_arrow:
        ax.add_patch(FancyArrowPatch(pts[-2], pts[-1], arrowstyle="-|>", mutation_scale=ms, lw=lw,
                                     color=color, shrinkA=0, shrinkB=0, zorder=z + 0.1))
    if start_arrow:
        ax.add_patch(FancyArrowPatch(pts[1], pts[0], arrowstyle="-|>", mutation_scale=ms, lw=lw,
                                     color=color, shrinkA=0, shrinkB=0, zorder=z + 0.1))
    return ln


def arrow(ax, p0, p1, color=INK, lw=1.0, ls="-", ms=8, cs="arc3", z=3, style="-|>"):
    ax.add_patch(FancyArrowPatch(p0, p1, arrowstyle=style, mutation_scale=ms, lw=lw, color=color, ls=ls,
                                 shrinkA=0, shrinkB=0, connectionstyle=cs, zorder=z))


def queue(ax, cx, cy, label, w=0.46, h=0.18, n=5, vertical=False, fs=5.8, label_side="below"):
    if vertical:
        w, h = h, w
    ax.add_patch(Rectangle((cx - w / 2, cy - h / 2), w, h, fc="white", ec=INK, lw=0.9, zorder=4))
    for k in range(1, n):
        if vertical:
            yy = cy - h / 2 + k * h / n
            ax.plot([cx - w / 2, cx + w / 2], [yy, yy], color=INK, lw=0.6, zorder=5)
        else:
            xx = cx - w / 2 + k * w / n
            ax.plot([xx, xx], [cy - h / 2, cy + h / 2], color=INK, lw=0.6, zorder=5)
    if label_side == "below":
        ax.text(cx, cy - h / 2 - 0.04, label, ha="center", va="top", fontsize=fs, family="DejaVu Sans Mono")
    elif label_side == "above":
        ax.text(cx, cy + h / 2 + 0.04, label, ha="center", va="bottom", fontsize=fs, family="DejaVu Sans Mono")
    elif label_side == "left":
        ax.text(cx - w / 2 - 0.05, cy, label, ha="right", va="center", fontsize=fs, family="DejaVu Sans Mono")
    else:
        ax.text(cx + w / 2 + 0.05, cy, label, ha="left", va="center", fontsize=fs, family="DejaVu Sans Mono")


def gnd(ax, x, y, color=INK, lw=0.9, stem=0.07):
    ax.plot([x, x], [y, y - stem], color=color, lw=lw, zorder=4)
    yy = y - stem
    for k, half in enumerate((0.055, 0.035, 0.015)):
        ax.plot([x - half, x + half], [yy - k * 0.025] * 2, color=color, lw=lw, zorder=4)


def save(fig, out, name):
    os.makedirs(out, exist_ok=True)
    for ext in ("png", "svg"):
        fig.savefig(os.path.join(out, f"{name}.{ext}"), dpi=300, bbox_inches="tight", pad_inches=0.04,
                    facecolor="white")
    plt.close(fig)

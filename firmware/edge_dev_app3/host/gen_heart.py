#!/usr/bin/env python3
"""Sprite ikon jantung berdetak untuk kartu HR -> heart.c / heart.h (RGB565 urutan kabel, di flash).

    cd ~/Skripsi/radar-h10-study && .venv/bin/python ~/Skripsi/esp-monitor/esp_src/edge-dev-app/host/gen_heart.py

Satu frame = jantung solid bergradasi + 2 halo berbentuk sama di belakangnya (makin besar, makin transparan, blur).
Frame 0..N-1 = tingkat detak (0 = diam, N-1 = puncak); ui.c memilih frame dari fase detak yang mengikuti HR.
Frame terakhir = jantung redup tanpa halo (HR belum ada / radar putus).

Batasan panel yang diikuti:
  - RGB565 (COLMOD 0x55): halo beropasitas 6-20 % di atas krem hanya selisih 1-3 tingkat warna, jadi gradasi blur
    akan belang bila dipotong langsung. Dipakai ordered dithering Bayer 4x4 pada koordinat layar absolut, supaya
    pola dither diam di tempat antar frame (tidak berkedip) dan latar polos = persis C_CARD seperti area lain.
  - Sprite sudah dikomposit di atas warna kartu: ESP tinggal menyalin, tanpa blending saat jalan.
"""
import os

import numpy as np
from scipy.ndimage import gaussian_filter

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
W = H = 84                       # ukuran sprite (px)
X0, Y0 = 214, 70                 # posisi layar: kanan atas kartu HR, seluruhnya di luar sudut bulat (r 16) kartu
N_DETAK = 8                      # tingkat detak 0..7
LEBAR_INTI = 38.0                # lebar jantung solid saat diam (px)

CARD = (0xFF, 0xFF, 0xFF)        # warna kartu di ui.c (C_CARD, putih)
RED = np.array([0xE5, 0x48, 0x4D], float)   # aksen (C_ACC): warna halo
CREAM = np.array(CARD, float)
INTI_TENGAH = np.array([0xD6, 0x37, 0x3D], float)   # gradasi inti: lebih dalam di tengah
INTI_TEPI = np.array([0xF2, 0x82, 0x85], float)     # lebih muda di tepi
REDUP = np.array([0xC7, 0xC7, 0xCC], float)         # HR belum ada: abu tanpa halo
# (skala relatif inti, opasitas, sigma blur px) untuk diam (b = 0) dan puncak (b = 1)
HALO = [((1.38, 0.15, 1.3), (1.50, 0.20, 1.5)),        # halo dalam
        ((1.72, 0.07, 2.0), (1.86, 0.10, 2.3))]        # halo luar: lebih besar, lebih transparan
INTI_PUNCAK = 1.12
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]], float)


def sd_heart(px, py):
    """Signed distance jantung (Inigo Quilez), satuan: ujung bawah (0,0), puncak lengkung y = 1,10."""
    px = np.abs(px)
    d1 = np.sqrt((px - 0.25) ** 2 + (py - 0.75) ** 2) - np.sqrt(2) / 4
    m = np.maximum(px + py, 0) * 0.5
    d2 = np.sqrt(np.minimum(px ** 2 + (py - 1) ** 2, (px - m) ** 2 + (py - m) ** 2)) * np.sign(px - py)
    return np.where(py + px > 1, d1, d2) - 0.06          # -0,06: menggembung, ujung bawah membulat


GEMUK_W, GEMUK_H, PUSAT_Y = 1.32, 1.22, 0.55            # lebar, tinggi, pusat vertikal bentuk (satuan sd_heart)


def cakupan(skala):
    """Cakupan (0..1) jantung selebar LEBAR_INTI*skala px di tengah sprite, anti-alias dari jarak bertanda."""
    s = LEBAR_INTI * skala / GEMUK_W                    # px per satuan
    yy, xx = np.mgrid[0:H, 0:W] + 0.5
    ux = (xx - W / 2) / s
    uy = PUSAT_Y - (yy - H / 2) / s                     # y layar ke bawah, y bentuk ke atas
    d = sd_heart(ux, uy) * s                            # px
    return np.clip(0.5 - d, 0, 1), ux, uy


def frame(b, redup=False):
    """Warna float 0..255 (H, W, 3) di atas kartu untuk tingkat detak b (0..1)."""
    img = np.broadcast_to(CREAM, (H, W, 3)).copy()
    if not redup:
        for (s0, a0, g0), (s1, a1, g1) in reversed(HALO):            # halo luar dulu
            s, a, g = s0 + (s1 - s0) * b, a0 + (a1 - a0) * b, g0 + (g1 - g0) * b
            m = gaussian_filter(cakupan(s)[0], g) * a
            img = img * (1 - m[..., None]) + RED * m[..., None]
    m, ux, uy = cakupan(1 + (INTI_PUNCAK - 1) * b)
    m = gaussian_filter(m, 0.45)                                      # tepi lembut seperti contoh
    if redup:
        warna = np.broadcast_to(REDUP, (H, W, 3))
    else:
        r = np.sqrt((ux * 0.95) ** 2 + (uy - 0.62) ** 2) / 0.78       # gradasi radial: gelap di tengah
        t = np.clip(r, 0, 1)[..., None] ** 1.4
        warna = INTI_TENGAH * (1 - t) + INTI_TEPI * t
    return img * (1 - m[..., None]) + warna * m[..., None]


def ke_rgb565(img):
    """Kuantisasi ke RGB565 dengan dither Bayer 4x4 di koordinat layar; latar krem tetap = GFX_RGB(krem)."""
    yy, xx = np.mgrid[0:H, 0:W]
    d = (BAYER[(yy + Y0) % 4, (xx + X0) % 4] + 0.5) / 16              # 0..1, pola terkunci ke layar
    out = np.zeros((H, W), np.uint16)
    for ch, bits, shift in ((0, 5, 11), (1, 6, 5), (2, 5, 0)):
        lv = (1 << bits) - 1
        bg = CARD[ch] >> (8 - bits)                                   # tingkat kartu persis seperti GFX_RGB
        bg_f = CARD[ch] / 255 * lv
        # jarak warna dihitung relatif ke kartu: piksel = kartu murni -> tepat tingkat bg (tanpa noise dither)
        v = bg + (img[..., ch] / 255 * lv - bg_f)
        q = np.clip(np.floor(v + d), 0, lv).astype(np.uint16)          # E[q] = v; v bulat (kartu) -> q = v
        out |= q << shift
    return ((out >> 8) | (out << 8)) & 0xFFFF                          # urutan kabel (byte tinggi dulu)


def main():
    frames = [frame(k / (N_DETAK - 1)) for k in range(N_DETAK)] + [frame(0, redup=True)]
    data = [ke_rgb565(f) for f in frames]
    c = ["// Dibuat oleh host/gen_heart.py. Jangan diedit manual. %d frame %dx%d RGB565 (urutan kabel) di flash." % (
        len(data), W, H), '#include "heart.h"', "",
        "const uint16_t heart_frames[HEART_FRAMES][HEART_W * HEART_H] = {"]
    for f in data:
        v = f.ravel()
        c.append("{" + ",\n".join(",".join("0x%04X" % x for x in v[i:i + 24]) for i in range(0, len(v), 24)) + "},")
    c.append("};")
    h = ["// Dibuat oleh host/gen_heart.py. Sprite jantung berdetak untuk kartu HR (ui.c).", "#pragma once",
         "#include <stdint.h>", "", "#ifdef __cplusplus", 'extern "C" {', "#endif",
         "#define HEART_W %d" % W, "#define HEART_H %d" % H,
         "#define HEART_X %d          // posisi layar; dither terkunci ke posisi ini, ubah lewat gen_heart.py" % X0,
         "#define HEART_Y %d" % Y0,
         "#define HEART_LEVELS %d      // frame 0..LEVELS-1: diam -> puncak detak" % N_DETAK,
         "#define HEART_IDLE %d        // jantung redup tanpa halo (HR belum ada)" % N_DETAK,
         "#define HEART_FRAMES %d" % (N_DETAK + 1),
         "extern const uint16_t heart_frames[HEART_FRAMES][HEART_W * HEART_H];",
         "#ifdef __cplusplus", "}", "#endif", ""]
    open(os.path.join(OUT, "heart.c"), "w").write("\n".join(c) + "\n")
    open(os.path.join(OUT, "heart.h"), "w").write("\n".join(h))
    kb = len(data) * W * H * 2 / 1024
    print("heart.c/heart.h: %d frame %dx%d, %.1f KB flash" % (len(data), W, H, kb))
    # pratinjau semua frame berdampingan (skala 3) untuk dicek
    import sys
    if len(sys.argv) > 1:
        from PIL import Image
        rgb = []
        for f in data:
            v = ((f >> 8) | (f << 8)) & 0xFFFF
            r = ((v >> 11) & 31) << 3; g = ((v >> 5) & 63) << 2; b_ = (v & 31) << 3
            rgb.append(np.stack([r | r >> 5, g | g >> 6, b_ | b_ >> 5], -1).astype(np.uint8))
        Image.fromarray(np.concatenate(rgb, 1)).resize((W * 3 * len(rgb), H * 3), Image.NEAREST).save(sys.argv[1])
        print("pratinjau ->", sys.argv[1])


if __name__ == "__main__":
    main()

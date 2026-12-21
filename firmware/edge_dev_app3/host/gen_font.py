#!/usr/bin/env python3
"""Buat font bitmap anti-alias 4 bit (16 tingkat) dari DejaVu Sans untuk layar ST7796 -> fonts.c / fonts.h.

    cd ~/Skripsi/radar-h10-study && .venv/bin/python ~/Skripsi/esp-monitor/esp_src/edge-dev-app/host/gen_font.py

Font: DejaVu Sans (bawaan matplotlib), lisensi Bitstream Vera / DejaVu (bebas dipakai dan disebarkan).
Glyph disimpan terpotong ke tinta, 2 piksel per byte; data `const` sehingga di ESP32 tinggal di flash, bukan SRAM.
"""
import os

import matplotlib
from PIL import Image, ImageDraw, ImageFont

TTF = os.path.join(os.path.dirname(matplotlib.__file__), "mpl-data", "fonts", "ttf")
USR = os.path.expanduser("~/Library/Fonts")
# Font pilihan pengguna (varian 6-10), semua SIL OFL dari github.com/google/fonts (Montserrat, Plus Jakarta Sans juga
# di sana). File TTF tidak di-commit (host/.gitignore); unduh ke host/ttf/<nama>/ bila ingin membuat ulang fonts.c.
LOKAL = os.path.join(os.path.dirname(os.path.abspath(__file__)), "ttf")
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
TEKS = [chr(c) for c in range(32, 127)] + ["Δ", "±", "·", "–", "—", "°", "−"]   # − = minus U+2212
ANGKA = list("0123456789-–—−. ")
# Varian font (semua berlisensi bebas untuk disebarkan di firmware). Peran:
#   reg = Regular (satuan), med = Medium (teks), semi = SemiBold (judul, nilai), bold = Bold (label kapital, nilai kecil),
#   disp = angka HR besar. Varian tanpa bobot tertentu memakai bobot terdekat.
def _p(*a):
    return os.path.join(*a)


def _v(nama, lis, reg, bold, med=None, semi=None, disp=None):
    return dict(nama=nama, lis=lis, reg=reg, med=med or reg, semi=semi or bold, bold=bold, disp=disp or bold)


_J = lambda f: _p(LOKAL, "plusjakartasans", "PlusJakartaSans-%s.ttf" % f)
_M = lambda f: _p(LOKAL, "montserrat", "Montserrat-%s.ttf" % f)
_L = _p(LOKAL, "lora", "Lora[wght].ttf@")
VARIAN = {
    1: _v("DejaVu Sans", "Bitstream Vera / DejaVu", _p(TTF, "DejaVuSans.ttf"), _p(TTF, "DejaVuSans-Bold.ttf")),
    2: _v("DejaVu Serif", "Bitstream Vera / DejaVu", _p(TTF, "DejaVuSerif.ttf"), _p(TTF, "DejaVuSerif-Bold.ttf")),
    3: _v("Baloo + DejaVu Sans", "SIL OFL (Baloo), Bitstream Vera (DejaVu)", _p(TTF, "DejaVuSans.ttf"),
          _p(TTF, "DejaVuSans-Bold.ttf"), disp=_p(USR, "Baloo-Regular.ttf")),
    4: _v("JetBrains Mono", "SIL OFL", _p(USR, "JetBrainsMono-Regular.ttf"), _p(USR, "JetBrainsMono-Bold.ttf")),
    5: _v("STIX", "SIL OFL", _p(TTF, "STIXGeneral.ttf"), _p(TTF, "STIXGeneralBol.ttf")),
    6: _v("Montserrat", "SIL OFL", _M("Regular"), _M("Bold"), med=_M("Medium"), semi=_M("SemiBold")),
    7: _v("Plus Jakarta Sans", "SIL OFL", _J("Regular"), _J("Bold"), med=_J("Medium"), semi=_J("SemiBold")),
    8: _v("Poppins", "SIL OFL", _p(LOKAL, "poppins", "Poppins-Regular.ttf"), _p(LOKAL, "poppins", "Poppins-Bold.ttf"),
          semi=_p(LOKAL, "poppins", "Poppins-SemiBold.ttf")),
    # Lora hanya tersedia sebagai variable font: "file@Nama" memilih instance bernama (Regular/Medium/SemiBold/Bold)
    9: _v("Lora Bold", "SIL OFL", _L + "Regular", _L + "Bold", med=_L + "Medium", semi=_L + "SemiBold"),
    10: _v("Space Mono", "SIL OFL", _p(LOKAL, "spacemono", "SpaceMono-Regular.ttf"),
           _p(LOKAL, "spacemono", "SpaceMono-Bold.ttf")),
}
PILIHAN = 7     # varian yang dipakai firmware (fonts.c di folder sketch): Plus Jakarta Sans


# Skala tipografi layar (px di panel 144 ppi). track = letter spacing (px bulat, ditambahkan ke advance tiap huruf;
# advance FreeType sudah di-hint ke px bulat, jadi spasi pecahan tidak berpengaruh);
# tab = digit tabular (lebar sama) supaya angka yang berganti tidak menggeser teks di sebelahnya; hanya untuk jam dan
# ΔIBI (font_m), karena di teks kecil "1" yang sempit di sel lebar terlihat seperti celah.
def daftar_font(v):
    f = VARIAN[v]
    return f["nama"], f["lis"], [  # nama C, file, ukuran px, karakter, track, tab
        ("font_xs", f["med"], 11, TEKS, 0.0, False),     # label sumbu, footer
        ("font_cap", f["bold"], 11, TEKS, 1.0, False),   # LABEL KAPITAL kecil (chip, IBI, DELAY): spasi +0,09 em
        ("font_s", f["med"], 13, TEKS, 0.0, False),      # judul kartu, teks bantu
        ("font_sb", f["bold"], 13, TEKS, 0.0, False),    # nilai kecil
        ("font_t", f["semi"], 14, TEKS, 0.0, False),     # judul kartu (tinta), jam
        ("font_m", f["semi"], 18, TEKS, 0.0, True),     # judul layar, nilai sedang (ΔIBI, jam)
        ("font_mr", f["reg"], 18, TEKS, 0.0, False),    # satuan "bpm" di sebelah angka besar
        ("font_l", f["bold"], 24, TEKS, 1.0, False),    # TUGAS / PEMULIHAN (kapital, spasi +0,04 em)
        ("font_xl", f["disp"], 72, ANGKA, -3.0, False), # angka HR (spasi -0,04 em, rapat seperti display)
    ]


def buka(spek, px):
    """`file.ttf` atau `file.ttf@Instance` (variable font) -> ImageFont."""
    path, _, inst = spek.partition("@")
    font = ImageFont.truetype(path, px)
    if inst:
        font.set_variation_by_name(inst)
    return font


def glyph(font, ch, ascent, track=0.0):
    l, t, r, b = font.getbbox(ch, anchor="ls")             # relatif titik baseline kiri
    adv = font.getlength(ch)
    if ch == " ":
        adv = max(adv, 0.3 * font.size)                    # spasi sempit (Plus Jakarta 2 px di 13 px) tak terbaca di panel
    adv = int(round(adv + track))
    if r <= l or b <= t:
        return dict(w=0, h=0, xo=0, yo=0, adv=adv, data=b"")
    w, h = r - l, b - t
    im = Image.new("L", (w, h), 0)
    ImageDraw.Draw(im).text((-l, -t), ch, font=font, fill=255, anchor="ls")
    px = [(v + 8) // 17 for v in im.tobytes()]              # 0..255 -> 0..15
    nib = bytearray((len(px) + 1) // 2)
    for i, v in enumerate(px):
        nib[i // 2] |= (v << 4) if i % 2 == 0 else v
    return dict(w=w, h=h, xo=l, yo=t, adv=adv, data=bytes(nib))


def main():
    import argparse
    ap = argparse.ArgumentParser()
    ap.add_argument("--varian", type=int, default=PILIHAN)
    ap.add_argument("--out", default=OUT)
    a = ap.parse_args()
    nama_v, lis, fonts = daftar_font(a.varian)
    c_lines = ["// Dibuat oleh host/gen_font.py, varian %d: %s (lisensi %s). Jangan diedit manual." % (a.varian, nama_v, lis),
               '#include "fonts.h"', ""]
    h_lines = ["// Dibuat oleh host/gen_font.py. Font anti-alias 4 bit untuk gfx.c.", "#pragma once",
               '#include "gfx.h"', "", "#ifdef __cplusplus", 'extern "C" {', "#endif"]
    total = 0
    for nama, f, px, chars, track, tab in fonts:
        font = buka(f, px)
        cad = ImageFont.truetype(os.path.join(TTF, "DejaVuSans-Bold.ttf" if f != fonts[0][1] else "DejaVuSans.ttf"), px)
        asc, desc = font.getmetrics()
        chars = sorted(set(chars), key=ord)
        kosong = glyph(font, "\uFFFF", asc)["data"]           # bentuk glyph yang tidak ada di font
        gs = []
        for ch in chars:
            gl = glyph(font, ch, asc, track)
            if ch.strip() and (not gl["data"] or gl["data"] == kosong):
                gl = glyph(cad, ch, asc, track)               # cadangan DejaVu untuk huruf yang tidak ada (mis. Δ)
            gs.append(gl)
        if tab:                                               # digit tabular: lebar sama, glyph di tengah
            dg = [g_ for ch, g_ in zip(chars, gs) if ch.isdigit()]
            m = max(g_["adv"] for g_ in dg)
            for g_ in dg:
                g_["xo"] += (m - g_["adv"]) // 2
                g_["adv"] = m
        data, off = bytearray(), []
        for g_ in gs:
            off.append(len(data))
            data += g_["data"]
        total += len(data) + 10 * len(gs)
        c_lines.append("static const uint8_t %s_bits[%d] = {%s};" % (nama, len(data), ",".join(str(b_) for b_ in data)))
        c_lines.append("static const uint16_t %s_codes[%d] = {%s};" % (nama, len(gs), ",".join(str(ord(c)) for c in chars)))
        c_lines.append("static const gfx_glyph %s_glyphs[%d] = {%s};" % (nama, len(gs), ",".join(
            "{%d,%d,%d,%d,%d,%d}" % (o, g_["w"], g_["h"], g_["xo"], g_["yo"], g_["adv"]) for o, g_ in zip(off, gs))))
        c_lines.append("const gfx_font %s = {%s_bits, %s_glyphs, %s_codes, %d, %d, %d};" % (
            nama, nama, nama, nama, len(gs), asc, desc))
        c_lines.append("")
        h_lines.append("extern const gfx_font %s;   // %s %d px, track %+.1f px%s, %d glyph" % (
            nama, os.path.basename(f), px, track, ", digit tabular" if tab else "", len(gs)))
    h_lines += ["#ifdef __cplusplus", "}", "#endif", ""]
    os.makedirs(a.out, exist_ok=True)
    open(os.path.join(a.out, "fonts.c"), "w").write("\n".join(c_lines))
    open(os.path.join(a.out, "fonts.h"), "w").write("\n".join(h_lines))
    print("varian %d (%s): fonts.c/fonts.h -> %s, data %.1f KB (flash)" % (a.varian, nama_v, a.out, total / 1024))


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Tulis rtrack_coef.h: koefisien filter Butterworth (SOS + zi + padlen) persis seperti scipy di pipeline V2.

    cd ~/Skripsi/radar-h10-study && .venv/bin/python ~/Skripsi/esp-monitor/esp_src/edge-dev-app/host/gen_coef.py
Sumber: lib/hrv/dsp.bandpass (butter orde 2, sosfiltfilt) dengan fs grid 14,1 Hz (studylib.COLLECTION_FS).
"""
import os

import numpy as np
from scipy.signal import butter, sosfilt_zi

FS = 14.1
FILTER = {"HP": (0.05, 0.45 * FS), "RESP": (0.1, 0.6), "CARD": (0.8, 3.5)}
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "rtrack_coef.h")

L = ["// Dibuat oleh host/gen_coef.py - jangan diedit manual.",
     "// Butterworth orde 2 band-pass (2 seksi SOS), fs = %.1f Hz, seperti lib/hrv/dsp.bandpass + scipy sosfiltfilt." % FS,
     "#pragma once", ""]
for nama, (lo, hi) in FILTER.items():
    hi = min(hi, 0.45 * FS)
    sos = butter(2, [lo, hi], btype="band", fs=FS, output="sos")
    zi = sosfilt_zi(sos)
    ntaps = 2 * len(sos) + 1 - min((sos[:, 2] == 0).sum(), (sos[:, 5] == 0).sum())
    L.append("// %s: %.4g-%.4g Hz" % (nama, lo, hi))
    L.append("static const double RT_SOS_%s[2][6] = {%s};" % (nama, ", ".join(
        "{" + ", ".join("%.17g" % v for v in row) + "}" for row in sos)))
    L.append("static const double RT_ZI_%s[2][2] = {%s};" % (nama, ", ".join(
        "{" + ", ".join("%.17g" % v for v in row) + "}" for row in zi)))
    L.append("#define RT_PADLEN_%s %d" % (nama, 3 * ntaps))
    L.append("")
open(OUT, "w").write("\n".join(L))
print("ditulis", os.path.normpath(OUT))

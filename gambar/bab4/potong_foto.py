"""Potong + luruskan (perspektif) layar dari foto ponsel jadi 640x960.
Pemakaian: python3 potong_foto.py <folder foto_layar>  (baca asli_*.png, tulis *.png)"""
import sys, os
import numpy as np
from PIL import Image
D = sys.argv[1]
# sudut layar (TL, TR, BR, BL) dalam piksel foto asli, ditaksir manual
SUDUT = {
    "monitor": [(240, 504), (565, 504), (562, 974), (246, 974)],   # foto 900x1600 (22 Des, tanpa Serial Monitor)
    "status": [(225, 587), (552, 587), (547, 1050), (249, 1048)],   # foto 900x1600 (22 Des)
    "hasil": [(106, 349), (523, 351), (514, 975), (112, 962)],
    "menu": [(119, 303), (537, 304), (525, 922), (126, 911)],
}
W, H = 640, 960


def coeffs(dst, src):
    A, b = [], []
    for (x, y), (u, v) in zip(dst, src):
        A += [[x, y, 1, 0, 0, 0, -u * x, -u * y], [0, 0, 0, x, y, 1, -v * x, -v * y]]
        b += [u, v]
    return np.linalg.solve(np.array(A, float), np.array(b, float))


for n, q in SUDUT.items():
    im = Image.open(os.path.join(D, f"asli_{n}.png")).convert("RGB")
    c = coeffs([(0, 0), (W, 0), (W, H), (0, H)], q)
    im.transform((W, H), Image.PERSPECTIVE, tuple(c), Image.BICUBIC).save(os.path.join(D, f"{n}.png"))
print("ok")

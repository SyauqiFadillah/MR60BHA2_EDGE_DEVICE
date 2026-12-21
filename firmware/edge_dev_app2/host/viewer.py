#!/usr/bin/env python3
"""Simulator layar ST7796 (4", 320x480 potret, RGB565) untuk edge-dev-app - jalan di laptop, tanpa board.

    cd ~/Skripsi/esp-monitor/esp_src/edge-dev-app
    make -C host sim                       # sekali: build host/build/libsim.dylib dari kode C firmware
    python3 host/viewer.py                 # demo HR sintetis (tanpa data peserta)
    python3 host/viewer.py --sesi P03      # replay rekaman radar P03 lewat pipeline yang sama dengan firmware
    python3 host/viewer.py --font 3        # coba varian font 1-10 (butuh `make -C host fonts`)

Yang ditampilkan adalah isi GRAM panel: hanya area yang benar-benar dikirim lewat SPI yang berubah, warnanya RGB565
persis seperti di kabel, dan statistik di bawah gambar menghitung waktu kirim pada clock SPI yang dipilih.
Hanya memakai pustaka standar Python (tkinter + ctypes).
"""
import argparse
import ctypes
import os
import sys
import time
import tkinter as tk
from tkinter import ttk

HERE = os.path.dirname(os.path.abspath(__file__))
LIB = os.path.join(HERE, "build", "libsim.dylib" if sys.platform == "darwin" else "libsim.so")
REPLAY = os.path.expanduser("~/Skripsi/radar-h10-study/results/edge_replay")
SPI = {"13,33 MHz (batas datasheet 15,15)": 80e6 / 6, "26,7 MHz": 80e6 / 3, "40 MHz": 40e6}
KECEPATAN = ["1x", "2x", "5x", "10x", "30x"]


def muat_lib(font=0):
    lib = LIB if not font else LIB.replace("libsim.", "libsim_v%d." % font)
    if not os.path.exists(lib):
        sys.exit("%s belum ada: jalankan `make -C host sim fonts` dari folder edge-dev-app" % lib)
    L = ctypes.CDLL(lib)
    L.sim_open.argtypes = [ctypes.c_char_p]
    L.sim_advance.argtypes = [ctypes.c_double]
    L.sim_ppm.argtypes = [ctypes.c_int, ctypes.c_int, ctypes.POINTER(ctypes.c_int)]
    L.sim_ppm.restype = ctypes.POINTER(ctypes.c_uint8)
    L.sim_info.restype = ctypes.c_char_p
    L.sim_set_spi_hz.argtypes = [ctypes.c_double]
    L.sim_time.restype = ctypes.c_double
    return L


class Viewer:
    def __init__(self, root, L, sesi, skala):
        self.root, self.L, self.skala = root, L, skala
        self.jalan, self.sesi = True, sesi
        root.title("Simulator ST7796 320x480 potret - edge-dev-app")
        top = ttk.Frame(root, padding=6)
        top.pack(fill="x")
        ttk.Label(top, text="Sumber").pack(side="left")
        pilihan = ["demo"] + sorted(f[:-4] for f in os.listdir(REPLAY) if f.endswith(".bin")) if os.path.isdir(REPLAY) else ["demo"]
        self.v_sesi = tk.StringVar(value=sesi)
        ttk.OptionMenu(top, self.v_sesi, sesi, *pilihan, command=lambda _: self.buka()).pack(side="left", padx=4)
        ttk.Label(top, text="Kecepatan").pack(side="left", padx=(12, 0))
        self.v_cepat = tk.StringVar(value="1x")             # 1x: detak ikon jantung terlihat seperti di panel
        ttk.OptionMenu(top, self.v_cepat, "1x", *KECEPATAN).pack(side="left", padx=4)
        ttk.Label(top, text="SPI").pack(side="left", padx=(12, 0))
        self.v_spi = tk.StringVar(value=list(SPI)[0])
        ttk.OptionMenu(top, self.v_spi, list(SPI)[0], *SPI, command=lambda _: self.set_spi()).pack(side="left", padx=4)
        self.v_overlay = tk.BooleanVar(value=False)
        ttk.Checkbutton(top, text="tandai area yang dikirim", variable=self.v_overlay).pack(side="left", padx=12)
        self.b_jalan = ttk.Button(top, text="Jeda", command=self.toggle)
        self.b_jalan.pack(side="left")
        ttk.Button(top, text="Lompat 60 s", command=lambda: self.maju(60)).pack(side="left", padx=4)
        self.canvas = tk.Label(root, bg="black")
        self.canvas.pack(padx=6, pady=6)
        self.info = ttk.Label(root, font=("Menlo", 11), justify="left", padding=6)
        self.info.pack(fill="x")
        ttk.Label(root, padding=(6, 0, 6, 6), foreground="#666",
                  text="Panel 4,0\" 320x480 potret (ST7796S), ±144 ppi, area aktif ±58 x 86 mm. Skala laptop %dx, "
                       "nearest-neighbour. Gamma, sudut pandang, dan backlight panel asli tidak disimulasikan." % skala
                  ).pack(fill="x")
        self.img = None
        self.buka()
        self.tick()

    def buka(self):
        s = self.v_sesi.get()
        path = b"" if s == "demo" else os.path.join(REPLAY, s + ".bin").encode()
        r = self.L.sim_open(path)
        if r != 0:
            self.info.config(text="gagal membuka %s (kode %d)" % (s, r))
        self.set_spi()
        self.gambar()

    def set_spi(self):
        self.L.sim_set_spi_hz(SPI[self.v_spi.get()])

    def toggle(self):
        self.jalan = not self.jalan
        self.b_jalan.config(text="Jeda" if self.jalan else "Jalan")

    def maju(self, dt):
        step = 0.5
        while dt > 0:
            r = self.L.sim_advance(min(step, dt))
            dt -= step
            if r < 0:
                self.jalan = False
                self.b_jalan.config(text="Jalan")
                break
        self.gambar()

    def gambar(self):
        n = ctypes.c_int()
        p = self.L.sim_ppm(self.skala, int(self.v_overlay.get()), ctypes.byref(n))
        self.img = tk.PhotoImage(data=ctypes.string_at(p, n.value), format="PPM")
        self.canvas.config(image=self.img)
        self.info.config(text=self.L.sim_info().decode())

    def tick(self):
        # 40 ms = tick ikon jantung firmware (UI_HEART_MS); pada 1x animasi detak berjalan seperti di panel
        if self.jalan:
            self.maju(0.04 * float(self.v_cepat.get()[:-1]))
        self.root.after(40, self.tick)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sesi", default="demo", help="demo atau P01..P10 (butuh results/edge_replay)")
    ap.add_argument("--skala", type=int, default=2)
    ap.add_argument("--font", type=int, default=0, help="1-10: varian font (host/gen_font.py); 0 = font firmware")
    ap.add_argument("--uji", action="store_true", help="uji otomatis tanpa interaksi (buka, jalankan 3 s, tutup)")
    a = ap.parse_args()
    L = muat_lib(a.font)
    root = tk.Tk()
    v = Viewer(root, L, a.sesi, a.skala)
    if a.uji:
        root.withdraw()
        t0 = time.time()
        for _ in range(30):
            v.maju(1.0)
            root.update()
        print("uji viewer OK: %d frame dalam %.2f s; %s" % (30, time.time() - t0, L.sim_info().decode().splitlines()[0]))
        root.destroy()
        return
    root.mainloop()


if __name__ == "__main__":
    main()

"""Kuesioner UX edge device (SUS + pertanyaan khusus device + uji tugas).

Pakai:
    python kuesioner_ux.py            # buka form (tkinter), isi per subjek
    python kuesioner_ux.py --rekap    # ringkas semua hasil -> rekap_ux.md

Hasil disimpan ke data/hasil_kuesioner.csv (satu baris per subjek).

Skor SUS (Brooke, 1996): item ganjil = skor - 1, item genap = 5 - skor, jumlah x 2,5 -> 0..100.
Teks SUS bahasa Indonesia mengikuti Sharfina & Santoso (2016); cocokkan lagi dengan papernya sebelum dipakai.
"""
import argparse
import csv
import statistics as st
import time
from datetime import datetime
from pathlib import Path

DIR = Path(__file__).resolve().parent
CSV_PATH = DIR / "data" / "hasil_kuesioner.csv"
REKAP_PATH = DIR / "rekap_ux.md"

SKALA = ["1 Sangat tidak setuju", "2 Tidak setuju", "3 Netral", "4 Setuju", "5 Sangat setuju"]

SUS = [
    "Saya berpikir akan menggunakan sistem ini lagi.",
    "Saya merasa sistem ini rumit untuk digunakan.",
    "Saya merasa sistem ini mudah digunakan.",
    "Saya membutuhkan bantuan dari orang lain atau teknisi dalam menggunakan sistem ini.",
    "Saya merasa fitur-fitur sistem ini berjalan dengan semestinya.",
    "Saya merasa ada banyak hal yang tidak konsisten (tidak serasi) pada sistem ini.",
    "Saya merasa orang lain akan memahami cara menggunakan sistem ini dengan cepat.",
    "Saya merasa sistem ini membingungkan.",
    "Saya merasa tidak ada hambatan dalam menggunakan sistem ini.",
    "Saya perlu membiasakan diri terlebih dahulu sebelum menggunakan sistem ini.",
]

DEVICE = [
    "Angka HR dan teks di layar terbaca jelas dari posisi duduk.",
    "Arti label TUGAS dan PEMULIHAN di layar mudah saya pahami.",
    "Navigasi menu dengan 2 tombol (tekan pendek / tahan) mudah dipahami.",
    "Waktu tahan tombol terasa pas (tidak terlalu cepat atau lama).",
    "Bunyi buzzer saat navigasi menu membantu saya tahu tombol sudah ditekan.",
    "Bunyi buzzer saat label berubah tidak mengganggu.",
    "Ukuran dan tampilan perangkat nyaman diletakkan di meja kerja.",
]

# Urutan penting: T2-T4 dilakukan saat sesi berjalan. Nama menu sesuai menu.c.
TUGAS = [
    "T1  Dari menu awal, pilih 'Mulai pembacaan'.",
    "T2  Buka Menu sesi, masuk 'Status sistem', lalu kembali ke layar Monitor.",
    "T3  Ubah 'Kecerahan' menjadi 50% di 'Pengaturan', lalu kembali.",
    "T4  'Hentikan sesi' (termasuk konfirmasi).",
    "T5  Buka 'Hasil sesi terakhir', lalu kembali ke menu awal.",
]

KOLOM = (["kode", "waktu"]
         + [f"sus{i+1}" for i in range(len(SUS))] + ["sus_skor"]
         + [f"dev{i+1}" for i in range(len(DEVICE))]
         + [f"t{i+1}_{k}" for i in range(len(TUGAS)) for k in ("ok", "detik")]
         + ["komentar"])


def skor_sus(jawab):
    """jawab: 10 nilai 1..5 -> skor SUS 0..100."""
    assert len(jawab) == 10 and all(1 <= j <= 5 for j in jawab)
    return 2.5 * sum((j - 1) if i % 2 == 0 else (5 - j) for i, j in enumerate(jawab))


def grade_sus(s):  # adjective rating Bangor dkk. (2009), dibulatkan
    if s >= 85: return "Excellent"
    if s >= 73: return "Good"
    if s >= 52: return "OK"
    if s >= 39: return "Poor"
    return "Awful"


def simpan(row):
    CSV_PATH.parent.mkdir(parents=True, exist_ok=True)
    baru = not CSV_PATH.exists()
    with CSV_PATH.open("a", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=KOLOM)
        if baru:
            w.writeheader()
        w.writerow(row)


def _ms(v):
    return f"{st.mean(v):.2f} ± {st.stdev(v):.2f}" if len(v) > 1 else (f"{v[0]:.2f}" if v else "—")


def rekap():
    if not CSV_PATH.exists():
        print("Belum ada data:", CSV_PATH)
        return
    rows = list(csv.DictReader(CSV_PATH.open(encoding="utf-8")))
    out = ["# Rekap kuesioner UX", "", f"Jumlah subjek: {len(rows)}", "",
           "## Skor SUS per subjek", "", "| Subjek | Skor SUS | Kategori |", "|---|---|---|"]
    skor = []
    for r in rows:
        s = float(r["sus_skor"]); skor.append(s)
        out.append(f"| {r['kode']} | {s:.1f} | {grade_sus(s)} |")
    out += ["", f"**Rata-rata SUS: {_ms(skor)}** ({grade_sus(st.mean(skor))}; patokan rata-rata umum ±68)", "",
            "## Pertanyaan khusus perangkat (skala 1–5)", "", "| No | Pernyataan | Rata-rata ± SD |", "|---|---|---|"]
    for i, q in enumerate(DEVICE):
        v = [int(r[f"dev{i+1}"]) for r in rows]
        out.append(f"| {i+1} | {q} | {_ms(v)} |")
    out += ["", "## Uji tugas", "", "| Tugas | Berhasil | Waktu (s) rata-rata ± SD |", "|---|---|---|"]
    for i, t in enumerate(TUGAS):
        ok = [r[f"t{i+1}_ok"] == "1" for r in rows if r[f"t{i+1}_ok"] != ""]
        dt = [float(r[f"t{i+1}_detik"]) for r in rows if r[f"t{i+1}_detik"] not in ("", None)]
        out.append(f"| {t} | {sum(ok)}/{len(ok)} | {_ms(dt)} |")
    kom = [f"- {r['kode']}: {r['komentar']}" for r in rows if r["komentar"].strip()]
    if kom:
        out += ["", "## Komentar", ""] + kom
    REKAP_PATH.write_text("\n".join(out) + "\n", encoding="utf-8")
    print("\n".join(out))
    print("\nTersimpan:", REKAP_PATH)


def form():
    import tkinter as tk
    from tkinter import messagebox, ttk

    root = tk.Tk()
    root.title("Kuesioner UX Edge Device")
    root.geometry("900x800")
    canvas = tk.Canvas(root, highlightthickness=0)
    sb = ttk.Scrollbar(root, orient="vertical", command=canvas.yview)
    fr = ttk.Frame(canvas, padding=12)
    fr.bind("<Configure>", lambda e: canvas.configure(scrollregion=canvas.bbox("all")))
    canvas.create_window((0, 0), window=fr, anchor="nw")
    canvas.configure(yscrollcommand=sb.set)
    canvas.pack(side="left", fill="both", expand=True)
    sb.pack(side="right", fill="y")
    canvas.bind_all("<MouseWheel>", lambda e: canvas.yview_scroll(int(-e.delta / 120), "units"))

    h = ("Segoe UI", 12, "bold")
    ttk.Label(fr, text="Kode subjek (mis. S01):", font=h).grid(row=0, column=0, sticky="w")
    kode = tk.StringVar()
    ttk.Entry(fr, textvariable=kode, width=12).grid(row=0, column=1, sticky="w")
    r = 1

    # --- A. Uji tugas (diisi peneliti)
    ttk.Label(fr, text="A. Uji tugas (diisi peneliti, tanpa membantu subjek)", font=h).grid(
        row=r, column=0, columnspan=6, sticky="w", pady=(14, 4)); r += 1
    t_ok, t_dt, t_mulai = [], [], [None] * len(TUGAS)
    for i, t in enumerate(TUGAS):
        ttk.Label(fr, text=t, wraplength=430).grid(row=r, column=0, columnspan=2, sticky="w")
        dt = tk.StringVar(); ok = tk.StringVar(value="")
        lbl = ttk.Label(fr, textvariable=dt, width=8)

        def mulai(i=i, dt=dt):
            t_mulai[i] = time.monotonic(); dt.set("jalan…")

        def selesai(i=i, dt=dt):
            if t_mulai[i] is not None:
                dt.set(f"{time.monotonic() - t_mulai[i]:.1f}")

        ttk.Button(fr, text="Mulai", width=7, command=mulai).grid(row=r, column=2)
        ttk.Button(fr, text="Selesai", width=7, command=selesai).grid(row=r, column=3)
        lbl.grid(row=r, column=4)
        f2 = ttk.Frame(fr); f2.grid(row=r, column=5, sticky="w")
        ttk.Radiobutton(f2, text="Berhasil", variable=ok, value="1").pack(side="left")
        ttk.Radiobutton(f2, text="Gagal", variable=ok, value="0").pack(side="left")
        t_ok.append(ok); t_dt.append(dt); r += 1

    def likert(judul, items, start_row):
        ttk.Label(fr, text=judul, font=h).grid(row=start_row, column=0, columnspan=6, sticky="w", pady=(14, 2))
        ttk.Label(fr, text="1 = Sangat tidak setuju · 5 = Sangat setuju").grid(
            row=start_row + 1, column=0, columnspan=6, sticky="w")
        rr = start_row + 2
        vars_ = []
        for i, q in enumerate(items):
            v = tk.IntVar(value=0)
            ttk.Label(fr, text=f"{i+1}. {q}", wraplength=520).grid(row=rr, column=0, columnspan=2, sticky="w", pady=3)
            f2 = ttk.Frame(fr); f2.grid(row=rr, column=2, columnspan=4, sticky="w")
            for s in range(1, 6):
                ttk.Radiobutton(f2, text=str(s), variable=v, value=s).pack(side="left", padx=6)
            vars_.append(v); rr += 1
        return vars_, rr

    sus_v, r = likert("B. System Usability Scale (diisi subjek)", SUS, r)
    dev_v, r = likert("C. Pertanyaan tentang perangkat (diisi subjek)", DEVICE, r)

    ttk.Label(fr, text="D. Komentar / saran (opsional)", font=h).grid(row=r, column=0, sticky="w", pady=(14, 2)); r += 1
    kom = tk.Text(fr, height=4, width=90); kom.grid(row=r, column=0, columnspan=6, sticky="w"); r += 1

    def kirim():
        k = kode.get().strip()
        if not k:
            return messagebox.showerror("Kurang", "Isi kode subjek.")
        sus = [v.get() for v in sus_v]; dev = [v.get() for v in dev_v]
        kosong = [f"B{i+1}" for i, s in enumerate(sus) if s == 0] + [f"C{i+1}" for i, s in enumerate(dev) if s == 0]
        if kosong:
            return messagebox.showerror("Kurang", "Belum dijawab: " + ", ".join(kosong))
        row = {"kode": k, "waktu": datetime.now().isoformat(timespec="seconds"), "sus_skor": skor_sus(sus),
               "komentar": kom.get("1.0", "end").strip().replace("\n", " ")}
        row.update({f"sus{i+1}": s for i, s in enumerate(sus)})
        row.update({f"dev{i+1}": s for i, s in enumerate(dev)})
        for i in range(len(TUGAS)):
            d = t_dt[i].get()
            row[f"t{i+1}_ok"] = t_ok[i].get()
            row[f"t{i+1}_detik"] = d if d.replace(".", "", 1).isdigit() else ""
        simpan(row)
        messagebox.showinfo("Tersimpan", f"{k}: skor SUS = {row['sus_skor']:.1f}\n{CSV_PATH}")
        root.destroy()

    ttk.Button(fr, text="Simpan", command=kirim).grid(row=r, column=0, sticky="w", pady=14)
    root.mainloop()


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--rekap", action="store_true", help="ringkas data/hasil_kuesioner.csv ke rekap_ux.md")
    rekap() if ap.parse_args().rekap else form()

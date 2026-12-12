#!/usr/bin/env python3
"""Pengolah Otomatis Hasil Uji Live 6 Subjek (T4) untuk Tabel 4.6, 4.7, dan 4.8 Bab 4.

Membaca folder data_live/<pid>/ hasil rekam_uji_live.py:
- Mendukung mode dengan ECG Polar H10 (h10_rr.csv) maupun tanpa ECG (--no-ecg).
- Menghasilkan tabel Markdown siap pakai ke terminal dan berkas ringkasan_bab4.md.
- Opsional: menambahkan --plot untuk membuat Gambar 4.6 (memerlukan matplotlib).
"""
import argparse
import bisect
import csv
import json
import os
import re
import statistics
import sys

TUGAS_BLOCKS = {"motorik", "chimp1", "chimp2"}
PEMULIHAN_BLOCKS = {"pemulihan"}


def fmt_id(val, nd=2, fallback="—"):
    """Format angka ke desimal koma (standar penulisan skripsi Indonesia)."""
    if val is None:
        return fallback
    return f"{val:.{nd}f}".replace(".", ",")


def mean_safe(vals):
    clean = [v for v in vals if v is not None]
    return statistics.mean(clean) if clean else None


def load_meta(sub_dir, pid):
    path = os.path.join(sub_dir, "meta.json")
    if os.path.exists(path):
        with open(path, "r", encoding="utf-8") as fh:
            return json.load(fh)
    return {"pid": pid, "varian": "—", "with_ecg": False}


def load_blocks(sub_dir):
    """Membaca events.csv -> daftar blok (nama, t_start, t_end) dan batas sesi."""
    path = os.path.join(sub_dir, "events.csv")
    if not os.path.exists(path):
        return [], None, None

    blocks = []
    open_block = {}
    sess_start = None
    sess_end = None
    last_t = None

    with open(path, "r", encoding="utf-8") as fh:
        for row in csv.DictReader(fh):
            t = float(row["host_t"])
            kind = row["kind"].strip()
            val = row["value"].strip()
            last_t = t
            if kind == "session_start":
                sess_start = t
            elif kind in ("session_end", "session_abort"):
                sess_end = t
            elif kind == "block_start":
                open_block[val] = t
            elif kind == "block_end" and val in open_block:
                blocks.append((val, open_block.pop(val), t))

    if sess_end is None:
        sess_end = last_t
    return blocks, sess_start, sess_end


def parse_st_metrics(sub_dir):
    """Ekstraksi metrik telemetri ST (pasang/s, hilang, CPU, DSP ms, heap) dari esp32_st.csv."""
    path = os.path.join(sub_dir, "esp32_st.csv")
    res = {
        "n_st": 0,
        "rate_avg": None,
        "loss_avg": None,
        "qdrop_max": None,
        "cpu_avg": None,
        "cpu_max": None,
        "dsp_avg_ms": None,
        "dsp_max_ms": None,
        "heap_min_kb": None,
        "sample_st": None,
    }
    if not os.path.exists(path):
        return res

    kv_re = re.compile(r"([A-Za-z0-9_]+)\s*=\s*([-+]?\d*\.?\d+)%?")
    rates, losses, qdrops, cpus, dsp_avgs, dsp_maxs, heaps = [], [], [], [], [], [], []

    def pick(d, keys):
        for k in keys:
            if k in d:
                return d[k]
        return None

    with open(path, "r", encoding="utf-8") as fh:
        for row in csv.DictReader(fh):
            line = row["line"].strip()
            if not line.startswith("ST,"):
                continue
            res["n_st"] += 1
            if res["sample_st"] is None:
                res["sample_st"] = line

            kv = {m.group(1).lower(): float(m.group(2)) for m in kv_re.finditer(line)}
            if not kv:
                continue

            v = pick(kv, ("pasang_s", "pairs_s", "pair_s", "rate", "pasang"))
            if v is not None:
                rates.append(v)

            v = pick(kv, ("hilang", "loss", "loss_pct", "hilang_pct"))
            if v is not None:
                losses.append(v)

            v = pick(kv, ("qdrop", "q_drop"))
            if v is not None:
                qdrops.append(v)

            v = pick(kv, ("cpu", "cpu_pct"))
            if v is not None:
                cpus.append(v)

            v = pick(kv, ("dsp_upd_avg_ms", "dsp_avg_ms", "upd_avg_ms", "dsp_ms"))
            if v is not None:
                dsp_avgs.append(v)

            v = pick(kv, ("dsp_upd_max_ms", "dsp_max_ms", "upd_max_ms"))
            if v is not None:
                dsp_maxs.append(v)

            v = pick(kv, ("heap_min", "min_heap", "heap", "heap_free", "free_heap"))
            if v is not None:
                heaps.append(v / 1024.0 if v > 1024 else v)

    res["rate_avg"] = mean_safe(rates)
    res["loss_avg"] = mean_safe(losses)
    res["qdrop_max"] = max(qdrops) if qdrops else None
    res["cpu_avg"] = mean_safe(cpus)
    res["cpu_max"] = max(cpus) if cpus else None
    res["dsp_avg_ms"] = mean_safe(dsp_avgs)
    res["dsp_max_ms"] = max(dsp_maxs) if dsp_maxs else None
    res["heap_min_kb"] = min(heaps) if heaps else None
    return res


def load_esp_hr(sub_dir):
    path = os.path.join(sub_dir, "esp32_hr.csv")
    if not os.path.exists(path):
        return []
    out = []
    with open(path, "r", encoding="utf-8") as fh:
        for row in csv.DictReader(fh):
            try:
                out.append((float(row["host_t"]), float(row["t_esp_s"]), float(row["hr_bpm"])))
            except (ValueError, KeyError):
                continue
    return out


def load_polar_rr_series(sub_dir):
    """Rekonstruksi deret waktu (beat_t, hr_bpm) dari h10_rr.csv Polar H10."""
    path = os.path.join(sub_dir, "h10_rr.csv")
    if not os.path.exists(path):
        return [], []

    grouped = []
    cur_t = None
    cur_rrs = []

    with open(path, "r", encoding="utf-8") as fh:
        for row in csv.DictReader(fh):
            try:
                ht = float(row["host_t"])
                rr = float(row["rr_ms"])
            except (ValueError, KeyError):
                continue
            if not (300.0 <= rr <= 2000.0):
                continue
            if cur_t is None or abs(ht - cur_t) > 1e-6:
                if cur_rrs:
                    grouped.append((cur_t, cur_rrs))
                cur_t = ht
                cur_rrs = [rr]
            else:
                cur_rrs.append(rr)
        if cur_rrs:
            grouped.append((cur_t, cur_rrs))

    beats = []
    for pkt_t, rrs in grouped:
        # Jika >1 RR tiba dalam satu paket BLE, hitung mundur waktu tiap detak
        t_cur = pkt_t
        local = []
        for rr in reversed(rrs):
            local.append((t_cur, 60000.0 / rr))
            t_cur -= rr / 1000.0
        beats.extend(reversed(local))

    beats.sort(key=lambda x: x[0])
    times = [b[0] for b in beats]
    hrs = [b[1] for b in beats]
    return times, hrs


def ecg_hr_at(times, hrs, t_query, half_win=2.0, max_gap=5.0):
    """Ambil HR acuan ECG pada t_query (rata-rata detak dalam ±2 s, fallback interpolasi)."""
    if not times:
        return None
    lo = bisect.bisect_left(times, t_query - half_win)
    hi = bisect.bisect_right(times, t_query + half_win)
    if hi > lo:
        return statistics.mean(hrs[lo:hi])

    # Fallback interpolasi linear jika tidak ada detak tepat di ±2 s namun jarak tetangga <= 5 s
    idx = bisect.bisect_left(times, t_query)
    if 0 < idx < len(times):
        t0, t1 = times[idx - 1], times[idx]
        if (t1 - t0) <= max_gap:
            w = (t_query - t0) / (t1 - t0)
            return hrs[idx - 1] * (1.0 - w) + hrs[idx] * w
    return None


def eval_hr_accuracy(esp_hr, ecg_times, ecg_hrs, sess_start, sess_end, lag_s=12.0):
    """Menghitung metrik Tabel 4.7 (MAE Wakil t-12s, MAE Aktual t, Bias, % <= 5 bpm)."""
    if not esp_hr or not ecg_times:
        return {
            "has_ecg": False,
            "n_pair_wakil": 0,
            "mae_wakil": None,
            "mae_aktual": None,
            "bias_wakil": None,
            "pct_le_5": None,
        }

    err_wakil = []
    abs_wakil = []
    abs_aktual = []

    for ht, _tesp, hr_rad in esp_hr:
        if sess_start is not None and ht < sess_start:
            continue
        if sess_end is not None and ht > sess_end:
            continue

        ref_w = ecg_hr_at(ecg_times, ecg_hrs, ht - lag_s)
        if ref_w is not None:
            diff = hr_rad - ref_w
            err_wakil.append(diff)
            abs_wakil.append(abs(diff))

        ref_a = ecg_hr_at(ecg_times, ecg_hrs, ht)
        if ref_a is not None:
            abs_aktual.append(abs(hr_rad - ref_a))

    if not abs_wakil:
        return {
            "has_ecg": True,
            "n_pair_wakil": 0,
            "mae_wakil": None,
            "mae_aktual": None,
            "bias_wakil": None,
            "pct_le_5": None,
        }

    le5 = sum(1 for e in abs_wakil if e <= 5.0)
    return {
        "has_ecg": True,
        "n_pair_wakil": len(abs_wakil),
        "mae_wakil": statistics.mean(abs_wakil),
        "mae_aktual": statistics.mean(abs_aktual) if abs_aktual else None,
        "bias_wakil": statistics.mean(err_wakil),
        "pct_le_5": 100.0 * le5 / len(abs_wakil),
    }


def eval_classification(sub_dir, blocks, win_s=60.0, tol_s=1.0):
    """Menghitung metrik Tabel 4.8 (IBI base, TP/FN, TN/FP, Recall, Balanced Accuracy)."""
    path = os.path.join(sub_dir, "esp32_lbl.csv")
    res = {
        "n_lbl_total": 0,
        "n_lbl_invalid": 0,
        "ibi_base_ms": None,
        "tp": 0,
        "fn": 0,
        "tn": 0,
        "fp": 0,
        "recall_tugas": None,
        "recall_pemulihan": None,
        "ba": None,
    }
    if not os.path.exists(path):
        return res

    ibi_bases = []
    with open(path, "r", encoding="utf-8") as fh:
        for row in csv.DictReader(fh):
            try:
                ht = float(row["host_t"])
                lbl = int(row["label"])
                ibi_base = float(row["ibi_base_ms"])
            except (ValueError, KeyError):
                continue

            res["n_lbl_total"] += 1
            if ibi_base > 0:
                ibi_bases.append(ibi_base)

            # Cari blok ground truth yang melingkupi penuh jendela [ht - win_s, ht]
            gt = None
            w_start = ht - win_s
            for b_name, b_s, b_e in blocks:
                if b_s - tol_s <= w_start and ht <= b_e + tol_s:
                    if b_name in TUGAS_BLOCKS:
                        gt = 1
                    elif b_name in PEMULIHAN_BLOCKS:
                        gt = 0
                    break

            if gt is None:
                continue

            if lbl == -1:
                res["n_lbl_invalid"] += 1
                continue

            if gt == 1:
                if lbl == 1:
                    res["tp"] += 1
                else:
                    res["fn"] += 1
            else:
                if lbl == 0:
                    res["tn"] += 1
                else:
                    res["fp"] += 1

    if ibi_bases:
        res["ibi_base_ms"] = statistics.median(ibi_bases)

    n_pos = res["tp"] + res["fn"]
    n_neg = res["tn"] + res["fp"]
    if n_pos > 0:
        res["recall_tugas"] = res["tp"] / n_pos
    if n_neg > 0:
        res["recall_pemulihan"] = res["tn"] / n_neg
    if res["recall_tugas"] is not None and res["recall_pemulihan"] is not None:
        res["ba"] = 0.5 * (res["recall_tugas"] + res["recall_pemulihan"])
    return res


def buat_plot_hr(out_dir, pid, esp_hr, ecg_times, ecg_hrs, blocks, sess_start):
    """Opsional: menyimpan Gambar 4.6 (HR ESP32-C6 vs Polar H10 + arsiran blok C8M)."""
    import matplotlib.pyplot as plt

    if not esp_hr:
        return None
    t0 = sess_start if sess_start is not None else esp_hr[0][0]

    fig, ax = plt.subplots(figsize=(11, 4.2))
    warna_blok = {
        "baseline": ("#E5E7EB", "Baseline"),
        "motorik": ("#FDE68A", "Motorik (Tugas)"),
        "chimp1": ("#FECACA", "Chimp 1 (Tugas)"),
        "chimp2": ("#FCA5A5", "Chimp 2 (Tugas)"),
        "pemulihan": ("#BBF7D0", "Pemulihan"),
    }
    sudah_label = set()
    for b_name, b_s, b_e in blocks:
        if b_name in warna_blok:
            col, lbl = warna_blok[b_name]
            ax.axvspan(
                (b_s - t0) / 60.0,
                (b_e - t0) / 60.0,
                color=col,
                alpha=0.45,
                label=lbl if lbl not in sudah_label else None,
            )
            sudah_label.add(lbl)

    if ecg_times:
        t_ecg_min = [(t - t0) / 60.0 for t in ecg_times]
        ax.plot(t_ecg_min, ecg_hrs, color="#181818", lw=1.0, alpha=0.75, label="ECG Polar H10")

    t_rad_min = [(x[0] - t0) / 60.0 for x in esp_hr]
    hr_rad = [x[2] for x in esp_hr]
    ax.plot(t_rad_min, hr_rad, color="#E5484D", lw=1.6, label="HR Radar XIAO ESP32-C6")

    ax.set_title(f"Perbandingan Estimasi HR Real-Time ({pid})")
    ax.set_xlabel("Waktu Sesi (menit)")
    ax.set_ylabel("Detak Jantung (bpm)")
    ax.grid(True, linestyle="--", alpha=0.35)
    ax.legend(loc="upper right", fontsize=8, ncol=2)
    fig.tight_layout()

    img_path = os.path.join(out_dir, f"gambar_4_6_{pid}.png")
    fig.savefig(img_path, dpi=200)
    plt.close(fig)
    return img_path


def status_qc(st, n_hr, cls):
    notes = []
    if n_hr == 0:
        notes.append("HR kosong")
    if st["loss_avg"] is not None and st["loss_avg"] > 1.0:
        notes.append(f"loss {fmt_id(st['loss_avg'], 2)}%")
    if st["qdrop_max"] is not None and st["qdrop_max"] > 0:
        notes.append(f"qdrop={int(st['qdrop_max'])}")
    if cls["n_lbl_invalid"] > 0:
        notes.append(f"{cls['n_lbl_invalid']} LBL=-1")
    return "OK" if not notes else "; ".join(notes)


def render_markdown(rows, has_any_ecg):
    lines = []

    # ---- TABEL 4.6 ----
    lines.append("### Tabel 4.6 Profil Subjek dan Kualitas Akuisisi Data pada Pengujian Langsung (T4)\n")
    lines.append("| Kode Subjek | Kategori Subjek | Varian Protokol C8M | Laju Radar (pasang/s) | Data Hilang (%) | Jumlah *Update* HR | Jumlah Label (`LBL`) | Status QC |")
    lines.append("| :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |")
    for r in rows:
        lines.append(
            f"| `{r['pid']}` | {r['kategori']} | `{r['varian']}` | "
            f"{fmt_id(r['st']['rate_avg'], 2)} | {fmt_id(r['st']['loss_avg'], 2)} | "
            f"{r['n_hr']} | {r['cls']['n_lbl_total']} | {r['qc']} |"
        )
    lines.append(
        f"| **Rata-rata** | **{len(rows)} Subjek** | — | "
        f"**{fmt_id(mean_safe([r['st']['rate_avg'] for r in rows]), 2)}** | "
        f"**{fmt_id(mean_safe([r['st']['loss_avg'] for r in rows]), 2)}** | "
        f"**{fmt_id(mean_safe([r['n_hr'] for r in rows]), 1)}** | "
        f"**{fmt_id(mean_safe([r['cls']['n_lbl_total'] for r in rows]), 1)}** | — |"
    )

    # ---- RINGKASAN TELEMETRI BOARD SAAT LAYAR AKTIF (untuk Pembahasan 4.4 / 4.5) ----
    lines.append("\n#### Ringkasan Beban *Board* Saat Layar Fisik Aktif (dari log `ST`)\n")
    lines.append("| Kode Subjek | CPU Rata-rata (%) | CPU Maks (%) | DSP Rata-rata (ms) | DSP Maks (ms) | *Heap* Min (KB) |")
    lines.append("| :---: | :---: | :---: | :---: | :---: | :---: |")
    for r in rows:
        s = r["st"]
        lines.append(
            f"| `{r['pid']}` | {fmt_id(s['cpu_avg'], 1)} | {fmt_id(s['cpu_max'], 1)} | "
            f"{fmt_id(s['dsp_avg_ms'], 1)} | {fmt_id(s['dsp_max_ms'], 1)} | {fmt_id(s['heap_min_kb'], 1)} |"
        )
    lines.append(
        f"| **Rata-rata / Ekstrem** | **{fmt_id(mean_safe([r['st']['cpu_avg'] for r in rows]), 1)}** | "
        f"**{fmt_id(max([r['st']['cpu_max'] for r in rows if r['st']['cpu_max'] is not None], default=None), 1)}** | "
        f"**{fmt_id(mean_safe([r['st']['dsp_avg_ms'] for r in rows]), 1)}** | "
        f"**{fmt_id(max([r['st']['dsp_max_ms'] for r in rows if r['st']['dsp_max_ms'] is not None], default=None), 1)}** | "
        f"**{fmt_id(min([r['st']['heap_min_kb'] for r in rows if r['st']['heap_min_kb'] is not None], default=None), 1)}** |"
    )

    lama = [r for r in rows if r["kategori"] == "Subjek Lama"]
    baru = [r for r in rows if r["kategori"] == "Subjek Baru"]
    other = [r for r in rows if r["kategori"] not in ("Subjek Lama", "Subjek Baru")]

    # ---- TABEL 4.7 ----
    lines.append("\n### Tabel 4.7 Akurasi Estimasi HR *Real-Time* Perangkat *Edge* terhadap ECG Polar H10\n")
    if not has_any_ecg:
        lines.append("> *Catatan: Seluruh sesi direkam dalam mode tanpa ECG (`--no-ecg`), sehingga Tabel 4.7 dilewati.*\n")
    else:
        lines.append("| Kode Subjek | Kategori | MAE Wakil ($t - 12\\text{ s}$) (bpm) | MAE Aktual ($t$) (bpm) | Bias (bpm) | Sampel $\\le 5\\text{ bpm}$ (%) |")
        lines.append("| :---: | :---: | :---: | :---: | :---: | :---: |")

        def emit_hr_group(grp, label_avg):
            for r in grp:
                h = r["hr_acc"]
                lines.append(
                    f"| `{r['pid']}` | {r['kategori']} | {fmt_id(h['mae_wakil'], 2)} | "
                    f"{fmt_id(h['mae_aktual'], 2)} | {fmt_id(h['bias_wakil'], 2)} | {fmt_id(h['pct_le_5'], 1)} |"
                )
            if grp and label_avg:
                lines.append(
                    f"| **{label_avg}** | **{len(grp)} Orang** | "
                    f"**{fmt_id(mean_safe([r['hr_acc']['mae_wakil'] for r in grp]), 2)}** | "
                    f"**{fmt_id(mean_safe([r['hr_acc']['mae_aktual'] for r in grp]), 2)}** | "
                    f"**{fmt_id(mean_safe([r['hr_acc']['bias_wakil'] for r in grp]), 2)}** | "
                    f"**{fmt_id(mean_safe([r['hr_acc']['pct_le_5'] for r in grp]), 1)}** |"
                )

        if lama or baru:
            emit_hr_group(lama, "Rata-rata Subjek Lama")
            emit_hr_group(baru, "Rata-rata Subjek Baru")
            emit_hr_group(other, None)
        else:
            emit_hr_group(rows, None)

        lines.append(
            f"| **Rata-rata Keseluruhan** | **{len(rows)} Orang** | "
            f"**{fmt_id(mean_safe([r['hr_acc']['mae_wakil'] for r in rows]), 2)}** | "
            f"**{fmt_id(mean_safe([r['hr_acc']['mae_aktual'] for r in rows]), 2)}** | "
            f"**{fmt_id(mean_safe([r['hr_acc']['bias_wakil'] for r in rows]), 2)}** | "
            f"**{fmt_id(mean_safe([r['hr_acc']['pct_le_5'] for r in rows]), 1)}** |"
        )

    # ---- TABEL 4.8 ----
    lines.append("\n### Tabel 4.8 Kinerja Klasifikasi Tugas vs Pemulihan Perangkat *Edge*\n")
    lines.append("| Kode Subjek | Kategori | $\\overline{\\text{IBI}}_{\\text{base}}$ (ms) | TP / FN (Tugas) | TN / FP (Pemulihan) | *Recall* Tugas | *Recall* Pemulihan | *Balanced Accuracy* (BA) |")
    lines.append("| :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |")

    def emit_cls_group(grp, label_avg):
        for r in grp:
            c = r["cls"]
            lines.append(
                f"| `{r['pid']}` | {r['kategori']} | {fmt_id(c['ibi_base_ms'], 1)} | "
                f"{c['tp']} / {c['fn']} | {c['tn']} / {c['fp']} | "
                f"{fmt_id(c['recall_tugas'], 3)} | {fmt_id(c['recall_pemulihan'], 3)} | {fmt_id(c['ba'], 3)} |"
            )
        if grp and label_avg:
            tp_s = sum(r["cls"]["tp"] for r in grp)
            fn_s = sum(r["cls"]["fn"] for r in grp)
            tn_s = sum(r["cls"]["tn"] for r in grp)
            fp_s = sum(r["cls"]["fp"] for r in grp)
            lines.append(
                f"| **{label_avg}** | **{len(grp)} Orang** | "
                f"**{fmt_id(mean_safe([r['cls']['ibi_base_ms'] for r in grp]), 1)}** | "
                f"**{tp_s} / {fn_s}** | **{tn_s} / {fp_s}** | "
                f"**{fmt_id(mean_safe([r['cls']['recall_tugas'] for r in grp]), 3)}** | "
                f"**{fmt_id(mean_safe([r['cls']['recall_pemulihan'] for r in grp]), 3)}** | "
                f"**{fmt_id(mean_safe([r['cls']['ba'] for r in grp]), 3)}** |"
            )

    if lama or baru:
        emit_cls_group(lama, "Rata-rata Subjek Lama")
        emit_cls_group(baru, "Rata-rata Subjek Baru")
        emit_cls_group(other, None)
    else:
        emit_cls_group(rows, None)

    tp_all = sum(r["cls"]["tp"] for r in rows)
    fn_all = sum(r["cls"]["fn"] for r in rows)
    tn_all = sum(r["cls"]["tn"] for r in rows)
    fp_all = sum(r["cls"]["fp"] for r in rows)
    lines.append(
        f"| **Total / Rata-rata** | **{len(rows)} Orang** | "
        f"**{fmt_id(mean_safe([r['cls']['ibi_base_ms'] for r in rows]), 1)}** | "
        f"**{tp_all} / {fn_all}** | **{tn_all} / {fp_all}** | "
        f"**{fmt_id(mean_safe([r['cls']['recall_tugas'] for r in rows]), 3)}** | "
        f"**{fmt_id(mean_safe([r['cls']['recall_pemulihan'] for r in rows]), 3)}** | "
        f"**{fmt_id(mean_safe([r['cls']['ba'] for r in rows]), 3)}** |"
    )

    return "\n".join(lines) + "\n"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--data-dir", default="data_live", help="Folder hasil rekam_uji_live.py (bawaan: data_live)")
    ap.add_argument("--seen", default="", help="Daftar PID subjek lama dipisah koma, misal: S01,S02,S03")
    ap.add_argument("--unseen", default="", help="Daftar PID subjek baru dipisah koma, misal: S04,S05,S06")
    ap.add_argument("--win-s", type=float, default=60.0, help="Panjang jendela klasifikasi LBL (detik, bawaan 60)")
    ap.add_argument("--lag-s", type=float, default=12.0, help="Geser pusat window HR wakil (detik, bawaan 12)")
    ap.add_argument("--plot", action="store_true", help="Buat grafik PNG Gambar 4.6 (memerlukan matplotlib)")
    args = ap.parse_args()

    if not os.path.isdir(args.data_dir):
        sys.exit(f"Folder tidak ditemukan: {args.data_dir}")

    seen_set = {x.strip() for x in args.seen.split(",") if x.strip()}
    unseen_set = {x.strip() for x in args.unseen.split(",") if x.strip()}

    pids = sorted(
        d for d in os.listdir(args.data_dir)
        if os.path.isdir(os.path.join(args.data_dir, d)) and not d.startswith(".")
    )
    if not pids:
        sys.exit(f"Tidak ada subfolder subjek di dalam {args.data_dir}")

    rows = []
    has_any_ecg = False

    for pid in pids:
        sub_dir = os.path.join(args.data_dir, pid)
        meta = load_meta(sub_dir, pid)
        blocks, sess_start, sess_end = load_blocks(sub_dir)
        st = parse_st_metrics(sub_dir)
        esp_hr = load_esp_hr(sub_dir)
        ecg_times, ecg_hrs = load_polar_rr_series(sub_dir)
        hr_acc = eval_hr_accuracy(esp_hr, ecg_times, ecg_hrs, sess_start, sess_end, lag_s=args.lag_s)
        cls = eval_classification(sub_dir, blocks, win_s=args.win_s)

        if hr_acc["has_ecg"]:
            has_any_ecg = True

        if pid in seen_set:
            kategori = "Subjek Lama"
        elif pid in unseen_set or (seen_set and pid not in seen_set):
            kategori = "Subjek Baru"
        else:
            kategori = "Subjek"

        rows.append({
            "pid": pid,
            "kategori": kategori,
            "varian": meta.get("varian", "—"),
            "st": st,
            "n_hr": len(esp_hr),
            "hr_acc": hr_acc,
            "cls": cls,
            "qc": status_qc(st, len(esp_hr), cls),
        })

        if args.plot:
            try:
                img = buat_plot_hr(args.data_dir, pid, esp_hr, ecg_times, ecg_hrs, blocks, sess_start)
                if img:
                    print(f"[PLOT] Disimpan: {img}")
            except ImportError:
                print("[PERINGATAN] matplotlib belum terpasang; jalankan 'pip install matplotlib' untuk --plot.")
                args.plot = False

    md = render_markdown(rows, has_any_ecg)
    print("\n" + md)

    out_md = os.path.join(args.data_dir, "ringkasan_bab4.md")
    with open(out_md, "w", encoding="utf-8") as fh:
        fh.write(md)
    print(f"[SELESAI] Ringkasan Markdown tersimpan di: {out_md}")

    # Info diagnostik jika baris ST ada namun format kolomnya berbeda
    for r in rows:
        if r["st"]["n_st"] > 0 and r["st"]["cpu_avg"] is None and r["st"]["rate_avg"] is None:
            print(f"[CATATAN] Format baris ST {r['pid']} tidak memakai key=value standar: {r['st']['sample_st']}")
            break


if __name__ == "__main__":
    main()
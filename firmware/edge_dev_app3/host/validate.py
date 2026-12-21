#!/usr/bin/env python3
"""Bandingkan HR track dari pipeline C (host/replay) dengan simulasi Python V2, lalu nilai dengan kriteria T1.

    cd ~/Skripsi/radar-h10-study && .venv/bin/python ~/Skripsi/esp-monitor/esp_src/edge-dev-app/host/validate.py \
        --csv-dir ~/Skripsi/esp-monitor/esp_src/edge-dev-app/host/build --suffix _d [--pid P01 ...] [--json out.json]

Acuan Python: results/realtime/Pxx.npz (tnow_v2, hr_v2, rp = R-peak ECG) dari rancangan_stres/scripts/uji_realtime_hr.py.
Ukuran (rata-rata per peserta, P01-P10):
  identik   % update dengan HR sama persis dengan Python V2 (selisih < 0,001 bpm)
  MAE wakil |HR - HR ECG di (tnow - 12 s)| (bpm), seperti uji_realtime_hr.evaluasi; ECG = sigcorr ecg_hr_at
  BA LOSO   regresi logistik 1 fitur ΔIBI, window 60 s (realtime_semua_algoritma.py), 10 lipatan
  BA ambang aturan device ΔIBI < -11,9 ms (model final, dilatih di semua P01-P10 dengan HR V2)
Kriteria T1 (SPESIFIKASI_REALTIME_ESP32.md §6): MAE wakil <= 3,8 bpm dan BA LOSO >= 0,56.
"""
import argparse
import json
import os
import sys

import numpy as np

ROOT = os.path.expanduser("~/Skripsi/radar-h10-study")
sys.path[:0] = [os.path.join(ROOT, "rancangan_stres", "scripts"), os.path.join(ROOT, "lib")]
import realtime_semua_algoritma as RT  # noqa: E402
from sigcorr.correlation import ecg_hr_at  # noqa: E402

AMBANG_MS = -11.909195193388285          # assets/realtime_semua_algoritma.json -> final -> V0 60 s Δ


def windows(blocks, t, hr, win=60.0):
    rows = []
    for name, b0, b1 in blocks:
        w = b0 + 10.0
        while w + win <= b1 + 1e-9:
            m = (t >= w) & (t < w + win) & np.isfinite(hr)
            if m.sum() >= 50:
                rows.append((name, float(np.mean(60000.0 / hr[m]))))
            w += 30.0
    base = np.mean([x for b, x in rows if b == "baseline"])
    return [(b, x - base) for b, x in rows if b in RT.PETA]


def evaluasi(series):
    """series: {pid: (blocks, t, hr, rp)} -> per orang: mae_wakil, ba_ambang, ba_loso"""
    X, y, g, out = [], [], [], {}
    for pid, (blocks, t, hr, rp) in series.items():
        ref = ecg_hr_at(t - 12.0, rp)
        ok = np.isfinite(ref) & np.isfinite(hr)
        rows = windows(blocks, t, hr)
        yy = np.array([RT.PETA[b] for b, _ in rows])
        dd = np.array([d for _, d in rows])
        out[pid] = dict(mae_wakil=float(np.mean(np.abs(hr[ok] - ref[ok]))),
                        ba_ambang=RT.ba(yy, (dd < AMBANG_MS).astype(int)))
        X += [[d] for d in dd]; y += list(yy); g += [pid] * len(yy)
    per = RT.loso_model(RT.MODEL["Regresi logistik"], np.array(X), np.array(y), np.array(g))
    for pid in out:
        out[pid]["ba_loso"] = per[pid]
    return out


def ringkas(r):
    v = list(r.values())
    f = lambda k: float(np.mean([x[k] for x in v]))
    return dict(mae_wakil=f("mae_wakil"), ba_loso=f("ba_loso"), ba_loso_n=sum(x["ba_loso"] > 0.5 for x in v),
                ba_ambang=f("ba_ambang"), ba_ambang_n=sum(x["ba_ambang"] > 0.5 for x in v))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--csv-dir", required=True)
    ap.add_argument("--suffix", default="_d")
    ap.add_argument("--pid", nargs="*", default=RT.PIDS)
    ap.add_argument("--json")
    a = ap.parse_args()
    py, cc, ident = {}, {}, {}
    for pid in a.pid:
        f = os.path.join(a.csv_dir, "%s%s.csv" % (pid, a.suffix))
        c = np.genfromtxt(f, delimiter=",", names=True)
        z = np.load(os.path.join(ROOT, "results", "realtime", pid + ".npz"))
        s = json.load(open(os.path.join(RT.C.CACHE, pid + ".json")))
        tp, hp = z["tnow_v2"], z["hr_v2"]
        n = min(len(tp), len(c))
        assert np.allclose(tp[:n], c["tnow"][:n], atol=1e-5), pid
        ok = np.isfinite(hp[:n]) & np.isfinite(c["hr"][:n])
        d = c["hr"][:n][ok] - hp[:n][ok]
        ident[pid] = (float(np.mean(np.abs(d) < 1e-3)), float(np.mean(np.abs(d))))
        py[pid] = (s["blocks"], tp, hp, z["rp"])
        cc[pid] = (s["blocks"], c["tnow"], c["hr"], z["rp"])
    rp_, rc_ = evaluasi(py), evaluasi(cc)
    for pid in cc:
        print("%s: identik %5.1f%%, |selisih HR| %.2f bpm | MAE wakil Py %.2f C %.2f | BA LOSO Py %.3f C %.3f | "
              "BA ambang Py %.3f C %.3f" % (pid, 100 * ident[pid][0], ident[pid][1], rp_[pid]["mae_wakil"],
                                            rc_[pid]["mae_wakil"], rp_[pid]["ba_loso"], rc_[pid]["ba_loso"],
                                            rp_[pid]["ba_ambang"], rc_[pid]["ba_ambang"]))
    sp, sc = ringkas(rp_), ringkas(rc_)
    idm = float(np.mean([v[0] for v in ident.values()]))
    t1 = sc["mae_wakil"] <= 3.8 and sc["ba_loso"] >= 0.56
    print("RATA %s: identik %.1f%% | MAE wakil Py %.2f C %.2f | BA LOSO Py %.3f (%d/10) C %.3f (%d/10) | "
          "BA ambang Py %.3f C %.3f (%d/10) | T1 %s" % (a.suffix, 100 * idm, sp["mae_wakil"], sc["mae_wakil"],
                                                        sp["ba_loso"], sp["ba_loso_n"], sc["ba_loso"], sc["ba_loso_n"],
                                                        sp["ba_ambang"], sc["ba_ambang"], sc["ba_ambang_n"],
                                                        "LOLOS" if t1 else "TIDAK LOLOS"))
    if a.json:
        json.dump(dict(varian=a.suffix, identik=idm, python=sp, c=sc, t1_lolos=t1,
                       per_orang={p: dict(identik=ident[p][0], python=rp_[p], c=rc_[p]) for p in cc}),
                  open(a.json, "w"), indent=1)


if __name__ == "__main__":
    main()

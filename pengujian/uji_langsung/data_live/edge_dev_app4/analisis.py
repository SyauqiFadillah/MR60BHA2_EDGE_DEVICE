"""Ringkasan rekaman edge_dev_app4 (hasil perintah d, disalin dari Serial Monitor).
Pemakaian: python3 analisis.py serial_monitor.txt
Baris boleh berawalan cap waktu Serial Monitor ("hh:mm:ss.mmm -> ").
Segmen: normal = layar digambar, diam = mode layar diam (dari baris MODE,DIAM); +-10 s di sekitar
perpindahan dan 30 s pertama dibuang. heap di ST sudah termasuk buffer rekaman (baris # rekam,buffer=...)."""
import statistics as S, sys

L = open(sys.argv[1], encoding='utf-8', errors='replace').read().splitlines()
st, prof, lat, lbl, mode, buf = [], [], [], [], [], 0
for l in L:
    x = l.split(' -> ', 1)[-1].strip()
    if x.startswith('ST,'):
        d = dict(kv.split('=') for kv in x[3:].split(','))
        st.append({k: float(v.rstrip('%')) for k, v in d.items()})
    elif x.startswith('PROF,') and st:
        v = [float(kv.split('=')[1]) for kv in x.split(',')[2:]]
        prof.append((st[-1]['t'], sum(v), v))
    elif x.startswith('LAT,'):
        lat.append([float(v) for v in x.split(',')[1:]])
    elif x.startswith('LBL,'):
        lbl.append([float(v) for v in x.split(',')[1:]])
    elif x.startswith('MODE,DIAM,') and x.split(',')[2] in '01':
        mode.append((float(x.split(',')[3]), int(x.split(',')[2])))
    elif x.startswith('# rekam,buffer='):
        buf = int(x.split('buffer=')[1].split(',')[0])
on = [t for t, m in mode if m == 1]; off = [t for t, m in mode if m == 0]
D0 = on[0] if on else 1e9; D1 = off[0] if off else 1e9
print(f'diam {D0}-{D1} s, buffer rekaman {buf} B')


def seg(t, lo=30):
    if abs(t - D0) < 10 or abs(t - D1) < 10: return None
    if D0 < t < D1: return 'diam'
    if t >= lo: return 'normal'


def summ(name, xs):
    if xs: print(f'  {name}: n={len(xs)} rata={S.mean(xs):.2f} sd={S.pstdev(xs):.2f} min={min(xs):.2f} '
                 f'maks={max(xs):.2f} med={S.median(xs):.2f}')


for g in ['normal', 'diam']:
    print('==', g)
    s = [r for r in st if r['dsp_upd_avg_ms'] > 0 and seg(r['t']) == g]
    for k in ['cpu', 'dsp', 'parse', 'ui', 'dsp_upd_avg_ms', 'dsp_upd_max_ms', 'pasang_s', 'hilang']:
        summ(k, [r[k] for r in s])
    p = [q for q in prof if seg(q[0]) == g]
    summ('Mcyc', [q[1] for q in p])
    for i, n in enumerate(['fase', 'hp', 'jantung', 'pca', 'spektrum', 'viterbi']): summ(n, [q[2][i] for q in p])
    la = [r for r in lat if seg(r[0]) == g]
    for i, n in enumerate(['antri', 'hr', 'kls_us', 'tunggu', 'gambar', 'total']):
        summ(n, [r[i + 1] for r in la if r[i + 1] >= 0])
s = [r for r in st if r['t'] > 5]
print('heap_bebas min', min(r['heap_bebas'] for r in s), '+buffer', min(r['heap_bebas'] for r in s) + buf,
      'heap_min', min(r['heap_min'] for r in s), '+buffer', min(r['heap_min'] for r in s) + buf)
print('stack min radar/dsp/ui', min(r['stack_radar'] for r in s), min(r['stack_dsp'] for r in s), min(r['stack_ui'] for r in s))
print('ckerr max', max(r['ckerr'] for r in st), 'qdrop max', max(r['qdrop'] for r in st))
t = [r[0] for r in lat]
gap = [b - a for a, b in zip(t, t[1:])]
print('durasi', st[-1]['t'], 's; pembaruan HR (LAT)', len(lat), '; selang > 0,75 s:', sum(1 for d in gap if d > 0.75))
print('keputusan', len(lbl), '; pertama', lbl[0][0] if lbl else None, 's; selang > 31 s:',
      sum(1 for a, b in zip(lbl, lbl[1:]) if b[0] - a[0] > 31))
for a, b in zip(lbl, lbl[1:]):
    if a[1] != b[1]: print(f'  label {int(a[1])}->{int(b[1])} pada {b[0]} s')

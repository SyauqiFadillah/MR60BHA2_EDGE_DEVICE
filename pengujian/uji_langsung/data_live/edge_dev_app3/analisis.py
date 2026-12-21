import re,statistics as S,sys
L=open(sys.argv[1],encoding='utf-8',errors='replace').read().splitlines()
st=[];prof=[];lat=[];hr=[]
for l in L:
    m=l.split(' -> ',1); 
    if len(m)<2: continue
    x=m[1]
    if x.startswith('ST,'):
        d=dict(kv.split('=') for kv in x[3:].split(','));st.append({k:float(v.rstrip('%')) for k,v in d.items()})
    elif x.startswith('PROF,'):
        v=[float(kv.split('=')[1]) for kv in x.split(',')[2:]];prof.append((st[-1]['t'],st[-1]['diam'],sum(v),v))
    elif x.startswith('LAT,'):
        lat.append([float(v) for v in x.split(',')[1:]])
    elif x.startswith('HR,'):
        hr.append([float(v) for v in x.split(',')[1:]])
D0,D1=707.5,1007.0
def seg(t,dm,lo=30):
    # normal: t>=lo, exclude +-10 s around transitions
    if abs(t-D0)<10 or abs(t-D1)<10: return None
    if D0<t<D1: return 'diam'
    if t>=lo: return 'normal'
def summ(name,xs):
    if not xs: return
    print(f"  {name}: n={len(xs)} rata={S.mean(xs):.2f} sd={S.pstdev(xs):.2f} min={min(xs):.2f} maks={max(xs):.2f} med={S.median(xs):.2f}")
for g in ['normal','diam']:
    print('==',g)
    s=[r for r in st if r['dsp_upd_avg_ms']>0 and seg(r['t'],r['diam'])==g]
    for k in ['cpu','dsp','parse','ui','dsp_upd_avg_ms','dsp_upd_max_ms','pasang_s','hilang']:
        summ(k,[r[k] for r in s])
    p=[q for q in prof if seg(q[0],q[1])==g]
    summ('Mcyc',[q[2] for q in p])
    for i,n in enumerate(['fase','hp','jantung','pca','spektrum','viterbi']): summ(n,[q[3][i] for q in p])
    la=[r for r in lat if seg(r[0],r[7] if len(r)>7 else 0)==g]
    for i,n in enumerate(['antri','hr','kls_us','tunggu','gambar','total']):
        summ(n,[r[i+1] for r in la if r[i+1]>=0])
print('heap_min',min(r['heap_min'] for r in st),'heap_bebas min',min(r['heap_bebas'] for r in st),'stack', min(r['stack_dsp'] for r in st),min(r['stack_ui'] for r in st),min(r['stack_radar'] for r in st))
print('ckerr max',max(r['ckerr'] for r in st),'qdrop',max(r['qdrop'] for r in st))
print('dur', st[-1]['t'], 'n HR',len(hr), 'nan', sum(1 for h in hr if h[1]!=h[1]))
# all-session latency incl. diam mode total
print('lat all n',len(lat))
# HR per phase
for a,b in [(0,540),(540,707),(707,1007),(1007,1220)]:
    v=[h[1] for h in hr if a<=h[0]<b and h[1]==h[1]]
    if v: print(f'HR {a}-{b}: {S.mean(v):.1f}')

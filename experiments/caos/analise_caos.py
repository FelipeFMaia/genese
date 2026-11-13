import csv, statistics as st, sys, collections, math
raw=list(csv.DictReader(open(sys.argv[1])))
out=sys.argv[2]
G=collections.OrderedDict()
for r in raw: G.setdefault((r['run'],r['group'],int(r['id'])),[]).append(r)
def pct(v,q):
    v=sorted(v); k=q*(len(v)-1); lo=int(math.floor(k)); hi=min(lo+1,len(v)-1); return v[lo]+(v[hi]-v[lo])*(k-lo)
def rank(v):
    o=sorted(range(len(v)),key=lambda i:v[i]); r=[0]*len(v)
    i=0
    while i<len(v):
        j=i
        while j+1<len(v) and v[o[j+1]]==v[o[i]]: j+=1
        for t in range(i,j+1): r[o[t]]=(i+j)/2
        i=j+1
    return r
def spearman(a,b):
    ra,rb=rank(a),rank(b); ma,mb=st.mean(ra),st.mean(rb)
    n=sum((x-ma)*(y-mb) for x,y in zip(ra,rb)); d=math.sqrt(sum((x-ma)**2 for x in ra)*sum((y-mb)**2 for y in rb))
    return n/d if d else float('nan')
rows=[]
for (run,grp,gid),rs in G.items():
    rs.sort(key=lambda r:int(r['k']))
    f=[float(r['fitness']) for r in rs]; m=st.mean(f); s=st.stdev(f)
    inval=sum(1 for r in rs if r['valid']=='0'); r0=rs[0]
    rows.append(dict(run=run,group=grp,id=gid,gpu_fitness=float(r0['gpu_fitness']),mean=m,std=s,cv=(s/m if m>0 else float('nan')),
        min=min(f),max=max(f),min_over_max=(min(f)/max(f) if max(f)>0 else float('nan')),exact=f[0],invalid=inval,
        voxels=int(r0['voxels']),muscles=int(r0['muscles']),rigid=int(r0['rigid']),feet=float(r0['feet']),airborne=float(r0['airborne']),
        straightness=float(r0['straightness']),tilted=float(r0['tilted']),rotation_deg=float(r0['rotation_deg']),
        notes=';'.join('%.4f'%x for x in f),reasons=';'.join(sorted({r['reason'] for r in rs if r['valid']=='0'}))))
cols=list(rows[0].keys())
with open(out,'w',newline='') as fo:
    w=csv.writer(fo); w.writerow(cols)
    for r in rows: w.writerow([('%.6f'%r[c] if isinstance(r[c],float) else r[c]) for c in cols])
def summ(name,rs):
    cv=[r['cv'] for r in rs if not math.isnan(r['cv'])]
    print('%-22s n=%2d  CV mediana %.3f  p75 %.3f  p90 %.3f  | CV>10%%: %.0f%% (%d)  CV>25%%: %.0f%% (%d) | min/max mediana %.2f | inválidas %d de %d'%(
        name,len(rs),pct(cv,.5),pct(cv,.75),pct(cv,.9),100*sum(c>.10 for c in cv)/len(cv),sum(c>.10 for c in cv),100*sum(c>.25 for c in cv)/len(cv),sum(c>.25 for c in cv),
        pct([r['min_over_max'] for r in rs if not math.isnan(r['min_over_max'])],.5),sum(r['invalid'] for r in rs),10*len(rs)))
summ('TODOS',rows)
summ('top5',[r for r in rows if r['group']=='top5']); summ('sorteados',[r for r in rows if r['group']=='sorteado'])
for run in dict.fromkeys(r['run'] for r in rows):
    summ(run,[r for r in rows if r['run']==run])
    summ('  top5',[r for r in rows if r['run']==run and r['group']=='top5']); summ('  sorteado',[r for r in rows if r['run']==run and r['group']=='sorteado'])
print('\nCorrelação de Spearman entre o CV e a métrica (exata, k=0), n=%d:'%len(rows))
cvs=[r['cv'] if not math.isnan(r['cv']) else 0 for r in rows]
for c in ['voxels','muscles','rigid','feet','airborne','straightness','tilted','rotation_deg','exact','gpu_fitness']:
    print('  %-14s rho = %+.2f'%(c,spearman(cvs,[r[c] for r in rows])))
print('\nCV médio por terço (ordenado pela métrica):')
for c in ['voxels','feet','airborne','exact']:
    o=sorted(rows,key=lambda r:r[c]); n=len(o)//3
    for nm,seg in (('baixo',o[:n]),('meio',o[n:2*n]),('alto',o[2*n:])):
        cv=[r['cv'] for r in seg if not math.isnan(r['cv'])]
        print('  %-9s %-5s [%.2f..%.2f]  CV mediana %.3f  CV>10%%: %.0f%%'%(c,nm,seg[0][c],seg[-1][c],pct(cv,.5),100*sum(x>.1 for x in cv)/len(cv)))
print('\nGenomas com perturbação inválida:',[(r['run'],r['id'],r['invalid'],r['reasons']) for r in rows if r['invalid']])
print('Exata (k=0) inválida:',sum(1 for rs in G.values() if rs[0]['valid']=='0'))
print('Razão exata/nota gravada (GPU): mediana %.2f'%pct([r['exact']/r['gpu_fitness'] for r in rows if r['gpu_fitness']>0],.5))

# =============================================================================
# e2_sd.py — SD (silhuetas distintas) do E2-AFPO: as comparações primárias P1 e P2
# -----------------------------------------------------------------------------
#   python3 analysis/e2_sd.py        (lê runs/E2_<braço>_s<semente>/{log,lineage}.csv; nenhuma simulação)
#
# Para cada rodada do E2 (braços atual, puro, corrigido e limiar; sementes 6 a 11), calcula a SD: a média, nas
# gerações da janela de 6.500 a 12.999 avaliações, do número de silhuetas distintas entre os "bons" (nota ≥ 50% da
# melhor da geração). Depois compara os braços como na régua pré-registrada (docs/AUDITORIA_E2_2026-11-12.md §5):
#   P1 = puro × atual   e   P2 = limiar × corrigido,
# com Mann-Whitney exato bilateral (6 × 6), delta de Cliff e Hodges-Lehmann com IC de 95% por bootstrap.
# Resultados e interpretação: docs/RELATORIO_E2_2026-11-20.md §3. A versão reutilizável da estatística está
# em analysis/estat_comum.py. O caminho de `runs/` (R) é o da máquina onde as rodadas foram feitas.
# =============================================================================
import csv, sys, itertools, random
from statistics import median
from collections import defaultdict
R='/home/felipe/faculdade/periodo6/sistemasEvolutivosAplicadosARobotica/runs/'
# SD (silhuetas distintas entre os bons) de uma rodada: média, sobre as gerações da janela de 6.500 a 12.999
# avaliações, do nº de silhuetas distintas entre os indivíduos com nota ≥ 50% da melhor da geração.
def sd(run):
    ev={}
    for r in csv.DictReader(open(R+run+'/log.csv')): ev[int(r['generation'])]=int(r['evaluations'])
    gB=min(g for g,e in ev.items() if e>=12999)
    win=[g for g,e in ev.items() if 6500<=e<=12999 and g<=gB]
    by=defaultdict(list)
    for r in csv.DictReader(open(R+run+'/lineage.csv')):
        g=int(r['generation'])
        if g in win: by[g].append((float(r['fitness']),r['silhouette_hash']))
    vals=[]
    for g in win:
        b=max(f for f,_ in by[g]); vals.append(len({h for f,h in by[g] if f>=0.5*b}))
    return sum(vals)/len(vals), gB, len(win)
arms=['atual','puro','corr','lim']; res={}
for a in arms:
    res[a]=[]
    for s in range(6,12):
        v,gB,n=sd(f'E2_{a}_s{s}'); res[a].append(v)
    print(a,' '.join(f'{v:5.2f}' for v in res[a]), f' mediana {sorted(res[a])[2]/2+sorted(res[a])[3]/2:.2f}')
# Estatística U de Mann-Whitney (empates valem 1/2).
def U(x,y): return sum((a>b)+0.5*(a==b) for a in x for b in y)
# Valor-p exato bilateral do Mann-Whitney, enumerando todas as divisões dos dados em dois grupos.
def p_exact(x,y):
    allv=x+y; n=len(x); u0=U(x,y); d0=abs(u0-n*len(y)/2); c=t=0
    for comb in itertools.combinations(range(len(allv)),n):
        xs=[allv[i] for i in comb]; ys=[allv[i] for i in range(len(allv)) if i not in comb]
        t+=1; c+= abs(U(xs,ys)-n*len(y)/2)>=d0-1e-12
    return c/t
def hl(x,y): return median([i-j for i in x for j in y])   # Hodges-Lehmann: mediana de todas as diferenças x_i - y_j
# IC de 95% do Hodges-Lehmann por bootstrap percentil (B reamostragens, semente fixa: reprodutível).
def hl_ic(x,y,B=10000,seed=20261119):
    # IC de 95% por bootstrap percentil: reamostra cada grupo com reposição (B vezes, semente fixa) e recalcula o HL.
    rng=random.Random(seed); v=[]
    for _ in range(B):
        xs=[rng.choice(x) for _ in x]; ys=[rng.choice(y) for _ in y]; v.append(hl(xs,ys))
    v.sort(); return v[int(0.025*B)], v[int(0.975*B)-1]
for name,a,b in [('P1 puro×atual','puro','atual'),('P2 lim×corr','lim','corr')]:
    x,y=res[a],res[b]; u=U(x,y); cl=(sum(i>j for i in x for j in y)-sum(i<j for i in x for j in y))/36
    print(name,'U=',min(u,36-u),'p=',round(p_exact(x,y),4),'cliff=',round(cl,2))
    lo,hi=hl_ic(x,y); print('   Hodges-Lehmann (x - y)=%+.2f  IC95%% bootstrap [%.2f; %.2f] (10000 reamostragens, semente fixa)'%(hl(x,y),lo,hi))

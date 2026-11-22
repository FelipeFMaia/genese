#!/usr/bin/env python3
# =============================================================================
# e2_fantasmas.py — Com que frequência a nota da GPU (float) discorda muito da CPU?
# -----------------------------------------------------------------------------
# Achado A1 (docs/AUDITORIA_CAMPANHA_LONGA_2026-11-19.md): "campeões-fantasma", que andam
# muito na GPU e pouco na CPU. Duas fontes, só leitura de CSV (nada é resimulado):
#   (1) confirmacao_cpu.csv: os campeões de cada geração (viés de seleção: são os que a
#       GPU mais superestima);
#   (2) s2_k10.csv (genese-reeval): a população INTEIRA mais próxima de g_B, com a nota
#       registrada (GPU) e as 10 notas da CPU; "estável" = CV das 10 notas < 5%.
# Definição de fantasma: nota da GPU >= 10 m e CPU < 50% da GPU (ou inválido na CPU).
# Uso: python3 analysis/e2_fantasmas.py
# =============================================================================
import csv, glob, os
from statistics import mean, pstdev

R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'runs') + '/'

print('=== (1) campeões distintos (confirmacao_cpu.csv) ===')
tot = {}
for f in sorted(glob.glob(R + 'E2_*_s*/confirmacao_cpu.csv')):
    arm = f.split('/')[-2].split('_')[1]
    for r in csv.DictReader(open(f)):
        if r['origem'] != 'campeao': continue
        g, c = float(r['nota_gpu']), float(r['nota_cpu']); n = int(r['ger_fim']) - int(r['ger_inicio']) + 1
        t = tot.setdefault(arm, [0, 0, 0, 0]); t[0] += 1; t[2] += n
        if g >= 10 and (c < 0.5 * g or r['valido_cpu'] == '0'): t[1] += 1; t[3] += n
for arm, t in tot.items(): print(f'{arm:6s} campeões {t[0]:4d}, fantasmas {t[1]:3d} ({100*t[1]/t[0]:.1f}%); gerações-campeã {t[2]:5d}, em fantasma {t[3]:4d} ({100*t[3]/t[2]:.1f}%)')

print('\n=== (2) população inteira perto de g_B (s2_k10.csv) ===')
tot = {}
for f in sorted(glob.glob(R + 'E2_*_s*/s2_k10.csv')):
    rows = list(csv.DictReader(open(f)))
    arm = f.split('/')[-2].split('_')[1]
    K = len([k for k in rows[0] if k.startswith('n') and k[1:].isdigit()]) if rows else 0
    for r in rows:
        g = float(r['nota_registrada']); ns = [float(r['n%d' % k]) for k in range(K)]; m = mean(ns)
        cv = pstdev(ns) / m if m > 0 else 9.0
        t = tot.setdefault(arm, dict(n=0, hi=0, gh=0, gh_st=0, ratio=[]))
        t['n'] += 1
        if g >= 10:
            t['hi'] += 1
            if m < 0.5 * g:
                t['gh'] += 1
                if cv < 0.05: t['gh_st'] += 1
for arm, t in tot.items():
    print(f"{arm:6s} indivíduos {t['n']:4d}; com GPU >= 10 m: {t['hi']:4d}; fantasmas (média CPU < 50% da GPU): {t['gh']:3d}; estáveis (CV < 5%): {t['gh_st']:3d}")
if not tot: print('(ainda sem s2_k10.csv)')

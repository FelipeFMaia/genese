#!/usr/bin/env python3
# =============================================================================
# e0_variancia.py — E-0 da auditoria (docs/AUDITORIA_TERRENO_2026-11-23.md, E3-1): quanto da nota vem do CORPO e quanto da PISTA?
# -----------------------------------------------------------------------------
# Entrada: <prefixo>_banco.csv do `genese-trackcal --phase bank` (cada corpo × cada pista do banco de teste, CPU double, uma
# observação por célula). Modelo de dois fatores sem repetição: nota_ij = μ + corpo_i + pista_j + resíduo_ij (o resíduo inclui a
# interação corpo × pista e o caos). Componentes de variância pelos quadrados médios esperados:
#     σ²_corpo = (QM_corpo − QM_res) / T,    σ²_pista = (QM_pista − QM_res) / B,    σ²_res = QM_res   (B corpos, T pistas)
# (negativos viram 0). Regra declarada pela auditoria: se σ²_pista ≥ 25% de σ²_corpo a normalização por geração é OBRIGATÓRIA;
# se < 5%, opcional. Calcula também (i) a mesma decomposição com a nota substituída pelo PERCENTIL de cada corpo dentro de cada
# pista (a normalização da evolução), em que o efeito de pista some por construção, e (ii) o IC 95% por bootstrap sobre os corpos
# da razão σ²_pista / σ²_corpo (2.000 reamostragens).
# Uso: python3 analysis/e0_variancia.py [prefixo=runs/trackcal/v2b/e0]
# =============================================================================
import csv, random, sys
from collections import defaultdict
from statistics import mean

PREFIXO = sys.argv[1] if len(sys.argv) > 1 else 'runs/trackcal/v2b/e0'
rows = list(csv.DictReader(open(PREFIXO + '_banco.csv')))
corpos = sorted({r['corpo'] for r in rows})
pistas = sorted({int(r['pista']) for r in rows})
nota = {(r['corpo'], int(r['pista'])): float(r['nota']) for r in rows}
corpos = [c for c in corpos if all((c, j) in nota for j in pistas)]


def componentes(matriz):
    """matriz[i][j] (corpo i, pista j) -> (σ²_corpo, σ²_pista, σ²_res)."""
    B, T = len(matriz), len(matriz[0])
    g = mean(x for l in matriz for x in l)
    mc = [mean(l) for l in matriz]
    mp = [mean(matriz[i][j] for i in range(B)) for j in range(T)]
    qm_c = T * sum((m - g) ** 2 for m in mc) / (B - 1)
    qm_p = B * sum((m - g) ** 2 for m in mp) / (T - 1)
    qm_r = sum((matriz[i][j] - mc[i] - mp[j] + g) ** 2 for i in range(B) for j in range(T)) / ((B - 1) * (T - 1))
    return max(0.0, (qm_c - qm_r) / T), max(0.0, (qm_p - qm_r) / B), qm_r


def percentis(matriz):
    """Percentil de meio-empate de cada corpo dentro de cada pista (como a evolução)."""
    B, T = len(matriz), len(matriz[0])
    out = [[0.0] * T for _ in range(B)]
    for j in range(T):
        col = [matriz[i][j] for i in range(B)]
        for i in range(B):
            L = sum(1 for x in col if x < col[i]); E = sum(1 for x in col if x == col[i])
            out[i][j] = (L + 0.5 * E) / B
    return out


M = [[nota[(c, j)] for j in pistas] for c in corpos]
print(f'{len(corpos)} corpos × {len(pistas)} pistas = {len(corpos) * len(pistas)} simulações; notas em m (inválida = 0)')
print('média por corpo:', ' '.join(f'{c[:14]}={mean(l):.1f}' for c, l in zip(corpos, M)))
print('média por pista:', ' '.join(f'{mean(M[i][j] for i in range(len(corpos))):.1f}' for j in range(len(pistas))))
sc, sp, sr = componentes(M)
tot = sc + sp + sr
print(f'\nNOTA BRUTA:  σ²_corpo {sc:.2f} ({100 * sc / tot:.0f}%)  σ²_pista {sp:.2f} ({100 * sp / tot:.0f}%)  σ²_res {sr:.2f} ({100 * sr / tot:.0f}%)')
razao = sp / sc if sc > 0 else float('inf')
rng = random.Random(7)
bs = []
for _ in range(2000):
    am = [M[rng.randrange(len(M))] for _ in M]
    a, b, _ = componentes(am)
    bs.append(b / a if a > 0 else float('inf'))
bs.sort()
print(f'razão σ²_pista / σ²_corpo = {razao:.2f}  (IC95% por bootstrap sobre os corpos: {bs[50]:.2f} a {bs[1949]:.2f})')
veredito = 'OBRIGATÓRIA (≥ 25%)' if razao >= 0.25 else ('opcional (< 5%)' if razao < 0.05 else 'recomendada (entre 5% e 25%)')
print('normalização por geração:', veredito)
sc2, sp2, sr2 = componentes(percentis(M))
t2 = sc2 + sp2 + sr2
print(f'PERCENTIL POR PISTA: σ²_corpo {sc2:.4f} ({100 * sc2 / t2:.0f}%)  σ²_pista {sp2:.4f} ({100 * sp2 / t2:.0f}%)  σ²_res {sr2:.4f} ({100 * sr2 / t2:.0f}%)  (o efeito de pista some por construção)')
inv = sum(1 for r in rows if r['valido'] != '1')
print(f'simulações inválidas: {inv} de {len(rows)} ({100 * inv / len(rows):.1f}%)')

#!/usr/bin/env python3
# =============================================================================
# trackcal_corpos2.py — Corpos da RECALIBRAÇÃO dos obstáculos (docs/AUDITORIA_TERRENO_2026-11-23.md, §5)
# -----------------------------------------------------------------------------
# Regra (fixada antes de ver as curvas): os 8 campeões do E2 de antes (experiments/trackcal_corpos.txt, lagarta e
# quadrúpede só nos gráficos) + os 3 MELHORES de silhuetas distintas (maior nota média acumulada, válidos) da
# população final de cada uma de 4 rodadas do RE_lim (s12 a s15) = 12 corpos + o melhor de cada uma de 2 rodadas
# do SH_f8 (s12 e s13; corpos arredondados, com queda radial gravada no genoma). Total: 22 campeões + 2 à mão.
# Saída: experiments/trackcal_corpos2.txt (formato "rótulo|população.jsonl|id", lido pelo genese-trackcal).
# Uso: python3 analysis/trackcal_corpos2.py
# =============================================================================
import csv, json, os

RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')


def melhores(rodada, n):
    """Os n melhores (por `fitness` do arquivo) de silhuetas distintas da população final da rodada."""
    sil = {}
    for r in csv.DictReader(open(os.path.join(RAIZ, 'runs', rodada, 'lineage.csv'))):
        sil[int(r['id'])] = r['silhouette_hash']  # a última linha de cada id vence (mesma silhueta sempre)
    pop = []
    for linha in open(os.path.join(RAIZ, 'runs', rodada, 'population.jsonl')):
        i = linha.index('"genome":')
        d = json.loads(linha[:i] + '"genome":null}')
        if d['valid'] == 1: pop.append((d['fitness'], d['id']))
    pop.sort(reverse=True)
    usados, saida = set(), []
    for fit, id_ in pop:
        s = sil.get(id_)
        if s in usados: continue
        usados.add(s); saida.append((fit, id_))
        if len(saida) == n: break
    return saida


saida = [l.rstrip('\n') for l in open(os.path.join(RAIZ, 'experiments', 'trackcal_corpos.txt'))]
for rodada, n in [(f'RE_lim_s{s}', 3) for s in range(12, 16)] + [('SH_f8_s12', 1), ('SH_f8_s13', 1)]:
    for fit, id_ in melhores(rodada, n):
        saida.append(f'{rodada}_id{id_}|runs/{rodada}/population.jsonl|{id_}')
        print(f'{rodada} id {id_} nota {fit:.2f}')
open(os.path.join(RAIZ, 'experiments', 'trackcal_corpos2.txt'), 'w').write('\n'.join(saida) + '\n')
print(len(saida) - 2, 'campeões')

#!/usr/bin/env python3
# =============================================================================
# trackcal_corpos.py — Escolhe os corpos da calibração dos obstáculos (docs/PLANO_TERRENO_2026-11-22.md, etapa 1)
# -----------------------------------------------------------------------------
# Regra (fixada antes de ver as curvas): lagarta e quadrúpede feitos à mão + 8 campeões da planície do E2:
# de cada braço (atual, puro, corr, lim), os 2 de MAIOR média S2-f entre os ESTÁVEIS (CV < 5%, nenhuma
# avaliação inválida), de rodadas DIFERENTES e silhuetas diferentes. Estáveis porque a calibração mede
# habilidade, e a instabilidade já entra pelas K perturbações de frequência.
# Saída: experiments/trackcal_corpos.txt (formato "rótulo|população.jsonl|id", lido pelo genese-trackcal).
# Uso: python3 analysis/trackcal_corpos.py
# =============================================================================
import csv, os

RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
saida = ['# Corpos da calibração dos obstáculos (analysis/trackcal_corpos.py). rótulo|população|id', 'lagarta', 'quadrupede']
for arm in ['atual', 'puro', 'corr', 'lim']:
    cand = []
    for s in range(6, 12):
        rodada = f'E2_{arm}_s{s}'
        f = os.path.join(RAIZ, 'runs', rodada, 's2f_k10.csv')
        for r in csv.DictReader(open(f)):
            if float(r['cv']) < 0.05 and float(r['frac_invalidos']) == 0.0:
                cand.append((float(r['media']), rodada, int(r['id']), int(r['ger_pop']), r['silhueta']))
    cand.sort(reverse=True)
    usados_rod, usados_sil, n = set(), set(), 0
    for media, rodada, id_, ger, sil in cand:
        if rodada in usados_rod or sil in usados_sil: continue
        pop = f'runs/{rodada}/population.jsonl' if ger == 499 else f'runs/{rodada}/population_g{ger:03d}.jsonl'
        assert os.path.exists(os.path.join(RAIZ, pop)), pop
        saida.append(f'{rodada}_id{id_}|{pop}|{id_}')
        usados_rod.add(rodada); usados_sil.add(sil); n += 1
        print(f'{arm:6s} {rodada} id {id_} média S2-f {media:.2f}')
        if n == 2: break
open(os.path.join(RAIZ, 'experiments', 'trackcal_corpos.txt'), 'w').write('\n'.join(saida) + '\n')

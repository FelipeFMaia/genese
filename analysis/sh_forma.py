#!/usr/bin/env python3
# =============================================================================
# sh_forma.py — Régua do experimento de forma SH_f8 (DIARIO, 22/11, "escrita ANTES de lançar").
# -----------------------------------------------------------------------------
# Braço SH_f8_s12..17 (LG_lim + --falloff 8, queda radial gravada no genoma) × controle LG_lim_s12..17,
# corte em B = 12.999 avaliações, janela de 6.500 a 12.999.
#   VERIFICAÇÃO DO TRATAMENTO: entre os bons (nota ≥ 50% da melhor) dos snapshots da janela, (i) fração
#     dos voxels na casca externa da grade e (ii) fração dos corpos que encostam nas DUAS paredes de algum
#     eixo. Tem de dar SH_f8 < controle. Casca medida nas coordenadas da CPPN (antes da descida ao chão;
#     ver analysis/forma_ocupacao.cpp); a casca depois da descida vai como sensibilidade.
#   PRIMÁRIA: ramificação (1 − V ÷ V_casco) dos 5 melhores corpos de silhuetas distintas até g_B, protocolo
#     S3 em dois estágios (s3_k1.csv → s3_f_k10.csv: as 15 melhores pela CPU K = 1, depois K = 10 por
#     frequência); os 5 de maior média K = 10. Mann-Whitney exato bilateral, α = 0,05, HL com IC 95%.
#   SECUNDÁRIAS: famílias r = 50 (janela B); SD; pés (CPU) dos 5 melhores; distância S2-f no B (D_B).
#     O D_B do SH_f8 vem do s2f_B_k10.csv (rodado em 25/11); sem ele, o script avisa e mostra só os
#     substitutos rotulados (o maior K = 10 do S3 e a maior nota da GPU da população g_B).
#   PROTOCOLO SUBJETIVO: lista dos 60 corpos (5 melhores × 12 rodadas) para os retratos.
# Uso: python3 analysis/sh_forma.py --occ DIR   (DIR com os occ_<rodada>.csv do forma_ocupacao.cpp)
# =============================================================================
import csv, os, sys
from statistics import mean, median
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from estat_comum import *

OCC = sys.argv[sys.argv.index('--occ') + 1]
N = 10
BR = {'SH': 'SH_f8', 'LG': 'LG_lim'}


# Verificação do tratamento da queda radial: nos "bons" de cada snapshot, a fração dos voxels na casca, antes e depois da
# queda, e a fração dos corpos que encostam nas paredes da grade.
def tratamento(run):
    oc = ler_ocupacao(os.path.join(OCC, f'occ_{run}.csv'))
    cp, cq, pa, cx = [], [], [], []
    for g in [g for g in janela(run) if g % 10 == 0]:
        b = bons([v for k, v in oc.items() if k[0] == g])
        cp.append(mean(d['casca_pre'] for d in b)); cq.append(mean(d['casca_pos'] for d in b))
        pa.append(mean(1.0 if max(d['ext']) == N else 0.0 for d in b))
        cx.append(mean(1.0 if min(d['ext']) == N else 0.0 for d in b))  # caixa cheia nos 3 eixos
    return mean(cp), mean(cq), mean(pa), mean(cx)


# Os 5 melhores de silhuetas distintas (maior média S2-f por silhueta) de uma rodada.
def top5(run):
    rs = ler_reeval(run, 's3_f_k10.csv')
    mel = {}
    for r in rs:
        if r['silhueta'] not in mel or num(r, 'media') > num(mel[r['silhueta']], 'media'): mel[r['silhueta']] = r
    return sorted(mel.values(), key=lambda r: (-num(r, 'media'), int(r['id'])))[:5]


# SD: nº médio de silhuetas distintas entre os bons, nas gerações da janela (a mesma conta de e2_sd.py).
def sd(run):
    win = set(janela(run)); by = {}
    for r in csv.DictReader(open(os.path.join(RUNS, run, 'lineage.csv'))):
        g = int(r['generation'])
        if g in win: by.setdefault(g, []).append((float(r['fitness']), r['silhouette_hash']))
    return mean(len({h for f, h in v if f >= 0.5 * max(x for x, _ in v)}) for v in by.values())


# Nº médio de famílias de forma (Hamming ≤ rr) entre os bons, nos snapshots da janela.
def fam(run, rr):
    oc = ler_ocupacao(os.path.join(OCC, f'occ_{run}.csv'))
    return mean(familias([d['occ'] for d in bons([v for k, v in oc.items() if k[0] == g])], rr)
                for g in janela(run) if g % 10 == 0)


def linha(nome, x, y, c=3):
    print(f'  {nome}\n     SH: ' + ' '.join(f'{v:7.3f}' for v in x) + '\n     LG: ' + ' '.join(f'{v:7.3f}' for v in y))
    print('     ' + comparar(x, y, nome + ' (SH − LG)', c)['texto'])


# Aplica a régua do experimento de forma SH_f8 (DIARIO, 22/11) e imprime as comparações SH × LG.
def main():
    print('=== Experimento de forma SH_f8 (régua de 22/11) ===\n')
    print('Verificação do tratamento (bons dos snapshots da janela; média por rodada):')
    T = {b: [tratamento(f'{r}_s{s}') for s in SEMENTES] for b, r in BR.items()}
    for i, nome in enumerate(['casca (coordenadas da CPPN, antes da descida)', 'casca (depois da descida; sensibilidade)',
                              'fração que encosta nas 2 paredes de algum eixo', 'fração que enche a caixa nos 3 eixos (descritiva)']):
        linha(nome, [t[i] for t in T['SH']], [t[i] for t in T['LG']])
    print('\nPRIMÁRIA: ramificação dos 5 melhores (S3 dois estágios, até g_B):')
    tops = {b: {s: top5(f'{r}_s{s}') for s in SEMENTES} for b, r in BR.items()}
    for col, nome in [('ramificacao', 'ramificação (PRIMÁRIA)'), ('pes_cpu', 'pés no chão, CPU (SECUNDÁRIA)'),
                      ('media', 'média K = 10 dos 5 (descritiva)'), ('altura_comprimento', 'altura ÷ comprimento (descritiva)'),
                      ('voxels', 'voxels (descritiva)')]:
        linha(nome, [mean(num(r, col) for r in tops['SH'][s]) for s in SEMENTES],
              [mean(num(r, col) for r in tops['LG'][s]) for s in SEMENTES])
    print('\nSECUNDÁRIAS de diversidade (janela B):')
    linha('SD', [sd(f'SH_f8_s{s}') for s in SEMENTES], [sd(f'LG_lim_s{s}') for s in SEMENTES], 2)
    for rr in (50, 10):
        linha(f'famílias r = {rr}' + (' (SECUNDÁRIA)' if rr == 50 else ' (exploratória)'),
              [fam(f'SH_f8_s{s}', rr) for s in SEMENTES], [fam(f'LG_lim_s{s}', rr) for s in SEMENTES], 2)
    print('\nSECUNDÁRIA distância S2-f no B (D_B):')
    falta = [s for s in SEMENTES if ler_reeval(f'SH_f8_s{s}', 's2f_B_k10.csv') is None]
    if falta:
        print('  FALTA s2f_B_k10.csv no SH_f8 (sementes %s). Comando (1.500 simulações):' % falta)
        print('  nice -n 19 runs/bin_reeval/genese-reeval-f runs/SH_f8_s{12..17} --k 10 --perturb freq --out s2f_B_k10.csv --threads 2')
    lg_db = [max(num(r, 'media') for r in ler_reeval(f'LG_lim_s{s}', 's2f_B_k10.csv')) for s in SEMENTES]
    if falta:
        print('  LG_lim D_B (S2-f, régua): ' + ' '.join(f'{v:6.2f}' for v in lg_db))
    else:
        sh_db = [max(num(r, 'media') for r in ler_reeval(f'SH_f8_s{s}', 's2f_B_k10.csv')) for s in SEMENTES]
        linha('D_B = maior média S2-f da população ≤ g_B (SECUNDÁRIA)', sh_db, lg_db, 2)
        linha('mediana das 25 médias S2-f (exploratória)',
              [median(num(r, 'media') for r in ler_reeval(f'SH_f8_s{s}', 's2f_B_k10.csv')) for s in SEMENTES],
              [median(num(r, 'media') for r in ler_reeval(f'LG_lim_s{s}', 's2f_B_k10.csv')) for s in SEMENTES], 2)
    print('  SUBSTITUTO 1 (não é a régua): maior média K = 10 do S3 (15 melhores silhuetas até g_B):')
    linha('maior K = 10 do S3', [max(num(r, 'media') for r in ler_reeval(f'SH_f8_s{s}', 's3_f_k10.csv')) for s in SEMENTES],
          [max(num(r, 'media') for r in ler_reeval(f'LG_lim_s{s}', 's3_f_k10.csv')) for s in SEMENTES], 2)
    print('  SUBSTITUTO 2 (não é a régua): maior nota do algoritmo (GPU) na população usada pela S2-f (g ≤ g_B):')
    sub2 = {}
    for b, r in BR.items():
        sub2[b] = []
        for s in SEMENTES:
            run = f'{r}_s{s}'; gB = g_de(run)
            g = max(int(f[12:-6]) for f in os.listdir(os.path.join(RUNS, run)) if f.startswith('population_g') and int(f[12:-6]) <= gB)
            sub2[b].append(max(d['fitness'] for d in populacao(run, g)))
    linha('maior nota GPU da população g_B', sub2['SH'], sub2['LG'], 2)
    print('\nPROTOCOLO SUBJETIVO: os 60 corpos (5 melhores de cada rodada pela média K = 10 do S3 estágio 2):')
    print('rodada,id,ger_pop,media_k10,cv,silhueta,voxels,ramificacao,pes_cpu')
    for b, r in BR.items():
        for s in SEMENTES:
            for x in tops[b][s]:
                print(f"{r}_s{s},{x['id']},{x['ger_pop']},{num(x, 'media'):.3f},{num(x, 'cv'):.4f},{x['silhueta']},{x['voxels']},{num(x, 'ramificacao'):.4f},{num(x, 'pes_cpu'):.3f}")


if __name__ == '__main__':
    main()

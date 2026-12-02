#!/usr/bin/env python3
# =============================================================================
# re_validacao.py — Régua da validação RE (docs/AUDITORIA_VALIDACAO_RE_2026-11-22.md §1; DIARIO 22/11).
# -----------------------------------------------------------------------------
# Braço RE_lim_s12..17 (--reeval-survivors --robust-perturb freq) × controle LG_lim_s12..17, corte em
# B = 12.999 avaliações (reavaliações CONTADAS). Medida base: S2-f (K = 10, frequência) da população
# salva mais próxima de g_B (≤ g_B), arquivo s2f_B_k10.csv de cada rodada.
#
# ATENÇÃO (verificado nos dados): no RE, a coluna `nota_registrada` do s2f_B_k10.csv é o campo
# `distance` da população, que é a 1ª avaliação (exata), e NÃO a nota de seleção. A régua define
# "nota do algoritmo" = coluna `fitness` da população salva (no RE, a média acumulada). Por isso a nota
# do algoritmo é lida da população, juntando pelo id.
#
# PRIMÁRIA: inflação dos 5 melhores pela nota do algoritmo = média de (nota do algoritmo − média S2-f).
# SECUNDÁRIAS: S1 fração dos 5 melhores com CV > 10%; S2 D_B (maior média S2-f); S3 SD (filtro com a
#   nota do algoritmo; sensibilidade com first_fitness no RE) e famílias r = 10 e 50; S4 mediana das 25
#   inflações. DESCRITIVAS: mean_neval, fração de reavaliações, gerações com o 1º ≥ 1,5 × CPU,
#   recordes aceitos/rejeitados, genocídios.
# Famílias precisam da ocupação: rode antes o analysis/forma_ocupacao.cpp (ver o cabeçalho dele) e passe
# o diretório dos CSVs com --occ DIR (arquivos occ_<rodada>.csv).
# Uso: python3 analysis/re_validacao.py --occ DIR
# =============================================================================
import csv, os, sys, json
from statistics import mean, median
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from estat_comum import *

OCC = sys.argv[sys.argv.index('--occ') + 1] if '--occ' in sys.argv else None
BRACOS = {'RE': 'RE_lim', 'LG': 'LG_lim'}


def ger_pop_B(run):
    """A população salva mais próxima de g_B, com geração ≤ g_B (a regra do genese-reeval near-gb)."""
    gB = g_de(run)
    gs = [int(f[12:-6]) for f in os.listdir(os.path.join(RUNS, run)) if f.startswith('population_g')]
    return max(g for g in gs if g <= gB), gB


# Junta, por indivíduo da população g_B, a nota do algoritmo, a primeira nota, o nº de avaliações e a nota
# confirmada na CPU (S2-f); confere que os ids dos dois arquivos coincidem.
def por_rodada(run):
    gpop, gB = ger_pop_B(run)
    pop = {d['id']: d for d in populacao(run, gpop)}
    s2f = {int(r['id']): r for r in ler_reeval(run, 's2f_B_k10.csv')}
    assert set(s2f) == set(pop), f'{run}: ids do s2f_B_k10.csv ≠ população g{gpop}'
    ind = []
    for i, d in pop.items():
        r = s2f[i]
        ind.append({'id': i, 'alg': d['fitness'], 'dist': d['distance'], 'first': d.get('first', d['distance']),
                    'nEval': d.get('nEval', 1), 'media': num(r, 'media'), 'cv': num(r, 'cv'),
                    'reg': num(r, 'nota_registrada'), 'n0': num(r, 'n0')})
    # 5 melhores pela nota do algoritmo (empate: menor id)
    top = sorted(ind, key=lambda d: (-d['alg'], d['id']))[:5]
    infl5 = mean(d['alg'] - d['media'] for d in top)
    caos5 = mean(1.0 if (d['cv'] is None or d['cv'] > 0.10) else 0.0 for d in top)
    infl_pop = median(d['alg'] - d['media'] for d in ind)
    DB = max(d['media'] for d in ind)
    return {'gpop': gpop, 'gB': gB, 'top': top, 'infl5': infl5, 'caos5': caos5, 'infl_pop': infl_pop,
            'DB': DB, 'ind': ind}


def sd(run, chave):
    """SD do e2_sd.py: média, na janela, do nº de silhuetas distintas com nota ≥ 50% da melhor."""
    win = set(janela(run)); by = {}
    for r in csv.DictReader(open(os.path.join(RUNS, run, 'lineage.csv'))):
        g = int(r['generation'])
        if g in win: by.setdefault(g, []).append((float(r[chave]), r['silhouette_hash']))
    v = []
    for g in sorted(by):
        b = max(f for f, _ in by[g]); v.append(len({h for f, h in by[g] if f >= 0.5 * b}))
    return mean(v)


# Nº médio de famílias de forma (ligação simples, Hamming ≤ rr) entre os bons, nos snapshots da janela.
def fam(run, rr):
    oc = ler_ocupacao(os.path.join(OCC, f'occ_{run}.csv'))
    vals = []
    for g in [g for g in janela(run) if g % 10 == 0]:
        ind = [v for k, v in oc.items() if k[0] == g]
        vals.append(familias([d['occ'] for d in bons(ind)], rr))
    return mean(vals)


# Medidas descritivas até g_B: fração de simulações que foram reavaliações, genocídios, recordes aceitos e rejeitados e
# em quantas gerações o 1º da população tinha nota do algoritmo ≥ 1,5 × a da CPU (ou inválido na CPU): os "campeões-fantasma".
def descritivas(run, info):
    log = log_rodada(run); gB = info['gB']
    lB = next(r for r in log if int(r['generation']) == gB)
    d = {'evals_gB': int(lB['evaluations'])}
    if 'reevaluations' in lB:
        d['frac_reav'] = int(lB['reevaluations']) / int(lB['evaluations'])
        d['mean_neval'] = float(lB['mean_neval'])
    d['genocidios'] = sum(1 for r in log if r['event'].startswith('genoc') and int(r['generation']) <= gB)
    # recordes (audit.csv) até g_B
    ac = [r for r in csv.DictReader(open(os.path.join(RUNS, run, 'audit.csv'))) if int(r['generation']) <= gB]
    d['rec_aceitos'] = sum(r['aceito'] == '1' for r in ac); d['rec_rejeitados'] = sum(r['aceito'] != '1' for r in ac)
    # gerações (≤ g_B) em que o 1º da população tinha nota do algoritmo ≥ 1,5 × a nota da CPU (K = 1 exata,
    # confirmacao_cpu.csv; mesma montagem de itens do experiments/confirmar_cpu.py: genomas distintos do
    # best.jsonl na ordem de 1ª aparição).
    conf = [r for r in csv.DictReader(open(os.path.join(RUNS, run, 'confirmacao_cpu.csv'))) if r['origem'] == 'campeao']
    vistos, gen_fit = {}, []
    for linha in open(os.path.join(RUNS, run, 'best.jsonl')):
        gp = linha.find('"genome":'); gen = json.loads(linha)
        gstr = linha[gp + 9:].strip()
        if gstr not in vistos: vistos[gstr] = len(vistos)
        gen_fit.append((gen['generation'], gen['fitness'], vistos[gstr]))
    assert len(vistos) == len(conf), f'{run}: nº de campeões ≠ confirmacao_cpu'
    n15 = ninv = ntot = 0
    for g, fit, k in gen_fit:
        if g > gB: continue
        ntot += 1
        cpu = float(conf[k]['nota_cpu']); val = conf[k]['valido_cpu'] == '1'
        if not val: ninv += 1
        if (not val) or cpu <= 0 or fit >= 1.5 * cpu: n15 += 1
    d['ger_1o_15x'] = n15; d['ger_1o_cpu_invalido'] = ninv; d['ger_total'] = ntot
    return d


# Aplica a régua da validação RE (docs/AUDITORIA_VALIDACAO_RE_2026-11-22.md) e imprime as tabelas do relatório.
def main():
    res = {b: {s: por_rodada(f'{r}_s{s}') for s in SEMENTES} for b, r in BRACOS.items()}
    print('=== Validação RE (régua de 22/11) ===\n')
    print('Corte: população usada (g_B):')
    for b, r in BRACOS.items():
        print(f'  {r}: ' + ', '.join(f"s{s} g{res[b][s]['gpop']} (g_B {res[b][s]['gB']})" for s in SEMENTES))
    print('\nPor rodada (sementes 12..17):')
    linhas = [('PRIMÁRIA inflação 5 melhores (m)', 'infl5', 2), ('S1 fração dos 5 com CV > 10%', 'caos5', 2),
              ('S2 D_B maior média S2-f (m)', 'DB', 2), ('S4 mediana das 25 inflações (m)', 'infl_pop', 2)]
    out = {}
    for nome, k, c in linhas:
        x = [res['RE'][s][k] for s in SEMENTES]; y = [res['LG'][s][k] for s in SEMENTES]
        print(f'  {nome}\n     RE: ' + ' '.join(f'{v:6.2f}' for v in x) + '\n     LG: ' + ' '.join(f'{v:6.2f}' for v in y))
        out[k] = comparar(x, y, nome + ' (RE − LG)', c); print('     ' + out[k]['texto'])
    print('\n  Os 5 melhores de cada rodada (id, nota do algoritmo, 1ª avaliação, nEval, média S2-f, CV):')
    for b, r in BRACOS.items():
        for s in SEMENTES:
            t = res[b][s]['top']
            print(f'    {r}_s{s}: ' + ' | '.join(f"{d['id']} {d['alg']:.2f}/{d['first']:.2f}/n{d['nEval']:.0f} → {d['media']:.2f} cv{(d['cv'] or 0):.3f}" for d in t))
    print('\nS3 diversidade (janela 6.500 a 12.999):')
    sdre = [sd(f'RE_lim_s{s}', 'fitness') for s in SEMENTES]
    sdre_first = [sd(f'RE_lim_s{s}', 'first_fitness') for s in SEMENTES]
    sdlg = [sd(f'LG_lim_s{s}', 'fitness') for s in SEMENTES]
    print('  SD  RE (nota do algoritmo): ' + ' '.join(f'{v:6.2f}' for v in sdre))
    print('  SD  RE (first_fitness)    : ' + ' '.join(f'{v:6.2f}' for v in sdre_first))
    print('  SD  LG                    : ' + ' '.join(f'{v:6.2f}' for v in sdlg))
    print('     ' + comparar(sdre, sdlg, 'SD (RE − LG)')['texto'])
    print('     ' + comparar(sdre_first, sdlg, 'SD sensibilidade first_fitness (RE − LG)')['texto'])
    if OCC:
        for rr in (10, 50):
            fre = [fam(f'RE_lim_s{s}', rr) for s in SEMENTES]; flg = [fam(f'LG_lim_s{s}', rr) for s in SEMENTES]
            print(f'  famílias r = {rr}: RE ' + ' '.join(f'{v:5.2f}' for v in fre) + ' | LG ' + ' '.join(f'{v:5.2f}' for v in flg))
            print('     ' + comparar(fre, flg, f'famílias r = {rr} (RE − LG)')['texto'])
    print('\nDESCRITIVAS (até g_B):')
    for b, r in BRACOS.items():
        for s in SEMENTES:
            d = descritivas(f'{r}_s{s}', res[b][s])
            print(f'  {r}_s{s}: ' + ', '.join(f'{k} {v:.3f}' if isinstance(v, float) else f'{k} {v}' for k, v in d.items()))
    # inflação da 1ª avaliação (exata, sem a média) dos mesmos 5: separa "a média corrige" de "a seleção mudou"
    print('\nEXPLORATÓRIA (fora da régua): nos mesmos 5 melhores, 1ª avaliação (GPU, exata) − média S2-f:')
    for b, r in BRACOS.items():
        v = [mean(d['first'] - d['media'] for d in res[b][s]['top']) for s in SEMENTES]
        print(f'  {r}: ' + ' '.join(f'{x:6.2f}' for x in v) + f'  mediana {median(v):.2f}')
    for b, r in BRACOS.items():
        v = [mean(d['nEval'] for d in res[b][s]['top']) for s in SEMENTES]
        print(f'  nEval médio dos 5 melhores, {r}: ' + ' '.join(f'{x:5.1f}' for x in v))


if __name__ == '__main__':
    main()

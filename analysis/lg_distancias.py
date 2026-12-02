#!/usr/bin/env python3
# =============================================================================
# lg_distancias.py — Distâncias da campanha longa 2a pela S2-f (régua: docs/AUDITORIA_CAMPANHA_LONGA_2026-11-19.md
# §4.5 + adendo de 19/11; comandos em docs/RELATORIO_CAMPANHA_LONGA_2026-11-22.md §5).
# -----------------------------------------------------------------------------
# S2-f = reavaliação na CPU (double, o mesmo código do site), K = 10: k = 0 é a avaliação exata (o número
# que o site mostra) e k = 1..9 multiplicam a frequência por (1 ± d), |d| em [1e-9, 1e-8].
#   D_B   (EXPLORATÓRIA): maior média S2-f da população salva ≤ g_B  (s2f_B_k10.csv)
#   D_2B  (SECUNDÁRIA)  : idem em g_2B = 25.998 avaliações          (s2f_2B_k10.csv)
#   D_fim (DESCRITIVA)  : idem na população final (lim g1499, corr g999) (s2f_fim_k10.csv)
#   inflação da amostra (DESCRITIVA, emenda ii): nota da GPU do 1º da população − média S2-f dele, e a fração
#     dos 25 com nota da GPU > 1,5 × a média S2-f; fantasmas pelo confirmacao_cpu.csv (K = 1, todas as gerações).
#   "até onde" (DESCRITIVA, desvio declarado na §5 do relatório): S3 em dois estágios em TODAS as populações
#     (ate_k1.csv → ate_f_k10.csv, as 15 melhores silhuetas pela CPU K = 1, depois K = 10) contra o mesmo
#     protocolo restrito a g ≤ g_B (s3_k1.csv → s3_f_k10.csv, feito para a régua do SH_f8).
# Também confere a integridade dos CSVs (ids repetidos, linhas faltando contra o _resumo.csv, bytes nulos).
# Uso: python3 analysis/lg_distancias.py
# =============================================================================
import os, sys
from statistics import mean, median
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from estat_comum import *

ARQS = ['s2f_B_k10', 's2f_2B_k10', 's2f_fim_k10', 'ate_k1', 'ate_f_k10', 's3_k1', 's3_f_k10']


# Confere a integridade dos CSVs da reavaliação (nº de linhas, ids distintos, esperados × feitos e bytes nulos)
# antes de qualquer conta: arquivo cortado ou corrompido invalidaria a estatística.
def integridade():
    print('Integridade dos CSVs (linhas, ids distintos, esperados no _resumo, bytes nulos):')
    ok = True
    for a in ('LG_lim', 'LG_corr'):
        for s in SEMENTES:
            run = f'{a}_s{s}'
            for nome in ARQS:
                p = os.path.join(RUNS, run, nome + '.csv')
                if not os.path.exists(p): continue
                raw = open(p, 'rb').read()
                rs = ler_reeval(run, nome + '.csv')
                ids = [r['id'] for r in rs]
                res = open(os.path.join(RUNS, run, nome + '_resumo.csv')).read().splitlines()
                cab, val = res[0].split(','), res[1].split(',')
                esper = int(val[cab.index('indiv_esperados')]); feitos = int(val[cab.index('indiv_feitos')])
                linhas_txt = raw.count(b'\n') - 1
                bom = len(ids) == len(set(ids)) == esper == feitos == linhas_txt and raw.count(b'\0') == 0
                ok &= bom
                if not bom or (run == 'LG_lim_s17' and nome == 'ate_k1'):
                    print(f'  {run}/{nome}: {len(rs)} linhas completas, {len(set(ids))} ids distintos, esperados {esper}, '
                          f'feitos {feitos}, linhas no arquivo {linhas_txt}, nulos {raw.count(bytes(1))} -> {"OK" if bom else "PROBLEMA"}')
    print('  todos os arquivos: ' + ('OK' if ok else 'HÁ PROBLEMAS (ver acima)') + '\n')


# O indivíduo de maior média (empate: menor id) de um CSV de reavaliação, e todas as linhas.
def maior(run, nome):
    rs = ler_reeval(run, nome + '.csv')
    r = max(rs, key=lambda r: (num(r, 'media'), -int(r['id'])))
    return r, rs


# Calcula as distâncias D_B, D_2B e D_final por rodada (S2-f), a inflação e o "até onde chega" da campanha longa
# (docs/RELATORIO_CAMPANHA_LONGA_2026-11-22.md §10), com Mann-Whitney exato e Hodges-Lehmann.
def main():
    integridade()
    D = {}
    for a in ('LG_lim', 'LG_corr'):
        for nome in ('s2f_B_k10', 's2f_2B_k10', 's2f_fim_k10'):
            D[(a, nome)] = [maior(f'{a}_s{s}', nome) for s in SEMENTES]
    print('Maior média S2-f por rodada (s12..s17) [id; n0 = número exato do site; CV]:')
    for nome, rot in (('s2f_B_k10', 'D_B (EXPLORATÓRIA)'), ('s2f_2B_k10', 'D_2B (SECUNDÁRIA)'), ('s2f_fim_k10', 'D_fim (DESCRITIVA)')):
        print(f'  {rot}')
        for a in ('LG_lim', 'LG_corr'):
            v = D[(a, nome)]
            print(f'    {a:7s}: ' + ' '.join(f"{num(r, 'media'):6.2f}" for r, _ in v) + f"   mediana {median(num(r, 'media') for r, _ in v):.2f}")
            print('             ' + ' '.join(f"[{r['id']}; n0 {num(r, 'n0'):.2f}; cv {num(r, 'cv'):.3f}]" for r, _ in v))
            print('             mediana das 25 médias: ' + ' '.join(f"{median(num(x, 'media') for x in rs):6.2f}" for _, rs in v))
        x = [num(r, 'media') for r, _ in D[('LG_lim', nome)]]; y = [num(r, 'media') for r, _ in D[('LG_corr', nome)]]
        print('    ' + comparar(x, y, f'{rot} limiar − corrigido')['texto'])
    print('\n  Ganho por rodada da população g_B à final (D_fim − D_B):')
    for a in ('LG_lim', 'LG_corr'):
        g = [num(f[0], 'media') - num(b[0], 'media') for b, f in zip(D[(a, 's2f_B_k10')], D[(a, 's2f_fim_k10')])]
        print(f'    {a:7s}: ' + ' '.join(f'{v:+6.2f}' for v in g) + f'   mediana {median(g):+.2f}')

    print('\nInflação da amostra (nota da GPU − média S2-f):')
    for a in ('LG_lim', 'LG_corr'):
        for nome in ('s2f_B_k10', 's2f_2B_k10', 's2f_fim_k10'):
            prim, frac = [], []
            for s in SEMENTES:
                rs = ler_reeval(f'{a}_s{s}', nome + '.csv')
                p = max(rs, key=lambda r: (num(r, 'nota_registrada'), -int(r['id'])))
                prim.append(num(p, 'nota_registrada') - num(p, 'media'))
                frac.append(mean(1.0 if num(r, 'nota_registrada') > 1.5 * max(num(r, 'media'), 1e-9) else 0.0 for r in rs))
            print(f'  {a:7s} {nome:11s}: 1º da população ' + ' '.join(f'{v:+6.2f}' for v in prim) +
                  f' | fração dos 25 com GPU > 1,5 × S2-f ' + ' '.join(f'{v:.2f}' for v in frac))
    print('\nFantasmas (confirmacao_cpu.csv, K = 1): fração das gerações em que o 1º tinha CPU < 50% da GPU ou inválido:')
    for a in ('LG_lim', 'LG_corr'):
        fr = []
        for s in SEMENTES:
            run = f'{a}_s{s}'
            conf = [r for r in csv.DictReader(open(os.path.join(RUNS, run, 'confirmacao_cpu.csv'))) if r['origem'] == 'campeao']
            tot = fan = 0
            for r in conf:
                n = int(r['ger_fim']) - int(r['ger_inicio']) + 1
                tot += n
                if r['valido_cpu'] != '1' or float(r['nota_cpu']) < 0.5 * float(r['nota_registrada']): fan += n
            fr.append(fan / tot)
        print(f'  {a:7s}: ' + ' '.join(f'{v:.3f}' for v in fr) + f'   mediana {median(fr):.3f}   (intervalos ger_inicio..ger_fim do confirmar_cpu)')

    print('\n"Até onde" (LG_lim; dois estágios: 15 melhores silhuetas pela CPU K = 1, depois K = 10 por frequência):')
    print('  rodada     | até g_B (s3_f_k10): maior média [id g] | até g1499 (ate_f_k10): maior média [id g; n0; cv] | ganho | melhor ESTÁVEL (cv < 5%)')
    ganhos, finais, finais_est = [], [], []
    for s in SEMENTES:
        run = f'LG_lim_s{s}'
        b, _ = maior(run, 's3_f_k10'); f, rs = maior(run, 'ate_f_k10')
        est = [r for r in rs if num(r, 'cv') is not None and num(r, 'cv') < 0.05]
        e = max(est, key=lambda r: num(r, 'media')) if est else None
        g = num(f, 'media') - num(b, 'media'); ganhos.append(g); finais.append(num(f, 'media'))
        finais_est.append(num(e, 'media') if e else float('nan'))
        print(f"  {run} | {num(b, 'media'):6.2f} [{b['id']} g{b['ger_pop']}] | {num(f, 'media'):6.2f} [{f['id']} g{f['ger_pop']}; n0 {num(f, 'n0'):.2f}; cv {num(f, 'cv'):.3f}] | "
              f"{g:+5.2f} ({100 * g / num(b, 'media'):+.1f}%) | " +
              (f"{num(e, 'media'):.2f} [{e['id']} g{e['ger_pop']}; n0 {num(e, 'n0'):.2f}; cv {num(e, 'cv'):.3f}; {e['voxels']} vox; ram {num(e, 'ramificacao'):.3f}; "
               f"alt/comp {num(e, 'altura_comprimento'):.2f}; pés {num(e, 'pes_cpu'):.2f}; silh {e['silhueta']}]" if e else '—'))
    print(f'  mediana do ganho {median(ganhos):+.2f} m; mediana do melhor até 1499 {median(finais):.2f} m; '
          f'mediana do melhor estável {median(finais_est):.2f} m; o melhor de 6 sementes {max(finais):.2f} m')
    # Mesma silhueta em B e no fim? (o ganho veio de corpo novo ou de ritmo novo no mesmo corpo?)
    print('\n  O melhor até 1499 tem a mesma silhueta do melhor até g_B?')
    for s in SEMENTES:
        run = f'LG_lim_s{s}'
        b, _ = maior(run, 's3_f_k10'); f, _ = maior(run, 'ate_f_k10')
        print(f"    {run}: {'MESMA' if b['silhueta'] == f['silhueta'] else 'diferente'} ({b['silhueta']} → {f['silhueta']})")


if __name__ == '__main__':
    import csv
    main()

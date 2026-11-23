#!/usr/bin/env python3
# =============================================================================
# trackcal.py — Análise da calibração dos obstáculos (docs/PLANO_TERRENO_2026-11-22.md, etapa 1)
# -----------------------------------------------------------------------------
# Lê <prefixo>_obst.csv (genese-trackcal) e, para cada tipo de obstáculo, monta a curva
# "taxa de sucesso × tamanho" e aplica o CRITÉRIO fixado ANTES de ver os dados (revisão do Auditor):
#   1. por corpo e tamanho, a taxa de sucesso = fração das K perturbações de frequência em que o corpo passou;
#   2. a curva do tipo = a MEDIANA, entre os corpos CAMPEÕES da planície, dessas taxas (os corpos feitos à mão
#      entram nos gráficos e na tabela, mas não no critério);
#   3. tamanho MÍNIMO da pista = o tamanho em que a curva cruza 80% (interpolação linear entre os tamanhos
#      medidos); tamanho MÁXIMO = o em que cruza 10%;
#   4. a rampa de dificuldade da TrackSpec calibrada vai do mínimo ao máximo.
# Casos de borda: se a curva já começa abaixo do alvo no menor tamanho medido, o limite é esse tamanho
# ("<= menor medido"); se nunca chega ao alvo no maior, ">= maior medido" (precisa medir tamanhos maiores).
# Também resume a parede: segundos pendurado, passou, escapou do poço.
# Saídas: tabela no terminal (colar no DIARIO) e gráficos em docs/figuras/trackcal_<tipo>.png.
# Uso: python3 analysis/trackcal.py [prefixo=runs/trackcal/cal]
# =============================================================================
import csv, os, sys
from collections import defaultdict
from statistics import median

PREFIXO = sys.argv[1] if len(sys.argv) > 1 else 'runs/trackcal/cal'
ALVO_MIN, ALVO_MAX = 0.80, 0.10


def eh_campeao(label):
    return label.startswith('E2_') or label.startswith('SH_')


def cruza(tams, curva, alvo):
    """Tamanho em que a curva (decrescente, em geral) cruza `alvo`; (valor, rótulo)."""
    if curva[0] <= alvo: return tams[0], f'<= {tams[0]*100:.0f} cm (já abaixo no menor medido)'
    for i in range(1, len(tams)):
        if curva[i] <= alvo:
            # interpolação linear entre (tams[i-1], curva[i-1]) e (tams[i], curva[i])
            t = tams[i - 1] + (tams[i] - tams[i - 1]) * (curva[i - 1] - alvo) / (curva[i - 1] - curva[i])
            return t, f'{t*100:.1f} cm'
    return tams[-1], f'>= {tams[-1]*100:.0f} cm (nunca chegou ao alvo; medir tamanhos maiores)'


linhas = list(csv.DictReader(open(PREFIXO + '_obst.csv')))
por = defaultdict(lambda: defaultdict(list))  # tipo -> (corpo,tamanho) -> [passou]
val = defaultdict(lambda: defaultdict(list))  # tipo -> (corpo,tamanho) -> [(passou, válido)]  (sensibilidade)
tipos = []
corpos = []
for r in linhas:
    por[r['tipo']][(r['corpo'], float(r['tamanho_m']))].append(int(r['passou']))
    val[r['tipo']][(r['corpo'], float(r['tamanho_m']))].append((int(r['passou']), int(r['valido'])))
    if r['tipo'] not in tipos: tipos.append(r['tipo'])
    if r['corpo'] not in corpos: corpos.append(r['corpo'])
champs = [c for c in corpos if eh_campeao(c)]
print(f'Corpos: {len(corpos)} ({len(champs)} campeões no critério; os demais só no gráfico). K por combinação: '
      f'{max(len(v) for t in por.values() for v in t.values())}')
resumo = {}
for tipo in tipos:
    tams = sorted({t for (_, t) in por[tipo]})
    # taxa por corpo e tamanho (só onde há dados completos de ao menos uma simulação)
    taxa = {c: [sum(por[tipo][(c, t)]) / len(por[tipo][(c, t)]) if por[tipo].get((c, t)) else None for t in tams] for c in corpos}
    curva = []
    for i, t in enumerate(tams):
        v = [taxa[c][i] for c in champs if taxa[c][i] is not None]
        curva.append(median(v) if v else float('nan'))
    print(f'\n== {tipo} ==')
    print('tamanho (cm)   ' + ' '.join(f'{t*100:6.0f}' for t in tams))
    print('mediana camp.  ' + ' '.join(f'{x*100:5.0f}%' for x in curva))
    for c in corpos:
        print(f'{c[:22]:14s} ' + ' '.join(f'{x*100:5.0f}%' if x is not None else '    - ' for x in taxa[c]))
    ok = [i for i, x in enumerate(curva) if x == x]
    if len(ok) == len(tams):
        tmin, smin = cruza(tams, curva, ALVO_MIN)
        tmax, smax = cruza(tams, curva, ALVO_MAX)
        print(f'-> mínimo (80% passam): {smin}; máximo (10% passam): {smax}')
        resumo[tipo] = (tmin, tmax)
    else:
        print('-> (faltam dados para alguns tamanhos; critério adiado)')
    # ---- Sensibilidade (NÃO é o critério): o anti-trapaça (velocidade > 25 m/s) invalida muitas simulações
    # logo no primeiro contato com o obstáculo; a curva do critério (inválido = falha, como na evolução, que
    # dá nota 0) mistura "não consegue subir" com "o contato catapulta um ponto". Aqui: a fração de
    # simulações inválidas (mediana entre campeões) e a curva CONDICIONAL ao ser válida.
    inval, cond = [], []
    for t in tams:
        fi, fc = [], []
        for c in champs:
            rs = val[tipo].get((c, t), [])
            if not rs: continue
            fi.append(sum(1 for _, v in rs if not v) / len(rs))
            ok = [p_ for p_, v in rs if v]
            if ok: fc.append(sum(ok) / len(ok))
        inval.append(median(fi) if fi else float('nan'))
        cond.append(median(fc) if fc else float('nan'))
    print('inválidos (med.) ' + ' '.join(f'{x*100:5.0f}%' for x in inval))
    print('mediana | válido ' + ' '.join(f'{x*100:5.0f}%' for x in cond))
    if all(x == x for x in cond):
        print(f'   (sensibilidade) mínimo {cruza(tams, cond, ALVO_MIN)[1]}; máximo {cruza(tams, cond, ALVO_MAX)[1]}')
    try:
        import matplotlib
        matplotlib.use('Agg')
        import matplotlib.pyplot as plt
        plt.figure(figsize=(6, 4))
        for c in corpos:
            ys = [x for x in taxa[c]]
            plt.plot([t * 100 for t in tams], [y * 100 if y is not None else float('nan') for y in ys],
                     lw=0.8, ls='-' if eh_campeao(c) else '--', alpha=0.6, label=c[:18])
        plt.plot([t * 100 for t in tams], [x * 100 for x in curva], 'k-', lw=2.5, label='mediana dos campeões')
        plt.axhline(80, color='g', lw=0.6); plt.axhline(10, color='r', lw=0.6)
        plt.xlabel('tamanho do obstáculo (cm)'); plt.ylabel('% que passam'); plt.title(f'Calibração: {tipo}')
        plt.legend(fontsize=5); plt.tight_layout()
        os.makedirs('docs/figuras', exist_ok=True)
        plt.savefig(f'docs/figuras/trackcal_{tipo}.png', dpi=130); plt.close()
    except Exception as e:  # sem matplotlib: só a tabela
        print('(sem gráfico:', e, ')')

print('\n== Resumo para a TrackSpec calibrada (80% -> 10%), em metros ==')
for tipo, (a, b) in resumo.items(): print(f'{tipo:8s} min {a:.3f}  max {b:.3f}')

# ---- Parede ----
try:
    p = list(csv.DictReader(open(PREFIXO + '_parede.csv')))
except FileNotFoundError:
    p = []
if p:
    print('\n== Abuso da parede (parede de 1 m e poço de 1 m) ==')
    for caso in ('parede1m', 'poco1m'):
        rs = [r for r in p if r['caso'] == caso]
        if not rs: continue
        if caso == 'parede1m':
            print(f'parede 1 m: {len(rs)} simulações; pendurado (máx.) {max(float(r["segundos_pendurado"]) for r in rs):.2f} s; '
                  f'ponto mais baixo máx. {max(float(r["max_y_ponto_mais_baixo"]) for r in rs):.3f} m; passaram a parede: {sum(int(r["passou_a_parede"]) for r in rs)}')
        else:
            print(f'poço 1 m: {len(rs)} simulações; escaparam: {sum(int(r["escapou_do_poco"]) for r in rs)}; CM máx. y tardio {max(float(r["max_com_y_tardio"]) for r in rs):.2f} m')
        for c in sorted({r['corpo'] for r in rs}):
            rc = [r for r in rs if r['corpo'] == c]
            if caso == 'parede1m':
                print(f'   {c[:24]:24s} pendurado máx {max(float(r["segundos_pendurado"]) for r in rc):5.2f} s  passou {sum(int(r["passou_a_parede"]) for r in rc)}/{len(rc)}')
            else:
                print(f'   {c[:24]:24s} escapou {sum(int(r["escapou_do_poco"]) for r in rc)}/{len(rc)}  CM y tardio máx {max(float(r["max_com_y_tardio"]) for r in rc):.2f} m')

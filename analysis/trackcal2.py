#!/usr/bin/env python3
# =============================================================================
# trackcal2.py — Análise da RECALIBRAÇÃO dos obstáculos (docs/AUDITORIA_TERRENO_2026-11-23.md, §5)
# -----------------------------------------------------------------------------
# Lê <prefixo>_obst.csv do `genese-trackcal --speed-rule v2 --explosion-speed 1e9 --start-flats 1.5,...,2.1` e aplica o critério:
#   1. a RÉPLICA k de cada (corpo, tamanho) é a FASE DA MARCHA no 1º contato (o obstáculo em x = startFlat[k]); a taxa de
#      sucesso de um corpo num tamanho é a fração das réplicas em que ele passou ("passou" = o CM ultrapassou o fim do
#      obstáculo, a simulação é válida na regra V2 e o corpo não terminou caído);
#   2. o trackcal rodou com o teto de explosão desligado (1e9) e grava a maior velocidade de ponto (`vmax`); a regra de
#      explosão é aplicada AQUI, depois: passou = passou_no_csv E vmax <= TETO (--ceiling, padrão 100 m/s). Assim os tetos
#      60 e 100 m/s comparam-se sem refazer as simulações;
#   3. a curva do tipo = a MÉDIA, entre os corpos CAMPEÕES (lagarta e quadrúpede só nos gráficos), das taxas por corpo, com
#      IC de 95% por bootstrap sobre os CORPOS (2.000 reamostragens, semente fixa);
#   4. tamanho MÍNIMO da pista = onde a curva média cruza 80%; MÁXIMO = onde cruza 10% (interpolação linear entre os tamanhos
#      medidos, a partir do menor tamanho); o IC de cada cruzamento vem das mesmas reamostragens.
# Saídas: a tabela (para o DIARIO), o resumo dos cruzamentos e docs/figuras/trackcal2_<tipo>.png.
# Uso: python3 analysis/trackcal2.py [prefixo=runs/trackcal/v2b/cal] [--ceiling 100]
# =============================================================================
import csv, os, random, sys
from collections import defaultdict
from statistics import mean

args = [a for a in sys.argv[1:] if not a.startswith('--')]
PREFIXO = args[0] if args else 'runs/trackcal/v2b/cal'
TETO = float(sys.argv[sys.argv.index('--ceiling') + 1]) if '--ceiling' in sys.argv else 100.0
ALVO_MIN, ALVO_MAX, NBOOT = 0.80, 0.10, 2000
MAOS = ('lagarta', 'quadrupede')


def cruza(tams, curva, alvo):
    """Tamanho em que a curva cruza `alvo` (interpolação linear); None se nunca chega; tams[0] se já começa abaixo."""
    if curva[0] <= alvo: return tams[0]
    for i in range(1, len(tams)):
        if curva[i] <= alvo:
            return tams[i - 1] + (tams[i] - tams[i - 1]) * (curva[i - 1] - alvo) / (curva[i - 1] - curva[i])
    return None


def pct(v, p):
    v = sorted(x for x in v if x is not None)
    return v[min(len(v) - 1, int(p * len(v)))] if v else None


rows = list(csv.DictReader(open(PREFIXO + '_obst.csv')))
taxa = defaultdict(lambda: defaultdict(list))  # tipo -> (corpo, tamanho) -> [passou por réplica]
motivos = defaultdict(lambda: defaultdict(int))
for r in rows:
    ok = int(r['passou']) == 1 and float(r['vmax']) <= TETO
    taxa[r['tipo']][(r['corpo'], float(r['tamanho_m']))].append(1 if ok else 0)
    if r['motivo'] != 'ok': motivos[r['tipo']][r['motivo']] += 1
    elif float(r['vmax']) > TETO: motivos[r['tipo']]['explosao(pos)'] += 1
corpos = sorted({r['corpo'] for r in rows})
camp = [c for c in corpos if c not in MAOS]
print(f'Corpos: {len(corpos)} ({len(camp)} campeões no critério); teto de explosão aplicado: {TETO:g} m/s; '
      f'réplicas (fases de contato) por célula: {max(len(v) for t in taxa.values() for v in t.values())}')
rng = random.Random(20261123)
resumo = {}
for tipo in taxa:
    tams = sorted({t for (_, t) in taxa[tipo]})
    por = {c: [mean(taxa[tipo][(c, t)]) if taxa[tipo].get((c, t)) else None for t in tams] for c in corpos}
    completos = [c for c in camp if all(x is not None for x in por[c])]
    curva = [mean(por[c][i] for c in completos) for i in range(len(tams))]
    # bootstrap sobre os corpos
    bandas, cmin, cmax = [[] for _ in tams], [], []
    for _ in range(NBOOT):
        amostra = [rng.choice(completos) for _ in completos]
        cb = [mean(por[c][i] for c in amostra) for i in range(len(tams))]
        for i, x in enumerate(cb): bandas[i].append(x)
        cmin.append(cruza(tams, cb, ALVO_MIN)); cmax.append(cruza(tams, cb, ALVO_MAX))
    lo = [pct(b, 0.025) for b in bandas]; hi = [pct(b, 0.975) for b in bandas]
    tmin, tmax = cruza(tams, curva, ALVO_MIN), cruza(tams, curva, ALVO_MAX)
    fmt = lambda x: 'n/d (nunca chegou)' if x is None else f'{x * 100:.1f}'
    print(f'\n== {tipo} == ({len(completos)} corpos)')
    print('tamanho (cm)   ' + ' '.join(f'{t * 100:5.0f}' for t in tams))
    print('média (%)      ' + ' '.join(f'{x * 100:5.0f}' for x in curva))
    print('IC95 baixo     ' + ' '.join(f'{x * 100:5.0f}' for x in lo))
    print('IC95 alto      ' + ' '.join(f'{x * 100:5.0f}' for x in hi))
    for c in corpos:
        print(f'{c[:20]:20s}  ' + ' '.join(f'{x * 100:5.0f}' if x is not None else '    -' for x in por[c]))
    print('simulações que não terminaram bem:', dict(motivos[tipo]))
    cm = lambda v, p: fmt(pct(v, p))
    print(f'-> MÍNIMO (80%): {fmt(tmin)} cm  [IC95 {cm(cmin, 0.025)} a {cm(cmin, 0.975)}]   MÁXIMO (10%): {fmt(tmax)} cm  [IC95 {cm(cmax, 0.025)} a {cm(cmax, 0.975)}]')
    resumo[tipo] = (tmin, tmax)
    try:
        import matplotlib
        matplotlib.use('Agg')
        import matplotlib.pyplot as plt
        plt.figure(figsize=(6, 4))
        x = [t * 100 for t in tams]
        for c in corpos:
            plt.plot(x, [v * 100 if v is not None else float('nan') for v in por[c]], lw=0.6, alpha=0.4, ls='--' if c in MAOS else '-')
        plt.fill_between(x, [v * 100 for v in lo], [v * 100 for v in hi], color='k', alpha=0.2)
        plt.plot(x, [v * 100 for v in curva], 'k-', lw=2.5, label='média dos campeões (IC 95%)')
        plt.axhline(80, color='g', lw=0.6); plt.axhline(10, color='r', lw=0.6)
        plt.xlabel('tamanho do obstáculo (cm)'); plt.ylabel('% que passam'); plt.title(f'Recalibração (V2): {tipo}')
        plt.legend(fontsize=6); plt.tight_layout()
        os.makedirs('docs/figuras', exist_ok=True)
        plt.savefig(f'docs/figuras/trackcal2_{tipo}.png', dpi=130); plt.close()
    except Exception as e:
        print('(sem gráfico:', e, ')')
print('\n== Resumo (m): mínimo (80%) e máximo (10%) por tipo ==')
for tipo, (a, b) in resumo.items():
    print(f'{tipo:8s} min {a if a is None else round(a, 3)}  max {b if b is None else round(b, 3)}')

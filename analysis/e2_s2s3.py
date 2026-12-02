#!/usr/bin/env python3
# =============================================================================
# e2_s2s3.py — Agrega as réguas S2/S2-f e S3 do E2 a partir dos CSVs do `genese-reeval`.
# -----------------------------------------------------------------------------
# S2 / S2-f (distância confirmada): por rodada, o MAIOR valor médio e a mediana das médias da
#   população salva mais próxima de g_B, lidos de s2_k10.csv (translação, "o número do site") e
#   de s2f_k10.csv (perturbação de frequência, a distância pela emenda de 19/11).
# S3 (forma, SECUNDÁRIA): em cada rodada, as TOP silhuetas distintas de maior média (padrão 5), com
#   ramificação (1 − V ÷ casco convexo), altura ÷ comprimento e pés no chão (CPU, se a coluna existir).
#   Arquivo padrão: s3f_k10.csv (estágio 2, K = 10 com perturbação de frequência e --feet). Aceita
#   também s3_k1.csv (estágio 1: K = 1, sem pés) com --s3-file s3_k1.csv.
# Tolerante a arquivos INCOMPLETOS (o genese-reeval ainda pode estar escrevendo): arquivo ausente,
# vazio ou só com cabeçalho é avisado e pulado; linha cortada no fim ou com campo ilegível é descartada;
# uma rodada com menos de TOP silhuetas usa as que houver (e diz quantas).
# Só leitura dos CSVs: não refaz simulação. Estatística: Mann-Whitney exato bilateral e delta de
# Cliff, tudo EXPLORATÓRIO (as primárias do E2 são só P1 e P2 em SD, analysis/e2_sd.py).
# Uso: python3 analysis/e2_s2s3.py [--top 5] [--s3-file s3f_k10.csv] [--runs runs]
# =============================================================================
import csv, itertools, math, os, sys
from statistics import mean, median


def arg(nome, padrao):
    return sys.argv[sys.argv.index(nome) + 1] if nome in sys.argv else padrao


TOP = int(arg('--top', 5))
S3_FILE = arg('--s3-file', 's3f_k10.csv')
R = arg('--runs', os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'runs')).rstrip('/') + '/'
ARMS = ['atual', 'puro', 'corr', 'lim']
SEEDS = range(6, 12)


def U(x, y): return sum((a > b) + 0.5 * (a == b) for a in x for b in y)


# Valor-p EXATO bilateral do teste de Mann-Whitney por enumeração de todas as divisões dos dados em dois grupos
# (6 × 6 = 924 divisões); sem aproximação normal, adequado a n pequeno.
def p_exact(x, y):
    allv = x + y; n = len(x); d0 = abs(U(x, y) - n * len(y) / 2); c = t = 0
    for comb in itertools.combinations(range(len(allv)), n):
        xs = [allv[i] for i in comb]; ys = [allv[i] for i in range(len(allv)) if i not in comb]
        t += 1; c += abs(U(xs, ys) - n * len(y) / 2) >= d0 - 1e-12
    return c / t


# Imprime a comparação de dois braços (a × b): U, p exato e delta de Cliff. Exploratória: sem correção de Holm.
def compare(res, a, b, label):
    x, y = res.get(a, []), res.get(b, [])
    if len(x) < 2 or len(y) < 2:
        print(f'   {label}: dados insuficientes ({len(x)} x {len(y)} rodadas)'); return
    cl = (sum(i > j for i in x for j in y) - sum(i < j for i in x for j in y)) / (len(x) * len(y))
    u = U(x, y)
    print(f'   {label} ({len(x)} x {len(y)}): U={min(u, len(x) * len(y) - u):g} p={p_exact(x, y):.4f} delta de Cliff={cl:+.2f} (exploratório)')


def ler(path):
    """Linhas COMPLETAS do CSV como dicionários (nome da coluna -> texto). Devolve (linhas, aviso).
    Descarta linha com nº de campos diferente do cabeçalho (cortada pela escrita em andamento)."""
    if not os.path.exists(path): return None, 'arquivo ausente'
    try:
        with open(path, newline='') as f:
            rd = csv.reader(f)
            cab = next(rd, None)
            if not cab: return None, 'arquivo vazio'
            linhas = [dict(zip(cab, r)) for r in rd if len(r) == len(cab)]
    except (OSError, csv.Error, UnicodeDecodeError) as e:
        return None, f'ilegível ({e})'
    return (linhas, None) if linhas else (None, 'só o cabeçalho')


def num(r, col):
    """float da coluna, ou None se faltar, estiver vazia, ilegível ou for nan."""
    try:
        v = float(r[col])
        return None if math.isnan(v) else v
    except (KeyError, ValueError, TypeError):
        return None


# Lê o `nome` (CSV da reavaliação) de cada rodada E2_<braço>_s<semente>, pega a maior média e a mediana por
# rodada e compara os braços (puro × atual, limiar × corrigido). Avisa se algum arquivo estiver incompleto.
def s2_bloco(titulo, nome):
    print(f'=== {titulo}: maior média por rodada ({nome}) ===')
    res, med = {a: [] for a in ARMS}, {a: [] for a in ARMS}
    for a in ARMS:
        for s in SEEDS:
            rs, aviso = ler(f'{R}E2_{a}_s{s}/{nome}')
            if rs is None:
                if aviso != 'arquivo ausente': print(f'   E2_{a}_s{s}: {aviso}')
                continue
            ms = [m for m in (num(r, 'media') for r in rs) if m is not None]
            if not ms: continue
            if len(rs) < 25: print(f'   E2_{a}_s{s}: INCOMPLETO ({len(rs)} de 25 indivíduos)')
            res[a].append(max(ms)); med[a].append(median(ms))
        if res[a]:
            print(f'{a:6s}', ' '.join(f'{v:6.2f}' for v in res[a]), f' mediana {median(res[a]):.2f}',
                  f'| mediana das medianas {median(med[a]):.2f}')
    if not any(res.values()): print('   (sem dados)')
    else:
        compare(res, 'puro', 'atual', 'puro x atual'); compare(res, 'lim', 'corr', 'limiar x corrigido')
    print()


s2_bloco('S2 (translação, "o número do site")', 's2_k10.csv')
s2_bloco('S2-f (perturbação de frequência, a distância pela emenda)', 's2f_k10.csv')

print(f'=== S3 (SECUNDÁRIA): as {TOP} silhuetas distintas de maior média por rodada ({S3_FILE}) ===')
COLS = [('ramificação', 'ramificacao'), ('altura/comprimento', 'altura_comprimento'), ('pés (CPU)', 'pes_cpu')]
por_rodada = {}  # (braço, semente) -> lista de linhas escolhidas
for a in ARMS:
    for s in SEEDS:
        rs, aviso = ler(f'{R}E2_{a}_s{s}/{S3_FILE}')
        if rs is None:
            if aviso != 'arquivo ausente': print(f'   E2_{a}_s{s}: {aviso}')
            continue
        melhor = {}  # silhueta -> linha de maior média
        for r in rs:
            m = num(r, 'media')
            if m is None or not r.get('silhueta'): continue
            if r['silhueta'] not in melhor or m > num(melhor[r['silhueta']], 'media'): melhor[r['silhueta']] = r
        escolhidas = sorted(melhor.values(), key=lambda r: -num(r, 'media'))[:TOP]
        if escolhidas: por_rodada[(a, s)] = (escolhidas, len(melhor))

if not por_rodada:
    print('   (sem dados: nenhuma rodada com o arquivo legível)')
else:
    for (a, s), (esc, nsil) in sorted(por_rodada.items(), key=lambda kv: (ARMS.index(kv[0][0]), kv[0][1])):
        aviso = f' [INCOMPLETO: só {len(esc)} silhuetas]' if len(esc) < TOP else ''
        print(f'E2_{a}_s{s}: {nsil} silhuetas no arquivo{aviso}')
        for r in esc:
            f = lambda c, fmt: (fmt % num(r, c)) if num(r, c) is not None else '   n/d'
            print(f"   {r['silhueta']}  média {f('media', '%6.2f')}  cv {f('cv', '%5.2f')}  ramificação {f('ramificacao', '%5.3f')}  "
                  f"alt/comp {f('altura_comprimento', '%5.3f')}  pés {f('pes_cpu', '%5.2f')}")
    print(f'\nMédias por rodada dos {TOP} melhores (um valor por rodada; só rodadas com dados):')
    for nome, col in COLS:
        res = {a: [] for a in ARMS}
        for (a, s), (esc, _) in por_rodada.items():
            v = [x for x in (num(r, col) for r in esc) if x is not None]
            if v: res[a].append(mean(v))
        if not any(res.values()):
            print(f'{nome}: sem dados (coluna ausente em {S3_FILE})'); continue
        print(f'{nome}:')
        for a in ARMS:
            if res[a]: print(f'   {a:6s}', ' '.join(f'{v:6.3f}' for v in res[a]), f' mediana {median(res[a]):.3f}')
        compare(res, 'lim', 'corr', 'limiar x corrigido'); compare(res, 'puro', 'atual', 'puro x atual')

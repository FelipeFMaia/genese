#!/usr/bin/env python3
# =============================================================================
# estat_comum.py — Funções comuns das análises de 24/11 (validação RE, forma SH_f8, campanha longa).
# -----------------------------------------------------------------------------
# Só leitura: nada aqui simula. Três grupos de funções:
#   1. Estatística de duas amostras pequenas (6 × 6 rodadas):
#      - Mann-Whitney EXATO bilateral, por enumeração de todas as divisões (924 para 6 × 6), a mesma
#        conta de analysis/e2_sd.py (p = fração das divisões com |U − nm/2| ≥ o observado);
#      - delta de Cliff (tamanho do efeito ordinal, de −1 a +1);
#      - Hodges-Lehmann (mediana de todas as diferenças x_i − y_j) com IC de 95% por bootstrap
#        percentil (10.000 reamostragens de cada grupo, semente 20261119, como em e2_sd.py).
#   2. Leitura dos arquivos das rodadas (log.csv, populações, CSVs do genese-reeval).
#   3. Formas: SD (silhuetas distintas entre os bons, como em e2_sd.py) e famílias de forma
#      (componentes por ligação simples: duas silhuetas na mesma família se a distância de Hamming da
#      ocupação for ≤ r; reimplementação do antigo hamm_sl.cpp, conferida contra os números
#      publicados no RELATORIO_CAMPANHA_LONGA §4 antes de ser usada em dados novos).
# =============================================================================
import csv, itertools, math, os, random
from statistics import median

RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
RUNS = os.path.join(RAIZ, 'runs')
SEMENTES = list(range(12, 18))
ORCAMENTO_B = 12999


# ---------------------------------------------------------------- estatística
def U(x, y):
    return sum((a > b) + 0.5 * (a == b) for a in x for b in y)


def p_exato(x, y):
    """Mann-Whitney exato bilateral (enumeração completa; com empates, a mesma regra do e2_sd.py)."""
    allv = list(x) + list(y); n, m = len(x), len(y)
    d0 = abs(U(x, y) - n * m / 2); c = t = 0
    for comb in itertools.combinations(range(len(allv)), n):
        s = set(comb)
        xs = [allv[i] for i in comb]; ys = [allv[i] for i in range(len(allv)) if i not in s]
        t += 1; c += abs(U(xs, ys) - n * m / 2) >= d0 - 1e-12
    return c / t


def cliff(x, y):
    return (sum(a > b for a in x for b in y) - sum(a < b for a in x for b in y)) / (len(x) * len(y))


def hl(x, y):
    return median([a - b for a in x for b in y])


# IC de 95% do estimador de Hodges-Lehmann por bootstrap percentil: reamostra cada grupo com reposição
# (B = 10.000, semente fixa 20261119) e recalcula o HL; devolve os percentis 2,5% e 97,5%.
def hl_ic(x, y, B=10000, seed=20261119):
    rng = random.Random(seed); v = []
    for _ in range(B):
        xs = [rng.choice(x) for _ in x]; ys = [rng.choice(y) for _ in y]
        v.append(hl(xs, ys))
    v.sort()
    return v[int(0.025 * B)], v[int(0.975 * B) - 1]


def comparar(x, y, rotulo, casas=2):
    """Linha de resultado: medianas, U (o menor), p exato, delta de Cliff, HL [IC] (x − y)."""
    u = U(x, y); um = min(u, len(x) * len(y) - u)
    lo, hi = hl_ic(x, y)
    f = '%.' + str(casas) + 'f'
    return {'rotulo': rotulo, 'med_x': median(x), 'med_y': median(y), 'U': um, 'p': p_exato(x, y),
            'cliff': cliff(x, y), 'hl': hl(x, y), 'lo': lo, 'hi': hi,
            'texto': (f'{rotulo}: mediana {f % median(x)} × {f % median(y)}; U = {um:g}, p = {p_exato(x, y):.4f}, '
                      f'δ = {cliff(x, y):+.2f}, HL = {f % hl(x, y)} [{f % lo}; {f % hi}]')}


# ---------------------------------------------------------------- leitura
def log_rodada(run):
    return list(csv.DictReader(open(os.path.join(RUNS, run, 'log.csv'))))


def g_de(run, orc=ORCAMENTO_B):
    """1ª geração com evaluations ≥ orçamento (a mesma regra do genese-reeval)."""
    for r in log_rodada(run):
        if int(r['evaluations']) >= orc:
            return int(r['generation'])
    return None


def janela(run, lo=6500, hi=ORCAMENTO_B):
    """Gerações com lo ≤ evaluations ≤ hi e ≤ g_B (a janela do e2_sd.py)."""
    gB = g_de(run, hi)
    return [int(r['generation']) for r in log_rodada(run)
            if lo <= int(r['evaluations']) <= hi and int(r['generation']) <= gB]


def populacao(run, ger):
    """Lista de dicionários (id, fitness, distance, first, nEval, valid) da população salva."""
    fn = 'population.jsonl' if ger == 'fim' else 'population_g%03d.jsonl' % ger
    out = []
    for linha in open(os.path.join(RUNS, run, fn)):
        cab = linha[:linha.find('"genome":')]
        d = {}
        for chave in ('id', 'fitness', 'distance', 'first', 'nEval', 'valid', 'voxels'):
            k = '"%s":' % chave
            p = cab.find(k)
            if p >= 0:
                q = p + len(k); e = q
                while e < len(cab) and cab[e] not in ',}': e += 1
                d[chave] = float(cab[q:e])
        d['id'] = int(d['id'])
        out.append(d)
    return out


def ler_reeval(run, nome):
    """Linhas COMPLETAS de um CSV do genese-reeval, como dicionários; None se ausente."""
    p = os.path.join(RUNS, run, nome)
    if not os.path.exists(p): return None
    with open(p, newline='') as f:
        rd = csv.reader(f); cab = next(rd)
        return [dict(zip(cab, r)) for r in rd if len(r) == len(cab)]


# float da coluna, ou None se faltar, estiver ilegível ou for nan.
def num(r, c):
    try:
        v = float(r[c]); return None if math.isnan(v) else v
    except (KeyError, ValueError, TypeError):
        return None


# ---------------------------------------------------------------- formas
def ler_ocupacao(caminho):
    """CSV do analysis/forma_ocupacao.cpp → {(ger, id): dict} com a ocupação como inteiro (bits)."""
    out = {}
    for r in csv.reader(open(caminho)):
        bits = int(r[16][::-1], 16)  # ordem dos dígitos não importa para Hamming; inverte só por convenção
        out[(int(r[1]), int(r[2]))] = {'fitness': float(r[3]), 'distance': float(r[4]), 'first': float(r[5]),
                                       'nEval': int(r[6]), 'valid': int(r[7]), 'sil': r[8], 'voxels': int(r[9]),
                                       'ext': (int(r[11]), int(r[12]), int(r[13])), 'casca_pre': float(r[14]),
                                       'casca_pos': float(r[15]), 'occ': bits}
    return out


def familias(ocups, r):
    """Nº de componentes por ligação simples (Hamming ≤ r) entre as ocupações DISTINTAS dadas."""
    v = list(set(ocups)); n = len(v); pai = list(range(n))

    # Raiz do conjunto (union-find com compressão de caminho).
    def raiz(i):
        while pai[i] != i:
            pai[i] = pai[pai[i]]; i = pai[i]
        return i
    for i in range(n):
        for j in range(i + 1, n):
            if bin(v[i] ^ v[j]).count('1') <= r:
                a, b = raiz(i), raiz(j)
                if a != b: pai[a] = b
    return len({raiz(i) for i in range(n)})


def bons(ind, chave='fitness', frac=0.5):
    """Os indivíduos com nota ≥ frac × a melhor nota da população (o filtro do e2_sd.py)."""
    b = max(d[chave] for d in ind)
    return [d for d in ind if d[chave] >= frac * b]

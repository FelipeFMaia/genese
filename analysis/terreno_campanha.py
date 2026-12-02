#!/usr/bin/env python3
# =============================================================================
# terreno_campanha.py — A régua do experimento de terreno TR × TR0 (docs/AUDITORIA_TERRENO_2_2026-11-25.md §6),
#                       por semente, em CPU double, em leitura DESCRITIVA (decisão do Felipe, DIARIO 25/11: 3 sementes)
# -----------------------------------------------------------------------------
# Dois comandos:
#
#   python3 analysis/terreno_campanha.py simular --semente 12 [--threads 3]
#       Faz TODAS as simulações da semente (CPU double, regra V2; o executável é o analysis/terreno_cpu.cpp, que repete a
#       conta da CPU do `genese-gpu-check`, sem tocar na GPU) e grava os CSVs em runs/terreno_analise/s<semente>/.
#       É RETOMÁVEL: cada etapa grava o seu CSV e, ao rodar de novo, as etapas prontas são puladas.
#       Use pelo experiments/terreno_analise.sh (compila a ferramenta e roda com nice 10).
#
#   python3 analysis/terreno_campanha.py relatorio --sementes 12 13 14 [--json saida.json]
#       Lê os CSVs e imprime as tabelas (Markdown), uma coluna por semente. Não simula nada.
#
#   nice -n 10 python3 analysis/terreno_campanha.py site --semente 12 [--pistas 20] [--threads 3]
#       Os 3 melhores de cada braço nas pistas pequenas 1..20 (as que o site gera), para escolher a `pista_sugerida`
#       do experiments/site_campeoes_terreno.json (escolha editorial; ver o relatório). Simula (~120 simulações).
#
# O QUE É MEDIDO (por semente; "o corte" = 2B = 26.000 simulações, g_2B = 1ª geração com evaluations ≥ 26.000 no log.csv,
# reavaliações incluídas e validações fora, como na régua):
#   0. Candidatos: todas as SILHUETAS distintas dos corpos VIÁVEIS das populações salvas com geração ≤ g_2B (os inviáveis do
#      treino, gravados com 0 voxels, ficam fora). Cada silhueta é representada pelo
#      indivíduo de maior `rawMean` (média bruta, em metros, nas pistas que ele viu no treino; empate: mais avaliações, depois
#      menor id), na população salva mais recente em que ele aparece. Mesma ideia do `genese-reeval --dedupe-silhouette`
#      (régua S3 do E2: "o de maior nota registrada"); no modo pista a nota registrada é um percentil, por isso o rawMean.
#   1. Estágio 1 (K = 1):  TR  → cada candidato na pista de banco nº 20 (`testTrackSeed(20)`), que o estágio 2 NÃO usa;
#                          TR0 → cada candidato na pista plana espelhada, avaliação exata (k = 0).
#      DESVIO DECLARADO da régua (§6 diz "pista 0 do banco"): o piloto de ida-ou-não usou uma pista FORA do estágio 2 para
#      não somar a maldição do vencedor da escolha à média do estágio 2 (a pista 0 entraria nas duas). Fazemos igual, com a
#      pista 20 (o banco do estágio 2 é 0..19). Pelo mesmo motivo, no TR0 o estágio 2 usa as réplicas k = 1..10 (S2-f, sem a
#      exata k = 0, que serviu para escolher).
#   2. Os 15 melhores do estágio 1 → estágio 2: TR nas 20 pistas do banco (0..19); TR0 na pista plana com K = 10 réplicas S2-f.
#      Os 5 melhores pela média = "os 5 melhores de silhuetas distintas" (os 15 já são de silhuetas distintas).
#   3. Verificação de manipulação: D = média no banco (20 pistas, CPU double) dos 5 do TR − a mesma medida dos 5 do TR0.
#   4. PRIMÁRIA: ramificação = 1 − V/V_casco (shape_metrics) dos 5; unidade = a rodada (mediana dos 5).
#   5. Secundárias baratas: S1 pés no chão na pista plana (K = 10, as 10 réplicas S2-f; média das válidas); S2 altura ÷
#      comprimento; S3 composição (voxels, fração de músculo e de osso) e energia de manutenção; S4 famílias de silhueta
#      (ligação simples, Hamming ≤ 50) até o corte; S6 matriz 2 × 2 (cada braço no banco e na plana); S7 os 5 de cada braço no
#      banco com o atrito de parede × 0,5 (razão sobre o atrito normal).
#   6. Descritivas: razão de generalização (banco ÷ média bruta do treino; avaliadores diferentes, ver o relatório), obstáculos
#      vencidos, maior degrau e maior cerca vencidos, inválidas por motivo (treino: log.csv, GPU float; análise: CPU double),
#      atividade dos operadores (genocídios, fração de gerações com a mutação variável no teto 4,0) e a evolução da média bruta.
# =============================================================================
import argparse, csv, json, os, subprocess, sys
from collections import Counter
from statistics import mean, median

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RUNS = os.path.join(RAIZ, 'runs')
SAIDA = os.path.join(RUNS, 'terreno_analise')
FERRAMENTA = os.environ.get('TERRENO_CPU', os.path.join(SAIDA, 'terreno_cpu'))
ORC_2B = 26000          # régua §6: corte da primária em 2B = 26.000 simulações
PISTA_ESTAGIO1 = 20     # testTrackSeed(20): fora do banco do estágio 2 (0..19)
BANCO = '0-19'
K_PLANA = (1, 10)       # réplicas S2-f na pista plana (k = 0, a exata, fica para o estágio 1 do TR0)
TOP1, TOP5 = 15, 5
R_FAMILIA = 50
TETO_MUTACAO = 4.0      # EvoConfig::varMutMax (core/evo/neat.hpp)


# ----------------------------------------------------------------------------- leitura das rodadas
def ler_csv(p):
    with open(p, newline='') as f:
        return list(csv.DictReader(f))


def g_corte(run, orc=ORC_2B):
    """1ª geração com evaluations ≥ orc (régua: g_X). Falha se a rodada não chegou lá."""
    for r in ler_csv(os.path.join(run, 'log.csv')):
        if int(r['evaluations']) >= orc:
            return int(r['generation'])
    raise SystemExit(f'{run}: não chegou a {orc} simulações')


def candidatos(run, gcorte):
    """Indivíduos das populações salvas com geração ≤ gcorte: {id: (geração, linha JSON, registro)} (a ocorrência mais recente)."""
    out = {}
    for g in range(0, gcorte + 1):
        p = os.path.join(run, 'population_g%03d.jsonl' % g)
        if not os.path.exists(p):
            continue
        for ln in open(p):
            if '"genome"' not in ln:
                continue
            d = json.loads(ln)
            if d.get('voxels', 0) == 0:
                # Corpo INVIÁVEL no treino (`dead`: abaixo do piso de tamanho ou sem músculo; gravado com 0 voxels e energia 0).
                # Fica fora: não é um bicho. (Ele sobrevive no Pareto por ter energia 0; ver o relatório de 26/11.) Com o piso
                # desligado, como em toda reavaliação de arquivo, o corpo dele seria expresso e simulado: por isso o filtro.
                continue
            out[d['id']] = (g, ln if ln.endswith('\n') else ln + '\n', d)
    return out


# ----------------------------------------------------------------------------- simulação (ferramenta em C++)
def ferramenta(args, saida):
    """Roda o terreno_cpu e grava a saída em `saida` (via arquivo temporário: um CSV só existe se a etapa terminou)."""
    tmp = saida + '.parcial'
    with open(tmp, 'w') as f:
        subprocess.run([FERRAMENTA] + args, stdout=f, check=True)
    os.replace(tmp, saida)


def etapa(nome, pasta, jsonl_linhas, cfg, extra, threads):
    """Uma etapa retomável: grava os genomas, simula (se o CSV ainda não existe) e devolve as linhas do CSV."""
    csvp = os.path.join(pasta, nome + '.csv')
    if not os.path.exists(csvp):
        jp = os.path.join(pasta, nome + '.jsonl')
        with open(jp, 'w') as f:
            f.writelines(jsonl_linhas)
        print(f'  [{nome}] {len(jsonl_linhas)} genomas, {" ".join(extra)}', flush=True)
        ferramenta(['simular', '--config', cfg, '--genomas', jp, '--threads', str(threads)] + extra, csvp)
    return ler_csv(csvp)


# Agrupa as linhas de um CSV por id de indivíduo.
def por_id(linhas):
    d = {}
    for r in linhas:
        d.setdefault(int(r['id']), []).append(r)
    return d


def media_nota(rs):
    return mean(float(r['nota']) for r in rs)


# Roda a régua inteira de uma semente (TR e TR0): corte em 2B, candidatos, estágio 1 (K = 1), os 15 melhores no
# estágio 2, os 5 escolhidos, forma e composição. Retomável: o que já está em runs/terreno_analise/s<semente>/ é pulado.
def simular(semente, threads):
    pasta = os.path.join(SAIDA, f's{semente}')
    os.makedirs(pasta, exist_ok=True)
    bracos = {'TR': os.path.join(RUNS, f'TR_s{semente}'), 'TR0': os.path.join(RUNS, f'TR0_s{semente}')}
    top5 = {}
    for b, run in bracos.items():
        cfg = os.path.join(run, 'config.txt')
        gc = g_corte(run)
        cand = candidatos(run, gc)
        print(f'{b}_s{semente}: g_2B = {gc}; {len(cand)} indivíduos distintos nas populações salvas até o corte', flush=True)
        # Forma de todos os candidatos (sem simular): silhueta, composição, ramificação, ocupação.
        fp = os.path.join(pasta, f'{b}_forma.csv')
        if not os.path.exists(fp):
            jp = os.path.join(pasta, f'{b}_candidatos.jsonl')
            with open(jp, 'w') as f:
                f.writelines(cand[i][1] for i in sorted(cand))
            ferramenta(['forma', '--config', cfg, '--genomas', jp], fp)
        forma = {int(r['id']): r for r in ler_csv(fp)}
        # Representante de cada silhueta: maior rawMean, depois mais avaliações, depois menor id.
        rep = {}
        for i, (g, ln, d) in cand.items():
            s = forma[i]['silhueta']
            chave = (d.get('rawMean', 0.0), d.get('nEval', 1), -i)
            if s not in rep or chave > rep[s][0]:
                rep[s] = (chave, i)
        reps = sorted(i for _, i in rep.values())
        print(f'  {len(reps)} silhuetas distintas (representantes)', flush=True)
        # Estágio 1.
        if b == 'TR':
            e1 = etapa('TR_estagio1', pasta, [cand[i][1] for i in reps], cfg, ['--pistas', f'bank:{PISTA_ESTAGIO1}-{PISTA_ESTAGIO1}'], threads)
        else:
            e1 = etapa('TR0_estagio1', pasta, [cand[i][1] for i in reps], cfg, ['--pistas', 'plana', '--k-de', '0', '--k-ate', '0'], threads)
        n1 = {int(r['id']): float(r['nota']) for r in e1}
        quinze = sorted(n1, key=lambda i: (-n1[i], i))[:TOP1]
        # Estágio 2.
        if b == 'TR':
            e2 = etapa('TR_estagio2', pasta, [cand[i][1] for i in quinze], cfg, ['--pistas', f'bank:{BANCO}'], threads)
        else:
            e2 = etapa('TR0_estagio2', pasta, [cand[i][1] for i in quinze], cfg,
                       ['--pistas', 'plana', '--k-de', str(K_PLANA[0]), '--k-ate', str(K_PLANA[1])], threads)
        m2 = {i: media_nota(rs) for i, rs in por_id(e2).items()}
        top5[b] = sorted(m2, key=lambda i: (-m2[i], i))[:TOP5]
        print(f'  5 melhores: {top5[b]}  médias do estágio 2: {[round(m2[i], 3) for i in top5[b]]}', flush=True)
        json.dump({'g_corte': gc, 'n_individuos': len(cand), 'n_silhuetas': len(reps), 'quinze': quinze, 'top5': top5[b],
                   'geracao_pop': {str(i): cand[i][0] for i in quinze}},
                  open(os.path.join(pasta, f'{b}_escolha.json'), 'w'), indent=1)
        top5[b] = (top5[b], cand, cfg)
    # Os 5 de cada braço nas outras pistas (verificação de manipulação, matriz 2 × 2, S1 e S7).
    (t5, ctr, cfg_tr), (z5, ctz, cfg_tz) = top5['TR'], top5['TR0']
    lin_tr = [ctr[i][1] for i in t5]
    lin_tz = [ctz[i][1] for i in z5]
    # TR0 nas pistas COM obstáculos: TrackSpec calibrada, espelhada (a do TR; o config do TR0 tem a mesma, conferido por `spec`).
    etapa('TR0_banco', pasta, lin_tz, cfg_tz, ['--pistas', f'bank:{BANCO}', '--track-spec', 'calibrated', '--track-mirror', '1'], threads)
    etapa('TR_plana', pasta, lin_tr, cfg_tr, ['--pistas', 'plana', '--k-de', str(K_PLANA[0]), '--k-ate', str(K_PLANA[1])], threads)
    etapa('TR_banco_parede05', pasta, lin_tr, cfg_tr, ['--pistas', f'bank:{BANCO}', '--wall-friction-scale', '0.5'], threads)
    etapa('TR0_banco_parede05', pasta, lin_tz, cfg_tz,
          ['--pistas', f'bank:{BANCO}', '--track-spec', 'calibrated', '--track-mirror', '1', '--wall-friction-scale', '0.5'], threads)
    print(f'semente {semente}: simulações completas em {pasta}', flush=True)


# ----------------------------------------------------------------------------- análise (sem simular)
def familias(ocups, r=R_FAMILIA):
    """Componentes por ligação simples (Hamming ≤ r) entre ocupações distintas (o método de analysis/estat_comum.py)."""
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
                if a != b:
                    pai[a] = b
    return len({raiz(i) for i in range(n)})


# Lê os CSVs de uma semente e calcula todas as medidas da tabela do relatório (manipulação, matriz 2 × 2,
# ramificação, composição, obstáculos, inválidas, recordes). Não simula nada.
def resumo_semente(semente):
    pasta = os.path.join(SAIDA, f's{semente}')
    R = {'semente': semente}
    corpos = {}
    for b in ('TR', 'TR0'):
        run = os.path.join(RUNS, f'{b}_s{semente}')
        esc = json.load(open(os.path.join(pasta, f'{b}_escolha.json')))
        forma = {int(r['id']): r for r in ler_csv(os.path.join(pasta, f'{b}_forma.csv'))}
        cand = candidatos(run, esc['g_corte'])
        e1 = ler_csv(os.path.join(pasta, f'{b}_estagio1.csv'))
        e2 = ler_csv(os.path.join(pasta, f'{b}_estagio2.csv'))
        banco = e2 if b == 'TR' else ler_csv(os.path.join(pasta, 'TR0_banco.csv'))
        plana = e2 if b == 'TR0' else ler_csv(os.path.join(pasta, 'TR_plana.csv'))
        parede = ler_csv(os.path.join(pasta, f'{b}_banco_parede05.csv'))
        bk, pl, pw = por_id(banco), por_id(plana), por_id(parede)
        t5 = esc['top5']
        lista = []
        for i in t5:
            f = forma[i]; d = cand[i][2]
            vb = [r for r in bk[i]]; vp = [r for r in pl[i]]
            pes = [float(r['pes']) for r in vp if r['valido'] == '1']
            lista.append({
                'id': i, 'geracao_pop': cand[i][0], 'banco': media_nota(vb), 'plana': media_nota(vp),
                'banco_parede05': media_nota(pw[i]), 'treino_bruto': d.get('rawMean'), 'n_treino': d.get('nEval'),
                'ramificacao': float(f['ramificacao']), 'alt_comp': float(f['alt_comp']), 'voxels': int(f['voxels']),
                'frac_musculo': int(f['musculos']) / int(f['voxels']), 'frac_osso': int(f['osso']) / int(f['voxels']),
                'energia': float(f['energia']), 'pes_plana': mean(pes) if pes else 0.0,
                'obst_banco': mean(int(r['obst']) for r in vb), 'max_degrau': max(float(r['max_degrau']) for r in vb),
                'max_cerca': max(float(r['max_cerca']) for r in vb),
                'inval_banco': sum(r['valido'] == '0' for r in vb), 'inval_plana': sum(r['valido'] == '0' for r in vp),
            })
        corpos[b] = lista
        # Todas as silhuetas até o corte (descritivo da população inteira; não é a primária).
        reps_sil = {}
        for i in cand:
            reps_sil.setdefault(forma[i]['silhueta'], forma[i])
        todas = list(reps_sil.values())
        fam = familias([int(r['ocupacao_hex'], 16) for r in todas])
        # Inválidas por motivo: treino (log.csv, contadores acumulados até g_2B, GPU float) e análise (CPU double, todas as etapas deste braço).
        log = ler_csv(os.path.join(run, 'log.csv'))
        lc = next(r for r in log if int(r['generation']) == esc['g_corte'])
        ate = [r for r in log if int(r['generation']) <= esc['g_corte']]
        mot_cpu = Counter()
        for nome in [f'{b}_estagio1', f'{b}_estagio2', 'TR0_banco' if b == 'TR0' else 'TR_plana', f'{b}_banco_parede05']:
            for r in ler_csv(os.path.join(pasta, nome + '.csv')):
                if r['valido'] == '0':
                    mot_cpu[r['motivo']] += 1
        n_cpu = sum(len(ler_csv(os.path.join(pasta, nome + '.csv'))) for nome in
                    [f'{b}_estagio1', f'{b}_estagio2', 'TR0_banco' if b == 'TR0' else 'TR_plana', f'{b}_banco_parede05'])
        # Evolução da média bruta: por bloco de 50 gerações, a média do best_raw_mean (o melhor da geração, GPU float, com a
        # maldição do vencedor) e a mediana do raw_mean da população (lineage.csv), até a última geração (o corte é marcado).
        lin = ler_csv(os.path.join(run, 'lineage.csv'))
        porg = {}
        for r in lin:
            porg.setdefault(int(r['generation']), []).append(float(r['raw_mean']))
        blocos = []
        ultimo = int(log[-1]['generation'])
        for g0 in range(0, ultimo + 1, 50):
            gs = range(g0, min(g0 + 50, ultimo + 1))
            blocos.append({'de': g0, 'ate': gs[-1], 'melhor': mean(float(log[g]['best_raw_mean']) for g in gs),
                           'pop_mediana': mean(median(porg[g]) for g in gs if g in porg)})
        aud = [r for r in ler_csv(os.path.join(run, 'audit.csv')) if r['aceito'] == '1']
        rec_corte = [r for r in aud if int(r['generation']) <= esc['g_corte']]
        R[b] = {
            'g_corte': esc['g_corte'], 'n_individuos': esc['n_individuos'], 'n_silhuetas': esc['n_silhuetas'], 'top5': lista,
            'estagio1_nota_mediana': median(float(r['nota']) for r in e1),
            'estagio1_inval': sum(r['valido'] == '0' for r in e1), 'estagio1_n': len(e1),
            'ramif_todas_mediana': median(float(r['ramificacao']) for r in todas),
            'voxels_todas_mediana': median(int(r['voxels']) for r in todas),
            'osso_todas_mediana': median(int(r['osso']) / int(r['voxels']) for r in todas),
            'musc_todas_mediana': median(int(r['musculos']) / int(r['voxels']) for r in todas),
            'familias_r50': fam,
            'treino_sims': int(lc['evaluations']), 'treino_inval': int(lc['invalid_sims']),
            'treino_motivos': {k: int(lc[k]) for k in ('inv_nan', 'inv_explosao', 'inv_com', 'inv_voxel', 'inv_sem_corpo', 'inv_outro')},
            'treino_picos': int(lc['spike_sims']),
            'cpu_n': n_cpu, 'cpu_motivos': dict(mot_cpu),
            'genocidios': sum(r['event'] == 'genocidio' for r in ate),
            'frac_teto_mutacao': sum(abs(float(r['mutation_scale']) - TETO_MUTACAO) < 1e-9 for r in ate) / len(ate),
            'blocos': blocos,
            'recorde_corte': float(rec_corte[-1]['media_validacao']) if rec_corte else None,
            'recorde_corte_id': int(rec_corte[-1]['id']) if rec_corte else None,
            'recorde_final': float(aud[-1]['media_validacao']) if aud else None,
            'n_recordes': len(aud),
        }
    tr, tz = R['TR']['top5'], R['TR0']['top5']
    med = lambda L, k: median(x[k] for x in L)
    mea = lambda L, k: mean(x[k] for x in L)
    R['D_manipulacao'] = mea(tr, 'banco') - mea(tz, 'banco')
    R['primaria'] = {'TR': med(tr, 'ramificacao'), 'TR0': med(tz, 'ramificacao')}
    R['matriz'] = {'TR': {'banco': mea(tr, 'banco'), 'plana': mea(tr, 'plana')}, 'TR0': {'banco': mea(tz, 'banco'), 'plana': mea(tz, 'plana')}}
    R['S7'] = {b: median(x['banco_parede05'] / x['banco'] for x in R[b]['top5'] if x['banco'] > 0) for b in ('TR', 'TR0')}
    return R


# Formata um número para a tabela em Markdown (vírgula decimal; "—" se faltar).
def fmt(v, c=3):
    if v is None:
        return '—'
    if isinstance(v, str):
        return v
    if isinstance(v, int):
        return str(v)
    return f'{v:.{c}f}'.replace('.', ',')


# Imprime a tabela da régua (uma coluna TR e uma TR0 por semente), em Markdown; opcionalmente grava o JSON.
def relatorio(sementes, json_out=None):
    res = [resumo_semente(s) for s in sementes]
    if json_out:
        json.dump(res, open(json_out, 'w'), indent=1, ensure_ascii=False)
    cab = '| medida | ' + ' | '.join(f's{r["semente"]} TR | s{r["semente"]} TR0' for r in res) + ' |'
    sep = '|---|' + '---|---|' * len(res)
    print(cab); print(sep)

    # Imprime uma linha da tabela: aplica `f(r, braço)` a cada semente e braço, com "—" onde a medida não existe.
    def linha(rot, f, c=3):
        cel = []
        for r in res:
            for b in ('TR', 'TR0'):
                try:
                    cel.append(fmt(f(r, b), c))
                except (KeyError, ZeroDivisionError, ValueError, TypeError):  # StatisticsError é um ValueError
                    cel.append('—')
        print(f'| {rot} | ' + ' | '.join(cel) + ' |')
    med = lambda r, b, k: median(x[k] for x in r[b]['top5'])
    mea = lambda r, b, k: mean(x[k] for x in r[b]['top5'])
    linha('g_2B (corte)', lambda r, b: r[b]['g_corte'])
    linha('indivíduos / silhuetas até o corte', lambda r, b: f'{r[b]["n_individuos"]} / {r[b]["n_silhuetas"]}')
    linha('**manipulação**: média no banco (20 pistas) dos 5 [m]', lambda r, b: mea(r, b, 'banco'))
    linha('  média na pista plana (K = 10) dos 5 [m]', lambda r, b: mea(r, b, 'plana'))
    linha('**PRIMÁRIA**: ramificação (mediana dos 5)', lambda r, b: med(r, b, 'ramificacao'))
    linha('  ramificação, mediana de todas as silhuetas até o corte', lambda r, b: r[b]['ramif_todas_mediana'])
    linha('S1 pés no chão na plana (mediana dos 5)', lambda r, b: med(r, b, 'pes_plana'), 2)
    linha('S2 altura ÷ comprimento (mediana dos 5)', lambda r, b: med(r, b, 'alt_comp'), 2)
    linha('S3 voxels (mediana dos 5)', lambda r, b: int(med(r, b, 'voxels')))
    linha('S3 fração de músculo (mediana dos 5)', lambda r, b: med(r, b, 'frac_musculo'), 2)
    linha('S3 fração de osso (mediana dos 5)', lambda r, b: med(r, b, 'frac_osso'), 2)
    linha('S3 energia de manutenção (mediana dos 5)', lambda r, b: med(r, b, 'energia'), 4)
    linha('S3 voxels / músculo / osso, medianas de todas as silhuetas',
          lambda r, b: f'{int(r[b]["voxels_todas_mediana"])} / {fmt(r[b]["musc_todas_mediana"], 2)} / {fmt(r[b]["osso_todas_mediana"], 2)}')
    linha('S4 famílias de silhueta (r = 50) até o corte', lambda r, b: r[b]['familias_r50'])
    linha('S7 banco com parede × 0,5 ÷ banco (mediana dos 5)', lambda r, b: r['S7'][b], 2)
    linha('obstáculos vencidos no banco (média dos 5)', lambda r, b: mea(r, b, 'obst_banco'), 2)
    linha('maior degrau vencido no banco [cm] (máx. dos 5)', lambda r, b: 100 * max(x['max_degrau'] for x in r[b]['top5']), 1)
    linha('maior cerca vencida no banco [cm] (máx. dos 5)', lambda r, b: 100 * max(x['max_cerca'] for x in r[b]['top5']), 1)
    linha('razão de generalização banco ÷ treino (mediana dos 5)', lambda r, b: median(x['banco'] / x['treino_bruto'] for x in r[b]['top5'] if x['treino_bruto']), 2)
    linha('treino: inválidas / simulações até o corte [%]', lambda r, b: 100 * r[b]['treino_inval'] / r[b]['treino_sims'], 2)
    linha('treino: inválidas por voxel invertido', lambda r, b: r[b]['treino_motivos']['inv_voxel'])
    linha('treino: NaN / explosão / centro de massa / outro', lambda r, b: '{inv_nan} / {inv_explosao} / {inv_com} / {inv_outro}'.format(**r[b]['treino_motivos']))
    linha('treino: picos > 25 m/s [%]', lambda r, b: 100 * r[b]['treino_picos'] / r[b]['treino_sims'], 1)
    linha('análise CPU: inválidas / simulações', lambda r, b: f'{sum(r[b]["cpu_motivos"].values())} / {r[b]["cpu_n"]}')
    linha('genocídios até o corte', lambda r, b: r[b]['genocidios'])
    linha('fração das gerações com a mutação no teto (4,0)', lambda r, b: r[b]['frac_teto_mutacao'], 2)
    linha('recorde de validação no corte [m] (GPU float, 5 pistas)', lambda r, b: r[b]['recorde_corte'], 2)
    print()
    for r in res:
        print(f'semente {r["semente"]}: D (manipulação) = {fmt(r["D_manipulacao"])} m; primária TR {fmt(r["primaria"]["TR"])} × TR0 {fmt(r["primaria"]["TR0"])}; '
              f'matriz: TR banco {fmt(r["matriz"]["TR"]["banco"])} plana {fmt(r["matriz"]["TR"]["plana"])}; TR0 banco {fmt(r["matriz"]["TR0"]["banco"])} plana {fmt(r["matriz"]["TR0"]["plana"])}')
        for b in ('TR', 'TR0'):
            print(f'  {b} os 5: ' + '; '.join(f'id {x["id"]} (pop g{x["geracao_pop"]}): banco {fmt(x["banco"])}, plana {fmt(x["plana"])}, '
                                               f'ramif {fmt(x["ramificacao"])}, {x["voxels"]} vox, músc {fmt(x["frac_musculo"], 2)}, osso {fmt(x["frac_osso"], 2)}, '
                                               f'pés {fmt(x["pes_plana"], 2)}, parede05 {fmt(x["banco_parede05"])}, treino {fmt(x["treino_bruto"])} (n {x["n_treino"]}), '
                                               f'inv banco {x["inval_banco"]}/20, inv plana {x["inval_plana"]}/10' for x in r[b]['top5']))
            print(f'  {b} motivos CPU: {r[b]["cpu_motivos"]}; estágio 1: mediana {fmt(r[b]["estagio1_nota_mediana"])} m, inválidas {r[b]["estagio1_inval"]}/{r[b]["estagio1_n"]}')
            print(f'  {b} evolução (blocos de 50 gerações; melhor = média do best_raw_mean; pop = média da mediana do raw_mean):')
            print('    ' + ' · '.join(f'{x["de"]}–{x["ate"]}: {fmt(x["melhor"], 2)} / {fmt(x["pop_mediana"], 2)}' for x in r[b]['blocos']))
            print(f'  {b} recordes aceitos: {r[b]["n_recordes"]}; no corte {fmt(r[b]["recorde_corte"], 3)} (id {r[b]["recorde_corte_id"]}); final {fmt(r[b]["recorde_final"], 3)}')


def pistas_site(semente, n_pistas, threads, quantos=3):
    """Os `quantos` melhores de cada braço (TR: maior média no banco; TR0: maior média na plana) nas pistas PEQUENAS 1..n_pistas,
    calibradas e espelhadas: as únicas que o site (WASM, semente int de 32 bits) consegue gerar. Serve para escolher a
    `pista_sugerida` do manifesto do site. Grava runs/terreno_analise/s<semente>/site_pistas.csv e imprime a tabela."""
    pasta = os.path.join(SAIDA, f's{semente}')
    R = resumo_semente(semente)
    # Regra (declarada no relatório de 26/11): entre os 5 da régua, os que não são frágeis (≤ 10% de simulações inválidas no
    # banco e na plana: no site, um bicho desclassificado no meio da prova não mostra nada), pela nota no ambiente de treino.
    ok = lambda x: x['inval_banco'] <= 2 and x['inval_plana'] <= 1
    esc = {'TR': sorted([x for x in R['TR']['top5'] if ok(x)], key=lambda x: -x['banco'])[:quantos],
           'TR0': sorted([x for x in R['TR0']['top5'] if ok(x)], key=lambda x: -x['plana'])[:quantos]}
    linhas = {}
    for b, lista in esc.items():
        run = os.path.join(RUNS, f'{b}_s{semente}')
        cand = candidatos(run, R[b]['g_corte'])
        extra = ['--pistas', 'seeds:' + ','.join(str(j) for j in range(1, n_pistas + 1)), '--track-spec', 'calibrated', '--track-mirror', '1']
        for r in etapa(f'{b}_site_pistas', pasta, [cand[x['id']][1] for x in lista], os.path.join(run, 'config.txt'), extra, threads):
            linhas.setdefault(int(r['pista']), {})[(b, int(r['id']))] = r
    ids = [(b, x['id']) for b in ('TR', 'TR0') for x in esc[b]]
    print('| pista | ' + ' | '.join(f'{b} id {i}' for b, i in ids) + ' | média TR − média TR0 | inválidos |')
    print('|---|' + '---|' * (len(ids) + 2))
    for p in sorted(linhas):
        L = linhas[p]
        nt = mean(float(L[(b, i)]['nota']) for b, i in ids if b == 'TR')
        nz = mean(float(L[(b, i)]['nota']) for b, i in ids if b == 'TR0')
        inv = sum(L[k]['valido'] == '0' for k in ids)
        print(f'| {p} | ' + ' | '.join(fmt(float(L[k]['nota']), 2) + ('' if L[k]['valido'] == '1' else ' (inv.)') for k in ids) +
              f' | {fmt(nt - nz, 2)} | {inv} |')


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description='Régua do terreno TR × TR0 (ver o topo do arquivo).')
    sub = ap.add_subparsers(dest='cmd', required=True)
    s1 = sub.add_parser('simular'); s1.add_argument('--semente', type=int, required=True); s1.add_argument('--threads', type=int, default=3)
    s2 = sub.add_parser('relatorio'); s2.add_argument('--sementes', type=int, nargs='+', required=True); s2.add_argument('--json')
    s3 = sub.add_parser('site'); s3.add_argument('--semente', type=int, required=True); s3.add_argument('--pistas', type=int, default=20)
    s3.add_argument('--threads', type=int, default=3)
    a = ap.parse_args()
    if a.cmd == 'site':
        pistas_site(a.semente, a.pistas, a.threads)
    elif a.cmd == 'simular':
        if not os.path.exists(FERRAMENTA):
            sys.exit(f'falta a ferramenta {FERRAMENTA} (rode experiments/terreno_analise.sh, que a compila)')
        simular(a.semente, a.threads)
    else:
        relatorio(a.sementes, a.json)

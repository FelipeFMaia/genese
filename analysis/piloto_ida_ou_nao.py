#!/usr/bin/env python3
# =============================================================================
# piloto_ida_ou_nao.py — Critério de ida-ou-não da AUDITORIA_TERRENO_2 §4.3 (escala reduzida, CPU double)
# -----------------------------------------------------------------------------
# Pergunta: "os 5 melhores do TR na geração final precisam superar os 5 melhores da geração 10 nas pistas inéditas?"
# Para cada snapshot (população da geração G) de uma rodada com --track-per-gen:
#   estágio 1: cada genoma viável, 1 simulação (CPU double) na pista de banco nº 10 (`testTrackSeed(10)`), que o estágio 2 NÃO usa;
#   escolha: os 5 melhores de SILHUETAS DISTINTAS (silhouette_hash do lineage.csv da geração G);
#   estágio 2: esses 5 nas pistas de banco 0..9 (10 pistas inéditas, CPU double; o TrackSpec, o espelho e o detector vêm do config.txt).
# Saída: a média por corpo e a média dos 5, por snapshot. `--obstacles` avalia um TR0 (config plano) nas pistas COM obstáculos (a mesma
# TrackSpec calibrada, espelhada) para a comparação descritiva TR × TR0.
# Uso: python3 analysis/piloto_ida_ou_nao.py runs/TR_p11 <geração> [<geração> ...] [--obstacles] [--threads 4] [--max-estagio1 25]
#   (a geração final é a última do log.csv; o arquivo é population_gNNN.jsonl, ou population.jsonl para a final)
# Binário: CHECK_BIN (padrão ./build-cuda-coder/genese-gpu-check).
# =============================================================================
import csv, os, subprocess, sys, tempfile
from statistics import mean

BIN = os.environ.get('CHECK_BIN', './build-cuda-coder/genese-gpu-check')
TAG = 3 << 60  # kTrackTestTag; testTrackSeed(j) = TAG | (j + 1)


def seed(j): return TAG | (j + 1)


# Roda o genese-gpu-check (CPU) sobre os genomas do .jsonl nas pistas dadas e devolve as linhas do CSV de saída.
def check(jsonl, cfg, seeds, threads, obstacles):
    cmd = [BIN, jsonl, '--config', cfg, '--track-seeds', ','.join(str(s) for s in seeds), '--threads', str(threads), '--max', '1000']
    if obstacles: cmd += ['--track-spec', 'calibrated', '--track-mirror', '1']
    out = subprocess.run(cmd, capture_output=True, text=True, check=True).stdout
    return list(csv.DictReader(out.splitlines()))


# Escolhe, numa população salva, os melhores de silhuetas distintas (pela nota de uma pista de seleção) e mede
# cada um em várias pistas, para ver se o corpo anda para um lado só ou para os dois.
def snapshot(run, gen, final_gen, threads, obstacles, cap):
    pop = os.path.join(run, 'population.jsonl' if gen == final_gen else 'population_g%03d.jsonl' % gen)
    lines = [l for l in open(pop).read().splitlines() if '"genome":' in l]
    ids = [int(l.split('"id":')[1].split(',')[0]) for l in lines]
    sil = {}
    for r in csv.DictReader(open(os.path.join(run, 'lineage.csv'))):
        if int(r['generation']) == gen: sil[int(r['id'])] = r['silhouette_hash']
    cfg = os.path.join(run, 'config.txt')
    tmp = tempfile.mkdtemp()
    pj = os.path.join(tmp, 'pop.jsonl'); open(pj, 'w').write('\n'.join(lines[:cap]) + '\n')
    s1 = check(pj, cfg, [seed(10)], threads, obstacles)
    nota = {int(r['genoma']): float(r['nota_cpu']) for r in s1}
    ordem = sorted(nota, key=lambda k: -nota[k]); escolhidos, vistos = [], set()
    for k in ordem:
        h = sil.get(ids[k], 'id%d' % ids[k])
        if h in vistos or nota[k] <= 0 and len(escolhidos) >= 1: continue
        vistos.add(h); escolhidos.append(k)
        if len(escolhidos) == 5: break
    tj = os.path.join(tmp, 'top.jsonl'); open(tj, 'w').write('\n'.join(lines[k] for k in escolhidos) + '\n')
    s2 = check(tj, cfg, [seed(j) for j in range(10)], threads, obstacles)
    por = {}
    for r in s2: por.setdefault(int(r['genoma']), []).append(float(r['nota_cpu']))
    med = [mean(por[i]) for i in range(len(escolhidos))]
    inval = sum(1 for r in s2 if r['valido_cpu'] == '0')
    from collections import Counter
    motivos = Counter(r['motivo_cpu'] for r in s1 + s2 if r['valido_cpu'] == '0')  # inválidas por MOTIVO (CPU double; estágios 1 e 2)
    motivos_gpu = Counter(r['motivo_gpu'] for r in s1 + s2 if r['valido_gpu'] == '0')
    print(f'geração {gen}: estágio 1 ({len(nota)} genomas, pista {seed(10)}); escolhidos (ids) {[ids[k] for k in escolhidos]}; estágio-1 {[round(nota[k], 2) for k in escolhidos]}')
    print(f'   média no banco (10 pistas) por corpo: {[round(m, 3) for m in med]}  -> MÉDIA DOS 5: {mean(med):.4f} m   (inválidas no estágio 2: {inval}/{len(s2)})')
    print(f'   inválidas por motivo, estágios 1+2 ({len(s1) + len(s2)} simulações): CPU double {dict(motivos)}; GPU float {dict(motivos_gpu)}', flush=True)
    return mean(med), med


if __name__ == '__main__':
    av = sys.argv[1:]
    th = int(av[av.index('--threads') + 1]) if '--threads' in av else 4
    cap = int(av[av.index('--max-estagio1') + 1]) if '--max-estagio1' in av else 25
    for opt in ('--threads', '--max-estagio1'):  # tira a opção e o valor dela, para não virarem "gerações"
        if opt in av: del av[av.index(opt):av.index(opt) + 2]
    args = [a for a in av if not a.startswith('--')]
    run, gens = args[0], [int(g) for g in args[1:]]
    rows = list(csv.DictReader(open(os.path.join(run, 'log.csv'))))
    final = int(rows[-1]['generation'])
    res = {}
    for g in gens: res[g] = snapshot(run, final if g > final else g, final, th, '--obstacles' in sys.argv, cap)
    if len(gens) == 2:
        a, b = res[gens[0]][0], res[gens[1]][0]
        print(f'\nCRITÉRIO (geração {gens[1]} > geração {gens[0]}): {b:.4f} > {a:.4f} ? {"SIM (ida)" if b > a else "NÃO (não lançar)"}')

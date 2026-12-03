#!/usr/bin/env python3
# =============================================================================
# custo_computacional.py — "Quanto custou": soma o trabalho de TODAS as rodadas a partir dos runs/*/log.csv
# -----------------------------------------------------------------------------
#   python3 analysis/custo_computacional.py                 # imprime a tabela e grava web/data/custo.json
#   python3 analysis/custo_computacional.py --sem-json      # só imprime
#
# De onde vêm os números (nada é copiado à mão; rode de novo e eles se atualizam):
#   - rodadas      = pastas runs/<nome>/ de profundidade 1 que têm log.csv (as pastas "bin_*", "_fumaca", "_invalidos" e os
#                    resultados de análise não têm log.csv de rodada, então ficam de fora sozinhos). Rodadas AINDA EM ANDAMENTO
#                    entram com o que já gravaram (o JSON diz quantas são);
#   - gerações     = nº de linhas do log.csv das rodadas de evolução (as que têm a coluna `generation`). Os zoológicos (MAP-Elites,
#                    colunas evaluations,filled,...) não têm gerações: contam em avaliações e tempo, não em gerações;
#   - avaliações   = coluna `evaluations` da ÚLTIMA linha (acumulada): cada avaliação é UMA simulação completa de um bicho
#                    (20 s simulados). É o número de simulações, e não de bichos distintos: nas rodadas de terreno o mesmo bicho
#                    é reavaliado em pistas diferentes, e o AFPO reavalia sobreviventes;
#   - processamento= coluna `seconds` da última linha: o tempo de RELÓGIO de cada rodada (uma rodada por vez usa 1 CPU + a GPU, e duas
#                    rodavam ao mesmo tempo), somado entre as rodadas. É "tempo de máquina", e não o calendário (a campanha durou
#                    menos dias porque havia rodadas em paralelo). Se o `seconds` voltar a zero no meio (retomada de uma rodada),
#                    o trecho antes da retomada é somado;
#   - vida simulada= avaliações × duração de cada rodada (`duration=` do config.txt; 20 s, e 6 s numa rodada antiga) — quanto
#                    tempo de vida os bichos viveram, somado.
# Saída: web/data/custo.json (lido pela abertura do site), com a data do cálculo e a lista das rodadas em andamento.
# =============================================================================
import csv, glob, json, os, sys, time

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RUNS = os.path.join(RAIZ, 'runs')
SAIDA = os.path.join(RAIZ, 'web', 'data', 'custo.json')
HARDWARE = 'notebook com i5-7300HQ (4 núcleos) + GTX 1050 (4 GB)'

# Famílias (prefixo do nome da rodada → rótulo), na ordem em que o projeto andou. O que não casar vai para "outras".
FAMILIAS = [
    ('E2_', 'E2: operadores do professor × algoritmo'),
    ('LG_', 'Campanha longa (até 1.500 gerações)'),
    ('RE_', 'Reavaliação dos sobreviventes'), ('SH_', 'Queda radial (forma)'),
    ('TR', 'Terreno com obstáculos (TR × TR0)'),
    ('SENS', 'Sentidos: coevolução corpo + cérebro'), ('CF_', 'Corpo fixo: cego × com cérebro'), ('CFB', 'Corpo fixo, corpos bons (cego × cérebro)'),
    ('I2', 'Evolução incremental'), ('I3', 'Evolução incremental'), ('I4', 'Evolução incremental'),
    ('C2_', 'Evolução incremental'), ('C3_', 'Evolução incremental'), ('C4_', 'Evolução incremental'),   # controles do incremental
    ('F_', 'Evolução incremental'), ('T1_', 'Evolução incremental'),                                       # "tudo junto" e extensão
    ('NAT_', 'Natureza: corpos desenhados à mão'),
    ('zoo', 'Zoológico (MAP-Elites)'),
]


def familia(nome):
    for pre, rot in FAMILIAS:
        if nome.startswith(pre):
            return rot
    return 'Outras (pilotos, calibrações, passos 1 a 5, custos)'


def duracao(cfg):
    if os.path.exists(cfg):
        for ln in open(cfg):
            if ln.startswith('duration='):
                return float(ln.split('=', 1)[1])
    return 20.0


def processar(log):
    """(nº de linhas, avaliações, segundos, tem coluna generation) de um log.csv."""
    with open(log, newline='') as f:
        rows = list(csv.DictReader(f))
    if not rows:
        return None
    gens = 'generation' in rows[0]
    ev = int(float(rows[-1]['evaluations']))
    # segundos: soma dos trechos (a coluna é acumulada; uma retomada pode zerá-la)
    seg, ant = 0.0, 0.0
    for r in rows:
        s = float(r['seconds'])
        if s < ant:        # reiniciou
            seg += ant
        ant = s
    seg += ant
    return len(rows), ev, seg, gens


def main():
    json_out = '--sem-json' not in sys.argv
    por_fam, rodadas = {}, []
    ini = fim = None
    for log in sorted(glob.glob(os.path.join(RUNS, '*', 'log.csv'))):
        nome = os.path.basename(os.path.dirname(log))
        p = processar(log)
        if p is None:
            continue
        n, ev, seg, gens = p
        dur = duracao(os.path.join(os.path.dirname(log), 'config.txt'))
        t0 = os.path.getmtime(os.path.join(os.path.dirname(log), 'config.txt')) if os.path.exists(os.path.join(os.path.dirname(log), 'config.txt')) else os.path.getctime(log)
        t1 = os.path.getmtime(log)
        ini = t0 if ini is None else min(ini, t0)
        fim = t1 if fim is None else max(fim, t1)
        rodadas.append({'nome': nome, 'geracoes': n if gens else 0, 'avaliacoes': ev, 'segundos': seg, 'duracao': dur, 'zoologico': not gens})
        f = por_fam.setdefault(familia(nome), {'familia': familia(nome), 'rodadas': 0, 'geracoes': 0, 'avaliacoes': 0, 'segundos': 0.0, 'vida_s': 0.0})
        f['rodadas'] += 1; f['geracoes'] += n if gens else 0; f['avaliacoes'] += ev; f['segundos'] += seg; f['vida_s'] += ev * dur

    # rodadas em andamento: o log foi escrito nos últimos 15 minutos
    agora = time.time()
    andamento = [r['nome'] for r in rodadas if agora - os.path.getmtime(os.path.join(RUNS, r['nome'], 'log.csv')) < 900]

    tot = {
        'rodadas': len(rodadas),
        'geracoes': sum(r['geracoes'] for r in rodadas),
        'avaliacoes': sum(r['avaliacoes'] for r in rodadas),
        'segundos_de_maquina': sum(r['segundos'] for r in rodadas),
        'vida_simulada_s': sum(r['avaliacoes'] * r['duracao'] for r in rodadas),
    }
    tot['dias_de_maquina'] = tot['segundos_de_maquina'] / 86400
    tot['dias_de_vida_simulada'] = tot['vida_simulada_s'] / 86400
    tot['anos_de_vida_simulada'] = tot['dias_de_vida_simulada'] / 365.25
    fams = sorted(por_fam.values(), key=lambda f: -f['segundos'])
    for f in fams:
        f['dias_de_maquina'] = f['segundos'] / 86400
        f['dias_de_vida_simulada'] = f['vida_s'] / 86400
        f['segundos'] = round(f['segundos']); f['vida_s'] = round(f['vida_s'])

    d0, d1 = time.strftime('%d/%m/%Y', time.localtime(ini)), time.strftime('%d/%m/%Y', time.localtime(fim))
    print(f'{tot["rodadas"]} rodadas ({len(andamento)} em andamento), {tot["geracoes"]:,} gerações, {tot["avaliacoes"]:,} avaliações (simulações de 20 s)'.replace(',', '.'))
    print(f'{tot["dias_de_maquina"]:.1f} dias de máquina; {tot["dias_de_vida_simulada"]:.0f} dias ({tot["anos_de_vida_simulada"]:.2f} anos) de vida simulada; de {d0} a {d1}')
    for f in fams:
        print(f'  {f["familia"]:<62} {f["rodadas"]:>3} rod. {f["geracoes"]:>7} ger. {f["avaliacoes"]:>9} aval. {f["dias_de_maquina"]:>6.2f} d')
    if json_out:
        out = {'versao': 1, 'gerado_por': 'analysis/custo_computacional.py', 'calculado_em': time.strftime('%Y-%m-%d %H:%M', time.localtime(agora)),
               'periodo': {'de': d0, 'ate': d1}, 'hardware': HARDWARE, 'em_andamento': andamento, 'total': tot, 'familias': fams,
               'metodo': 'Soma dos runs/*/log.csv (ver o cabeçalho de analysis/custo_computacional.py). Avaliação = uma simulação completa de um bicho; dias de máquina = soma do tempo de relógio das rodadas (havia rodadas em paralelo, então o calendário foi menor).'}
        os.makedirs(os.path.dirname(SAIDA), exist_ok=True)
        with open(SAIDA, 'w') as f:
            json.dump(out, f, ensure_ascii=False, indent=1)
        print('→', os.path.relpath(SAIDA, RAIZ))


if __name__ == '__main__':
    main()

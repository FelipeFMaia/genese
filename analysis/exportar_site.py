#!/usr/bin/env python3
# =============================================================================
# exportar_site.py — Copia os GENOMAS dos campeões de runs/ para um arquivo de dados do site
# -----------------------------------------------------------------------------
# O site (web/) não lê runs/ (que não vai para o git): ele lê arquivos pequenos e versionados em web/data/.
# Este script faz a ponte, de forma reprodutível e auditável:
#
#   python3 analysis/exportar_site.py                                   # E2, campanha longa e queda radial
#   python3 analysis/exportar_site.py --manifesto experiments/site_campeoes_terreno.json \
#                                     --saida web/data/campeoes_terreno.json         # campeões do terreno (TR × TR0)
#
# Para cada rodada do manifesto, ele escolhe UM indivíduo por uma regra explícita e grava o genoma completo
# junto com a ORIGEM (rodada, id, geração da população) e a nota medida. A regra, por "csv":
#   - "melhor_estavel" (padrão, CSVs da reavaliação S2-f): maior média K = 10 (CPU em double, o mesmo código
#     que o navegador roda em WebAssembly) entre os indivíduos de CV < 5% e sem avaliação inválida. A nota que o
#     site mostra é a n0 (avaliação exata), que aparece também no arquivo para conferência.
#   - "recorde" (rodadas do terreno, "fonte": "recorde"): o último recorde ACEITO no audit.csv (a média nas 5 pistas
#     de validação); o genoma vem da população salva ou do best.jsonl.
#   - "lista" (terreno, a partir de 26/11, "fonte": "lista"): os bichos listados um a um no manifesto ("bichos": rodada, id,
#     geração da população, notas medidas pela análise da régua em CPU double). Permite vários bichos da mesma rodada.
# O que vale para avaliar o bicho (regra de velocidade, pista, espelho) é lido do config.txt da rodada, de modo
# que o site simule EXATAMENTE como a evolução simulou (as "armadilhas" de config que já mordemos 3 vezes).
#
# Os genomas são gravados em JSON compacto, com os doubles na forma "mais curta que volta exata" (repr do Python):
# o C++ lê com strtod e obtém o MESMO double (a ida e volta é exata).
# =============================================================================
import argparse, csv, glob, json, os, re, sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def ler_csv(p):
    with open(p, newline='') as f:
        return list(csv.DictReader(f))


def ler_config(run_dir):
    """config.txt (chave=valor) → dict de strings."""
    cfg = {}
    with open(os.path.join(run_dir, 'config.txt')) as f:
        for ln in f:
            if '=' in ln:
                k, v = ln.rstrip('\n').split('=', 1)
                cfg[k] = v
    return cfg


def avaliacao_do_config(cfg):
    """Como o site deve simular o bicho para reproduzir a avaliação da rodada (ver wasm/live.cpp)."""
    av = {
        'grade': int(cfg.get('grid', 10)),
        'duracao': float(cfg.get('duration', 20)),
        'regra_velocidade': 'v2' if cfg.get('speedRule') == 'v2' else 'legacy',
        'pista': None,
    }
    if cfg.get('world') == 'track' or cfg.get('trackPerGen') == '1':
        if cfg.get('trackFlat') == '1':
            # Treino em pista PLANA espelhada (TR0): o WASM não tem a pista plana; o chão é o mesmo da planície.
            av['pista'] = {'tipo': 'plana', 'espelhada': cfg.get('trackMirror') == '1'}
        else:
            # A TrackSpec calibrada (24/11) tem os limites abaixo; qualquer outra é a "padrão" (wasm/live.cpp).
            calibrada = abs(float(cfg.get('trackSpec.stepMax', 0)) - 0.279) < 1e-9 and abs(float(cfg.get('trackSpec.holeMax', 0)) - 0.593) < 1e-9
            espelhada = cfg.get('trackMirror') == '1'
            spec = ('calibrada' if calibrada else 'padrao') if not espelhada else ('calibrada-espelhada' if calibrada else 'espelhada')
            av['pista'] = {'tipo': 'obstaculos', 'trackSpec': spec}
    if cfg.get('brainOn') == '1':
        av['cerebro'] = True  # a rodada tinha cérebro (controle de nível 2); o genoma carrega o bloco "brain" e o WASM o monta sozinho
    return av


def achar_genoma(run_dir, ident, ger_pop=None):
    """Procura o genoma de `ident` na população salva da geração `ger_pop`, depois nas outras e no best.jsonl."""
    cand = []
    if ger_pop is not None:
        cand.append(os.path.join(run_dir, 'population_g%03d.jsonl' % ger_pop))
    cand += [os.path.join(run_dir, 'population.jsonl')]
    cand += sorted(glob.glob(os.path.join(run_dir, 'population_g*.jsonl')))
    cand += [os.path.join(run_dir, 'best.jsonl')]
    for p in cand:
        if not os.path.exists(p):
            continue
        with open(p) as f:
            for ln in f:
                if f'"id":{ident},' not in ln:
                    continue
                d = json.loads(ln)
                if d.get('id') == ident and 'genome' in d:
                    return d['genome'], os.path.basename(p), d
    raise SystemExit(f'genoma do id {ident} não encontrado em {run_dir}')


def escolher_estavel(run_dir, csv_nome, crit):
    """Regra 'melhor_estavel': maior média S2-f entre os de CV baixo e sem inválidos."""
    rs = ler_csv(os.path.join(run_dir, csv_nome))
    ok = [r for r in rs if float(r['cv']) < crit['cv_max'] and float(r['frac_invalidos']) <= crit['frac_invalidos_max']]
    if not ok:
        return None
    return max(ok, key=lambda r: float(r['media']))


def media_csv(caminho, ident, coluna='nota'):
    """Média da nota de `ident` num CSV de análise do terreno_cpu (id,pista,k,nota,valido,...): uma simulação INVÁLIDA conta 0,
    como nas tabelas dos relatórios. Devolve (média, nº de simulações, nº de válidas)."""
    rs = [r for r in ler_csv(caminho) if int(r['id']) == ident]
    if not rs:
        raise SystemExit(f'id {ident} não está em {caminho}')
    notas = [float(r[coluna]) if r['valido'] == '1' else 0.0 for r in rs]
    return sum(notas) / len(notas), len(rs), sum(1 for r in rs if r['valido'] == '1')


def semente_da_rodada(nome):
    """'LG_lim_s17' → 17 (o piloto do terreno se chama 'TR_p11': aceita _s ou _p antes do número)."""
    m = re.search(r'_[sp](\d+)$', nome)
    return int(m.group(1)) if m else None


# Lê o manifesto de campeões (experiments/site_campeoes*.json) e, para cada rodada de runs/, escolhe o campeão ESTÁVEL
# (CV e fração de inválidos dentro do critério, no CSV da reavaliação S2-f), o último recorde aceito (rodadas do
# terreno) ou os bichos listados um a um; acha o genoma, confere os voxels e escreve web/data/campeoes.json
# (genoma + origem + nota medida + como simular).
def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--manifesto', default=os.path.join(RAIZ, 'experiments', 'site_campeoes.json'))
    ap.add_argument('--saida', default=os.path.join(RAIZ, 'web', 'data', 'campeoes.json'))
    ap.add_argument('--runs', default=os.path.join(RAIZ, 'runs'))
    a = ap.parse_args()

    man = json.load(open(a.manifesto))
    crit = man.get('criterio', {'cv_max': 0.05, 'frac_invalidos_max': 0.0})
    destaques = man.get('destaques', {})
    saida = []
    for g in man['grupos']:
        for rodada in ([] if g.get('fonte') == 'lista' else g['rodadas']):  # os grupos 'lista' vêm depois
            rd = os.path.join(a.runs, rodada)
            if not os.path.isdir(rd):
                print(f'AVISO: {rodada} não existe em {a.runs}; pulada', file=sys.stderr)
                continue
            cfg = ler_config(rd)
            c = {
                'chave': rodada, 'rodada': rodada, 'experimento': g['experimento'], 'braco': g['braco'],
                'semente': semente_da_rodada(rodada), 'destaque': destaques.get(rodada),
                'avaliacao': avaliacao_do_config(cfg),
            }
            if g.get('fonte') == 'recorde':
                # Rodadas do terreno: o último recorde aceito (média nas pistas de validação, GPU float).
                aud = [r for r in ler_csv(os.path.join(rd, 'audit.csv')) if r['aceito'] == '1']
                if not aud:
                    print(f'AVISO: {rodada} ainda sem recorde aceito; pulada', file=sys.stderr)
                    continue
                r = aud[-1]
                ident = int(r['id'])
                genoma, arq, reg = achar_genoma(rd, ident)
                c.update({'id': ident, 'geracao_pop': None, 'arquivo_genoma': arq, 'geracao_recorde': int(r['generation']),
                          'voxels': reg.get('voxels'), 'musculos': reg.get('muscles'), 'osso': reg.get('rigid'),
                          'nota_validacao': float(r['media_validacao']),
                          'fonte_nota': f'runs/{rodada}/audit.csv (média nas 5 pistas de validação, avaliador {cfg.get("validationEvaluator", "?")})'})
            else:
                r = escolher_estavel(rd, g['csv'], crit)
                if r is None:
                    print(f'AVISO: {rodada} sem indivíduo estável em {g["csv"]}; pulada', file=sys.stderr)
                    continue
                ident, ger = int(r['id']), int(r['ger_pop'])
                genoma, arq, reg = achar_genoma(rd, ident, ger)
                if reg.get('voxels') is not None and int(r['voxels']) != int(reg['voxels']):
                    raise SystemExit(f'{rodada} id {ident}: voxels do CSV ({r["voxels"]}) ≠ os do genoma salvo ({reg["voxels"]})')
                c.update({'id': ident, 'geracao_pop': ger, 'arquivo_genoma': arq,
                          'voxels': int(r['voxels']), 'musculos': int(r['musculos']), 'osso': reg.get('rigid'),
                          'nota_n0': float(r['n0']), 'nota_media_s2f': float(r['media']), 'cv': float(r['cv']),
                          'fonte_nota': f'runs/{rodada}/{g["csv"]} (S2-f, K = 10, CPU em double)'})
                if r.get('pes_cpu'):
                    c['pes'] = float(r['pes_cpu'])
            c['genoma'] = genoma
            saida.append(c)
            print(f'{rodada:14s} id {c["id"]:>6d}  {c.get("nota_n0", c.get("nota_validacao")):7.3f} m  {c["voxels"]} voxels', file=sys.stderr)

    # Grupos "lista" (terreno, 26/11): bichos ESCOLHIDOS um a um pela análise da régua (analysis/terreno_campanha.py), vários
    # por rodada. Cada item do manifesto traz rodada, id, geração da população salva e as notas medidas em CPU double (banco
    # de 20 pistas inéditas, pista plana K = 10 e, se houver, a pista sugerida do site). A chave inclui o id (única).
    for g in man['grupos']:
        if g.get('fonte') != 'lista':
            continue
        for b in g['bichos']:
            rodada, ident, ger = b['rodada'], int(b['id']), b.get('geracao_pop')
            rd = os.path.join(a.runs, rodada)
            if not os.path.isdir(rd):
                print(f'AVISO: {rodada} não existe em {a.runs}; pulada', file=sys.stderr)
                continue
            cfg = ler_config(rd)
            genoma, arq, reg = achar_genoma(rd, ident, ger)
            # Notas medidas pela análise: ou escritas no manifesto, ou CALCULADAS aqui do CSV (`banco_csv`, `plana_csv`, relativos
            # à pasta indicada em `csv_dir` do grupo; a média conta inválida como 0, como nos relatórios).
            extra = {}
            if 'banco_csv' in b:
                m, n, v = media_csv(os.path.join(a.runs, g['csv_dir'], b['banco_csv']), ident)
                b['nota_banco'], extra['banco_simulacoes'], extra['banco_validas'] = round(m, 4), n, v
            if 'plana_csv' in b:
                b['nota_plana'] = round(media_csv(os.path.join(a.runs, g['csv_dir'], b['plana_csv']), ident)[0], 4)
            c = {'chave': f'{rodada}_id{ident}', 'rodada': rodada, 'experimento': g['experimento'], 'braco': g['braco'],
                 'semente': semente_da_rodada(rodada), 'destaque': b.get('destaque'), 'avaliacao': avaliacao_do_config(cfg),
                 'id': ident, 'geracao_pop': ger, 'arquivo_genoma': arq,
                 'voxels': reg.get('voxels'), 'musculos': reg.get('muscles'), 'osso': reg.get('rigid'),
                 'nota_banco': b['nota_banco'], 'nota_plana': b.get('nota_plana'),
                 'pista_sugerida_nota': b.get('pista_sugerida_nota'),
                 'fonte_nota': b.get('fonte_nota', 'analysis/terreno_campanha.py (CPU double)'),
                 'genoma': genoma}
            c.update(extra)
            saida.append(c)
            print(f'{rodada:14s} id {ident:>6d}  banco {b["nota_banco"]:7.3f} m  {c["voxels"]} voxels', file=sys.stderr)

    out = {'versao': 1, 'gerado_por': 'analysis/exportar_site.py', 'manifesto': os.path.relpath(a.manifesto, RAIZ),
           'criterio': crit, 'campeoes': saida}
    if man.get('pista_sugerida'):
        out['pista_sugerida'] = man['pista_sugerida']  # semente da pista que a corrida usa na pré-seleção (escolha editorial)
    os.makedirs(os.path.dirname(a.saida), exist_ok=True)
    with open(a.saida, 'w') as f:
        json.dump(out, f, ensure_ascii=False, separators=(',', ':'))
    print(f'{len(saida)} campeões → {os.path.relpath(a.saida, RAIZ)} ({os.path.getsize(a.saida) / 1024:.0f} kB)', file=sys.stderr)


if __name__ == '__main__':
    main()

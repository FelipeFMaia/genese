#!/usr/bin/env python3
# =============================================================================
# exportar_trilha.py — A "trilha dos recordistas" de uma rodada, para a linha do tempo da abertura do site
# -----------------------------------------------------------------------------
#   python3 analysis/exportar_trilha.py                       # LG_lim_s17 → web/data/trilha_LG_lim_s17.json
#   python3 analysis/exportar_trilha.py --rodada LG_lim_s15 --id 40123
#
# O que é a trilha: o `best.jsonl` guarda, a cada geração, o MELHOR indivíduo (com o genoma). Seguindo as gerações
# e ficando só com os momentos em que o recorde de nota SUBIU, temos a sequência de recordistas: do bloco aleatório
# da geração 0 até o campeão final. É uma linha do tempo honesta da rodada ("quem era o melhor em cada fase"),
# mas NÃO é a árvore genealógica direta do campeão: a linhagem de pai para filho do campeão se quebra
# assim que aparece um indivíduo criado por "síntese" (o operador de predação por síntese do professor: o pior da
# população é substituído pelo consenso dela), que não tem pai. O arquivo registra essa cadeia direta à parte
# (`cadeia_direta`) para o site poder dizer isso com todas as letras.
#
# A nota de cada recordista é a nota da EVOLUÇÃO (avaliada na GPU, em float, uma vez): a mesma que o algoritmo
# usou para escolher. Não é a nota confirmada na CPU (essa só existe para o campeão final: campeoes.json).
#
# Marcos (os cartões com miniatura na abertura): o primeiro recordista, todo recordista cuja nota é pelo menos
# 25% maior que a do marco anterior, e o último.
# =============================================================================
import argparse, csv, json, os

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


# Monta a trilha que a abertura do site anima: os recordistas de uma rodada (best.jsonl) que melhoram ≥ 25% sobre o
# marco anterior (mais o primeiro e o último) e a cadeia direta de pais do campeão final, lida de lineage.csv.
# Grava web/data/trilha_*.json.
def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--rodada', default='LG_lim_s17')
    ap.add_argument('--id', type=int, default=38418, help='id do campeão final (para a cadeia direta)')
    ap.add_argument('--runs', default=os.path.join(RAIZ, 'runs'))
    ap.add_argument('--saida', default=None)
    a = ap.parse_args()
    rd = os.path.join(a.runs, a.rodada)
    saida = a.saida or os.path.join(RAIZ, 'web', 'data', f'trilha_{a.rodada}.json')

    # 1) Recordistas: cada vez que o id do melhor muda E a nota passa a maior já vista.
    recordes, ultimo, melhor = [], None, -1.0
    total_ger = 0
    for ln in open(os.path.join(rd, 'best.jsonl')):
        d = json.loads(ln)
        total_ger = d['generation'] + 1
        if d['id'] != ultimo:
            ultimo = d['id']
            if d['fitness'] > melhor + 1e-9:
                melhor = d['fitness']
                recordes.append({
                    'geracao': d['generation'], 'id': d['id'], 'nota_evolucao': d['fitness'], 'voxels': d['voxels'],
                    'origem': d['origin'], 'pai': d['parent'], 'genoma': d['genome'],
                })

    # 2) Marcos: o 1º, os que melhoram >= 25% sobre o marco anterior, e o último.
    marcos, ref = [], None
    for i, r in enumerate(recordes):
        if ref is None or r['nota_evolucao'] >= ref * 1.25 or i == len(recordes) - 1:
            marcos.append(i)
            ref = r['nota_evolucao']

    # 3) Cadeia direta do campeão final (pai → pai → ...), até quebrar (origem sem pai: síntese, imigrante, aleatório).
    pai, origem, ger = {}, {}, {}
    for r in csv.DictReader(open(os.path.join(rd, 'lineage.csv'))):
        i = int(r['id'])
        if i not in pai:
            pai[i], origem[i], ger[i] = int(r['parent_id']), r['origin'], int(r['generation'])
    cadeia, i = [], a.id
    while i in pai:
        cadeia.append({'id': i, 'geracao_entrada': ger[i], 'origem': origem[i]})
        if pai[i] < 0:
            break
        i = pai[i]

    out = {
        'versao': 1, 'gerado_por': 'analysis/exportar_trilha.py', 'rodada': a.rodada, 'campeao_id': a.id,
        'geracoes_total': total_ger, 'marcos': marcos, 'recordistas': recordes, 'cadeia_direta': cadeia,
        'fonte': f'runs/{a.rodada}/best.jsonl (recordistas) e lineage.csv (cadeia direta)',
    }
    with open(saida, 'w') as f:
        json.dump(out, f, ensure_ascii=False, separators=(',', ':'))
    print(f'{len(recordes)} recordistas, {len(marcos)} marcos, cadeia direta: {[(c["id"], c["origem"]) for c in cadeia]}')
    print(f'→ {os.path.relpath(saida, RAIZ)} ({os.path.getsize(saida) / 1024:.0f} kB)')


if __name__ == '__main__':
    main()

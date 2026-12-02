#!/usr/bin/env python3
# =============================================================================
# verificar_ciencia.py — Confere, mecanicamente, que os números da página Ciência estão nos relatórios citados
# -----------------------------------------------------------------------------
#   python3 analysis/verificar_ciencia.py [web/data/ciencia.json ...]
#
# A página Ciência (web/ciencia/) desenha gráficos a partir de web/data/ciencia.json. Cada número ali é uma CÓPIA,
# como texto, de um relatório em docs/ (o campo `fonte`). Este script impede o erro mais comum (um dígito trocado ao
# transcrever) e a invenção de números:
#   - série de pontos / barras "linha": todos os valores (e a mediana) têm de aparecer, na mesma ordem, NUMA mesma
#     linha do documento citado (as tabelas dos relatórios têm uma linha por série);
#   - halteres: idem, na linha da semente (`ancora`, ex.: "| s14 |");
#   - barras "soltos", destaques e `citados`: cada texto tem de aparecer no documento;
#   - `estatistica`: todo número decimal citado ali tem de aparecer no documento;
#   - (2/12) `leitura`: se a seção tem `fonte_leitura`, todo número decimal escrito na leitura (a prosa) tem de aparecer nesse documento;
#   - (2/12) aritmética: o traço de "mediana" de uma série de pontos tem de SER a mediana (ou, se o rótulo é "média", a média) dos
#     valores, até o arredondamento do relatório; e o documento citado e a seção `fonte.secao` (quando começa com §) têm de existir;
#   - (2/12) `web/data/cartas.json` (as cartas do "Escolha seu competidor"): nenhuma carta pode trazer número de desempenho
#     (metros, %, notas) no nome, apelido ou descrição, e toda chave tem de existir nos arquivos de campeões listados;
#   - (2/12) `web/data/custo.json` ("Quanto custou"): o total tem de ser a soma das famílias e as contas derivadas (dias, anos) têm de bater.
# O documento é normalizado (sem **, sem crases) e os números são casados por "palavra": 0,5 não casa com 10,55.
# Sai com código ≠ 0 se algo não bater. Não verifica a prosa (leitura/lead), que só interpreta; verifica os números.
# =============================================================================
import json, os, re, statistics, sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOCS = os.path.join(RAIZ, 'docs')
_cache = {}
erros, ok = [], 0


# Linhas de um documento de docs/ sem negrito nem crases (com cache), prontas para a conferência dos números.
def linhas_do_doc(nome):
    if nome not in _cache:
        txt = open(os.path.join(DOCS, nome), encoding='utf-8').read().replace('**', '').replace('`', '')
        _cache[nome] = txt.split('\n')
    return _cache[nome]


def token_re(t):
    """Casa o texto `t` como 'palavra' numérica: sem dígito (ou vírgula decimal) colado antes ou depois."""
    # vírgula DECIMAL (entre dígitos) conta como colada; a vírgula de pontuação ("p = 0,394, δ = ...") não.
    return re.compile(r'(?<!\d)(?<!\d,)' + re.escape(t) + r'(?!\d)(?!,\d)')


def em_ordem(linha, tokens, desde=0):
    """Os tokens aparecem na linha, em ordem? Devolve True/False."""
    pos = desde
    for t in tokens:
        m = token_re(t).search(linha, pos)
        if not m:
            return False
        pos = m.end()
    return True


def erro(msg):
    erros.append(msg)
    print('  ERRO:', msg)


def conferir_linha(doc, tokens, extra=(), prefixo=None, rotulo=''):
    """Algum linha do doc (opcionalmente contendo `prefixo`) tem os tokens em ordem E os `extra` em qualquer posição?"""
    global ok
    for ln in linhas_do_doc(doc):
        if prefixo and prefixo not in ln:
            continue
        if em_ordem(ln, tokens) and all(token_re(e).search(ln) for e in extra):
            ok += 1
            return
    erro(f'{rotulo}: não achei {tokens} (+ {list(extra)}) numa mesma linha de {doc}')


# Confere que cada texto (ou número) de `textos` aparece em algum lugar do documento.
def conferir_solto(doc, textos, rotulo=''):
    global ok
    corpo = '\n'.join(linhas_do_doc(doc))
    for t in textos:
        if (token_re(t).search(corpo) if re.fullmatch(r'[−\-+]?[\d.,]+', t) else t in corpo):
            ok += 1
        else:
            erro(f'{rotulo}: "{t}" não aparece em {doc}')


def numeros_da_estatistica(txt):
    # números decimais (com vírgula) citados no texto; "U = 2" (inteiro) não entra
    return re.findall(r'[−+]?\d+,\d+', txt)


# Confere que todo número decimal citado na frase de estatística do painel aparece no documento-fonte.
def conferir_estatistica(painel):
    if 'estatistica' not in painel:
        return
    nums = [n.lstrip('+') for n in numeros_da_estatistica(painel['estatistica'])]
    conferir_solto(painel['fonte']['doc'], nums, f'estatística de "{painel["titulo"]}"')


def num(t):
    return float(t.replace('−', '-').replace(',', '.'))


def casas(t):
    return len(t.split(',')[1]) if ',' in t else 0


def conferir_aritmetica(ln, rotulo):
    """O traço (`mediana`) é mesmo a mediana (ou a média, se `rotulo_mediana` for "média") dos valores? Tolerância: 1,01 unidade da última
    casa do relatório (o relatório arredondou a conta dele; para n par a mediana é a média dos dois do meio)."""
    global ok
    if 'mediana' not in ln:
        return
    v = [num(t) for t in ln['valores']]
    media = ln.get('rotulo_mediana') == 'média'
    ref = statistics.mean(v) if media else statistics.median(v)
    tol = 1.01 * 10 ** -casas(ln['mediana'])
    if abs(ref - num(ln['mediana'])) <= tol:
        ok += 1
    else:
        erro(f'{rotulo}: o traço {ln["mediana"]} não é a {"média" if media else "mediana"} dos valores ({ref:.4f})')


def conferir_fonte(f, rotulo):
    """O documento citado existe e, se a seção é "§N", o documento tem um título ou texto com essa seção."""
    global ok
    caminho = os.path.join(DOCS, f['doc'])
    if not os.path.exists(caminho):
        erro(f'{rotulo}: documento {f["doc"]} não existe'); return
    sec = f.get('secao', '')
    if sec.startswith('§'):
        primeiro = re.split(r'[ ,;]', sec[1:])[0]   # "§3.1" → "3.1"; "§5 e §8" → "5"
        corpo = '\n'.join(linhas_do_doc(f['doc']))
        if not re.search(r'^#+\s*(§\s*)?' + re.escape(primeiro) + r'[.\s]', corpo, re.M) and ('§' + primeiro) not in corpo:
            erro(f'{rotulo}: seção §{primeiro} não encontrada em {f["doc"]}'); return
    ok += 1


# Confere um painel da página (série, barras ou halteres) contra a linha correspondente do documento citado.
def verificar_painel(p):
    print(f' - {p["titulo"]}')
    doc = p['fonte']['doc']
    tipo = p['tipo']
    conferir_fonte(p['fonte'], f'fonte de "{p["titulo"]}"')
    if tipo == 'pontos':
        for ln in p['linhas']:
            extra = [ln['mediana']] if 'mediana' in ln else []
            conferir_linha(doc, ln['valores'], extra, rotulo=f'série "{ln["rotulo"]}"')
            conferir_aritmetica(ln, f'série "{ln["rotulo"]}"')
    elif tipo == 'halteres':
        for ln in p['linhas']:
            conferir_linha(doc, [ln['de'], ln['para']], prefixo=f'| {ln["ancora"]} |', rotulo=f'linha "{ln["rotulo"]}"')
    elif tipo == 'barras':
        for g in p['grupos']:
            vals = [b['valor'] for b in g['barras']]
            if g.get('verificar') == 'soltos':
                conferir_solto(doc, vals, f'grupo "{g["rotulo"]}"')
            else:
                # as barras de um grupo aparecem numa mesma linha; a ordem na linha pode ser a inversa da dos braços
                for ordem in (vals, vals[::-1]):
                    if any(em_ordem(l, ordem) for l in linhas_do_doc(doc)):
                        break
                else:
                    erro(f'grupo "{g["rotulo"]}": {vals} não estão numa mesma linha de {doc}')
                    continue
                globals()['ok'] += 1
    conferir_estatistica(p)


# Confere um ciencia.json inteiro: destaques, seções, subseções e painéis. Acumula os erros em `erros`.
def verificar(arq):
    d = json.load(open(arq, encoding='utf-8'))
    print(f'{os.path.relpath(arq, RAIZ)}')
    for h in d.get('destaques', []):
        print(f' * destaque {h["valor"]} {h["unidade"]}')
        conferir_solto(h['fonte']['doc'], h.get('citados', []), f'destaque "{h["valor"]}"')
        if 'citados_outro' in h:
            conferir_solto(h['citados_outro']['doc'], h['citados_outro']['itens'], f'destaque "{h["valor"]}" (outro doc)')
    for s in d.get('secoes', []):
        print(f'## {s["titulo"]}')
        for sub in s.get('subsecoes', []):
            conferir_estatistica({'estatistica': sub.get('estatistica', ''), 'fonte': sub['fonte'], 'titulo': sub['titulo']})
        for p in s.get('paineis', []) + s.get('subpaineis', []):
            verificar_painel(p)
        if 'citados_leitura' in s:
            conferir_solto(s['fonte_leitura']['doc'], s['citados_leitura'], f'leitura de "{s["titulo"]}"')
        if 'fonte_leitura' in s:   # os decimais da PROSA da leitura têm de estar no documento citado
            nums = [n.lstrip('+') for n in numeros_da_estatistica(s.get('leitura', ''))]
            conferir_solto(s['fonte_leitura']['doc'], nums, f'números da leitura de "{s["titulo"]}"')


def verificar_cartas(arq_cartas):
    """As cartas do "Escolha seu competidor" não podem trazer desempenho, e todas as chaves têm de existir nos dados."""
    global ok
    d = json.load(open(arq_cartas, encoding='utf-8'))
    print(f'{os.path.relpath(arq_cartas, RAIZ)}')
    chaves = set()
    for a in d['arquivos']:
        caminho = os.path.join(os.path.dirname(arq_cartas), a)
        if os.path.exists(caminho):   # arquivo de rodada futura ainda pode não existir: as cartas dele são ignoradas pelo site
            chaves |= {c['chave'] for c in json.load(open(caminho, encoding='utf-8'))['campeoes']}
    proibido = re.compile(r'\d+([.,]\d+)?\s*(m\b|metros?|cm\b|%|m/s)|\bnota\b|\bdist[âa]ncia\b', re.I)
    for c in d['cartas']:
        for campo in ('nome', 'apelido', 'descricao'):
            m = proibido.search(c.get(campo, ''))
            if m:
                erro(f'carta {c["chave"]}: o campo {campo} traz desempenho ("{m.group(0)}")')
            else:
                ok += 1
        if chaves and c['chave'] not in chaves:
            erro(f'carta {c["chave"]}: a chave não existe nos arquivos de campeões ({", ".join(d["arquivos"])})')
    print(f' - {len(d["cartas"])} cartas, sem número de desempenho')


def verificar_custo(arq):
    """custo.json: o total é a soma das famílias e as contas derivadas batem."""
    global ok
    d = json.load(open(arq, encoding='utf-8'))
    print(f'{os.path.relpath(arq, RAIZ)}')
    t, fam = d['total'], d['familias']
    for campo, fcampo in (('rodadas', 'rodadas'), ('avaliacoes', 'avaliacoes'), ('geracoes', 'geracoes')):
        if sum(f[fcampo] for f in fam) == t[campo]:
            ok += 1
        else:
            erro(f'custo: soma das famílias ({campo}) ≠ total ({t[campo]})')
    for campo, f_campo, tol in (('segundos_de_maquina', 'segundos', len(fam)), ('vida_simulada_s', 'vida_s', len(fam))):
        if abs(sum(f[f_campo] for f in fam) - t[campo]) <= tol:   # as famílias gravam segundos arredondados
            ok += 1
        else:
            erro(f'custo: soma das famílias ({campo}) ≠ total ({t[campo]})')
    for campo, base, div in (('dias_de_maquina', 'segundos_de_maquina', 86400), ('dias_de_vida_simulada', 'vida_simulada_s', 86400)):
        if abs(t[campo] - t[base] / div) < 1e-6:
            ok += 1
        else:
            erro(f'custo: {campo} ≠ {base}/{div}')
    print(f' - {t["rodadas"]} rodadas, {t["avaliacoes"]} avaliações, {t["dias_de_maquina"]:.1f} dias de máquina')


if __name__ == '__main__':
    arqs = sys.argv[1:] or [os.path.join(RAIZ, 'web', 'data', 'ciencia.json')]
    for a in arqs:
        verificar(a)
    if len(sys.argv) == 1:   # sem argumentos: confere também as cartas e o custo (quando existem)
        for nome, f in (('cartas.json', verificar_cartas), ('custo.json', verificar_custo)):
            caminho = os.path.join(RAIZ, 'web', 'data', nome)
            if os.path.exists(caminho):
                f(caminho)
    print(f'\n{ok} conferências OK, {len(erros)} erros')
    sys.exit(1 if erros else 0)

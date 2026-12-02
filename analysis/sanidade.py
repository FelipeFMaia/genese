#!/usr/bin/env python3
# =============================================================================
# sanidade.py — Verificador de sanidade de UMA rodada de evolução (genese-evolve / genese-evolve-gpu)
# -----------------------------------------------------------------------------
# Por que existe: em 27/11 as rodadas de "corpo fixo" (CF) correram 4 horas com o corpo
# sendo apagado pelas mutações (24 de 25 indivíduos com 0 voxels já na geração 50) e
# ninguém viu, porque só se olhava a nota. Este script olha a rodada por dentro
# (log.csv, config.txt e as populações salvas) e devolve, para cada verificação:
#   OK     — tudo certo;
#   AVISO  — estranho, merece olhar humano, mas não para nada;
#   FALHA  — a rodada está quebrada; o vigia (experiments/vigia.sh) para a fila.
#
# Os limites foram calibrados nas rodadas cegas do terreno (TR_s12–s14, TR0_s12, TR_p11),
# que são sabidamente sãs (27/11):
#   - fração de válidos numa população salva: mínimo 0,36 (TR_s14; o A1, corpo inviável
#     que o AFPO não descarta, chega a ocupar 16 de 25 vagas);
#   - taxa de simulações inválidas em janelas de 10 gerações: máximo 0,08;
#   - mediana <= 0: até 48 gerações no total (TR_s14), por causa do mesmo A1.
#
# ETAPAS DA EVOLUÇÃO INCREMENTAL (29/11; docs/PLANO_INCREMENTAL_2026-11-29.md §6): as chaves novas do config.txt (initPop, freezeBody, brainRelease,
# trackSeed, trackGenOffset, identidadeEtapa) ativam as verificações S1 a S11 abaixo; sem elas nada muda. Resumo (detalhes em docs/SANIDADE.md):
#   S1 md5 do arquivo de origem · S2 geração 0 = população de origem · S3 cérebro na geração 0 (mudo, ou colunas liberadas em zero) ·
#   S4 máscara certa em todo genoma salvo · S5 identidade funcional na partida (identidadeEtapa=OK) · S6 corpo travado (voxels/músculo/osso e
#   silhueta ∈ geração 0; sem imigrante/genocídio/mutação de corpo) · S7 pistas pareadas com --controle · S8 nenhum corpo inviável na geração 0 ·
#   S9 ids únicos e novos acima do maior id da origem · S10 diversidade de corpos (aviso) · S11 mutações de cérebro (já existia).
#
# Uso:  python3 analysis/sanidade.py runs/<rodada> [--controle runs/<rodada_controle>] [--md5 experiments/x.md5] [--quieto]
# Saída: uma linha por verificação; código de saída 0 = OK, 1 = há AVISO, 2 = há FALHA.
# Só lê arquivos: nunca altera a rodada.
# =============================================================================
import argparse, csv, glob, hashlib, json, math, os, re, shutil, subprocess, sys, time

OK, AVISO, FALHA = 0, 1, 2
NOMES = {OK: "OK", AVISO: "AVISO", FALHA: "FALHA"}


class Relatorio:
    """Acumula os resultados das verificações e o pior nível encontrado."""
    def __init__(self, quieto):
        self.linhas, self.pior, self.quieto = [], OK, quieto

    # Registra o resultado de uma verificação e guarda o pior nível visto (OK < AVISO < FALHA).
    def add(self, nivel, nome, msg):
        self.pior = max(self.pior, nivel)
        if nivel > OK or not self.quieto:
            self.linhas.append(f"[{NOMES[nivel]}] {nome}: {msg}")


def ler_config(d):
    """config.txt (chave=valor) → dicionário."""
    cfg = {}
    p = os.path.join(d, "config.txt")
    if os.path.exists(p):
        for l in open(p, errors="replace"):
            if "=" in l:
                k, v = l.rstrip("\n").split("=", 1)
                cfg[k] = v
    return cfg


def ler_log(d):
    """log.csv → lista de dicionários (linhas incompletas da última escrita são descartadas)."""
    p = os.path.join(d, "log.csv")
    if not os.path.exists(p):
        return [], None
    with open(p, errors="replace") as f:
        texto = f.read()
    if "\0" in texto:
        return None, "log.csv com bytes NUL (arquivo corrompido, típico de queda da máquina)"
    linhas = texto.splitlines()
    if not linhas:
        return [], None
    cab = linhas[0].split(",")
    rows = []
    for l in linhas[1:]:
        c = l.split(",")
        if len(c) == len(cab):
            rows.append(dict(zip(cab, c)))
    return rows, None


# Converte para float, devolvendo `padrao` se o texto estiver vazio ou ilegível.
def f(x, padrao=0.0):
    try:
        return float(x)
    except (TypeError, ValueError):
        return padrao


def taxa_invalidas(rows, ini, fim):
    """Simulações inválidas por avaliação entre as linhas ini e fim (colunas cumulativas)."""
    if fim <= ini or "invalid_sims" not in rows[0]:
        return None
    dinv = f(rows[fim]["invalid_sims"]) - f(rows[ini]["invalid_sims"])
    dev = f(rows[fim]["evaluations"]) - f(rows[ini]["evaluations"])
    return dinv / dev if dev > 0 else None


def processo_vivo(nome):
    """A rodada ainda tem processo? (procura '--name <nome> ' na linha de comando)."""
    r = subprocess.run(["pgrep", "-f", "--", f"--name {nome}( |$)"], capture_output=True, text=True)
    return r.returncode == 0


# md5 de um arquivo, lido em blocos de 1 MiB (proveniência do executável congelado).
def md5_arquivo(p):
    h = hashlib.md5()
    with open(p, "rb") as fh:
        for b in iter(lambda: fh.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


# -----------------------------------------------------------------------------
# Evolução incremental: leitura da população de origem, mapa do cérebro e as verificações S1 a S10
# -----------------------------------------------------------------------------
NIVEL = {"open": 0, "vision": 1, "senses": 2}
NOME_NIVEL = {0: "open", 1: "vision", 2: "senses"}


def sem_cerebro(g):
    """O genoma sem o bloco do cérebro (e sem 'version', que só existe com cérebro): é o que a transição de etapa NÃO pode mudar."""
    return {k: v for k, v in g.items() if k not in ("brain", "version")}


def ler_pop(p):
    with open(p) as fh:
        return [json.loads(l) for l in fh if l.strip()]


def nivel_mascara(b):
    """Nível de máscara do bloco 'brain' de um genoma: 2 = sentidos mascarados, 1 = só a visão, 0 = aberto (como BrainSpec, brain.hpp)."""
    return 2 if b.get("maskSenses") else (1 if b.get("maskVision") else 0)


def mapa_cerebro(b):
    """Mapa dos pesos do bloco 'brain' (a mesma conta de BrainSpec::layout, brain_spec.hpp). Devolve (camadas, nIn, nLocal, offset da oculta, genes da visão).
    Cada camada: (nome, offW, nW, offB, nB, é_saída)."""
    msg, mem, latent, hidden = b["msgChannels"], b["memory"], b["latent"], b["hidden"]
    n_in = 6 + 6 + 2 + 6 * msg + mem + 8 + latent
    n_local = n_in - 8 - latent
    n_out = 1 + 6 * msg + mem
    camadas, total, cin, comp = [], 0, 1, b["visionSamples"]

    def add(nome, n_saida, fan_in, saida=False):
        nonlocal total
        camadas.append((nome, total, n_saida * fan_in, total + n_saida * fan_in, n_saida, saida))
        total += n_saida * fan_in + n_saida

    for k in range(b["numConv"]):
        add(f"conv{k + 1}", b["convFilters"][k], cin * b["convKernel"][k])
        cin = b["convFilters"][k]
        comp //= b["convPool"][k]
    add("vision_dense", latent, cin * comp)
    visao = total
    off_oculta = total
    add("hidden", hidden, n_in)
    add("output", n_out, hidden, True)
    return camadas, n_in, n_local, off_oculta, visao, total


def colunas_liberadas(b, de, para):
    """Índices dos pesos que a transição `de`→`para` (níveis de máscara) tem de zerar, e se a rede de visão é reinicializada."""
    camadas, n_in, n_local, off_oculta, visao, total = mapa_cerebro(b)
    cols = []
    if de == 2 and para < 2:
        cols += list(range(0, 6)) + list(range(n_local, n_local + 8))
    reinit = para == 0 and de >= 1
    if reinit:
        cols += list(range(n_local + 8, n_in))
    idx = {off_oculta + h * n_in + c for h in range(b["hidden"]) for c in cols}
    return idx, reinit, visao


# As verificações S1 a S10 próprias da evolução incremental (origem, corpos travados, transição de cérebro, pistas
# pareadas, identidade na partida). Só é chamada quando o config.txt traz as chaves de etapa.
def verificar_etapa(rel, d, cfg, rows, snaps, pop, controle):
    """S1 a S10 (plano da evolução incremental §6). Só é chamada quando o config.txt tem as chaves de etapa."""
    from_init = "initPop" in cfg
    congelado = cfg.get("freezeBody") == "1"
    # ---------------- S1: o arquivo de origem é o declarado
    origem = None
    if from_init:
        caminho = cfg["initPop"]
        cand = [caminho, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(d))), caminho)]
        achado = next((c for c in cand if os.path.exists(c)), None)
        if not achado:
            rel.add(AVISO, "S1 origem", f"arquivo de origem ausente ({caminho}); S1, S2, S3 e S9 não puderam ser conferidos")
        else:
            m = md5_arquivo(achado)
            if m != cfg.get("initPopMd5"):
                rel.add(FALHA, "S1 origem", f"md5 de {caminho} = {m} ≠ initPopMd5 do config.txt ({cfg.get('initPopMd5')})")
            else:
                rel.add(OK, "S1 origem", f"md5 confere ({m[:8]})")
                origem = ler_pop(achado)
    por_id = {x["id"]: x for x in origem} if origem else {}
    trocados = int(f(cfg.get("initPopReplaced"), 0))

    # ---------------- S5: identidade funcional na partida (só existe depois da geração 0 terminar)
    if from_init and rows:
        ident = cfg.get("identidadeEtapa", "")
        esperado = f"OK n={cfg.get('pop')}"
        if ident != esperado:
            rel.add(FALHA, "S5 identidade", f"identidadeEtapa = '{ident}' (esperado '{esperado}' no config.txt): a troca de etapa não foi verificada ou mudou a nota")
        else:
            rel.add(OK, "S5 identidade", f"identidadeEtapa={ident}")

    # ---------------- geração 0 salva
    g0 = None
    p0 = os.path.join(d, "population_g000.jsonl")
    if os.path.exists(p0):
        try:
            g0 = ler_pop(p0)
        except (json.JSONDecodeError, UnicodeDecodeError):
            g0 = None  # a leitura ilegível já foi relatada na seção das populações
    liberacao = cfg.get("brainRelease", "")
    de_nome, _, para_nome = liberacao.partition("->")
    if g0 is not None and from_init:
        # ---------------- S8: nenhum corpo inviável na geração 0
        inviaveis = [x["id"] for x in g0 if x.get("voxels", 1) == 0 or x.get("muscles", 1) == 0]
        if inviaveis:
            rel.add(FALHA, "S8 corpo inviável", f"{len(inviaveis)} indivíduos da geração 0 sem corpo ou sem músculo (ids {inviaveis[:5]}): deviam ter sido trocados por cópias")
        else:
            rel.add(OK, "S8 corpo inviável", "nenhum na geração 0")
        # ---------------- S2: geração 0 = população de origem (genoma sem o cérebro, e os ids)
        if origem is not None:
            ruins, copias = [], 0
            for x in g0:
                if x.get("origin") == "herdado":
                    src = por_id.get(x["id"])
                elif x.get("origin") == "cópia (etapa)":
                    copias += 1
                    src = por_id.get(x.get("parent"))
                else:
                    ruins.append(f"id {x['id']} com origem '{x.get('origin')}'")
                    continue
                if src is None:
                    ruins.append(f"id {x['id']} ({x.get('origin')}) não existe na origem")
                elif sem_cerebro(x["genome"]) != sem_cerebro(src["genome"]):
                    ruins.append(f"id {x['id']}: CPPN, frequência, força ou genes globais diferem da origem")
            if copias != trocados:
                ruins.append(f"{copias} cópias na geração 0, mas initPopReplaced = {trocados}")
            if len(g0) != len(origem):
                ruins.append(f"{len(g0)} indivíduos na geração 0 e {len(origem)} na origem")
            herdados = sorted(x["id"] for x in g0 if x.get("origin") == "herdado")
            if len(herdados) != len(set(herdados)):
                ruins.append("ids herdados repetidos")
            if ruins:
                rel.add(FALHA, "S2 geração 0", "; ".join(ruins[:4]) + (f" (+{len(ruins) - 4})" if len(ruins) > 4 else ""))
            else:
                rel.add(OK, "S2 geração 0", f"{len(g0)} indivíduos: genomas (sem o cérebro) e ids = os da origem ({copias} cópias)")
            # ---------------- S3: o cérebro na geração 0
            ruins = []
            if de_nome == "nobrain" and para_nome == "nobrain":
                pass  # etapa sem cérebro (C2): nada a conferir aqui (S11 e a seção do cérebro cobrem a ausência do bloco)
            elif de_nome == "nobrain":
                for x in g0:
                    b = x["genome"].get("brain")
                    if not b:
                        ruins.append(f"id {x['id']}: sem cérebro"); continue
                    camadas, *_ = mapa_cerebro(b)
                    _, ow, nw, ob, nb, _s = camadas[-1]
                    saida = b["w"][ow:ow + nw] + b["w"][ob:ob + nb]
                    if any(v != 0.0 for v in saida):
                        ruins.append(f"id {x['id']}: camada de saída com pesos ≠ 0 (o cérebro devia nascer mudo)")
            elif de_nome in NIVEL and para_nome in NIVEL:
                de, para = NIVEL[de_nome], NIVEL[para_nome]
                for x in g0:
                    src = por_id.get(x["id"] if x.get("origin") == "herdado" else x.get("parent"))
                    bx, bs = x["genome"].get("brain"), (src or {}).get("genome", {}).get("brain")
                    if not bx or not bs:
                        ruins.append(f"id {x['id']}: cérebro ausente (na etapa ou na origem)"); continue
                    liberadas, reinit, visao = colunas_liberadas(bx, de, para)
                    if len(bx["w"]) != len(bs["w"]):
                        ruins.append(f"id {x['id']}: número de genes diferente da origem"); continue
                    for i, (a, o) in enumerate(zip(bx["w"], bs["w"])):
                        if i in liberadas:
                            if a != 0.0:
                                ruins.append(f"id {x['id']}: peso liberado {i} = {a} (devia ser 0)"); break
                        elif reinit and i < visao:
                            continue  # a rede de visão liberada é reinicializada
                        elif a != o:
                            ruins.append(f"id {x['id']}: peso {i} mudou na transição ({o} → {a})"); break
            if ruins:
                rel.add(FALHA, "S3 cérebro g000", "; ".join(ruins[:3]) + (f" (+{len(ruins) - 3})" if len(ruins) > 3 else ""))
            elif de_nome and para_nome != "nobrain":
                rel.add(OK, "S3 cérebro g000", f"transição {liberacao}: " + ("cérebro mudo" if de_nome == "nobrain" else "só as colunas liberadas zeraram"))

    # ---------------- S4: a máscara certa em todo genoma de toda população salva
    if cfg.get("brainOn") == "1":
        quer = (int(f(cfg.get("brain.maskVision"), 0)), int(f(cfg.get("brain.maskSenses"), 0)))
        ruins = []
        for p in snaps:
            try:
                L = ler_pop(p)
            except (json.JSONDecodeError, UnicodeDecodeError):
                continue
            for x in L:
                b = x["genome"].get("brain")
                if b and (int(b.get("maskVision", 0)), int(b.get("maskSenses", 0))) != quer:
                    ruins.append(f"{os.path.basename(p)} id {x['id']}: máscara (visão {b.get('maskVision')}, sentidos {b.get('maskSenses')})")
                    break
        if ruins:
            rel.add(FALHA, "S4 máscara", f"esperado (visão {quer[0]}, sentidos {quer[1]}) do config.txt; " + "; ".join(ruins[:3]))
        elif snaps:
            rel.add(OK, "S4 máscara", f"toda população salva tem a máscara do config.txt (visão {quer[0]}, sentidos {quer[1]})")

    # ---------------- S6: corpo travado
    if congelado and g0 is not None:
        corpos0 = {(x.get("voxels"), x.get("muscles"), x.get("rigid")) for x in g0}
        ruins = []
        for p in snaps:
            try:
                L = ler_pop(p)
            except (json.JSONDecodeError, UnicodeDecodeError):
                continue
            for x in L:
                if (x.get("voxels"), x.get("muscles"), x.get("rigid")) not in corpos0:
                    ruins.append(f"{os.path.basename(p)} id {x['id']}: (voxels, músculos, osso) = {(x.get('voxels'), x.get('muscles'), x.get('rigid'))} não existia na geração 0")
                    break
        # linhagem: toda a história (silhueta ∈ geração 0; origens que trariam corpo novo são proibidas)
        lp = os.path.join(d, "lineage.csv")
        if os.path.exists(lp):
            with open(lp, errors="replace") as fh:
                cab = fh.readline().rstrip("\n").split(",")
                lin = [dict(zip(cab, l.rstrip("\n").split(","))) for l in fh if l.count(",") == len(cab) - 1]
            sil0 = {r["silhouette_hash"] for r in lin if r["generation"] == "0"}
            for r in lin:
                if r["silhouette_hash"] not in sil0:
                    ruins.append(f"lineage.csv geração {r['generation']} id {r['id']}: silhueta {r['silhouette_hash']} não existia na geração 0"); break
            proib = sorted({r["origin"] for r in lin if r["origin"] in ("imigrante", "genocídio", "aleatório", "predação", "mutação (corpo)")})
            if proib:
                ruins.append(f"origens proibidas no corpo travado: {proib}")
        if ruins:
            rel.add(FALHA, "S6 corpo travado", "; ".join(ruins[:3]))
        else:
            rel.add(OK, "S6 corpo travado", f"{len(corpos0)} corpos na geração 0; nenhum corpo novo, imigrante, genocídio ou mutação de corpo ({len(snaps)} populações e a linhagem inteira)")

    # ---------------- S7: pistas pareadas com a rodada irmã (mesmo instante absoluto G0 + g = mesma pista)
    if controle and "trackSeed" in cfg:
        cc = ler_config(controle)
        rc, _ = ler_log(controle)
        if "trackSeed" in cc and rc:
            def instantes(c, r):
                g0_ = int(f(c.get("trackGenOffset"), 0))
                return {g0_ + int(f(x["generation"])): x.get("track_seed") for x in r}
            a, b_ = instantes(cfg, rows), instantes(cc, rc)
            comuns = sorted(set(a) & set(b_))
            dif = [t for t in comuns if a[t] != b_[t]]
            if not comuns:
                rel.add(AVISO, "S7 pistas", "nenhum instante em comum com " + os.path.basename(os.path.normpath(controle)))
            elif dif:
                rel.add(FALHA, "S7 pistas", f"{len(dif)} de {len(comuns)} instantes em comum com {os.path.basename(os.path.normpath(controle))} têm pistas diferentes (primeiro: instante {dif[0]})")
            else:
                rel.add(OK, "S7 pistas", f"{len(comuns)} instantes em comum com {os.path.basename(os.path.normpath(controle))}: mesmas pistas")

    # ---------------- S9: ids únicos; os novos acima do maior id da origem
    if from_init and origem:
        maior = max(x["id"] for x in origem)
        ruins = []
        for p in snaps:
            try:
                L = ler_pop(p)
            except (json.JSONDecodeError, UnicodeDecodeError):
                continue
            ids = [x["id"] for x in L]
            if len(ids) != len(set(ids)):
                ruins.append(f"{os.path.basename(p)}: ids repetidos"); continue
            for x in L:
                if x.get("origin") != "herdado" and x["id"] <= maior:
                    ruins.append(f"{os.path.basename(p)}: id {x['id']} ({x.get('origin')}) ≤ maior id da origem ({maior})"); break
        if ruins:
            rel.add(FALHA, "S9 ids", "; ".join(ruins[:3]))
        elif snaps:
            rel.add(OK, "S9 ids", f"únicos em {len(snaps)} populações; os novos > {maior}")

    # ---------------- S10: diversidade de corpos (informativo)
    if from_init and rows and "distinct_silhouettes" in rows[0]:
        n0 = f(rows[0]["distinct_silhouettes"])
        for x in rows:
            if int(f(x["generation"])) < 50 and f(x["distinct_silhouettes"]) <= 1 and n0 > 1:
                rel.add(AVISO, "S10 diversidade", f"1 corpo distinto na geração {x['generation']} (a geração 0 tinha {n0:.0f}): a população colapsou num corpo antes da geração 50")
                break


# Verificações de sanidade de UMA pasta de rodada (só leitura): config.txt, log.csv, linhagem, populações salvas,
# proveniência do executável (md5 conferido), taxas de inválidas e, nas etapas incrementais, verificar_etapa (S1 a S10).
# Devolve o Relatorio, cujo pior nível (OK < AVISO < FALHA) vira o código de saída em main().
def verificar(d, controle=None, md5file=None, quieto=False):
    rel = Relatorio(quieto)
    nome = os.path.basename(os.path.normpath(d))
    cfg = ler_config(d)

    # ---------------------------------------------------------------- 1. config.txt
    if not cfg:
        rel.add(FALHA, "config", "config.txt ausente ou vazio")
        return rel
    pop = int(f(cfg.get("pop"), 0)) or None
    gens = int(f(cfg.get("gens"), 0)) or None
    brain_on = cfg.get("brainOn") == "1"
    fixed = cfg.get("fixedBody") == "1"
    rel.add(OK, "config", f"pop={pop} gens={gens} cérebro={'sim' if brain_on else 'não'} corpo_fixo={'sim' if fixed else 'não'}")

    # executável: o md5 gravado tem de ser o do congelado da campanha
    if md5file and os.path.exists(md5file):
        esperado = None
        for l in open(md5file):
            partes = l.split()
            if len(partes) == 2 and "genese-evolve" in partes[1]:
                esperado = partes[0]
        exe = cfg.get("exeMd5")
        if esperado and exe and exe != esperado:
            rel.add(FALHA, "executável", f"exeMd5 {exe} ≠ congelado {esperado} ({md5file})")
        elif esperado and exe:
            rel.add(OK, "executável", f"exeMd5 confere ({exe[:8]})")
        elif esperado:
            rel.add(AVISO, "executável", "config.txt sem exeMd5")

    # ---------------------------------------------------------------- 2. log.csv
    rows, erro = ler_log(d)
    if erro:
        rel.add(FALHA, "log", erro)
        return rel
    if not rows:
        rel.add(AVISO, "log", "log.csv ainda sem gerações")
        return rel
    g = [int(f(r["generation"], -1)) for r in rows]
    if g != list(range(g[0], g[0] + len(g))) or g[0] != 0:
        rel.add(FALHA, "log", f"gerações fora de sequência (começa em {g[0]}, {len(g)} linhas, última {g[-1]})")
    # NaN/inf em qualquer coluna numérica
    ruins = [(r["generation"], k) for r in rows for k, v in r.items()
             if v.strip().lower() in ("nan", "-nan", "inf", "-inf")]
    if ruins:
        rel.add(FALHA, "log", f"NaN/inf no log.csv (ex.: geração {ruins[0][0]}, coluna {ruins[0][1]})")
    ult = rows[-1]
    gen = int(f(ult["generation"]))

    # mediana <= 0 por muitas gerações seguidas = população morta
    seq = mx = 0
    for r in rows[10:]:
        seq = seq + 1 if f(r["median"]) <= 0 else 0
        mx = max(mx, seq)
    if mx >= 30:
        rel.add(FALHA, "mediana", f"mediana <= 0 por {mx} gerações seguidas (população morta?)")
    elif mx >= 10:
        rel.add(AVISO, "mediana", f"mediana <= 0 por {mx} gerações seguidas")
    else:
        rel.add(OK, "mediana", f"maior sequência com mediana <= 0: {mx}")

    # taxa de inválidas nas últimas 10 gerações (e contra o controle na mesma janela)
    if len(rows) > 10:
        t = taxa_invalidas(rows, len(rows) - 11, len(rows) - 1)
        if t is not None:
            tc = None
            if controle:
                rc, _ = ler_log(controle)
                if rc and len(rc) >= len(rows):
                    tc = taxa_invalidas(rc, len(rows) - 11, len(rows) - 1)
            txt = f"{t:.3f} das avaliações nas últimas 10 gerações" + (f" (controle {tc:.3f})" if tc is not None else "")
            if t > 0.25:
                rel.add(FALHA, "inválidas", txt)
            elif t > 0.12 or (tc is not None and tc > 0 and t > 3 * tc and t > 0.05):
                rel.add(AVISO, "inválidas", txt)
            else:
                rel.add(OK, "inválidas", txt)
    # NaN/explosão numérica: TAXA sobre as avaliações, e não contagem absoluta (02/12: a contagem absoluta > 20 matou as
    # rodadas CFB_RE13 com 21 casos em ~7 mil simulações, 0,3%, que a regra V2 já zera; o que importa é a física
    # estar estourando em larga escala). Calibração: CF_s13 (corpo de 499 voxels) ~0,2%; nenhuma rodada sã passa de 1%.
    nan_exp = f(ult.get("inv_nan")) + f(ult.get("inv_explosao"))
    n_av = f(ult.get("evaluations"))
    taxa = nan_exp / n_av if n_av > 0 else 0.0
    if n_av >= 500 and taxa > 0.02:
        rel.add(FALHA, "física", f"{nan_exp:.0f} simulações com NaN/explosão numérica ({100*taxa:.2f}% das avaliações)")
    elif nan_exp > 5 and taxa > 0.005:
        rel.add(AVISO, "física", f"{nan_exp:.0f} simulações com NaN/explosão numérica ({100*taxa:.2f}% das avaliações)")

    # geração 0 igual à do controle (o cérebro nasce mudo: tem de dar o mesmo que o cego)
    if controle and not fixed:
        rc, _ = ler_log(controle)
        if rc:
            cols = ["best", "mean", "median", "best_voxels", "best_muscles"]
            if any(rows[0].get(c) != rc[0].get(c) for c in cols):
                rel.add(AVISO, "geração 0", "difere da geração 0 do controle (" +
                        ", ".join(f"{c} {rows[0].get(c)}×{rc[0].get(c)}" for c in cols if rows[0].get(c) != rc[0].get(c)) + ")")
            else:
                rel.add(OK, "geração 0", "idêntica à do controle")

    # travamento: processo vivo e o log parado há muito tempo
    idade = time.time() - os.path.getmtime(os.path.join(d, "log.csv"))
    seg = [f(rows[i]["seconds"]) - f(rows[i - 1]["seconds"]) for i in range(1, len(rows))] if "seconds" in rows[0] else []
    tipico = sorted(seg)[len(seg) // 2] if seg else 60.0
    vivo = processo_vivo(nome)
    if vivo and idade > max(900, 10 * tipico):
        rel.add(FALHA, "travamento", f"processo vivo, mas o log.csv não muda há {idade/60:.0f} min (típico {tipico:.0f} s/geração)")
    if not vivo and gens and gen < gens - 1:
        rel.add(AVISO, "processo", f"sem processo e a rodada parou na geração {gen} de {gens}")

    # ---------------------------------------------------------------- 3. populações salvas
    snaps = sorted(glob.glob(os.path.join(d, "population_g*.jsonl")))
    if not snaps:
        rel.add(AVISO, "população", "nenhuma população salva (use --save-pop-at para a sanidade ver o interior)")
    base = None  # (voxels, músculos, osso) da geração 0, para o corpo fixo
    origens_vistas = set()
    for p in snaps:
        rot = os.path.basename(p)
        try:
            L = [json.loads(l) for l in open(p) if l.strip()]
        except (json.JSONDecodeError, UnicodeDecodeError) as e:
            rel.add(FALHA, "população", f"{rot} ilegível ({e.__class__.__name__}): corrompido?")
            continue
        if pop and len(L) != pop:
            rel.add(FALHA, "população", f"{rot} tem {len(L)} indivíduos (esperado {pop})")
        nv = sum(1 for x in L if x.get("valid"))
        frac = nv / len(L) if L else 0
        zero = sum(1 for x in L if x.get("voxels", 1) == 0)
        if frac < 0.25:
            rel.add(FALHA, "válidos", f"{rot}: só {nv}/{len(L)} válidos (TR sãs: mínimo 0,36)")
        elif frac < 0.5:
            rel.add(AVISO, "válidos", f"{rot}: {nv}/{len(L)} válidos")
        if not fixed and zero > (2 * len(L)) // 3:
            rel.add(AVISO, "corpos vazios", f"{rot}: {zero}/{len(L)} sem voxels (A1?)")
        for x in L:
            origens_vistas.add(x.get("origin", ""))
        # corpo fixo: TODO indivíduo precisa ter exatamente o corpo da geração 0
        if fixed:
            corpos = {(x.get("voxels"), x.get("muscles"), x.get("rigid")) for x in L}
            if base is None:
                base = corpos
                if len(base) != 1:
                    rel.add(FALHA, "corpo fixo", f"{rot}: a geração inicial já tem {len(base)} corpos diferentes")
            elif corpos != base:
                rel.add(FALHA, "corpo fixo", f"{rot}: corpo mudou — {sorted(corpos)[:4]} ≠ {sorted(base)}")
            proib = {o for o in (x.get("origin", "") for x in L) if "corpo" in o and o != "corpo fixo" or "imigr" in o}
            if proib:
                rel.add(FALHA, "corpo fixo", f"{rot}: origens proibidas no corpo fixo: {sorted(proib)}")
        # corpo fixo de GRADE (--fixed-grid; DIARIO 02/12 "Natureza"): todo genoma traz a MESMA cadeia de N³ materiais e ela é a do config.txt
        if "fixedGrid" in cfg:
            grades = {x.get("genome", {}).get("fixedGrid") for x in L}
            if None in grades or "" in grades:
                rel.add(FALHA, "corpo de grade", f"{rot}: há genoma SEM a grade gravada (fixedGrid) numa rodada com --fixed-grid")
            elif len(grades) != 1:
                rel.add(FALHA, "corpo de grade", f"{rot}: {len(grades)} grades diferentes na mesma população (todos devem ter a mesma)")
            else:
                g = next(iter(grades))
                n3 = len(g)
                lado = round(n3 ** (1 / 3))
                md5 = hashlib.md5(g.encode()).hexdigest()
                if lado ** 3 != n3 or any(ch not in "0123" for ch in g):
                    rel.add(FALHA, "corpo de grade", f"{rot}: cadeia de grade malformada ({n3} caracteres)")
                elif md5 != cfg.get("fixedGridMd5"):
                    rel.add(FALHA, "corpo de grade", f"{rot}: a grade dos genomas (md5 {md5[:8]}) não é a do config.txt ({cfg.get('fixedGridMd5', '?')[:8]})")
                else:
                    cont = (n3 - g.count("0"), g.count("3"), g.count("2"))
                    esperado = (int(cfg.get("fixedGridVoxels", -1)), int(cfg.get("fixedGridMuscles", -1)), int(cfg.get("fixedGridRigid", -1)))
                    if cont != esperado:
                        rel.add(FALHA, "corpo de grade", f"{rot}: (voxels, músculos, osso) da cadeia {cont} ≠ do config.txt {esperado}")
                    else:
                        simulados = {(x.get("voxels"), x.get("muscles"), x.get("rigid")) for x in L}
                        if simulados != {cont}:
                            rel.add(FALHA, "corpo de grade", f"{rot}: os indivíduos simularam {sorted(simulados)} mas a grade tem {cont}")
        # cérebro: o bloco tem de existir em todo genoma (e só nas rodadas com cérebro)
        com_cerebro = sum(1 for x in L if "brain" in x.get("genome", {}))
        if brain_on and com_cerebro != len(L):
            rel.add(FALHA, "cérebro", f"{rot}: {len(L) - com_cerebro} genomas sem o bloco do cérebro")
        if not brain_on and com_cerebro:
            rel.add(FALHA, "cérebro", f"{rot}: {com_cerebro} genomas COM cérebro numa rodada cega")
    if snaps:
        rel.add(OK, "população", f"{len(snaps)} populações salvas conferidas (última {os.path.basename(snaps[-1])})")
    if brain_on and gen >= 30 and snaps and not any("cérebro" in o for o in origens_vistas):
        rel.add(AVISO, "cérebro", "nenhuma mutação de cérebro nas populações salvas depois de 30 gerações")

    # ---------------------------------------------------------------- 3b. etapas da evolução incremental (S1 a S10; só com as chaves novas do config.txt)
    if "initPop" in cfg or cfg.get("freezeBody") == "1":
        verificar_etapa(rel, d, cfg, rows, snaps, pop, controle)

    # ---------------------------------------------------------------- 4. máquina
    livre = shutil.disk_usage(d).free / 1e9
    if livre < 5:
        rel.add(FALHA, "disco", f"só {livre:.1f} GB livres")
    elif livre < 20:
        rel.add(AVISO, "disco", f"{livre:.1f} GB livres")
    try:
        t = subprocess.run(["nvidia-smi", "--query-gpu=temperature.gpu", "--format=csv,noheader"],
                           capture_output=True, text=True, timeout=20)
        if t.returncode == 0 and t.stdout.strip():
            temp = int(t.stdout.split()[0])
            if temp >= 90:
                rel.add(AVISO, "GPU", f"temperatura {temp} °C")
    except (OSError, subprocess.SubprocessError, ValueError):
        pass
    return rel


# Linha de comando: imprime o pior nível e as linhas do relatório; o código de saída é o nível (0 OK, 1 AVISO, 2 FALHA).
def main():
    ap = argparse.ArgumentParser(description="Sanidade de uma rodada (só leitura).")
    ap.add_argument("rodada")
    ap.add_argument("--controle")
    ap.add_argument("--md5")
    ap.add_argument("--quieto", action="store_true", help="imprime só AVISO e FALHA")
    a = ap.parse_args()
    rel = verificar(a.rodada, a.controle, a.md5, a.quieto)
    print(f"== {os.path.basename(os.path.normpath(a.rodada))}: {NOMES[rel.pior]}")
    for l in rel.linhas:
        print("  " + l)
    sys.exit(rel.pior)


if __name__ == "__main__":
    main()

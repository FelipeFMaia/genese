#!/usr/bin/env python3
# =============================================================================
# sanidade_teste.py — Testa o testador: cada verificação S1..S9 da evolução incremental (analysis/sanidade.py) tem de dar FALHA num caso QUEBRADO DE PROPÓSITO
# -----------------------------------------------------------------------------
# Pega rodadas SÃS de etapas curtas (as do experiments/portao_etapas.sh: I2 = sem cérebro → sentidos mascarados; I3 = sentidos → visão; C3 = a irmã do I3),
# copia cada uma para uma pasta TEMPORÁRIA (fora de runs/) e estraga UMA coisa por vez:
#   S1 md5 do arquivo de origem · S2 um gene da geração 0 · S3 pesos do cérebro na geração 0 (saída não zerada; coluna liberada ≠ 0; peso fora das colunas mexido) ·
#   S4 a máscara de um genoma salvo · S5 a linha identidadeEtapa · S6 o corpo de um indivíduo (e uma origem proibida na linhagem) · S7 a pista de uma geração da
#   rodada irmã · S8 um corpo inviável na geração 0 · S9 um id repetido.
# A rodada SÃ tem de dar OK (sem FALHA), e cada caso quebrado tem de dar FALHA com o nome da verificação. Sai com código 1 se algum caso não falhar.
# Uso:  python3 analysis/sanidade_teste.py <pasta com as rodadas I2, I3 e C3> [--tmp <pasta temporária>]
# =============================================================================
import argparse, json, os, shutil, sys, tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sanidade as S  # noqa: E402


def edita_pop(p, fn):
    """Aplica `fn(lista de indivíduos)` a um JSONL de população e regrava."""
    L = [json.loads(l) for l in open(p) if l.strip()]
    fn(L)
    with open(p, "w") as f:
        for x in L:
            f.write(json.dumps(x, ensure_ascii=False, separators=(",", ":")) + "\n")


def edita_config(p, fn):
    linhas = open(p).read().splitlines()
    open(p, "w").write("\n".join(fn(linhas)) + "\n")


# Testa o testador: copia rodadas sãs, quebra cada cópia de um jeito conhecido (um ou mais casos por verificação S1 a S10) e exige que a sanidade
# FALHE em todos; as rodadas sãs têm de passar. Um teste que nunca falha não prova nada.
def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("pasta")
    ap.add_argument("--tmp", default=None)
    a = ap.parse_args()
    tmp = a.tmp or tempfile.mkdtemp(prefix="sanidade_teste_")
    os.makedirs(tmp, exist_ok=True)
    falhas = 0

    # Copia a rodada `nome` para a pasta de trabalho `destino` (refazendo-a se já existir).
    def copia(nome, destino):
        d = os.path.join(tmp, destino)
        if os.path.exists(d):
            shutil.rmtree(d)
        shutil.copytree(os.path.join(a.pasta, nome), d)
        return d

    def nivel(d, ctrl=None):
        rel = S.verificar(d, ctrl, None, False)
        return rel

    # ---- as rodadas sãs dão OK (sem FALHA)
    for nome, ctrl in (("I2", None), ("I3", "C3"), ("C3", "I3")):
        rel = S.verificar(os.path.join(a.pasta, nome), os.path.join(a.pasta, ctrl) if ctrl else None, None, False)
        ok = rel.pior < S.FALHA
        print(f"{'OK    ' if ok else 'ERRO  '} rodada sã {nome}: pior nível {S.NOMES[rel.pior]}")
        falhas += 0 if ok else 1

    # Roda a sanidade numa rodada ADULTERADA e confere que houve [FALHA] com a `chave` esperada na mensagem.
    def espera(rotulo, d, chave, ctrl=None):
        nonlocal falhas
        rel = S.verificar(d, ctrl, None, False)
        achou = [l for l in rel.linhas if l.startswith("[FALHA]") and chave in l]
        print(f"{'FALHOU (como esperado)' if achou else 'NÃO FALHOU (ERRO)'}  {rotulo}" + (f"\n      {achou[0][:200]}" if achou else ""))
        if not achou:
            falhas += 1

    # ---- S1
    d = copia("I2", "s1"); edita_config(os.path.join(d, "config.txt"), lambda L: [("initPopMd5=" + "0" * 32 if l.startswith("initPopMd5=") else l) for l in L])
    espera("S1: initPopMd5 adulterado", d, "S1 origem")
    # ---- S2
    d = copia("I3", "s2"); edita_pop(os.path.join(d, "population_g000.jsonl"), lambda L: L[3]["genome"].__setitem__("frequency", L[3]["genome"]["frequency"] + 0.001))
    espera("S2: a frequência de um indivíduo da geração 0 difere da origem", d, "S2 geração 0")
    d = copia("I3", "s2b"); edita_pop(os.path.join(d, "population_g000.jsonl"), lambda L: L[2]["genome"]["conns"][0].__setitem__(2, L[2]["genome"]["conns"][0][2] + 0.5))
    espera("S2: um peso da CPPN na geração 0 difere da origem", d, "S2 geração 0")
    # ---- S3 (sem cérebro → mudo): um peso da saída ≠ 0
    def estraga_saida(L):
        b = L[1]["genome"]["brain"]
        cam = S.mapa_cerebro(b)[0]
        b["w"][cam[-1][1]] = 0.25
    d = copia("I2", "s3a"); edita_pop(os.path.join(d, "population_g000.jsonl"), estraga_saida)
    espera("S3: cérebro que devia nascer mudo com um peso de saída ≠ 0", d, "S3 cérebro")
    # ---- S3 (senses → vision): uma coluna liberada ≠ 0; e um peso fora das colunas mexido
    def estraga_coluna(L):
        b = L[0]["genome"]["brain"]
        cam, n_in, n_local, off_h, visao, total = S.mapa_cerebro(b)
        b["w"][off_h + 0 * n_in + 0] = 0.3  # coluna 0 (tato) do neurônio 0: liberada na transição senses→vision
    d = copia("I3", "s3b"); edita_pop(os.path.join(d, "population_g000.jsonl"), estraga_coluna)
    espera("S3: coluna liberada (tato) com peso ≠ 0 na geração 0", d, "S3 cérebro")
    def estraga_fora(L):
        b = L[0]["genome"]["brain"]
        b["w"][-1] += 1e-9  # viés de saída
    d = copia("I3", "s3c"); edita_pop(os.path.join(d, "population_g000.jsonl"), estraga_fora)
    espera("S3: um peso FORA das colunas liberadas mexido na geração 0", d, "S3 cérebro")
    # ---- S4
    def estraga_mascara(L):
        L[4]["genome"]["brain"]["maskSenses"] = 1
    d = copia("I3", "s4"); p = sorted(f for f in os.listdir(d) if f.startswith("population_g") and f != "population_g000.jsonl")[0]
    edita_pop(os.path.join(d, p), estraga_mascara)
    espera(f"S4: a máscara de um genoma de {p} não é a do config.txt", d, "S4 máscara")
    # ---- S5
    d = copia("I3", "s5"); edita_config(os.path.join(d, "config.txt"), lambda L: [l for l in L if not l.startswith("identidadeEtapa=")])
    espera("S5: sem a linha identidadeEtapa", d, "S5 identidade")
    d = copia("I3", "s5b"); edita_config(os.path.join(d, "config.txt"), lambda L: [("identidadeEtapa=OK n=24" if l.startswith("identidadeEtapa=") else l) for l in L])
    espera("S5: identidadeEtapa com n errado", d, "S5 identidade")
    # ---- S6
    p = sorted(f for f in os.listdir(os.path.join(a.pasta, "I3")) if f.startswith("population_g") and f != "population_g000.jsonl")[-1]
    d = copia("I3", "s6"); edita_pop(os.path.join(d, p), lambda L: L[0].__setitem__("voxels", L[0]["voxels"] + 7))
    espera(f"S6: o corpo de um indivíduo de {p} mudou (voxels + 7)", d, "S6 corpo travado")
    d = copia("I3", "s6b")
    lin = open(os.path.join(d, "lineage.csv")).read().splitlines()
    c = lin[0].split(","); io = c.index("origin")
    k = len(lin) - 1; r = lin[k].split(","); r[io] = "imigrante"; lin[k] = ",".join(r)
    open(os.path.join(d, "lineage.csv"), "w").write("\n".join(lin) + "\n")
    espera("S6: uma origem 'imigrante' na linhagem do corpo travado", d, "S6 corpo travado")
    # ---- S7: a rodada irmã (C3) com a pista de uma geração trocada, comparada com o I3
    d = copia("C3", "s7")
    lg = open(os.path.join(d, "log.csv")).read().splitlines()
    cab = lg[0].split(","); it = cab.index("track_seed")
    r = lg[2].split(","); r[it] = str(int(r[it]) + 1); lg[2] = ",".join(r)
    open(os.path.join(d, "log.csv"), "w").write("\n".join(lg) + "\n")
    espera("S7: a pista da geração 1 da rodada irmã difere da do I3", d, "S7 pistas", ctrl=os.path.join(a.pasta, "I3"))
    # ---- S8
    d = copia("I3", "s8"); edita_pop(os.path.join(d, "population_g000.jsonl"), lambda L: L[5].__setitem__("voxels", 0))
    espera("S8: um corpo com 0 voxels na geração 0", d, "S8 corpo inviável")
    # ---- S9
    d = copia("I3", "s9"); edita_pop(os.path.join(d, p), lambda L: L[1].__setitem__("id", L[0]["id"]))
    espera(f"S9: id repetido em {p}", d, "S9 ids")
    print(f"\n{'TODOS OS CASOS QUEBRADOS FALHARAM, COMO ESPERADO' if falhas == 0 else str(falhas) + ' CASO(S) COM PROBLEMA'}  (pasta temporária: {tmp})")
    sys.exit(0 if falhas == 0 else 1)


if __name__ == "__main__":
    main()

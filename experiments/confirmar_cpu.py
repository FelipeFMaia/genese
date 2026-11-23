#!/usr/bin/env python3
# =============================================================================
# confirmar_cpu.py — "Passada de confirmação" no fim de uma rodada feita na GPU
# -----------------------------------------------------------------------------
# Por que existe: a GPU simula em float e a CPU em double. A CPU é a referência
# (é ela que bate bit a bit com o WASM do site). Como as elites são escolhidas
# pela nota da GPU, elas tendem a ser superestimadas por ela (a "maldição do
# vencedor", PASSAGEM_DE_BASTAO §5.4), e às vezes um corpo aceito na GPU é
# barrado pelo anti-trapaça da CPU. Então TODO número que vai para o relatório
# ou para o site é a nota reavaliada aqui.
#
# O que faz:
#   1. lê runs/<nome>/best.jsonl (o campeão de cada geração) e tira os
#      repetidos: o mesmo genoma costuma ser campeão por várias gerações;
#   2. junta a população final (population.jsonl), se existir;
#   3. avalia tudo na CPU e na GPU (genese-gpu-check --csv);
#   4. grava runs/<nome>/confirmacao_cpu.csv e imprime um resumo.
#
# Uso (da raiz do repositório):  python3 experiments/confirmar_cpu.py runs/L500_s4 [--threads 4]
# Custo: ~24 s de CPU por genoma (10³, 20 s simulados), dividido pelas threads.
#
# MODO --tracks (rodadas com --track-per-gen; etapa 4 do terreno, docs/AUDITORIA_TERRENO_2026-11-23.md §7.1):
#   python3 experiments/confirmar_cpu.py runs/TR_s12 --tracks [--bank 20] [--top 5] [--train-tracks 10] [--threads 2]
#   Para os `--top` melhores indivíduos da população final (pela nota de seleção), na CPU em double:
#     (a) NOTA DE TREINO RECALCULADA: a média da nota bruta nas pistas de treino que o indivíduo viu (as de `born_gen` até a
#         última geração, sementes da coluna `track_seed` do log.csv; só as últimas `--train-tracks`, por custo), comparada
#         com a média bruta que a rodada gravou (`rawMean`, da GPU em float): é a promessa "a nota é recalculável";
#     (b) NOTA NO BANCO DE TESTE: a média nas `--bank` pistas INÉDITAS (testTrackSeed(0..N−1), faixa disjunta do treino), com a
#         mesma TrackSpec e o mesmo detector da rodada (lidos do config.txt);
#     (c) a RAZÃO DE GENERALIZAÇÃO = média no banco ÷ média do treino recalculada (Nadizar 2023), e a concordância de validade
#         float (GPU) × double (CPU) em todas as simulações do banco.
#   Grava runs/<nome>/confirmacao_pistas.csv e imprime o resumo. Binário: CHECK_BIN (padrão ./build-cuda-coder/genese-gpu-check).
# =============================================================================
import csv
import os
import subprocess
import sys

# Pode ser trocado pela variável de ambiente CHECK_BIN (executável congelado de uma campanha).
BIN = os.environ.get("CHECK_BIN", "./build-cuda/genese-gpu-check")
BIN_PISTAS = os.environ.get("CHECK_BIN", "./build-cuda-coder/genese-gpu-check")


def ler_config(pasta):
    """config.txt da rodada (chave=valor), para conferir duração, grade e mundo."""
    cfg = {}
    with open(os.path.join(pasta, "config.txt")) as f:
        for linha in f:
            if "=" in linha:
                k, v = linha.strip().split("=", 1)
                cfg[k] = v
    return cfg


def genoma_de(linha):
    """O texto do genoma dentro de uma linha do .jsonl (sem reserializar: o leitor
    mínimo de genomas não aceita espaços, e assim mantemos os 17 dígitos intactos)."""
    i = linha.find('"genome":')
    return linha[i + 9:].rstrip() if i >= 0 else None


def campo(linha, nome):
    """Valor numérico de um campo simples no começo da linha (ex.: "generation")."""
    i = linha.find('"%s":' % nome)
    if i < 0:
        return ""
    j = i + len(nome) + 3
    k = j
    while k < len(linha) and linha[k] not in ",}":
        k += 1
    return linha[j:k]


def confirmar_pistas(pasta, argv):
    """Modo --tracks: ver o cabeçalho do arquivo."""
    def opcao(nome, padrao):
        return type(padrao)(argv[argv.index(nome) + 1]) if nome in argv else padrao
    banco, top, ntreino, threads = opcao("--bank", 20), opcao("--top", 5), opcao("--train-tracks", 10), opcao("--threads", 2)
    cfg = ler_config(pasta)
    if int(cfg.get("trackPerGen", "0")) <= 0:
        print("esta rodada não usou --track-per-gen; use o modo normal"); sys.exit(1)
    seeds = {}  # geração -> semente da pista de treino
    with open(os.path.join(pasta, "log.csv")) as f:
        for r in csv.DictReader(f):
            seeds[int(r["generation"])] = int(r["track_seed"])
    ultima = max(seeds)
    pop = []
    with open(os.path.join(pasta, "population.jsonl")) as f:
        for linha in f:
            if genoma_de(linha) is None:
                continue
            pop.append((float(campo(linha, "fitness")), linha))
    pop.sort(key=lambda x: -x[0])
    itens = []
    for fit, linha in pop[:top]:
        itens.append({"id": int(campo(linha, "id")), "fit": fit, "nascida": int(campo(linha, "bornGen")), "n": int(campo(linha, "nEval")),
                      "raw": float(campo(linha, "rawMean")), "linha": linha})
    cfgpath = os.path.join(pasta, "config.txt")

    def avaliar(linha, sementes):
        """gpu-check no modo pistas para UM genoma: lista de dicionários por pista (CPU double e GPU float)."""
        tmp = os.path.join(pasta, "_pistas.jsonl")
        with open(tmp, "w") as f:
            f.write(linha.rstrip("\n") + "\n")
        saida = subprocess.run([BIN_PISTAS, tmp, "--config", cfgpath, "--max", "1", "--threads", str(threads),
                                "--track-seeds", ",".join(str(x) for x in sementes)], capture_output=True, text=True)
        os.remove(tmp)
        if saida.returncode != 0:
            print("falhou:", saida.stderr); sys.exit(1)
        return list(csv.DictReader(saida.stdout.splitlines()))

    destino = os.path.join(pasta, "confirmacao_pistas.csv")
    with open(destino, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["id", "nota_selecao", "nascida", "n_aval", "bruta_gravada_gpu", "pistas_treino_usadas", "treino_cpu", "treino_gpu",
                    "erro_treino_gpu_vs_cpu", "banco_pistas", "banco_cpu", "banco_gpu", "razao_generalizacao", "validos_cpu", "validos_gpu", "validade_concorda"])
        for it in itens:
            geracoes = list(range(it["nascida"], ultima + 1))[-ntreino:]
            tr = avaliar(it["linha"], [seeds[g] for g in geracoes])
            tcpu = sum(float(r["nota_cpu"]) for r in tr) / len(tr)
            tgpu = sum(float(r["nota_gpu"]) for r in tr) / len(tr)
            bk = avaliar(it["linha"], [3 << 60 | (j + 1) for j in range(banco)])
            bcpu = sum(float(r["nota_cpu"]) for r in bk) / len(bk)
            bgpu = sum(float(r["nota_gpu"]) for r in bk) / len(bk)
            vc = sum(r["valido_cpu"] == "1" for r in bk); vg = sum(r["valido_gpu"] == "1" for r in bk)
            conc = sum(r["valido_cpu"] == r["valido_gpu"] for r in bk)
            razao = bcpu / tcpu if tcpu > 1e-9 else float("nan")
            w.writerow([it["id"], it["fit"], it["nascida"], it["n"], it["raw"], len(tr), "%.4f" % tcpu, "%.4f" % tgpu,
                        "%.4f" % ((tgpu - tcpu) / tcpu if tcpu > 1e-9 else float("nan")), banco, "%.4f" % bcpu, "%.4f" % bgpu, "%.4f" % razao,
                        vc, vg, "%d/%d" % (conc, len(bk))])
            print("id %d (nasceu na ger %d, %d avaliações): bruta gravada %.2f; treino CPU %.2f (GPU %.2f; %d pistas); banco CPU %.2f (GPU %.2f; %d pistas); "
                  "razão de generalização %.2f; validade float×double %d/%d" % (it["id"], it["nascida"], it["n"], it["raw"], tcpu, tgpu, len(tr),
                                                                          bcpu, bgpu, banco, razao, conc, len(bk)), flush=True)
    print("gravado:", destino)


def main():
    if "--tracks" in sys.argv:
        confirmar_pistas(sys.argv[1].rstrip("/"), sys.argv)
        return
    if len(sys.argv) < 2:
        print(__doc__ if __doc__ else "uso: confirmar_cpu.py runs/<nome> [--threads N]")
        sys.exit(1)
    pasta = sys.argv[1].rstrip("/")
    threads = sys.argv[sys.argv.index("--threads") + 1] if "--threads" in sys.argv else "4"
    cfg = ler_config(pasta)
    # O verificador assume 10³ e o mundo plains; avisar se a rodada for outra coisa.
    # O verificador assume grade 10; o mundo é passado (antes de 11/11 ele assumia sempre plains).
    if cfg.get("grid", "10") != "10":
        print("AVISO: o genese-gpu-check assume grade 10; esta rodada usa", cfg.get("grid"))

    # (origem, geração inicial, geração final, nota GPU registrada, linha)
    itens, vistos = [], {}
    with open(os.path.join(pasta, "best.jsonl")) as f:
        for linha in f:
            g = genoma_de(linha)
            if g is None:
                continue
            ger = campo(linha, "generation")
            if g in vistos:
                itens[vistos[g]][2] = ger  # mesmo campeão: só estende o intervalo
            else:
                vistos[g] = len(itens)
                itens.append(["campeao", ger, ger, campo(linha, "fitness"), linha])
    n_campeoes = len(itens)
    pop = os.path.join(pasta, "population.jsonl")
    if os.path.exists(pop):
        with open(pop) as f:
            for linha in f:
                if genoma_de(linha) is not None:
                    itens.append(["populacao", "", "", campo(linha, "distance"), linha])

    tmp = os.path.join(pasta, "_confirmar.jsonl")
    with open(tmp, "w") as f:
        for it in itens:
            f.write(it[4].rstrip("\n") + "\n")
    print("%s: %d campeões distintos + %d da população final; avaliando na CPU e na GPU..."
          % (pasta, n_campeoes, len(itens) - n_campeoes), flush=True)
    saida = subprocess.run([BIN, tmp, "--csv", "--max", str(len(itens)), "--threads", threads,
                            "--duration", cfg.get("duration", "20"), "--world", cfg.get("world", "plains"),
                            "--speed-rule", cfg.get("speedRule", "legacy")],  # a regra do detector da rodada (config.txt)
                           capture_output=True, text=True)
    os.remove(tmp)
    if saida.returncode != 0:
        print("falhou:", saida.stderr)
        sys.exit(1)
    linhas = list(csv.DictReader(saida.stdout.splitlines()))

    destino = os.path.join(pasta, "confirmacao_cpu.csv")
    with open(destino, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["origem", "ger_inicio", "ger_fim", "nota_registrada", "nota_cpu", "nota_gpu",
                    "valido_cpu", "valido_gpu", "pes_cpu", "retidao_cpu", "no_ar_cpu"])
        for it, r in zip(itens, linhas):
            w.writerow(it[:4] + [r["nota_cpu"], r["nota_gpu"], r["valido_cpu"], r["valido_gpu"],
                                 r["pes_cpu"], r["retidao_cpu"], r["no_ar_cpu"]])

    # Resumo: campeão final, o melhor na CPU, inválidos e erro médio.
    camp = list(zip(itens[:n_campeoes], linhas[:n_campeoes]))
    final = camp[-1]
    validos = [(it, r) for it, r in camp if r["valido_cpu"] == "1"]
    melhor = max(validos, key=lambda x: float(x[1]["nota_cpu"])) if validos else None
    invalidos = sum(1 for _, r in camp if r["valido_cpu"] != "1")
    erros = [abs(float(r["nota_gpu"]) - float(r["nota_cpu"])) / float(r["nota_cpu"])
             for _, r in camp if r["valido_cpu"] == "1" and r["valido_gpu"] == "1" and float(r["nota_cpu"]) > 1e-6]
    # (o erro só conta quem é válido nas duas: um inválido na GPU tem nota 0 e inflaria a média)
    print("campeão final (ger %s-%s): CPU %s m, GPU %s m, válido na CPU: %s"
          % (final[0][1], final[0][2], final[1]["nota_cpu"], final[1]["nota_gpu"], final[1]["valido_cpu"]))
    if melhor:
        print("melhor campeão na CPU: %s m (ger %s-%s)" % (melhor[1]["nota_cpu"], melhor[0][1], melhor[0][2]))
    print("campeões inválidos na CPU: %d de %d; erro relativo médio GPU×CPU: %.1f%%"
          % (invalidos, n_campeoes, 100 * sum(erros) / max(1, len(erros))))
    print("gravado:", destino)


if __name__ == "__main__":
    main()

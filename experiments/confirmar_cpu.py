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
# =============================================================================
import csv
import os
import subprocess
import sys

# Pode ser trocado pela variável de ambiente CHECK_BIN (executável congelado de uma campanha).
BIN = os.environ.get("CHECK_BIN", "./build-cuda/genese-gpu-check")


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


def main():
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

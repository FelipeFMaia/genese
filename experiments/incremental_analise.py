#!/usr/bin/env python3
# =============================================================================
# incremental_analise.py — Análise na CPU (double) de UM braço da evolução incremental (docs/PLANO_INCREMENTAL_2026-11-29.md §4, §5)
# -----------------------------------------------------------------------------
# Para o braço runs/<ARM> (I1 = TR, I2, I3, I4, C2, C3, C4, F, T1, ...), com a ferramenta `terreno_cpu` compilada contra a biblioteca CONGELADA:
#   (1) junta os genomas DISTINTOS (por conteúdo) das 3 últimas populações salvas (padrão: as 3 maiores population_gNNN.jsonl; I1/TR: g520, g530, g539);
#   (2) SELEÇÃO: simula todos em bank:80-84 (5 pistas) e fica com os 5 melhores, só entre os que têm >= 4 de 5 simulações VÁLIDAS (filtro simétrico
#       contra a fragilidade float x double do CF_cerebro_s13: 80% válidas);
#   (3) MEDIDA: os 5 em bank:100-119 (a nota da régua M, 20 pistas inéditas), bank:40-59 (ponte com o CF e o TR), bank:120-139 com as faixas da metade
#       de cima (banco DIFÍCIL; --track-set) e pista plana (K = 3);
#   (4) LESÕES do §4.4 no banco de teste, conforme o nível do braço (lido da máscara do config.txt): cérebro desligado (delta), mensagens, e (com os
#       sentidos liberados) tato e "sentidos zerados" (maskSenses = 1 no JSON), e (com a visão liberada) visão de pista plana e "visão zerada" (maskVision = 1);
#   (5) com --gpu-check: concordância float x double dos 5 nas pistas 100-109 (genese-gpu-check --track-seeds, usa a GPU: ~1 min).
# Saídas em runs/incremental_analise/<ARM>/: *.jsonl, *.csv de cada etapa e resumo.txt (a medida M = média dos 5 no banco de teste, inválida = 0, e a validade).
# É RETOMÁVEL: uma etapa cujo CSV já existe é pulada (apague o arquivo para refazer).
#
# Uso (pelo experiments/incremental_analise.sh, que confere o md5 do executável e compila a ferramenta):
#   incremental_analise.py <ARM> --tool <terreno_cpu> --check <genese-gpu-check> [--threads 2] [--pops auto|520,530,539] [--sel bank:80-84] [--teste bank:100-119]
#                          [--ponte bank:40-59] [--dificil bank:120-139] [--sem-dificil] [--sem-plana] [--gpu-check]
# =============================================================================
import argparse, csv, glob, json, os, re, subprocess, sys

DIFICIL = "stepMin=0.179,fenceMin=0.174,holeMin=0.44,bumpMin=0.146"  # as metades de cima das faixas calibradas (plano §4.1)


def ler_config(p):
    c = {}
    for l in open(p, errors="replace"):
        if "=" in l:
            k, v = l.rstrip("\n").split("=", 1)
            c[k] = v
    return c


def ler_csv(p):
    with open(p) as f:
        return list(csv.DictReader(f))


def simular(args, nome, genomas, pistas, extra=(), arq_cfg=None):
    """Roda `terreno_cpu simular` (se o CSV ainda não existe) e devolve as linhas."""
    saida = os.path.join(args.pasta, nome + ".csv")
    if not os.path.exists(saida):
        cmd = [args.tool, "simular", "--config", arq_cfg, "--genomas", genomas, "--pistas", pistas, "--threads", str(args.threads), *extra]
        print("  $", " ".join(cmd), flush=True)
        tmp = saida + ".tmp"
        with open(tmp, "w") as f:
            subprocess.run(["nice", "-n", "10", *cmd], stdout=f, check=True)
        os.replace(tmp, saida)
    return ler_csv(saida)


def por_genoma(rows):
    """id → (média das notas, nº de válidas, nº de simulações); inválida vale 0."""
    d = {}
    for r in rows:
        a = d.setdefault(int(r["id"]), [0.0, 0, 0])
        a[0] += float(r["nota"]); a[1] += int(r["valido"]); a[2] += 1
    return {i: (a[0] / a[2], a[1], a[2]) for i, a in d.items()}


def media_5(rows, ids):
    pg = por_genoma(rows)
    notas = [pg[i][0] for i in ids]
    validas = sum(pg[i][1] for i in ids)
    total = sum(pg[i][2] for i in ids)
    return sum(notas) / len(notas), validas / total


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("arm")
    ap.add_argument("--tool", required=True)
    ap.add_argument("--check", default="")
    ap.add_argument("--threads", type=int, default=2)
    ap.add_argument("--pops", default="auto")
    ap.add_argument("--sel", default="bank:80-84")
    ap.add_argument("--teste", default="bank:100-119")
    ap.add_argument("--ponte", default="bank:40-59")
    ap.add_argument("--dificil", default="bank:120-139")
    ap.add_argument("--sem-dificil", action="store_true")
    ap.add_argument("--sem-plana", action="store_true")
    ap.add_argument("--gpu-check", action="store_true")
    ap.add_argument("--runs", default="runs")
    args = ap.parse_args()
    run = os.path.join(args.runs, args.arm)
    args.pasta = os.path.join(args.runs, "incremental_analise", args.arm)
    os.makedirs(args.pasta, exist_ok=True)
    cfgp = os.path.join(run, "config.txt")
    cfg = ler_config(cfgp)
    out = []

    # ---- (1) genomas distintos das 3 últimas populações
    if args.pops == "auto":
        gens = sorted(int(re.search(r"population_g(\d+)\.jsonl", p).group(1)) for p in glob.glob(os.path.join(run, "population_g*.jsonl")))
        gens = gens[-3:]
    else:
        gens = [int(x) for x in args.pops.split(",")]
    vistos, linhas = {}, []
    for g in gens:
        for l in open(os.path.join(run, f"population_g{g:03d}.jsonl")):
            if not l.strip():
                continue
            chave = l[l.index('"genome":') + 9:].strip()
            if chave not in vistos:
                vistos[chave] = 1
                linhas.append(l)
    todos = os.path.join(args.pasta, "distintos.jsonl")
    open(todos, "w").writelines(linhas)
    print(f"{args.arm}: populações g{gens}: {len(linhas)} genomas distintos", flush=True)
    out.append(f"populações usadas: {gens}; genomas distintos: {len(linhas)}")

    # ---- (2) seleção em bank:80-84, filtro >= 4/5 válidas, os 5 melhores
    sel = simular(args, "selecao", todos, args.sel, arq_cfg=cfgp)
    pg = por_genoma(sel)
    elegiveis = sorted((i for i, (m, v, n) in pg.items() if v >= 0.8 * n), key=lambda i: (-pg[i][0], i))
    escolhidos = elegiveis[:5]
    out.append(f"seleção ({args.sel}): {len(elegiveis)} de {len(pg)} genomas com >= 80% das simulações válidas; escolhidos {escolhidos}"
               + ("  [AVISO: menos de 5 elegíveis]" if len(escolhidos) < 5 else ""))
    if not escolhidos:
        print("nenhum genoma elegível"); sys.exit(2)
    por_id = {}
    for l in linhas:
        por_id[int(re.search(r'"id":(\d+)', l).group(1))] = l
    top5 = os.path.join(args.pasta, "top5.jsonl")
    open(top5, "w").writelines(por_id[i] for i in escolhidos)

    # ---- (3) medidas
    teste = simular(args, "teste", top5, args.teste, arq_cfg=cfgp)
    m, val = media_5(teste, escolhidos)
    out.append(f"TESTE ({args.teste}): M = {m:.4f} m (média dos 5, inválida = 0); validade {100 * val:.1f}%; por genoma: " +
               ", ".join(f"{i}: {por_genoma(teste)[i][0]:.3f}" for i in escolhidos))
    obst = [int(r["obst"]) for r in teste]
    out.append(f"  obstáculos vencidos por simulação: média {sum(obst) / len(obst):.2f}; maior cerca {max(float(r['max_cerca']) for r in teste):.3f} m; maior degrau {max(float(r['max_degrau']) for r in teste):.3f} m")
    ponte = simular(args, "ponte", top5, args.ponte, arq_cfg=cfgp)
    m2, v2 = media_5(ponte, escolhidos)
    out.append(f"PONTE ({args.ponte}): M = {m2:.4f} m; validade {100 * v2:.1f}%")
    if not args.sem_dificil:
        dif = simular(args, "dificil", top5, args.dificil, extra=("--track-set", DIFICIL), arq_cfg=cfgp)
        m3, v3 = media_5(dif, escolhidos)
        o3 = [int(r["obst"]) for r in dif]
        out.append(f"DIFÍCIL ({args.dificil}, {DIFICIL}): M = {m3:.4f} m; validade {100 * v3:.1f}%; obstáculos vencidos/simulação {sum(o3) / len(o3):.2f}")
    if not args.sem_plana:
        pl = simular(args, "plana", top5, "plana", extra=("--k-de", "0", "--k-ate", "2"), arq_cfg=cfgp)
        m4, v4 = media_5(pl, escolhidos)
        out.append(f"PLANA (K = 3): M = {m4:.4f} m; validade {100 * v4:.1f}%")

    # ---- (4) lesões (nível pelo config.txt: maskSenses → sem sentidos; maskVision → sem visão; aberto → tudo)
    if cfg.get("brainOn") == "1":
        nivel = 2 if cfg.get("brain.maskSenses") == "1" else (1 if cfg.get("brain.maskVision") == "1" else 0)
        conds = [("delta", ["--lesao", "delta"], None), ("mensagens", ["--lesao", "mensagens"], None)]
        if nivel <= 1:
            conds += [("tato", ["--lesao", "tato"], None), ("sentidos_zerados", [], ('"maskSenses":0', '"maskSenses":1'))]
        if nivel == 0:
            conds += [("visao_plana", ["--lesao", "visao"], None), ("visao_zerada", [], ('"maskVision":0', '"maskVision":1'))]
        base = M_intacto = m
        for nome, extra, edit in conds:
            arq = top5
            if edit:
                arq = os.path.join(args.pasta, f"top5_{nome}.jsonl")
                open(arq, "w").write("".join(l.replace(edit[0], edit[1]) for l in open(top5)))
            r = simular(args, f"lesao_{nome}", arq, args.teste, extra=extra, arq_cfg=cfgp)
            mm, vv = media_5(r, escolhidos)
            out.append(f"LESÃO {nome}: M = {mm:.4f} m ({100 * (mm - base) / base:+.1f}% sobre o intacto {base:.4f}); validade {100 * vv:.1f}%")
    else:
        out.append("(sem cérebro: sem lesões)")

    # ---- (5) float x double nos 5, pistas 100-109 (usa a GPU; só com --gpu-check)
    if args.gpu_check:
        sementes = ",".join(str((0x3 << 60) | (j + 1)) for j in range(100, 110))
        saida = os.path.join(args.pasta, "float_double.csv")
        if not os.path.exists(saida):
            cmd = [args.check, top5, "--max", "5", "--config", cfgp, "--track-seeds", sementes, "--threads", str(args.threads), "--csv"]
            print("  $", " ".join(cmd), flush=True)
            with open(saida + ".tmp", "w") as f:
                subprocess.run(cmd, stdout=f, check=True)
            os.replace(saida + ".tmp", saida)
        fd = ler_csv(saida)
        igual = sum(1 for r in fd if r["valido_cpu"] == r["valido_gpu"])
        dif = [abs(float(r["nota_cpu"]) - float(r["nota_gpu"])) for r in fd]
        out.append(f"FLOAT x DOUBLE (pistas 100-109, os 5): {igual} de {len(fd)} simulações com a mesma validade; |nota_cpu − nota_gpu| médio {sum(dif) / len(dif):.3f} m")
    open(os.path.join(args.pasta, "resumo.txt"), "w").write("\n".join(out) + "\n")
    print("\n".join(out))


if __name__ == "__main__":
    main()

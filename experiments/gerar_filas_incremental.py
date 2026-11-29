#!/usr/bin/env python3
# =============================================================================
# gerar_filas_incremental.py — Gera as filas da evolução incremental (docs/PLANO_INCREMENTAL_2026-11-29.md §3, §9 E7). NÃO LANÇA NADA.
# -----------------------------------------------------------------------------
# Escreve experiments/incremental_s1X_{A,B,C,extA,extB,extC}.txt para as sementes 12, 13 e 14 (formato "NOME | argumentos" do fila.sh, com GATE do md5).
# Cada arquivo é uma FILA LANÇÁVEL, só por experiments/lancar.sh (que confere árvore limpa, md5, fumaça de 3 gerações e liga o vigia):
#   BIN=runs/bin_incremental/genese-evolve-gpu experiments/lancar.sh experiments/incremental_s12_A.txt 2 experiments/incremental.md5
# Os arquivos são separados por ETAPA porque a fumaça do lancar.sh roda cada linha, e a linha de uma etapa precisa da população final da anterior:
#   A   F (900 ger., o "tudo de uma vez"), I2 (corpo travado + cérebro sem sentidos) e C2 (corpo travado, só ritmo): só dependem do TR; T1 (só 12 e 13): só do SENS
#   B   I3 (+ sentidos locais) e C3 (continua sem sentidos): dependem do I2 TERMINADO (runs/I2_s1X/population_g299.jsonl)
#   C   I4 (+ visão) e C4 (continua sem visão): dependem do I3 TERMINADO
#   extA/extB/extC  EXTENSÃO de +100 gerações (300 → 400) dos braços de cada etapa, continuando do checkpoint (--resume), com as mesmas pistas por geração,
#                   idades e linhagem de uma rodada direta de 400 (portão experiments/portao_retomada.sh). Só depois que a etapa correspondente terminou.
# Decisões do Felipe (29/11): 300 gerações por etapa e, se sobrar tempo, +100 até 400 (as extensões acima). AINDA ABERTAS e deixadas como estão:
#   • energia como 3º objetivo nas etapas travadas: MANTIDA como no TR/CF (a opção alternativa é --afpo-objectives dist,age, que NÃO existe no código);
#   • pré-teste da pista difícil (CPU, ~1 h) antes de decidir a variante I4-dif/C4-dif: NÃO feito; a variante não está nas filas.
# Sementes: etapa k usa 1000·k + 2000 + s?? → I2/C2/F/T1: 2001x (20012), I3/C3: 3001x (30012), I4/C4: 4001x (40012); o --track-seed é o da família do TR (12, 13, 14) e o
# --track-gen-offset é o instante absoluto em que a etapa começa (540, 840, 1140): todas as rodadas no mesmo instante veem a MESMA pista.
# =============================================================================
import os
import re

RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
BASE = ("--gpu --threads 1 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 "
        "--synth-mode pareto --synth-age median --genocide-patience 50 --protect-threshold 0.004 --track-per-gen 1 --speed-rule v2 --track-spec calibrated")


def salvar(gens, fim):
    """--save-pop-at: a cada 10 gerações e a última de cada trecho (0,10,...,290,299 para 300)."""
    g = list(range(0, gens, 10))
    for f in fim:
        if f not in g:
            g.append(f)
    return ",".join(str(x) for x in sorted(g))


def linha(nome, args):
    return f"{nome} | {BASE} {args} --name {nome}"


CAB = """# Fila da EVOLUÇÃO INCREMENTAL, semente {s}, {titulo}. Gerada por experiments/gerar_filas_incremental.py (29/11, Coder). NÃO LANÇAR sem o Orquestrador.
# Lançar (da raiz):  BIN=runs/bin_incremental/genese-evolve-gpu experiments/lancar.sh experiments/{arq} 2 experiments/incremental.md5   (NUNCA o fila.sh direto)
# Executável: o CONGELADO em runs/bin_incremental/ (md5 em experiments/incremental.md5). Plano: docs/PLANO_INCREMENTAL_2026-11-29.md.
# {dep}
# Valores que ainda dependem do Felipe: 300 gerações por etapa já decididas (+100 de extensão, arquivos ext*); energia como 3º objetivo MANTIDA (como no TR/CF);
# pré-teste da pista difícil (variante I4-dif/C4-dif) NÃO feito e fora das filas.
GATE md5sum --status -c experiments/incremental.md5
"""


def gerar():
    saida = {}
    for s in (12, 13, 14):
        tr = f"runs/TR_s{s}/population_g539.jsonl"
        fam = f"--track-seed {s}"
        # ---- etapa A
        cab = CAB.format(s=s, titulo="etapa A (F, I2, C2" + (", T1" if s in (12, 13) else "") + ")", arq=f"incremental_s{s}_A.txt",
                         dep=f"Depende só de runs/TR_s{s} (população g539)" + (f" e de runs/SENS_s{s} (T1)" if s in (12, 13) else "") + ". Ordem sugerida: F primeiro (900 ger., a mais longa).")
        L = [cab]
        L.append(linha(f"F_s{s}", f"--init-pop {tr} --freeze-body --brain media --seed 2001{s - 10} {fam} --track-gen-offset 540 --gens 900 "
                                 f"--save-pop-at {salvar(900, [299, 599, 899])} --save-state-at 299,599,899"))
        L.append(linha(f"I2_s{s}", f"--init-pop {tr} --freeze-body --brain media --brain-mask senses --seed 2001{s - 10} {fam} --track-gen-offset 540 --gens 300 "
                                  f"--save-pop-at {salvar(300, [299])} --save-state-at 299"))
        L.append(linha(f"C2_s{s}", f"--init-pop {tr} --freeze-body --seed 2001{s - 10} {fam} --track-gen-offset 540 --gens 300 "
                                  f"--save-pop-at {salvar(300, [299])} --save-state-at 299"))
        if s in (12, 13):
            L.append(linha(f"T1_s{s}", f"--init-pop runs/SENS_s{s}/population_g539.jsonl --brain media --seed 2001{s - 10} {fam} --track-gen-offset 540 --gens 900 "
                                       f"--save-pop-at {salvar(900, [299, 599, 899])} --save-state-at 299,599,899"))
        saida[f"incremental_s{s}_A.txt"] = "\n".join(L) + "\n"
        # ---- etapa B
        cab = CAB.format(s=s, titulo="etapa B (I3, C3)", arq=f"incremental_s{s}_B.txt", dep=f"Depende de runs/I2_s{s}/population_g299.jsonl (I2 TERMINADO). I3 e C3 partem da MESMA população e veem as mesmas pistas.")
        i2 = f"runs/I2_s{s}/population_g299.jsonl"
        L = [cab]
        L.append(linha(f"I3_s{s}", f"--init-pop {i2} --freeze-body --brain media --brain-mask vision --seed 3001{s - 10} {fam} --track-gen-offset 840 --gens 300 "
                                  f"--save-pop-at {salvar(300, [299])} --save-state-at 299"))
        L.append(linha(f"C3_s{s}", f"--init-pop {i2} --freeze-body --brain media --brain-mask senses --seed 3001{s - 10} {fam} --track-gen-offset 840 --gens 300 "
                                  f"--save-pop-at {salvar(300, [299])} --save-state-at 299"))
        saida[f"incremental_s{s}_B.txt"] = "\n".join(L) + "\n"
        # ---- etapa C
        cab = CAB.format(s=s, titulo="etapa C (I4, C4)", arq=f"incremental_s{s}_C.txt", dep=f"Depende de runs/I3_s{s}/population_g299.jsonl (I3 TERMINADO). I4 e C4 partem da MESMA população e veem as mesmas pistas.")
        i3 = f"runs/I3_s{s}/population_g299.jsonl"
        L = [cab]
        L.append(linha(f"I4_s{s}", f"--init-pop {i3} --freeze-body --brain media --seed 4001{s - 10} {fam} --track-gen-offset 1140 --gens 300 "
                                  f"--save-pop-at {salvar(300, [299])} --save-state-at 299"))
        L.append(linha(f"C4_s{s}", f"--init-pop {i3} --freeze-body --brain media --brain-mask vision --seed 4001{s - 10} {fam} --track-gen-offset 1140 --gens 300 "
                                  f"--save-pop-at {salvar(300, [299])} --save-state-at 299"))
        saida[f"incremental_s{s}_C.txt"] = "\n".join(L) + "\n"
        # ---- extensões (+100): os MESMOS argumentos da rodada de origem, --gens 400, --name <origem>x e --resume do checkpoint da geração 299
        for letra, nomes in (("A", ("I2", "C2")), ("B", ("I3", "C3")), ("C", ("I4", "C4"))):
            origem = saida[f"incremental_s{s}_{letra}.txt"].splitlines()
            arq = f"incremental_s{s}_ext{letra}.txt"
            L = [CAB.format(s=s, titulo=f"EXTENSÃO +100 (300 → 400) da etapa {letra} ({', '.join(nomes)})", arq=arq,
                            dep="Só depois que a etapa terminou: precisa de runs/<braço>/state_g299.ckpt (a fumaça do lancar.sh recusa se faltar). A pasta nova é <braço>x: "
                                "cópia da origem + as gerações 300..399; a origem fica intacta. Os argumentos são os da origem (o --resume confere o config.txt).")]
            for l in origem:
                if "|" not in l or l.startswith("#") or l.startswith("GATE"):
                    continue
                nome, args = [x.strip() for x in l.split("|", 1)]
                if nome.split("_")[0] not in nomes:
                    continue
                args = args.replace(f"--name {nome}", f"--name {nome}x").replace("--gens 300", "--gens 400")
                args = re.sub(r"--save-pop-at \S+", "--save-pop-at " + ",".join(str(x) for x in list(range(300, 400, 10)) + [399]), args)
                args = re.sub(r"--save-state-at \S+", "--save-state-at 399", args)
                args += f" --resume runs/{nome}/state_g299.ckpt"
                L.append(f"{nome}x | {args}")
            saida[arq] = "\n".join(L) + "\n"
    return saida


if __name__ == "__main__":
    for arq, texto in gerar().items():
        with open(os.path.join(RAIZ, "experiments", arq), "w") as f:
            f.write(texto)
        print("escrito", arq)

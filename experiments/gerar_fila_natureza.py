#!/usr/bin/env python3
"""Gera experiments/natureza_jobs.txt (DIARIO 02/12, "Natureza"): corpos da natureza (grade pronta), cego x cérebro, 300 gerações.

Mesma linha do CF de 27/11 / CFB (experiments/sentidos_CFB_jobs.txt), trocando `--fixed-body <genoma>` por `--fixed-grid <corpo>`.
A semente é COMUM ao par cego/cérebro (a CPPN de ritmo inicial sai da semente: os dois braços partem do mesmo bicho). Uma semente por corpo.
Uso: python3 experiments/gerar_fila_natureza.py > experiments/natureza_jobs.txt
"""
CORPOS = [("quadrupede10", "quad", 221), ("lagarta10", "lagarta", 222), ("hexapode10", "hexa", 223)]
BASE = ("--gpu --threads 1 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 "
        "--synth-mode pareto --synth-age median --genocide-patience 50 --protect-threshold 0.004 --track-per-gen 1 --speed-rule v2 "
        "--track-spec calibrated --gens 300 --save-pop-at " + ",".join(str(g) for g in list(range(0, 300, 10)) + [299]))
print("# Natureza (02/12, Felipe): corpos PRONTOS no formato da natureza (grade de voxels com osso e músculo, core/body/natureza.hpp), só o ritmo evolui")
print("# (cego) ou ritmo + cérebro (--brain media), na pista calibrada com obstáculos, 300 gerações, mesma linha do CF de 27/11. Semente comum ao par.")
print("# Lançar: BIN=runs/bin_natureza/genese-evolve-gpu experiments/lancar.sh experiments/natureza_jobs.txt 2 experiments/natureza.md5")
print("# Gerado por experiments/gerar_fila_natureza.py")
print("GATE md5sum --status -c experiments/natureza.md5")
for corpo, rot, seed in CORPOS:
    for braco, extra in (("cego", ""), ("cerebro", " --brain media")):
        nome = f"NAT_{braco}_{rot}"
        print(f"{nome} | {BASE} --seed {seed} --fixed-grid {corpo}{extra} --name {nome}")

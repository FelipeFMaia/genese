#!/usr/bin/env bash
# =============================================================================
# terreno_analise.sh — Roda a régua do terreno (TR × TR0) para UMA semente, só na CPU (double), com nice 10
# -----------------------------------------------------------------------------
# Régua: docs/AUDITORIA_TERRENO_2_2026-11-25.md §6, em leitura descritiva (3 sementes; DIARIO 25/11).
# O que faz:
#   1. compila analysis/terreno_cpu.cpp contra a biblioteca do núcleo do executável congelado da campanha
#      (build-cuda-coder/libgenese_core.a, a mesma de runs/bin_terreno; o portão de md5 abaixo confere os executáveis);
#   2. confere que as duas rodadas da semente terminaram e que o TrackSpec do config.txt é a calibrada espelhada;
#   3. roda analysis/terreno_campanha.py simular (retomável: as etapas prontas são puladas).
# Não usa a GPU. Custo medido na semente 12: ver docs/RELATORIO_TERRENO_2026-11-26.md.
#
# Uso (da raiz do repositório):   experiments/terreno_analise.sh 13 [THREADS=3]
# Depois:                          python3 analysis/terreno_campanha.py relatorio --sementes 12 13 14
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")/.."
SEM="${1:?uso: experiments/terreno_analise.sh <semente> [threads]}"
THREADS="${2:-3}"
OUT=runs/terreno_analise
mkdir -p "$OUT"

# Portão: os executáveis congelados da campanha são os registrados (a biblioteca usada é a do mesmo build).
md5sum --status -c experiments/terreno.md5 || { echo "md5 do executável congelado não confere (experiments/terreno.md5)"; exit 1; }
cmp -s runs/bin_terreno/genese-gpu-check build-cuda-coder/genese-gpu-check || { echo "build-cuda-coder mudou desde o congelamento: a biblioteca do núcleo pode ser outra"; exit 1; }

# Compila a ferramenta (mesmas flags do projeto: sem fast-math, sem FMA).
nice -n 10 g++ -O2 -std=c++17 -fno-fast-math -ffp-contract=off -Icore analysis/terreno_cpu.cpp \
    build-cuda-coder/libgenese_core.a -lpthread -o "$OUT/terreno_cpu"

for B in TR TR0; do
  R="runs/${B}_s${SEM}"
  [ -f "$R/population.jsonl" ] || { echo "$R ainda não terminou (sem population.jsonl)"; exit 1; }
  "$OUT/terreno_cpu" spec --config "$R/config.txt" | tee "$OUT/s${SEM}_${B}_spec.txt"
  grep -q "trackspec_igual_calibrada=1 espelho=1" "$OUT/s${SEM}_${B}_spec.txt" || { echo "$R: TrackSpec/espelho inesperados"; exit 1; }
done

/usr/bin/time -v nice -n 10 python3 analysis/terreno_campanha.py simular --semente "$SEM" --threads "$THREADS" \
    2> >(tee "$OUT/s${SEM}_tempo.txt" >&2) | tee "$OUT/s${SEM}_simular.log"

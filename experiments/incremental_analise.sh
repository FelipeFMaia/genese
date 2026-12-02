#!/usr/bin/env bash
# =============================================================================
# incremental_analise.sh — Análise na CPU (double) de um braço da evolução incremental, com o executável CONGELADO
# -----------------------------------------------------------------------------
# 1. RECUSA rodar se o md5 dos executáveis de runs/bin_incremental não bater com experiments/incremental.md5 (uma rodada com cérebro só se analisa com o código
#    que a gerou: um executável antigo leria o genoma e o avaliaria CEGO, em silêncio);
# 2. compila analysis/terreno_cpu.cpp contra a biblioteca do núcleo CONGELADA (runs/bin_incremental/libgenese_core.a);
# 3. roda experiments/incremental_analise.py (seleção em bank:80-84, medida em bank:100-119, ponte 40-59, difícil 120-139, plana K = 3, lesões, float x double).
# Não usa a GPU, salvo com --gpu-check (o genese-gpu-check congelado, ~1 min).
#
# Uso (da raiz):  experiments/incremental_analise.sh <ARM> [threads=2] [outras opções do incremental_analise.py, ex.: --gpu-check --pops 520,530,539]
#   ex.: experiments/incremental_analise.sh I2_s12 2 --gpu-check
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")/.."
ARM="${1:?uso: incremental_analise.sh <braço em runs/> [threads] [opções]}"
THREADS="${2:-2}"
shift 2 2>/dev/null || shift $# 2>/dev/null || true
md5sum --status -c experiments/incremental.md5 || { echo "RECUSADO: o md5 dos executáveis congelados não confere (experiments/incremental.md5)"; exit 1; }
OUT=runs/incremental_analise
mkdir -p "$OUT"
# (02/12) Compila com os FONTES do commit que gerou a biblioteca congelada (ca57c1e), e não com os da árvore atual: depois do
# congelamento, o Genome ganhou campos (fixedGrid, da Natureza), e cabeçalhos novos contra a .a antiga quebram a ABI (std::bad_alloc).
SRC=$(mktemp -d); git archive ca57c1e core analysis/terreno_cpu.cpp | tar -x -C "$SRC"
nice -n 10 g++ -O2 -std=c++17 -fno-fast-math -ffp-contract=off -I"$SRC/core" "$SRC/analysis/terreno_cpu.cpp" runs/bin_incremental/libgenese_core.a -lpthread -o "$OUT/terreno_cpu_incremental"
rm -rf "$SRC"
exec python3 experiments/incremental_analise.py "$ARM" --tool "$OUT/terreno_cpu_incremental" --check runs/bin_incremental/genese-gpu-check --threads "$THREADS" "$@"

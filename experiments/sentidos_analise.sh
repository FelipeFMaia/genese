#!/usr/bin/env bash
# =============================================================================
# sentidos_analise.sh — Análise na CPU (double) de uma rodada COM CÉREBRO, com as LESÕES do plano §5.6
# -----------------------------------------------------------------------------
# 1. CONFERE o md5 dos executáveis congelados (experiments/sentidos.md5): uma rodada com cérebro só se analisa com o código que a gerou
#    (um executável antigo leria o genoma e o avaliaria CEGO, em silêncio: risco R4 do plano);
# 2. compila analysis/terreno_cpu.cpp contra a biblioteca do núcleo CONGELADA (runs/bin_sentidos/libgenese_core.a);
# 3. simula os genomas de um arquivo nas pistas pedidas em CPU double, uma vez por condição:
#      intacto | visao (faixa de pista falsa: a da pista plana) | tato | mensagens | delta (cérebro desligado, δ = 0)
#    e grava runs/sentidos_analise/<rodada>_<condição>.csv (o mesmo CSV do terreno_cpu simular).
# Se a visão de pista falsa derruba a nota e o cérebro desligado derruba mais, o bicho USA o que vê e o cérebro trabalha.
#
# Uso (da raiz):  experiments/sentidos_analise.sh <rodada> <population.jsonl> <pistas: bank:40-59 | seeds:a,b> [threads=2] [condições="intacto visao tato mensagens delta"]
#   ex.: experiments/sentidos_analise.sh SENS_s12 runs/SENS_s12/population.jsonl bank:40-59 2
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")/.."
R="${1:?uso: sentidos_analise.sh <rodada> <population.jsonl> <pistas> [threads] [condições]}"
POP="${2:?}"; PISTAS="${3:?}"; THREADS="${4:-2}"; CONDS="${5:-intacto visao tato mensagens delta}"
md5sum --status -c experiments/sentidos.md5 || { echo "md5 dos executáveis congelados não confere (experiments/sentidos.md5)"; exit 1; }
OUT=runs/sentidos_analise
mkdir -p "$OUT"
nice -n 10 g++ -O2 -std=c++17 -fno-fast-math -ffp-contract=off -Icore analysis/terreno_cpu.cpp runs/bin_sentidos/libgenese_core.a -lpthread -o "$OUT/terreno_cpu_sentidos"
for c in $CONDS; do
  L=""; [ "$c" != intacto ] && L="--lesao $c"
  echo "== $R, $c =="
  nice -n 10 "$OUT/terreno_cpu_sentidos" simular --config "runs/$R/config.txt" --genomas "$POP" --pistas "$PISTAS" --threads "$THREADS" $L > "$OUT/${R}_${c}.csv"
done
echo "CSVs em $OUT/${R}_<condição>.csv"

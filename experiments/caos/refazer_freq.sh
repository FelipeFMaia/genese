#!/usr/bin/env bash
# =============================================================================
# refazer_freq.sh — Refação da MEDICAO_CAOS (docs/MEDICAO_CAOS_2026-11-12.md) com perturbação de
# FREQUÊNCIA em vez da translação rígida (adendo do Auditor, docs/AUDITORIA_CAMPANHA_LONGA_2026-11-19.md).
# Mesmo desenho: 5 rodadas × 10 genomas da população final (os 5 melhores + 5 sorteados, mesma semente)
# = 50 genomas × 10 avaliações = 500 simulações de 20 s na CPU (~3,9 s cada: ~33 min de CPU).
# k = 0 exata; k = 1..9 com a frequência × (1 + d), |d| em [1e-9, 1e-8] (freqPerturbation, neat.hpp).
# Uso (da raiz do repositório):  experiments/caos/refazer_freq.sh [threads=2]
# Saídas: runs/caos_freq_2026-11-19_raw.csv (uma linha por avaliação) e runs/caos_freq_2026-11-19.csv
# (uma linha por genoma, como runs/caos_2026-11-12.csv); o resumo (CV, % com CV > 10%) vai para a tela e
# para runs/caos_freq_2026-11-19.txt. Compara com a medição antiga: ela deu 6% (3 de 50) com CV > 10%.
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")/../.."
THREADS=${1:-2}
BIN=build-coder/genese-caos
if [ ! -x "$BIN" ]; then   # compila contra a biblioteca do núcleo (build-coder/libgenese_core.a)
  g++ -O2 -ffp-contract=off -fno-fast-math -std=c++17 -Icore experiments/caos/medicao_caos.cpp \
      build-coder/libgenese_core.a -o "$BIN" -lpthread
fi
nice -n 19 "$BIN" runs/caos_freq_2026-11-19_raw.csv "$THREADS" --perturb freq \
    runs/T2_a20_f10_s6 runs/M_plains_s7 runs/S_nobi_s8 runs/S_nobi_s9 runs/S_bi_s7
python3 experiments/caos/analise_caos.py runs/caos_freq_2026-11-19_raw.csv runs/caos_freq_2026-11-19.csv \
    | tee runs/caos_freq_2026-11-19.txt

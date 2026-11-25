#!/usr/bin/env bash
# =============================================================================
# e34_verificacao.sh — E3-4 da auditoria do terreno (docs/AUDITORIA_TERRENO_2026-11-23.md): o modo pista é reproduzível na CPU
# -----------------------------------------------------------------------------
# Uso: experiments/e34_verificacao.sh runs/<rodada com --track-per-gen e --save-pop-at 0,1,2,...> [nº de gerações=3] [batch=4]
#   (i)  GPU double = CPU double, bit a bit, nas pistas das primeiras gerações: para cada geração g < N, os genomas de
#        population_gNNN.jsonl na pista de semente `track_seed` do log.csv (o TrackSpec, o braço plano e o detector vêm do
#        config.txt): `genese-gpu-proto --genomes ... --track-seed S --config config.txt` (a física em double da GPU tem de
#        bater com a CPU em todas as criaturas).
#   (ii) NOTA RECALCULÁVEL: `confirmar_cpu.py --tracks` recalcula, na CPU em double, a média bruta nas pistas que o indivíduo
#        viu (born_gen..última geração, sementes do log.csv) e compara com a gravada pela rodada (`rawMean`, da GPU em float).
# Rodadas que só gravaram algumas populações (ex.: --save-pop-at 0,10,20,29): GENS="0 10 29" experiments/e34_verificacao.sh runs/X
#   (a lista da variável GENS substitui "as primeiras N gerações").
# Binários: PROTO (padrão ./build-cuda-coder/genese-gpu-proto) e CHECK_BIN para o confirmar_cpu.py.
# =============================================================================
set -eu
RUN=${1:?uso: e34_verificacao.sh runs/<rodada> [geracoes] [batch]}
N=${2:-3}
BATCH=${3:-4}
PROTO=${PROTO:-./build-cuda-coder/genese-gpu-proto}
COL=$(head -1 "$RUN/log.csv" | tr ',' '\n' | grep -n '^track_seed$' | cut -d: -f1)
for g in ${GENS:-$(seq 0 $((N - 1)))}; do
  SEED=$(awk -F, -v g="$g" -v c="$COL" 'NR > 1 && $1 == g { print $c }' "$RUN/log.csv")
  POP=$(printf '%s/population_g%03d.jsonl' "$RUN" "$g")
  echo "geração $g, pista $SEED, $POP"
  "$PROTO" --genomes "$POP" --batch "$BATCH" --cpu "$BATCH" --track-seed "$SEED" --config "$RUN/config.txt" | grep -E "IDÊNTICO|DIFERE|GPU double:" || true
done

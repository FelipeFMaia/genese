#!/usr/bin/env bash
# =============================================================================
# gpu_identidade_replicas.sh — Prova que as réplicas da GPU (--gpu-replicas) DESLIGADAS
# não mudam nada: um executável de referência (ex.: o congelado da campanha) e o novo,
# com os mesmos argumentos e SEM a opção, têm de gerar log.csv (menos a coluna `seconds`),
# best.jsonl e population.jsonl idênticos. Também confere que a opção ligada roda e deixa
# gpuReplicas=R no config.txt (a escolha da rodada fica gravada).
# Uso: tests/gpu_identidade_replicas.sh <executavel_referencia> <executavel_novo> [gerações=4]
# =============================================================================
set -euo pipefail
REF=${1:?executável de referência}; NEW=${2:?executável novo}; GENS=${3:-4}
T=$(mktemp -d)
ARGS="--gpu --threads 1 --selection afpo --grid 10 --pop 25 --gens $GENS --duration 20 --seed 8 \
--material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --no-replays --save-pop-at 0,2"
nice "$REF" $ARGS --name ref --runs "$T" > /dev/null
nice "$NEW" $ARGS --name novo --runs "$T" > /dev/null
diff <(cut -d, -f1-12,14- "$T/ref/log.csv") <(cut -d, -f1-12,14- "$T/novo/log.csv")
for f in best.jsonl population.jsonl population_g002.jsonl lineage.csv; do cmp "$T/ref/$f" "$T/novo/$f"; done
echo "OK: com R = 1 o executável novo é idêntico ao de referência ($GENS gerações; log, best, populações, linhagem)"
nice "$NEW" $ARGS --gens 2 --gpu-replicas 3 --name rep --runs "$T" > /dev/null
grep -q "^gpuReplicas=3$" "$T/rep/config.txt" && echo "OK: --gpu-replicas 3 rodou e gravou gpuReplicas=3 no config.txt"
rm -rf "$T"

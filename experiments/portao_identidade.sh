#!/usr/bin/env bash
# =============================================================================
# portao_identidade.sh — Portão de identidade: com TODAS as opções novas desligadas, o executável novo faz exatamente o que o
# congelado fazia (docs/PLANO_TERRENO_2026-11-22.md §2; AUDITORIA_TERRENO_2026-11-23.md §4.3.1 e §7.1 item 7)
# -----------------------------------------------------------------------------
# Config da LG_lim (AFPO, pop 25, 10³, 20 s, síntese Pareto, --robust-record 3, GPU), semente 12, 40 gerações, nos dois executáveis.
# Compara byte a byte: log.csv (sem a coluna `seconds`), lineage.csv, audit.csv, best.jsonl, population.jsonl e as populações
# gravadas, e o config.txt (fora da proveniência e das linhas novas).
# Uso: experiments/portao_identidade.sh <executável congelado> <executável novo> <pasta de saída> [gerações=40]
#   ex.: experiments/portao_identidade.sh runs/bin_fase3/genese-evolve-gpu build-cuda-coder/genese-evolve-gpu /tmp/portao
# =============================================================================
set -eu
OLD=${1:?}; NEW=${2:?}; OUT=${3:?}; GENS=${4:-40}
mkdir -p "$OUT"
ARGS="--gpu --threads 1 --seed 12 --gens $GENS --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --synth-mode pareto --synth-age median --genocide-patience 50 --robust-record 3 --robust-threads 1 --protect-threshold 0.004 --save-pop-at 0,10,20,30,$((GENS - 1)) --no-replays"
nice -n 10 "$OLD" $ARGS --name gate_old --runs "$OUT/runs" --viewer "$OUT/v" > "$OUT/old.out" 2>&1 &
P1=$!
nice -n 10 "$NEW" $ARGS --name gate_new --runs "$OUT/runs" --viewer "$OUT/v" > "$OUT/new.out" 2>&1 &
P2=$!
wait $P1 $P2
cd "$OUT/runs"
python3 - <<'PY'
import csv
a = list(csv.reader(open('gate_old/log.csv'))); b = list(csv.reader(open('gate_new/log.csv')))
i = a[0].index('seconds')
strip = lambda t: [[x for k, x in enumerate(r) if k != i] for r in t]
print('log.csv (sem seconds) idêntico:', strip(a) == strip(b), '| linhas', len(a) - 1, len(b) - 1)
PY
FALHA=0
for f in lineage.csv audit.csv best.jsonl population.jsonl $(cd gate_old; ls population_g*.jsonl); do
  if cmp -s "gate_old/$f" "gate_new/$f"; then echo "IGUAL  $f ($(md5sum < gate_old/$f | cut -c1-8))"; else echo "DIFERE $f"; FALHA=1; fi
done
diff <(grep -v -E "^(name|gitDescribe|gitDiffMd5|gitUntracked|exeMd5)=" gate_old/config.txt) <(grep -v -E "^(name|gitDescribe|gitDiffMd5|gitUntracked|exeMd5|speedRule|explosionSpeed|comWindow|comMaxSpeed|spikeSpeed)=" gate_new/config.txt) && echo "config.txt igual (fora da proveniência e das linhas novas do detector)" || FALHA=1
md5sum "$OLD" "$NEW"
exit $FALHA

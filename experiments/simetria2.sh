#!/usr/bin/env bash
# =============================================================================
# Simetria, parte 2 (12/11): completa os PARES com e sem simetria (sementes 6 a 9),
# como pediu a auditoria (o controle tinha n = 2). Mesma configuração de
# experiments/simetria.sh (planície, T2: músculo 20%, piso 10%, AFPO com
# proteção, 500 gerações):
#   S_nobi_s8, S_nobi_s9: SEM simetria (controles das sementes 8 e 9)
#   S_bi_s6:              COM simetria (par do controle T2_a20_f10_s6)
# Com isso: com simetria = S_bi_s6..s9; sem = T2_a20_f10_s6, M_plains_s7, S_nobi_s8, S_nobi_s9.
# Status: LOG_NAME=simetria2 experiments/status_runs.sh S_nobi_s8 S_nobi_s9 S_bi_s6
# =============================================================================
set -u
BIN=./build-cuda/genese-evolve-gpu
COMMON="--gpu --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --threads 1 --material-cost 1,0.35,0.2 --snapshot-every 50 --muscle-amp 0.20 --min-fill 0.10 --world plains"
LOG=runs/simetria2.log
run() {  # nome, semente, opções extras
  echo "[$(date '+%d/%m %H:%M')] $1: começando" >> $LOG
  $BIN $COMMON --name "$1" --seed "$2" "${@:3}" > "runs/$1.out" 2>&1
  echo "[$(date '+%d/%m %H:%M')] $1: saiu com código $?" >> $LOG
  nice python3 experiments/confirmar_cpu.py "runs/$1" --threads 2 > "runs/$1.confirmacao.txt" 2>&1
  echo "[$(date '+%d/%m %H:%M')] $1: confirmação na CPU feita" >> $LOG
}
run S_nobi_s8 8 &
run S_nobi_s9 9 &
run S_bi_s6 6 --bilateral &
wait
echo "[$(date '+%d/%m %H:%M')] fim" >> $LOG

#!/usr/bin/env bash
# =============================================================================
# Simetria bilateral (11/11): o empurrão --bilateral muda o bicho?
#   S_bi_s7, S_bi_s8, S_bi_s9: planície, corpo espelhado (ritmo livre entre as metades).
# Configuração do T2 da triagem (a mais rápida: músculo 20%, piso de tamanho 10%),
# Controle sem simetria: M_plains_s7 (mesma configuração e semente 7). Sementes 8 e 9
# completam a GPU e dão variação entre rodadas. AFPO com proteção, 10³, 20 s, 500 gerações.
# Ao terminar, cada braço passa pela confirmação na CPU (no mundo certo).
# Status: LOG_NAME=simetria experiments/status_runs.sh S_bi_s7 S_bi_s8 S_bi_s9
# =============================================================================
set -u
BIN=./build-cuda/genese-evolve-gpu
COMMON="--gpu --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --threads 1 --material-cost 1,0.35,0.2 --snapshot-every 50 --muscle-amp 0.20 --min-fill 0.10"
LOG=runs/simetria.log
run() {  # nome, semente
  echo "[$(date '+%d/%m %H:%M')] $1: começando" >> $LOG
  $BIN $COMMON --name "$1" --world plains --seed "$2" --bilateral > "runs/$1.out" 2>&1
  echo "[$(date '+%d/%m %H:%M')] $1: saiu com código $?" >> $LOG
  nice python3 experiments/confirmar_cpu.py "runs/$1" --threads 2 > "runs/$1.confirmacao.txt" 2>&1
  echo "[$(date '+%d/%m %H:%M')] $1: confirmação na CPU feita" >> $LOG
}
run S_bi_s7 7 &
run S_bi_s8 8 &
run S_bi_s9 9 &
wait
echo "[$(date '+%d/%m %H:%M')] fim" >> $LOG

#!/usr/bin/env bash
# =============================================================================
# Três mundos (11/11): o ambiente muda o bicho?
#   M_plains: planície (gravidade 9,81; atrito μ = 1, como borracha no asfalto)
#   M_ice:    gelo (atrito μ = 0,05): a "catraca" de sola serrilhada deve falhar
#   M_moon:   Lua (gravidade 1,62): os astronautas da Apollo pulavam em vez de andar
# Configuração do T2 da triagem (a mais rápida: músculo 20%, piso de tamanho 10%),
# AFPO com proteção, 10³, 20 s, 500 gerações. A MESMA semente (7, nova) nos três:
# eles partem da mesma população inicial, então as diferenças vêm do mundo.
# Ao terminar, cada braço passa pela confirmação na CPU (no mundo certo).
# Status: experiments/status_runs.sh M_plains_s7 M_ice_s7 M_moon_s7
# =============================================================================
set -u
BIN=./build-cuda/genese-evolve-gpu
COMMON="--gpu --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --threads 1 --material-cost 1,0.35,0.2 --snapshot-every 50 --seed 7 --muscle-amp 0.20 --min-fill 0.10"
LOG=runs/mundos.log
run() {  # nome, mundo
  echo "[$(date '+%d/%m %H:%M')] $1: começando" >> $LOG
  $BIN $COMMON --name "$1" --world "$2" > "runs/$1.out" 2>&1
  echo "[$(date '+%d/%m %H:%M')] $1: saiu com código $?" >> $LOG
  nice python3 experiments/confirmar_cpu.py "runs/$1" --threads 2 > "runs/$1.confirmacao.txt" 2>&1
  echo "[$(date '+%d/%m %H:%M')] $1: confirmação na CPU feita" >> $LOG
}
run M_plains_s7 plains &
run M_ice_s7 ice &
run M_moon_s7 moon &
wait
echo "[$(date '+%d/%m %H:%M')] fim" >> $LOG

#!/usr/bin/env bash
# =============================================================================
# Triagem (10/11): o que tira os corpos do formato "cubo cortado"?
# Três braços, 1 semente cada (a semente 6, a do melhor bicho da rodada longa,
# para comparar com L500_s6), 500 gerações, tudo o mais igual à rodada longa
# (AFPO com proteção, 10³, 20 s, custo por material 1; 0,35; 0,2):
#   T1: músculo 6%,  piso de tamanho 25%  -> músculo fraco cria pernas?
#   T2: músculo 20%, piso de tamanho 10%  -> espaço livre na caixa cria apêndices?
#   T3: músculo 6%,  piso de tamanho 10%  -> as duas coisas juntas?
# É TRIAGEM (n = 1): serve para descartar caminhos e escolher onde investir
# sementes, não para concluir (Cheney 2013/2018 usaram 30 a 35 rodadas).
# Base na literatura: Cheney 2013 não usava piso de tamanho; 6% ≈ a força dele.
# Ao terminar cada braço, a confirmação na CPU roda sozinha.
# Uso: experiments/triagem.sh (da raiz). Status: experiments/status_runs.sh T1_a06_f25_s6 T2_a20_f10_s6 T3_a06_f10_s6
# =============================================================================
set -u
BIN=./build-cuda/genese-evolve-gpu
COMMON="--gpu --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --threads 1 --material-cost 1,0.35,0.2 --snapshot-every 50 --seed 6"
LOG=runs/triagem.log
run() {  # nome, opções extras
  echo "[$(date '+%d/%m %H:%M')] $1: começando" >> $LOG
  $BIN $COMMON --name "$1" "${@:2}" > "runs/$1.out" 2>&1
  echo "[$(date '+%d/%m %H:%M')] $1: saiu com código $?" >> $LOG
  nice python3 experiments/confirmar_cpu.py "runs/$1" --threads 2 > "runs/$1.confirmacao.txt" 2>&1
  echo "[$(date '+%d/%m %H:%M')] $1: confirmação na CPU feita" >> $LOG
}
run T1_a06_f25_s6 --muscle-amp 0.06 --min-fill 0.25 &
run T2_a20_f10_s6 --muscle-amp 0.20 --min-fill 0.10 &
run T3_a06_f10_s6 --muscle-amp 0.06 --min-fill 0.10 &
wait
echo "[$(date '+%d/%m %H:%M')] fim" >> $LOG

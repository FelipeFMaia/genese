#!/usr/bin/env bash
# =============================================================================
# Rodada longa: as pernas aparecem com mais tempo de evolução?
# As formas "animais" de Cheney 2013 surgiram em ~1.000 gerações; o passo 5
# parou em 250. Aqui: o braço B do passo 5 (AFPO COM proteção do estreante),
# idêntico em tudo, mas com 500 gerações (~13 mil avaliações por rodada) e
# sementes NOVAS (4, 5, 6), que somam às sementes 1 a 3 do passo 5 para a
# estatística. As 3 rodadas dividem a GPU ao mesmo tempo.
# Saídas: runs/L500_s<semente>/ (best.jsonl, population.jsonl, log.csv,
# snapshots a cada 50 gerações). Uso: experiments/longo500.sh (da raiz).
# =============================================================================
set -u
BIN=./build-cuda/genese-evolve-gpu
COMMON="--gpu --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 --threads 1 --material-cost 1,0.35,0.2 --snapshot-every 50"
pids=()
for seed in 4 5 6; do
  echo "[$(date '+%d/%m %H:%M')] semente $seed: começando" >> runs/longo500.log
  $BIN $COMMON --seed $seed --name L500_s$seed > runs/L500_s$seed.out 2>&1 &
  pids+=($!)
done
for i in 0 1 2; do
  wait ${pids[$i]}; e=$?
  echo "[$(date '+%d/%m %H:%M')] semente $((i+4)): saiu com código $e" >> runs/longo500.log
done
echo "[$(date '+%d/%m %H:%M')] fim" >> runs/longo500.log

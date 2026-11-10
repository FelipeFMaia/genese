#!/usr/bin/env bash
# =============================================================================
# Passo 5: a proteção do estreante (Cheney et al. 2018) ajuda?
#   A = AFPO sem proteção (a idade conta desde o ancestral aleatório)
#   B = AFPO com proteção (a idade zera quando a mutação muda o corpo)
# Iguais em todo o resto: 10³, 20 s, μ = 25 pais + 25 filhos + 1 imigrante por
# geração, 250 gerações (~6.500 avaliações), objetivos = distância ↑, idade ↓,
# energia de manutenção ↓ (músculo 1,0; mole 0,35; osso 0,2), operadores do
# professor ligados. 3 sementes por braço; A e B da mesma semente rodam juntos na GPU.
# Se uma rodada falhar, o script segue para a próxima (o motivo fica no .out).
# Uso: experiments/passo5.sh   (a partir da raiz do repositório)
# =============================================================================
set -u
BIN=./build-cuda/genese-evolve-gpu
COMMON="--gpu --selection afpo --grid 10 --pop 25 --gens 250 --duration 20 --threads 1 --material-cost 1,0.35,0.2 --snapshot-every 50"
for seed in 1 2 3; do
  echo "[$(date '+%H:%M')] semente $seed: começando A e B" >> runs/passo5.log
  $BIN $COMMON --seed $seed --name p5A_s$seed --no-protection > runs/p5A_s$seed.out 2>&1 &
  pa=$!
  $BIN $COMMON --seed $seed --name p5B_s$seed > runs/p5B_s$seed.out 2>&1 &
  pb=$!
  wait $pa; ea=$?
  wait $pb; eb=$?
  echo "[$(date '+%H:%M')] semente $seed: A saiu com $ea, B saiu com $eb" >> runs/passo5.log
done
echo "[$(date '+%H:%M')] fim" >> runs/passo5.log

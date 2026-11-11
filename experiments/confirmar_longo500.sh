#!/usr/bin/env bash
# Vigia da rodada longa: quando cada semente termina, roda a passada de
# confirmação na CPU nela (experiments/confirmar_cpu.py). Usa 2 threads para
# não roubar CPU das sementes que ainda rodam na GPU.
cd "$(dirname "$0")/.." || exit 1
pendentes="4 5 6"
while [ -n "$pendentes" ]; do
  resto=""
  for s in $pendentes; do
    if pgrep -f "name L500_s$s" > /dev/null; then resto="$resto $s"
    else nice python3 experiments/confirmar_cpu.py runs/L500_s$s --threads 2 > runs/L500_s$s.confirmacao.txt 2>&1
         echo "[$(date '+%d/%m %H:%M')] semente $s: confirmação na CPU feita" >> runs/longo500.log; fi
  done
  pendentes=$(echo $resto)
  [ -n "$pendentes" ] && sleep 120
done

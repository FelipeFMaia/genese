#!/usr/bin/env bash
# Troca a fila do E2 de 3 para 2 rodadas simultâneas (pedido do Felipe em 14/11, para
# deixar o computador mais leve): para a fila antiga (arquivo de PARADA; as rodadas em
# andamento terminam normalmente), espera ela acabar e inicia uma fila nova com P = 2
# e prioridade baixa sobre uma cópia da lista (log e PARADA próprios: e2_jobs_p2).
# As rodadas já feitas ou em andamento são puladas pela fila (runs/NOME/log.csv existe).
cd "$(dirname "$0")/.." || exit 1
touch runs/e2_jobs.STOP
while pgrep -f 'fila.sh experiments/e2_jobs.txt' > /dev/null; do sleep 60; done
grep -v '^GATE\|^BARRIER' experiments/e2_jobs.txt > experiments/e2_jobs_p2.txt
exec nice -n 15 experiments/fila.sh experiments/e2_jobs_p2.txt 2

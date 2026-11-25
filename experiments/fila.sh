#!/usr/bin/env bash
# =============================================================================
# fila.sh — Executor de uma FILA de rodadas de evolução na GPU
# -----------------------------------------------------------------------------
# Lê um arquivo de jobs, uma rodada por linha, no formato
#     NOME | ARGUMENTOS
# (ARGUMENTOS = tudo o que vem depois de ./build-cuda/genese-evolve-gpu; linhas
# vazias e começadas por # são ignoradas) e roda até P rodadas ao mesmo tempo
# (padrão 3: enche a GPU com populações de 25; ver o DIARIO de 10/11). Assim que
# uma termina, a próxima começa. Ao fim de cada rodada, faz a passada de
# confirmação na CPU (experiments/confirmar_cpu.py) com 2 threads e baixa prioridade (EXCETO nas rodadas em modo pista, com
# --track-per-gen: a análise delas é feita à parte; ver o corpo de run_job).
#
# Linhas especiais:
#   BARRIER            espera TODAS as rodadas em andamento terminarem (com a confirmação);
#   GATE <comando...>  roda o comando (depois de uma BARRIER); se ele falhar (código ≠ 0),
#                      a fila PARA e não lança mais nada.
# Parada de emergência: se o arquivo runs/<fila>.STOP existir (criado à mão ou por um
# vigia, como experiments/e2_portao.sh), nenhuma rodada nova é lançada.
#
# Segurança:
#   - uma rodada cuja pasta runs/NOME já tem log.csv é PULADA (não sobrescreve);
#   - o --name dos argumentos tem de ser igual ao NOME (senão a linha é recusada);
#   - tudo vai para runs/<fila>.log (o nome do arquivo de jobs sem extensão).
#
# Uso (da raiz): experiments/fila.sh experiments/e2_jobs.txt [P]
# Status:        LOG_NAME=<fila> experiments/status_runs.sh NOME1 NOME2 ...
# =============================================================================
set -u
JOBS=$1
P=${2:-3}
BIN=${BIN:-./build-cuda/genese-evolve-gpu}   # pode ser trocado por variável de ambiente (ex.: executável congelado de uma campanha)
LOG=runs/$(basename "${JOBS%.*}").log
STOP=runs/$(basename "${JOBS%.*}").STOP

run_job() {  # nome, argumentos
  local name=$1; shift
  echo "[$(date '+%d/%m %H:%M')] $name: começando" >> "$LOG"
  $BIN "$@" > "runs/$name.out" 2>&1
  echo "[$(date '+%d/%m %H:%M')] $name: saiu com código $?" >> "$LOG"
  if [[ " $* " == *" --track-per-gen "* ]]; then
    # Rodada em MODO PISTA: a confirmação comum (planície, best.jsonl) não se aplica, e a análise do experimento (banco de pistas inéditas,
    # CPU double, em dois estágios) é feita depois, à parte (docs/AUDITORIA_TERRENO_2_2026-11-25.md §6). Nada de CPU concorrendo com a GPU.
    echo "[$(date '+%d/%m %H:%M')] $name: modo pista: confirmação na CPU adiada para a análise (nada feito aqui)" >> "$LOG"
    return
  fi
  nice python3 experiments/confirmar_cpu.py "runs/$name" --threads 2 > "runs/$name.confirmacao.txt" 2>&1
  echo "[$(date '+%d/%m %H:%M')] $name: confirmação na CPU feita" >> "$LOG"
}

echo "[$(date '+%d/%m %H:%M')] fila $JOBS com até $P rodadas simultâneas" >> "$LOG"
running=0
while IFS= read -r line || [ -n "$line" ]; do
  line=${line%%$'\r'}
  [[ -z "${line// }" || "$line" == \#* ]] && continue
  if [ -f "$STOP" ]; then echo "[$(date '+%d/%m %H:%M')] PARADA: $STOP existe; nada mais é lançado" >> "$LOG"; break; fi
  if [[ "$line" == BARRIER* ]]; then
    wait; running=0
    echo "[$(date '+%d/%m %H:%M')] barreira: todas as rodadas anteriores terminaram" >> "$LOG"; continue
  fi
  if [[ "$line" == GATE* ]]; then
    gate=${line#GATE }
    if $gate >> "$LOG" 2>&1; then echo "[$(date '+%d/%m %H:%M')] portão OK: $gate" >> "$LOG"
    else echo "[$(date '+%d/%m %H:%M')] PORTÃO FALHOU: $gate — fila parada" >> "$LOG"; touch "$STOP"; break; fi
    continue
  fi
  name=$(echo "${line%%|*}" | xargs)
  args=$(echo "${line#*|}" | xargs)
  if [[ "$args" != *"--name $name"* ]]; then
    echo "[$(date '+%d/%m %H:%M')] RECUSADA (--name diferente de $name): $line" >> "$LOG"; continue
  fi
  if [ -f "runs/$name/log.csv" ]; then
    echo "[$(date '+%d/%m %H:%M')] $name: já existe, pulada" >> "$LOG"; continue
  fi
  if [ "$running" -ge "$P" ]; then wait -n; running=$((running - 1)); fi
  # shellcheck disable=SC2086  # os argumentos são separados por espaço de propósito
  run_job "$name" $args &
  running=$((running + 1))
  sleep 2
done < "$JOBS"
wait
echo "[$(date '+%d/%m %H:%M')] fim" >> "$LOG"

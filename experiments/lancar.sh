#!/usr/bin/env bash
# =============================================================================
# lancar.sh — O ÚNICO jeito de lançar uma fila de rodadas a partir de 27/11
# -----------------------------------------------------------------------------
# Junta as três proteções que faltaram no caso do corpo fixo (27/11):
#   1. ÁRVORE LIMPA: recusa lançar se houver código não commitado em core/, gpu/, apps/,
#      wasm/ ou experiments/ (o config.txt grava o md5 do diff, mas é melhor nem haver diff);
#   2. FUMAÇA: antes da fila de verdade, roda CADA linha da fila por 3 gerações (mesmos
#      argumentos, com --gens 3, populações salvas em 0, 1 e 2 e o nome SMK_<nome>; o
#      resultado é movido para runs/_fumaca/) e passa o analysis/sanidade.py em cada uma. Qualquer FALHA aborta
#      tudo antes de gastar horas de GPU. Custo: ~3 gerações por linha;
#   3. VIGIA: lança a fila (experiments/fila.sh) e, junto, o experiments/vigia.sh, que
#      confere a sanidade a cada 5 min e para a fila sozinho em caso de FALHA.
#
# Uso (da raiz):  BIN=<executável> experiments/lancar.sh <arquivo de jobs> <P> <arquivo md5> [--sem-fumaca]
#   ex.: BIN=runs/bin_sentidos_cf/genese-evolve-gpu experiments/lancar.sh experiments/sentidos_CF_jobs.txt 2 experiments/sentidos_cf.md5
# Ao fim, imprime onde acompanhar: runs/<fila>.log, runs/<fila>.sanidade.log, runs/SANIDADE_ALERTAS.log.
# =============================================================================
set -u
cd "$(dirname "$0")/.."
JOBS=$1; P=$2; MD5=$3; FUMACA=1
[ "${4:-}" = "--sem-fumaca" ] && FUMACA=0
: "${BIN:?defina BIN=<executável congelado>}"

# 1. árvore limpa
sujo=$(git status --porcelain -- core gpu apps wasm experiments | grep -v '^??' || true)
if [ -n "$sujo" ]; then echo "RECUSADO: há código não commitado:"; echo "$sujo"; exit 1; fi
# o executável tem de ser o do md5
if ! md5sum --status -c "$MD5"; then echo "RECUSADO: md5 não confere ($MD5)"; exit 1; fi

# 2. fumaça
if [ $FUMACA -eq 1 ]; then
  mkdir -p runs/_fumaca
  falhou=0
  while IFS= read -r line; do
    [[ "$line" =~ ^[[:space:]]*(#|GATE|BARRIER|$) ]] && continue
    name=$(echo "${line%%|*}" | xargs); args=$(echo "${line#*|}" | xargs)
    smk="SMK_$name"
    rm -rf "runs/_fumaca/$smk" "runs/$smk"
    # troca nome, gerações e populações salvas; o resto fica idêntico (roda da raiz: caminhos relativos valem)
    a=$(echo "$args" | sed -E "s/--name [^ ]+/--name $smk/; s/--gens [0-9]+/--gens 3/; s/--save-pop-at [^ ]+//")
    a="$a --save-pop-at 0,1,2"
    # Linha de EXTENSÃO (--resume <checkpoint>): a fumaça roda 3 gerações a MAIS que o checkpoint (a origem tem de existir: lance a extensão só depois da etapa).
    ck=$(echo "$args" | sed -nE 's/.*--resume ([^ ]+).*/\1/p')
    if [ -n "$ck" ]; then
      if [ ! -f "$ck" ]; then echo "  FALHA: checkpoint $ck não existe (a etapa de origem não terminou?)"; falhou=1; continue; fi
      g=$(sed -n 's/^generation //p' "$ck" | head -1)
      a=$(echo "$a" | sed -E "s/--gens [0-9]+/--gens $((g + 4))/; s/--save-pop-at [^ ]+/--save-pop-at $((g + 1)),$((g + 2)),$((g + 3))/")
    fi
    echo "fumaça: $name"
    # shellcheck disable=SC2086
    if ! $BIN $a > "runs/_fumaca/$smk.out" 2>&1; then
      echo "  FALHA: o executável saiu com erro (runs/_fumaca/$smk.out)"; falhou=1; rm -rf "runs/$smk"; continue
    fi
    mv "runs/$smk" "runs/_fumaca/$smk"
    python3 analysis/sanidade.py "runs/_fumaca/$smk" --md5 "$MD5" --quieto > "runs/_fumaca/$smk.sanidade" 2>&1
    rc=$?
    sed 's/^/  /' "runs/_fumaca/$smk.sanidade"
    [ $rc -ge 2 ] && falhou=1
  done < "$JOBS"
  if [ $falhou -ne 0 ]; then echo "ABORTADO: a fumaça falhou; nada foi lançado"; exit 2; fi
  echo "fumaça OK"
fi

# 3. fila + vigia
BIN=$BIN setsid nohup experiments/fila.sh "$JOBS" "$P" > /dev/null 2>&1 < /dev/null &
sleep 5
setsid nohup experiments/vigia.sh "$JOBS" "$MD5" 300 > /dev/null 2>&1 < /dev/null &
B=$(basename "${JOBS%.*}")
echo "lançada. Acompanhe: runs/$B.log  runs/$B.sanidade.log  runs/SANIDADE_ALERTAS.log"

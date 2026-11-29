#!/usr/bin/env bash
# =============================================================================
# vigia.sh — Vigia de sanidade de uma fila de rodadas (roda ao lado do experiments/fila.sh)
# -----------------------------------------------------------------------------
# A cada INTERVALO segundos, roda analysis/sanidade.py em toda rodada da fila que já
# começou. Se alguma der FALHA:
#   1. cria runs/<fila>.STOP (o fila.sh não lança mais nada);
#   2. mata SÓ o processo da rodada que falhou (as outras seguem; se também estiverem
#      quebradas, cairão na próxima volta);
#   3. registra tudo em runs/<fila>.sanidade.log e em runs/SANIDADE_ALERTAS.log (um
#      arquivo só para todas as filas, fácil de achar).
# Os AVISOS só vão para o log. O vigia termina sozinho quando a fila termina.
#
# Controle automático (para comparar a geração 0 e a taxa de inválidas):
#   SENS_sN → TR_sN;  SENS_pN_* → TR_pN;  CF_cerebro_sN → CF_cego_sN;  I3_sN ↔ C3_sN;  I4_sN ↔ C4_sN (evolução incremental).
#
# Uso (da raiz):  setsid nohup experiments/vigia.sh <arquivo de jobs> [arquivo md5] [intervalo=300] > /dev/null 2>&1 < /dev/null &
# Criado em 27/11, depois que as rodadas de corpo fixo correram 4 h quebradas sem ninguém ver.
# =============================================================================
set -u
cd "$(dirname "$0")/.."
JOBS=$1
MD5=${2:-}
INTERVALO=${3:-300}
BASE=$(basename "${JOBS%.*}")
STOP=runs/$BASE.STOP
LOG=runs/$BASE.sanidade.log
ALERTAS=runs/SANIDADE_ALERTAS.log
FILALOG=runs/$BASE.log
agora() { date '+%d/%m %H:%M'; }

controle_de() {  # nome da rodada → pasta do controle (vazio se não houver)
  local n=$1 c=""
  case "$n" in
    SENS_p*) c="TR_p$(echo "$n" | sed -E 's/^SENS_p([0-9]+).*/\1/')" ;;
    SENS_s*) c="TR_s${n#SENS_s}" ;;
    CF_cerebro_s*) c="CF_cego_s${n#CF_cerebro_s}" ;;
    # evolução incremental (29/11): a rodada irmã, que vê as MESMAS pistas por geração (--track-seed/--track-gen-offset) e começa da mesma população
    # (a geração 0 sai idêntica: a transição de etapa é neutra). O sufixo `x` das rodadas estendidas (+100 gerações) acompanha o irmão: C3_s12x ↔ I3_s12x.
    I3_s*) c="C3_s${n#I3_s}" ;;
    C3_s*) c="I3_s${n#C3_s}" ;;
    I4_s*) c="C4_s${n#I4_s}" ;;
    C4_s*) c="I4_s${n#C4_s}" ;;
  esac
  [ -n "$c" ] && [ -d "runs/$c" ] && echo "runs/$c"
}

echo "[$(agora)] vigia começou: fila $JOBS, md5 ${MD5:-nenhum}, a cada ${INTERVALO}s" >> "$LOG"
declare -A JA_FALHOU
while true; do
  # nomes das rodadas da fila (linhas "NOME | argumentos", sem comentários nem GATE)
  mapfile -t NOMES < <(grep -v -E '^\s*(#|GATE|BARRIER|$)' "$JOBS" | cut -d'|' -f1 | tr -d ' ')
  for n in "${NOMES[@]}"; do
    [ -d "runs/$n" ] || continue
    [ -n "${JA_FALHOU[$n]:-}" ] && continue
    args=(analysis/sanidade.py "runs/$n" --quieto)
    c=$(controle_de "$n"); [ -n "$c" ] && args+=(--controle "$c")
    [ -n "$MD5" ] && args+=(--md5 "$MD5")
    saida=$(nice -n 10 python3 "${args[@]}" 2>&1); rc=$?
    if [ $rc -ge 2 ]; then
      JA_FALHOU[$n]=1
      touch "$STOP"
      pkill -f -- "--name $n( |\$)"
      { echo "[$(agora)] FALHA em $n — fila $BASE parada ($STOP) e a rodada morta"; echo "$saida"; } | tee -a "$LOG" >> "$ALERTAS"
    elif [ $rc -eq 1 ]; then
      { echo "[$(agora)] aviso em $n"; echo "$saida"; } >> "$LOG"
    fi
  done
  # fim: a fila escreveu "fim" ou não há mais fila.sh com este arquivo
  if grep -q "\] fim" "$FILALOG" 2>/dev/null || ! pgrep -f "fila.sh $JOBS" > /dev/null; then
    echo "[$(agora)] fila terminou; vigia encerrado" >> "$LOG"
    break
  fi
  sleep "$INTERVALO"
done

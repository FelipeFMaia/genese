#!/usr/bin/env bash
# =============================================================================
# e2_portao.sh — Portão de identidade do E2 (docs/AUDITORIA_E2_2026-11-12.md §6)
# -----------------------------------------------------------------------------
# O braço "atual" do E2 roda com o executável NOVO e tem de reproduzir, bit a bit,
# as rodadas antigas de mesma semente e configuração (que foram feitas com o
# executável antigo). Compara o log.csv das duas nas colunas 1–12 e 14–17 (todas,
# menos a 13, `seconds`, que é tempo de relógio).
#   e2_portao.sh NOVA ANTIGA      → código 0 se idênticas, 1 se diferentes (mostra o diff)
#   e2_portao.sh --vigia FILA     → vigia em segundo plano: confere os pares restantes
#                                   (s6, s8, s9) à medida que terminam e cria runs/FILA.STOP
#                                   se algum divergir (a fila para de lançar).
# =============================================================================
cd "$(dirname "$0")/.." || exit 2
compara() {
  local a=runs/$1/log.csv b=runs/$2/log.csv
  if [ ! -f "$a" ] || [ ! -f "$b" ]; then echo "portão: falta $a ou $b"; return 1; fi
  if diff <(cut -d, -f1-12,14-17 "$a") <(cut -d, -f1-12,14-17 "$b") > /dev/null; then
    echo "portão: $1 idêntica a $2 ($(wc -l < "$a") linhas)"; return 0
  fi
  echo "portão: $1 DIFERENTE de $2:"; diff <(cut -d, -f1-12,14-17 "$a") <(cut -d, -f1-12,14-17 "$b") | head -6; return 1
}
if [ "${1:-}" = "--vigia" ]; then
  fila=$2; pend="E2_atual_s6:T2_a20_f10_s6 E2_atual_s8:S_nobi_s8 E2_atual_s9:S_nobi_s9"
  while [ -n "$pend" ]; do
    resto=""
    for par in $pend; do
      nova=${par%%:*}; antiga=${par#*:}
      if [ -f "runs/$nova.confirmacao.txt" ]; then   # a rodada (e a confirmação) terminou
        if compara "$nova" "$antiga" >> "runs/$fila.log" 2>&1; then :; else
          touch "runs/$fila.STOP"; echo "[$(date '+%d/%m %H:%M')] VIGIA: $nova diverge de $antiga — criei runs/$fila.STOP" >> "runs/$fila.log"; exit 1
        fi
      else resto="$resto $par"; fi
    done
    pend=$(echo $resto); [ -n "$pend" ] && sleep 300
  done
  exit 0
fi
compara "$1" "$2"

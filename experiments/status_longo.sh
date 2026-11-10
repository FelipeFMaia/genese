#!/usr/bin/env bash
# Resumo compacto da rodada longa (para as checagens periódicas).
# Mostra, por semente: a última linha da geração (gen, melhor, média, ...),
# se o processo está vivo e qualquer linha de erro no .out.
cd "$(dirname "$0")/.." || exit 1
date '+%d/%m %H:%M'
for s in 4 5 6; do
  f=runs/L500_s$s.out
  vivo=$(pgrep -f "name L500_s$s" >/dev/null && echo vivo || echo PARADO)
  echo "s$s [$vivo] $(grep -E '^ +[0-9]+ ' $f | tail -1)"
  grep -iE 'erro|error|nan|abort|fallback' $f | tail -2
done
tail -3 runs/longo500.log

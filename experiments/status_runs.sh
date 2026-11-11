#!/usr/bin/env bash
# Resumo compacto de rodadas em andamento (checagens periódicas): última linha de
# geração de cada uma, se o processo está vivo, erros no .out e o fim do log.
# Uso: experiments/status_runs.sh NOME1 NOME2 ...
cd "$(dirname "$0")/.." || exit 1
date '+%d/%m %H:%M'
for n in "$@"; do
  vivo=$(pgrep -f "name $n" >/dev/null && echo vivo || echo parado)
  echo "$n [$vivo] $(grep -E '^ +[0-9]+ ' runs/$n.out 2>/dev/null | tail -1)"
  grep -iE 'erro|error|nan|abort|fallback' runs/$n.out 2>/dev/null | tail -2
  tail -1 runs/$n.confirmacao.txt 2>/dev/null | grep -v gravado
done
tail -2 runs/${LOG_NAME:-mundos}.log 2>/dev/null

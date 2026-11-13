#!/usr/bin/env bash
# Resumo compacto de uma fila (experiments/fila.sh) para as checagens periódicas:
# rodadas em andamento (última linha de geração), quantas terminaram, PARADA e fim do log.
# Uso: experiments/status_fila.sh e2_jobs
cd "$(dirname "$0")/.." || exit 1
f=$1; date '+%d/%m %H:%M'
for n in $(ps -eo args | grep '[g]enese-evolve-gpu' | grep -o -- '--name [^ ]*' | awk '{print $2}' | sort -u); do
  echo "$n: $(grep -E '^ +[0-9]+ ' runs/$n.out 2>/dev/null | tail -1 | awk '{print "ger",$1,"melhor",$2,"voxels",$6}')"
done
echo "terminadas: $(grep -c 'confirmação na CPU feita' runs/$f.log 2>/dev/null) de $(grep -c '|' experiments/$f.txt)"
[ -f runs/$f.STOP ] && echo "*** PARADA: runs/$f.STOP existe ***"
grep -iE 'portão|vigia|RECUSADA|código [1-9]' runs/$f.log 2>/dev/null | tail -3
tail -2 runs/$f.log 2>/dev/null

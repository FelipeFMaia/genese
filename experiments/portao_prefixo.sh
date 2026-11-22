#!/usr/bin/env bash
# portao_prefixo.sh NOVA ANTIGA N — as N primeiras gerações (0..N-1) da rodada NOVA têm de
# ser idênticas às da ANTIGA: log.csv sem a coluna 13 (seconds), lineage.csv e a população g030.
cd "$(dirname "$0")/.." || exit 2
a=runs/$1; b=runs/$2; n=$3
diff <(awk -F, -v n="$n" 'NR==1||$1<n' "$a/log.csv" | cut -d, -f1-12,14-) \
     <(awk -F, -v n="$n" 'NR==1||$1<n' "$b/log.csv" | cut -d, -f1-12,14-) > /dev/null || { echo "portão: log.csv difere"; exit 1; }
diff <(awk -F, -v n="$n" 'NR==1||$1<n' "$a/lineage.csv") <(awk -F, -v n="$n" 'NR==1||$1<n' "$b/lineage.csv") > /dev/null || { echo "portão: lineage.csv difere"; exit 1; }
cmp -s "$a/population_g030.jsonl" "$b/population_g030.jsonl" || { echo "portão: população g030 difere"; exit 1; }
echo "portão: $1 = $2 nas $n primeiras gerações (log, linhagem, população g030)"

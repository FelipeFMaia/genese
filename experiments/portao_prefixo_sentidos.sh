#!/usr/bin/env bash
# =============================================================================
# portao_prefixo_sentidos.sh — Portão de identidade dos SENTIDOS (docs/PLANO_SENTIDOS_2026-11-27.md §4.7)
# -----------------------------------------------------------------------------
# As N primeiras gerações (0..N-1) da rodada NOVA (feita pelo executável com o cérebro, com a linha de comando EXATA da rodada antiga e SEM as
# opções do cérebro, ou com --brain e --brain-share 0) têm de ser idênticas às da ANTIGA (a TR_s12, a TR0_s12...):
#   • log.csv sem a coluna `seconds`, com as mesmas colunas numéricas (e as linhas da geração < N);
#   • lineage.csv (linhas da geração < N);
#   • audit.csv (linhas da geração < N): as validações do recorde;
#   • as populações gravadas g000, g010, ..., g(N-1), byte a byte. Com o cérebro mudo (portão 2), o JSON dos genomas difere SÓ pelo bloco "brain"
#     (esperado): passe CORTA=1 para comparar as populações SEM esse bloco.
# Uso: experiments/portao_prefixo_sentidos.sh <NOVA em runs/ ou caminho> <ANTIGA> <N> [CORTA=0|1 via variável de ambiente]
#   ex.: experiments/portao_prefixo_sentidos.sh /tmp/portao1/runs/TR_s12 runs/TR_s12 41
# =============================================================================
set -u
a=$1; b=$2; n=$3
[ -d "$a" ] || a=runs/$a
[ -d "$b" ] || b=runs/$b
FALHA=0
ok() { echo "IGUAL   $1"; }
bad() { echo "DIFERE  $1"; FALHA=1; }
col13() { cut -d, -f1-12,14-; }
if diff <(awk -F, -v n="$n" 'NR==1||$1<n' "$a/log.csv" | col13) <(awk -F, -v n="$n" 'NR==1||$1<n' "$b/log.csv" | col13) > /dev/null; then ok "log.csv (sem seconds, $n gerações, md5 $(awk -F, -v n="$n" 'NR==1||$1<n' "$a/log.csv" | col13 | md5sum | cut -c1-8))"; else bad "log.csv"; fi
if diff <(awk -F, -v n="$n" 'NR==1||$1<n' "$a/lineage.csv") <(awk -F, -v n="$n" 'NR==1||$1<n' "$b/lineage.csv") > /dev/null; then ok "lineage.csv (md5 $(awk -F, -v n="$n" 'NR==1||$1<n' "$a/lineage.csv" | md5sum | cut -c1-8))"; else bad "lineage.csv"; fi
if diff <(awk -F, -v n="$n" 'NR==1||$1<n' "$a/audit.csv") <(awk -F, -v n="$n" 'NR==1||$1<n' "$b/audit.csv") > /dev/null; then ok "audit.csv (md5 $(awk -F, -v n="$n" 'NR==1||$1<n' "$a/audit.csv" | md5sum | cut -c1-8))"; else bad "audit.csv"; fi
strip() { if [ "${CORTA:-0}" = 1 ]; then sed -E 's/,"brain":\{.*\}\}$/}}/' "$1"; else cat "$1"; fi; }
for f in $(cd "$b"; ls population_g*.jsonl); do
  g=${f#population_g}; g=${g%.jsonl}
  [ $((10#$g)) -lt "$n" ] || continue
  [ -f "$a/$f" ] || { bad "$f (ausente na nova)"; continue; }
  if cmp -s <(strip "$a/$f") <(cat "$b/$f"); then ok "$f ($(md5sum < "$b/$f" | cut -c1-8))"; else bad "$f"; fi
done
# A população final da nova é a da geração N-1; a da antiga tem o mesmo conteúdo no arquivo population_gNNN da geração N-1, se gravado.
last=$(printf 'population_g%03d.jsonl' $((n - 1)))
if [ -f "$a/population.jsonl" ] && [ -f "$b/$last" ]; then
  if cmp -s <(strip "$a/population.jsonl") "$b/$last"; then ok "population.jsonl final = $last da antiga"; else bad "population.jsonl final x $last"; fi
fi
[ $FALHA = 0 ] && echo "PORTÃO PASSOU: $a = $b nas $n primeiras gerações" || echo "PORTÃO FALHOU"
exit $FALHA

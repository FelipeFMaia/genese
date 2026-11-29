#!/usr/bin/env bash
# =============================================================================
# portao_retomada.sh — Portão da RETOMADA EXATA (estender uma etapa de 300 para 400 gerações)
# -----------------------------------------------------------------------------
# Prova que "rodar N gerações, gravar o checkpoint e CONTINUAR até M" dá o mesmo que "rodar M de uma vez", comparando os arquivos byte a byte
# (a coluna `seconds` do log.csv fica de fora; o config.txt, sem as chaves de retomada):
#   D = rodada direta de M gerações;  P = a mesma rodada parada em N gerações (--save-state-at N-1);  R = P retomada até M (--resume).
# Compara: log.csv (sem `seconds`), lineage.csv, audit.csv, best.jsonl, todas as population_gNNN.jsonl, population.jsonl e config.txt.
# Isso cobre as PISTAS por geração (coluna track_seed), as IDADES e a LINHAGEM (lineage.csv) das gerações retomadas.
#
# Uso (da raiz):  BIN=<executável> experiments/portao_retomada.sh <pasta de trabalho> [N=3] [M=5] [-- argumentos do genese-evolve (menos --name/--runs/--gens/--viewer)]
#   padrão dos argumentos: a etapa I2 da semente 12 (corpo travado, cérebro sem sentidos, a partir de runs/TR_s12/population_g539.jsonl, pistas pareadas).
#   ex.: BIN=build-cuda/genese-evolve-gpu experiments/portao_retomada.sh /tmp/portao_retomada 3 5
# =============================================================================
set -u
cd "$(dirname "$0")/.."
W=${1:?uso: portao_retomada.sh <pasta de trabalho> [N] [M] [-- args]}
N=${2:-3}; M=${3:-5}
shift 3 2>/dev/null || shift $# 2>/dev/null
[ "${1:-}" = "--" ] && shift
BIN=${BIN:-build-cuda/genese-evolve-gpu}
if [ $# -eq 0 ]; then
  set -- --gpu --threads 1 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 \
    --synth-mode pareto --synth-age median --genocide-patience 50 --protect-threshold 0.004 --track-per-gen 1 --speed-rule v2 --track-spec calibrated \
    --init-pop runs/TR_s12/population_g539.jsonl --freeze-body --brain media --brain-mask senses --seed 20012 --track-seed 12 --track-gen-offset 540
fi
mkdir -p "$W"; rm -rf "$W/D" "$W/P" "$W/R" "$W/v"
SAVEPOP=$(seq -s, 0 $((M - 1)))
COMUM=(--name X --viewer "$W/v" --no-replays --save-pop-at "$SAVEPOP" --save-state-at $((N - 1)) "$@")
echo "== D: direta, $M gerações"
$BIN --runs "$W/D" --gens "$M" "${COMUM[@]}" > "$W/D.out" 2>&1 || { echo "D falhou (ver $W/D.out)"; exit 1; }
echo "== P: parada em $N gerações (checkpoint ao fim da geração $((N - 1)))"
$BIN --runs "$W/P" --gens "$N" "${COMUM[@]}" > "$W/P.out" 2>&1 || { echo "P falhou (ver $W/P.out)"; exit 1; }
echo "== R: retomada de P até $M"
$BIN --runs "$W/R" --gens "$M" --resume "$W/P/X/state_g$(printf '%03d' $((N - 1))).ckpt" "${COMUM[@]}" > "$W/R.out" 2>&1 || { echo "R falhou (ver $W/R.out)"; tail -5 "$W/R.out"; exit 1; }
FALHA=0
ok() { echo "IGUAL   $1"; }
bad() { echo "DIFERE  $1"; FALHA=1; }
D="$W/D/X"; R="$W/R/X"
# log.csv sem a coluna `seconds` (a 13ª)
if diff <(cut -d, -f1-12,14- "$D/log.csv") <(cut -d, -f1-12,14- "$R/log.csv") > /dev/null; then ok "log.csv ($(wc -l < "$D/log.csv") linhas, sem seconds, md5 $(cut -d, -f1-12,14- "$D/log.csv" | md5sum | cut -c1-8))"; else bad "log.csv"; fi
for f in lineage.csv audit.csv best.jsonl; do
  if cmp -s "$D/$f" "$R/$f"; then ok "$f (md5 $(md5sum < "$D/$f" | cut -c1-8))"; else bad "$f"; fi
done
for f in $(cd "$D"; ls population_g*.jsonl population.jsonl); do
  if cmp -s "$D/$f" "$R/$f"; then ok "$f ($(md5sum < "$D/$f" | cut -c1-8))"; else bad "$f"; fi
done
filtra() { grep -v -E '^(resumedFrom|resumedFromMd5|resumeGeneration)=' "$1"; }
if diff <(filtra "$D/config.txt") <(filtra "$R/config.txt") > /dev/null; then ok "config.txt (sem as chaves de retomada)"; else bad "config.txt"; diff <(filtra "$D/config.txt") <(filtra "$R/config.txt") | head; fi
# a origem (P) continua intacta: 3 linhas de log + cabeçalho
[ "$(wc -l < "$W/P/X/log.csv")" -eq $((N + 1)) ] && ok "a rodada de origem (P) continua com $N gerações" || bad "a origem foi alterada"
# as gerações retomadas veem as pistas certas (track_seed da retomada = o da direta, por geração)
echo "track_seed das gerações retomadas: $(awk -F, -v n="$N" 'NR>1 && $1>=n {print $1":"$(NF-9)}' "$R/log.csv" | tr '\n' ' ')"
[ $FALHA = 0 ] && echo "PORTÃO PASSOU: $N + $((M - N)) gerações (retomada) = $M gerações diretas, byte a byte" || echo "PORTÃO FALHOU"
exit $FALHA

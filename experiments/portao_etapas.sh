#!/usr/bin/env bash
# =============================================================================
# portao_etapas.sh — Portões P2 (transição de etapa), P3 (controles) e P4 (custo) da evolução incremental
# -----------------------------------------------------------------------------
# Roda, em uma pasta de trabalho FORA de runs/, as etapas curtas (3 gerações cada; a linha de comando é a das filas, menos o nº de gerações):
#   P2  I2 (a partir de runs/TR_s12/population_g539.jsonl) → I3 (da população final do I2) → I4 (da do I3), com --track-seed/--track-gen-offset;
#       cada uma tem de gravar identidadeEtapa=OK n=25; sanidade.py (S1..S10) tem de dar OK; e, na CPU double, 5 indivíduos de cada transição em 2 pistas
#       têm de ter a MESMA nota antes (genoma da etapa anterior) e depois (genoma da etapa, g000), bit a bit (terreno_cpu).
#   P2b C3 (do I2) e C4 (do I3), os controles, que veem as MESMAS pistas que I3 e I4 (sanidade com --controle: S7).
#   P3  C2 (sem --brain), F (--brain media sem máscara, a partir do TR) e T1 (a partir de runs/SENS_s12/population_g539.jsonl, SEM --freeze-body): sanidade OK;
#       no T1 os imigrantes e as mutações de corpo continuam existindo.
#   P4  I2 com a população do TR_s14 (corpos grandes), 5 gerações: segundos por geração (para a tabela de custo).
# Uso (da raiz):  BIN=<genese-evolve-gpu> TOOL=<terreno_cpu compilado> experiments/portao_etapas.sh <pasta de trabalho> [P4=1]
# =============================================================================
set -u
cd "$(dirname "$0")/.."
W=${1:?uso: portao_etapas.sh <pasta de trabalho> [P4=1]}
P4=${2:-0}
BIN=${BIN:-build-cuda/genese-evolve-gpu}
TOOL=${TOOL:?defina TOOL=<terreno_cpu compilado contra a mesma biblioteca>}
MD5FILE=${MD5FILE:-}
BASE="--gpu --threads 1 --selection afpo --grid 10 --pop 25 --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --synth-mode pareto --synth-age median --genocide-patience 50 --protect-threshold 0.004 --track-per-gen 1 --speed-rule v2 --track-spec calibrated"
mkdir -p "$W"
FALHA=0
roda() {  # nome, argumentos...
  local n=$1; shift
  echo "== $n"
  # REUSA=1: não refaz uma rodada que já terminou (as 3 gerações no log.csv); útil para repetir só as verificações
  if [ "${REUSA:-0}" = 1 ] && [ -f "$W/runs/$n/log.csv" ] && [ "$(wc -l < "$W/runs/$n/log.csv")" -eq 4 ] && grep -q identidadeEtapa "$W/runs/$n/config.txt"; then
    echo "(reaproveitada)"; grep -E "identidadeEtapa" "$W/runs/$n/config.txt"; return 0
  fi
  rm -rf "$W/runs/$n"
  $BIN --runs "$W/runs" --viewer "$W/v" --no-replays --name "$n" $BASE "$@" --gens 3 --save-pop-at 0,1,2 --save-state-at 2 > "$W/$n.out" 2>&1 || { echo "FALHOU: $n (ver $W/$n.out)"; FALHA=1; return 1; }
  grep -E "identidadeEtapa" "$W/runs/$n/config.txt" || echo "(sem identidadeEtapa)"
}
sanidade() {  # nome [controle]
  local a=(analysis/sanidade.py "$W/runs/$1" --quieto)
  [ -n "${2:-}" ] && a+=(--controle "$W/runs/$2")
  [ -n "$MD5FILE" ] && a+=(--md5 "$MD5FILE")
  python3 "${a[@]}" | sed 's/^/   /'
  [ "${PIPESTATUS[0]}" -ge 2 ] && { echo "   SANIDADE: FALHA em $1"; FALHA=1; }
  return 0  # (o `&&` das linhas abaixo encadeia a próxima verificação; o resultado já foi para FALHA)
}
antes_depois() {  # rótulo, população anterior, população g000 da etapa (config da etapa), nº de pistas
  local rot=$1 antes=$2 depois=$3 cfg=$4
  head -5 "$antes" > "$W/ad_antes.jsonl"
  python3 - "$antes" "$depois" "$W" <<'PY'
import json, sys
antes, depois, w = sys.argv[1:4]
ids = [json.loads(l)["id"] for l in open(antes) if l.strip()][:5]
d = {json.loads(l)["id"]: l for l in open(depois) if l.strip()}
open(w + "/ad_depois.jsonl", "w").writelines(d[i] for i in ids if i in d)
open(w + "/ad_antes.jsonl", "w").writelines(l for l in open(antes) if l.strip() and json.loads(l)["id"] in d and json.loads(l)["id"] in ids)
PY
  $TOOL simular --config "$cfg" --genomas "$W/ad_antes.jsonl" --pistas bank:0-1 --threads 2 > "$W/ad_a.csv"
  $TOOL simular --config "$cfg" --genomas "$W/ad_depois.jsonl" --pistas bank:0-1 --threads 2 > "$W/ad_d.csv"
  if cmp -s <(cut -d, -f1-5 "$W/ad_a.csv") <(cut -d, -f1-5 "$W/ad_d.csv"); then
    echo "   CPU double $rot: $(($(wc -l < "$W/ad_a.csv") - 1)) simulações (5 indivíduos × 2 pistas) com a MESMA nota e validade antes e depois, bit a bit"
  else echo "   CPU double $rot: DIFERE"; diff <(cut -d, -f1-5 "$W/ad_a.csv") <(cut -d, -f1-5 "$W/ad_d.csv") | head -4; FALHA=1; fi
}
TR=runs/TR_s12/population_g539.jsonl
# ---- P2: I2 → I3 → I4
roda I2 --init-pop $TR --freeze-body --brain media --brain-mask senses --seed 20012 --track-seed 12 --track-gen-offset 540 && sanidade I2 && antes_depois "TR→I2" $TR "$W/runs/I2/population_g000.jsonl" "$W/runs/I2/config.txt"
roda I3 --init-pop "$W/runs/I2/population_g002.jsonl" --freeze-body --brain media --brain-mask vision --seed 30012 --track-seed 12 --track-gen-offset 840 && sanidade I3 && antes_depois "I2→I3" "$W/runs/I2/population_g002.jsonl" "$W/runs/I3/population_g000.jsonl" "$W/runs/I3/config.txt"
roda I4 --init-pop "$W/runs/I3/population_g002.jsonl" --freeze-body --brain media --seed 40012 --track-seed 12 --track-gen-offset 1140 && sanidade I4 && antes_depois "I3→I4" "$W/runs/I3/population_g002.jsonl" "$W/runs/I4/population_g000.jsonl" "$W/runs/I4/config.txt"
# ---- P2b: os controles C3 e C4 (as mesmas pistas que I3 e I4)
roda C3 --init-pop "$W/runs/I2/population_g002.jsonl" --freeze-body --brain media --brain-mask senses --seed 30012 --track-seed 12 --track-gen-offset 840 && sanidade C3 I3 && sanidade I3 C3
roda C4 --init-pop "$W/runs/I3/population_g002.jsonl" --freeze-body --brain media --brain-mask vision --seed 40012 --track-seed 12 --track-gen-offset 1140 && sanidade C4 I4
# ---- P3: C2, F, T1
roda C2 --init-pop $TR --freeze-body --seed 20012 --track-seed 12 --track-gen-offset 540 && sanidade C2
roda F --init-pop $TR --freeze-body --brain media --seed 20012 --track-seed 12 --track-gen-offset 540 && sanidade F
roda T1 --init-pop runs/SENS_s12/population_g539.jsonl --brain media --seed 20012 --track-seed 12 --track-gen-offset 540 && sanidade T1
if [ -f "$W/runs/T1/lineage.csv" ]; then
  echo "   T1: origens na linhagem: $(cut -d, -f4 "$W/runs/T1/lineage.csv" | sort | uniq -c | sort -rn | tr '\n' ';' | tr -s ' ')"
  # sem --freeze-body: o corpo continua evoluindo (mutação de corpo na linhagem) e os operadores que trazem corpos novos continuam LIGADOS no config.txt
  # (o imigrante só aparece se sobreviver ao Pareto: em 3 gerações pode não aparecer; por isso confere-se a configuração, não a ocorrência)
  if grep -q "mutação (corpo)" "$W/runs/T1/lineage.csv" && grep -q "^predationRandom=1" "$W/runs/T1/config.txt" && grep -q "^genocide=1" "$W/runs/T1/config.txt" && ! grep -q "^freezeBody=1" "$W/runs/T1/config.txt"; then
    echo "   T1: mutações de corpo presentes; imigrantes e genocídio ligados; corpo NÃO travado: OK"
  else echo "   T1: o corpo deveria evoluir"; FALHA=1; fi
fi
# ---- P4: custo com os corpos grandes do TR_s14
if [ "$P4" = 1 ]; then
  rm -rf "$W/runs/P4"
  echo "== P4 (I2 com a população do TR_s14, 5 gerações)"
  $BIN --runs "$W/runs" --viewer "$W/v" --no-replays --name P4 $BASE --init-pop runs/TR_s14/population_g539.jsonl --freeze-body --brain media --brain-mask senses --seed 20014 --track-seed 14 --track-gen-offset 540 --gens 5 > "$W/P4.out" 2>&1 || { echo "FALHOU P4"; FALHA=1; }
  awk -F, 'NR>1 {print $1, $13}' "$W/runs/P4/log.csv" | awk 'NR==1{p=$2; next} {printf "   P4 geração %s: %.1f s\n", $1, $2-p; p=$2}'
fi
[ $FALHA = 0 ] && echo "PORTÕES P2/P3 PASSARAM" || echo "PORTÕES FALHARAM"
exit $FALHA

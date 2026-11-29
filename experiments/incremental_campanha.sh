#!/usr/bin/env bash
# =============================================================================
# incremental_campanha.sh — Agenda a campanha da EVOLUÇÃO INCREMENTAL na GPU (proposta do Auditor, 29/11)
# -----------------------------------------------------------------------------
# Problema que resolve: as filas experiments/incremental_s1X_{A,B,C}.txt dependem umas das outras (B precisa da população
# final do I2; C, da do I3) e misturam rodadas de 300 e 900 gerações. Lançar cada arquivo com P = 2 deixa a GPU ociosa
# (ou, se dois arquivos forem lançados juntos, põe 4 rodadas na GPU).
# Solução: no máximo VAGAS (= 2) rodadas ao mesmo tempo; cada rodada é lançada SOZINHA pelo experiments/lancar.sh (P = 1),
# com fumaça + vigia como sempre, a partir de um arquivo de uma linha copiado LITERALMENTE das filas oficiais; uma
# rodada só começa quando a sua dependência terminou com código 0. Ordem de prioridade: as primárias por semente
# (s12 inteira, depois s13, depois s14), e as secundárias (T1, C2) por último.
# Para: qualquer arquivo runs/inc_*.STOP (vigia achou FALHA), fumaça que falha, rodada que sai com código ≠ 0,
# o arquivo runs/incremental_campanha.STOP (parada à mão) ou o tempo máximo. Nunca mata nada: só deixa de lançar.
# Espera por ARQUIVO (o "fim" do log da fila), nunca por pgrep (docs/SANIDADE.md §6).
# Uso (da raiz):  setsid nohup experiments/incremental_campanha.sh > /dev/null 2>&1 < /dev/null &
# Extensões +100 (depois, se houver tempo): ORDEM="I3_s12x C3_s12x ..." setsid nohup experiments/incremental_campanha.sh > /dev/null 2>&1 < /dev/null &
# Acompanhar:     tail -f runs/incremental_campanha.log
# =============================================================================
set -u
cd "$(dirname "$0")/.."
BIN=${BIN:-runs/bin_incremental/genese-evolve-gpu}
MD5=${MD5:-experiments/incremental.md5}
LANCAR=${LANCAR:-experiments/lancar.sh}
VAGAS=${VAGAS:-2}
PAUSA=${PAUSA:-120}                       # segundos entre verificações
MAXSEG=${MAXSEG:-$((8 * 24 * 3600))}      # tempo máximo do agendador (8 dias)
ORDEM=${ORDEM:-"I2_s12 F_s12 I3_s12 C3_s12 I4_s12 C4_s12 I2_s13 F_s13 I3_s13 C3_s13 I4_s13 C4_s13 I2_s14 F_s14 I3_s14 C3_s14 I4_s14 C4_s14 T1_s12 T1_s13 C2_s14 C2_s12 C2_s13"}
D=runs/inc_filas
LOG=runs/incremental_campanha.log
STOPGERAL=runs/incremental_campanha.STOP
mkdir -p "$D"
agora() { date '+%d/%m %H:%M:%S'; }
diz() { echo "[$(agora)] $*" >> "$LOG"; }

linha_de() {  # a linha oficial (literal) da rodada; vazio se não houver exatamente uma
  local n; n=$(grep -h "^$1 |" experiments/incremental_s1[234]_*.txt | wc -l)
  [ "$n" -eq 1 ] && grep -h "^$1 |" experiments/incremental_s1[234]_*.txt
}
dep_de() {  # a rodada de que esta depende (vazio = nenhuma)
  case $1 in
    *x) echo "${1%x}" ;;                    # extensão +100 (I2_s12x etc.): depende da própria etapa de 300
    I3_*|C3_*) echo "I2_${1#*_}" ;;
    I4_*|C4_*) echo "I3_${1#*_}" ;;
    *) echo "" ;;
  esac
}
lancada() { [ -f "$D/$1.lancada" ]; }
filalog() { echo "runs/inc_$1.log"; }
terminou() { grep -q "\] fim" "$(filalog "$1")" 2>/dev/null; }                 # a fila desta rodada acabou
ok() { terminou "$1" && grep -q "$1: saiu com código 0" "$(filalog "$1")"; }   # ... e a rodada saiu com 0
rodando() { lancada "$1" && ! terminou "$1"; }

diz "agendador começou: VAGAS=$VAGAS, BIN=$BIN, ordem: $ORDEM"
t0=$(date +%s)
while true; do
  if [ $(( $(date +%s) - t0 )) -gt "$MAXSEG" ]; then diz "tempo máximo atingido; agendador encerrado (nada foi morto)"; break; fi
  # paradas: vigia (runs/inc_*.STOP), parada à mão, rodada que saiu com código != 0
  if ls runs/inc_*.STOP > /dev/null 2>&1 || [ -f "$STOPGERAL" ]; then diz "PARADA: $(ls runs/inc_*.STOP $STOPGERAL 2>/dev/null | tr '\n' ' '); nada mais é lançado"; break; fi
  falha=""
  for j in $ORDEM; do if lancada "$j" && terminou "$j" && ! ok "$j"; then falha="$j"; fi; done
  if [ -n "$falha" ]; then diz "PARADA: $falha não saiu com código 0 ($(filalog "$falha")); nada mais é lançado"; break; fi
  # vagas ocupadas
  ocup=0; pend=0
  for j in $ORDEM; do rodando "$j" && ocup=$((ocup + 1)); lancada "$j" || pend=$((pend + 1)); done
  if [ "$pend" -eq 0 ] && [ "$ocup" -eq 0 ]; then diz "campanha completa"; break; fi
  # lança, por prioridade, as prontas enquanto houver vaga
  for j in $ORDEM; do
    [ "$ocup" -ge "$VAGAS" ] && break
    lancada "$j" && continue
    d=$(dep_de "$j")
    if [ -n "$d" ] && ! ok "$d"; then continue; fi
    l=$(linha_de "$j")
    if [ -z "$l" ]; then diz "ERRO: a linha de $j não existe (ou não é única) nas filas oficiais; agendador parado"; touch "$STOPGERAL"; break 2; fi
    f="$D/inc_$j.txt"
    printf '# %s: cópia literal da linha de experiments/incremental_s1X_*.txt (agendador)\nGATE md5sum --status -c %s\n%s\n' "$j" "$MD5" "$l" > "$f"
    diz "lançando $j (dependência: ${d:-nenhuma}; vagas ocupadas antes: $ocup)"
    if BIN=$BIN "$LANCAR" "$f" 1 "$MD5" >> "$LOG" 2>&1; then
      touch "$D/$j.lancada"; ocup=$((ocup + 1))
      sleep 10
    else
      diz "PARADA: o lancar.sh recusou ou a fumaça de $j falhou (ver acima); agendador parado"; touch "$STOPGERAL"; break 2
    fi
  done
  sleep "$PAUSA"
done
diz "agendador saiu (rodadas em andamento continuam com as suas filas e vigias)"

#!/usr/bin/env bash
# =============================================================================
# Teste de determinismo nativo × WASM (PROJETO_TECNICO §4.2, decisão D7).
# Roda o genese-detcheck nas duas versões com as mesmas entradas e compara a
# saída com diff: hashes das posições das criaturas feitas à mão e notas com
# 17 dígitos de genomas evoluídos. Qualquer diferença de 1 bit aparece.
# Pré-requisito: build/ (nativo) e build-wasm/ (emcmake) compilados.
# Uso: [BUILD=build] [WASM_BUILD=build-wasm] tests/determinism_wasm.sh [arquivo.jsonl] [duração em s]
#   padrão: o primeiro e o último campeão de runs/p5B_s1/best.jsonl, 20 s.
# Três casos (nativo × WASM, bit a bit): (1) a planície; (2) os MESMOS genomas com a queda radial
# (--falloff 8) GRAVADA no genoma (chave "falloff"; o corpo muda e o hash do corpo tem de bater);
# (3) a PISTA com obstáculos de semente 7 (contato com o terreno). (4) O modo AO VIVO do site
# (web/viewer/wasm/genese-live.mjs, o que o navegador carrega) dá a MESMA nota que o nativo nos três casos: é
# o teste que pega um .wasm velho, de antes da queda e da pista (a busca da string "falloff" no binário NÃO serve:
# o compilador transforma as chaves curtas em constantes de 64 bits no código).
# =============================================================================
set -eu
cd "$(dirname "$0")/.."
SRC=${1:-runs/p5B_s1/best.jsonl}
DUR=${2:-20}
TMP=$(mktemp -d)
{ head -1 "$SRC"; tail -1 "$SRC"; } > "$TMP/g.jsonl"
${BUILD:-build}/genese-detcheck "$TMP/g.jsonl" --max 2 --duration "$DUR" > "$TMP/nativo.txt"
node ${WASM_BUILD:-build-wasm}/genese-detcheck.js "$TMP/g.jsonl" --max 2 --duration "$DUR" > "$TMP/wasm.txt"
cat "$TMP/nativo.txt"
if diff "$TMP/nativo.txt" "$TMP/wasm.txt" > "$TMP/diff.txt"; then
  echo "OK (planície): nativo e WASM idênticos bit a bit"
else
  echo "FALHOU (planície): nativo e WASM diferem"; cat "$TMP/diff.txt"; exit 1
fi
# (2) queda radial no genoma: injeta "falloff":8 depois de "separated":N, em cada linha.
sed -E 's/("separated":[01],)/\1"falloff":8,/' "$TMP/g.jsonl" > "$TMP/gf.jsonl"
grep -q '"falloff":8' "$TMP/gf.jsonl" || { echo "FALHOU: não consegui injetar a queda no genoma de teste"; exit 1; }
${BUILD:-build}/genese-detcheck "$TMP/gf.jsonl" --max 2 --duration "$DUR" | grep '^genoma' > "$TMP/nativo_f.txt"
node ${WASM_BUILD:-build-wasm}/genese-detcheck.js "$TMP/gf.jsonl" --max 2 --duration "$DUR" | grep '^genoma' > "$TMP/wasm_f.txt"
grep '^genoma' "$TMP/nativo.txt" > "$TMP/nativo_0.txt"
if diff "$TMP/nativo_f.txt" "$TMP/wasm_f.txt" > "$TMP/diff.txt"; then echo "OK (queda 8 no genoma): nativo e WASM idênticos bit a bit"; else echo "FALHOU (queda): nativo e WASM diferem"; cat "$TMP/diff.txt"; exit 1; fi
if diff "$TMP/nativo_f.txt" "$TMP/nativo_0.txt" > /dev/null; then echo "FALHOU: a queda 8 não mudou o corpo (o genoma não a está usando)"; exit 1; fi
# (3) a pista com obstáculos de semente 7.
${BUILD:-build}/genese-detcheck "$TMP/g.jsonl" --max 2 --duration "$DUR" --track-seed 7 > "$TMP/nativo_t.txt"
node ${WASM_BUILD:-build-wasm}/genese-detcheck.js "$TMP/g.jsonl" --max 2 --duration "$DUR" --track-seed 7 > "$TMP/wasm_t.txt"
if diff "$TMP/nativo_t.txt" "$TMP/wasm_t.txt" > "$TMP/diff.txt"; then echo "OK (pista 7): nativo e WASM idênticos bit a bit"; else echo "FALHOU (pista): nativo e WASM diferem"; cat "$TMP/diff.txt"; exit 1; fi
# (4) o modo AO VIVO do site (LiveCreature, wasm/live.cpp) dá a MESMA nota que o nativo, na planície, na pista e com queda.
if [ -f web/viewer/wasm/genese-live.mjs ]; then
  for caso in "g.jsonl 0" "gf.jsonl 0" "g.jsonl 7"; do
    set -- $caso
    ${BUILD:-build}/genese-detcheck "$TMP/$1" --max 2 --duration "$DUR" --track-seed "$2" | grep '^genoma' | { if [ "$2" != 0 ]; then sed -E 's/ pes=.*(obst=[0-9]+ maxx=[^ ]+)$/ \1/'; else sed -E 's/ pes=.*//'; fi; } > "$TMP/nat_live.txt"
    node tests/live_wasm.mjs "$TMP/$1" 2 "$DUR" "$2" > "$TMP/web_live.txt"
    if diff "$TMP/nat_live.txt" "$TMP/web_live.txt" > "$TMP/diff.txt"; then echo "OK (ao vivo, $1, pista $2): LiveCreature = nativo, bit a bit"; else echo "FALHOU (ao vivo, $1, pista $2)"; cat "$TMP/diff.txt"; exit 1; fi
  done
fi
# (5) o detector de velocidade V2 (SimParams::speedRule): nativo × WASM na planície e na pista, e o ao vivo.
for tk in 0 7; do
  ${BUILD:-build}/genese-detcheck "$TMP/g.jsonl" --max 2 --duration "$DUR" --track-seed "$tk" --speed-rule v2 | grep '^genoma' > "$TMP/nativo_v2.txt"
  node ${WASM_BUILD:-build-wasm}/genese-detcheck.js "$TMP/g.jsonl" --max 2 --duration "$DUR" --track-seed "$tk" --speed-rule v2 | grep '^genoma' > "$TMP/wasm_v2.txt"
  if diff "$TMP/nativo_v2.txt" "$TMP/wasm_v2.txt" > "$TMP/diff.txt"; then echo "OK (regra V2, pista $tk): nativo e WASM idênticos bit a bit"; else echo "FALHOU (regra V2, pista $tk)"; cat "$TMP/diff.txt"; exit 1; fi
  if [ -f web/viewer/wasm/genese-live.mjs ]; then
    { if [ "$tk" != 0 ]; then sed -E 's/ pes=.*(obst=[0-9]+ maxx=[^ ]+)$/ \1/' "$TMP/nativo_v2.txt"; else sed -E 's/ pes=.*//' "$TMP/nativo_v2.txt"; fi; } > "$TMP/nat_live2.txt"
    node tests/live_wasm.mjs "$TMP/g.jsonl" 2 "$DUR" "$tk" v2 > "$TMP/web_live2.txt"
    if diff "$TMP/nat_live2.txt" "$TMP/web_live2.txt" > "$TMP/diff.txt"; then echo "OK (ao vivo, regra V2, pista $tk): LiveCreature = nativo, bit a bit"; else echo "FALHOU (ao vivo, V2, pista $tk)"; cat "$TMP/diff.txt"; exit 1; fi
  fi
done
# (6) a PISTA ESPELHADA (TrackSpec::mirror; H(x) = H(−x), nota |dx|) com a TrackSpec calibrada e a regra V2: nativo × WASM e o ao vivo
#     ("calibrada-espelhada"). Exercita o perfil espelhado, o contato com terreno dos dois lados e a nota |dx|.
${BUILD:-build}/genese-detcheck "$TMP/g.jsonl" --max 2 --duration "$DUR" --track-seed 7 --speed-rule v2 --track-spec calibrated --track-mirror 1 | grep '^genoma' > "$TMP/nativo_m.txt"
node ${WASM_BUILD:-build-wasm}/genese-detcheck.js "$TMP/g.jsonl" --max 2 --duration "$DUR" --track-seed 7 --speed-rule v2 --track-spec calibrated --track-mirror 1 | grep '^genoma' > "$TMP/wasm_m.txt"
if diff "$TMP/nativo_m.txt" "$TMP/wasm_m.txt" > "$TMP/diff.txt"; then echo "OK (pista espelhada, calibrada, V2): nativo e WASM idênticos bit a bit"; else echo "FALHOU (pista espelhada)"; cat "$TMP/diff.txt"; exit 1; fi
if [ -f web/viewer/wasm/genese-live.mjs ]; then
  sed -E 's/ pes=.*(obst=[0-9]+ maxx=[^ ]+)$/ \1/' "$TMP/nativo_m.txt" > "$TMP/nat_live3.txt"
  node tests/live_wasm.mjs "$TMP/g.jsonl" 2 "$DUR" 7 v2 calibrada-espelhada > "$TMP/web_live3.txt"
  if diff "$TMP/nat_live3.txt" "$TMP/web_live3.txt" > "$TMP/diff.txt"; then echo "OK (ao vivo, pista espelhada, calibrada, V2): LiveCreature = nativo, bit a bit"; else echo "FALHOU (ao vivo, pista espelhada)"; cat "$TMP/diff.txt"; exit 1; fi
fi
# (7) o CÉREBRO ATIVO (controle de nível 2; docs/PLANO_SENTIDOS_2026-11-27.md): os mesmos genomas com um cérebro de saída aleatória (gerado pelo
#     próprio detcheck, com o PCG32), na pista espelhada calibrada com a regra V2. Nativo × WASM, bit a bit; e o cérebro TEM de mudar o resultado
#     (senão o teste não provaria nada).
${BUILD:-build}/genese-detcheck "$TMP/g.jsonl" --max 2 --make-brain "$TMP/gb.jsonl" > /dev/null
grep -q '"brain":{"version":2' "$TMP/gb.jsonl" || { echo "FALHOU: não consegui gerar genomas com cérebro"; exit 1; }
${BUILD:-build}/genese-detcheck "$TMP/gb.jsonl" --max 2 --duration "$DUR" --track-seed 7 --speed-rule v2 --track-spec calibrated --track-mirror 1 | grep '^genoma' > "$TMP/nativo_b.txt"
node ${WASM_BUILD:-build-wasm}/genese-detcheck.js "$TMP/gb.jsonl" --max 2 --duration "$DUR" --track-seed 7 --speed-rule v2 --track-spec calibrated --track-mirror 1 | grep '^genoma' > "$TMP/wasm_b.txt"
if diff "$TMP/nativo_b.txt" "$TMP/wasm_b.txt" > "$TMP/diff.txt"; then echo "OK (cérebro ativo, pista espelhada, calibrada, V2): nativo e WASM idênticos bit a bit"; cat "$TMP/nativo_b.txt"; else echo "FALHOU (cérebro ativo)"; cat "$TMP/diff.txt"; exit 1; fi
if diff "$TMP/nativo_b.txt" "$TMP/nativo_m.txt" > /dev/null; then echo "FALHOU: o cérebro ativo não mudou o resultado (o genoma não o está usando)"; exit 1; fi
# (7b) o modo AO VIVO do site com o CÉREBRO (LiveCreature pela fábrica): a MESMA nota, obstáculos e maior x que o nativo.
if [ -f web/viewer/wasm/genese-live.mjs ]; then
  sed -E 's/ pes=.*(obst=[0-9]+ maxx=[^ ]+)$/ \1/' "$TMP/nativo_b.txt" > "$TMP/nat_live4.txt"
  node tests/live_wasm.mjs "$TMP/gb.jsonl" 2 "$DUR" 7 v2 calibrada-espelhada > "$TMP/web_live4.txt"
  if diff "$TMP/nat_live4.txt" "$TMP/web_live4.txt" > "$TMP/diff.txt"; then echo "OK (ao vivo, cérebro ativo, pista espelhada, calibrada, V2): LiveCreature = nativo, bit a bit"; else echo "FALHOU (ao vivo, cérebro ativo)"; cat "$TMP/diff.txt"; exit 1; fi
fi
rm -rf "$TMP"

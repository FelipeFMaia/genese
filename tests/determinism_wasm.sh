#!/usr/bin/env bash
# =============================================================================
# Teste de determinismo nativo × WASM (PROJETO_TECNICO §4.2, decisão D7).
# Roda o genese-detcheck nas duas versões com as mesmas entradas e compara a
# saída com diff: hashes das posições das criaturas feitas à mão e notas com
# 17 dígitos de genomas evoluídos. Qualquer diferença de 1 bit aparece.
# Pré-requisito: build/ (nativo) e build-wasm/ (emcmake) compilados.
# Uso: tests/determinism_wasm.sh [arquivo.jsonl] [duração em s]
#   padrão: o primeiro e o último campeão de runs/p5B_s1/best.jsonl, 20 s.
# =============================================================================
set -eu
cd "$(dirname "$0")/.."
SRC=${1:-runs/p5B_s1/best.jsonl}
DUR=${2:-20}
TMP=$(mktemp -d)
{ head -1 "$SRC"; tail -1 "$SRC"; } > "$TMP/g.jsonl"
./build/genese-detcheck "$TMP/g.jsonl" --max 2 --duration "$DUR" > "$TMP/nativo.txt"
node build-wasm/genese-detcheck.js "$TMP/g.jsonl" --max 2 --duration "$DUR" > "$TMP/wasm.txt"
cat "$TMP/nativo.txt"
if diff "$TMP/nativo.txt" "$TMP/wasm.txt" > "$TMP/diff.txt"; then
  echo "OK: nativo e WASM idênticos bit a bit"
else
  echo "FALHOU: nativo e WASM diferem"; cat "$TMP/diff.txt"; exit 1
fi
rm -rf "$TMP"

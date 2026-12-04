#!/usr/bin/env bash
# =============================================================================
# publicar_site.sh — Monta dist/ com SÓ o que o git versiona de web/ (o que vai para o GitHub Pages)
# -----------------------------------------------------------------------------
# Por que existe: web/ também guarda, no disco, coisas locais que NÃO são do site publicado (replays de rodadas em
# web/viewer/data/*.json, que são grandes e estão no .gitignore: hoje ~5 GB). Publicar a pasta web/ inteira levaria tudo isso.
# Este script copia para dist/ apenas os arquivos versionados, tal como estão no commit HEAD (e não como estão no disco:
# um arquivo versionado editado e ainda não commitado fica de fora, de propósito, para a publicação ser reprodutível).
#
# Uso:   experiments/publicar_site.sh [pasta=dist]
# Depois: testar com   python3 -m http.server -d dist 8800   e publicar o CONTEÚDO de dist/ (ex.: ramo gh-pages).
# O script NÃO publica nada e não mexe no git. dist/ está no .gitignore.
# O site precisa de internet só para baixar o Three.js (CDN); o resto (WASM, dados) vai junto.
# =============================================================================
set -eu
RAIZ=$(cd "$(dirname "$0")/.." && pwd)
SAIDA=${1:-dist}
cd "$RAIZ"
case "$SAIDA" in /*) DEST="$SAIDA" ;; *) DEST="$RAIZ/$SAIDA" ;; esac
# trava de segurança: só apaga pastas chamadas dist* dentro do repositório
case "$DEST" in "$RAIZ"/dist*) ;; *) echo "recusado: a pasta de saída tem de ser dist* dentro do repositório" >&2; exit 2 ;; esac
rm -rf "$DEST"; mkdir -p "$DEST"
if [ -n "$(git status --porcelain --untracked-files=no -- web)" ]; then
  echo "AVISO: há mudanças não commitadas em web/ (ficam de fora da dist/; commite antes se devem ir):" >&2
  git status --porcelain --untracked-files=no -- web >&2
fi
# `git archive HEAD web` = exatamente os arquivos de `git ls-files web` do commit HEAD, sem os replays locais ignorados.
git archive --format=tar HEAD web | tar -x -C "$DEST" --strip-components=1
# O viewer lista em viewer/data/index.json os replays do disco de quem gerou; no site publicado só valem os que foram
# copiados (os replays de rodadas não são versionados). Filtra a lista para os que existem (vazia, o viewer avisa em vez de
# quebrar). Os replays CURADOS (o recordista, a lagarta e o quadrúpede, ~13 MB; viewer/data/curados.json) SÃO versionados
# (exceções no .gitignore) e vão para a dist/ pelo `git archive`: é o que a página Replays mostra no site publicado.
python3 - "$DEST/viewer/data" <<'PY'
import json, os, sys
d = sys.argv[1]
lista = json.load(open(os.path.join(d, 'index.json')))
ok = [f for f in lista if os.path.exists(os.path.join(d, f))]
json.dump(ok, open(os.path.join(d, 'index.json'), 'w'))
print(f"viewer/data/index.json: {len(ok)} de {len(lista)} replays existem na dist")
PY
touch "$DEST/.nojekyll"   # o GitHub Pages não deve passar o site pelo Jekyll
N=$(find "$DEST" -type f | wc -l)
# conferência: os mesmos arquivos que o git lista (menos o .nojekyll, que é nosso)
git ls-tree -r --name-only HEAD web | sed 's#^web/##' | sort > "$DEST/../.dist_esperado.tmp"
(cd "$DEST" && find . -type f ! -name .nojekyll | sed 's#^\./##' | sort) > "$DEST/../.dist_obtido.tmp"
if cmp -s "$DEST/../.dist_esperado.tmp" "$DEST/../.dist_obtido.tmp"; then
  echo "dist/ confere com git ls-files web: $((N-1)) arquivos, $(du -sh "$DEST" | cut -f1)"
else
  echo "ERRO: dist/ difere da lista do git" >&2; diff "$DEST/../.dist_esperado.tmp" "$DEST/../.dist_obtido.tmp" >&2 || true; rm -f "$DEST/../.dist_"*.tmp; exit 1
fi
rm -f "$DEST/../.dist_"*.tmp
if grep -q '^dist' .gitignore 2>/dev/null; then :; else echo "AVISO: dist/ não está no .gitignore" >&2; fi

# Passagem de bastão do Coder do site, 2026-12-03

Escopo do Coder do site: só `web/`, `wasm/` e, em `analysis/`, `exportar_site.py`, `verificar_ciencia.py` (e o `custo_computacional.py`, novo). Não mexer em `core/`, `gpu/`, `apps/`.
Regra do orquestrador: commits em português começando por "Site:", sem atribuição, sem push; `nice -n 10`; sem GPU; sem `pkill -f` com padrão que apareça na própria linha de comando (mata o próprio shell; use `ps -eo pid,args | grep` e `kill PID`). Um `git add` seguido de commit em comandos separados deixou o outro Coder commitar os meus arquivos (aconteceu com o item "Quanto custou", commit 8102e8d): use `git add ... && git commit -m ... -- caminhos` num só comando.

## Pronto e commitado (nesta ordem)
1. `e25592a` WASM recompilado (`build-wasm-site`, HEAD fad3278) + `wasm/conferir_wasm.mjs`. Verificado: 41 de 41 campeões da planície iguais à `nota_n0` (inclusive o recordista 36,169892); bichos com cérebro na pista 5/7 iguais bit a bit (17 dígitos) ao `analysis/terreno_cpu.cpp` nativo (9827: 12,690140978434526 e 5,6167379339074248; 10161: 8,1266881304340668; 10144: 6,8546707246163248; cego 10293: 8,8817369093383878). Se o `core/` do outro Coder mudar o formato do genoma, recompilar: `source ~/emsdk/emsdk_env.sh; emcmake cmake -B build-wasm-site -DCMAKE_BUILD_TYPE=Release; nice -n 10 cmake --build build-wasm-site --target genese-live -j2` (o pós-build copia para `web/viewer/wasm/`).
2. `6f3060f` "Escolha seu competidor" (`web/duelo/`, `web/data/cartas.json`, `web/data/campeoes_cerebro.json`, `experiments/site_campeoes_cerebro.json`, `exportar_site.py`). Formato para as próximas rodadas (CFB, natureza): ver `web/data/LEIAME.md` (manifesto → `exportar_site.py` → listar o arquivo em `cartas.json` → escrever a carta).
3. `9631ce2` página Cérebro (`web/cerebro/`, worker com freio, `CreatureView.refresh(t, brain)`). Botões testados por clique (máscaras 8, 9, 1).
4. `eb35a53` (arquivos no commit `8102e8d` do outro Coder) "Quanto custou": `analysis/custo_computacional.py`, `web/data/custo.json`, `web/custo.js`, seção em `web/index.html`. Rodar de novo antes da apresentação para atualizar os números.
5. `5ba080c` Ciência: terreno (3 sementes) e cérebro em `web/data/ciencia.json`; `verificar_ciencia.py` estendido (prosa da leitura, mediana, seções, cartas sem desempenho, soma do custo). `python3 -I analysis/verificar_ciencia.py` → 252 conferências, 0 erros (conferido de novo em 02/12 depois do merge 824a657).
6. `8174199` gravador de vídeos: `docs/videos/cdp.mjs`, `docs/videos/gravar.mjs`, modo gravação em `web/inicio.js`.

Testado em largura de celular (390x800, emulação do headless): Duelo (corrida), Cérebro, abertura (faixa do custo) e Ciência (corrigido o estouro horizontal e os rótulos dos halteres).

## Em andamento quando parei (a máquina reiniciou uma vez; as gravações foram refeitas do zero)
Dois fluxos em segundo plano, `nice -n 10`, a partir de `docs/videos/`:
- fluxo A: `gravar.mjs recordista --fps 20` e depois `duelo --fps 20`; logs `g_rec.log`, `g_duelo.log`;
- fluxo B: `gravar.mjs cerebro --fps 24` e depois `abertura --fps 24`; logs `g_cer.log`, `g_aber.log`.
Os logs estão em `/tmp/claude-1000/-home-felipe-faculdade-periodo6-sistemasEvolutivosAplicadosARobotica/4b7e8434-a841-453c-86b9-e36fe2cef1c3/scratchpad/`. Às ~19h50 de 02/12: recordista no quadro 192/460 (~13 s por quadro com a máquina carregada), cérebro 336/864 (~8 s). Estimativa: cerca de 3 h para os quatro. Cada um termina com a linha `pronto: <arquivo>` no log e grava `docs/videos/{recordista,duelo,cerebro,abertura}.mp4` (ffmpeg com `+faststart`; um MP4 interrompido fica sem `moov` e inválido: apagar e regravar).

## O que falta
1. Esperar (ou, se a máquina caiu de novo, relançar) as 4 gravações. Relançar: `cd docs/videos && nice -n 10 node gravar.mjs <alvo> --fps 20` (alvos: recordista, duelo, cerebro, abertura; `--max N` grava só N quadros; `--out` muda o arquivo). Pré-requisitos: servidor `python3 -m http.server -d web 8765` no ar, Node 22, `ffmpeg`, `chrome-headless-shell` do Playwright. Cada alvo espera as simulações ficarem prontas (até 15 min) antes de filmar.
2. Conferir cada MP4: `ffprobe -v error -show_entries stream=width,height,r_frame_rate,nb_frames,duration -of default=nw=1 arq.mp4` (esperado 1280x720; recordista 23 s, duelo 27 s, cérebro 36 s, abertura 24 s) e olhar alguns quadros: `ffmpeg -i arq.mp4 -vf "select='eq(n,10)+eq(n,200)+eq(n,400)',tile=3x1,scale=1800:-1" -frames:v 1 out.png`. Alvos nunca testados de ponta a ponta: **duelo** (3 bichos na pista 5: TR 6174, TR0 13024, CF_cerebro 10161) e **abertura** (`?video=1`, `window.__inicio`); o teste curto do recordista funcionou (100 quadros, contagem 3-2-1 corrigida para não reiniciar a animação CSS) e o do cérebro funcionou em fotos (quadros 60 e 149).
3. Commit: `git add docs/videos/*.mp4 && git commit -m "Site: vídeos (...)" -- docs/videos` e um `docs/videos/LEIAME.md` curto (o que cada vídeo mostra e que a simulação é a de verdade, quadro a quadro).
4. Teste em celular de verdade e em GPU real, Firefox/Safari: nada disso foi feito (só emulação do headless; o headless usa SwiftShader e não dá fps). A corrida e o Cérebro dependem de a máquina simular perto do tempo real: o corpo de 500 voxels com cérebro pode ficar em câmera lenta (a página avisa).
5. Opcional: registrar no DIARIO e no roadmap (§14 do PROJETO_TECNICO) os itens do site; não fiz para não conflitar com os outros Coders.

## Armadilhas
- Não rodar o navegador headless em muitas abas ao mesmo tempo com a máquina carregada: o main thread trava e o CDP não responde (uma captura ficou 7 min parada).
- Limpar sobras: `rm -rf /tmp/cdp-*` e matar `chrome-headless-shell` órfãos por PID.
- `web/viewer/data/index.json` modificado e `analysis/__pycache__/` não rastreado não são meus: não commitar.
- Texto das cartas (`cartas.json`) é editorial; o verificador barra números de desempenho nelas.

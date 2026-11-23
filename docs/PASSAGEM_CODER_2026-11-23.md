Etapa 5 fechada (WASM com pista e com a chave `falloff`). As etapas 1 e 2 estão com o código pronto e a medição de calibração rodando, então só a parte do código dessas duas está fechada. Não houve commit, e não usei a GPU.

**Etapa 5, ao vivo (WASM) com pista e com queda radial**
- **Pista no modo ao vivo:** `LiveCreature(genoma|preset, grade, duração, trackSeed, trackSpec)`, com `trackSeed` 0 = planície e > 0 = a pista da semente. A `TrackSpec` calibrada entra na etapa 3. O cabeçalho traz o terreno no formato dos replays, e o visualizador já o desenha. O resultado traz `obstacles` e `maxComX`.
- **Queda radial:** o `genese-live.wasm` e o `.mjs` em `web/viewer/wasm/` foram recompilados e ficam no repositório, porque o anterior simulava outro corpo.
- **Site:** `live_worker.js`, `main.js` e `index.html` ganharam a caixa "pista" (vazia = a pista do próprio replay; `?track=N` na URL).
- **Teste:** `tests/determinism_wasm.sh` agora tem 4 casos, todos idênticos bit a bit ao nativo (8 s, 2 genomas de `runs/p5B_s1`):
  1. planície;
  2. os mesmos genomas com `"falloff":8` injetado, conferindo que o corpo muda;
  3. pista de semente 7;
  4. o `LiveCreature` do módulo do site (`tests/live_wasm.mjs`) dá a mesma nota com 17 dígitos que o nativo nos três casos.
- **Busca da string `falloff` no `.wasm`:** a sugestão da revisão não serve como teste. O compilador transforma as chaves curtas em constantes de 64 bits no código, e "bilateral" e "ampFixed" também dão 0 ocorrências. O teste funcional (caso 4) é o que pega um `.wasm` velho.
- **Não verificado visualmente:** a página carrega e o worker baixa o módulo, mas o `chrome-headless-shell` tira a foto antes de a simulação ao vivo terminar. O que conferi foi nota e cabeçalho com terreno, no Node, que usa o mesmo módulo do navegador.
- **Não feito:** o desenho das raias (várias `LiveCreature` na mesma pista) é trabalho de interface, e o núcleo já permite.

**Etapas 1 e 2, calibração e parede (código pronto, dados em andamento)**
- **Código novo:**
  - `genese-trackcal`, com o critério 80% → 10% sobre a mediana de 8 campeões do E2 (2 estáveis por braço, regra em `analysis/trackcal_corpos.py`) mais lagarta e quadrúpede só nos gráficos;
  - `makeSingleObstacle` e `makePit` em `terrain.*`, `VoxelGrid::rotatedY90`, e a sonda `core/eval/terrain_probe.*`.
- **Rotação:** é escolhida na planície, e cada combinação de corpo e tamanho roda com K = 5 perturbações de frequência. O caso do poço de 1 m já está incluído.
- **Análise:** `analysis/trackcal.py` produz a tabela e os gráficos em `docs/figuras/`, e foi testada só com dados sintéticos.
- **Testes:** `genese-tests` com 3.628 verificações e 0 falhas, incluindo rotação, pistas de um obstáculo, e o abuso da parede e do poço com lagarta e quadrúpede (nenhum ficou pendurado, passou ou escapou).
- **Medição real:** ~1.340 simulações em 1 thread a `nice` 10, pelo `runs/trackcal/genese-trackcal`, retomável. Tinha 245 das 1.200 de obstáculos quando fechei esta etapa. Com a CPU disputada pela S2-f e pelas rodadas da fase 3 cada simulação leva ~30 s, então faltam ~1,5 h. Quando terminar, rodo a análise, registro a tabela no DIARIO e fixo o `TrackSpec` calibrado, com início plano de 1,5 m.

**Pergunta:** posso começar a etapa 3 (pista por geração) enquanto a calibração termina? O `TrackSpec` entra no código como parâmetro e os números calibrados são preenchidos depois.

Entrada de hoje no `docs/DIARIO.md`: etapa 5 (a de 1+2 sai quando houver dados). Para commitar esta etapa, os arquivos são `wasm/live.cpp`, `web/viewer/{live_worker.js,main.js,index.html,wasm/*}`, `apps/detcheck/main.cpp`, `tests/determinism_wasm.sh`, `tests/live_wasm.mjs` e o DIARIO. Os arquivos das etapas 1 e 2 (`apps/trackcal`, `core/eval/terrain_probe.*`, `core/physics/terrain.*`, `core/body/voxel_grid.*`, `analysis/trackcal*.py`, `experiments/trackcal_corpos.txt`, `CMakeLists.txt`, `tests/test_core.cpp`) podem ir no mesmo commit ou esperar os dados.
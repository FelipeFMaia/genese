# Relatório do Coder — sentidos e cérebro (controle de nível 2), 2026-11-27

> Especificação: `docs/PLANO_SENTIDOS_2026-11-27.md` (§8). Código anterior ao trabalho: tag `antes-sentidos`.
> Rótulos: **[VERIFICADO]** = rodei e copiei o número; **[INFERÊNCIA]** = escolha ou raciocínio meu; **[NÃO TESTADO]**.
> Decisões de código que o plano não trazia estão no fim de cada etapa e no `docs/DIARIO.md` (entrada de 27/11).

## E1 e E2 — matemática, genoma, sentidos, cérebro e avaliação na CPU

Commit único para as duas (o código de uma depende do da outra: o operador de mutação do genoma chama o cérebro, que lê a física).

### O que mudou
- `core/control/brain_spec.hpp` (novo): `BrainSpec` (visão 61 × 5 cm, 3 convoluções + densa → 12; rede por voxel 50 → 32 → 17; período 4 quadros; escalas dos sentidos; máscaras de ablação), `layout()` com o mapa dos pesos, presets `complete()` (3.169 genes) e `medium()` (1.213). `columns != 1` dá erro explícito em `check()`.
- `core/control/brain_math.hpp` (novo): `GENESE_HD`; cópias LITERAIS de `det::sin/exp/tanh` (`bsin`, `bexp`, `btanh`); convolução 1D com zeros na borda, max-pooling, densa; `visionForward` (paralelizável por tid/nt); `computeFrame` (referencial do corpo e 8 sentidos globais); `localSenses`; `voxelDecide`. É o mesmo arquivo que roda na CPU, no WASM e na GPU.
- `core/control/senses.{hpp,cpp}` (novo): `BrainStatic::build` (vizinhos de face, identidade, α e β do ajuste afim de Müller 2005, M⁻¹ 3×3 em double) e `reduceFixed` (256 faixas + árvore fixa).
- `core/control/brain.{hpp,cpp}` (novo): `BrainRuntime` (mensagens em buffer duplo, memória, δ antigo/novo, lesões para a análise), `beforeFrame` (o protocolo de um quadro), `brainInit`, `brainMutate`, `brainMedian`.
- `core/control/open_loop.hpp`: `scaleWithDelta` (s = 1 + A·rampa·clip(sen + δ, min(−1, sen), max(1, sen))). `scale()` intocada.
- `core/physics/soft_body.*`: ramo novo (`setMuscleDelta`; interpolação linear do δ nos 160 sub-passos) em `updateMuscleScales`; sem cérebro, a linha antiga; `Topology` ganhou a posição/material/fase de cada voxel e as dimensões da grade.
- `core/genome/cppn.*`: `Genome::brain`/`brainSpec`; JSON com bloco `"brain":{"version":2,...}` só no fim e só quando existe; o leitor RECUSA versão desconhecida, bloco truncado ou nº de genes errado; `MutationRates::bodyShare/brainShare`; `varyGenomeSeparated` com 3 partes pelo MESMO `u = rng.uniform()`.
- `core/eval/creature.hpp` (novo): a fábrica única `makeCreature` / `evaluateCreature`. `controllerFor` (neat.hpp) agora ENCERRA o programa (código 3) se o genoma tem cérebro: os avaliadores que não o suportam (zoo, inspect, reeval, trackcal, medicao_caos) dão erro em vez de avaliar cego.
- `core/eval/evaluate.*`: `Evaluation`/`evaluate` aceitam um `BrainRuntime*` opcional.
- `core/evo/neat.*`: `EvoConfig::brainOn/brainSpec/fixedBody/fixedBodyGenome`; cérebro mudo em `makeRandom` (fluxo PCG32 separado: semente da rodada, fluxo = id); mediana na síntese; população inicial do corpo fixo; `evaluateOne` e `robustNotes` pela fábrica.
- `apps/detcheck`: `--make-brain` e `--brain-scale` (geram genomas com cérebro ativo para os testes); `tests/determinism_wasm.sh`: caso (7).
- `tests/test_core.cpp`: 5 testes novos (`testBrainMath`, `testBrainGenome`, `testBrainSenses`, `testBrainMute`, `testBrainSafety`).

### Testes e números [VERIFICADO]
- `genese-tests` completo: **5039 verificações, 0 falhas** (antes: 4377, 0 falhas).
- **T1**: 1,02e6 entradas (mais 20 mil em ±800 e 21 especiais): **0 diferenças bit a bit** entre `bsin/bexp/btanh` e `det::sin/exp/tanh`; contagens 976 + 2.193 = 3.169 e 436 + 777 = 1.213; σ efetivo da mutação de 0,0115 a 0,2652 (esperado em [0,01; 0,3]); a mutação altera 3.169 de 3.169 pesos.
- **T6**: JSON com cérebro, ida e volta byte a byte; **o JSON sem cérebro é idêntico byte a byte ao de antes: 25 de 25 genomas reais de `runs/TR_s12/population_g000.jsonl`**; versão 3 e bloco truncado são recusados; proporções corpo/ritmo/cérebro de 400 filhos = 201/104/95; sem cérebro, corpo = (u < 0,5) exatamente; `brainShare = 0` nunca muta o cérebro; `bodyShare = 0` nunca muta o corpo; **a geração 0 com cérebro tem os mesmos genomas (sem o bloco) e as mesmas notas que a sem cérebro**.
- **T2**: Σα·X = e_x e Σβ·X = e_y com erro < 1e-12 (lagarta, quadrúpede, bloco); vizinhos simétricos pelo lado oposto e contados por força bruta; h, rumo e velocidade do CM corretos para nuvens giradas em 0°, 30°, 90°, 180°, 270° e esticadas em x; a cerca de 10 cm a 1 m aparece nos índices 50 a 52 da faixa; virado 180° vê a faixa invertida; virado 90° vê a faixa constante; o buraco satura em −1; tato 0,5 (apoiado), 0 (no ar e sobre o buraco), estiramento 0,1 para 10% de esticada e saturando em 1.
- **T3 (CPU)**: no teste da suíte, 6 s; **rodado também a 20 s (`GENESE_T3_DURATION=20`): 24 de 24 idênticos, 63 verificações, 0 falhas** (hashes na saída do teste). A suíte inteira usa 6 s para ficar rápida.
- (detalhe do T3): lagarta, quadrúpede e 2 genomas do TR_s12 × (planície, pista calibrada espelhada, pista plana espelhada) × (cérebro mudo completo, mudo médio): **24 de 24 comparações com hash das posições, nota, validade e velocidade máxima idênticos ao cego**. Um cérebro com saída não nula muda o movimento (controle).
- **T9**: veja o item "achado" abaixo.
- `tests/determinism_wasm.sh` (20 s → 8 s, `BUILD=build-coder WASM_BUILD=build-wasm-coder`, ~5 min): todos os casos antigos idênticos nativo × WASM e o NOVO caso (7), **cérebro ativo na pista espelhada calibrada com a regra V2, idêntico bit a bit** (e o cérebro muda o resultado).

### Achados e decisões [INFERÊNCIA]
1. **Amostragem sobre a borda da célula** [achado]: com o centro de massa em x = 0 exato, as 61 amostras caem exatamente nas bordas das células de 5 cm; `floor` decide por arredondamento, e a faixa de um corpo parado em x = 0 na pista espelhada não é simétrica. É irrelevante em movimento (o CM nunca está exatamente em múltiplo de 5 cm) e igual na CPU e na GPU, e o plano pediu "no centro de cada passo" só como argumento. Deixei como está (mudar mudaria a definição dos sentidos); o teste verifica a simetria do PERFIL.
2. **Energia criada com o cérebro ativo (T9)** [achado, pendência]: o balanço E − E0 − W é ≤ 0 na lagarta (−0,015 J) mas, no quadrúpede (ossos + pernas de 1 voxel), o cego já cria 0,49 J (0,4% de max E). Com cérebro de saída aleatória: escala 0,3 → pior de 3 sementes 0,68 J (0,7%); escala 1,0 → 2,56 J (3,4%); escala 3,0 → até 3,08 J (4,6%). O limite do teste é 1 J na escala 0,3 (o dobro do cego); as maiores escalas só são reportadas. Não é energia "grátis" de ordem grande (3 J em 8 s num corpo de ~20 kg), mas é maior que a do cego: **o detector de ganho do centro de massa e a validação em pistas inéditas continuam sendo a defesa**. Risco R7 do plano segue aberto.
3. A identidade por posição usa as dimensões da grade (2·(g+0,5)/N − 1), como as entradas da CPPN.
4. "Frente" = ĥ horizontal; "cima" = o eixo y do mundo nas velocidades; o equilíbrio usa u = F·e_y normalizado projetado na frente e no lado (2 números, como no plano): um bicho de cabeça para baixo tem u·frente = u·lado = 0 e não se distingue de em pé por esses dois números [limitação do desenho do plano].
5. `controllerFor` com `exit(3)` como guarda central é escolha minha (o plano pedia "erro explícito").

## E3 — evolução e ferramentas

### O que mudou
- `apps/evolve/main.cpp`: `--brain completa|media`, `--brain-share P`, `--brain-mask vision|senses`, `--fixed-body genoma.json` (cópias do genoma, `bodyShare = 0`, sem imigrantes e sem genocídio, `brainShare = 0,5` com cérebro). Todas exigem `--selection afpo` (senão erro). `config.txt`: só com as opções, as linhas `brainOn`, `bodyShare`, `brainShare`, `fixedBody*` (arquivo e md5) e o `BrainSpec` inteiro (`brain.*`); sem as opções o `config.txt` é o de sempre. `writeGenomeReplay` passa pela fábrica.
- `core/evo/run_config.hpp`: lê as linhas do cérebro (ausente = desligado).
- `analysis/terreno_cpu.cpp`: pela fábrica (genomas com cérebro) e `--lesao visao,tato,mensagens,delta` (lesões do plano §5.6, só na CPU).
- `experiments/portao_prefixo_sentidos.sh` (novo): compara `log.csv` (sem `seconds`), `lineage.csv`, `audit.csv` e as populações g000 a g040 com as de uma rodada antiga; imprime os md5.
- Filas preparadas (NÃO lançadas), na E6: `experiments/sentidos_{piloto,CO,CF,ABL}_jobs.txt`; os 3 corpos do CF em `experiments/sentidos_corpos/`.

### Portão 1 (GPU, executável da E3, md5 `c0344930f1389eeb0b75b2cc0317325c`; cérebro DESLIGADO) [VERIFICADO]
Linha de comando exata da TR_s12 (e da TR0_s12 com `--track-spec flat`) com `--gens 41 --save-pop-at 0,10,20,30,40`, as duas ao mesmo tempo na GTX 1050:
- **TR_s12: PASSOU** — `log.csv` sem `seconds` (md5 78f610f6), `lineage.csv` (cf75b216), `audit.csv` (518b7583) e as populações g000 a g040 (d006f01c, 863c5e36, baf2c41d, 4d3f8069, dbbcf043) **byte a byte iguais** às de `runs/TR_s12`; a população final = a g040.
- **TR0_s12: PASSOU** — log c3b6d125, lineage f11d0c80, audit eade14de; populações a12498da, 78773aa6, f78ae246, 1918e2df, e34860a9, todas iguais.
- `config.txt` das duas: igual ao da rodada antiga fora de `name`, `gens`, `savePopAt` e da proveniência (diff vazio).

## E5 — WASM e visualizador

### O que mudou
- `wasm/live.cpp`: `LiveCreature` monta a criatura pela fábrica (`makeCreature`) e guarda o `BrainRuntime`; novos métodos embind `hasBrain()`, `brainState()` (Float32Array: rumo, centro de massa, chão sob o CM, passo e nº de amostras, a faixa de visão de 61 números e o δ de cada voxel) e `setLesion(máscara)` (1 visão de pista plana, 2 tato, 4 mensagens, 8 δ = 0). O cabeçalho ganhou `"hasBrain"`.
- `web/viewer/live_worker.js`: manda, junto de cada quadro, o estado do cérebro; **cede a vez a cada lote** (antes o laço de simulação nunca cedia, e uma mensagem de lesão não teria como chegar); aceita `{type:'lesion', mask}`.
- `web/viewer/main.js` e `index.html`: a faixa de visão é desenhada no chão à frente e atrás do bicho ("o que ele vê": cada ponto na posição da amostra, à altura real do chão + o valor sentido; cinza = plano, laranja = mais alto, azul = mais baixo); o músculo acende pela contração EFETIVA (a mesma conta de `scaleWithDelta`) e ganha um tom ciano proporcional a |δ| (o desvio do ritmo); caixa "lesão da visão" (só aparece com cérebro; `?lesion=1` liga já na largada). A TrackSpec e a regra do detector do modo ao vivo vêm do replay (pista espelhada = calibrada-espelhada + V2; `?spec=` e `?rule=` forçam).
- `web/viewer/wasm/genese-live.{mjs,wasm}` recompilados (Emscripten, `build-wasm-coder`).

### Verificações [VERIFICADO]
- **Nota do navegador = nota gravada**, com cérebro ativo na pista calibrada espelhada (regra V2, via o mesmo módulo `genese-live.mjs`, no Node): genomas de `runs/p5B_s1` com cérebro de saída aleatória, 8 s: nota 1,0176244152748231 e 0,16543392273504362, `obst` e `maxx` **idênticos bit a bit** ao nativo. No navegador (chrome-headless-shell), o visualizador mostra "1.00 m (ao vivo) ✓ igual ao gravado" para o replay de 10 s do genoma com cérebro (nota gravada 0,99766707946322586).
- **Foto**: `docs/figuras/sentidos_visualizador.png` (modo ao vivo, ?t=6, cérebro de teste; mostra o músculo com brilho, os pontos da faixa de visão no chão e a caixa "lesão da visão"). [NÃO TESTADO] o clique na caixa de lesão no navegador (só a mensagem ao worker e `setLesion` no C++ foram escritos; a lesão em si foi testada na CPU).

## E4 — GPU

### O que mudou
- `gpu/brain_gpu.cuh` (novo): `brainKernel` (um bloco de 256 threads por criatura, em **double**, memória compartilhada ~34 KB própria; o kernel da física não ganhou nenhum `__shared__`), `DeviceBrain` (buffers em memória global: pesos, vizinhos, identidade, estado recorrente em dois buffers, δ antigo/novo; recusa — exceção — lote com `BrainSpec` diferentes), `brainMathKernel` (teste da matemática na GPU). Usa as MESMAS funções `GENESE_HD` de `brain_math.hpp` e a mesma ordem de redução (256 faixas + árvore fixa).
- `gpu/physics_gpu.cuh`: `Batch::deltaOld/deltaNew` (nullptr = o músculo de sempre), `Common::brainSub0/brainTotal` e `muscleScaleB` (os três kernels de física usam; sem cérebro chama a mesma `muscleScaleAt` de antes).
- `gpu/gpu_eval.cu`: monta o `DeviceBrain` e lança `brainKernel` no início de cada período (`(f−1) % period == 0`), antes da física, na mesma fila. Sem nenhum bicho com cérebro no lote, nada muda.
- `gpu/sim_batch.cu` (`genese-gpu-proto`): CPU de referência e GPU (double e float; por mola, por voxel e cada-ponto) com cérebro; `--brain-math` (T1 na GPU), `--mute-test` (T3 na GPU e T8). `genese-gpu-check` já funciona com genomas com cérebro (passa por `Evolution::evaluateOne` e `gpu::evaluateIndividuals`).

### Resultados [VERIFICADO]
- **T1 na GPU** (`genese-gpu-proto --brain-math`): 1.100.023 entradas (sen, exp e tanh): **0 diferenças bit a bit** contra `det::` no hospedeiro.
- **T3 na GPU** (`--mute-test`, 20 s, 6 genomas do TR_s12 g040 com cérebro mudo, pistas de semente 7 e 9 do `config.txt` da TR_s12; e um lote de 48): cérebro mudo = cego, **6/6 e 48/48 idênticos em double (por mola) e em float (cada-ponto, coordenadas locais)**, hash das posições finais.
- **T4** (CPU double = GPU double, bit a bit): 4 criaturas (genomas da TR_s12 g040 com cérebro ativo, saída aleatória escala 1,0) × 3 pistas (sementes 7, 8, 9; `config.txt` da TR_s12; 20 s): **12/12 IDÊNTICAS**. (A formulação por voxel e a cada-ponto em double divergem da CPU por ordem de soma, como já era antes do cérebro; só a "por mola" é bit a bit.)
- **T5** (float × double): 50 genomas da TR_s12 (g030 e g040) × 5 pistas do banco (250 simulações) pelo `genese-gpu-check --bank 5 --config runs/TR_s12/config.txt`, com cérebro de saída aleatória (σ = 0,1·√(3/fan_in)) e os MESMOS 50 sem cérebro:
  - concordância de validade GPU × CPU: **246/250 = 98,4%** com cérebro e **246/250 = 98,4%** sem (critério ≥ 95%);
  - mediana do erro relativo da nota (ambas válidas): **0,048 com cérebro × 0,033 sem = 1,45×** (critério ≤ 2×); média 0,50 × 0,93 e p90 0,84 × 1,25 (o cérebro de escala pequena não piorou a cauda).
  - [NÃO TESTADO] escalas maiores de saída (o `b03`, σ = 0,3, foi lançado como extra; ver o fim do relatório).
- **T8** (custo): `genese-gpu-proto --mute-test`, GPU float cada-ponto, lote de 48 criaturas, 20 s, alternando cego e com cérebro no mesmo lote (média de 3, com a GPU dividida com outras rodadas): **cego 56,12 s × com cérebro 59,08 s por lote = +5,3%** (orçamento do plano: +15%; estimativa do plano: +4%). Na CPU o custo medido é ruidoso (a máquina estava com ~10 processos): 9,8 a 15,4 s cego e 10,9 a 13,9 s com cérebro, para 20 s num corpo de 216 voxels (a nota é idêntica: 4,3778 m).
- **Portão 2** (GPU, executável congelado `runs/bin_sentidos/genese-evolve-gpu`, md5 `500b09191e63c2829a6aecb5c982e7a9`; cérebro LIGADO e MUDO: `--brain completa --brain-share 0`; linha exata da TR_s12; 11 gerações; populações comparadas SEM o bloco do cérebro): **PASSOU** — `log.csv` sem `seconds` (md5 5a899ad5), `lineage.csv` (44209355), `audit.csv` (6593387a) e as populações g000 (d006f01c) e g010 (863c5e36) idênticos aos de `runs/TR_s12`.
- **Portão antigo** (`experiments/portao_identidade.sh`, 40 gerações na planície, config da LG_lim com `--robust-record 3`, semente 12, contra o congelado `runs/bin_fase3/genese-evolve-gpu`; executável da E3): **PASSOU** — `log.csv` (sem `seconds`) idêntico (40 linhas) e `lineage.csv` (e0f6ac5b), `audit.csv` (b683582c), `best.jsonl` (61c87eca), `population.jsonl` (8974f6f6) e as populações g000, g010, g020, g030, g039 byte a byte iguais; `config.txt` igual fora da proveniência.
- Estes portões (1 e antigo) rodaram com o executável da E3 (md5 `c0344930…`); a E4 mexeu no kernel da física (só o ponteiro do δ), então o **portão 1 da TR_s12 foi refeito com o executável da E4** (ver a seção E4).
- `genese-tests` (suíte completa): 5039 verificações, 0 falhas (rodada na E2; a E3 não mexe no núcleo de simulação).
- **Portão 1 refeito com o executável da E4** (`runs/bin_sentidos/genese-evolve-gpu`, md5 `500b09191e63c2829a6aecb5c982e7a9`, cérebro DESLIGADO, linha exata da TR_s12, 41 gerações): **PASSOU** — `log.csv` (78f610f6), `lineage.csv` (cf75b216), `audit.csv` (518b7583), populações g000 a g040 (d006f01c, 863c5e36, baf2c41d, 4d3f8069, dbbcf043) e a população final, byte a byte iguais às de `runs/TR_s12`. Ou seja, o ponteiro do δ nos kernels da física não mudou nenhum bit do caminho cego em float.
- **T8 por geração** (execução real na GPU, configuração da TR_s12, semente 12, 10 gerações, cada uma sozinha na GPU; a CPU estava com a suíte de testes): **com cérebro ativo (`--brain completa`, 25% das mutações de cérebro) 37,4 s/geração (493 simulações, 1,32/s) × sem cérebro 34,6 s/geração (493 simulações, 1,43/s) = +8%** (orçamento: +15%). Fumaça da evolução com cérebro ativo na GPU: roda, as origens saem como "mutação (cérebro)" (20 filhos em 10 gerações), 23 simulações inválidas contra 18 do cego (mesma ordem; o piloto aplica o critério ≤ 2×).
- Suíte final `genese-tests` (código final, depois de todas as etapas): **5039 verificações, 0 falhas**.
- **T5 extra** (σ = 0,3 na saída): concordância de validade 249/250 = 99,6%, mediana do erro 0,031 (≤ 0,033 do cego).

## E6 — congelar e preparar as filas (nada lançado)

- `runs/bin_sentidos/` (não versionado; `runs/` não vai para o git): `genese-evolve-gpu` (o MESMO binário dos portões da E4, md5 `500b09191e63c2829a6aecb5c982e7a9`), `genese-gpu-check`, `genese-gpu-proto` e `libgenese_core.a` (a biblioteca para o `analysis/terreno_cpu.cpp`). **md5 em `experiments/sentidos.md5`** (versionado). O `genese-gpu-proto` congelado é o do código final (com `--mute-test`/T8).
- Filas (a primeira linha de cada uma é `GATE md5sum --status -c experiments/sentidos.md5`; lançar com `BIN=runs/bin_sentidos/genese-evolve-gpu nohup experiments/fila.sh <arquivo> 2`; conferi o formato com um verificador: o nome de cada linha bate com o `--name`):
  - `experiments/sentidos_piloto_jobs.txt`: `SENS_p11_completa` e `SENS_p11_media` (semente 11, 100 gerações; linha do TR_p11 + `--brain`), com a regra de ida-ou-não e de escolha do tamanho do plano §5.2 no cabeçalho.
  - `experiments/sentidos_CO_jobs.txt`: `SENS_s12` e `SENS_s13` (540 gerações, linha exata do TR + `--brain completa`; `SENS_s14` comentada).
  - `experiments/sentidos_CF_jobs.txt`: corpo fixo, 3 corpos × (CF-cego, CF-cérebro), 400 gerações, semente 100 + s; os 3 genomas (ids 5715, 11986, 14494, extraídos das populações da TR_s12, s13 e s14) em `experiments/sentidos_corpos/`.
  - `experiments/sentidos_ABL_jobs.txt`: ablações CF-sem-visão e CF-sem-sentidos (`--brain-mask vision|senses`), mesmos corpos e sementes.
- `experiments/sentidos_analise.sh`: **confere o md5**, compila `terreno_cpu` contra a biblioteca congelada e roda as condições intacto/visao/tato/mensagens/delta (as lesões do plano §5.6) numa população com cérebro. Testado (CPU, 2 genomas de uma rodada de fumaça, pista 40 do banco): o genoma com cérebro ativo muda de nota em cada lesão (0,927 intacto, 0,731 visão, 1,822 tato, 0,356 mensagens, 0,066 δ = 0), o de cérebro mudo não muda em nenhuma (0,854 em todas), como deve ser.
- `--brain media` e as máscaras `--brain-mask vision|senses` rodam (fumaça na CPU de 4 gerações); `--fixed-body` + CF-cego/CF-cérebro rodam (6 gerações; a silhueta fica uma só em toda a linhagem; só mutação de ritmo e, no CF-cérebro, de cérebro).

## Pendências e riscos [para o orquestrador]
1. **A régua da §5.7 ainda precisa da aprovação do Felipe antes de lançar qualquer fila** (plano §5.1 item 5). Nada foi lançado.
2. **T9 (energia criada)** com cérebro de saída grande no quadrúpede (até 3,1 J em 8 s; cego 0,49 J): reportado, o limite do teste é 1 J na escala 0,3. A defesa continua sendo o detector V2 e a validação em pistas inéditas (R7).
3. **Sentidos [limitações do desenho do plano]**: o equilíbrio (2 números) não distingue "de cabeça para baixo" de "em pé"; a visão é só 1D (a grade 2D dá erro explícito).
4. **Não testado**: o clique na caixa de lesão no navegador; o `b03`... (feito, ver E4); o WASM com cérebro a 20 s (o caso do `determinism_wasm.sh` foi rodado a 8 s e o ao vivo no Node a 8 s); as máscaras de ablação só têm a fumaça de execução (sem teste unitário de efeito); CPU com cérebro: custo medido ruidoso.
5. A `web/viewer/data/index.json` modificada (pré-existente) **não foi commitada**.
6. Lição de processo: os portões na GPU dividiram a placa e a CPU com a suíte de testes e a análise T5 (250 simulações em CPU), então os tempos por geração de execuções diferentes não são comparáveis; o T8 foi medido com execuções alternadas no mesmo lote.

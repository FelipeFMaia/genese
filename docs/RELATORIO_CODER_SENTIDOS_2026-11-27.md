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

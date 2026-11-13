# Mapa do repositório para agentes (Gênese)

> Para trabalhar sem ler o repositório inteiro. Conferido no código em 2026-11-12 (commit `f652b26` + mudanças locais). Os números de linha são aproximados: confira com `grep -n` antes de editar. **`gpu/physics_gpu.cuh`, `gpu/gpu_eval.cu`, `gpu/gpu_eval.hpp`, `gpu/sim_batch.cu` e `gpu/check_eval.cpp` estão EM MUDANÇA** (o Coder está portando o terreno); o que aparece aqui sobre eles vale para o `HEAD`.
> Regras do projeto: comentários em português; determinismo bit a bit entre CPU e WASM; nenhuma redução de escala (10³, 20 s, 500 gerações) sem aprovação do Felipe; registrar decisões em `docs/DIARIO.md`.

## 1. Arquivos e funções-chave

**Matemática (`core/math/`)**
- `detmath.hpp`: `det::sin` :41, `cos` :60, `exp` :68, `log` :96, `tanh` :119. Use **sempre** estas no lugar da libm, na física e na CPPN. `sqrt` e `floor` da STL são exatas (IEEE) e podem ser usadas.
- `rng.hpp`: `class Rng` :23 (PCG32, com semente e fluxo). Nunca `rand()` nem as distribuições da STL.
- `rotation.hpp`: extração de rotação e `rotationBetween` :67 (usadas nas métricas). `vec3.hpp`: `Vec3`.

**Física (`core/physics/`)**
- `params.hpp`: `SimParams` :23 (voxel de 0,1 m e 1 kg; rigidez mole 4e3, músculo 8e3, osso 1,5e5; `stiffVolume` 3e8; `muscleAmplitude` 0,20; `frameDt` 1/60; `substeps` 40; **`damping` 0,8 s⁻¹ global**; `jacobiIterations` 2; `settleTime` 0,5; `rampTime` 0,25; `maxSpeed` 25; `minVolumeRatio` 0,15). `WorldParams` :79 (gravidade, μs = 1, μd = 0,8, terreno opcional). `worldByName` :90 (`plains`, `ice`: μs 0,08 / μd 0,05; `moon`: g = 1,62). `trackWorld(seed)` :101.
- `soft_body.cpp`: construtor `SoftBody(grid, params, ctrl)` :132 (pontos, molas, voxels); `updateMuscleScales` :322; `solveJacobi`/`jacobiIteration` :398/:403 (Euler implícito, molas e volume num bloco só); `solveGround` :508 (chama `solveTerrain` se houver terreno); `solveTerrain` :561 (contato de cima ou de parede, por ponto); `stepFrame` :598 (predição → músculos → Jacobi → chão → velocidade com amortecimento); `exportTopology` :630 (para a GPU); `countContactRegions` :712 (os "pés").
- `terrain.hpp/.cpp`: `Terrain` :39 (perfil H(x) em células de 5 cm, igual em toda a largura); `TrackSpec` :59 (faixas dos obstáculos, **ainda não calibradas**); `makeTrack(seed)` terrain.cpp:45 (degrau, cerca, buraco a −1 m, lombadas; dificuldade cresce com x).

**Corpo e genoma**
- `core/body/voxel_grid.cpp`: `keepLargestComponent` :24, `dropToFloor` :74, `bilateralSymmetry` :99, `sameAs` :123. `presets.hpp`: lagarta, quadrúpede e bloco feitos à mão.
- `core/genome/cppn.hpp`: 5 entradas (x, y, z, d, bias) e 5 saídas (presença, mole, osso, músculo, fase) :50–51; `MutationRates` :104; `class Genome` :119 (campos `frequency`, `amplitude`, `amplitudeFixed`, `separated`, `bilateral`); `BodySpec` :213 (`resolution`, `minFill`, **`centerFalloff`, que NÃO vai no genoma**).
- `core/genome/cppn.cpp`: `activate` :51; `Genome::random` :166; operadores `op*` :192–263; `mutateOne` :286; `crossover` :315; `toJson`/`fromJson` :362/:383 (17 dígitos); `expressBody` :490 (CPPN em cada célula → espelho se `bilateral` → presença − falloff·d² → argmax de material → fase = π·tanh → maior componente → chão → piso de tamanho); `varyGenome` :~533 (mutação `small` repetida até mudar); `randomViableGenome`; `sameMaterials` :579; `varyGenomeSeparated` :587 (corpo **ou** ritmo; `bodyChanged` = algum voxel trocou de material).
- `core/control/open_loop.hpp`: `OpenLoopController` :21 (s = 1 + A·rampa·sin(2πft + φ)).

**Avaliação (`core/eval/`)**
- `evaluate.hpp`: `EvalResult` :45; `class Evaluation` :74 (um quadro por `step()`; usada pelo WASM).
- `evaluate.cpp`: o construtor :35 (forma de repouso); `step` :53 (métricas, anti-trapaça: NaN, velocidade > 25 m/s a cada quadro, volume < 15% a cada 6 quadros); `finish` :128 (nota = deslocamento horizontal do centro de massa de 0,5 s até o fim, em qualquer direção; **com terreno, avanço em +x, com recuo = 0**; retidão, tempo no ar, pés, capotado, custo de transporte).

**Evolução (`core/evo/`)**
- `neat.hpp`: `EvoConfig` :58 (operadores do professor: `variableMutation`, `predationSynthesis`, `predationRandom`, `genocide`, com paciências :85–92; `selection`; `afpoProtection`; `afpoRandomPerGen`; `batchEvaluator` :117); `Individual` :124 (`age`, `energy`, `origin`, **sem id do pai**); `class Evolution` :154.
- `neat.cpp`: `stampRunGenes` :19 (grava `bilateral` e a força fixa no genoma); `evaluateOne` :26; `applyCosts` :41 (no AFPO não desconta nada: a energia é objetivo); `evaluateAll` :55 (lote da GPU; se ele falhar ou recusar → CPU); `makeRandom` :82; `synthesize` :112 (consenso por inovação); `speciate`/`reproduce` :228/:260 (AG NEAT; `newGeneration` só aqui, :289); `run` :339; `paretoSelect` :433; **`runAfpo` :469** (filhos :495–509, imigrante :510, Pareto :523, síntese e genocídio **depois** do Pareto :527–551, recorde e mutação variável :557–567).
- `map_elites.cpp`: `insert` :19, `run` :39, `writeArchiveJson` :107 (o modo zoológico ainda não usa o AFPO).
- `core/io/replay_writer.cpp`: replays JSON e `writeReplayIndex` :85.

**Aplicativos (`apps/`)**: `evolve` (AG e AFPO; cabeçalho :1–20 lista as opções), `zoo` (MAP-Elites), `inspect` (reavalia um `archive.json`; `--amp`), `gallery` (corpos sem física), `mutstats` (efeito das mutações), `replay` (bichos feitos à mão; `--world all|track`), `bench`, `bonetest` (rigidez do osso), `detcheck` (impressão digital para o teste WASM).

**GPU (`gpu/`, EM MUDANÇA):** `gpu_eval.hpp` (`available`, `evaluateIndividuals`), `gpu_eval.cu` (avaliador em lote; `kGpuSpeedMargin = 0.85`; no HEAD, **recusa terreno**), `physics_gpu.cuh` (kernels em float, coordenadas locais, memória compartilhada dinâmica, até 1.331 pontos em 48 KB), `check_eval.cpp` (`genese-gpu-check`: CPU × GPU de um `.jsonl`, `--world`, `--track-seed`, `--csv`; assume grade 10 e piso 0), `sim_batch.cu` (protótipo e validação).

**WASM e site:** `wasm/live.cpp` (`LiveCreature` :43, embind; **só a planície**; piso 0); `web/viewer/` (`main.js`, `live_worker.js`, `subdivision.js` = pele Catmull-Clark, `wasm/`, `data/` com os replays); `web/gallery/`.

**Testes e experimentos:** `tests/test_core.cpp` (seções [1]–[17], 64 verificações); `tests/determinism_wasm.sh` (nativo × WASM, precisa do `~/emsdk`); `tests/viewer_snap.mjs` (foto do visualizador). `experiments/*.sh` (um script por experimento); `experiments/confirmar_cpu.py` (confirmação na CPU); `status_runs.sh` (resumo de rodadas em andamento).

## 2. Do genoma até a nota

1. **Genoma** (`Genome`, JSON) → `expressBody(g, BodySpec)` → `VoxelGrid` (materiais e fase por voxel). A força vem do genoma se `amplitudeFixed`/`amplitude ≥ 0`; senão, de `SimParams::muscleAmplitude`.
2. **CPU:** `SoftBody(grid, params, OpenLoopController{freq, amp, fases})` → `Evaluation` (1.200 quadros = 20 s; cada quadro tem 40 sub-passos × 2 iterações de Jacobi) → `EvalResult` → `Individual.fitness` (com os custos aplicados, fora do AFPO).
3. **GPU:** `Evolution::evaluateAll` → `cfg.batchEvaluator = gpu::evaluateIndividuals` → `SoftBody::exportTopology` → kernels em float (com a margem de 85% na velocidade). **Sem as métricas de comportamento.** Com terreno (HEAD), recusa e cai para a CPU.
4. **WASM:** `LiveCreature(genoma JSON, 10, 20)` → `Evaluation::step` em lotes → o worker do visualizador. É idêntico à CPU, bit a bit (`tests/determinism_wasm.sh`).
5. **Confirmação:** `confirmar_cpu.py runs/X` → `genese-gpu-check --csv --world <config> --duration <config>` sobre os campeões distintos e a população final → `runs/X/confirmacao_cpu.csv` (+ `runs/X.confirmacao.txt`).

## 3. Comandos

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j4      # CPU
nice -n 19 ./build/genese-tests                                           # 64 verificações (~minutos)
cmake -B build-cuda -DCMAKE_BUILD_TYPE=Release -DGENESE_CUDA=ON \
      -DCMAKE_CUDA_COMPILER=/usr/local/cuda-12.6/bin/nvcc && cmake --build build-cuda -j4   # GPU
emcmake cmake -B build-wasm && cmake --build build-wasm                   # WASM (emsdk em ~/emsdk)
# rodada AFPO típica (ver experiments/mundos.sh):
./build-cuda/genese-evolve-gpu --gpu --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 \
   --threads 1 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --world plains --seed 7 --name X
nice python3 experiments/confirmar_cpu.py runs/X --threads 2
pgrep -fa genese                                   # rodadas em andamento: NÃO matar
python3 -m http.server -d web 8765                 # visualizador: /viewer/?r=<replay>.json[&live=1][&t=4.2]
```

## 4. Armadilhas conhecidas

1. **Parâmetros do corpo e da força:** a força fixa (`--muscle-amp`) e a simetria (`--bilateral`) **vão no genoma** (`stampRunGenes`). **`centerFalloff` não vai**, e a grade também não: quem reavalia precisa ler o `config.txt`. Genomas antigos têm `amplitude: -1` (= o padrão de 0,20).
2. **Mundo na confirmação:** sempre o do `config.txt` (o script já faz isso). Nunca confirme uma criatura da Lua ou do gelo na planície. O **WASM ao vivo só tem a planície**.
3. **A GPU recusa o terreno** (HEAD) e a evolução **cai para a CPU em silêncio** (um aviso no `.out`), com `--threads 1` nos scripts, ou seja, dias de rodada. Confira o `.out` nos primeiros minutos.
4. **A GPU usa float, com coordenadas locais** (relativas a uma origem por criatura, para não perder precisão longe da origem). Ela é determinística consigo mesma, mas **não é** bit a bit igual à CPU. ~7% dos genomas diferem mais de 25%, e há genomas válidos na GPU que são inválidos na CPU.
5. **Maldição do vencedor:** a nota gravada pela GPU no `best.jsonl` superestima as elites (o viés CPU − GPU é negativo em todas as rodadas). Reporte só números da CPU, de preferência com média de perturbações.
6. **Limite de velocidade:** CPU 25 m/s; GPU 85% disso (21,25 m/s). Quem passa na GPU passa na CPU **quanto à velocidade**, mas não necessariamente quanto ao volume nem ao caos.
7. **Memória compartilhada da GPU:** 48 KB por bloco. A grade 10³ (até 1.331 pontos) cabe com memória **dinâmica**; somar arranjos `__shared__` estáticos estoura.
8. **Checagens com `nice`:** a GPU costuma estar com 3 rodadas; testes e confirmações na CPU sempre com `nice`, e no máximo 2 threads enquanto houver rodadas.
9. **AFPO:** a síntese e o genocídio agem depois do Pareto; a proteção zera a idade com 1 voxel mudado; o recorde vem de uma avaliação só. Ver `docs/AUDITORIA_CONSENSO_2026-11-12.md` antes de tirar conclusões sobre forma.
10. **Amortecimento global de 0,8 s⁻¹** sobre a velocidade absoluta (age como ar). Não está documentado no PROJETO_TECNICO.
11. **Nota na pista** = avanço em +x; na planície, em qualquer direção. Para calibrar a pista com campeões da planície, **gire-os** para a direção em que andam.
12. **Replays dos marcos têm 10 s**; a avaliação tem 20 s. Os replays dos bichos feitos à mão são da física antiga (regerar com `genese-replay --world all`).
13. **Id do pai** (`Individual::parentId`, gravado em `best.jsonl`, `population.jsonl` e `lineage.csv`) existe desde 12/11; `newGeneration` continua NÃO sendo chamado no AFPO, salvo com `--afpo-newgen`. Opções do E2: `--robust-record K`, `--synth-mode`, `--synth-age`, `--genocide-patience`, `--protect-threshold`, `--save-pop-at` (ver cabeçalho de `apps/evolve/main.cpp` e DIARIO de 12/11).
14. **PROJETO_TECNICO desatualizado em pontos:** §12 ainda diz 8³ (vale 10³); §13 diz 54 testes (são 64); §9 e §14 dizem "≤ 1% na maioria".
15. `runs/` não está no git e não tem cópia de segurança.

## 5. Onde estão os dados

Cada `runs/<nome>/` tem: `config.txt` (todos os parâmetros), `log.csv` (uma linha por geração: best, mean, `best_voxels`, `mutation_scale`, `evaluations`, `seconds`, `event` = genocídio, `best_age`, `best_energy`), `best.jsonl` (o melhor de cada geração, com o genoma), `population.jsonl` (a população final: id, fitness, voxels, músculos, osso, idade, energia, origem, genoma; só desde 6/11) e `confirmacao_cpu.csv` (origem, gerações, nota gravada, CPU, GPU, validade, pés, retidão e tempo no ar na CPU). A saída do terminal vai para `runs/<nome>.out`; o resumo da confirmação, para `runs/<nome>.confirmacao.txt`; o andamento de cada lote, para `runs/<script>.log`.

| Script | Rodadas | O quê |
|---|---|---|
| `passo5.sh` | `p5A_s1–3`, `p5B_s1–3` | AFPO sem × com proteção, 250 gerações (sem `population.jsonl`) |
| `longo500.sh` | `L500_s4–6` | AFPO com proteção, 500 gerações, músculo a 20% (padrão), piso de 25% |
| `triagem.sh` | `T1_a06_f25_s6`, `T2_a20_f10_s6`, `T3_a06_f10_s6` | força × piso de tamanho, semente 6 |
| `mundos.sh` | `M_plains_s7`, `M_ice_s7`, `M_moon_s7` | três mundos, configuração do T2, semente 7 |
| `simetria.sh` | `S_bi_s7–9` | `--bilateral` (em andamento em 12/11); controles: `M_plains_s7`, `T2_a20_f10_s6` |
| (antigos) | `noite1`, `noite2gpu`, `custo1`, `custo2` | AG NEAT com espécies (física e mutação antigas) |
| (antigos) | `zoo1`, `zooA10`, `zooA20`, `zooB`, `zooGPU1`, `proto1` | MAP-Elites (`archive.json`), em grande parte com física antiga e em 6³; não reproduzíveis com o código atual |

Os resumos numéricos e as decisões estão em `docs/DIARIO.md`; o estado e as lições, em `docs/PASSAGEM_DE_BASTAO.md`; as auditorias, em `docs/AUDITORIA_*.md`.

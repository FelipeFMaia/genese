# Gênese — Especificação Técnica

> Documento de referência para qualquer agente ou pessoa que vá programar neste projeto.
> Visão para humanos (pitch, história, cronograma): https://claude.ai/artifact/1CB3vtSiqa25QeHajW5qvU
> Última revisão: 2026-11-04. Status: **fase 1 concluída** (física, testes, visualizador). Próximo: fase 2 (CPPN-NEAT, AG, MAP-Elites).

---

## 0. Contexto e requisitos externos (não negociáveis)

- Disciplina **SSC0713 – Sistemas Evolutivos Aplicados à Robótica** (ICMC-USP, Prof. Eduardo do Valle Simões).
  Repositório da disciplina: https://gitlab.com/simoesusp/disciplinas/-/tree/master/SSC0713-Sistemas-Evolutivos-Aplicados-a-Robotica
- A avaliação é a apresentação de **um algoritmo evolutivo aplicado a um problema real**. Grupo de 3 a 5 pessoas, nota individual e apresentação presencial obrigatória em dezembro de 2026 (data ainda indefinida).
- O repositório GitHub/GitLab entregue **precisa** ter:
  1. o código-fonte **muito bem comentado** (exigência explícita do professor);
  2. um `README.md` explicando o projeto e a instalação das dependências;
  3. o link para um vídeo de um aluno explicando o projeto.
- O professor autorizou o uso de IA. Mesmo assim, o código deve ser legível e explicável pelos alunos, que precisam defendê-lo pessoalmente.

## 1. Objetivo

Coevoluir **morfologia + controle** de robôs moles de voxels em 3D (estilo Xenobots / Cheney et al. 2013) usando:
- genoma **CPPN** evoluído por **NEAT**;
- dois modos de busca: **AG clássico** (com os operadores da disciplina) e **MAP-Elites** (quality-diversity);
- vários **mundos** (ambientes físicos), cada um com o seu arquivo MAP-Elites, o "zoológico";
- um **site** interativo e muito bonito, em que o mesmo núcleo C++ roda compilado para WebAssembly.

Critério de qualidade: o resultado precisa ser visualmente impressionante **e** cientificamente rigoroso (várias sementes, estatística, comparações controladas).

## 2. Decisões de arquitetura (com o porquê)

| # | Decisão | Motivo | Alternativas descartadas |
|---|---|---|---|
| D1 | Núcleo único em **C++17**, compilado nativo (treino) e para **WASM via Emscripten** (site) | Velocidade, mais a garantia de que a criatura treinada se comporta igual no site | Python (lento, e a física teria de ser reescrita em JS); JS puro (2 a 3 vezes mais lento); física duplicada (diverge) |
| D2 | Física própria: **Euler implícito com 1 iteração de Jacobi por sub-passo** (20 sub-passos/quadro) | Estável, determinística e **independente de ordem**, o que preserva a simetria física (ver §4.1); paraleliza na GPU | XPBD Gauss-Seidel (cria uma direção preferida: um corpo simétrico escorrega 36 a 86 cm); massa-mola explícita (explode quando rígida); Voxelyze/EvoGym (não rodam no navegador) |
| D3 | Genoma **CPPN-NEAT** (codificação indireta) | Um gene por voxel gera ruído e escala mal em 3D; a CPPN gera simetria, repetição e regularidade e independe da resolução (Cheney 2013) | Codificação direta (mantida **só** como baseline do experimento E1) |
| D4 | Grade de evolução **8³** para experimentos e **10³** para a vitrine, com renderização em resolução maior | Orçamento de CPU (seção 9); 10³ é a escala da literatura | 6³ (pequena demais, foi descartada após revisão) |
| D5 | Controle nível 1 = sinusoide global com fase por voxel (malha aberta); nível 2 = controlador neural distribuído com pesos compartilhados | O nível 1 é o comprovado (Xenobots); o nível 2 é necessário para terreno irregular | Rede central com uma saída por voxel (escala mal e não generaliza entre corpos) |
| D6 | Renderização **Three.js / WebGL**, com superfície suave (marching cubes ou subdivisão sobre a malha de pontos) e material translúcido | Visual orgânico, de "gelatina", e não de blocos | Cubos crus (cara de Minecraft) |
| D7 | Determinismo **bit a bit** entre a versão nativa e a WASM | Os replays do site precisam bater com o treino | — |

## 3. Layout do repositório (alvo)

```
/
├── CLAUDE.md                 # ponte para este arquivo
├── PROJETO_TECNICO.md        # este arquivo
├── README.md                 # README de entrega (português, para o professor)
├── CMakeLists.txt
├── core/                     # núcleo C++ (sem dependências externas além da STL)
│   ├── math/                 # vec3, rng (PCG32), trig determinístico
│   ├── physics/              # XPBD: pontos, restrições, contato, mundos
│   ├── body/                 # grade de voxels → malha física; conectividade
│   ├── genome/               # CPPN, NEAT (inovações, especiação, mutações)
│   ├── control/              # nível 1 (fase) e nível 2 (rede distribuída)
│   ├── evo/                  # AG clássico, operadores do professor, MAP-Elites
│   ├── eval/                 # avaliação de fitness, detectores de trapaça
│   └── io/                   # serialização JSON de genomas, arquivos e replays
├── apps/
│   ├── train/                # CLI nativo multithread: `genese-train`
│   ├── replay/               # CLI: gera o JSON de trajetória de um genoma
│   └── bench/                # medição de custo por avaliação
├── wasm/                     # bindings Emscripten (embind) do núcleo
├── web/                      # site (Vite + Three.js); consome wasm/ e data/
├── experiments/              # configs (JSON) dos experimentos E1–E7 + scripts
├── analysis/                 # Python (matplotlib) apenas para gerar gráficos
├── data/                     # resultados: arquivos MAP-Elites, logs, campeões
└── tests/                    # testes de determinismo, física e operadores
```

## 4. Física (core/physics)

### 4.1 Modelo (implementado em `core/physics/soft_body.*`)
- **Pontos:** um por canto de voxel, compartilhado entre voxels vizinhos. Massa = 1/8 da massa de cada voxel adjacente (1 voxel = 10 cm = 1 kg).
- **Molas:** entre os 28 pares de cantos de cada voxel (12 arestas, 12 diagonais de face e 4 internas). Um par compartilhado vira uma mola só, com k = soma das contribuições (molas em paralelo) e comprimento de repouso = média ponderada por k. Rigidez: mole 4e3, músculo 8e3, rígido 1,5e5 N/m.
- **Volume:** energia ½·k_vol·(V − V0·s³)² por voxel, com k_vol = 3e8 N/m⁵ (Poisson ≈ 0,48, como gelatina). V vem de **integração reduzida de 1 ponto** (det J no centro): é exata para deformações afins e simétrica; os modos ampulheta são travados pelas molas. Existe a opção `exactVolume` (Gauss 2×2×2, exato, 2× mais caro), com resultado praticamente igual.
- **Músculo:** escala s(t) = 1 + A·rampa(t)·sin(2πft + φ), com A = 0,2 e f = 2 Hz. Multiplica o repouso das molas (via a0 + a1·Σs) e o volume (s³).
- **Solver (o ponto mais importante):** a cada sub-passo h = 1/1200 s: predição inercial → **uma iteração de Jacobi do passo implícito de Euler**, com Δx_p = ω·h²·w_p·F_p / (1 + h²·w_p·D_p) e ω = 1,5. D_p é o **limite de Gershgorin** (mola: 2k; volume: k_vol·|∇_p V|·Σ_j|∇_j V|), o que garante dominância diagonal e convergência. Molas e volume ficam num **bloco único**: em dois blocos o músculo e o osso "brigam" (picos de 30 m/s). Depois vem o contato com o chão e o atrito de Coulomb no estilo PBD.
- **Molas em duas passagens:** (1) força de cada mola num vetor; (2) cada ponto soma as molas que o tocam (CSR, ordem crescente). É a mesma ordem de soma, portanto idêntico bit a bit, e é a formulação da GPU. 1/|d| é mantido por mola e refinado com 1 Newton por sub-passo (sem sqrt/div no laço).
- **Histórico de decisões medido (fase 1):**

| Problema encontrado | Evidência | Correção |
|---|---|---|
| GS com ordem fixa cria uma direção preferida | lagarta simétrica: dz = 0,86 m; trote de simetria 180° "andava" 0,76 m | Jacobi (independe de ordem) |
| Divisão do hexaedro em 6 tetraedros é assimétrica | Jacobi sem volume: dz = 0; com volume tet: dz = 7 cm | Volume trilinear (Gauss) ou 1 ponto, ambos simétricos |
| Jacobi com média por contagem amolece demais | ponte mole desabava (20 cm, contra 4 cm no GS) | Diagonal do passo implícito (1 + h²wD) |
| Diagonal "ingênua" do volume diverge | explosão para 1e100 | Limite de Gershgorin |
| Dois blocos (molas, depois volume) | picos de 30 m/s em músculo encostado em osso | Bloco único |

- **Fluido (mundo Oceano, fase 3):** sem chão; arrasto por face exposta ∝ −(v·n)·n·|v·n| e empuxo.
- **Limitação conhecida:** no Jacobi o tecido rígido é só cerca de 3× mais rígido que o mole (flecha da ponte: 1,3 cm contra 4,1 cm); no GS seria cerca de 17×. Aumentar os sub-passos melhora, mas custa caro. Vale reavaliar na GPU.

### 4.2 Determinismo (crítico, D7)
- Proibido `-ffast-math` e qualquer `-Ofast`. Usar `-O2 -fno-fast-math -ffp-contract=off` no nativo e no Emscripten (o `-ffp-contract=off` evita FMA, que muda o arredondamento).
- Proibido `std::sin/cos/exp/tanh` da libm no caminho da simulação e da CPPN: usar implementações próprias em `core/math/detmath.hpp` (polinômios fixos), porque a glibc e a musl do Emscripten diferem. Erro medido contra a libm: sin 4e-14, exp 2e-15, log 9e-16.
- **Verificado:** `-O2`, `-O3` e `-O3 -march=native` produzem o mesmo hash de estado final (teste 5).
- Tipo escalar: `double` na física (WASM tem double nativo). Avaliar `float` só se o benchmark exigir.
- RNG: **PCG32** próprio, com sementes explícitas. Nunca `std::random_device` nem `rand()`; as distribuições da STL também não, porque variam entre implementações.
- Ordem de iteração fixa. Nada de iterar `unordered_map` em código que afete a física ou o resultado.
- Paralelismo apenas **entre** avaliações (uma criatura por thread). Cada simulação é single-thread.
- Teste obrigatório: `tests/determinism` roda o mesmo genoma no nativo e em WASM (via node) e compara um hash das posições finais.

### 4.3 Detectores de trapaça (core/eval)
Desclassificar (fitness = −∞, com a causa registrada) quando: houver NaN/Inf; velocidade de algum ponto > v_max; energia cinética total crescer sem atuação compatível; inversão de volume (volume do voxel < 0) acima de um limiar; penetração no chão > limiar. Registrar casos interessantes em `data/bloopers/` para o vídeo.

## 5. Corpo (core/body)

- Grade `N³`, com N ∈ {8, 10} na evolução e até 16 na exibição. Em 2D, grade `N²` com z fixo (mesmo código, modo `dims=2`).
- Materiais: `EMPTY, SOFT, RIGID, MUSCLE`. A fase do músculo é contínua (vem da CPPN), não uma classe A/B.
- Pós-processamento obrigatório: manter apenas a **maior componente conexa** (conectividade de face, 6 vizinhos). Corpo com menos de `min_voxels` (ex.: 5% da grade) é inválido. Corpo sem músculo → fitness 0.
- Posição inicial: centro de massa em (0, 0), base apoiada no chão, em repouso por 0,5 s antes de medir.

## 6. Genoma (core/genome)

### 6.1 CPPN
- **Entradas:** `x, y, z` normalizados em [−1, 1], `d` = distância ao centro e `bias`. Em 2D, z = 0.
- **Saídas:**
  1. `presence`: voxel existe se > 0
  2. `material`: argmax entre {SOFT, RIGID, MUSCLE}, ou seja, três saídas
  3. `phase` ∈ [−π, π]: fase do músculo
  4. *(opcional, nível 2)* nenhuma; os pesos do controlador ficam num segmento separado do genoma
- **Ativações disponíveis:** `sin, gauss, sigmoid, tanh, abs, identity, step-suave`. Todas determinísticas (4.2).
- **Genes globais** (fora da rede): frequência `f` ∈ [0,5; 4] Hz e amplitude `A` ∈ [0; 0,2].

### 6.2 NEAT (Stanley & Miikkulainen 2002)
- Genes de conexão com **número de inovação** global; o registro de inovações é zerado a cada geração (dentro de uma geração, a mesma mutação recebe o mesmo número).
- Mutações (probabilidades iniciais, a ajustar):

| Mutação | Probabilidade por filho |
|---|---|
| perturbar pesos (gaussiana σ=0,5; 10% reinicializa) | 0,8 |
| adicionar conexão | 0,1 |
| adicionar nó (divide conexão) | 0,03 |
| trocar ativação de um nó | 0,05 |
| habilitar/desabilitar conexão | 0,02 |
| perturbar genes globais (f, A) | 0,2 |

- **Cruzamento:** alinhamento por inovação; genes disjuntos e excedentes vêm do pai mais apto.
- **Especiação:** distância de compatibilidade `δ = c1·E/N + c2·D/N + c3·W̄`, com limiar adaptativo para manter cerca de 8 a 15 espécies. Fitness compartilhado dentro da espécie.
- **Dedup:** antes de avaliar, gerar o corpo e calcular o hash da grade; corpos idênticos com os mesmos genes globais reaproveitam o fitness (cache).

### 6.3 Codificação direta (somente baseline, E1)
Vetor de N³ genes (material + fase). Mutação pontual e cruzamento uniforme. Mesma avaliação.

## 7. Controle (core/control)

- **Nível 1 (padrão):** `s_i(t) = sin(2π f t + φ_i)`, com φ_i dado pela CPPN para cada voxel de músculo.
- **Nível 2 (reflexos):** uma MLP minúscula, **com pesos compartilhados por todos os voxels de músculo** (ex.: 6 → 8 → 2).
  - Entradas: `sin(2πft+φ_i)`, `cos(…)`, toque no chão (algum canto em contato), deformação volumétrica do voxel, média de `s` das vizinhas no passo anterior e `bias`.
  - Saídas: modulação de amplitude ∈ [0, 1] e deslocamento de fase.
  - Pesos num segmento de genoma de tamanho fixo, evoluído por perturbação gaussiana (não NEAT).
- O nível 2 só é ligado nos mundos Escadaria e Desafio, e no experimento E5.

## 8. Evolução (core/evo)

### 8.1 Fitness
- Padrão: deslocamento horizontal do centro de massa entre t = 0,5 s e t = T (T = 10 s), no plano XY, em qualquer direção. **Nos mundos com obstáculo, a direção é fixa (+x).**
- Oceano: o mesmo, em 3D, sem o eixo vertical.
- Escadaria: altura máxima alcançada pelo centro de massa somada ao avanço em +x.

### 8.2 Modo Campeão: AG clássico
- População de 150 a 300; elitismo por espécie (o melhor de cada espécie com ≥ 5 membros passa intacto); seleção por torneio (k = 3) dentro da espécie.
- **Operadores da disciplina** (ligáveis individualmente por config, para o E2):
  - **Mutação variável:** multiplicador global das probabilidades e de σ. Sobe ×1,5 após `g_stag` gerações sem melhora do melhor e volta ao normal ao melhorar (teto e piso configuráveis).
  - **Predação por síntese:** a cada `g_pred` gerações, os `k_pred` piores indivíduos são substituídos por indivíduos "sintetizados" da população. ⚠️ **A definição exata deve ser tirada do artigo `MaterialEmPDF/Predacao_por_Sintese.pdf` do repositório da disciplina antes de implementar.** Para genomas NEAT, a adaptação proposta é: um indivíduo cujos pesos são a média, por número de inovação, dos pesos dos genes presentes na elite. Validar com o artigo e documentar a adaptação no README.
  - **Genocídio:** após `g_geno` gerações sem melhora, mantém os `k_keep` melhores e reinicializa o resto aleatoriamente (topologia mínima).
- Log por geração: melhor, média, desvio, nº de espécies, taxa de mutação atual e diversidade (variância de descritores).

### 8.3 Modo Zoológico: MAP-Elites (Mouret & Clune 2015)
- Grade **20×20**. Descritores padrão:
  - `bd1` = fração da grade ocupada (tamanho do corpo);
  - `bd2` = fração de voxels de músculo.
  - Alternativos configuráveis: razão altura/comprimento, simetria bilateral, fração de tempo com ≥ 1 contato.
- Inicialização com 2.000 genomas aleatórios. Laço: escolher um elite uniformemente → mutação NEAT (cruzamento entre elites com p = 0,1) → avaliar → inserir se a casa estiver vazia ou se o fitness for maior.
- Avaliações em lotes de 64 a 256, paralelas entre as threads.
- Métricas: cobertura (% de casas cheias), QD-score (soma dos fitness), melhor fitness.
- Checkpoint do arquivo a cada X avaliações em `data/<mundo>/archive_<iter>.json`.

### 8.4 Mundos (configuração por JSON)

| id | gravidade (m/s²) | atrito μ | terreno | extras |
|---|---|---|---|---|
| `plains` | 9,81 | 1,0 | plano | — |
| `ice` | 9,81 | 0,05 | plano | — |
| `moon` | 1,62 | 1,0 | plano | — |
| `ocean` | 0 (empuxo) | — | sem chão | arrasto |
| `hills` | 9,81 | 1,0 | campo de altura senoidal/ruído | semente fixa por avaliação |
| `stairs` | 9,81 | 1,0 | degraus | controle nível 2 |
| `gauntlet` | 9,81 | 1,0 | paredes baixas + buracos | controle nível 2 |

Unidade de comprimento: 1 voxel = 1 cm (escala Xenobot aproximada; ajustar se a estabilidade pedir).

## 9. Orçamento de computação

Máquina: i5-7300HQ (4 núcleos físicos, sem SMT), 11 GB visíveis no WSL2 (24 GB no host; aumentar via `.wslconfig` se necessário), GTX 1050 de 4 GB (CUDA 12.7 disponível no WSL, ainda não usada).

**Medido em 2026-11-04** (`genese-bench` e o mínimo de 5 execuções; corpos aleatórios com ~55% de preenchimento; 20 sub-passos/quadro):

| Grade | Voxels | Pontos | s por 10 s simulados (1 thread) | Avaliações/h (4 threads) |
|---|---|---|---|---|
| 6³ | 120 | 309 | ~0,6 | ~20 mil |
| 8³ | 270 | 660 | ~1,2 | ~10 mil |
| 10³ | 535 | 1250 | ~2,6 | ~5 mil |

Isso ficou **5 a 10× abaixo da estimativa inicial**. O perfil (gprof) mostra 69% do tempo no laço das molas, 15% nos músculos e 12% no volume. Não é limitado por sqrt/div, e flags do compilador não ajudam. Plano:
1. Avaliações de **6 s** (0,5 s de assentamento + 5,5 s ≈ 11 ciclos a 2 Hz) na evolução; 10 s só para replays da vitrine.
2. Experimentos estatísticos em **6³ e 8³**; reduzir para 5 sementes se o orçamento apertar.
3. **Fase 2,5: física em CUDA** (a formulação Jacobi em duas passagens já está pronta para a GPU). Ponto de atenção: a GTX 1050 é lenta em double (1/32), então a GPU exige float, o que acaba com a identidade bit a bit com a CPU. Toda criatura evoluída na GPU é revalidada na CPU antes do site, ou o projeto inteiro migra para float (CPU, WASM e GPU idênticos).

## 10. Formatos de arquivo (core/io)

- `genome.json`: `{ "version":1, "dims":3, "nodes":[{id,type,act}], "conns":[{in,out,w,enabled,innov}], "freq":f, "amp":A, "ctrl":[...pesos nível 2] }`
- `archive.json`: `{ "world":"plains", "grid":[20,20], "bd":["fill","muscle"], "cells":[{"i":3,"j":7,"fitness":12.3,"genome":{...},"lineage":[ids]}] }`
- `replay.json` (para depuração ou vídeo): posições dos pontos a cada k quadros, quantizadas. O site normalmente **não** usa replay: ele re-simula pelo WASM.
- Todo JSON carrega `"version"` e a semente usada.

## 11. Site (web/)

- **Stack:** Vite + Three.js (versão fixa no `package.json`) + o módulo WASM do núcleo.
- **Telas:**
  1. Abertura (hero com criatura ao vivo + linha do tempo de uma linhagem da geração 0 à N)
  2. Zoológico (mosaico 20×20 por mundo, com miniaturas animadas; clique abre a ficha com stats, genealogia e um desenho da CPPN)
  3. Laboratório (evolução ao vivo em Web Worker; o visitante muda gravidade, atrito e obstáculos)
  4. Ciência (gráficos dos experimentos, matriz de migração 7×7, bloopers)
- **Renderização:**
  - superfície suave sobre os pontos simulados (marching cubes num campo de densidade, ou casca de quads com subdivisão);
  - `MeshPhysicalMaterial` com `transmission`/`thickness` (gelatina), emissivo nos músculos proporcional à contração;
  - sombras suaves, chão reflexivo, environment map e bloom leve.
- **Desempenho:** simulação no Worker; miniaturas do mosaico com um único renderer e viewports/scissor; meta de ≥ 30 fps em notebook. Modo leve para celular.
- **Publicação:** GitHub Pages, com o link no README.

## 12. Experimentos (experiments/)

| id | Pergunta | Braços | Config |
|---|---|---|---|
| E1 | CPPN vale a pena? | CPPN-NEAT × codificação direta | 3D 8³, plains, AG, 10 sementes |
| E2 | Operadores do professor ajudam? | base, +mut. variável, +predação, +genocídio, todos | 2D e 3D 8³, plains, 10 sementes |
| E3 | QD × objetivo | MAP-Elites × AG (melhor fitness, cobertura, QD-score) | 3D 8³, mesmo nº de avaliações |
| E4 | Coevolução importa? | corpo+controle × corpo fixo (melhor de E1) com só a fase evoluindo | 3D 8³ |
| E5 | Reflexos importam? | nível 1 × nível 2 | stairs, gauntlet |
| E6 | Especialização | campeã de cada mundo avaliada em todos | matriz 7×7 |
| E7 | 2D × 3D | mesma CPPN, dims = 2 × 3 | plains |

Protocolo: mesmo orçamento de avaliações por braço; reportar mediana e intervalo interquartil por geração; teste de Mann-Whitney U entre braços no fim. Gráficos gerados por `analysis/` (Python + matplotlib) **apenas** a partir dos logs CSV, sem refazer simulações.

## 13. Convenções de código

- **Comentários e README em português** (público: o professor). Identificadores em inglês.
- Cada arquivo começa com um bloco explicando o que ele faz e como se encaixa no todo. Cada função não trivial tem comentário de propósito; cada fórmula de física ou de evolução cita a referência.
- C++17, sem exceções no caminho quente, sem alocação dentro do laço de simulação (buffers pré-alocados por criatura).
- Build: `cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j4`. Testes: `./build/genese-tests`. Replays: `./build/genese-replay --world all`. Visualizador: `python3 -m http.server -d web 8765` → http://localhost:8765/viewer/.
- Screenshots automáticos do visualizador: usar o `chrome-headless-shell` do Playwright (`~/.cache/ms-playwright/chromium_headless_shell-*/…/chrome-headless-shell --no-sandbox --password-store=basic --user-data-dir=<tmp> --use-angle=swiftshader --enable-unsafe-swiftshader --window-size=1280,720 --virtual-time-budget=6000 --screenshot=out.png "http://localhost:8765/viewer/?r=lagarta_plains.json&t=4.2"`). O Chrome completo trava no WSL (chaveiro/D-Bus). O `?t=` ativa o modo foto (3 quadros e para). WASM: `emcmake cmake -B build-wasm && cmake --build build-wasm` (Emscripten ainda **não instalado**; instalar o emsdk na fase 3).
- Toda config de experimento é JSON versionado em `experiments/`; nenhum parâmetro mágico fixo no código sem um default documentado.

## 14. Roadmap

- [x] **Fase 1 (4/nov):** detmath, PCG32, grade de voxels, física (Jacobi implícito simétrico), controle de nível 1, avaliação com anti-trapaça, replay JSON, bench, 21 testes, visualizador Three.js com pele Catmull-Clark. *Entrega: lagarta 3,17 m e quadrúpede 1,78 m em 10 s; bloco simétrico 0,000 m.*
- [ ] **Fase 2 (11 a 20/nov):** CPPN, NEAT, AG + operadores, MAP-Elites, train CLI multithread, experimentos E1–E4. *Entrega: trabalho apresentável.*
- [ ] **Fase 2,5 (opcional):** física em CUDA para os zoológicos 10³.
- [ ] **Fase 3 (18 a 28/nov):** mundos, controle nível 2, E5–E7, zoológicos 10³ (noturnos), build WASM + teste de determinismo.
- [ ] **Fase 4 (25/nov a 5/dez):** site completo, README de entrega, revisão dos comentários, roteiro do vídeo.

## 15. Questões em aberto

- **Sensibilidade caótica do fitness:** mudanças de arredondamento mudaram o galope do quadrúpede de 2,30 m para 1,78 m. A simulação é determinística, mas o fitness de uma criatura pode mudar muito com perturbações mínimas. Na fase 2, medir a robustez (reavaliar os elites com pequenas perturbações de fase/frequência) e considerar fitness = média de 2 ou 3 variações.
- Contraste rígido/mole fraco no Jacobi (§4.1).

- Definição exata de "predação por síntese" no artigo do professor (ler o PDF antes da fase 2).
- Data da apresentação (o README da disciplina diz "SEMANA xxx de dezembro").
- Nomes dos integrantes do grupo e o link do repositório para a planilha da disciplina.
- Nome final do projeto ("Gênese" é provisório).

## 16. Referências

- K. Sims, *Evolving Virtual Creatures*, SIGGRAPH 1994 — https://karlsims.com/evolved-virtual-creatures.html
- N. Cheney, R. MacCurdy, J. Clune, H. Lipson, *Unshackling Evolution: Evolving Soft Robots with Multiple Materials and a Powerful Generative Encoding*, GECCO 2013
- S. Kriegman, D. Blackiston, M. Levin, J. Bongard, *A scalable pipeline for designing reconfigurable organisms*, PNAS 2020
- J. Bhatia et al., *Evolution Gym*, NeurIPS 2021 — https://arxiv.org/pdf/2201.09863.pdf
- K. Stanley, R. Miikkulainen, *Evolving Neural Networks through Augmenting Topologies*, Evolutionary Computation 2002
- K. Stanley, *Compositional Pattern Producing Networks*, GPEM 2007
- J.-B. Mouret, J. Clune, *Illuminating search spaces by mapping elites*, arXiv 2015
- M. Macklin, M. Müller, N. Chentanez, *XPBD: Position-Based Simulation of Compliant Constrained Dynamics*, MIG 2016; M. Macklin et al., *Small Steps in Physics Simulation*, SCA 2019
- E. Simões, material da disciplina SSC0713 (inclui *Predação por Síntese*)

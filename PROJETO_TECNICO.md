# Gênese — Especificação Técnica

> Documento de referência para qualquer agente ou pessoa que vá programar neste projeto.
> Visão para humanos (pitch, história, cronograma): https://claude.ai/artifact/1CB3vtSiqa25QeHajW5qvU
> Última revisão: 2026-11-10. Status: **fase 1 concluída**; **fase 2 em andamento**. Feito desde 5/11: estudo do evosoro, mutação pequena, osso de verdade, física na GPU (CUDA), custos por material e o **passo 5** (corpo e ritmo separados + AFPO com proteção do estreante). Próximo: levar o AFPO ao zoológico, mais sementes, commit. Estado e lições em `docs/PASSAGEM_DE_BASTAO.md`.
> Histórico detalhado de decisões e números: [`docs/DIARIO.md`](docs/DIARIO.md). Estado e lições para quem assume: [`docs/PASSAGEM_DE_BASTAO.md`](docs/PASSAGEM_DE_BASTAO.md).
> **Regra de fidelidade:** a escala de referência é **10³ ou mais**. Nenhuma redução de resolução, duração, complexidade do genoma ou orçamento entra sem aprovação explícita do Felipe; testes rápidos em escala menor devem ser anunciados como calibração.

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
| D2 | Física própria: **Euler implícito com Jacobi** (desde 2026-11-05: 40 sub-passos/quadro × 2 iterações, ω = 1,0; antes, 20 × 1, ω = 1,5) | Estável, determinística e **independente de ordem**, o que preserva a simetria física (ver §4.1); paraleliza na GPU | XPBD Gauss-Seidel (cria uma direção preferida: um corpo simétrico escorrega 36 a 86 cm); massa-mola explícita (explode quando rígida); Voxelyze/EvoGym (não rodam no navegador) |
| D3 | Genoma **CPPN-NEAT** (codificação indireta) | Um gene por voxel gera ruído e escala mal em 3D; a CPPN gera simetria, repetição e regularidade e independe da resolução (Cheney 2013) | Codificação direta (mantida **só** como baseline do experimento E1) |
| D4 | Grade de evolução **10³** (referência da literatura: Cheney 2013, Mouret & Clune 2015), com renderização em resolução maior | 6³ não comporta anatomia (pernas, tronco): as rodadas A e B em 6³ só geraram prismas e blobs. Reduzir exige aprovação explícita | 6³ e 8³ como padrão (o custo menor não compensa a perda de forma) |
| D5 | Controle nível 1 = sinusoide global com fase por voxel (malha aberta); nível 2 = controlador neural distribuído com pesos compartilhados | O nível 1 é o comprovado (Xenobots); o nível 2 é necessário para terreno irregular | Rede central com uma saída por voxel (escala mal e não generaliza entre corpos) |
| D6 | Renderização **Three.js / WebGL**, com superfície suave (marching cubes ou subdivisão sobre a malha de pontos) e material translúcido | Visual orgânico, de "gelatina", e não de blocos | Cubos crus (cara de Minecraft) |
| D7 | Determinismo **bit a bit** entre a versão nativa e a WASM | Os replays do site precisam bater com o treino | — |

## 3. Layout do repositório

Itens marcados com *(futuro)* ainda não existem.

```
/
├── CLAUDE.md                 # ponte para este arquivo
├── PROJETO_TECNICO.md        # este arquivo
├── README.md                 # README de entrega (português, para o professor)
├── CMakeLists.txt
├── docs/                     # DIARIO.md (decisões e números), PASSAGEM_DE_BASTAO.md
├── core/                     # núcleo C++ (sem dependências externas além da STL)
│   ├── math/                 # vec3, rng (PCG32), detmath (sin/exp/log próprios), rotation
│   ├── physics/              # soft_body (Jacobi implícito), params (materiais e mundos)
│   ├── body/                 # grade de voxels, maior componente, simetria; presets feitos à mão; natureza.hpp (corpos prontos quadrúpede/lagarta/hexápode, formato de texto das grades); shape_metrics (casco convexo exato, ramificação)
│   ├── genome/               # CPPN, NEAT (inovações, mutações, cruzamento), expressão do corpo
│   ├── control/              # nível 1 (fase por músculo); nível 2 (futuro)
│   ├── evo/                  # neat.* (AG + operadores do professor), map_elites.*
│   ├── eval/                 # fitness, anti-trapaça e métricas de comportamento
│   └── io/                   # replays JSON para o visualizador
├── apps/
│   ├── evolve/               # `genese-evolve`: AG (modo Campeão)
│   ├── zoo/                  # `genese-zoo`: MAP-Elites (modo Zoológico)
│   ├── inspect/              # `genese-inspect`: reavalia um arquivo, estatísticas, replays
│   ├── gallery/              # `genese-gallery`: corpos de CPPNs aleatórias (sem física)
│   ├── mutstats/             # `genese-mutstats`: o que cada mutação faz com o corpo (sem física)
│   ├── replay/               # `genese-replay`: criaturas feitas à mão
│   ├── bench/                # `genese-bench`: custo por avaliação
│   └── reeval/               # `genese-reeval`: reavaliação na CPU (K notas) das populações salvas (réguas S2 e S3 do E2)
├── gpu/                      # física em CUDA: physics_gpu.cuh (kernels), gpu_eval.* (avaliador), sim_batch.cu (validação)
├── wasm/                     # live.cpp: bindings embind (criatura ao vivo no navegador)
├── web/                      # site sem build (ES modules + Three.js 0.170.0): index.html (abertura), corrida/, ciencia/, viewer/, gallery/, shared/ (palco, criatura, pista, simulação em worker), data/ (campeões, trilha e números dos relatórios, versionados)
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
- **Solver (o ponto mais importante):** a cada sub-passo h = 1/2400 s (antes, 1/1200): predição inercial → **iterações de Jacobi do passo implícito de Euler** (2; antes, 1), com Δx_p = ω·[h²·w_p·F_p − (x_p − x̃_p)] / (1 + h²·w_p·D_p) e ω = 1,0 (antes, 1,5). D_p é o **limite de Gershgorin** (mola: 2k; volume: k_vol·|∇_p V|·Σ_j|∇_j V|), o que garante dominância diagonal e convergência. Molas e volume ficam num **bloco único**: em dois blocos o músculo e o osso "brigam" (picos de 30 m/s). Depois vem o contato com o chão e o atrito de Coulomb no estilo PBD.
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
- **Limitação conhecida (medida em 2026-11-05, `genese-bonetest`):** com 1 iteração por sub-passo, a rigidez efetiva tem um teto (~massa/h²). Na ponte de teste, o osso fica só **5× mais duro** que o mole (a verdade é 43×) e cede 9× mais do que deveria. O mole só está certo porque o ω = 1,5 compensa o teto. Opções medidas: 40 sub × 2 it com ω = 1,0 (osso 19×, ~3× o custo) e 80 sub × 1 it com ω = 1,0 (osso 25×, 4× o custo). **Adotado (2026-11-05): 40 sub-passos × 2 iterações, ω = 1,0** (osso 19×, mole certo, custo ~3 a 4×). O galope do quadrúpede feito à mão, que dependia do osso de borracha, quase parou. Tabela completa no DIARIO.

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
**Implementados:** NaN/Inf, velocidade de algum ponto > 25 m/s (`maxSpeed`) e voxel com volume < 15% do de repouso (`minVolumeRatio`). A criatura é invalidada (fitness 0, `valid = false`). Na GPU, o limite de velocidade é 85% do da CPU (margem contra discordâncias float × double).
**Regra V2 (23/11, `SimParams::speedRule`, padrão Legacy = o acima):** a auditoria do terreno mostrou que o pico de 25 m/s é um falso positivo (os corpos vibram a 15 a 19 m/s mesmo na planície; ao bater num obstáculo um pico de 2 a 3 ms cruza 25 m/s sem mexer no centro de massa). Na V2, 25 m/s vira só a métrica `spikeFrames`; invalida NaN/Inf, voxel invertido, ponto acima de `explosionSpeed` e velocidade horizontal média do centro de massa, em janelas de 0,5 s, acima de `comMaxSpeed` (5 m/s; o máximo medido é 1,96). Na GPU a V2 não usa a margem de 85%. A regra da rodada vai no `config.txt`. Ver DIARIO 23/11.
**Planejados:** energia cinética crescendo sem atuação compatível; penetração no chão acima de um limiar; registro de casos curiosos em `data/bloopers/` para o vídeo.

### 4.4 Métricas de comportamento (core/eval, implementadas)
Calculadas em toda avaliação e usadas para **análise e eixos do MAP-Elites, nunca na nota** ("métrica na nota enviesa; métrica no eixo só organiza", ver DIARIO):
- caminho percorrido e **retidão** (deslocamento ÷ caminho; 1 = reto, ~0 = em círculos);
- **tempo no ar** (fração sem nenhum ponto no chão);
- **rotação líquida** (somada em janelas de 0,5 s, para que a oscilação da marcha não conte);
- **capotado** (fração do tempo com inclinação > 45°; limitação: confunde "tombou uma vez" com "rola sempre");
- **pés no chão** (média de regiões de contato separadas; adaptação do *duty factor* de Cully et al. 2015; validada: bloco 1,00, lagarta 1,96, quadrúpede 2,48);
- trabalho muscular e **custo de transporte**;
- **simetria bilateral** do corpo (no indivíduo, em `voxel_grid`).

## 5. Corpo (core/body)

- Grade `N³`, com N = 10 (ou mais) na evolução e até 16 na exibição. As rodadas A e B usaram 6³ (erro de escala registrado no DIARIO). Em 2D, grade `N²` com z fixo (mesmo código, modo `dims=2`).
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
- **Ativações implementadas:** `identity, sin, gauss, sigmoid, tanh, abs, square`. Todas determinísticas (4.2) e, exceto identity e sin, **centradas em [−1, 1]** (as versões só positivas de |x| e x² geravam cubos maciços; ver DIARIO). Pesos limitados a [−6, 6].
- **Genes globais** (fora da rede): frequência `f` ∈ [0,5; 4] Hz e, opcionalmente (`--evolve-amp`), a **força do músculo** `A` ∈ [0,05; 0,20] (teto baixado de 0,25 em 2026-11-05). Com a força fixa, vale `SimParams::muscleAmplitude` (0,20).
- **Expressão** (`expressBody`): avalia a CPPN em cada célula, aplica opcionalmente a queda radial `centerFalloff` (presença − k·d², contra corpos "fatiados" pelas paredes), mantém a maior componente conexa e apoia o corpo no chão.
- **Limitação observada:** CPPNs aleatórias, mesmo em 10³–14³ e com 6–10 nós, desenham cunhas, caixas e blobs, nunca membros. Nos artigos, protuberâncias tipo perna surgem pela **seleção**, não no sorteio inicial. A receita do evosoro (§6.4) está em estudo.

### 6.2 NEAT (Stanley & Miikkulainen 2002)
- Genes de conexão com **número de inovação** global; o registro de inovações é zerado a cada geração (dentro de uma geração, a mesma mutação recebe o mesmo número).
- **Estilo de mutação padrão: `small`** (desde 2026-11-05, ver DIARIO "Passo 2"). Uma mutação por filho, com o tipo sorteado com chances iguais entre: mudar **um** peso (σ = 0,5), ligação nova, nó novo, trocar ativação, liga/desliga, frequência e força. É **repetida até o filho ser viável e diferente** do pai (corpo, fase de músculo ou genes globais), até 1.500 tentativas, como no evosoro. Mutação variável = número de mutações seguidas (1 a 4). Piso de tamanho `minFill = 0,25`. Medido em 10³: 0% de clones, mudança típica de 9% do corpo.
- Estilo `classic` (`--mutation classic`, rodadas A e B). Probabilidades por filho:

| Mutação | Probabilidade por filho |
|---|---|
| perturbar pesos (gaussiana σ=0,5; 10% reinicializa) | 0,8 |
| adicionar conexão | 0,12 |
| adicionar nó (divide conexão) | 0,05 |
| trocar ativação de um nó | 0,06 |
| habilitar/desabilitar conexão | 0,02 |
| perturbar genes globais (f σ=0,25 Hz; A σ=0,03) | 0,2 |

Valores atuais em `MutationRates` (`core/genome/cppn.hpp`). O genoma inicial liga todas as entradas a todas as saídas com pesos aleatórios e faz de 0 a 3 divisões aleatórias de conexão.

- **Cruzamento:** alinhamento por inovação; genes disjuntos e excedentes vêm do pai mais apto.
- **Especiação:** distância de compatibilidade `δ = c1·E/N + c2·D/N + c3·W̄`, com limiar adaptativo para manter cerca de 8 a 15 espécies. Fitness compartilhado dentro da espécie.
- **Dedup** *(planejado, não implementado)*: antes de avaliar, gerar o corpo e calcular o hash da grade; corpos idênticos com os mesmos genes globais reaproveitam o fitness (cache).
- Genomas salvos em JSON com **17 dígitos** por peso (ida e volta exata; com 6 casas, a dinâmica caótica dava outro resultado na reavaliação).

### 6.3 Codificação direta (somente baseline, E1)
Vetor de N³ genes (material + fase). Mutação pontual e cruzamento uniforme. Mesma avaliação. *(Não implementada.)*

### 6.4 Receita do evosoro (estudada; adotada em parte)
Estudo em `docs/ESTUDO_EVOSORO.md`. **Adotado:** mutação pequena repetida até mudar (§6.2), piso de tamanho, AFPO com idade e objetivo de "energia" (§8.2b), corpo e ritmo separados (§6.5). **Não adotado:** pesos iniciais 0 com mutação pesada, ativações com versões negativas, saídas em árvore (sem evidência de que importem; Cheney 2013 funcionou com outro conjunto).

### 6.5 Genoma separado em corpo e ritmo (passo 5)
`Genome::separated` + `NodeGene::part`: uma rede só, em duas partes isoladas (corpo → presença e materiais; ritmo → fase). Só as entradas são comuns; nenhuma ligação cruza as partes. Equivale a duas CPPNs (Cheney 2018). `varyGenomeSeparated` muta o corpo **ou** o ritmo (50/50), nunca os dois. Usado pelo AFPO.

## 7. Controle (core/control)

- **Nível 1 (padrão):** `s_i(t) = sin(2π f t + φ_i)`, com φ_i dado pela CPPN para cada voxel de músculo.
- **Nível 2 (reflexos):** uma MLP minúscula, **com pesos compartilhados por todos os voxels de músculo** (ex.: 6 → 8 → 2).
  - Entradas: `sin(2πft+φ_i)`, `cos(…)`, toque no chão (algum canto em contato), deformação volumétrica do voxel, média de `s` das vizinhas no passo anterior e `bias`.
  - Saídas: modulação de amplitude ∈ [0, 1] e deslocamento de fase.
  - Pesos num segmento de genoma de tamanho fixo, evoluído por perturbação gaussiana (não NEAT).
- O nível 2 só é ligado nos mundos Escadaria e Desafio, e no experimento E5.

## 8. Evolução (core/evo)

### 8.1 Fitness
- Padrão: deslocamento horizontal do centro de massa entre t = 0,5 s e t = T, no plano horizontal, em qualquer direção. **T = 20 s na evolução** (decidido no DIARIO: em 6 s o ranking quase não prevê o de 40 s, Spearman 0,23, e quem anda em círculos ganha). A nota é **só a distância**; as métricas de comportamento (§4.4) não entram nela. **Nos mundos com obstáculo, a direção é fixa (+x).**
- Oceano: o mesmo, em 3D, sem o eixo vertical.
- Escadaria: altura máxima alcançada pelo centro de massa somada ao avanço em +x.

### 8.2 Modo Campeão: AG clássico
- População de 150 a 300; elitismo por espécie (o melhor de cada espécie com ≥ 5 membros passa intacto); seleção por torneio (k = 3) dentro da espécie.
- **Operadores da disciplina** (ligáveis individualmente por config, para o E2):
  - **Mutação variável:** multiplicador global das probabilidades e de σ. Sobe ×1,5 após `g_stag` gerações sem melhora do melhor e volta ao normal ao melhorar (teto e piso configuráveis).
  - **Predação (Crocomo & Simões, artigo lido):** duas formas, implementadas em `neat.cpp`. *Randômica:* o pior indivíduo é substituído por um aleatório. *Por síntese:* o pior recebe o **consenso** da população (no artigo, o valor mais comum de cada gene). Adaptação para NEAT: entram os genes de conexão (por nº de inovação) presentes na maioria da população, com peso = mediana; a ativação de cada nó oculto é a mais comum e a frequência é a mediana. No artigo, as duas juntas reduziram as gerações necessárias de 700 para 488. Documentar a adaptação no README de entrega.
  - **Genocídio:** após `g_geno` gerações sem melhora, mantém os `k_keep` melhores e reinicializa o resto aleatoriamente (topologia mínima).
- Log por geração: melhor, média, desvio, nº de espécies, taxa de mutação atual e diversidade (variância de descritores).
- **Custos (2026-11-06):** `--size-cost C` (nota × (1 − C·voxels/grade), Cheney 2013) e `--material-cost M,S,R` (custo por voxel de músculo, mole e osso; sugerido 1; 0,35; 0,2, com base em Elia 1992). Sem custo, o AG converge para um cubo maciço de músculo.

### 8.2b Modo AFPO com proteção do estreante (passo 5, `--selection afpo`)
- μ pais (25) → 1 filho por pai (corpo **ou** ritmo) + 1 imigrante aleatório → Pareto (frentes) entre **distância ↑, idade ↓, energia de manutenção ↓** (os custos por material como objetivo, não como desconto: preserva variabilidade).
- **Proteção** (Cheney 2018): a idade do filho zera quando a mutação foi de corpo; `--no-protection` = idade herdada (braço de controle).
- Operadores do professor: imigrante = predação randômica; síntese = o pior vira o consenso; genocídio; mutação variável = mais mutações seguidas por filho.
- Resultado (3 sementes, 250 gerações): o corpo volta a evoluir (5 a 12 trocas de forma por rodada), aparece osso (até 64%), composição de 9 a 100% de músculo; a proteção sozinha não mostrou efeito claro com n = 3. Detalhes no DIARIO.

### 8.3 Modo Zoológico: MAP-Elites (Mouret & Clune 2015)
- Grade **20×20**. Dois conjuntos de eixos implementados (`--descriptors`):
  - `body` (Mouret & Clune 2015): X = fração da grade ocupada, Y = fração de músculo;
  - `gait` (usado na rodada B): X = **força do músculo** (gene, exige `--evolve-amp`), Y = **pés no chão** (0 a 4).
  - Candidatos futuros: razão altura/comprimento, simetria bilateral, retidão.
- Inicialização com 500 genomas aleatórios (`--init`). Laço: escolher um elite uniformemente → mutação NEAT (cruzamento entre elites com p = 0,1) → avaliar → inserir se a casa estiver vazia ou se o fitness for maior.
- Avaliações em lotes de 64 a 256, paralelas entre as threads.
- Métricas: cobertura (% de casas cheias), QD-score (soma dos fitness), melhor fitness.
- Saídas em `runs/<nome>/`: `log.csv` por lote e `archive.json` (reescrito a cada 10% do orçamento). `runs/` não vai para o git; os resumos numéricos ficam no DIARIO.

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

Unidade de comprimento: **1 voxel = 10 cm, 1 kg** (`SimParams::voxelSize`), como em §4.1. Implementados hoje: `plains`, `ice` e `moon`; os demais são da fase 3.

## 9. Orçamento de computação

Máquina: i5-7300HQ (4 núcleos físicos, sem SMT), 11 GB visíveis no WSL2 (24 GB no host; aumentar via `.wslconfig` se necessário), GTX 1050 de 4 GB (CUDA 12.7 disponível no WSL, ainda não usada).

**Medido em 2026-11-04** (`genese-bench` e o mínimo de 5 execuções; corpos aleatórios com ~55% de preenchimento; 20 sub-passos/quadro):

| Grade | Voxels | Pontos | s por 10 s simulados (1 thread) | Avaliações/h (4 threads) |
|---|---|---|---|---|
| 6³ | 120 | 309 | ~0,6 | ~20 mil |
| 8³ | 270 | 660 | ~1,2 | ~10 mil |
| 10³ | 535 | 1250 | ~2,6 | ~5 mil |

Isso ficou **5 a 10× abaixo da estimativa inicial**. O perfil (gprof) mostra 69% do tempo no laço das molas, 15% nos músculos e 12% no volume. Não é limitado por sqrt/div, e flags do compilador não ajudam.

**Física nova (2026-11-05, 40 sub × 2 it):** 10³ = 12,0 s por 10 s simulados (1 thread), ou ~24 s por avaliação de 20 s; ~4 a 6 mil avaliações por noite de 10 h com 4 threads. **Na GPU (GTX 1050, float):** ~0,8 s por avaliação de 20 s, ~4 mil avaliações por hora, ~40 mil numa noite. A tabela abaixo é da física **antiga**.

**Custo com a configuração antiga (20 s por avaliação, métricas de pés ligadas, +30%):**

| Grade | s por avaliação (1 thread) | Zoológico de 6 mil avaliações (4 threads) |
|---|---|---|
| 6³ | ~1,1 (medido) | 31 a 41 min (medido) |
| 10³ | ~4 a 5 (estimado a partir dos 2,6 s / 10 s) | **~2,5 a 3,5 h** (estimado) |

Plano:
1. Avaliações de **20 s** na evolução (substitui o plano antigo de 6 s; ver §8.1).
2. Evolução em **10³**; rodadas longas à noite. Sementes múltiplas (≥ 5) nos experimentos finais.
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
- Build: `cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j4`. Testes: `./build/genese-tests` (54 verificações). Replays: `./build/genese-replay --world all`. Evolução: `./build/genese-evolve --name X --pop 100 --gens 40 --grid 10 --duration 20`. Zoológico: `./build/genese-zoo --name X --grid 10 --budget 6000 --duration 20 --evolve-amp --descriptors gait --seed 1`. Inspeção: `./build/genese-inspect runs/X/archive.json --duration 20 [--replay x,y --name X_cXX_YY]`. Galeria: `./build/genese-gallery --count 12`. Visualizador: `python3 -m http.server -d web 8765` → http://localhost:8765/viewer/ e /gallery/.
- Screenshots automáticos do visualizador: usar o `chrome-headless-shell` do Playwright (`~/.cache/ms-playwright/chromium_headless_shell-*/…/chrome-headless-shell --no-sandbox --password-store=basic --user-data-dir=<tmp> --use-angle=swiftshader --enable-unsafe-swiftshader --window-size=1280,720 --virtual-time-budget=6000 --screenshot=out.png "http://localhost:8765/viewer/?r=lagarta_plains.json&t=4.2"`). O Chrome completo trava no WSL (chaveiro/D-Bus). O `?t=` ativa o modo foto (3 quadros e para). WASM: `source ~/emsdk/emsdk_env.sh && emcmake cmake -B build-wasm && cmake --build build-wasm` (Emscripten 7.0.0; por enquanto só o `genese-detcheck`). Determinismo: `tests/determinism_wasm.sh`. Confirmação na CPU de uma rodada da GPU: `python3 experiments/confirmar_cpu.py runs/X`.
- Toda config de experimento é JSON versionado em `experiments/`; nenhum parâmetro mágico fixo no código sem um default documentado.

## 14. Roadmap

> As datas das fases são **metas internas** para sobrar folga (sempre surgem problemas no meio do caminho), não prazos da disciplina. O único prazo real é a apresentação em dezembro (data ainda indefinida).

- [x] **Fase 1 (4/nov):** detmath, PCG32, grade de voxels, física (Jacobi implícito simétrico), controle de nível 1, avaliação com anti-trapaça, replay JSON, bench, 21 testes, visualizador Three.js com pele Catmull-Clark. *Entrega: lagarta 3,17 m e quadrúpede 1,78 m em 10 s; bloco simétrico 0,000 m.*
- [ ] **Fase 2 (4 a 20/nov), em andamento:**
  - [x] CPPN-NEAT, AG com mutação variável, predação (randômica e por síntese) e genocídio; CLIs multithread `evolve`, `zoo`, `inspect`, `gallery`; 30 testes.
  - [x] Métricas de comportamento (§4.4) e estudo da duração (20 s).
  - [x] Rodada A (força do músculo ±20% × ±10%) e rodada B (força evoluída, eixos força × pés), ambas em 6³ com 1 semente. Resultados no DIARIO.
  - [x] Galeria de corpos e correções da CPPN (ativações centradas, `centerFalloff`).
  - [x] **Estudo da receita do evosoro** e de Cheney 2013/2018 (`docs/ESTUDO_EVOSORO.md`).
  - [x] Passo 1: medição das mutações (`genese-mutstats`). A antiga mudava ~40% do corpo por filho e gerava 11% de clones.
  - [x] Passo 2: mutação estilo evosoro (`small`) + piso de tamanho de 25%. Testes: 34/34.
  - [x] Passo 3: teste do osso (`genese-bonetest`); adotado 40 sub × 2 it, ω = 1,0 (osso 19×). 35/35 testes.
  - [x] Passo 3b: física em GPU (CUDA). Double bit a bit igual à CPU; float "cada ponto calcula a sua força" + coordenadas locais ≈ 0,8 s por avaliação de 20 s em 10³ (~7× os 4 núcleos), a ≤ 1% da CPU na maioria das criaturas. `genese-evolve-gpu`/`genese-zoo-gpu --gpu`. Falta: métricas de comportamento na GPU.
  - [x] Passo 4: teto da força do músculo em 20%.
  - [x] Custos de tamanho e por material (`custo1`, `custo2`).
  - [x] Passo 5: genoma separado + AFPO com proteção; experimento A × B, 3 sementes (`experiments/passo5.sh`). 54/54 testes.
  - [ ] AFPO no zoológico (MAP-Elites) e população final gravada para medir variabilidade.
  - [x] Passada de confirmação na CPU (`experiments/confirmar_cpu.py`; sem viés sistemático do float, mas o caos faz uma avaliação isolada diferir até ~12× em 1 a 4% dos campeões, e as elites da GPU saem infladas pela seleção; ver DIARIO 19/11. A antiga frase "4% em média" estava desatualizada).
  - [x] Build WASM (Emscripten 7.0.0) e teste de determinismo nativo × WASM (`tests/determinism_wasm.sh`): idênticos bit a bit.
  - [x] Criatura ao vivo no navegador: `Evaluation` incremental, `wasm/live.cpp` (embind), chave "ao vivo (WASM)" no visualizador; nota do navegador = nota gravada.
  - [x] Rodada longa B, 500 gerações, sementes 4 a 6: 18,3 / 22,1 / 26,3 m na CPU; formas com "pé", ainda sem pernas longas.
  - [ ] Nota robusta (várias tentativas), capotado por "voltas por segundo", controle de simetria contra CPPNs aleatórias.
  - [ ] Experimentos E1–E4 com ≥ 5 sementes. *Entrega: trabalho apresentável.*
- [x] **Fase 2,5:** física em CUDA (ver passo 3b). Pendente: métricas de comportamento (pés, retidão, rotação) na GPU, para o zoológico com eixos de marcha.
- [ ] **Fase 3 (18 a 28/nov):** mundos, controle nível 2 (sentidos), **corridas** (rampas, curvas, obstáculos), **Arena** (sumô entre criaturas, coevolução, placar Elo, torneio do zoológico), E5–E7, build WASM + teste de determinismo. Possível caminho para membros: híbrido estilo Karl Sims (grafo de membros revestido de voxels), ainda não decidido.
  - [x] Terreno cego, etapas 1, 2 e 5 (calibração dos obstáculos, abuso da parede, modo ao vivo com pista): ver DIARIO 22 e 23/11. A calibração de 23/11 era provisória (media o detector antigo); foi **refeita em 24/11** com o detector V2 (`calibratedTrackSpec()`: degrau 7,8–27,9 cm, cerca 7,0–27,7, buraco 28,8–59,3, lombada 5,2–24; 22 corpos × 5 fases de contato, IC por bootstrap; DIARIO 24/11).
  - [x] Terreno cego, etapa 3 (`genese-evolve --track-per-gen 1 [--track-spec calibrated]`: uma pista por geração comum a todos, pais reavaliados, nota = média acumulada, recorde por 3 pistas de validação). Portão de identidade de 40 gerações (GPU, opção desligada) passou: arquivos byte a byte iguais ao executável congelado. Etapa 4 (banco de 20 pistas inéditas, confirmação na CPU) e E3-4 feitas; E-0 (variância pista × corpo: 17%, normalização mantida) e piloto de 30 gerações (`TR_piloto_s12`, 1,81 simulações/s, 1,6% inválidas) em 24/11; falta a régua aprovada pelo Felipe (item 9). Achado do piloto: o sentido da marcha de um corpo bidirecional é decidido pelo arredondamento float × double; **corrigido em 25/11 pela pista espelhada com nota |dx|** (`trackMirror`, auditoria 2 §3.2) e `wallFrictionScale`; ver DIARIO 24 e 25/11.
  - [x] **Sentidos e cérebro (controle de nível 2), código pronto (27/11, Coder; nada lançado):** visão 1D por convolução, rede por voxel com mensagens pelos 6 lados e memória, atuação residual com autoridade total, na CPU, GPU (kernel separado, double) e WASM + visualizador. Cérebro mudo = cego bit a bit (CPU, GPU double e float; portões byte a byte contra a TR_s12/TR0_s12 e o congelado antigo); CPU double = GPU double com cérebro ativo; +8% por geração na GPU. Filas do piloto, CO, CF e ablações preparadas, executável congelado em `runs/bin_sentidos/` (`experiments/sentidos.md5`). Falta: aprovar a régua (plano §5.7) e rodar. Ver `docs/RELATORIO_CODER_SENTIDOS_2026-11-27.md`.
  - [x] **Evolução incremental, código pronto (29/11, Coder; nada lançado):** etapas que começam da população final da anterior (`--init-pop`), corpo travado por indivíduo (`--freeze-body`, trava que aborta, síntese por grupo de corpos idênticos), transição de cérebro neutra ao liberar sentidos (`brainRelease`; identidade conferida na partida, `identidadeEtapa=OK`), pistas pareadas por tempo absoluto (`--track-seed/--track-gen-offset`) e **checkpoint/retomada exata** (`--save-state-at`, `--resume`: 3 + 2 gerações = 5 diretas, byte a byte; serve para estender uma etapa de 300 para 400). Sanidade S1–S10 e teste do testador, análise `experiments/incremental_analise.sh`, filas preparadas (`experiments/incremental_s1X_{A,B,C,extA,extB,extC}.txt`), executável congelado em `runs/bin_incremental/`. Decisão do Felipe: 300 gerações por etapa, +100 se sobrar tempo. Ver `docs/RELATORIO_CODER_INCREMENTAL_2026-11-29.md`.
  - [x] (02/12) **Natureza:** corpo fixo de GRADE (`--fixed-grid quadrupede10|lagarta10|hexapode10|arquivo`; a grade vai gravada no genoma, `Genome::fixedGrid`; só a fase dos músculos e o cérebro evoluem). Fila `experiments/natureza_jobs.txt` preparada, NÃO lançada. Ver DIARIO 02/12.
- [ ] **Fase 4 (25/nov a 5/dez):** site completo, README de entrega, revisão dos comentários, roteiro do vídeo.
  - [x] (03/12) **Fechamento dos experimentos:** a evolução incremental (nenhuma pergunta passa na régua; o cérebro no corpo travado ajudou +21% e +64% nas sementes 13 e 14), a opção B (corpos bons: cérebro +3% e +6%, visão sem uso) e a Natureza (lagarta 7,1 m; cérebro ajuda os de pernas +16% e +19% e atrapalha a lagarta) têm relatório (`docs/RELATORIO_INCREMENTAL_2026-12-03.md`, `docs/RELATORIO_CFB_NATUREZA_2026-12-03.md`), todos descritivos ou "não aparece pela régua". README §7.5 e §7.6.
  - [x] (03/12) **Site:** páginas Duelo ("Escolha seu competidor", 22 cartas, inclusive Nigiri, Degrau Sabido/Teimoso, Banquinho e Bacon Saltitante) e Cérebro (título corrigido: a visão não é usada), faixa "Quanto custou" (simulações, não bichos), WASM recompilado com o `--fixed-grid` (nativo × WASM bit a bit nos bichos novos; um WASM anterior à Natureza ignorava a grade em silêncio) e `experiments/publicar_site.sh` (monta `dist/` só com o versionado). Falta publicar (o orquestrador) e o teste em celular e GPU reais.
  - [x] (25/11) Abertura (o recordista de 36,17 m ao vivo + trilha dos recordistas), **corrida de fantasmas** (até 8 campeões na mesma prova, planície ou pista espelhada, simulados no navegador via WASM; pronta para os campeões do terreno por arquivo de dados) e página **Ciência** (gráficos SVG de números copiados dos relatórios, conferidos por `analysis/verificar_ciencia.py`). Ver DIARIO 25/11. Faltam: zoológico, laboratório, README de entrega, vídeo, teste em celular e em GPU real.

## 15. Questões em aberto

- **Formas pobres (a questão principal):** as elites são prismas, cunhas e blobs. Causas prováveis: grade 6³, CPPNs com ~1,9 nós ocultos, e nenhuma pressão por formas não triviais. Em estudo: receita do evosoro (§6.4) e, para "bichos com membros", o híbrido estilo Karl Sims.
- **Força do músculo e membros (varredura planejada, 10/11):** 20% (feito, L500), 6%, 10% e 14%, mesmas sementes 4 a 6, 500 gerações, AFPO com proteção. Começar por 6%. Medir a forma com números (pés, protuberância). Tensão com a fase 3: músculo fraco pode não pular obstáculos.
- **Arena:** exige colisão entre corpos moles (não existe). Maior risco técnico da fase 3.
- **Sensibilidade caótica do fitness:** medida na rodada A. Com músculo ±20%, depois de arredondar os pesos em 10⁻⁶ só 36% das elites dão o mesmo resultado, e 96 de 394 mudam mais de 25% (com ±10%: 65% iguais, 23 mudam mais de 25%). Considerar fitness = pior ou média de 2 ou 3 variações.
- **Simetria emergente (medido em 11/11):** campeões com mediana 0,68 contra 0,69 de CPPNs aleatórias: a simetria **não** surgiu pela seleção. Candidata a empurrão explícito (corpo com |x|, ritmo com x), com controle.
- Contraste rígido/mole fraco no Jacobi (§4.1).
- Replays antigos (`proto1`, `zoo1`) não são reproduzíveis com o código atual (ativações mudaram).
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
- E. Simões, material da disciplina SSC0713 (inclui *Predação por Síntese*, Crocomo & Simões)
- A. Cully, J. Clune, D. Tarapore, J.-B. Mouret, *Robots that can adapt like animals*, Nature 2015
- evosoro (código do laboratório de Bongard/Kriegman/Cheney): https://github.com/skriegman/evosoro

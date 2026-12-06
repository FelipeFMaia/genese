# Gênese: robôs moles que se inventam sozinhos

Trabalho da disciplina **SSC0713 – Sistemas Evolutivos Aplicados à Robótica** (ICMC-USP, Prof. Eduardo do Valle Simões).

Um algoritmo evolutivo inventa, ao mesmo tempo, o **corpo** e o **jeito de andar** de criaturas de gelatina em 3D, no estilo dos *Xenobots* (Kriegman et al., 2020; Cheney et al., 2013). O simulador de física de corpo mole, o algoritmo evolutivo, a versão para GPU e o site foram escritos do zero, em C++17 e JavaScript, sem biblioteca de física nem de evolução.

- **Site (ao vivo):** https://genese-8eb.pages.dev — publicado com `experiments/publicar_site.sh` + Cloudflare Pages.
- **Vídeo explicativo:** *(colocar aqui o link do vídeo, gravado por um integrante do grupo)*
- **Integrantes do grupo:** *(preencher: nomes e números USP)*
- **Repositório:** https://github.com/FelipeFMaia/genese

> **Em 2 minutos:** abra o [site](https://genese-8eb.pages.dev) (Abertura → Duelo "Escolha seu competidor" → Ciência) e leia o [guia da apresentação](docs/Genese_guia_da_apresentacao.pdf) (PDF de 10 páginas: o projeto, a teoria de cada técnica, os resultados e as perguntas prováveis). Uma versão mais longa e narrativa, para quem não conhece o assunto, está em [`docs/Genese_explicado_para_o_grupo.pdf`](docs/Genese_explicado_para_o_grupo.pdf).
>
> **Para quem corrige:** o caminho mais curto é (1) ler a seção [A pergunta e o que foi feito](#1-a-pergunta-e-o-que-foi-feito), (2) rodar a seção [Compilar e testar](#4-compilar-e-testar) e a [evolução curta](#51-uma-evolução-curta), (3) abrir o [site](#53-o-site-e-o-visualizador) e (4) ler a seção [Resultados](#7-resultados), em que cada número aponta o relatório de onde foi copiado.

---

## Sumário

1. [A pergunta e o que foi feito](#1-a-pergunta-e-o-que-foi-feito)
2. [Arquitetura](#2-arquitetura)
3. [Instalar as dependências](#3-instalar-as-dependências)
4. [Compilar e testar](#4-compilar-e-testar)
5. [Como rodar](#5-como-rodar)
6. [Os operadores do professor, adaptados ao NEAT](#6-os-operadores-do-professor-adaptados-ao-neat)
7. [Resultados](#7-resultados)
8. [Limites e honestidade científica](#8-limites-e-honestidade-científica)
9. [Estrutura de pastas](#9-estrutura-de-pastas)
10. [Mapa da documentação (`docs/`)](#10-mapa-da-documentação-docs)
11. [Créditos e referências](#11-créditos-e-referências)

---

## 1. A pergunta e o que foi feito

**Pergunta científica.** Se deixarmos a seleção natural simulada desenhar o corpo e o controle de um robô mole ao mesmo tempo, *o que ela inventa?* E o que muda nesse resultado quando mudamos (a) os operadores do algoritmo (mutação variável, predação, genocídio), (b) o ambiente (planície ou pista com obstáculos) e (c) o controle (um ritmo fixo por músculo ou um cérebro com sentidos)? A medida de sucesso é a distância que o centro de massa percorre em 20 s simulados, mas o interesse principal é a **diversidade e a forma** dos corpos que aparecem, e não só a nota.

**O que é uma criatura.** Uma grade 3D de até 10 × 10 × 10 voxels (cada voxel mede 10 cm e pesa 1 kg). Cada voxel é vazio, mole, rígido (osso) ou **músculo**. Os músculos incham e encolhem em ritmo senoidal (20% de amplitude no máximo, 0,5 a 4 Hz), cada um com a sua fase.

**Como ela é descrita (genoma).** Uma **CPPN** (rede que recebe as coordenadas x, y, z de uma célula e diz se há voxel ali, de que material e com que fase), evoluída por **NEAT** (Stanley & Miikkulainen, 2002). Um genoma pequeno gera um corpo regular e independe da resolução da grade (Stanley, 2007; Cheney et al., 2013). O genoma tem uma parte de **corpo** e uma parte de **ritmo**, isoladas entre si; opcionalmente, um **cérebro** (rede com pesos compartilhados por todos os voxels, com sentidos e mensagens entre vizinhos).

**Como ela é simulada.** Física própria de pontos e molas: cada canto de voxel é um ponto, cada voxel tem 28 molas e uma energia de volume (comportamento de gelatina), integradas por **Euler implícito resolvido com iterações de Jacobi** (40 sub-passos por quadro × 2 iterações). Jacobi, ao contrário de Gauss-Seidel, não depende da ordem dos pontos, o que preserva a simetria física (um corpo simétrico não "escorrega" para um lado). A simulação é **determinística bit a bit** entre a versão nativa e a versão WebAssembly (sem `-ffast-math`, sem FMA, sem `sin/exp` da libm, gerador aleatório PCG32 próprio). Detalhes e decisões medidas em [`PROJETO_TECNICO.md`](PROJETO_TECNICO.md) §4.

**Como ela evolui.** Dois algoritmos sobre o mesmo genoma:

- **AG clássico NEAT** com especiação e os operadores da disciplina;
- **AFPO** (*Age-Fitness-Pareto Optimization*, Schmidt & Lipson, 2011) com a **proteção do estreante** (Cheney et al., 2018): os pais geram filhos por mutação de corpo *ou* de ritmo, e a seleção é por frentes de Pareto em três objetivos: **andar mais**, **ser mais jovem** e **gastar menos energia de manutenção** (músculo custa mais que osso). É o modo usado nas campanhas.

Há também o **MAP-Elites** (Mouret & Clune, 2015), que guarda a melhor criatura de cada "tipo" num mapa 20 × 20 (o "zoológico").

**Estado do projeto.** Funcionam: o núcleo C++ (física, genoma, AG, AFPO, MAP-Elites), a evolução na GPU, o build WebAssembly e o site (abertura com a faixa "quanto custou", corrida de fantasmas, "Escolha seu competidor" (duelo), página Cérebro, página Ciência, visualizador e galeria). Os experimentos já concluídos estão na [seção 7](#7-resultados). Ainda **não** existem: o "zoológico" navegável e o "laboratório" de evolução ao vivo no site, a Arena (sumô entre criaturas) e os experimentos E1, E3, E4, E6 e E7 do plano original (`PROJETO_TECNICO.md` §12). A campanha de evolução incremental, a opção B (corpos bons) e a Natureza (corpos desenhados à mão) terminaram e têm relatório (seções 7.5 e 7.6); nenhuma delas reivindica um efeito "significativo".

---

## 2. Arquitetura

```
                  genoma (CPPN-NEAT, JSON com 17 dígitos por peso)
                                      │
        ┌─────────────────────────────┼──────────────────────────────┐
        ▼                             ▼                              ▼
 NÚCLEO C++17 (core/)         GPU / CUDA (gpu/)             WASM (wasm/ + Emscripten)
 física, genoma, AG/AFPO,     a mesma física em float,      a mesma física no navegador,
 MAP-Elites, avaliação        centenas de criaturas         criatura "ao vivo", bit a bit
 (nativo, double)             por lote, só para evoluir     igual ao nativo
        │                             │                              │
        └─────── apps/ (programas de linha de comando) ─────────────┘
                 evolve · zoo · inspect · replay · gallery · bench · ...
                                      │  JSON (campeões, replays, trilhas)
                                      ▼
                          SITE (web/, Three.js, sem build)
              abertura · corrida · ciência · replays · galeria
```

| Camada | Pasta | Papel |
|---|---|---|
| **Núcleo C++** | [`core/`](core/) | Biblioteca estática sem dependências externas (só a STL): matemática determinística, física (`SoftBody`), corpo, genoma CPPN-NEAT, controle, avaliação, algoritmos evolutivos, E/S. Compilada para nativo e para WASM com as mesmas flags. |
| **Programas** | [`apps/`](apps/) | Executáveis finos sobre o núcleo: `genese-evolve` (AG e AFPO), `genese-zoo` (MAP-Elites), `genese-inspect`, `genese-reeval`, `genese-replay`, `genese-gallery`, `genese-bench`, `genese-trackcal` e outros. |
| **GPU / CUDA** | [`gpu/`](gpu/) | A mesma física reescrita como kernel CUDA (um bloco por criatura). Em `double` bate **bit a bit** com a CPU; em `float` (o usado na evolução, porque a GTX 1050 faz `double` 32× mais devagar) diverge da CPU em geral ~1% na planície, mas de forma bem maior em alguns bichos e nas pistas com obstáculos (a nota de um mesmo bicho chegou a mudar 0,1 a 3,7 m em notas de 2 a 10 m; seção 7.5), e por isso **toda criatura evoluída na GPU é confirmada na CPU** antes de virar resultado. Se a GPU recusa algo (cérebros de formatos diferentes, criatura grande demais), a evolução cai para a CPU e avisa; a GPU nunca simula em silêncio algo diferente da CPU. |
| **WebAssembly** | [`wasm/`](wasm/) | `live.cpp`: o mesmo núcleo exposto ao JavaScript (embind) para simular uma criatura quadro a quadro no navegador. É idêntico bit a bit à **CPU em `double`** (a confirmação), não à GPU em `float` que fez a evolução: reproduz a nota gravada pela confirmação na CPU (conferido para os 41 campeões do site, ver `web/data/LEIAME.md`; em 03/12, também em cinco bichos novos, um deles com corpo de grade fixa). |
| **Site** | [`web/`](web/) | Páginas estáticas com Three.js 0.170 (módulos ES, sem etapa de build): abertura, corrida de fantasmas, "Escolha seu competidor" (duelo), página Cérebro, página Ciência (gráficos de dados versionados), visualizador de replays, galeria de corpos. |
| **Análise** | [`analysis/`](analysis/) | Scripts Python (só biblioteca padrão) e C++ que leem os resultados em `runs/` e calculam as estatísticas dos relatórios. Nenhum refaz simulação, exceto as ferramentas de reavaliação na CPU. |
| **Testes** | [`tests/`](tests/) | `test_core.cpp` (milhares de verificações), determinismo nativo × WASM (`determinism_wasm.sh`), CPU × GPU. |

**Determinismo (decisão D7).** O treino roda no nativo/GPU e o site re-simula no navegador. Para a criatura do site ser a *mesma* do treino, nada na simulação pode depender da máquina: `-O2 -fno-fast-math -ffp-contract=off`, funções `sin/cos/exp/tanh/log` próprias (`core/math/detmath.hpp`), PCG32 com semente explícita, ordem de soma fixa, nenhuma iteração de `unordered_map`. Uma simulação roda numa thread só; o paralelismo é *entre* avaliações.

---

## 3. Instalar as dependências

Testado em **Ubuntu 22.04 sob WSL2** (g++ 11.4, CMake 3.22, Python 3.10, Node 22). Funciona em Linux comum; no Windows, use o WSL2.

| Para quê | O que instalar | Obrigatório? |
|---|---|---|
| Compilar o núcleo, os programas e rodar os testes | `g++` ≥ 9 (C++17), `cmake` ≥ 3.16, `make` | **Sim** |
| Servir o site localmente e rodar as análises | `python3` ≥ 3.8 (só biblioteca padrão) | Para o site e a análise |
| Ver o site | Navegador moderno (Chrome, Edge ou Firefox) com WebGL2 e **acesso à internet**: o Three.js é carregado da CDN `cdn.jsdelivr.net` (versão fixa 0.170.0) | Para o site |
| Evoluir na GPU | NVIDIA com driver recente e **CUDA Toolkit 12.x** (`nvcc`). O `CMakeLists.txt` compila para a arquitetura `sm_61` (GTX 1050, Pascal); em outra placa, troque `CUDA_ARCHITECTURES 61` | Opcional |
| Recompilar o WebAssembly e rodar o teste nativo × WASM | **Emscripten** (emsdk), que já traz um `node` recente (≥ 18). O projeto usou o Emscripten 7.0.0 | Opcional |

Passo a passo no Ubuntu/Debian:

```bash
# (a) obrigatório: compilador, CMake e Python
sudo apt update
sudo apt install -y build-essential cmake git python3

# (b) opcional: CUDA (veja https://developer.nvidia.com/cuda-downloads; no WSL2 instale só o
#     toolkit, o driver é o do Windows). Confira com:
/usr/local/cuda/bin/nvcc --version     # o projeto usou o CUDA 12.6

# (c) opcional: Emscripten e Node
git clone https://github.com/emscripten-core/emsdk.git ~/emsdk
cd ~/emsdk && ./emsdk install latest && ./emsdk activate latest   # o projeto usou 7.0.0
source ~/emsdk/emsdk_env.sh      # coloca emcc e o node do próprio emsdk no PATH (basta para o teste nativo × WASM)
```

Não há nenhuma biblioteca C++ nem pacote Python para instalar. Os binários do WebAssembly usados pelo site já estão versionados em `web/viewer/wasm/`, então **o site funciona sem o Emscripten**.

---

## 4. Compilar e testar

Todos os comandos são rodados da raiz do repositório.

### 4.1 Núcleo e programas (CPU)

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4            # troque -j4 pelo nº de núcleos; use -j2 numa máquina com pouca RAM
```

Gera `build/genese-evolve`, `genese-zoo`, `genese-inspect`, `genese-reeval`, `genese-replay`, `genese-gallery`, `genese-bench`, `genese-mutstats`, `genese-bonetest`, `genese-trackcal`, `genese-detcheck` e `genese-tests`. As flags de determinismo (`-O2`, `-fno-fast-math`, `-ffp-contract=off`) estão no `CMakeLists.txt`.

### 4.2 Testes

```bash
./build/genese-tests               # testes do núcleo: física, determinismo, simetria, genoma, operadores, GPU-independentes
```

O programa imprime cada teste e, no fim, o total de verificações e de falhas. Todas devem passar. Em 03/12, no HEAD, a suíte deu **5237 verificações, 0 falhas** (cerca de 20 minutos). A suíte é longa (faz evoluções curtas de verdade); rode sem pressa. Para o determinismo entre processos e entre CPU e WASM, veja 4.4.

### 4.3 GPU (opcional)

```bash
cmake -B build-cuda -DCMAKE_BUILD_TYPE=Release -DGENESE_CUDA=ON \
      -DCMAKE_CUDA_COMPILER=/usr/local/cuda/bin/nvcc
cmake --build build-cuda -j2
```

Acrescenta `genese-evolve-gpu`, `genese-zoo-gpu` (os mesmos programas, com a opção `--gpu`), `genese-gpu-proto` (valida a física na GPU: o caminho em `double` tem de bater bit a bit com a CPU), `genese-gpu-check` (confere o avaliador da GPU contra o da CPU, criatura por criatura) e `genese-gpu-terrain-test` (contato com o terreno, ponto a ponto).

```bash
./build-cuda/genese-gpu-proto --batch 8 --seconds 2                # a GPU confere com a CPU
./build-cuda/genese-gpu-check runs/<rodada>/best.jsonl --max 8     # nota da CPU × nota da GPU
```

Sem `-DGENESE_CUDA=ON` nada de CUDA é compilado.

### 4.4 WebAssembly (opcional)

```bash
source ~/emsdk/emsdk_env.sh
emcmake cmake -B build-wasm
cmake --build build-wasm           # gera build-wasm/genese-detcheck.js e genese-live.mjs/.wasm
```

O alvo `genese-live` copia sozinho `genese-live.mjs` e `genese-live.wasm` para `web/viewer/wasm/` (os arquivos que o site carrega). O teste de determinismo compara a saída nativa e a WASM, bit a bit, de criaturas feitas à mão e de genomas evoluídos (planície, pista com obstáculos, queda radial, cérebro ativo, e o modo "ao vivo" do site):

```bash
tests/determinism_wasm.sh runs/<rodada>/best.jsonl 20     # precisa de build/ e build-wasm/ prontos e do node
```

O primeiro argumento é qualquer `.jsonl` de genomas (por exemplo, o `best.jsonl` de uma evolução curta, ver 5.1).

---

## 5. Como rodar

### 5.1 Uma evolução curta

Esta é uma **evolução de demonstração (calibração, não é o experimento)**: grade 6³, população de 12, 5 gerações e avaliações de 4 s, para terminar em poucos minutos na CPU. A escala de referência dos resultados é **grade 10³, 20 s por avaliação e centenas de gerações** (veja 5.2).

```bash
./build/genese-evolve --name demo --selection afpo --grid 6 --pop 12 --gens 5 \
                      --duration 4 --threads 2 --no-replays
```

Cria `runs/demo/` com `log.csv` (uma linha por geração), `best.jsonl` (o melhor genoma de cada geração), `lineage.csv` (linhagem), `population.jsonl` (população final) e `config.txt` (todos os parâmetros e a proveniência do executável: hash do git e md5). Sem `--selection afpo`, roda o AG clássico NEAT com os operadores da disciplina. Todas as opções estão no cabeçalho de [`apps/evolve/main.cpp`](apps/evolve/main.cpp).

Para olhar o resultado:

```bash
./build/genese-evolve --name demo2 --selection afpo --grid 6 --pop 12 --gens 5 --duration 4 \
                      --threads 2 --viewer web/viewer/data      # com replays dos marcos da linhagem
python3 -m http.server -d web 8765                              # e abra http://localhost:8765/viewer/
```

### 5.2 Uma rodada de verdade (escala de referência)

```bash
# AFPO com proteção do estreante, custos por material, 10³, 20 s (CPU: ~24 s por avaliação)
./build/genese-evolve --name minha_rodada --selection afpo --grid 10 --pop 25 --gens 500 \
      --duration 20 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --seed 7 --threads 4

# O mesmo na GPU (~0,8 s por avaliação de 20 s, ~7× mais rápido que os 4 núcleos; `PROJETO_TECNICO.md` §9)
./build-cuda/genese-evolve-gpu --gpu --selection afpo --grid 10 --pop 25 --gens 500 --duration 20 \
      --threads 1 --material-cost 1,0.35,0.2 --muscle-amp 0.20 --min-fill 0.10 --seed 7 --name minha_rodada

# Confirmação na CPU (double) dos campeões de uma rodada feita na GPU (obrigatória para reportar números;
# usa o genese-gpu-check do build CUDA). Só na CPU, com K notas por indivíduo: build/genese-reeval runs/minha_rodada
python3 experiments/confirmar_cpu.py runs/minha_rodada
```

Uma rodada assim leva horas. As filas das campanhas descritas na seção 7 estão em `experiments/` (arquivos `*_jobs.txt` e `lancar.sh`, que recusa lançar com código não commitado e confere a sanidade de cada rodada com `analysis/sanidade.py`).

### 5.3 O site e o visualizador

```bash
python3 -m http.server -d web 8765
```

| Endereço | O que mostra |
|---|---|
| `http://localhost:8765/` | **Abertura:** o recordista da campanha longa correndo ao vivo (simulado no navegador pelo WASM) e a trilha dos recordistas da geração 0 à 1.408 |
| `/corrida/` | **Corrida de fantasmas:** até 8 campeões na mesma pista (planície ou pista de obstáculos), cada um simulado no navegador |
| `/duelo/` | **Escolha seu competidor:** cartas de bichos (sem nota na carta), corrida ao vivo de 2 a 4 deles na planície ou na pista de obstáculos, simulados no navegador, e revanche |
| `/cerebro/` | **Cérebro:** um bicho com cérebro andando ao vivo, com botões para desligar o cérebro e tapar os olhos (as lesões do experimento dos sentidos) |
| `/ciencia/` | **Ciência:** gráficos dos resultados, cada número com a fonte (conferidos por `analysis/verificar_ciencia.py`) |
| `/viewer/` | **Replays:** criaturas feitas à mão, replays de rodadas e criatura ao vivo, uma de cada vez |
| `/gallery/` | **Galeria:** corpos desenhados por CPPNs aleatórias (sem física) |

Observações: a página precisa de internet para baixar o Three.js. Os replays do `/viewer/` não estão no git (são grandes): gere os das criaturas feitas à mão com `./build/genese-replay --world all` (reescreve `web/viewer/data/index.json`) ou os de uma evolução com `--viewer web/viewer/data`. As demais páginas usam apenas dados versionados em `web/data/`.

### 5.4 Outros programas

```bash
# Zoológico: MAP-Elites (a melhor criatura de cada tipo); na GPU, use genese-zoo-gpu --gpu.
# Escala de referência (6.000 avaliações em 10³ levam horas na CPU):
./build/genese-zoo --name zoo --grid 10 --budget 6000 --duration 20 --evolve-amp --descriptors gait --seed 1
# Teste rápido (calibração): ./build/genese-zoo --name zoo_teste --grid 6 --budget 32 --batch 16 --duration 3 --evolve-amp --descriptors gait

# Reavaliar um zoológico com todas as métricas e gerar replays de elites escolhidas
./build/genese-inspect runs/zoo/archive.json --duration 20 --replay 10,1 --name zoo_c10_01

# Criaturas feitas à mão (lagarta, quadrúpede, bloco) em planície, gelo e Lua
./build/genese-replay --world all

# Galeria de corpos de CPPNs aleatórias (alimenta /gallery/)
./build/genese-gallery --count 12

# Custo de uma avaliação nesta máquina
./build/genese-bench --sizes 6,8,10
```

---

## 6. Os operadores do professor, adaptados ao NEAT

A disciplina propõe quatro operadores para algoritmos genéticos: **mutação variável**, **predação randômica**, **predação por síntese** (Crocomo & Simões) e **genocídio**. No Gênese todos são ligáveis individualmente (`--no-varmut`, `--no-synth`, `--no-randpred`, `--no-genocide`), para poderem ser testados um a um. O genoma, porém, não é um vetor de bits: é uma rede NEAT de topologia variável, então cada operador precisou de uma adaptação. Código em [`core/evo/neat.cpp`](core/evo/neat.cpp).

| Operador | Ideia original | Adaptação no AG clássico NEAT (`Evolution::run`) | Adaptação no AFPO (`Evolution::runAfpo`) |
|---|---|---|---|
| **Mutação variável** | A taxa de mutação aumenta quando a evolução estagna e volta ao normal quando melhora. | Um multiplicador global (`mutationScale`) das probabilidades e do σ das mutações. Sobe ×1,5 a cada 4 gerações sem melhora do melhor (`varMutPatience`, `varMutFactor`), até o teto de 4,0, e volta a 1,0 ao melhorar. | O mesmo multiplicador, mas aplicado ao **nº de mutações seguidas por filho** (arredondado, de 1 a 4): cada mutação é pequena, e "mais mutação" é "mais mutações em cadeia". |
| **Predação randômica** | O pior indivíduo é substituído por um aleatório. | O 2º pior da população é reiniciado com um genoma aleatório viável. | A cada geração entra **1 imigrante aleatório** (idade 0) entre os candidatos à seleção de Pareto. |
| **Predação por síntese** | O pior recebe o **consenso** da população (no artigo, o valor mais comum de cada gene). Reduziu as gerações necessárias de 700 para 488 quando usada junto com a randômica. | O pior vira o **genoma de consenso**: cada gene de conexão (identificado pelo nº de inovação) presente em **mais da metade** da população entra, com peso = **mediana** dos pesos e "habilitado" = voto da maioria; a função de ativação de cada nó oculto é a **mais comum**; a frequência do ritmo é a **mediana**; o cérebro, se houver, é a mediana peso a peso. Genes que criariam ciclo são pulados. | O consenso entra como um candidato a mais da seleção de Pareto (`--synth-mode pareto`, com a idade mediana da população) ou substitui o pior depois do Pareto (`--synth-mode post`, padrão). Com o corpo travado (evolução incremental), o consenso só usa o maior grupo de corpos idênticos. |
| **Genocídio** | Depois de muitas gerações sem progresso, só os melhores sobrevivem e o resto é reinicializado. | Após 20 gerações sem melhora global (`genocidePatience`), mantém os 5 melhores e reinicializa o resto com genomas aleatórios de topologia mínima; zera o multiplicador de mutação. | Mesmo critério, com paciência configurável (`--genocide-patience`; as campanhas usaram 50). |

Fontes do desenho: `PROJETO_TECNICO.md` §8.2 e §8.2b. Efeito medido destes operadores: seção 7.1 (o ganho que apareceu foi na diversidade de formas, não na distância).

---

## 7. Resultados

Todos os números abaixo foram **copiados dos relatórios em `docs/`**, e cada linha cita o arquivo e a seção. Convenções: as distâncias são do centro de massa em **20 s simulados, grade 10³**, confirmadas **na CPU em `double`** (a mesma conta do site), salvo indicação; "n" é o número de sementes por braço; testes de Mann-Whitney exatos, δ de Cliff e Hodges-Lehmann (HL) com IC de 95% por bootstrap. Os relatórios separam o que foi pré-registrado do que é exploratório; aqui isso é mantido.

### 7.1 Os operadores e a proteção do estreante (E2 e campanha longa)

**Pergunta:** o limiar de proteção do estreante e os operadores do professor mantêm mais formas distintas entre os bons, sem piorar a distância? Quatro braços (atual, puro, corrigido, limiar) × 6 sementes, planície, 10³.

- O **limiar de proteção** (a idade só zera se a silhueta mudar em 5 células ou mais) manteve mais silhuetas distintas entre os bons do que o braço corrigido: **8,16 contra 3,04**, U = 2, p = 0,0087, δ = +0,89, HL = +4,99 [1,90; 7,58]. Teste primário, pré-registrado. Retirar a síntese e o genocídio (puro × atual) **não mudou** a diversidade: p = 0,94. [`docs/RELATORIO_E2_2026-11-20.md`](docs/RELATORIO_E2_2026-11-20.md) §1 e §3
- **Sem perda de distância demonstrada:** o melhor de cada rodada anda de 20 a 35 m em todos os braços (limiar × corrigido: medianas de 25,7 e 22,2 m, p = 0,48). Mesma fonte, §1 e §4.3.
- **Replicação com 6 sementes novas** (campanha longa, até 1.500 gerações): SD de **9,20 contra 3,93**, U = 4, **p = 0,026**, δ = +0,78, HL = +5,25 [2,95; 10,97]. O tamanho do efeito se repetiu. [`docs/RELATORIO_CAMPANHA_LONGA_2026-11-22.md`](docs/RELATORIO_CAMPANHA_LONGA_2026-11-22.md) §1
- **Ressalva dos próprios relatórios:** é diversidade "fina". Em famílias de forma que diferem em 50 células ou mais, os dois braços convergem para 1 a 2 famílias (2,2 contra 1,8 em B, p = 0,26). Mesma fonte, §1.
- **Até onde chega:** mediana do melhor bicho do limiar até a geração 1.499: **27,6 m** em 20 s; o melhor de 6 sementes: **36,17 m** (estável: CV 0,000). Da geração ~480 à 1.499 o ganho é de +2,3 a +2,6 m (~9 a 11%), positivo nas 6 sementes. Mesma fonte, §1.
- **Caos:** a nota de 12% dos corpos varia mais de 10% com uma perturbação de 10⁻⁹ na frequência; por isso os números reportados são sempre da CPU, com várias réplicas. [`docs/RELATORIO_E2_2026-11-20.md`](docs/RELATORIO_E2_2026-11-20.md) §1

### 7.2 Resultados negativos que também contam

- **Reavaliar os sobreviventes (RE)** para combater "campeões-fantasma" da GPU: sem diferença na primária (inflação dos 5 melhores 0,14 m contra 0,37 m, HL = −0,14 m [−0,81; +0,33], p = 0,39); o problema que o mecanismo corrige quase não existia no ponto medido. [`docs/RELATORIO_RE_SH_2026-11-24.md`](docs/RELATORIO_RE_SH_2026-11-24.md) §0
- **Queda radial para tirar os corpos das paredes da grade (SH_f8):** o tratamento funcionou (fração de voxels na casca de 0,56 para 0,07) e a ramificação ficou igual (p = 0,59), mas a **distância caiu** de 24,6 para 12,5 m (U = 1, p = 0,0043, HL = −13,75 m [−19,10; −6,32]). Decisão: descartar. Mesma fonte, §0.

### 7.3 O terreno cria pernas? (TR × TR0)

**Pergunta:** um bicho que evolui numa pista com degraus, cercas, buracos e lombadas (TR) ganha pernas, em comparação com o que evolui numa pista lisa (TR0)? O experimento foi desenhado como **descritivo, 3 sementes, sem afirmar efeito** (com n = 3 nenhum teste exato chega a p < 0,05).

- **Semente 12 (auditada):** os 5 melhores do TR vencem **1,71** obstáculos por pista e andam **3,27 m** nas 20 pistas inéditas; os do TR0, **0,09** obstáculo e **1,36 m**. Na pista lisa a história se inverte: **3,51 m** (TR) contra **16,77 m** (TR0). Especialização nos dois sentidos. [`docs/RELATORIO_TERRENO_2026-11-26.md`](docs/RELATORIO_TERRENO_2026-11-26.md) §0
- **Pernas? Não, na semente 12:** a métrica primária (ramificação do corpo) deu **0,324 (TR) contra 0,476 (TR0)**, no sentido *contrário* à hipótese; a marca do terreno apareceu no **material**: a população do TR virou osso (mediana de 86% de osso por silhueta) e a do TR0 tem 0%. Mesma fonte, §0.
- **Sementes 13 e 14 (tabela bruta do apêndice, ainda sem auditoria):** a diferença de desempenho nos obstáculos (TR − TR0) foi de −2,34 m na semente 13 (o TR0 foi melhor) e de +2,12 m na 14; a ramificação foi menor no TR nas duas (0,110 × 0,284 e 0,118 × 0,319). O relatório declara que a leitura conjunta ainda não foi auditada. Mesma fonte, apêndice de 27/11.
- **Defeito achado pela auditoria e declarado:** corpos inviáveis tinham energia 0 e nunca eram dominados no Pareto (até 15 das 25 vagas no TR, geração 340). Mesma fonte, §0 e §4 (A1). Será corrigido só depois da campanha, para não misturar versões.

### 7.4 Um cérebro com sentidos ajuda? (corpo fixo, cego × cérebro)

**Pergunta:** com o corpo travado, um controle com sentidos (tato, estiramento, equilíbrio, rumo, visão do terreno à frente) e mensagens entre voxels anda mais do que o ritmo cego? 3 corpos, 400 gerações, 100 simulações por célula.

- O cérebro melhorou o bicho nos 3 corpos: **+29%, +62% e +15%** (mediana +29%). [`docs/RELATORIO_SENTIDOS_2026-11-29.md`](docs/RELATORIO_SENTIDOS_2026-11-29.md) §0 e §2
- **Mas a régua pré-registrada NÃO foi aprovada:** em um dos corpos só 80% das simulações do cérebro foram válidas (mínimo exigido: 90%), e o corpo s14 ficou em +15% (< 20%). Mesma fonte, §0.
- **Ele usa a visão? Não.** Trocar a visão pela de uma pista plana mudou a nota em −7,6%, **+14,7%** e −6,5%; desligar o cérebro (δ = 0) derrubou a nota em 40%, 55% e 30%. A leitura registrada é que o cérebro aprendeu sobretudo uma **marcha melhor**, não uma resposta ao obstáculo visto (a ablação "sem sentidos" não foi rodada). Mesma fonte, §0.
- **Coevolução de corpo e cérebro (n = 2, descritivo):** o resultado com sentidos ficou **abaixo** do cego (−8% e −18% no banco novo). Mesma fonte, §0.

### 7.5 Evolução incremental (corpo → cérebro sem sentidos → com sentidos → com visão)

**Pergunta (do professor):** liberar um sentido por vez, em etapas que partem da população final da anterior, é melhor do que liberar tudo de uma vez? Cada etapa tem um controle que só continua a etapa anterior pelo mesmo número de gerações, para separar "o sentido novo" de "evoluir mais". 3 sementes (12, 13 e 14), 300 gerações por etapa, banco de 20 pistas inéditas, CPU em `double`, regra V2. Régua escrita antes (`docs/PLANO_INCREMENTAL_2026-11-29.md` §5): um efeito só "aparece" se o ganho for positivo nas 3 sementes, a mediana for ≥ 20%, a validade do braço tratado for ≥ 90% e a lesão do sentido novo derrubar a nota em ≥ 20%.

- **Nenhuma pergunta passa na régua.** Sentidos locais (I3 × C3): −6,8%, +15,8% e +16,5%; visão (I4 × C4): −0,3%, +15,2% e +16,1%; um por vez × tudo junto (I4 × F): +12,4%, −9,0% e +1,8%, "sem diferença detectável com n = 3". [`docs/RELATORIO_INCREMENTAL_2026-12-03.md`](docs/RELATORIO_INCREMENTAL_2026-12-03.md) §0 e §2.2
- **O que ajudou foi dar um cérebro ao corpo travado** (+21% e +64% nas sementes 13 e 14), pela régua "não aparece" só porque na semente 12 o corpo era um bloco de osso com 1 ou 2 músculos (a campanha ali **não é informativa**). Mesma fonte, §0 e §3.
- **A visão não é usada:** a visão de pista plana muda a nota de −5% a +6% em todos os braços com visão. Os sentidos locais têm uso parcial (zerá-los derruba 35% a 55% na semente 13, resultados mistos na 14), e essa lesão por zeragem mede também "entrada fora do normal". Mesma fonte, §2.3.
- **Ressalvas:** n = 3 (o p mínimo de um teste de sinal é 0,125: nada aqui é "significativo"); uma simulação por pista; o F_s13 partiu de um corpo diferente dos outros braços; a etapa 2 não estabilizou em 300 gerações nas sementes com andador. A GPU (`float`) não entra em nenhuma nota. Mesma fonte, §4 e §5.

Código, portões de identidade e retomada exata de uma rodada (byte a byte) estão em `docs/RELATORIO_CODER_INCREMENTAL_2026-11-29.md` (5128 verificações em `genese-tests`, 0 falhas na época).

### 7.6 Corpos bons (opção B) e corpos desenhados à mão (Natureza)

**Pergunta:** com um corpo capaz, o cérebro e a visão passam a servir? **Natureza descritiva:** 2 corpos (opção B) e 3 corpos (Natureza), 1 rodada por braço, sem régua pré-registrada e sem teste de significância; os intervalos medem só a amostra de pistas (20 pistas inéditas, CPU `double`). [`docs/RELATORIO_CFB_NATUREZA_2026-12-03.md`](docs/RELATORIO_CFB_NATUREZA_2026-12-03.md)

- **Opção B (dois corpos bons, cego × cérebro):** +2,6% (7,34 → 7,53 m) e +6,2% (9,26 → 9,84 m), ambos com intervalo que cruza zero; no experimento anterior, com corpos piores, o ganho foi de +15% a +62%. A visão continua sem uso (tapá-la muda −2,5% e −7,9%). O cérebro de um dos corpos serve de "estabilizador": desligado, a nota cai 94% e 91 de 100 simulações viram "voxel invertido". Mesma fonte, §0 e §2.
- **Natureza (corpos desenhados à mão, só o ritmo ou ritmo + cérebro evoluem):** a **lagarta** chega a 7,13 m cega, com 100% de simulações válidas; o quadrúpede (2,07 m) e o hexápode (1,58 m) mal passam do primeiro obstáculo. O cérebro ajudou os dois com pernas (+15,5% e +18,5%) e **atrapalhou a lagarta (−25%)**; a visão de novo não é usada (−2,3%, −6,1% e +1,0%). Mesma fonte, §3.
- **Leitura:** nos 8 corpos medidos até aqui, o cérebro melhora ou estabiliza a marcha de corpos fracos e nunca "olha" o obstáculo; com um corpo capaz, o ganho fica entre −25% e +6%. O corpo manda mais que o controle: os corpos bons, **cegos**, chegam ao mesmo patamar do melhor cérebro de corpo fraco. Mesma fonte, §0.
- **Ressalvas a declarar:** no braço com cérebro só ~35% a 45% das mutações vão para o ritmo (`brainShare = 0,5`), o que pode explicar parte do "cérebro atrapalha o corpo bom"; os bichos da opção B perderam velocidade no plano (treinaram na pista); na primeira tentativa da opção B o vigia de sanidade matou duas rodadas por uma regra depois corrigida, e a fila foi relançada do zero; as lesões de tato e mensagens não foram rodadas. Mesma fonte, §1 e §3.

### 7.7 O que NÃO foi feito (do plano original)

E1 (CPPN × codificação direta), E3 (MAP-Elites × AG), E4 (coevolução × corpo fixo), E6 (matriz de especialização entre mundos) e E7 (2D × 3D) não têm relatório em `docs/` e **não são reivindicados**. Os mundos gelo e Lua existem na física, mas não foram usados em campanhas. Detalhes e justificativas em `docs/DIARIO.md`.

---

## 8. Limites e honestidade científica

- **Formas ainda pobres.** As elites são, em geral, prismas, cunhas e blocos com "pezinhos"; **não** surgiram pernas longas. A diversidade medida é, em grande parte, fina (seção 7.1). A pergunta "como obter formas de bicho" continua aberta (`PROJETO_TECNICO.md` §15).
- **Caos.** A dinâmica do corpo mole é caótica: um deslocamento de ~1 mm no corpo pode mudar a nota de 2 m para 29 m. Por isso: genomas são gravados com 17 dígitos, os números reportados vêm de várias réplicas na CPU e os relatórios medem a sensibilidade.
- **Float na GPU e "maldição do vencedor".** A GPU (float) escolhe as elites e superestima justamente elas; por isso todo número reportado passa pela **confirmação na CPU** (`experiments/confirmar_cpu.py`, `genese-reeval`). O limite de velocidade na GPU é 85% do da CPU (regra antiga) ou o teto de explosão (regra V2).
- **Poucas sementes.** As comparações usam de 3 a 6 sementes por braço; cada relatório diz o que é pré-registrado e o que é exploratório, e o que não pode ser afirmado.
- **Detectores de trapaça.** A criatura é invalidada (nota 0) por NaN, voxel invertido, velocidade impossível ou ganho de distância impossível do centro de massa (`PROJETO_TECNICO.md` §4.3). As métricas de comportamento (retidão, tempo no ar, pés) servem para análise e **nunca entram na nota**.
- **Escala.** Nenhuma redução de escala (grade 10³, 20 s) entra sem aprovação; testes rápidos em escala menor são anunciados como calibração, como a evolução da seção 5.1.

---

## 9. Estrutura de pastas

```
/
├── README.md                 este arquivo
├── PROJETO_TECNICO.md        especificação técnica, decisões (com o porquê), roadmap, questões em aberto
├── CLAUDE.md                 ponte para o PROJETO_TECNICO.md (instruções de trabalho com o agente de código)
├── CMakeLists.txt            build (CPU, CUDA opcional, WebAssembly via emcmake)
├── cmake/                    gitinfo.cmake: grava o hash do git em cada build (proveniência das rodadas)
├── core/                     NÚCLEO C++17 (sem dependências externas)
│   ├── math/                 vec3, PCG32 (rng.hpp), detmath (sin/exp/log próprios), rotação
│   ├── physics/              soft_body (Euler implícito + Jacobi), params (materiais e mundos), terrain (pistas)
│   ├── body/                 grade de voxels, maior componente, simetria, criaturas feitas à mão, forma (casco convexo)
│   ├── genome/               CPPN, NEAT (inovações, mutações, cruzamento), expressão do corpo
│   ├── control/              ritmo (nível 1), cérebro e sentidos (nível 2; matemática comum à CPU, GPU e WASM)
│   ├── evo/                  AG NEAT e AFPO com os operadores do professor (neat.*), MAP-Elites, etapas incrementais
│   ├── eval/                 avaliação (nota, métricas, detectores de trapaça), sonda de terreno
│   └── io/                   replays JSON, md5 (proveniência)
├── apps/                     programas de linha de comando (evolve, zoo, inspect, reeval, replay, gallery, bench, ...)
├── gpu/                      física em CUDA (physics_gpu.cuh), avaliador (gpu_eval.*), cérebro na GPU, validações
├── wasm/                     live.cpp: criatura ao vivo no navegador (embind)
├── web/                      site estático: abertura, corrida/, ciencia/, viewer/, gallery/, shared/, data/ (dados versionados)
├── experiments/              scripts e filas de jobs de cada experimento, lançador com portões de sanidade
├── analysis/                 estatística e extração de dados dos relatórios (Python e C++)
├── tests/                    test_core.cpp, determinismo nativo × WASM, CPU × GPU
├── docs/                     diário, relatórios, auditorias, planos (ver o mapa abaixo)
└── runs/                     (não versionada) saídas das rodadas: log.csv, best.jsonl, populações, config.txt
```

---

## 10. Mapa da documentação (`docs/`)

| Documento | Para que serve |
|---|---|
| [`PROJETO_TECNICO.md`](PROJETO_TECNICO.md) | **Comece por aqui.** Objetivo, decisões de arquitetura com o porquê, física, determinismo, genoma, algoritmos, mundos, formatos, roadmap e questões em aberto. |
| [`docs/Genese_guia_da_apresentacao.pdf`](docs/Genese_guia_da_apresentacao.pdf) | Guia curto da apresentação: roteiro, teoria de cada algoritmo, resultados e perguntas prováveis (fonte em `docs/apresentacao/`). |
| [`docs/Genese_explicado_para_o_grupo.pdf`](docs/Genese_explicado_para_o_grupo.pdf) | O projeto contado para leigos, do começo ao fim (fonte em `docs/texto_grupo/`). |
| [`docs/DIARIO.md`](docs/DIARIO.md) | Diário de bordo: cada decisão com contexto, teste, números e conclusão, em ordem cronológica. |
| [`docs/PASSAGEM_DE_BASTAO.md`](docs/PASSAGEM_DE_BASTAO.md), [`docs/MAPA_PARA_AGENTES.md`](docs/MAPA_PARA_AGENTES.md) | Estado do projeto, lições técnicas não óbvias e mapa do código (escritos para quem assume o trabalho; partes datadas de novembro). |
| **Relatórios de resultados** | |
| [`RELATORIO_E2_2026-11-20.md`](docs/RELATORIO_E2_2026-11-20.md) | E2: operadores do AFPO e proteção do estreante (seção 7.1). |
| [`RELATORIO_CAMPANHA_LONGA_2026-11-22.md`](docs/RELATORIO_CAMPANHA_LONGA_2026-11-22.md) | Replicação com 6 sementes novas e "até onde chega" (7.1). |
| [`RELATORIO_RE_SH_2026-11-24.md`](docs/RELATORIO_RE_SH_2026-11-24.md) | Reavaliação dos sobreviventes e queda radial (7.2). |
| [`RELATORIO_TERRENO_2026-11-26.md`](docs/RELATORIO_TERRENO_2026-11-26.md) | Terreno com obstáculos, TR × TR0 (7.3). |
| [`RELATORIO_SENTIDOS_2026-11-29.md`](docs/RELATORIO_SENTIDOS_2026-11-29.md) | Cérebro com sentidos (7.4). |
| `RELATORIO_CODER_*.md` | Relatórios técnicos de implementação (terreno, sentidos, evolução incremental), com os testes e os números de cada entrega. |
| **Auditorias, planos e réguas** | |
| `AUDITORIA_*.md` | Revisões críticas do código e das réguas estatísticas, escritas **antes** dos dados, para separar o pré-registrado do exploratório. |
| `PLANO_*.md`, `PROPOSTA_PASSO5.md`, `ESPEC_TERRENO.md` | Especificações das etapas (terreno, sentidos, evolução incremental, AFPO). |
| `ESTUDO_EVOSORO.md` | Estudo da literatura e do código do laboratório dos Xenobots que guiou a mutação, o AFPO e o custo de energia. |
| `SANIDADE.md` | O que é conferido automaticamente em cada rodada, quando e por quem. |
| [`RELATORIO_INCREMENTAL_2026-12-03.md`](docs/RELATORIO_INCREMENTAL_2026-12-03.md), [`RELATORIO_CFB_NATUREZA_2026-12-03.md`](docs/RELATORIO_CFB_NATUREZA_2026-12-03.md), [`CONFERENCIA_FINAL_2026-12-03.md`](docs/CONFERENCIA_FINAL_2026-12-03.md) | Evolução incremental, corpos bons e corpos desenhados à mão (7.5 e 7.6), e a conferência final de todos os números do README e do site. |
| [`INSPECAO_SITE_2026-12-03.md`](docs/INSPECAO_SITE_2026-12-03.md) | Inspeção do site (bugs e design) em três rodadas, com o que foi corrigido. |
| `docs/videos/` | Vídeos curtos do site (abertura, duelo, cérebro, recordista), reserva para a apresentação. |
| `MEDICAO_CAOS_2026-11-12.md`, `PESQUISA_NUVEM_2026-11-22.md`, `IDEIAS_CAMPANHA_FINAL.md`, `NOITE_*.md` | Medições, estudos de custo e diários de rodadas noturnas. |
| `docs/figuras/` | Imagens usadas nos relatórios. |

---

## 11. Créditos e referências

**Autoria.** *(preencher: integrantes do grupo.)* O desenvolvimento foi feito com apoio de um assistente de IA (Claude, da Anthropic), uso autorizado pelo professor. O código, as decisões e os experimentos são explicados e defendidos pelos alunos; cada decisão está registrada em `docs/DIARIO.md`.

**Disciplina.** SSC0713 – Sistemas Evolutivos Aplicados à Robótica, ICMC-USP. Material e operadores (mutação variável, predação, genocídio): Prof. Eduardo do Valle Simões; predação por síntese: Crocomo & Simões (artigo da disciplina).

**Referências.**

- K. Sims. *Evolving Virtual Creatures.* SIGGRAPH, 1994.
- K. Stanley, R. Miikkulainen. *Evolving Neural Networks through Augmenting Topologies.* Evolutionary Computation, 2002.
- K. Stanley. *Compositional Pattern Producing Networks: A Novel Abstraction of Development.* Genetic Programming and Evolvable Machines, 2007.
- N. Cheney, R. MacCurdy, J. Clune, H. Lipson. *Unshackling Evolution: Evolving Soft Robots with Multiple Materials and a Powerful Generative Encoding.* GECCO, 2013.
- N. Cheney, J. Bongard, V. SunSpiral, H. Lipson. *Scalable co-optimization of morphology and control in embodied machines.* Journal of the Royal Society Interface, 2018.
- M. Schmidt, H. Lipson. *Age-Fitness Pareto Optimization.* Genetic Programming Theory and Practice VIII, 2011.
- J.-B. Mouret, J. Clune. *Illuminating search spaces by mapping elites.* arXiv:1504.04909, 2015.
- A. Cully, J. Clune, D. Tarapore, J.-B. Mouret. *Robots that can adapt like animals.* Nature, 2015.
- S. Kriegman, D. Blackiston, M. Levin, J. Bongard. *A scalable pipeline for designing reconfigurable organisms.* PNAS, 2020.
- J. Bhatia et al. *Evolution Gym: A Large-Scale Benchmark for Evolving Soft Robots.* NeurIPS, 2021.
- M. Macklin, M. Müller, N. Chentanez. *XPBD: Position-Based Simulation of Compliant Constrained Dynamics.* MIG, 2016; M. Macklin et al. *Small Steps in Physics Simulation.* SCA, 2019.
- K. Deb et al. *A fast and elitist multiobjective genetic algorithm: NSGA-II.* IEEE Trans. Evolutionary Computation, 2002 (frentes de Pareto).
- M. E. O'Neill. *PCG: A Family of Simple Fast Space-Efficient Statistically Good Algorithms for Random Number Generation.* Harvey Mudd College, 2014 (gerador aleatório).
- evosoro, código do laboratório de Bongard, Kriegman e Cheney: <https://github.com/skriegman/evosoro>.

**Software de terceiros usado no site:** Three.js 0.170.0 (licença MIT), carregado da CDN jsDelivr. Nenhuma outra biblioteca.

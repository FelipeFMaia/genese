# Gênese: robôs moles que se inventam sozinhos

Trabalho da disciplina **SSC0713 – Sistemas Evolutivos Aplicados à Robótica** (ICMC-USP).

Um algoritmo evolutivo inventa o **corpo e o jeito de andar** de criaturas de gelatina em 3D, no estilo dos *Xenobots* (Kriegman et al., 2020). A física de corpo mole, o algoritmo evolutivo e o visualizador foram implementados do zero.

> 🚧 Em desenvolvimento.
> **Fase 1 concluída:** motor de física, testes e visualizador 3D.
> **Fase 2 em andamento:** a evolução já funciona (genoma CPPN-NEAT, AG com os operadores da disciplina, zoológico MAP-Elites, métricas de comportamento e galeria de corpos). Em estudo: como obter formas mais parecidas com animais.
> Detalhes técnicos e decisões de projeto: [`PROJETO_TECNICO.md`](PROJETO_TECNICO.md). Diário de testes e resultados: [`docs/DIARIO.md`](docs/DIARIO.md).

## Requisitos

- Linux ou WSL2, com `g++` ≥ 9 (C++17) e `cmake` ≥ 3.16
- `python3`, só para servir o visualizador localmente
- Um navegador moderno (Chrome, Edge ou Firefox)

Não há nenhuma biblioteca C++ externa para instalar. O visualizador carrega o Three.js de uma CDN.

## Como compilar e rodar

```bash
# 1) Compilar
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4

# 2) Rodar os testes (física, determinismo, simetria, genoma, métricas)
./build/genese-tests

# 3) Criaturas de exemplo feitas à mão (não evoluídas)
./build/genese-replay --world all          # planície, gelo e Lua

# 4) Evolução, modo "Campeão" (algoritmo genético com predação, síntese,
#    mutação variável e genocídio)
./build/genese-evolve --name teste --pop 100 --gens 40 --grid 10 --duration 20

# 5) Evolução, modo "Zoológico" (MAP-Elites: a melhor criatura de cada tipo)
./build/genese-zoo --name zoo --grid 10 --budget 6000 --duration 20 \
                   --evolve-amp --descriptors gait --seed 1

# 6) Reavaliar um zoológico e gerar replays de criaturas escolhidas
./build/genese-inspect runs/zoo/archive.json --duration 20 --replay 10,1 --name zoo_c10_01

# 7) Galeria de corpos gerados por genomas aleatórios (sem física)
./build/genese-gallery --count 12

# 8) Abrir o visualizador 3D e a galeria
python3 -m http.server -d web 8765
# e acesse http://localhost:8765/viewer/ e http://localhost:8765/gallery/
```

### Opcional: simulação na GPU (NVIDIA, CUDA 12)

Com uma placa NVIDIA e o CUDA instalado, a mesma física roda na GPU, cerca de 7× mais rápido que os 4 núcleos da CPU de um notebook:

```bash
cmake -B build-cuda -DCMAKE_BUILD_TYPE=Release -DGENESE_CUDA=ON -DCMAKE_CUDA_COMPILER=/usr/local/cuda/bin/nvcc
cmake --build build-cuda -j4
./build-cuda/genese-evolve-gpu --gpu --name teste --grid 10 --pop 50 --gens 100 --duration 20
./build-cuda/genese-gpu-proto --batch 8 --seconds 2   # confere a GPU contra a CPU
```

A GPU usa precisão simples (float), então os números diferem ~1% dos da CPU. Os replays do visualizador são sempre gerados na CPU.

Os resultados das evoluções ficam em `runs/<nome>/` (`log.csv` e `archive.json`).
Para medir o custo de simulação nesta máquina: `./build/genese-bench --sizes 6,8,10`.
Um zoológico de 6 mil avaliações em grade 10³ leva algumas horas num notebook de 4 núcleos.

## Estrutura

| Pasta | O que tem |
|---|---|
| `core/math/` | vetor 3D, funções matemáticas determinísticas, gerador aleatório PCG32, rotação |
| `core/body/` | grade de voxels (materiais e fases), maior componente conexa, simetria, criaturas feitas à mão |
| `core/physics/` | simulação de corpo mole: molas, volume, músculos, chão e atrito |
| `core/control/` | "cérebro" de nível 1: ritmo senoidal com fase por músculo |
| `core/genome/` | genoma CPPN-NEAT e a construção do corpo a partir dele |
| `core/evo/` | algoritmo genético com os operadores da disciplina e MAP-Elites |
| `core/eval/` | avaliação (distância), detectores de trapaça numérica e métricas de comportamento |
| `core/io/` | exportação dos replays em JSON |
| `apps/` | programas de linha de comando (`evolve`, `zoo`, `inspect`, `gallery`, `replay`, `bench`) |
| `tests/` | testes automáticos |
| `web/viewer/` | visualizador 3D (Three.js, pele suave por subdivisão de Catmull-Clark) |
| `web/gallery/` | galeria de corpos gerados por genomas aleatórios |
| `docs/` | diário de bordo e notas do projeto |

## Vídeo

*(link do vídeo explicativo, a ser gravado na fase 4)*

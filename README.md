# Gênese: robôs moles que se inventam sozinhos

Trabalho da disciplina **SSC0713 – Sistemas Evolutivos Aplicados à Robótica** (ICMC-USP).

Um algoritmo evolutivo inventa o **corpo e o jeito de andar** de criaturas de gelatina em 3D, no estilo dos *Xenobots* (Kriegman et al., 2020). A física de corpo mole, o algoritmo evolutivo e o visualizador foram implementados do zero.

> 🚧 Em desenvolvimento. **Fase 1 concluída:** motor de física, testes e visualizador 3D. A evolução (CPPN-NEAT, AG e MAP-Elites) entra na fase 2.
> Detalhes técnicos e decisões de projeto: [`PROJETO_TECNICO.md`](PROJETO_TECNICO.md).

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

# 2) Rodar os testes (precisão, estabilidade, determinismo, simetria, estresse)
./build/genese-tests

# 3) Simular as criaturas de exemplo e gravar os replays
./build/genese-replay --world all          # planície, gelo e Lua

# 4) Abrir o visualizador 3D
python3 -m http.server -d web 8765
# e acesse http://localhost:8765/viewer/
```

Para medir o custo de simulação nesta máquina: `./build/genese-bench --sizes 6,8,10`.

## Estrutura

| Pasta | O que tem |
|---|---|
| `core/math/` | vetor 3D, funções matemáticas determinísticas, gerador aleatório PCG32 |
| `core/body/` | grade de voxels (materiais e fases) e criaturas desenhadas à mão |
| `core/physics/` | simulação de corpo mole: molas, volume, músculos, chão e atrito |
| `core/control/` | "cérebro" de nível 1: ritmo senoidal com fase por músculo |
| `core/eval/` | avaliação (fitness) e detectores de trapaça numérica |
| `core/io/` | exportação dos replays em JSON |
| `apps/` | programas de linha de comando (`replay`, `bench`) |
| `tests/` | testes automáticos |
| `web/viewer/` | visualizador 3D (Three.js, pele suave por subdivisão de Catmull-Clark) |

## Vídeo

*(link do vídeo explicativo, a ser gravado na fase 4)*

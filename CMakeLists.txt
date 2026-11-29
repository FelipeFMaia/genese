# =============================================================================
# Gênese — build do núcleo C++ e dos programas
#   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j4
#   ./build/genese-tests
# =============================================================================
cmake_minimum_required(VERSION 3.16)
project(genese CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Determinismo (PROJETO_TECNICO.md §4.2):
#  -O2 sem -ffast-math: o compilador não pode reordenar contas de ponto flutuante;
#  -ffp-contract=off: proíbe fundir a*b+c em FMA (muda o arredondamento).
set(CMAKE_CXX_FLAGS_RELEASE "-O2")
add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-Wall> $<$<COMPILE_LANGUAGE:CXX>:-Wextra> $<$<COMPILE_LANGUAGE:CXX>:-Wpedantic>
                    $<$<COMPILE_LANGUAGE:CXX>:-fno-fast-math> $<$<COMPILE_LANGUAGE:CXX>:-ffp-contract=off>)

find_package(Threads REQUIRED)

# ---- Núcleo (biblioteca estática, sem dependências externas) ----
add_library(genese_core STATIC
  core/body/voxel_grid.cpp
  core/body/shape_metrics.cpp
  core/physics/soft_body.cpp
  core/physics/terrain.cpp
  core/control/senses.cpp
  core/control/brain.cpp
  core/eval/evaluate.cpp
  core/eval/terrain_probe.cpp
  core/io/replay_writer.cpp
  core/genome/cppn.cpp
  core/evo/neat.cpp
  core/evo/stage.cpp
  core/evo/map_elites.cpp
)
target_include_directories(genese_core PUBLIC core)
target_link_libraries(genese_core PUBLIC Threads::Threads)

# Impressão digital da simulação (nativo × WASM; ver tests/determinism_wasm.sh).
add_executable(genese-detcheck apps/detcheck/main.cpp)
target_link_libraries(genese-detcheck PRIVATE genese_core)

# ---- Build WebAssembly (emcmake cmake -B build-wasm) ----
# Por enquanto só o detcheck: NODERAWFS deixa o node ler arquivos do disco de verdade
# (os .jsonl de genomas). As mesmas flags de ponto flutuante do nativo valem aqui
# (-fno-fast-math -ffp-contract=off, acima). Os bindings do site (embind) virão na fase 4.
if(EMSCRIPTEN)
  target_link_options(genese-detcheck PRIVATE -sNODERAWFS=1 -sALLOW_MEMORY_GROWTH=1)
  # Módulo do site: criatura ao vivo (wasm/live.cpp). Sai como ES module
  # (genese-live.mjs + .wasm), carregado por um Web Worker do visualizador.
  add_executable(genese-live wasm/live.cpp)
  target_link_libraries(genese-live PRIVATE genese_core)
  set_target_properties(genese-live PROPERTIES SUFFIX ".mjs")
  target_link_options(genese-live PRIVATE -lembind -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,worker,node
                      -sALLOW_MEMORY_GROWTH=1)
  # Copia para o visualizador depois de cada build.
  add_custom_command(TARGET genese-live POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_SOURCE_DIR}/web/viewer/wasm
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE_DIR:genese-live>/genese-live.mjs
            $<TARGET_FILE_DIR:genese-live>/genese-live.wasm ${CMAKE_SOURCE_DIR}/web/viewer/wasm/)
  return()
endif()

# ---- Proveniência (docs/AUDITORIA_FASE3, G4): gitinfo.h com o hash do git, atualizado a CADA build ----
set(GENESE_GITINFO ${CMAKE_BINARY_DIR}/gitinfo.h)
execute_process(COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_SOURCE_DIR} -DOUT=${GENESE_GITINFO}
                        -P ${CMAKE_SOURCE_DIR}/cmake/gitinfo.cmake)
add_custom_target(genese_gitinfo
  COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_SOURCE_DIR} -DOUT=${GENESE_GITINFO} -P ${CMAKE_SOURCE_DIR}/cmake/gitinfo.cmake
  BYPRODUCTS ${GENESE_GITINFO} COMMENT "gitinfo.h (hash do git)")

# ---- Programas ----
add_executable(genese-replay apps/replay/main.cpp)
target_link_libraries(genese-replay PRIVATE genese_core)

add_executable(genese-bench apps/bench/main.cpp)
target_link_libraries(genese-bench PRIVATE genese_core Threads::Threads)

add_executable(genese-evolve apps/evolve/main.cpp)
target_link_libraries(genese-evolve PRIVATE genese_core Threads::Threads)
target_include_directories(genese-evolve PRIVATE ${CMAKE_BINARY_DIR})
add_dependencies(genese-evolve genese_gitinfo)

add_executable(genese-zoo apps/zoo/main.cpp)
target_link_libraries(genese-zoo PRIVATE genese_core)

add_executable(genese-inspect apps/inspect/main.cpp)
target_link_libraries(genese-inspect PRIVATE genese_core)

# Reavaliação das populações salvas na CPU com K notas (régua S2/S3 do E2).
add_executable(genese-reeval apps/reeval/main.cpp)
target_link_libraries(genese-reeval PRIVATE genese_core Threads::Threads)

# Calibração dos obstáculos e teste da parede (docs/PLANO_TERRENO_2026-11-22.md, etapas 1 e 2).
add_executable(genese-trackcal apps/trackcal/main.cpp)
target_link_libraries(genese-trackcal PRIVATE genese_core Threads::Threads)

add_executable(genese-gallery apps/gallery/main.cpp)
target_link_libraries(genese-gallery PRIVATE genese_core)

add_executable(genese-mutstats apps/mutstats/main.cpp)
target_link_libraries(genese-mutstats PRIVATE genese_core)

add_executable(genese-bonetest apps/bonetest/main.cpp)
target_link_libraries(genese-bonetest PRIVATE genese_core)

add_executable(genese-tests tests/test_core.cpp)
target_link_libraries(genese-tests PRIVATE genese_core)

enable_testing()
add_test(NAME core COMMAND genese-tests)

# ---- GPU (opcional): física em CUDA para a evolução ----
#   cmake -B build -DGENESE_CUDA=ON -DCMAKE_CUDA_COMPILER=/usr/local/cuda-12.6/bin/nvcc
# Gera genese-evolve-gpu e genese-zoo-gpu (os mesmos programas, com a opção --gpu).
# Sem esta opção, nada de CUDA é compilado e o build é idêntico ao de sempre.
option(GENESE_CUDA "Compilar o avaliador em GPU (CUDA)" OFF)
if(GENESE_CUDA)
  enable_language(CUDA)
  set(CMAKE_CUDA_STANDARD 17)
  add_library(genese_gpu STATIC gpu/gpu_eval.cu)
  set_target_properties(genese_gpu PROPERTIES CUDA_ARCHITECTURES 61)   # GTX 1050 (Pascal)
  target_compile_options(genese_gpu PRIVATE $<$<COMPILE_LANGUAGE:CUDA>:--fmad=false>)
  target_include_directories(genese_gpu PUBLIC core gpu)
  target_link_libraries(genese_gpu PUBLIC genese_core)

  add_executable(genese-evolve-gpu apps/evolve/main.cpp)
  target_compile_definitions(genese-evolve-gpu PRIVATE GENESE_WITH_GPU)
  target_link_libraries(genese-evolve-gpu PRIVATE genese_gpu Threads::Threads)
  target_include_directories(genese-evolve-gpu PRIVATE ${CMAKE_BINARY_DIR})
  add_dependencies(genese-evolve-gpu genese_gitinfo)

  add_executable(genese-zoo-gpu apps/zoo/main.cpp)
  target_compile_definitions(genese-zoo-gpu PRIVATE GENESE_WITH_GPU)
  target_link_libraries(genese-zoo-gpu PRIVATE genese_gpu)

  # Validação e medições da física em GPU: double bit a bit igual à CPU, float
  # comparado com a CPU (inclusive em criaturas evoluídas: --genomes runs/X/best.jsonl).
  add_executable(genese-gpu-proto gpu/sim_batch.cu)
  set_target_properties(genese-gpu-proto PROPERTIES CUDA_ARCHITECTURES 61)
  target_compile_options(genese-gpu-proto PRIVATE $<$<COMPILE_LANGUAGE:CUDA>:--fmad=false>)
  target_link_libraries(genese-gpu-proto PRIVATE genese_gpu)

  # Contato com o terreno, ponto a ponto: float com coordenadas locais × double (sem o caos
  # das simulações inteiras). Ver o cabeçalho de gpu/terrain_contact_test.cu.
  add_executable(genese-gpu-terrain-test gpu/terrain_contact_test.cu)
  set_target_properties(genese-gpu-terrain-test PROPERTIES CUDA_ARCHITECTURES 61)
  target_compile_options(genese-gpu-terrain-test PRIVATE $<$<COMPILE_LANGUAGE:CUDA>:--fmad=false>)
  target_link_libraries(genese-gpu-terrain-test PRIVATE genese_gpu)

  # Confere o avaliador da GPU (nota, pés, tempo no ar, retidão) contra a CPU.
  add_executable(genese-gpu-check gpu/check_eval.cpp)
  target_link_libraries(genese-gpu-check PRIVATE genese_gpu Threads::Threads)
endif()

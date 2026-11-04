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
add_compile_options(-Wall -Wextra -Wpedantic -fno-fast-math -ffp-contract=off)

find_package(Threads REQUIRED)

# ---- Núcleo (biblioteca estática, sem dependências externas) ----
add_library(genese_core STATIC
  core/body/voxel_grid.cpp
  core/physics/soft_body.cpp
  core/eval/evaluate.cpp
  core/io/replay_writer.cpp
)
target_include_directories(genese_core PUBLIC core)

# ---- Programas ----
add_executable(genese-replay apps/replay/main.cpp)
target_link_libraries(genese-replay PRIVATE genese_core)

add_executable(genese-bench apps/bench/main.cpp)
target_link_libraries(genese-bench PRIVATE genese_core Threads::Threads)

add_executable(genese-tests tests/test_core.cpp)
target_link_libraries(genese-tests PRIVATE genese_core)

enable_testing()
add_test(NAME core COMMAND genese-tests)

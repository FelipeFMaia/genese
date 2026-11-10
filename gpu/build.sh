#!/usr/bin/env bash
# Compila o protótipo da física em GPU (fora do CMake principal por enquanto).
# Requer: a biblioteca da CPU já compilada (build/libgenese_core.a) e o CUDA 12.x.
#   --fmad=false   sem FMA: a versão double tem de bater bit a bit com a CPU
#   -arch=sm_61    GTX 1050 (Pascal)
set -euo pipefail
cd "$(dirname "$0")/.."
NVCC=${NVCC:-/usr/local/cuda-12.6/bin/nvcc}
mkdir -p build-gpu
"$NVCC" -O2 -std=c++17 --fmad=false -arch=sm_61 -Xcompiler -ffp-contract=off \
    -Icore gpu/sim_batch.cu -Lbuild -lgenese_core -lpthread -o build-gpu/genese-gpu-proto
echo "ok: build-gpu/genese-gpu-proto"

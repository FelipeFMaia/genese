// =============================================================================
// check_eval.cpp — Confere o avaliador da GPU contra o da CPU, criatura por criatura
// -----------------------------------------------------------------------------
// Lê genomas de um .jsonl (campo "genome", como runs/X/best.jsonl ou um archive.json)
// e avalia cada um na CPU (Evolution::evaluateOne, double) e na GPU
// (gpu::evaluateIndividuals, float). Imprime nota, pés, tempo no ar e retidão lado
// a lado. Uso: genese-gpu-check arquivo.jsonl [--max 16] [--duration 20] [--gpu-only]
//   --gpu-only: só a GPU (rápido), para recalcular as métricas de um arquivo inteiro;
//               imprime uma linha CSV por genoma: índice, nota, pés, no ar, retidão, caminho.
// =============================================================================
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "evo/neat.hpp"
#include "gpu_eval.hpp"

using namespace genese;

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "uso: genese-gpu-check arquivo.jsonl [--max 16] [--duration 20]\n"); return 1; }
    int maxN = 16;
    bool gpuOnly = false;
    EvoConfig cfg;
    cfg.body.resolution = 10;
    cfg.body.minFill = 0.0;  // genomas de arquivos já existentes: não aplicar piso
    cfg.evalDuration = 20.0;
    for (int i = 2; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--max") && i + 1 < argc) maxN = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--duration") && i + 1 < argc) cfg.evalDuration = std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "--gpu-only")) gpuOnly = true;
    }
    std::vector<Individual> cpu, gpu;
    std::ifstream f(argv[1]);
    std::string line;
    while (std::getline(f, line) && static_cast<int>(cpu.size()) < maxN) {
        const size_t g = line.find("\"genome\":");
        Individual ind;
        if (g == std::string::npos || !Genome::fromJson(line.substr(g + 9), ind.genome)) continue;
        cpu.push_back(ind);
        gpu.push_back(ind);
    }
    if (gpuOnly) {
        std::string info;
        if (!gpu::available(&info)) { std::fprintf(stderr, "sem GPU\n"); return 1; }
        std::vector<Individual*> ptrs;
        for (Individual& g : gpu) ptrs.push_back(&g);
        if (!gpu::evaluateIndividuals(ptrs, cfg)) { std::fprintf(stderr, "a GPU falhou\n"); return 1; }
        std::printf("indice,nota,pes,no_ar,retidao,caminho,valido\n");
        for (size_t i = 0; i < gpu.size(); ++i) {
            const EvalResult& b = gpu[i].metrics;
            std::printf("%zu,%.4f,%.3f,%.3f,%.3f,%.3f,%d\n", i, gpu[i].fitness, b.feet, b.airborne, b.straightness,
                        b.pathLength, gpu[i].valid ? 1 : 0);
        }
        return 0;
    }
    std::printf("%zu genomas. Avaliando na CPU (threads em paralelo)...\n", cpu.size());
    {
        std::vector<std::thread> pool;
        for (size_t i = 0; i < cpu.size(); ++i) pool.emplace_back([&, i]() { Evolution::evaluateOne(cpu[i], cfg); });
        for (auto& t : pool) t.join();
    }
    std::string info;
    if (!gpu::available(&info)) { std::fprintf(stderr, "sem GPU\n"); return 1; }
    std::vector<Individual*> ptrs;
    for (Individual& g : gpu) ptrs.push_back(&g);
    if (!gpu::evaluateIndividuals(ptrs, cfg)) { std::fprintf(stderr, "a GPU falhou\n"); return 1; }
    std::printf("%3s | %16s | %13s | %13s | %13s\n", "#", "nota CPU / GPU", "pés", "no ar", "retidão");
    double errFit = 0;
    for (size_t i = 0; i < cpu.size(); ++i) {
        const EvalResult& a = cpu[i].metrics;
        const EvalResult& b = gpu[i].metrics;
        std::printf("%3zu | %6.3f / %6.3f | %5.2f / %5.2f | %5.2f / %5.2f | %5.2f / %5.2f%s\n", i, cpu[i].fitness,
                    gpu[i].fitness, a.feet, b.feet, a.airborne, b.airborne, a.straightness, b.straightness,
                    cpu[i].valid != gpu[i].valid ? "  <-- validade diferente" : "");
        if (cpu[i].fitness > 1e-6) errFit += std::fabs(gpu[i].fitness - cpu[i].fitness) / cpu[i].fitness;
    }
    std::printf("erro relativo médio da nota: %.2f%%\n", 100.0 * errFit / std::max<size_t>(1, cpu.size()));
    return 0;
}

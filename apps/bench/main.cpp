// =============================================================================
// genese-bench — Mede o custo real de uma avaliação (decide o orçamento do projeto)
// -----------------------------------------------------------------------------
// Gera corpos ALEATÓRIOS (aprox. metade da grade preenchida, mistura de
// materiais) em grades N³ e mede:
//   • tempo de UMA avaliação em uma thread;
//   • vazão (avaliações por hora) usando todas as threads, que é como o treino roda.
//
// Uso: genese-bench [--sizes 8,10] [--seconds 10] [--count 8] [--threads 4]
// =============================================================================
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "eval/evaluate.hpp"
#include "math/rng.hpp"

using namespace genese;

/// Corpo aleatório: cada voxel existe com probabilidade `fill`; o material é sorteado
/// (40% mole, 20% rígido, 40% músculo) e a fase é uniforme. Fica só a maior componente.
static VoxelGrid randomBody(int n, double fill, Rng& rng) {
    VoxelGrid g(n, n, n);
    for (int z = 0; z < n; ++z)
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x) {
                if (!rng.chance(fill)) continue;
                const double u = rng.uniform();
                const Material m = u < 0.4 ? Material::Soft : (u < 0.6 ? Material::Rigid : Material::Muscle);
                g.set(x, y, z, m, rng.uniform(-det::PI, det::PI));
            }
    g.keepLargestComponent();
    g.dropToFloor();
    return g;
}

// Ponto de entrada: para cada tamanho de grade, gera corpos aleatórios, mede o tempo de uma avaliação em uma thread e a
// vazão com todas as threads, e imprime a estimativa de avaliações por hora.
int main(int argc, char** argv) {
    std::vector<int> sizes = {8, 10};
    double seconds = 10.0;
    int count = 8;
    int threads = static_cast<int>(std::thread::hardware_concurrency());
    if (threads <= 0) threads = 4;

    for (int i = 1; i < argc; ++i) {
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (!std::strcmp(argv[i], "--sizes")) {
            sizes.clear();
            std::string s = next();
            size_t pos = 0;
            while (pos < s.size()) {
                size_t comma = s.find(',', pos);
                if (comma == std::string::npos) comma = s.size();
                sizes.push_back(std::atoi(s.substr(pos, comma - pos).c_str()));
                pos = comma + 1;
            }
        } else if (!std::strcmp(argv[i], "--seconds")) seconds = std::atof(next().c_str());
        else if (!std::strcmp(argv[i], "--count")) count = std::atoi(next().c_str());
        else if (!std::strcmp(argv[i], "--threads")) threads = std::atoi(next().c_str());
    }

    SimParams params;
    const WorldParams world = worldByName("plains");
    using Clock = std::chrono::steady_clock;

    std::printf("Benchmark: %.1f s simulados por avaliacao, %d substeps/quadro, %d threads\n\n", seconds,
                params.substeps, threads);
    std::printf("%-6s %9s %9s %12s %14s %10s\n", "grade", "voxels", "pontos", "s/aval(1t)", "aval/hora(Nt)",
                "invalidos");

    for (int n : sizes) {
        Rng rng(1234u + n);
        std::vector<VoxelGrid> bodies;
        double voxSum = 0, ptsSum = 0;
        for (int k = 0; k < count; ++k) bodies.push_back(randomBody(n, 0.55, rng));

        // --- 1 thread ---
        int invalid = 0;
        const auto t0 = Clock::now();
        for (const VoxelGrid& g : bodies) {
            SoftBody b(g, params, defaultController(params));
            voxSum += b.numVoxels();
            ptsSum += b.numPoints();
            if (!evaluate(b, params, world, seconds).valid) ++invalid;
        }
        const double single = std::chrono::duration<double>(Clock::now() - t0).count() / count;

        // --- N threads (uma avaliação por thread, como no treino) ---
        std::atomic<int> nextJob{0};
        const int jobs = count * threads;
        const auto t1 = Clock::now();
        std::vector<std::thread> pool;
        for (int t = 0; t < threads; ++t)
            pool.emplace_back([&]() {
                for (int j = nextJob++; j < jobs; j = nextJob++)
                    evaluate(bodies[j % count], defaultController(params), params, world, seconds);
            });
        for (auto& th : pool) th.join();
        const double wall = std::chrono::duration<double>(Clock::now() - t1).count();
        const double perHour = jobs / wall * 3600.0;

        std::printf("%2d^3   %9.0f %9.0f %12.3f %14.0f %7d/%d\n", n, voxSum / count, ptsSum / count, single, perHour,
                    invalid, count);
    }
    return 0;
}

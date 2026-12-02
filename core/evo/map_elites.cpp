// =============================================================================
// map_elites.cpp — Implementação do MAP-Elites (ver map_elites.hpp)
// -----------------------------------------------------------------------------
// MAP-Elites (Mouret & Clune 2015): em vez de uma população, um MAPA de casas definidas por
// descritores de comportamento (aqui, 20 × 20); cada casa guarda o melhor indivíduo ("elite")
// que caiu nela. Laço: escolhe um elite ao acaso → muta (ou cruza) → avalia → ocupa a casa
// se estiver vazia ou se a nota for maior. Os lotes são avaliados em paralelo (ou na GPU) e
// inseridos em ordem fixa, de modo que o mapa final não depende do número de threads.
// =============================================================================
#include "map_elites.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>

namespace genese {

MapElites::MapElites(const MapElitesConfig& cfg)
    : cfg_(cfg), rng_(cfg.base.seed, 11u),
      cells_(static_cast<size_t>(cfg.binsX) * cfg.binsY), filled_(static_cast<size_t>(cfg.binsX) * cfg.binsY, false) {}

/// Insere a criatura na casa dos seus descritores, se ela for melhor que a dona.
void MapElites::insert(Individual& ind) {
    if (!ind.valid || ind.fitness <= 0.0 || ind.voxels == 0) return;  // corpos que não andam não entram
    double bdX, bdY;
    if (cfg_.descriptors == Descriptors::Gait) {
        const double amp = ind.genome.amplitude >= 0 ? ind.genome.amplitude : cfg_.base.sim.muscleAmplitude;
        bdX = std::max(0.0, std::min(1.0, (amp - kMinAmplitude) / (kMaxAmplitude - kMinAmplitude)));  // força: mín → 0, máx → 1
        bdY = std::max(0.0, std::min(1.0, ind.metrics.feet / cfg_.maxFeet));
    } else {
        const int N = cfg_.base.body.resolution;
        bdX = static_cast<double>(ind.voxels) / (N * N * N);
        bdY = static_cast<double>(ind.muscles) / ind.voxels;
    }
    const int ix = std::min(cfg_.binsX - 1, static_cast<int>(bdX * cfg_.binsX));
    const int iy = std::min(cfg_.binsY - 1, static_cast<int>(bdY * cfg_.binsY));
    const size_t c = static_cast<size_t>(ix + cfg_.binsX * iy);
    if (filled_[c] && cells_[c].ind.fitness >= ind.fitness) return;
    cells_[c] = Elite{ind, bdX, bdY, evaluations_};
    filled_[c] = true;
}

// Laço do MAP-Elites (Mouret & Clune 2015, arXiv:1504.04909), em LOTES: (1) gera os filhos (aleatórios até
// `initialRandom` avaliações; depois, escolhe um elite uniformemente, cruza com outro com probabilidade
// `crossoverProb` ou só muta); (2) avalia o lote (GPU se houver, senão CPU em paralelo, uma criatura por thread);
// (3) insere em ORDEM FIXA, o que mantém o resultado independente do nº de threads; (4) chama `onBatch`
// com a cobertura, o QD-score (soma das notas) e a melhor nota.
void MapElites::run(const std::function<void(const MapElitesStats&, const MapElites&)>& onBatch) {
    const auto t0 = std::chrono::steady_clock::now();
    while (evaluations_ < cfg_.budget) {
        // ---- 1-2) Gera um lote de filhos (aleatórios no início) ----
        tracker_.newGeneration();
        std::vector<int> occupied;
        for (size_t i = 0; i < filled_.size(); ++i)
            if (filled_[i]) occupied.push_back(static_cast<int>(i));
        const int n = static_cast<int>(std::min<long long>(cfg_.batchSize, cfg_.budget - evaluations_));
        std::vector<Individual> batch(n);
        for (Individual& child : batch) {
            child.id = nextId_++;
            if (evaluations_ < cfg_.initialRandom || occupied.empty()) {
                child.genome = randomViableGenome(rng_, tracker_, cfg_.base.initialExtraNodesMax, cfg_.base.evolveAmplitude,
                                                  cfg_.base.body);
                stampRunGenes(child.genome, cfg_.base);
                child.origin = "aleatório";
            } else {
                const Elite& p1 = cells_[occupied[rng_.below(static_cast<uint32_t>(occupied.size()))]];
                Genome base;
                if (occupied.size() > 1 && rng_.chance(cfg_.crossoverProb)) {
                    const Elite& p2 = cells_[occupied[rng_.below(static_cast<uint32_t>(occupied.size()))]];
                    const bool first = p1.ind.fitness >= p2.ind.fitness;
                    base = Genome::crossover(first ? p1.ind.genome : p2.ind.genome, first ? p2.ind.genome : p1.ind.genome, rng_);
                    child.origin = "cruzamento";
                } else {
                    base = p1.ind.genome;
                    child.origin = "mutação";
                }
                // Estilo Small: mutação pequena repetida até o filho ser viável e
                // diferente (nenhum clone gasta simulação). Classic: comportamento antigo.
                child.genome = varyGenome(base, cfg_.base.body, rng_, tracker_, cfg_.base.mutation, 1.0);
            }
        }
        // ---- 3) Avalia o lote: na GPU, se houver avaliador em lote; senão (ou se ele
        //         falhar), em paralelo na CPU (uma criatura por thread) ----
        std::vector<Individual*> ptrs;
        for (Individual& c : batch) ptrs.push_back(&c);
        if (!(cfg_.base.batchEvaluator && cfg_.base.batchEvaluator(ptrs, cfg_.base))) {
            std::atomic<int> next{0};
            std::vector<std::thread> pool;
            for (int t = 0; t < std::max(1, cfg_.base.threads); ++t)
                pool.emplace_back([&]() {
                    for (int i = next++; i < n; i = next++) Evolution::evaluateOne(batch[i], cfg_.base);
                });
            for (auto& th : pool) th.join();
        }
        // ---- 4) Insere no mapa, em ordem fixa (determinístico) ----
        for (Individual& child : batch) Evolution::applyCosts(child, cfg_.base);
        for (Individual& child : batch) {
            ++evaluations_;
            insert(child);
        }

        MapElitesStats st{};
        st.evaluations = evaluations_;
        for (size_t i = 0; i < filled_.size(); ++i)
            if (filled_[i]) {
                ++st.filled;
                st.qdScore += cells_[i].ind.fitness;
                st.best = std::max(st.best, cells_[i].ind.fitness);
            }
        st.coverage = static_cast<double>(st.filled) / filled_.size();
        st.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        onBatch(st, *this);
    }
}

// Grava o arquivo do zoológico (formato em PROJETO_TECNICO §10): uma entrada por casa ocupada, com a nota,
// as métricas de comportamento e o genoma completo (JSON com 17 dígitos por peso, para a ida e volta ser exata).
bool MapElites::writeArchiveJson(const std::string& path) const {
    std::FILE* f = std::fopen(path.c_str(), "w");
    if (!f) return false;
    std::fprintf(f, "{\"version\":1,\"world\":\"%s\",\"resolution\":%d,\"bins\":[%d,%d],\"descriptors\":%s,"
                    "\"evaluations\":%lld,\"cells\":[\n",
                 cfg_.base.world.name.c_str(), cfg_.base.body.resolution, cfg_.binsX, cfg_.binsY,
                 cfg_.descriptors == Descriptors::Gait ? "[\"amplitude\",\"feet\"]" : "[\"fill\",\"muscle\"]", evaluations_);
    bool first = true;
    for (size_t i = 0; i < cells_.size(); ++i) {
        if (!filled_[i]) continue;
        const Elite& e = cells_[i];
        const EvalResult& m = e.ind.metrics;
        std::fprintf(f, "%s{\"x\":%d,\"y\":%d,\"fitness\":%.5f,\"fill\":%.4f,\"muscle\":%.4f,\"voxels\":%d,\"born\":%lld,"
                        "\"symmetry\":%.4f,\"path\":%.4f,\"straightness\":%.4f,\"airborne\":%.4f,\"tilted\":%.4f,"
                        "\"rotationDeg\":%.1f,\"costOfTransport\":%.4f,\"frequency\":%.4f,\"feet\":%.3f,\"amplitude\":%.4f,\"genome\":%s}",
                     first ? "" : ",\n", static_cast<int>(i % cfg_.binsX), static_cast<int>(i / cfg_.binsX), e.ind.fitness,
                     e.bdX, e.bdY, e.ind.voxels, e.bornAt, e.ind.symmetry, m.pathLength, m.straightness, m.airborne,
                     m.tilted, m.rotationDeg, m.costOfTransport, e.ind.genome.frequency, m.feet,
                     e.ind.genome.amplitude >= 0 ? e.ind.genome.amplitude : cfg_.base.sim.muscleAmplitude,
                     e.ind.genome.toJson().c_str());
        first = false;
    }
    std::fprintf(f, "\n]}\n");
    std::fclose(f);
    return true;
}

}  // namespace genese

// =============================================================================
// genese-zoo — Constrói um "zoológico" com MAP-Elites
// -----------------------------------------------------------------------------
// Uso: genese-zoo --name zoo1 --grid 6 --budget 20000 --batch 64 --world plains
//                 --seed 1 --threads 4 --duration 6 [--amp 0.2] [--evolve-amp]
//                 [--descriptors body|gait] [--viewer web/viewer/data]
//                 [--mutation small|classic] [--min-fill 0.25]
//
// Saídas:
//   runs/<name>/log.csv        cobertura, QD-score e melhor fitness por lote
//   runs/<name>/archive.json   o mapa inteiro (reescrito a cada ~10% do orçamento)
//   <viewer>/<name>_cXX_YY.json replays de 12 espécies representativas: a melhor de
//                              cada região de um recorte 4×3 do mapa (tipos de corpo
//                              bem diferentes entre si)
// =============================================================================
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

#include "evo/map_elites.hpp"
#include "io/replay_writer.hpp"

#ifdef GENESE_WITH_GPU
#include "gpu_eval.hpp"
#endif

using namespace genese;

// Reavalia uma elite NA CPU, com gravação, e escreve o replay JSON para o visualizador (título e legenda com
// voxels, % de músculo, força, pés, distância e retidão). Os replays do site saem sempre da CPU em double.
static void writeEliteReplay(const Elite& e, const EvoConfig& cfg, const std::string& dir, const std::string& name) {
    const VoxelGrid grid = expressBody(e.ind.genome, cfg.body);
    if (grid.countFilled() == 0) return;
    const OpenLoopController ctrl = controllerFor(e.ind.genome, cfg.sim);
    SoftBody body(grid, cfg.sim, ctrl);
    Recorder rec;
    const EvalResult r = evaluate(body, cfg.sim, cfg.world, cfg.evalDuration, &rec);  // mesma duração da evolução
    char title[96], sub[200];
    std::snprintf(title, sizeof title, "Espécie %s", name.substr(name.rfind("_c") + 2).c_str());
    const double amp = e.ind.genome.amplitude >= 0 ? e.ind.genome.amplitude : cfg.sim.muscleAmplitude;
    std::snprintf(sub, sizeof sub, "%d voxels · %.0f%% músculo · força ±%.0f%% · %.1f pés · %.2f m em %.0f s · retidão %.2f",
                  e.ind.voxels, 100.0 * e.ind.muscles / std::max(1, e.ind.voxels), 100 * amp, e.ind.metrics.feet,
                  e.ind.fitness, cfg.evalDuration, e.ind.metrics.straightness);
    writeReplayJson(dir + "/" + name + ".json", ReplayMeta{name, title, sub, e.ind.genome.toJson()}, cfg.world, cfg.sim,
                    body, rec, r);
}

// Ponto de entrada: lê as opções, monta o MapElitesConfig, roda o MAP-Elites (CPU ou GPU) imprimindo o progresso a
// cada lote, grava runs/<nome>/log.csv e archive.json e os replays das elites no visualizador.
int main(int argc, char** argv) {
    MapElitesConfig cfg;
    std::string name = "zoo", runsDir = "runs", viewerDir = "web/viewer/data", worldName = "plains";
    for (int i = 1; i < argc; ++i) {
        auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : "0"; };
        const char* a = argv[i];
        if (!std::strcmp(a, "--name")) name = next();
        else if (!std::strcmp(a, "--grid")) cfg.base.body.resolution = std::atoi(next());
        else if (!std::strcmp(a, "--budget")) cfg.budget = std::atoll(next());
        else if (!std::strcmp(a, "--batch")) cfg.batchSize = std::atoi(next());
        else if (!std::strcmp(a, "--init")) cfg.initialRandom = std::atoi(next());
        else if (!std::strcmp(a, "--world")) worldName = next();
        else if (!std::strcmp(a, "--mutation")) {  // small (padrão, estilo evosoro) | classic (rodadas A e B)
            const std::string m = next();
            if (m == "classic") cfg.base.mutation.style = MutationStyle::Classic;
            else if (m == "small") cfg.base.mutation.style = MutationStyle::Small;
            else { std::fprintf(stderr, "--mutation deve ser small ou classic\n"); return 1; }
        }
        else if (!std::strcmp(a, "--gpu")) {  // simulação na GPU (só nos executáveis *-gpu)
#ifdef GENESE_WITH_GPU
            std::string info;
            if (!gpu::available(&info)) { std::fprintf(stderr, "--gpu: nenhuma GPU CUDA disponível\n"); return 1; }
            std::printf("GPU: %s (física em float; se falhar, cai para a CPU)\n", info.c_str());
            cfg.base.batchEvaluator = gpu::evaluateIndividuals;
#else
            std::fprintf(stderr, "--gpu: este executável foi compilado sem GPU; use genese-*-gpu\n");
            return 1;
#endif
        }
        else if (!std::strcmp(a, "--size-cost")) cfg.base.sizeCost = std::atof(next());  // custo de tamanho (Cheney 2013)
        else if (!std::strcmp(a, "--material-cost")) {  // custos por material: "músculo,mole,osso" (ex.: 1,0.35,0.2)
            if (std::sscanf(next(), "%lf,%lf,%lf", &cfg.base.costMuscle, &cfg.base.costSoft, &cfg.base.costRigid) != 3) {
                std::fprintf(stderr, "--material-cost espera músculo,mole,osso (ex.: 1,0.35,0.2)\n");
                return 1;
            }
        }
        else if (!std::strcmp(a, "--bilateral")) cfg.base.bilateral = true;  // corpo espelhado
        else if (!std::strcmp(a, "--falloff")) cfg.base.body.centerFalloff = std::atof(next());  // contra as paredes
        else if (!std::strcmp(a, "--muscle-amp")) cfg.base.sim.muscleAmplitude = std::atof(next());  // força fixa
        else if (!std::strcmp(a, "--min-fill")) cfg.base.body.minFill = std::atof(next());  // piso de tamanho (fração da grade)
        else if (!std::strcmp(a, "--seed")) cfg.base.seed = std::strtoull(next(), nullptr, 10);
        else if (!std::strcmp(a, "--threads")) cfg.base.threads = std::atoi(next());
        else if (!std::strcmp(a, "--duration")) cfg.base.evalDuration = std::atof(next());
        else if (!std::strcmp(a, "--amp")) cfg.base.sim.muscleAmplitude = std::atof(next());
        else if (!std::strcmp(a, "--evolve-amp")) cfg.base.evolveAmplitude = true;
        else if (!std::strcmp(a, "--descriptors")) {
            const std::string d = next();
            cfg.descriptors = d == "gait" ? Descriptors::Gait : Descriptors::Body;
            if (cfg.descriptors == Descriptors::Gait) cfg.base.evolveAmplitude = true;  // o eixo X é o gene da força
        }
        else if (!std::strcmp(a, "--runs")) runsDir = next();
        else if (!std::strcmp(a, "--viewer")) viewerDir = next();
        else { std::fprintf(stderr, "argumento desconhecido: %s\n", a); return 1; }
    }
    cfg.base.world = worldByName(worldName);
    // A GPU mede os pés com as mesmas regras da CPU (gpu/check_eval.cpp: diferença
    // típica < 0,1 pé; até ~0,2 em criaturas que pulam muito). Avisamos mesmo assim.
    if (cfg.base.batchEvaluator && cfg.descriptors == Descriptors::Gait)
        std::printf("Aviso: eixo 'pés' medido na GPU (float); pode diferir ~0,1–0,2 pé da CPU.\n");
    const std::string outDir = runsDir + "/" + name;
    std::filesystem::create_directories(outDir);
    std::filesystem::create_directories(viewerDir);

    std::FILE* log = std::fopen((outDir + "/log.csv").c_str(), "w");
    if (!log) return 1;
    std::fprintf(log, "evaluations,filled,coverage,qd_score,best,seconds\n");
    std::printf("Zoológico '%s': grade %d³, mapa %d×%d, orçamento %lld avaliações, mundo %s, %.0f s por avaliação, "
                "músculo %s, eixos %s, mutação %s, piso %.0f%%\n", name.c_str(), cfg.base.body.resolution, cfg.binsX, cfg.binsY, cfg.budget,
                cfg.base.world.name.c_str(), cfg.base.evalDuration,
                cfg.base.evolveAmplitude ? "evoluído (5–20%)" : (std::to_string(static_cast<int>(100 * cfg.base.sim.muscleAmplitude)) + "% fixo").c_str(),
                cfg.descriptors == Descriptors::Gait ? "força × pés" : "tamanho × músculo",
                cfg.base.mutation.style == MutationStyle::Classic ? "classic" : "small", 100 * cfg.base.body.minFill);

    long long nextCheckpoint = cfg.budget / 10;
    MapElites me(cfg);
    me.run([&](const MapElitesStats& s, const MapElites& m) {
        std::fprintf(log, "%lld,%d,%.4f,%.4f,%.4f,%.1f\n", s.evaluations, s.filled, s.coverage, s.qdScore, s.best, s.seconds);
        std::fflush(log);
        if (s.evaluations >= nextCheckpoint || s.evaluations >= cfg.budget) {
            m.writeArchiveJson(outDir + "/archive.json");
            nextCheckpoint += cfg.budget / 10;
            std::printf("%7lld aval  %3d casas (%4.1f%%)  QD=%8.2f  melhor=%.3f m  %6.0fs\n", s.evaluations, s.filled,
                        100 * s.coverage, s.qdScore, s.best, s.seconds);
            std::fflush(stdout);
        }
    });
    std::fclose(log);

    // 12 espécies representativas: a melhor elite de cada região de um recorte 4 (tamanho) × 3 (músculo).
    const int RX = 4, RY = 3;
    int written = 0;
    for (int ry = 0; ry < RY; ++ry)
        for (int rx = 0; rx < RX; ++rx) {
            const Elite* best = nullptr;
            for (size_t i = 0; i < me.cells().size(); ++i) {
                if (!me.filled()[i]) continue;
                const int x = static_cast<int>(i % cfg.binsX), y = static_cast<int>(i / cfg.binsX);
                if (x * RX / cfg.binsX != rx || y * RY / cfg.binsY != ry) continue;
                if (!best || me.cells()[i].ind.fitness > best->ind.fitness) best = &me.cells()[i];
            }
            if (!best) continue;
            const size_t idx = static_cast<size_t>(best - me.cells().data());
            char nm[96];
            std::snprintf(nm, sizeof nm, "%s_c%02d_%02d", name.c_str(), static_cast<int>(idx % cfg.binsX),
                          static_cast<int>(idx / cfg.binsX));
            writeEliteReplay(*best, cfg.base, viewerDir, nm);
            ++written;
        }
    writeReplayIndex(viewerDir);
    std::printf("\n%d espécies representativas gravadas para o visualizador. Mapa em %s/archive.json\n", written,
                outDir.c_str());
    return 0;
}

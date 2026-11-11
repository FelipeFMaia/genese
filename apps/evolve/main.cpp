// =============================================================================
// genese-evolve — Roda uma evolução (AG NEAT + operadores) e grava os resultados
// -----------------------------------------------------------------------------
// Uso (todos opcionais):
//   genese-evolve --name run1 --grid 6 --pop 120 --gens 60 --seed 1
//                 --world plains --duration 6 --threads 4
//                 [--no-varmut] [--no-synth] [--no-randpred] [--no-genocide]
//                 [--mutation small|classic] [--min-fill 0.25] [--snapshot-every N] [--muscle-amp 0.20] [--falloff 0] [--bilateral]
//                 [--size-cost C]   (nota = distância × (1 − C·voxels/grade); Cheney 2013 usa C = 1)
//                 [--material-cost M,S,R]  (custo por voxel de músculo, mole e osso; ex.: 1,0.35,0.2)
//                 [--selection neat|afpo] [--no-protection]  (passo 5: AFPO + proteção do estreante)
//                 [--runs runs] [--viewer web/viewer/data] [--no-replays]
//
// Saídas:
//   runs/<name>/log.csv      uma linha por geração (para os gráficos)
//   runs/<name>/best.jsonl   melhor genoma de cada geração (JSON por linha)
//   runs/<name>/config.txt   parâmetros usados (reprodutibilidade)
//   <viewer>/<name>_gNNN.json   replays de 10 s dos marcos da linhagem (0, 25, 50, 75%,
//                               última e, com --snapshot-every N, a cada N gerações)
// =============================================================================
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <set>
#include <string>

#include "evo/neat.hpp"
#include "io/replay_writer.hpp"

#ifdef GENESE_WITH_GPU
#include "gpu_eval.hpp"
#endif

using namespace genese;

/// Simula o genoma por 10 s com gravação e escreve o replay para o visualizador.
static void writeGenomeReplay(const Individual& ind, const EvoConfig& cfg, const std::string& dir,
                              const std::string& name, const std::string& title, const std::string& subtitle) {
    const VoxelGrid grid = expressBody(ind.genome, cfg.body);
    if (grid.countFilled() == 0) return;
    const OpenLoopController ctrl = controllerFor(ind.genome, cfg.sim);
    SoftBody body(grid, cfg.sim, ctrl);
    Recorder rec;
    const EvalResult r = evaluate(body, cfg.sim, cfg.world, 10.0, &rec);
    writeReplayJson(dir + "/" + name + ".json", ReplayMeta{name, title, subtitle, ind.genome.toJson()}, cfg.world,
                    cfg.sim, body, rec, r);
}

int main(int argc, char** argv) {
    EvoConfig cfg;
    std::string name = "run", runsDir = "runs", viewerDir = "web/viewer/data", worldName = "plains";
    bool replays = true;
    int snapshotEvery = 0;  // 0 = só os marcos fixos
    for (int i = 1; i < argc; ++i) {
        auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : "0"; };
        const char* a = argv[i];
        if (!std::strcmp(a, "--name")) name = next();
        else if (!std::strcmp(a, "--grid")) cfg.body.resolution = std::atoi(next());
        else if (!std::strcmp(a, "--pop")) cfg.populationSize = std::atoi(next());
        else if (!std::strcmp(a, "--gens")) cfg.generations = std::atoi(next());
        else if (!std::strcmp(a, "--seed")) cfg.seed = std::strtoull(next(), nullptr, 10);
        else if (!std::strcmp(a, "--world")) worldName = next();
        else if (!std::strcmp(a, "--mutation")) {  // small (padrão, estilo evosoro) | classic (rodadas A e B)
            const std::string m = next();
            if (m == "classic") cfg.mutation.style = MutationStyle::Classic;
            else if (m == "small") cfg.mutation.style = MutationStyle::Small;
            else { std::fprintf(stderr, "--mutation deve ser small ou classic\n"); return 1; }
        }
        else if (!std::strcmp(a, "--gpu")) {  // simulação na GPU (só nos executáveis *-gpu)
#ifdef GENESE_WITH_GPU
            std::string info;
            if (!gpu::available(&info)) { std::fprintf(stderr, "--gpu: nenhuma GPU CUDA disponível\n"); return 1; }
            std::printf("GPU: %s (física em float; se falhar, cai para a CPU)\n", info.c_str());
            cfg.batchEvaluator = gpu::evaluateIndividuals;
#else
            std::fprintf(stderr, "--gpu: este executável foi compilado sem GPU; use genese-*-gpu\n");
            return 1;
#endif
        }
        else if (!std::strcmp(a, "--size-cost")) cfg.sizeCost = std::atof(next());  // custo de tamanho (Cheney 2013): 0 a 1
        else if (!std::strcmp(a, "--material-cost")) {  // custos por material: "músculo,mole,osso" (ex.: 1,0.35,0.2)
            if (std::sscanf(next(), "%lf,%lf,%lf", &cfg.costMuscle, &cfg.costSoft, &cfg.costRigid) != 3) {
                std::fprintf(stderr, "--material-cost espera músculo,mole,osso (ex.: 1,0.35,0.2)\n");
                return 1;
            }
        }
        else if (!std::strcmp(a, "--selection")) {  // neat (espécies, padrão) | afpo (Pareto + proteção do estreante)
            const std::string m = next();
            if (m == "afpo") cfg.selection = Selection::Afpo;
            else if (m == "neat") cfg.selection = Selection::NeatSpecies;
            else { std::fprintf(stderr, "--selection deve ser neat ou afpo\n"); return 1; }
        }
        else if (!std::strcmp(a, "--no-protection")) cfg.afpoProtection = false;  // AFPO sem a proteção (braço de controle)
        else if (!std::strcmp(a, "--bilateral")) cfg.bilateral = true;  // corpo espelhado (empurrão)
        else if (!std::strcmp(a, "--falloff")) cfg.body.centerFalloff = std::atof(next());  // presença − k·d² (contra as paredes)
        else if (!std::strcmp(a, "--muscle-amp")) cfg.sim.muscleAmplitude = std::atof(next());  // força fixa (fração linear)
        else if (!std::strcmp(a, "--min-fill")) cfg.body.minFill = std::atof(next());  // piso de tamanho (fração da grade)
        else if (!std::strcmp(a, "--duration")) cfg.evalDuration = std::atof(next());
        else if (!std::strcmp(a, "--threads")) cfg.threads = std::atoi(next());
        else if (!std::strcmp(a, "--no-varmut")) cfg.variableMutation = false;
        else if (!std::strcmp(a, "--no-synth")) cfg.predationSynthesis = false;
        else if (!std::strcmp(a, "--no-randpred")) cfg.predationRandom = false;
        else if (!std::strcmp(a, "--no-genocide")) cfg.genocide = false;
        else if (!std::strcmp(a, "--runs")) runsDir = next();
        else if (!std::strcmp(a, "--viewer")) viewerDir = next();
        else if (!std::strcmp(a, "--no-replays")) replays = false;
        else if (!std::strcmp(a, "--snapshot-every")) snapshotEvery = std::atoi(next());  // replay do melhor a cada N gerações
        else { std::fprintf(stderr, "argumento desconhecido: %s\n", a); return 1; }
    }
    cfg.world = worldByName(worldName);

    const std::string outDir = runsDir + "/" + name;
    std::filesystem::create_directories(outDir);
    if (replays) std::filesystem::create_directories(viewerDir);

    if (std::FILE* c = std::fopen((outDir + "/config.txt").c_str(), "w")) {
        std::fprintf(c, "name=%s\nseed=%llu\ngrid=%d\npop=%d\ngens=%d\nworld=%s\nduration=%.2f\n"
                        "variableMutation=%d\npredationSynthesis=%d\npredationRandom=%d\ngenocide=%d\n"
                        "mutation=%s\nminFill=%.3f\nsizeCost=%.3f\ncostMuscle=%.3f\ncostSoft=%.3f\ncostRigid=%.3f\n"
                        "selection=%s\nafpoProtection=%d\nmuscleAmp=%.3f\ncenterFalloff=%.3f\nbilateral=%d\n",
                     name.c_str(), static_cast<unsigned long long>(cfg.seed), cfg.body.resolution, cfg.populationSize,
                     cfg.generations, cfg.world.name.c_str(), cfg.evalDuration, cfg.variableMutation,
                     cfg.predationSynthesis, cfg.predationRandom, cfg.genocide,
                     cfg.mutation.style == MutationStyle::Classic ? "classic" : "small", cfg.body.minFill, cfg.sizeCost,
                     cfg.costMuscle, cfg.costSoft, cfg.costRigid,
                     cfg.selection == Selection::Afpo ? "afpo" : "neat", cfg.afpoProtection ? 1 : 0, cfg.sim.muscleAmplitude,
                     cfg.body.centerFalloff, cfg.bilateral ? 1 : 0);
        std::fclose(c);
    }
    std::FILE* log = std::fopen((outDir + "/log.csv").c_str(), "w");
    std::FILE* bestLog = std::fopen((outDir + "/best.jsonl").c_str(), "w");
    if (!log || !bestLog) { std::fprintf(stderr, "não consegui escrever em %s\n", outDir.c_str()); return 1; }
    std::fprintf(log, "generation,best,mean,median,species,best_voxels,best_muscles,best_hidden,best_conns,"
                      "mutation_scale,compat_threshold,evaluations,seconds,event,best_distance,best_age,best_energy\n");

    // Marcos da linhagem que viram replay: 0, 25%, 50%, 75% e a última geração.
    std::set<int> milestones = {0, cfg.generations / 4, cfg.generations / 2, 3 * cfg.generations / 4, cfg.generations - 1};
    // Snapshots periódicos: para acompanhar uma rodada longa (por exemplo, de madrugada)
    // vendo o melhor bicho de tempos em tempos no visualizador.
    if (snapshotEvery > 0)
        for (int g = snapshotEvery; g < cfg.generations; g += snapshotEvery) milestones.insert(g);

    std::printf("Evolução '%s': grade %d³, população %d, %d gerações, mundo %s, semente %llu\n", name.c_str(),
                cfg.body.resolution, cfg.populationSize, cfg.generations, cfg.world.name.c_str(),
                static_cast<unsigned long long>(cfg.seed));
    std::printf("%5s %8s %8s %8s %5s %6s %6s %5s %6s %8s\n", "ger", "melhor", "media", "mediana", "esp", "voxels",
                "musc", "nos", "mut", "tempo");

    Evolution evo(cfg);
    evo.run([&](const GenerationStats& s, const Evolution& e) {
        std::fprintf(log, "%d,%.5f,%.5f,%.5f,%d,%d,%d,%d,%d,%.3f,%.3f,%lld,%.1f,%s,%.5f,%d,%.5f\n", s.generation, s.best,
                     s.mean, s.median, s.species, s.bestVoxels, s.bestMuscles, s.bestHidden, s.bestConns, s.mutationScale,
                     s.compatThreshold, s.evaluations, s.seconds, s.event.c_str(), s.bestDistance, s.bestAge, s.bestEnergy);
        std::fflush(log);
        const Individual& b = e.best();
        std::fprintf(bestLog, "{\"generation\":%d,\"fitness\":%.6f,\"voxels\":%d,\"genome\":%s}\n", s.generation,
                     b.fitness, b.voxels, b.genome.toJson().c_str());
        std::fflush(bestLog);
        std::printf("%5d %8.3f %8.3f %8.3f %5d %6d %6d %5d %6.2f %7.0fs %s\n", s.generation, s.best, s.mean, s.median,
                    s.species, s.bestVoxels, s.bestMuscles, s.bestHidden, s.mutationScale, s.seconds, s.event.c_str());
        std::fflush(stdout);
        if (replays && milestones.count(s.generation)) {
            char nm[64], title[64], sub[160];
            std::snprintf(nm, sizeof nm, "%s_g%03d", name.c_str(), s.generation);
            std::snprintf(title, sizeof title, "Geração %d", s.generation);
            std::snprintf(sub, sizeof sub, "evoluída por CPPN-NEAT · %d voxels · %d nós ocultos · %.2f m em %.0f s na evolução",
                          b.voxels, b.genome.hiddenCount(), b.metrics.fitness, cfg.evalDuration);  // distância bruta
            writeGenomeReplay(b, cfg, viewerDir, nm, title, sub);
            writeReplayIndex(viewerDir);  // o visualizador já lista o snapshot novo
        }
    });
    std::fclose(log);
    std::fclose(bestLog);
    // População final inteira (um indivíduo por linha): para ver a VARIABILIDADE da
    // rodada, e não só o campeão (no AFPO, convivem bichos rápidos e caros com lentos e baratos).
    if (std::FILE* pf = std::fopen((outDir + "/population.jsonl").c_str(), "w")) {
        for (const Individual& ind : evo.population())
            std::fprintf(pf, "{\"id\":%d,\"fitness\":%.6f,\"distance\":%.6f,\"valid\":%d,\"voxels\":%d,\"muscles\":%d,"
                             "\"rigid\":%d,\"age\":%d,\"energy\":%.5f,\"origin\":\"%s\",\"genome\":%s}\n",
                         ind.id, ind.fitness, ind.metrics.fitness, ind.valid ? 1 : 0, ind.voxels, ind.muscles, ind.rigid,
                         ind.age, ind.energy, ind.origin.c_str(), ind.genome.toJson().c_str());
        std::fclose(pf);
    }
    if (replays) writeReplayIndex(viewerDir);
    std::printf("\nMelhor de todos: %.3f m (%d voxels). Resultados em %s/\n", evo.bestEver().fitness,
                evo.bestEver().voxels, outDir.c_str());
    return 0;
}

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
// Opções do AFPO para o experimento E2-AFPO (docs/AUDITORIA_CONSENSO_2026-11-12.md, §2 e §4).
// Sem nenhuma delas, o comportamento é IDÊNTICO ao das rodadas antigas (mesma semente = mesmos
// log.csv, best.jsonl e population.jsonl, fora as colunas/chaves novas, só acrescentadas):
//                 [--robust-record K]   recorde só aceito após reavaliar NA CPU K vezes (a exata + K−1
//                                       com o corpo deslocado ~1 mm); vale a média. 0 = desligado (padrão)
//                 [--robust-threads N]  threads da reavaliação (0 = as de --threads)
//                 [--synth-mode post|pareto]   síntese: troca o pior DEPOIS do Pareto (padrão) ou entra como
//                                       candidata do Pareto
//                 [--synth-age median|oldest]  idade da síntese no modo pareto (padrão median)
//                 [--genocide-patience N]      gerações sem recorde antes do genocídio (padrão 20)
//                 [--protect-threshold T]      a idade só zera numa mutação de corpo se a fração de células
//                                       cuja OCUPAÇÃO mudou for > T (padrão 0 = sempre zera)
//                 [--afpo-newgen]       chama InnovationTracker::newGeneration() a cada geração (padrão: não)
//                 [--reeval-survivors]  CORREÇÃO DO "SORTUDO NUNCA REAVALIADO" (docs/RELATORIO_E2_2026-11-20.md): a cada geração
//                                       cada pai válido é simulado DE NOVO (na GPU, no mesmo lote dos filhos) com a frequência
//                                       × (1 + d), |d| em [1e-9, 1e-8], sorteado por um PCG32 dedicado (semente da rodada, id do
//                                       indivíduo, nº da reavaliação); a nota de seleção vira a MÉDIA acumulada. As reavaliações
//                                       entram na coluna `evaluations` (orçamento) e são contadas à parte em `reevaluations`.
//                                       Custa ~2x a GPU por geração. Padrão desligado (= como sempre). Só AFPO
//                 [--reeval-max N]      teto de avaliações por indivíduo (a 1ª + reavaliações); 0 = sem teto (padrão)
//                 [--robust-perturb translate|freq]  como a auditoria do recorde (--robust-record) perturba as notas k >= 1:
//                                       translação de ~1 mm (padrão, só muda o arredondamento) ou frequência × (1 + d), |d| em
//                                       [1e-9, 1e-8] (perturba a dinâmica de verdade, como a S2-f)
//                 [--gpu-replicas R]    (só com --gpu) cada indivíduo é simulado R vezes na GPU (a exata + R−1 com a frequência
//                                       do ritmo perturbada em ~1e-8) e a nota é a MÉDIA: contra os "campeões-fantasma"
//                                       (sorteio feliz do float). R vezes mais GPU. Padrão 1 = como sempre
//                 [--gpu-replica-delta D]  tamanho relativo da perturbação (padrão 1e-8)
//                 [--save-pop-at G1,G2,...]  grava a população inteira nessas gerações (population_gNNN.jsonl)
//
// Saídas:
//   runs/<name>/log.csv      uma linha por geração (para os gráficos)
//   runs/<name>/best.jsonl   melhor genoma de cada geração (JSON por linha)
//   runs/<name>/lineage.csv  AFPO: uma linha por indivíduo vivo por geração (id, pai, origem, idade, nota,
//                            hash da silhueta e do corpo): base para contar inovações de forma
//   runs/<name>/audit.csv    AFPO com --robust-record: cada candidato a recorde e as K notas da CPU
//   runs/<name>/population_gNNN.jsonl   AFPO com --save-pop-at: população inteira da geração NNN
//   runs/<name>/config.txt   parâmetros usados (reprodutibilidade) e PROVENIÊNCIA: gitDescribe (hash do commit, com
//                            "-dirty" se havia mudança local), gitDiffMd5 (md5 de `git diff HEAD`), gitUntracked (nº de
//                            arquivos novos fora do git) e exeMd5 (md5 do próprio executável, lido de /proc/self/exe)
//   <viewer>/<name>_gNNN.json   replays de 10 s dos marcos da linhagem (0, 25, 50, 75%,
//                               última e, com --snapshot-every N, a cada N gerações)
// =============================================================================
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <set>
#include <string>

#include "evo/neat.hpp"
#include "io/md5.hpp"
#include "io/replay_writer.hpp"

// Proveniência (G4): gitinfo.h é gerado pelo CMake a cada build (cmake/gitinfo.cmake). Sem ele (build
// fora do CMake), os campos do config.txt ficam "unknown".
#if __has_include("gitinfo.h")
#include "gitinfo.h"
#endif
#ifndef GENESE_GIT_DESCRIBE
#define GENESE_GIT_DESCRIBE "unknown"
#define GENESE_GIT_DIFF_MD5 "unknown"
#define GENESE_GIT_UNTRACKED -1
#endif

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
    std::set<int> savePopAt;  // gerações em que a população inteira é gravada (--save-pop-at)
    std::string savePopAtText;  // o texto original, para o config.txt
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
        else if (!std::strcmp(a, "--robust-record")) cfg.robustRecordK = std::max(0, std::atoi(next()));
        else if (!std::strcmp(a, "--robust-threads")) cfg.robustThreads = std::max(0, std::atoi(next()));
        else if (!std::strcmp(a, "--synth-mode")) {  // post (padrão) | pareto
            const std::string m = next();
            if (m == "post") cfg.synthMode = SynthMode::Post;
            else if (m == "pareto") cfg.synthMode = SynthMode::Pareto;
            else { std::fprintf(stderr, "--synth-mode deve ser post ou pareto\n"); return 1; }
        }
        else if (!std::strcmp(a, "--synth-age")) {  // median (padrão) | oldest
            const std::string m = next();
            if (m == "median") cfg.synthAge = SynthAge::Median;
            else if (m == "oldest") cfg.synthAge = SynthAge::Oldest;
            else { std::fprintf(stderr, "--synth-age deve ser median ou oldest\n"); return 1; }
        }
        else if (!std::strcmp(a, "--genocide-patience")) cfg.genocidePatience = std::max(1, std::atoi(next()));
        else if (!std::strcmp(a, "--protect-threshold")) cfg.protectThreshold = std::atof(next());
        else if (!std::strcmp(a, "--afpo-newgen")) cfg.afpoNewGen = true;
        else if (!std::strcmp(a, "--reeval-survivors")) cfg.reevalSurvivors = true;
        else if (!std::strcmp(a, "--reeval-max")) cfg.reevalMax = std::max(0, std::atoi(next()));
        else if (!std::strcmp(a, "--robust-perturb")) {  // translate (padrão) | freq
            const std::string m = next();
            if (m == "translate") cfg.robustPerturb = RobustPerturb::Translate;
            else if (m == "freq") cfg.robustPerturb = RobustPerturb::Freq;
            else { std::fprintf(stderr, "--robust-perturb deve ser translate ou freq\n"); return 1; }
        }
        else if (!std::strcmp(a, "--gpu-replicas")) cfg.gpuReplicas = std::max(1, std::atoi(next()));
        else if (!std::strcmp(a, "--gpu-replica-delta")) cfg.gpuReplicaDelta = std::atof(next());
        else if (!std::strcmp(a, "--save-pop-at")) {  // "10,50,100"
            savePopAtText = next();
            std::string tok;
            for (char ch : savePopAtText + ",") {
                if (ch == ',') { if (!tok.empty()) savePopAt.insert(std::atoi(tok.c_str())); tok.clear(); }
                else tok += ch;
            }
        }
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
    if (cfg.selection != Selection::Afpo &&
        (cfg.robustRecordK > 0 || cfg.reevalSurvivors || cfg.synthMode != SynthMode::Post || cfg.protectThreshold > 0.0 || cfg.afpoNewGen ||
         !savePopAt.empty()))
        std::fprintf(stderr, "AVISO: --robust-record, --reeval-survivors, --synth-mode, --protect-threshold, --afpo-newgen e --save-pop-at "
                             "só valem com --selection afpo; serão ignorados.\n");

    const std::string outDir = runsDir + "/" + name;
    std::filesystem::create_directories(outDir);
    if (replays) std::filesystem::create_directories(viewerDir);

    if (std::FILE* c = std::fopen((outDir + "/config.txt").c_str(), "w")) {
        std::fprintf(c, "name=%s\nseed=%llu\ngrid=%d\npop=%d\ngens=%d\nworld=%s\nduration=%.2f\n"
                        "variableMutation=%d\npredationSynthesis=%d\npredationRandom=%d\ngenocide=%d\n"
                        "mutation=%s\nminFill=%.3f\nsizeCost=%.3f\ncostMuscle=%.3f\ncostSoft=%.3f\ncostRigid=%.3f\n"
                        "selection=%s\nafpoProtection=%d\nmuscleAmp=%.3f\ncenterFalloff=%.3f\nbilateral=%d\n"
                        "robustRecordK=%d\nrobustShift=%.6f\nrobustThreads=%d\nsynthMode=%s\nsynthAge=%s\n"
                        "genocidePatience=%d\nprotectThreshold=%.6f\nafpoNewGen=%d\nsavePopAt=%s\n"
                        "gitDescribe=%s\ngitDiffMd5=%s\ngitUntracked=%d\nexeMd5=%s\n"
                        "threads=%d\ngpu=%d\ngpuReplicas=%d\ngpuReplicaDelta=%.3e\nreevalSurvivors=%d\nreevalMax=%d\nrobustPerturb=%s\n",
                     name.c_str(), static_cast<unsigned long long>(cfg.seed), cfg.body.resolution, cfg.populationSize,
                     cfg.generations, cfg.world.name.c_str(), cfg.evalDuration, cfg.variableMutation,
                     cfg.predationSynthesis, cfg.predationRandom, cfg.genocide,
                     cfg.mutation.style == MutationStyle::Classic ? "classic" : "small", cfg.body.minFill, cfg.sizeCost,
                     cfg.costMuscle, cfg.costSoft, cfg.costRigid,
                     cfg.selection == Selection::Afpo ? "afpo" : "neat", cfg.afpoProtection ? 1 : 0, cfg.sim.muscleAmplitude,
                     cfg.body.centerFalloff, cfg.bilateral ? 1 : 0, cfg.robustRecordK, cfg.robustShift,
                     cfg.robustThreads, cfg.synthMode == SynthMode::Pareto ? "pareto" : "post",
                     cfg.synthAge == SynthAge::Oldest ? "oldest" : "median", cfg.genocidePatience, cfg.protectThreshold,
                     cfg.afpoNewGen ? 1 : 0, savePopAtText.c_str(), GENESE_GIT_DESCRIBE, GENESE_GIT_DIFF_MD5,
                     static_cast<int>(GENESE_GIT_UNTRACKED), Md5::ofFile("/proc/self/exe").c_str(),
                     cfg.threads, cfg.batchEvaluator ? 1 : 0, cfg.gpuReplicas, cfg.gpuReplicaDelta,
                     cfg.reevalSurvivors ? 1 : 0, cfg.reevalMax, cfg.robustPerturb == RobustPerturb::Freq ? "freq" : "translate");
        std::fclose(c);
    }
    std::FILE* log = std::fopen((outDir + "/log.csv").c_str(), "w");
    std::FILE* bestLog = std::fopen((outDir + "/best.jsonl").c_str(), "w");
    if (!log || !bestLog) { std::fprintf(stderr, "não consegui escrever em %s\n", outDir.c_str()); return 1; }
    std::fprintf(log, "generation,best,mean,median,species,best_voxels,best_muscles,best_hidden,best_conns,"
                      "mutation_scale,compat_threshold,evaluations,seconds,event,best_distance,best_age,best_energy,"
                      "robust_record,robust_rejected,distinct_silhouettes,distinct_bodies,body_mutations,age_resets");
    // Colunas EXTRAS só com --reeval-survivors (sem a opção o log é idêntico, byte a byte, ao de antes).
    std::fprintf(log, cfg.reevalSurvivors ? ",reevaluations,best_neval,best_first,mean_neval\n" : "\n");
    // Linhagem (AFPO): uma linha por indivíduo vivo por geração; e auditorias do recorde robusto.
    std::FILE* lineage = nullptr;
    std::FILE* audit = nullptr;
    if (cfg.selection == Selection::Afpo) {
        lineage = std::fopen((outDir + "/lineage.csv").c_str(), "w");
        if (lineage) std::fprintf(lineage, "generation,id,parent_id,origin,age,fitness,silhouette_hash,body_hash%s\n",
                                       cfg.reevalSurvivors ? ",n_eval,first_fitness" : "");
        if (cfg.robustRecordK > 0) {
            audit = std::fopen((outDir + "/audit.csv").c_str(), "w");
            if (audit) std::fprintf(audit, "generation,id,gpu_fitness,recorde_antes,media_cpu,aceito,notas_cpu\n");
        }
    }
    // População inteira, um indivíduo por linha. As chaves novas ("parent") vêm ANTES de
    // "genome", que fica sempre por último (os leitores de texto cortam a linha em "genome":).
    auto writePopulation = [&](const std::string& path, const std::vector<Individual>& pop) {
        if (std::FILE* pf = std::fopen(path.c_str(), "w")) {
            for (const Individual& ind : pop)
            {
                char extra[96] = "";  // só com --reeval-survivors: nº de avaliações e a nota da 1ª (GPU); antes de "genome"
                if (cfg.reevalSurvivors) std::snprintf(extra, sizeof extra, "\"nEval\":%d,\"first\":%.6f,", ind.nEval, ind.firstFitness);
                std::fprintf(pf, "{\"id\":%d,\"fitness\":%.6f,\"distance\":%.6f,\"valid\":%d,\"voxels\":%d,\"muscles\":%d,"
                                 "\"rigid\":%d,\"age\":%d,\"energy\":%.5f,\"origin\":\"%s\",\"parent\":%d,%s\"genome\":%s}\n",
                             ind.id, ind.fitness, ind.metrics.fitness, ind.valid ? 1 : 0, ind.voxels, ind.muscles, ind.rigid,
                             ind.age, ind.energy, ind.origin.c_str(), ind.parentId, extra, ind.genome.toJson().c_str());
            }
            std::fclose(pf);
        }
    };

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
        std::fprintf(log, "%d,%.5f,%.5f,%.5f,%d,%d,%d,%d,%d,%.3f,%.3f,%lld,%.1f,%s,%.5f,%d,%.5f,%.5f,%d,%d,%d,%d,%d",
                     s.generation, s.best, s.mean, s.median, s.species, s.bestVoxels, s.bestMuscles, s.bestHidden,
                     s.bestConns, s.mutationScale, s.compatThreshold, s.evaluations, s.seconds, s.event.c_str(),
                     s.bestDistance, s.bestAge, s.bestEnergy, s.robustRecord, s.robustRejected, s.silhouettes, s.bodies,
                     s.bodyMutations, s.ageResets);
        if (cfg.reevalSurvivors)
            std::fprintf(log, ",%lld,%d,%.5f,%.3f\n", s.reevaluations, s.bestNEval, s.bestFirst, s.meanNEval);
        else
            std::fprintf(log, "\n");
        std::fflush(log);
        const Individual& b = e.best();
        std::fprintf(bestLog, "{\"generation\":%d,\"fitness\":%.6f,\"voxels\":%d,\"id\":%d,\"parent\":%d,"
                              "\"origin\":\"%s\",\"genome\":%s}\n",
                     s.generation, b.fitness, b.voxels, b.id, b.parentId, b.origin.c_str(), b.genome.toJson().c_str());
        std::fflush(bestLog);
        if (lineage) {
            for (const Individual& ind : e.population())
            {
                std::fprintf(lineage, "%d,%d,%d,%s,%d,%.6f,%016llx,%016llx", s.generation, ind.id, ind.parentId,
                             ind.origin.c_str(), ind.age, ind.fitness, static_cast<unsigned long long>(ind.silhouetteHash),
                             static_cast<unsigned long long>(ind.bodyHash));
                if (cfg.reevalSurvivors) std::fprintf(lineage, ",%d,%.6f", ind.nEval, ind.firstFitness);
                std::fprintf(lineage, "\n");
            }
            std::fflush(lineage);
        }
        if (audit)
            for (const AuditRecord& a : s.audits) {
                std::fprintf(audit, "%d,%d,%.5f,%.5f,%.5f,%d,", a.generation, a.id, a.gpuFitness, a.recordBefore, a.mean,
                             a.accepted ? 1 : 0);
                for (size_t k = 0; k < a.cpuValues.size(); ++k) std::fprintf(audit, "%s%.5f", k ? ";" : "", a.cpuValues[k]);
                std::fprintf(audit, "\n");
                std::fflush(audit);
            }
        if (savePopAt.count(s.generation) && cfg.selection == Selection::Afpo) {
            char fn[64];
            std::snprintf(fn, sizeof fn, "/population_g%03d.jsonl", s.generation);
            writePopulation(outDir + fn, e.population());
        }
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
    if (lineage) std::fclose(lineage);
    if (audit) std::fclose(audit);
    // População final inteira (um indivíduo por linha): para ver a VARIABILIDADE da
    // rodada, e não só o campeão (no AFPO, convivem bichos rápidos e caros com lentos e baratos).
    writePopulation(outDir + "/population.jsonl", evo.population());
    if (replays) writeReplayIndex(viewerDir);
    if (cfg.robustRecordK > 0 && evo.bestEver().robust >= 0.0)
        std::printf("\nMelhor de todos (recorde robusto, média de %d notas da CPU): %.3f m (nota do avaliador: %.3f; %d voxels). "
                    "Resultados em %s/\n", cfg.robustRecordK, evo.bestEver().robust, evo.bestEver().fitness,
                    evo.bestEver().voxels, outDir.c_str());
    else
        std::printf("\nMelhor de todos: %.3f m (%d voxels). Resultados em %s/\n", evo.bestEver().fitness,
                    evo.bestEver().voxels, outDir.c_str());
    return 0;
}

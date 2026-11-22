// Medição do caos da nota (docs/MEDICAO_CAOS_2026-11-12.md).
// Compilar (depois de build/): g++ -O2 -ffp-contract=off -fno-fast-math -std=c++17 -Icore experiments/caos/medicao_caos.cpp build/libgenese_core.a -o /tmp/caos -lpthread
// Analisar: python3 experiments/caos/analise_caos.py <saida.csv da medição> runs/caos_2026-11-12.csv
// Para cada rodada: 10 genomas da população final (os 5 de maior nota gravada + 5 sorteados
// com semente fixa entre os demais); cada um é avaliado 10 vezes na CPU (20 s): a exata (k=0)
// e 9 com a translação rígida de 0,5 a 1 mm em x/z (a MESMA de Evolution::robustNotes).
// Uso: caos <saida.csv> <threads> [--perturb translate|freq] <runs/rodada> ...
//
// --perturb freq (refação de 19/11/2026, docs/AUDITORIA_CAMPANHA_LONGA_2026-11-19.md, adendo): a medição de
// 12/11 usou a translação rígida, que só muda o arredondamento (~1e-16) e SUBESTIMA o caos. Com `freq`, k = 0 é a
// avaliação exata (igual) e k = 1..9 usam a frequência do ritmo × (1 + d), |d| uniforme em [1e-9, 1e-8], sinal
// aleatório, PCG32 de semente fixa por k (freqPerturbation, core/evo/neat.hpp; a mesma do `genese-reeval --perturb
// freq`). Os mesmos 50 genomas (as populações finais e a semente do sorteio não mudam). Acrescenta a coluna `dfreq`
// ao CSV (dx e dz ficam 0); a análise (analise_caos.py) lê as colunas pelo nome e funciona igual.
// Sem a opção (translate, padrão), a saída é a de sempre, byte a byte.
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#include "evo/neat.hpp"
using namespace genese;
struct Job { int run; int idx; int k; };
struct Row { std::string run, group; int id; double gpu; int k; double dx, dz, dfreq; EvalResult r; int voxels, muscles, rigid; };
struct Pick { std::string run, group; int id; double gpu; Genome g; };
int main(int argc, char** argv) {
    const std::string out = argv[1]; const int threads = std::atoi(argv[2]);
    bool perturbFreq = false;
    std::vector<std::string> runDirs;
    for (int a = 3; a < argc; ++a) {
        if (std::string(argv[a]) == "--perturb" && a + 1 < argc) { perturbFreq = std::string(argv[++a]) == "freq"; continue; }
        runDirs.push_back(argv[a]);
    }
    std::vector<Pick> picks; std::map<std::string, EvoConfig> cfgs;
    for (const std::string& dir : runDirs) {
        const std::string name = dir.substr(dir.rfind('/') + 1);
        std::map<std::string, std::string> kv; { std::ifstream c(dir + "/config.txt"); std::string l; while (std::getline(c, l)) { auto e = l.find('='); if (e != std::string::npos) kv[l.substr(0, e)] = l.substr(e + 1); } }
        EvoConfig cfg; cfg.body.resolution = std::atoi(kv["grid"].c_str()); cfg.body.minFill = std::atof(kv["minFill"].c_str());
        cfg.body.centerFalloff = std::atof(kv["centerFalloff"].c_str()); cfg.evalDuration = std::atof(kv["duration"].c_str());
        cfg.sim.muscleAmplitude = std::atof(kv["muscleAmp"].c_str()); cfg.world = worldByName(kv["world"]);
        cfgs[name] = cfg;
        struct P { int id; double fit; Genome g; };
        std::vector<P> pop; std::ifstream f(dir + "/population.jsonl"); std::string line;
        while (std::getline(f, line)) {
            P p; size_t i = line.find("\"id\":"); p.id = std::atoi(line.c_str() + i + 5);
            i = line.find("\"fitness\":"); p.fit = std::atof(line.c_str() + i + 10);
            size_t g = line.find("\"genome\":"); if (!Genome::fromJson(line.substr(g + 9), p.g)) { std::fprintf(stderr, "genoma ilegível\n"); return 1; }
            pop.push_back(std::move(p));
        }
        std::stable_sort(pop.begin(), pop.end(), [](const P& a, const P& b) { return a.fit > b.fit; });
        for (int i = 0; i < 5; ++i) picks.push_back({name, "top5", pop[i].id, pop[i].fit, pop[i].g});
        // 5 sorteados entre os 20 restantes: Fisher-Yates parcial com PCG32 de semente fixa.
        std::vector<int> rest; for (size_t i = 5; i < pop.size(); ++i) rest.push_back(static_cast<int>(i));
        Rng rng(20261112ULL, 99u);
        for (int i = 0; i < 5; ++i) { int j = i + static_cast<int>(rng.below(static_cast<uint32_t>(rest.size() - i))); std::swap(rest[i], rest[j]); }
        for (int i = 0; i < 5; ++i) picks.push_back({name, "sorteado", pop[rest[i]].id, pop[rest[i]].fit, pop[rest[i]].g});
    }
    std::vector<Job> jobs; for (size_t p = 0; p < picks.size(); ++p) for (int k = 0; k < 10; ++k) jobs.push_back({0, static_cast<int>(p), k});
    std::vector<Row> rows(jobs.size()); std::atomic<size_t> next{0}; std::atomic<int> done{0};
    auto work = [&]() { for (size_t j = next++; j < jobs.size(); j = next++) {
        const Pick& p = picks[jobs[j].idx]; const EvoConfig& cfg = cfgs[p.run]; const int k = jobs[j].k;
        const VoxelGrid grid = expressBody(p.g, cfg.body); const OpenLoopController ctrl = controllerFor(p.g, cfg.sim);
        Row row{p.run, p.group, p.id, p.gpu, k, 0, 0, 0, EvalResult(), grid.countFilled(), grid.count(Material::Muscle), grid.count(Material::Rigid)};
        if (k == 0) row.r = evaluate(grid, ctrl, cfg.sim, cfg.world, cfg.evalDuration);
        else if (perturbFreq) {
            row.dfreq = freqPerturbation(k);
            OpenLoopController c2 = ctrl; c2.frequency *= 1.0 + row.dfreq;
            row.r = evaluate(grid, c2, cfg.sim, cfg.world, cfg.evalDuration);
        } else {
            Rng rs(0x524F425553544B31ULL, static_cast<uint64_t>(k));
            auto jit = [&]() { const double m = cfg.robustShift * (0.5 + 0.5 * rs.uniform()); return rs.chance(0.5) ? m : -m; };
            row.dx = jit(); row.dz = jit();
            SoftBody body(grid, cfg.sim, ctrl); body.translateXZ(row.dx, row.dz);
            row.r = evaluate(body, cfg.sim, cfg.world, cfg.evalDuration);
        }
        rows[j] = row; std::fprintf(stderr, "\r%d/%zu", ++done, jobs.size());
    } };
    std::vector<std::thread> th; for (int t = 0; t < threads; ++t) th.emplace_back(work); for (auto& t : th) t.join();
    std::FILE* o = std::fopen(out.c_str(), "w");
    std::fprintf(o, "run,group,id,gpu_fitness,k,dx,dz,valid,reason,fitness,voxels,muscles,rigid,feet,airborne,straightness,tilted,rotation_deg,speed,max_speed%s\n", perturbFreq ? ",dfreq" : "");
    for (const Row& r : rows) {
        std::fprintf(o, "%s,%s,%d,%.6f,%d,%.8f,%.8f,%d,%s,%.6f,%d,%d,%d,%.4f,%.4f,%.4f,%.4f,%.2f,%.4f,%.3f", r.run.c_str(), r.group.c_str(), r.id, r.gpu, r.k, r.dx, r.dz, r.r.valid ? 1 : 0,
                     r.r.valid ? "-" : r.r.reason.c_str(), r.r.valid ? r.r.fitness : 0.0, r.voxels, r.muscles, r.rigid, r.r.feet, r.r.airborne, r.r.straightness, r.r.tilted, r.r.rotationDeg, r.r.speed, r.r.maxSpeedSeen);
        if (perturbFreq) std::fprintf(o, ",%.3e", r.dfreq);
        std::fprintf(o, "\n");
    }
    std::fclose(o); std::fprintf(stderr, "\n"); return 0;
}

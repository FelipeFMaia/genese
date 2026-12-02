// =============================================================================
// check_eval.cpp — Confere o avaliador da GPU contra o da CPU, criatura por criatura
// -----------------------------------------------------------------------------
// Lê genomas de um .jsonl (campo "genome", como runs/X/best.jsonl ou um archive.json)
// e avalia cada um na CPU (Evolution::evaluateOne, double) e na GPU
// (gpu::evaluateIndividuals, float). Imprime nota, pés, tempo no ar e retidão lado
// a lado. Uso: genese-gpu-check arquivo.jsonl [--max 16] [--duration 20] [--gpu-only]
//   --gpu-only: só a GPU (rápido), para recalcular as métricas de um arquivo inteiro;
//               imprime uma linha CSV por genoma: índice, nota, pés, no ar, retidão, caminho.
//   --csv:      CPU e GPU, mas a saída é CSV (usado por experiments/confirmar_cpu.py, a
//               "passada de confirmação" no fim de cada rodada feita na GPU).
//   --replicas R: a GPU simula cada criatura R vezes (a exata + R−1 com a frequência do ritmo perturbada
//               em ~1e-8) e a nota é a média (EvoConfig::gpuReplicas; padrão 1 = como sempre).
//   --threads N: quantas avaliações de CPU ao mesmo tempo (padrão: nº de núcleos).
//   --speed-rule legacy|v2: regra do detector de velocidade (SimParams::speedRule; padrão legacy), na CPU e na GPU.
//   --world W:   mundo da rodada (plains, ice, moon, track). Padrão: plains.
//   --track-seed N: pista com obstáculos gerada pela semente N (terreno; ver terrain.hpp).
//   --config runs/X/config.txt: aplica o que a RODADA gravou e muda a avaliação (grade, queda radial, força do músculo, duração, regra do
//               detector de velocidade e, com --track-per-gen, o TrackSpec e se a pista é plana): evolução/core/run_config.hpp.
//   --track-spec default|calibrated|flat: o TrackSpec das pistas de --bank/--track-seeds (sem --config; padrão: o do config ou calibrated).
//   --track-mirror 0|1: pista ESPELHADA (H(x) = H(−x), nota |dx|; TrackSpec::mirror) nas pistas de --bank/--track-seeds. Sem a opção: o `trackMirror`
//               do --config (ausente = 0, as rodadas antigas) ou, sem config, LIGADO (padrão do modo pista, auditoria de 25/11).
//   --wall-friction-scale F: fator sobre μs e μk no contato de LADO com o terreno (padrão 1,0 = como sempre; sobrepõe o do config).
//   --track-seeds a,b,c / --bank N: MODO PISTAS (etapa 4 do terreno): cada genoma é avaliado em CADA pista (as sementes dadas, ou as N do
//               banco de teste `testTrackSeed(0..N−1)`, faixa disjunta do treino) na CPU (double) e na GPU (float, um perfil por criatura),
//               com a saída em CSV longo: genoma, pista, nota/validade/picos/obstáculos de cada lado. Sem threads em comum: o resultado é
//               o mesmo com 1 ou N threads (cada simulação é independente).
//   --mixed-test: SÓ GPU. Verifica o terreno POR CRIATURA: avalia o arquivo todo num único lote
//               em que a criatura k anda na pista de semente 1 + k % 4 (e uma em cada 5 em chão
//               plano) e confere se a nota, o maxComX e os obstáculos são idênticos aos de
//               avaliar cada criatura sozinha, com aquela pista no mundo (a GPU é determinística).
// =============================================================================
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "evo/neat.hpp"
#include "evo/run_config.hpp"
#include "gpu_eval.hpp"

using namespace genese;

// Ponto de entrada: lê os genomas do .jsonl, avalia cada um na CPU (double) e na GPU (float) e imprime a comparação
// lado a lado (ou CSV). É a "passada de confirmação" no fim de uma rodada feita na GPU.
int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "uso: genese-gpu-check arquivo.jsonl [--max 16] [--duration 20]\n"); return 1; }
    int maxN = 16;
    bool gpuOnly = false, csv = false, mixedTest = false;
    std::vector<uint64_t> trackSeeds;
    std::string trackSpecName;
    int bank = 0;
    int mirrorOpt = -1;             // --track-mirror: -1 = não dado
    double wallScaleOpt = -1.0;     // --wall-friction-scale: < 0 = não dado
    std::string configPath;
    int threads = static_cast<int>(std::thread::hardware_concurrency());
    EvoConfig cfg;
    cfg.body.resolution = 10;
    cfg.body.minFill = 0.0;  // genomas de arquivos já existentes: não aplicar piso
    cfg.evalDuration = 20.0;
    for (int i = 2; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--max") && i + 1 < argc) maxN = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--duration") && i + 1 < argc) cfg.evalDuration = std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "--gpu-only")) gpuOnly = true;
        else if (!std::strcmp(argv[i], "--mixed-test")) mixedTest = true;
        else if (!std::strcmp(argv[i], "--csv")) csv = true;
        else if (!std::strcmp(argv[i], "--world") && i + 1 < argc) cfg.world = worldByName(argv[++i]);  // mundo da rodada
        else if (!std::strcmp(argv[i], "--track-seed") && i + 1 < argc)
            cfg.world = trackWorld(std::strtoull(argv[++i], nullptr, 10));
        else if (!std::strcmp(argv[i], "--config") && i + 1 < argc) configPath = argv[++i];
        else if (!std::strcmp(argv[i], "--track-spec") && i + 1 < argc) trackSpecName = argv[++i];
        else if (!std::strcmp(argv[i], "--bank") && i + 1 < argc) bank = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--track-mirror") && i + 1 < argc) mirrorOpt = std::atoi(argv[++i]) != 0 ? 1 : 0;
        else if (!std::strcmp(argv[i], "--wall-friction-scale") && i + 1 < argc) wallScaleOpt = std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "--track-seeds") && i + 1 < argc) {
            std::string tok, all = std::string(argv[++i]) + ",";
            for (char ch : all) { if (ch == ',') { if (!tok.empty()) trackSeeds.push_back(std::strtoull(tok.c_str(), nullptr, 10)); tok.clear(); } else tok += ch; }
        }
        else if (!std::strcmp(argv[i], "--speed-rule") && i + 1 < argc) cfg.sim.speedRule = !std::strcmp(argv[++i], "v2") ? SpeedRule::V2 : SpeedRule::Legacy;
        else if (!std::strcmp(argv[i], "--threads") && i + 1 < argc) threads = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--replicas") && i + 1 < argc) cfg.gpuReplicas = std::max(1, std::atoi(argv[++i]));
    }
    if (!configPath.empty()) {  // o config da rodada manda, mas as opções explícitas da linha de comando valem se vierem DEPOIS (aqui: o config só preenche)
        EvoConfig fromRun;
        applyRunConfig(readRunConfig(configPath), fromRun);
        const double dur = cfg.evalDuration;
        cfg.body = fromRun.body; cfg.body.minFill = 0.0;  // genomas de arquivo: não aplicar o piso
        cfg.sim = fromRun.sim; cfg.trackSpec = fromRun.trackSpec; cfg.trackFlat = fromRun.trackFlat; cfg.seed = fromRun.seed;
        if (fromRun.world.terrain || fromRun.trackPerGen > 0) cfg.world.name = "track";
        cfg.world.wallFrictionScale = fromRun.world.wallFrictionScale;  // ausente no config = 1,0
        cfg.evalDuration = fromRun.evalDuration > 0 ? fromRun.evalDuration : dur;
        if (trackSpecName.empty()) trackSpecName = fromRun.trackPerGen > 0 ? (fromRun.trackFlat ? "flat" : "config") : "default";
    }
    if (trackSpecName == "calibrated") { cfg.trackSpec = calibratedTrackSpec(); cfg.trackFlat = false; }  // com --config de um TR0: avalia o braço plano NAS PISTAS COM OBSTÁCULOS
    else if (trackSpecName == "flat") { if (configPath.empty()) cfg.trackSpec = calibratedTrackSpec(); cfg.trackFlat = true; }
    else if (trackSpecName == "default") cfg.trackSpec = TrackSpec();
    // Espelho: a opção explícita manda; senão o do config da rodada; sem config, ligado (padrão do modo pista).
    if (mirrorOpt >= 0) cfg.trackSpec.mirror = mirrorOpt == 1;
    else if (configPath.empty() && (bank > 0 || !trackSeeds.empty())) cfg.trackSpec.mirror = true;
    if (wallScaleOpt >= 0.0) cfg.world.wallFrictionScale = wallScaleOpt;
    if (bank > 0) for (int j = 0; j < bank; ++j) trackSeeds.push_back(testTrackSeed(j));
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
    if (!trackSeeds.empty()) {  // MODO PISTAS: genoma × pista, CPU double e GPU float
        std::vector<std::shared_ptr<const Terrain>> tr;
        for (uint64_t sd : trackSeeds) tr.push_back(trackOf(cfg, sd));
        const size_t G = cpu.size(), T = tr.size(), n = G * T;
        std::vector<Individual> ec(n), eg(n);
        for (size_t k = 0; k < n; ++k) { ec[k].genome = cpu[k / T].genome; eg[k].genome = cpu[k / T].genome; }
        cfg.world.terrain = tr[0];  // só para a GPU saber que é terreno (limite de velocidade); cada criatura leva a sua pista
        if (threads < 1) threads = 1;
        std::atomic<size_t> next{0};
        std::vector<std::thread> pool;
        for (int t = 0; t < threads; ++t)
            pool.emplace_back([&]() {
                for (size_t k = next++; k < n; k = next++) {
                    EvoConfig c1 = cfg;
                    c1.world.terrain = tr[k % T];
                    Evolution::evaluateOne(ec[k], c1);
                }
            });
        for (auto& th : pool) th.join();
        std::string info;
        if (!gpu::available(&info)) { std::fprintf(stderr, "sem GPU\n"); return 1; }
        std::vector<Individual*> ptrs;
        std::vector<const Terrain*> per;
        for (size_t k = 0; k < n; ++k) { ptrs.push_back(&eg[k]); per.push_back(tr[k % T].get()); }
        if (!gpu::evaluateIndividualsOnTracks(ptrs, cfg, per)) { std::fprintf(stderr, "a GPU falhou\n"); return 1; }
        std::printf("genoma,pista,nota_cpu,nota_gpu,valido_cpu,valido_gpu,motivo_cpu,motivo_gpu,picos_cpu,picos_gpu,obst_cpu,obst_gpu,maxcomx_cpu,maxcomx_gpu,vmax_cpu,comjan_cpu,comjan_gpu\n");
        for (size_t k = 0; k < n; ++k) {
            const EvalResult& a = ec[k].metrics;
            const EvalResult& b = eg[k].metrics;
            std::printf("%zu,%llu,%.17g,%.17g,%d,%d,%s,%s,%d,%d,%d,%d,%.6f,%.6f,%.3f,%.4f,%.4f\n", k / T, static_cast<unsigned long long>(trackSeeds[k % T]),
                        ec[k].fitness, eg[k].fitness, ec[k].valid ? 1 : 0, eg[k].valid ? 1 : 0, ec[k].valid ? "ok" : ec[k].reason.c_str(),
                        eg[k].valid ? "ok" : eg[k].reason.c_str(), a.spikeFrames, b.spikeFrames, a.obstaclesPassed, b.obstaclesPassed,
                        a.valid ? a.maxComX : 0.0, b.valid ? b.maxComX : 0.0, a.maxSpeedSeen, a.maxComWindowSpeed, b.maxComWindowSpeed);
        }
        return 0;
    }
    if (mixedTest) {
        std::string info;
        if (!gpu::available(&info)) { std::fprintf(stderr, "sem GPU\n"); return 1; }
        std::vector<Terrain> tracks;
        for (uint64_t sd = 1; sd <= 4; ++sd) tracks.push_back(makeTrack(sd));
        std::vector<const Terrain*> per;
        for (size_t k = 0; k < gpu.size(); ++k) per.push_back(k % 5 == 4 ? nullptr : &tracks[k % 4]);
        std::vector<Individual*> ptrs;
        for (Individual& g : gpu) ptrs.push_back(&g);
        if (!gpu::evaluateIndividualsOnTracks(ptrs, cfg, per)) { std::fprintf(stderr, "a GPU falhou\n"); return 1; }
        int diff = 0;
        for (size_t k = 0; k < gpu.size(); ++k) {
            Individual solo = cpu[k];  // cópia limpa (ainda sem avaliação)
            EvoConfig c1 = cfg;
            c1.world = per[k] ? trackWorld(per[k]->seed) : worldByName("plains");
            std::vector<Individual*> one{&solo};
            if (!gpu::evaluateIndividuals(one, c1)) { std::fprintf(stderr, "a GPU falhou\n"); return 1; }
            const bool same = solo.fitness == gpu[k].fitness && solo.metrics.maxComX == gpu[k].metrics.maxComX &&
                              solo.metrics.obstaclesPassed == gpu[k].metrics.obstaclesPassed && solo.valid == gpu[k].valid;
            diff += !same;
            std::printf("%3zu | %-9s | lote %9.4f (maxComX %8.3f, obst. %2d) | sozinha %9.4f | %s\n", k,
                        per[k] ? ("pista " + std::to_string(per[k]->seed)).c_str() : "plano", gpu[k].fitness,
                        gpu[k].metrics.maxComX, gpu[k].metrics.obstaclesPassed, solo.fitness, same ? "igual" : "DIFERE");
        }
        std::printf(diff ? "FALHOU: %d criaturas diferem entre o lote misto e a avaliação isolada.\n"
                         : "OK: lote misto == avaliações isoladas (%d diferenças).\n", diff);
        return diff ? 1 : 0;
    }
    if (gpuOnly) {
        std::string info;
        if (!gpu::available(&info)) { std::fprintf(stderr, "sem GPU\n"); return 1; }
        std::vector<Individual*> ptrs;
        for (Individual& g : gpu) ptrs.push_back(&g);
        if (!gpu::evaluateIndividuals(ptrs, cfg)) { std::fprintf(stderr, "a GPU falhou\n"); return 1; }
        std::printf("indice,nota,pes,no_ar,retidao,caminho,valido%s\n", cfg.world.terrain ? ",maxcomx,obstaculos" : "");
        for (size_t i = 0; i < gpu.size(); ++i) {
            const EvalResult& b = gpu[i].metrics;
            std::printf("%zu,%.4f,%.3f,%.3f,%.3f,%.3f,%d", i, gpu[i].fitness, b.feet, b.airborne, b.straightness,
                        b.pathLength, gpu[i].valid ? 1 : 0);
            if (cfg.world.terrain) std::printf(",%.3f,%d", b.valid ? b.maxComX : 0.0, b.obstaclesPassed);
            if (!gpu[i].valid) std::printf(",%s", gpu[i].reason.c_str());
            std::printf("\n");
        }
        return 0;
    }
    if (!csv) std::printf("%zu genomas. Avaliando na CPU (threads em paralelo)...\n", cpu.size());
    {
        // Fila simples: cada thread pega o próximo genoma livre (contador atômico).
        // Limitar ao nº de núcleos evita dezenas de threads disputando a CPU.
        if (threads < 1) threads = 1;
        std::atomic<size_t> next{0};
        std::vector<std::thread> pool;
        for (int t = 0; t < threads; ++t)
            pool.emplace_back([&]() {
                for (size_t i = next++; i < cpu.size(); i = next++) Evolution::evaluateOne(cpu[i], cfg);
            });
        for (auto& t : pool) t.join();
    }
    std::string info;
    if (!gpu::available(&info)) { std::fprintf(stderr, "sem GPU\n"); return 1; }
    std::vector<Individual*> ptrs;
    for (Individual& g : gpu) ptrs.push_back(&g);
    if (!gpu::evaluateIndividuals(ptrs, cfg)) { std::fprintf(stderr, "a GPU falhou\n"); return 1; }
    if (csv) {
        std::printf("indice,nota_cpu,nota_gpu,valido_cpu,valido_gpu,pes_cpu,retidao_cpu,no_ar_cpu\n");
        for (size_t i = 0; i < cpu.size(); ++i) {
            const EvalResult& a = cpu[i].metrics;
            std::printf("%zu,%.4f,%.4f,%d,%d,%.3f,%.3f,%.3f\n", i, cpu[i].fitness, gpu[i].fitness, cpu[i].valid ? 1 : 0,
                        gpu[i].valid ? 1 : 0, a.feet, a.straightness, a.airborne);
        }
        return 0;
    }
    std::printf("%3s | %16s | %13s | %13s | %13s%s\n", "#", "nota CPU / GPU", "pés", "no ar", "retidão",
                cfg.world.terrain ? " | maxComX CPU / GPU | obstáculos CPU / GPU" : "");
    double errFit = 0;
    for (size_t i = 0; i < cpu.size(); ++i) {
        const EvalResult& a = cpu[i].metrics;
        const EvalResult& b = gpu[i].metrics;
        std::printf("%3zu | %6.3f / %6.3f | %5.2f / %5.2f | %5.2f / %5.2f | %5.2f / %5.2f%s\n", i, cpu[i].fitness,
                    gpu[i].fitness, a.feet, b.feet, a.airborne, b.airborne, a.straightness, b.straightness,
                    cpu[i].valid != gpu[i].valid
                        ? ("  <-- validade diferente (CPU: " + (cpu[i].valid ? std::string("ok") : cpu[i].reason) + "; GPU: " +
                           (gpu[i].valid ? std::string("ok") : gpu[i].reason) + ")").c_str()
                        : "");
        if (cfg.world.terrain)
            std::printf("      maxComX %7.3f / %7.3f | obstáculos %d / %d | velocidade máx. vista na CPU %.2f m/s\n", a.maxComX,
                        b.maxComX, a.obstaclesPassed, b.obstaclesPassed, a.maxSpeedSeen);
        if (cpu[i].fitness > 1e-6) errFit += std::fabs(gpu[i].fitness - cpu[i].fitness) / cpu[i].fitness;
    }
    std::printf("erro relativo médio da nota: %.2f%%\n", 100.0 * errFit / std::max<size_t>(1, cpu.size()));
    return 0;
}

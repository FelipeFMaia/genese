// =============================================================================
// gpu_eval.cu — Avaliação de criaturas na GPU (ver gpu_eval.hpp)
// -----------------------------------------------------------------------------
// Fluxo de evaluateImpl: (1) na CPU, expressa o corpo de cada indivíduo e separa os inviáveis
// (resolvidos sem simular); (2) em lotes de até 256 criaturas, simulateChunk exporta a topologia
// de cada uma, monta o DeviceBatch, lança o kernel stepFrameGatherKernel quadro a quadro
// (e o kernel do cérebro, se houver) e lê de volta posições, flags e métricas; (3) converte
// tudo em EvalResult com as MESMAS regras de evaluate.cpp. Se qualquer chamada CUDA falhar, a
// função devolve false sem marcar ninguém como avaliado e a evolução usa a CPU; a GPU nunca
// simula em silêncio algo diferente da CPU (cérebros de formatos diferentes no lote, por
// exemplo, são recusados). Em float: a nota difere da CPU em ~1% (ver gpu_eval.hpp).
// =============================================================================
#include <stdexcept>

// Erros CUDA viram EXCEÇÃO (e não "fechar o programa", como no protótipo): assim a
// evolução pode cair para a CPU sem perder a rodada. Definido antes do cabeçalho.
#define CUDA_OK(call)                                                                       \
    do {                                                                                    \
        cudaError_t e_ = (call);                                                            \
        if (e_ != cudaSuccess) throw std::runtime_error(std::string("CUDA: ") + cudaGetErrorString(e_)); \
    } while (0)

#include "gpu_eval.hpp"

#include <cmath>
#include <cstdio>

#include "genome/cppn.hpp"
#include "physics_gpu.cuh"
#include "brain_gpu.cuh"

namespace genese::gpu {

using genese_gpu::Common;
using genese_gpu::DeviceBatch;

// true se há GPU CUDA utilizável. Liga a espera BLOQUEANTE (a thread da CPU dorme enquanto a GPU trabalha) e
// devolve o nome da placa em `info`. Ver o contrato em gpu_eval.hpp.
bool available(std::string* info) {
    // Espera BLOQUEANTE: enquanto a GPU trabalha, a thread da CPU dorme em vez de girar
    // num laço (medido: sem isto, a espera ocupava um núcleo inteiro à toa). Precisa
    // vir antes de qualquer outra chamada que crie o contexto CUDA.
    cudaSetDeviceFlags(cudaDeviceScheduleBlockingSync);
    int n = 0;
    if (cudaGetDeviceCount(&n) != cudaSuccess || n == 0) return false;
    cudaDeviceProp p{};
    if (cudaGetDeviceProperties(&p, 0) != cudaSuccess) return false;
    if (info) {
        char buf[400];
        std::snprintf(buf, sizeof buf, "%s (%d SMs, %.1f GB)", p.name, p.multiProcessorCount, p.totalGlobalMem / 1e9);
        *info = buf;
    }
    return true;
}

namespace {

constexpr int kThreads = 256;       ///< threads por bloco (uma criatura por bloco)
constexpr size_t kMaxBatch = 256;   ///< criaturas por lote na GPU (memória e duração de cada chamada)
constexpr int kVolumeCheckEvery = 6;  ///< como em evaluate.cpp
constexpr double kGpuSpeedMargin = 0.85;  ///< limite de velocidade na GPU = 85% do da CPU (ver simulateChunk)

/// Simula um lote (já com corpos viáveis) e preenche os resultados.
/// `terrains[k]` é o terreno do indivíduo k (nullptr = chão plano y = 0).
void simulateChunk(const std::vector<Individual*>& inds, const std::vector<VoxelGrid>& grids, const EvoConfig& cfg,
                   const std::vector<const Terrain*>& terrains) {
    static bool tableUploaded = false;
    if (!tableUploaded) {
        genese_gpu::uploadPairTable(cfg.sim.voxelSize);
        tableUploaded = true;
    }
    // Réplicas (cfg.gpuReplicas): a criatura c = k·R + r é a r-ésima réplica do indivíduo k. Com R = 1
    // (padrão) c = k e nada muda em relação ao caminho de sempre.
    const size_t R = static_cast<size_t>(std::max(1, cfg.gpuReplicas));
    const size_t N = inds.size() * R;  // criaturas simuladas
    std::vector<SoftBody::Topology> tops;
    std::vector<OpenLoopController> ctrls;
    std::vector<const Terrain*> terrainsC;  // terreno de cada criatura simulada
    std::vector<const Genome*> genomesC;    // genoma de cada criatura simulada (o cérebro, se tiver, vai na GPU)
    tops.reserve(N);
    for (size_t k = 0; k < inds.size(); ++k)
        for (size_t r = 0; r < R; ++r) {
            ctrls.push_back(controllerOfGenome(inds[k]->genome, cfg.sim));  // o cérebro (se houver) é tratado por DeviceBrain, abaixo
            if (r > 0) {  // réplica perturbada: +, −, +, −... × ceil(r/2) × delta, na frequência do ritmo
                const double mag = static_cast<double>((r + 1) / 2) * cfg.gpuReplicaDelta;
                ctrls.back().frequency *= 1.0 + ((r % 2 == 1) ? mag : -mag);
            }
            tops.push_back(SoftBody(grids[k], cfg.sim, ctrls.back()).exportTopology());
            terrainsC.push_back(terrains[k]);
            genomesC.push_back(&inds[k]->genome);
        }
    DeviceBatch<float> db;
    db.build(tops, ctrls);
    db.uploadTerrains(terrainsC);  // um perfil por criatura (nenhum = chão plano, caminho antigo)
    // CÉREBRO (controle de nível 2): um kernel separado, em double, lançado no início de cada período (gpu/brain_gpu.cuh). Sem nenhum
    // bicho com cérebro no lote, nada disto existe e o caminho é o de sempre.
    genese_gpu::DeviceBrain brain;
    brain.build(db, tops, genomesC);
    if (brain.any && genese_gpu::brainSharedBytes(brain.spec) > 47 * 1024) throw std::runtime_error("cérebro grande demais para a memória compartilhada");
    db.b.recenter = 1;
    Common P = genese_gpu::commonFrom(cfg.sim, cfg.world, ctrls[0]);
    // Margem de segurança: a GPU (float) é 15% MAIS rigorosa que a CPU (double) no
    // detector de velocidade. Motivo (DIARIO, 6/11): um campeão "chicoteava" com picos
    // de 13 a 26 m/s; na CPU passou de 25 m/s e foi desclassificado, na GPU ficou logo
    // abaixo e venceu. Com a margem, quem passa na GPU passa com folga na CPU.
    // EXCEÇÃO nas pistas com obstáculos (12/11): as batidas em parede dão picos de 17 a
    // 24 m/s mesmo na CPU, e a margem de 85% desclassificava ~20% dos bichos válidos —
    // justamente os que enfrentam os obstáculos (medido pelo Coder: 41 × 51 válidos de
    // 52; com margem 1,0, as discordâncias ficam simétricas, 5 × 4). Na pista, a GPU usa
    // o mesmo limite da CPU; quem passar aqui e falhar lá é pego na confirmação na CPU
    // (experiments/confirmar_cpu.py), obrigatória no fim de toda rodada.
    // Regra do detector (SimParams::speedRule). V2: sem a margem de 85% (o teto de explosão, 100 m/s, fica longe
    // do regime normal de 15 a 19 m/s, então a discordância float × double perto do limite é rara) e com o
    // detector do centro de massa. Legacy: como sempre (margem de 85% fora de pista).
    const bool speedV2 = cfg.sim.speedRule == SpeedRule::V2;
    P.maxSpeed = speedV2 ? cfg.sim.explosionSpeed : cfg.sim.maxSpeed * (cfg.world.terrain ? 1.0 : kGpuSpeedMargin);
    P.speedV2 = speedV2 ? 1 : 0;
    P.spikeSpeed2 = cfg.sim.maxSpeed * cfg.sim.maxSpeed;
    const int winFrames = std::max(1, static_cast<int>(std::lround(cfg.sim.comWindow / cfg.sim.frameDt)));
    P.winSeconds = winFrames * cfg.sim.frameDt;
    P.comMaxSpeed = cfg.sim.comMaxSpeed;
    P.minVolumeRatio = cfg.sim.minVolumeRatio;

    const int totalFrames = static_cast<int>(std::lround(cfg.evalDuration / cfg.sim.frameDt));
    const int settleFrames = static_cast<int>(std::lround(cfg.sim.settleTime / cfg.sim.frameDt));
    // Memória compartilhada: 2 cópias das posições + cantos dos voxels (os rótulos dos
    // pés reaproveitam a 2ª cópia). Grade 10³ cheia: 2·1331·12 + 1000·16 ≈ 47,9 KB < 48 KB.
    const size_t shm = 2 * db.maxPoints * sizeof(genese_gpu::V3<float>) + db.maxVoxels * 8 * sizeof(unsigned short);
    if (shm > 48 * 1024) throw std::runtime_error("criatura grande demais para a memória compartilhada");

    // Evento com espera BLOQUEANTE (a thread dorme até a GPU chegar nele).
    cudaEvent_t ev;
    CUDA_OK(cudaEventCreateWithFlags(&ev, cudaEventBlockingSync | cudaEventDisableTiming));
    std::vector<Vec3> comStart(N);
    for (int f = 1; f <= totalFrames; ++f) {
        P.checkVolume = (f % kVolumeCheckEvery == 0) ? 1 : 0;
        P.measureCom = f >= settleFrames ? 1 : 0;
        P.startPath = f == settleFrames ? 1 : 0;
        P.windowEnd = (f > settleFrames && (f - settleFrames) % winFrames == 0) ? 1 : 0;
        P.doFeet = (f > settleFrames && (f - settleFrames) % 2 == 0) ? 1 : 0;
        brain.frameParams(P, f, cfg.sim.substeps);
        if (brain.decidesAt(f)) brain.decide(db);  // o cérebro decide ANTES do quadro, na mesma fila da física
        genese_gpu::stepFrameGatherKernel<float><<<db.b.n, kThreads, shm>>>(db.b, P);
        CUDA_OK(cudaGetLastError());
        // Fila curta: a cada 32 quadros, esperamos a GPU (dormindo, ver available()).
        // Com a fila cheia (>1000 lançamentos), a CPU ficava ocupada só tentando enfileirar.
        if (f % 32 == 0) {
            CUDA_OK(cudaEventRecord(ev));
            CUDA_OK(cudaEventSynchronize(ev));
        }
        if (f == settleFrames) {
            const std::vector<Vec3> pos = db.positions();  // sincroniza
            for (size_t k = 0; k < N; ++k)
                comStart[k] = genese_gpu::com(pos.data() + db.pOff[k], db.mass[k], db.totalMass[k]);
        }
    }
    CUDA_OK(cudaEventRecord(ev));
    CUDA_OK(cudaEventSynchronize(ev));
    cudaEventDestroy(ev);
    const std::vector<Vec3> pos = db.positions();
    std::vector<unsigned int> flags(N);
    CUDA_OK(cudaMemcpy(flags.data(), db.b.flags, flags.size() * sizeof(unsigned int), cudaMemcpyDeviceToHost));
    std::vector<double> pathLen(N), feetSum(N), maxComX(N), minComX(N), maxWinSpeed(N);
    std::vector<int> spikeF(N);
    std::vector<int> airF(N), measF(N);
    CUDA_OK(cudaMemcpy(pathLen.data(), db.b.pathLen, pathLen.size() * sizeof(double), cudaMemcpyDeviceToHost));
    CUDA_OK(cudaMemcpy(maxComX.data(), db.b.maxComX, maxComX.size() * sizeof(double), cudaMemcpyDeviceToHost));
    CUDA_OK(cudaMemcpy(minComX.data(), db.b.minComX, minComX.size() * sizeof(double), cudaMemcpyDeviceToHost));
    CUDA_OK(cudaMemcpy(maxWinSpeed.data(), db.b.maxWinSpeed, maxWinSpeed.size() * sizeof(double), cudaMemcpyDeviceToHost));
    CUDA_OK(cudaMemcpy(spikeF.data(), db.b.spikeFrames, spikeF.size() * sizeof(int), cudaMemcpyDeviceToHost));
    CUDA_OK(cudaMemcpy(feetSum.data(), db.b.feetSum, feetSum.size() * sizeof(double), cudaMemcpyDeviceToHost));
    CUDA_OK(cudaMemcpy(airF.data(), db.b.airFrames, airF.size() * sizeof(int), cudaMemcpyDeviceToHost));
    CUDA_OK(cudaMemcpy(measF.data(), db.b.measFrames, measF.size() * sizeof(int), cudaMemcpyDeviceToHost));

    // Resultado de UMA criatura simulada (c = índice no lote), com as mesmas regras de sempre.
    auto resultOf = [&](size_t c, const Terrain* terrain) {
        EvalResult r;
        r.frames = totalFrames;
        r.comStart = comStart[c];
        r.comEnd = genese_gpu::com(pos.data() + db.pOff[c], db.mass[c], db.totalMass[c]);
        // Mesma prioridade de motivos da CPU (NaN, depois velocidade, depois volume).
        if (flags[c] & 4u) { r.valid = false; r.reason = "NaN/inf na simulação"; }
        else if (flags[c] & 1u) { r.valid = false; r.reason = speedV2 ? "explosão numérica" : "velocidade impossível"; }
        else if (flags[c] & 2u) { r.valid = false; r.reason = "voxel invertido"; }
        else if (flags[c] & 8u) { r.valid = false; r.reason = "ganho de distância impossível"; }
        r.spikeFrames = spikeF[c];
        r.maxComWindowSpeed = maxWinSpeed[c];
        if (r.valid) {
            const double dx = r.comEnd.x - r.comStart.x, dz = r.comEnd.z - r.comStart.z;
            r.distanceX = dx;
            r.fitness = std::sqrt(dx * dx + dz * dz);
            r.maxComX = maxComX[c];
            r.minComX = minComX[c];
            if (terrain && terrain->mirrored) {
                // Pista ESPELHADA: a mesma regra de Evaluation::finish (nota = |dx|; ficha do lado do deslocamento líquido).
                r.fitness = std::fabs(dx);
                if (dx >= 0.0) {
                    for (const Obstacle& o : terrain->obstacles)
                        if (o.xStart >= 0.0 && o.xEnd < r.maxComX) ++r.obstaclesPassed;
                } else {
                    for (const Obstacle& o : terrain->obstacles)
                        if (o.xEnd <= 0.0 && o.xStart > r.minComX) ++r.obstaclesPassed;
                    r.maxComX = -r.minComX;
                }
            } else if (terrain) {
                // Pista com obstáculos (como Evaluation::finish): a direção é fixa (+x), a nota é
                // o avanço em x (recuar vale 0) e a ficha conta os obstáculos cujo fim o centro
                // de massa ultrapassou em algum momento.
                r.fitness = dx > 0.0 ? dx : 0.0;
                for (const Obstacle& o : terrain->obstacles)
                    if (o.xEnd < r.maxComX) ++r.obstaclesPassed;
            }
            const double measured = cfg.evalDuration - cfg.sim.settleTime;
            r.speed = measured > 0 ? r.fitness / measured : 0.0;
            r.pathLength = pathLen[c];
            r.straightness = r.pathLength > 1e-9 ? r.fitness / r.pathLength : 0.0;
            r.feet = measF[c] ? feetSum[c] / measF[c] : 0.0;
            r.airborne = measF[c] ? static_cast<double>(airF[c]) / measF[c] : 0.0;
        }
        return r;
    };
    for (size_t k = 0; k < inds.size(); ++k) {
        Individual& ind = *inds[k];
        EvalResult r = resultOf(k * R, terrains[k]);  // réplica 0 = a avaliação exata (ficha de métricas)
        if (R > 1 && r.valid) {
            // Nota = MÉDIA das R distâncias (réplica inválida conta 0). A ficha continua a da réplica 0.
            double sum = r.fitness;
            for (size_t q = 1; q < R; ++q) {
                const EvalResult rq = resultOf(k * R + q, terrains[k]);
                sum += rq.valid ? rq.fitness : 0.0;
            }
            r.fitness = sum / static_cast<double>(R);
        }
        ind.valid = r.valid;
        ind.reason = r.reason;
        ind.fitness = r.valid ? r.fitness : 0.0;
        ind.metrics = r;
        ind.evaluated = true;
    }
}

}  // namespace

namespace {
/// Implementação comum: `terrains` == nullptr → todos no terreno de cfg.world.
bool evaluateImpl(std::vector<Individual*>& todo, const EvoConfig& cfg, const std::vector<const Terrain*>* terrains) {
    if (terrains && terrains->size() != todo.size()) {
        std::fprintf(stderr, "[gpu] o vetor de terrenos tem tamanho diferente do de indivíduos: usando a CPU\n");
        return false;
    }
    // 1) Corpo e pré-requisitos na CPU (exatamente como Evolution::evaluateOne).
    std::vector<Individual*> sim;
    std::vector<VoxelGrid> grids;
    std::vector<const Terrain*> simTerrain;  // terreno de cada indivíduo de `sim`
    std::vector<Individual*> simple;  // inviáveis: resolvidos sem simular
    for (size_t ti = 0; ti < todo.size(); ++ti) {
        Individual* ind = todo[ti];
        VoxelGrid g = expressBody(ind->genome, cfg.body);
        ind->voxels = g.countFilled();
        ind->muscles = g.count(Material::Muscle);
        ind->rigid = g.count(Material::Rigid);
        ind->symmetry = g.bilateralSymmetry();
        if (ind->voxels == 0 || ind->muscles == 0) {
            simple.push_back(ind);
            continue;
        }
        sim.push_back(ind);
        simTerrain.push_back(terrains ? (*terrains)[ti] : cfg.world.terrain.get());
        grids.push_back(std::move(g));
    }
    // 2) Simulação na GPU, em lotes. Qualquer falha → false (quem chamou usa a CPU).
    try {
        for (size_t i = 0; i < sim.size();) {
            // kMaxBatch conta CRIATURAS SIMULADAS (indivíduos × réplicas).
            const size_t per = std::max<size_t>(1, kMaxBatch / static_cast<size_t>(std::max(1, cfg.gpuReplicas)));
            const size_t j = std::min(sim.size(), i + per);
            simulateChunk(std::vector<Individual*>(sim.begin() + i, sim.begin() + j),
                          std::vector<VoxelGrid>(grids.begin() + i, grids.begin() + j), cfg,
                          std::vector<const Terrain*>(simTerrain.begin() + i, simTerrain.begin() + j));
            i = j;
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "[GPU] falhou (%s); avaliando este lote na CPU.\n", e.what());
        for (Individual* ind : sim) ind->evaluated = false;
        cudaDeviceReset();  // tenta deixar a GPU utilizável para os próximos lotes
        return false;
    }
    for (Individual* ind : simple) {
        ind->evaluated = true;
        ind->valid = false;
        ind->fitness = 0.0;
        ind->reason = ind->voxels == 0 ? "corpo inviável" : "sem músculo";
    }
    return true;
}
}  // namespace

// Avaliação em lote com o terreno único da configuração (chão plano ou a pista de cfg.world).
bool evaluateIndividuals(std::vector<Individual*>& todo, const EvoConfig& cfg) {
    return evaluateImpl(todo, cfg, nullptr);
}

// Avaliação em lote com UM terreno por indivíduo (uma pista sorteada por geração no modo terreno cego).
bool evaluateIndividualsOnTracks(std::vector<Individual*>& todo, const EvoConfig& cfg,
                                 const std::vector<const Terrain*>& terrains) {
    return evaluateImpl(todo, cfg, &terrains);
}

}  // namespace genese::gpu

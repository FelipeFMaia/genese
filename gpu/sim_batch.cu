// =============================================================================
// sim_batch.cu — PROTÓTIPO: a física do corpo mole na GPU, muitas criaturas de uma vez
// -----------------------------------------------------------------------------
// Por que: com o osso de verdade (40 sub-passos × 2 iterações), uma avaliação de
// 20 s em 10³ custa ~24 s de CPU. Uma noite dá ~5 mil avaliações; a literatura
// (Cheney 2013) usa 30 mil por rodada. A GPU pode simular dezenas de criaturas
// em paralelo.
//
// Como: a MESMA física de core/physics/soft_body.cpp, reescrita como kernel CUDA.
//   • um BLOCO de threads por criatura; as threads dividem os pontos, as molas e
//     os voxels da criatura;
//   • uma chamada do kernel por QUADRO (40 sub-passos). Chamadas curtas evitam o
//     "cão de guarda" do Windows/WSL, que reinicia o driver se a GPU travar > ~2 s;
//   • a estrutura (molas, listas CSR, fatores do Jacobi) vem pronta da CPU, via
//     SoftBody::exportTopology(), então as restrições são IDÊNTICAS, na mesma ordem;
//   • tudo é templateado no tipo real T:
//       - double: para VALIDAR. Compilado com --fmad=false (sem FMA), cada conta é
//         feita na mesma ordem da CPU, e o resultado tem de bater BIT A BIT;
//       - float: para VELOCIDADE (a GTX 1050 faz double 32× mais devagar). Aqui o
//         resultado diverge um pouco, e medimos quanto isso muda a distância andada.
//
// Ordem de soma (a chave do bit a bit): a CPU soma, para cada ponto, as forças das
// molas em ordem crescente de índice e depois as de volume em ordem crescente de
// voxel. Aqui cada ponto faz a MESMA soma, a partir de buffers por mola e por voxel
// (as "duas passagens" do soft_body.cpp). Nada de atomicAdd (a ordem seria aleatória).
//
// Fora do escopo do protótipo: métricas de comportamento (pés, rotação...),
// detectores de trapaça e trabalho muscular. Só posições → distância andada.
//
// Compilar: ver gpu/build.sh.  Rodar: ./build-gpu/genese-gpu-proto [--batch 64]
// =============================================================================
#include <cuda_runtime.h>

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <fstream>

#include "body/voxel_grid.hpp"
#include "evo/neat.hpp"
#include "evo/run_config.hpp"
#include "genome/cppn.hpp"
#include "control/open_loop.hpp"
#include "math/rng.hpp"
#include "physics/params.hpp"
#include "physics/soft_body.hpp"

#include "physics_gpu.cuh"
#include "brain_gpu.cuh"
#include "eval/creature.hpp"

using namespace genese;
using namespace genese_gpu;

// -----------------------------------------------------------------------------
// Utilitários de teste
// -----------------------------------------------------------------------------
/// Corpo aleatório 10³ (como no genese-bench): ~55% cheio, mole/rígido/músculo, fases aleatórias.
static VoxelGrid randomBody(uint64_t seed, int n = 10) {
    Rng rng(seed);
    VoxelGrid g(n, n, n);
    for (int z = 0; z < n; ++z)
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x) {
                if (!rng.chance(0.55)) continue;
                const double u = rng.uniform(0.0, 1.0);
                const Material m = u < 0.4 ? Material::Muscle : (u < 0.8 ? Material::Soft : Material::Rigid);
                g.set(x, y, z, m, rng.uniform(-3.0, 3.0));
            }
    g.keepLargestComponent();
    g.dropToFloor();
    return g;
}

/// Hash FNV-1a dos bits das posições (igual em CPU e GPU só se forem idênticas bit a bit).
static uint64_t hashPositions(const Vec3* p, size_t n) {
    uint64_t h = 1469598103934665603ULL;
    const unsigned char* c = reinterpret_cast<const unsigned char*>(p);
    for (size_t i = 0; i < n * sizeof(Vec3); ++i) { h ^= c[i]; h *= 1099511628211ULL; }
    return h;
}



/// Roda `frames` quadros na GPU; devolve as distâncias (centro de massa entre o quadro
/// de assentamento e o último, como em evaluate.cpp) e o tempo de GPU em segundos.
template <typename T>
static double runGpu(DeviceBatch<T>& db, const Common& P0, int frames, int settleFrames, int threads,
                     std::vector<double>* dist, std::vector<Vec3>* finalPos, int mode = 0, DeviceBrain* brain = nullptr,
                     int substeps = 40) {
    // mode: 0 = por mola (bit a bit com a CPU em double), 1 = por voxel, 2 = cada ponto calcula a sua força
    std::vector<Vec3> comStart(db.b.n);
    cudaEvent_t e0, e1;
    CUDA_OK(cudaEventCreate(&e0));
    CUDA_OK(cudaEventCreate(&e1));
    double gpuSeconds = 0.0;
    int fcount = 0;  // quadros já lançados (1-based no início de cada quadro): o cérebro decide a cada `period` quadros
    auto runFrames = [&](int k) {
        CUDA_OK(cudaEventRecord(e0));
        const size_t shm = db.maxPoints * sizeof(V3<T>);
        const size_t shmGather = 2 * db.maxPoints * sizeof(V3<T>) + db.maxVoxels * 8 * sizeof(unsigned short);
        for (int f = 0; f < k; ++f) {
            ++fcount;
            Common P = P0;
            if (brain) {  // CÉREBRO: o kernel separado, ANTES do quadro, na mesma fila da física
                brain->frameParams(P, fcount, substeps);
                if (brain->decidesAt(fcount)) brain->decide(db);
            }
            if (mode == 2) stepFrameGatherKernel<T><<<db.b.n, threads, shmGather>>>(db.b, P);
            else if (mode == 1) stepFrameElementKernel<T><<<db.b.n, threads, shm>>>(db.b, P);
            else stepFrameKernel<T><<<db.b.n, threads, shm>>>(db.b, P);
        }
        CUDA_OK(cudaEventRecord(e1));
        CUDA_OK(cudaEventSynchronize(e1));
        CUDA_OK(cudaGetLastError());
        float ms = 0;
        CUDA_OK(cudaEventElapsedTime(&ms, e0, e1));
        gpuSeconds += ms / 1000.0;
    };
    runFrames(settleFrames);
    std::vector<Vec3> p = db.positions();
    for (int c = 0; c < db.b.n; ++c) comStart[c] = com(p.data() + db.pOff[c], db.mass[c], db.totalMass[c]);
    runFrames(frames - settleFrames);
    p = db.positions();
    if (dist) {
        dist->resize(db.b.n);
        for (int c = 0; c < db.b.n; ++c) {
            const Vec3 e = com(p.data() + db.pOff[c], db.mass[c], db.totalMass[c]);
            (*dist)[c] = std::sqrt((e.x - comStart[c].x) * (e.x - comStart[c].x) + (e.z - comStart[c].z) * (e.z - comStart[c].z));
        }
    }
    if (finalPos) *finalPos = p;
    return gpuSeconds;
}

// Ponto de entrada do protótipo/validação: simula lotes de criaturas na CPU e na GPU (double e float), compara as
// posições e a distância andada, mede o tempo e imprime o resultado; as opções estão no cabeçalho do arquivo.
int main(int argc, char** argv) {
    int batch = 64, threads = 256;
    double seconds = 20.0;
    bool skipDouble = false;
    std::string genomesFile;  // --genomes arquivo.jsonl: criaturas EVOLUÍDAS (campo "genome") em vez de aleatórias
    uint64_t trackSeed = 0;   // --track-seed N: chão = pista com obstáculos gerada pela semente N (0 = planície)
    bool cppnBodies = false;  // --cppn: corpos de CPPNs aleatórias viáveis (como a geração 0 da evolução)
    double wallScale = -1.0;  // --wall-friction-scale F (< 0 = não dado): WorldParams::wallFrictionScale na CPU e na GPU
    bool muteTest = false;    // --mute-test: T3 na GPU (cérebro MUDO = cego, bit a bit, em double e em float); os genomas do --genomes precisam ter cérebro mudo
    bool releaseControl = false;  // --release-control: com --release-test, SÓ muda a máscara e NÃO zera as colunas (controle negativo: tem de DIFERIR)
    std::string releaseTest;  // --release-test de:para (evolução incremental): transição de etapa neutra na GPU (ver abaixo)
    bool brainMath = false;   // --brain-math: confere bsin/bexp/btanh (brain_math.hpp) na GPU contra det:: no hospedeiro e sai
    std::string configPath;   // --config runs/X/config.txt: o TrackSpec (e se é plano) da rodada, para o --track-seed
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--batch") && i + 1 < argc) batch = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--threads") && i + 1 < argc) threads = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--seconds") && i + 1 < argc) seconds = std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "--no-double")) skipDouble = true;
        else if (!std::strcmp(argv[i], "--genomes") && i + 1 < argc) genomesFile = argv[++i];
        else if (!std::strcmp(argv[i], "--cppn")) cppnBodies = true;
        else if (!std::strcmp(argv[i], "--brain-math")) brainMath = true;
        else if (!std::strcmp(argv[i], "--mute-test")) muteTest = true;
        else if (!std::strcmp(argv[i], "--release-test") && i + 1 < argc) releaseTest = argv[++i];
        else if (!std::strcmp(argv[i], "--release-control")) releaseControl = true;
        else if (!std::strcmp(argv[i], "--track-seed") && i + 1 < argc) trackSeed = std::strtoull(argv[++i], nullptr, 10);
        else if (!std::strcmp(argv[i], "--config") && i + 1 < argc) configPath = argv[++i];
        else if (!std::strcmp(argv[i], "--wall-friction-scale") && i + 1 < argc) wallScale = std::atof(argv[++i]);  // atrito de parede (padrão: o do config ou 1,0)
    }
    if (brainMath) {
        // T1 na GPU: as cópias de det::sin/exp/tanh do cérebro, rodando em dispositivo (--fmad=false), dão os MESMOS bits que det:: no hospedeiro.
        std::vector<double> in;
        Rng r(2024, 5);
        for (int i = 0; i < 1000000; ++i) in.push_back(r.uniform(-30.0, 30.0));
        for (int i = 0; i < 100000; ++i) in.push_back(r.uniform(-800.0, 800.0));
        for (double x : {0.0, -0.0, 1e-300, -1e-300, 20.0, -20.0, 20.000000001, -20.000000001, 709.0, -709.0, 709.7, -745.0, -746.0, 1e-18, 0.5, -0.5,
                         1.0, -1.0, 700.0, 1e5, -1e5, 3.0e8, -3.0e8})
            in.push_back(x);
        const int n = static_cast<int>(in.size());
        double *dIn, *dS, *dE, *dT;
        CUDA_OK(cudaMalloc(&dIn, n * sizeof(double))); CUDA_OK(cudaMalloc(&dS, n * sizeof(double)));
        CUDA_OK(cudaMalloc(&dE, n * sizeof(double))); CUDA_OK(cudaMalloc(&dT, n * sizeof(double)));
        CUDA_OK(cudaMemcpy(dIn, in.data(), n * sizeof(double), cudaMemcpyHostToDevice));
        brainMathKernel<<<(n + 255) / 256, 256>>>(dIn, dS, dE, dT, n);
        CUDA_OK(cudaGetLastError());
        std::vector<double> hs(n), he(n), ht(n);
        CUDA_OK(cudaMemcpy(hs.data(), dS, n * sizeof(double), cudaMemcpyDeviceToHost));
        CUDA_OK(cudaMemcpy(he.data(), dE, n * sizeof(double), cudaMemcpyDeviceToHost));
        CUDA_OK(cudaMemcpy(ht.data(), dT, n * sizeof(double), cudaMemcpyDeviceToHost));
        long dS_ = 0, dE_ = 0, dT_ = 0;
        auto same = [](double a, double b) { return std::memcmp(&a, &b, sizeof a) == 0; };
        for (int i = 0; i < n; ++i) {
            dS_ += !same(hs[i], det::sin(in[i]));
            dE_ += !same(he[i], det::exp(in[i]));
            dT_ += !same(ht[i], det::tanh(in[i]));
        }
        std::printf("brain-math na GPU: %d entradas; diferenças bit a bit contra det:: -> sin %ld, exp %ld, tanh %ld\n", n, dS_, dE_, dT_);
        std::printf(dS_ + dE_ + dT_ == 0 ? "IDÊNTICO bit a bit\n" : "DIFERE\n");
        return dS_ + dE_ + dT_ == 0 ? 0 : 1;
    }
    cudaDeviceProp prop{};
    CUDA_OK(cudaGetDeviceProperties(&prop, 0));
    std::printf("GPU: %s, %d SMs, %.1f GB\n", prop.name, prop.multiProcessorCount, prop.totalGlobalMem / 1e9);

    const SimParams sp;  // a física padrão atual (40 sub-passos × 2 iterações, ω = 1,0)
    WorldParams w = trackSeed ? trackWorld(trackSeed) : worldByName("plains");
    // O config.txt da rodada (se dado) dita o CORPO (piso de tamanho `minFill`, grade, queda radial: sem isso um corpo de 14% da
    // grade, válido numa rodada com --min-fill 0,10, sairia VAZIO daqui com o piso padrão de 25% e o teste não avaliaria nada)
    // e a pista (TrackSpec calibrado, plano no TR0...).
    EvoConfig fromRun;
    if (!configPath.empty()) applyRunConfig(readRunConfig(configPath), fromRun);
    if (trackSeed && !configPath.empty()) w.terrain = trackOf(fromRun, trackSeed);
    if (!configPath.empty()) w.wallFrictionScale = fromRun.world.wallFrictionScale;
    if (wallScale >= 0.0) w.wallFrictionScale = wallScale;
    if (trackSeed) std::printf("Terreno: pista com obstáculos, semente %llu (%zu obstáculos)\n",
                               static_cast<unsigned long long>(trackSeed), w.terrain->obstacles.size());
    // Sobe o terreno do mundo para o lote (todas as criaturas na mesma pista); sem terreno, não faz nada.
    auto terr = [&](auto& db) { db.uploadTerrains(std::vector<const Terrain*>(db.b.n, w.terrain.get())); };
    const int frames = static_cast<int>(std::lround(seconds / sp.frameDt));
    const int settleFrames = static_cast<int>(std::lround(sp.settleTime / sp.frameDt));

    // Criaturas: corpos aleatórios 10³, frequência 2 Hz, força 20%.
    std::vector<SoftBody::Topology> tops;
    std::vector<OpenLoopController> ctrls;
    std::vector<VoxelGrid> grids;
    std::vector<Genome> genomesRead;                  // genomas lidos (com ou sem cérebro)
    std::vector<const Genome*> gens;         // genoma de cada criatura do lote (nullptr = corpo aleatório sem genoma)
    if (!genomesFile.empty()) {
        // Criaturas evoluídas: cada linha do .jsonl tem um "genome" (formato do genese-evolve).
        std::ifstream f(genomesFile);
        std::string line;
        BodySpec spec;
        spec.resolution = 10;
        if (!configPath.empty()) spec = fromRun.body;  // o corpo como a rodada o expressou (ver acima)
        while (std::getline(f, line)) {
            const size_t gpos = line.find("\"genome\":");
            Genome g;
            if (gpos != std::string::npos && Genome::fromJson(line.substr(gpos + 9), g)) genomesRead.push_back(g);
        }
        for (int c = 0; c < batch && !genomesRead.empty(); ++c) {
            const Genome& g = genomesRead[genomesRead.size() - 1 - (c % genomesRead.size())];  // dos mais recentes para trás
            VoxelGrid body = expressBody(g, spec);
            if (body.countFilled() == 0) continue;
            grids.push_back(body);
            ctrls.push_back(controllerOfGenome(g, sp));  // o cérebro (se houver) vai por DeviceBrain / BrainRuntime
            tops.push_back(SoftBody(grids.back(), sp, ctrls.back()).exportTopology());
            gens.push_back(&g);
        }
        batch = static_cast<int>(grids.size());
        std::printf("%d criaturas evoluídas de %s\n", batch, genomesFile.c_str());
    } else if (cppnBodies) {
        Rng rng(77);
        InnovationTracker tr;
        BodySpec spec;
        spec.resolution = 10;
        for (int c = 0; c < batch; ++c) {
            const Genome g = randomViableGenome(rng, tr, 3, true, spec);
            grids.push_back(expressBody(g, spec));
            ctrls.push_back(controllerOfGenome(g, sp));
            tops.push_back(SoftBody(grids.back(), sp, ctrls.back()).exportTopology());
        }
    } else {
        for (int c = 0; c < batch; ++c) {
            grids.push_back(randomBody(1000 + c));
            OpenLoopController ctrl;
            ctrl.frequency = 1.5 + 0.02 * c;  // ritmos variados
            ctrl.amplitude = 0.2;
            ctrls.push_back(ctrl);
            tops.push_back(SoftBody(grids.back(), sp, ctrl).exportTopology());
        }
    }
    if (gens.size() != tops.size()) gens.assign(tops.size(), nullptr);  // corpos aleatórios e CPPNs sem cérebro: cegos
    const Common P = commonFrom(sp, w, ctrls[0]);
    std::printf("Lote: %d criaturas 10³ (~%zu pontos e ~%zu molas cada), %.0f s simulados (%d quadros)\n\n", batch,
                tops[0].x.size(), tops[0].springA.size(), seconds, frames);

    if (muteTest) {
        // T3 na GPU: o MESMO lote simulado sem cérebro (genomas tratados como cegos) e com o cérebro (mudo) tem de terminar com as MESMAS posições,
        // bit a bit: em double (formulação por mola, a que bate com a CPU) e em float (cada-ponto com coordenadas locais, a da evolução).
        double lastGpuSeconds = 0.0;  // tempo de GPU do último runOne (T8: custo do cérebro)
        auto runOne = [&](auto tag, bool useBrain, int mode, bool recenter) {
            using T = decltype(tag);
            DeviceBatch<T> db;
            db.build(tops, ctrls);
            terr(db);
            if (recenter) db.b.recenter = 1;
            DeviceBrain br;
            br.build(db, tops, useBrain ? gens : std::vector<const Genome*>(gens.size(), nullptr));
            if (useBrain && !br.any) { std::fprintf(stderr, "--mute-test: nenhum genoma tem cérebro\n"); std::exit(2); }
            std::vector<Vec3> pos;
            lastGpuSeconds = runGpu(db, P, frames, settleFrames, threads, nullptr, &pos, mode, &br, sp.substeps);
            std::vector<uint64_t> h;
            for (int c = 0; c < db.b.n; ++c) h.push_back(hashPositions(pos.data() + db.pOff[c], db.pOff[c + 1] - db.pOff[c]));
            return h;
        };
        uploadPairTable(sp.voxelSize);
        int bad = 0;
        for (int variant = 0; variant < 2; ++variant) {
            const std::vector<uint64_t> blind = variant == 0 ? runOne(double{}, false, 0, false) : runOne(float{}, false, 2, true);
            const std::vector<uint64_t> mute = variant == 0 ? runOne(double{}, true, 0, false) : runOne(float{}, true, 2, true);
            int same = 0;
            for (size_t c = 0; c < blind.size(); ++c) same += blind[c] == mute[c];
            bad += static_cast<int>(blind.size()) - same;
            std::printf("T3 GPU %s: %d/%zu criaturas com o cérebro MUDO idênticas às cegas (hash das posições finais)%s\n",
                        variant == 0 ? "double (por mola)" : "float (cada-ponto, coordenadas locais)", same, blind.size(),
                        same == static_cast<int>(blind.size()) ? "  IDÊNTICO bit a bit" : "  DIFERE");
        }
        // T8: custo do cérebro na GPU (float, cada-ponto, o caminho da evolução), no MESMO lote, alternando cego e com cérebro (3 repetições).
        {
            double tb = 0, tc = 0;
            for (int rep = 0; rep < 3; ++rep) {
                runOne(float{}, false, 2, true); tb += lastGpuSeconds;
                runOne(float{}, true, 2, true); tc += lastGpuSeconds;
            }
            std::printf("T8 GPU float, lote de %zu criaturas, 20 s: cego %.2f s, com cérebro %.2f s por lote (média de 3): %+.1f%%\n", tops.size(), tb / 3, tc / 3, 100.0 * (tc - tb) / tb);
        }
        return bad == 0 ? 0 : 1;
    }

    if (!releaseTest.empty()) {
        // EVOLUÇÃO INCREMENTAL (docs/PLANO_INCREMENTAL_2026-11-29.md §2.3): a TRANSIÇÃO DE ETAPA tem de ser neutra. Para cada genoma do --genomes:
        //   A = o genoma na etapa de ORIGEM (sem cérebro, ou com a máscara de origem); B = brainRelease(A) com a máscara da etapa nova
        //       (sem cérebro → cérebro mudo; senses → vision; vision → open). O MESMO lote com A e com B tem de terminar com as MESMAS posições,
        //       bit a bit (hash das posições finais), em double (por mola, a formulação que bate com a CPU) e em float (cada-ponto, coordenadas
        //       locais, a da evolução). Os pesos da saída do cérebro vêm do arquivo (--genomes com cérebro) ou, na saída `nobrain`, do brainInit mudo.
        // Uso: --genomes arq.jsonl --release-test nobrain:senses | senses:vision | vision:open [--seconds 20] [--batch N] [--track-seed S --config c.txt]
        auto levelOf = [](const std::string& n) { return n == "senses" ? 2 : (n == "vision" ? 1 : 0); };
        const size_t colon = releaseTest.find(':');
        if (colon == std::string::npos) { std::fprintf(stderr, "--release-test espera de:para (ex.: senses:vision)\n"); return 2; }
        const std::string fromName = releaseTest.substr(0, colon), toName = releaseTest.substr(colon + 1);
        auto setMask = [](BrainSpec& b, int level) { b.maskSenses = level == 2 ? 1 : 0; b.maskVision = level == 1 ? 1 : 0; };
        std::vector<Genome> gA(gens.size()), gB(gens.size());
        for (size_t c = 0; c < gens.size(); ++c) {
            if (!gens[c]) { std::fprintf(stderr, "--release-test precisa de --genomes\n"); return 2; }
            Genome a = *gens[c];
            if (fromName == "nobrain") {
                a.brain.clear();  // origem cega
                gB[c] = a;
                gB[c].brainSpec = BrainSpec::medium();
                setMask(gB[c].brainSpec, levelOf(toName));
                brainInit(gB[c].brainSpec, gB[c].brain, 12, 1000 + c);
            } else {
                if (!a.hasBrain()) { std::fprintf(stderr, "--release-test %s: o genoma %zu não tem cérebro\n", releaseTest.c_str(), c); return 2; }
                setMask(a.brainSpec, levelOf(fromName));
                gB[c] = a;
                BrainSpec to = a.brainSpec;
                setMask(to, levelOf(toName));
                const std::string err = releaseControl ? std::string() : brainRelease(a.brainSpec, to, gB[c].brain, 12, 1000 + c);  // controle: pesos intactos
                if (!err.empty()) { std::fprintf(stderr, "--release-test: %s\n", err.c_str()); return 2; }
                gB[c].brainSpec = to;
            }
            gA[c] = a;
        }
        std::vector<const Genome*> pa, pb;
        for (size_t c = 0; c < gens.size(); ++c) { pa.push_back(&gA[c]); pb.push_back(&gB[c]); }
        uploadPairTable(sp.voxelSize);
        auto runSet = [&](auto tag, const std::vector<const Genome*>& gs, int mode, bool recenter) {
            using T = decltype(tag);
            DeviceBatch<T> db;
            db.build(tops, ctrls);
            terr(db);
            if (recenter) db.b.recenter = 1;
            DeviceBrain br;
            br.build(db, tops, gs);
            std::vector<Vec3> pos;
            runGpu(db, P, frames, settleFrames, threads, nullptr, &pos, mode, &br, sp.substeps);
            std::vector<uint64_t> h;
            for (int c = 0; c < db.b.n; ++c) h.push_back(hashPositions(pos.data() + db.pOff[c], db.pOff[c + 1] - db.pOff[c]));
            return h;
        };
        int bad = 0;
        for (int variant = 0; variant < 2; ++variant) {
            const std::vector<uint64_t> ha = variant == 0 ? runSet(double{}, pa, 0, false) : runSet(float{}, pa, 2, true);
            const std::vector<uint64_t> hb = variant == 0 ? runSet(double{}, pb, 0, false) : runSet(float{}, pb, 2, true);
            int same = 0;
            for (size_t c = 0; c < ha.size(); ++c) same += ha[c] == hb[c];
            bad += static_cast<int>(ha.size()) - same;
            std::printf("RELEASE %s GPU %s: %d/%zu criaturas com as MESMAS posições finais antes e depois da transição%s\n", releaseTest.c_str(),
                        variant == 0 ? "double (por mola)" : "float (cada-ponto, coordenadas locais)", same, ha.size(),
                        same == static_cast<int>(ha.size()) ? "  IDÊNTICO bit a bit" : "  DIFERE");
        }
        return bad == 0 ? 0 : 1;
    }

    // ---- 1) CPU: referência (as primeiras criaturas; 1 thread) ----
    int nCpuWanted = 4;
    for (int i = 1; i < argc; ++i)
        if (!std::strcmp(argv[i], "--cpu") && i + 1 < argc) nCpuWanted = std::atoi(argv[i + 1]);
    const int nCpu = std::min(batch, nCpuWanted);
    std::vector<double> cpuDist(nCpu);
    std::vector<uint64_t> cpuHash(nCpu);
    const auto t0 = std::chrono::steady_clock::now();
    // A simulação de referência na CPU de uma criatura; com cérebro, o protocolo de quadro é o da Evaluation (beforeFrame ANTES do quadro).
    auto cpuRun = [&](int c, const OpenLoopController& ctrl, uint64_t* hash) {
        SoftBody body(grids[c], sp, ctrl);
        std::unique_ptr<BrainRuntime> brain;
        if (gens[c] && gens[c]->hasBrain())
            brain = std::make_unique<BrainRuntime>(gens[c]->brainSpec, gens[c]->brain, BrainStatic::build(body.exportTopology()), ctrl.frequency);
        Vec3 cs;
        for (int f = 1; f <= frames; ++f) {
            if (brain) brain->beforeFrame(body, w.terrain.get(), f - 1, sp.substeps);
            body.stepFrame(w);
            if (f == settleFrames) cs = body.centerOfMass();
        }
        const Vec3 ce = body.centerOfMass();
        if (hash) *hash = hashPositions(body.positions().data(), body.positions().size());
        return std::sqrt((ce.x - cs.x) * (ce.x - cs.x) + (ce.z - cs.z) * (ce.z - cs.z));
    };
    for (int c = 0; c < nCpu; ++c) cpuDist[c] = cpuRun(c, ctrls[c], &cpuHash[c]);
    // Régua do caos: a MESMA criatura na CPU com a frequência mudada em 1 parte em 10⁷.
    // Se o float da GPU errar tanto quanto isso, a diferença é do caos, não da GPU.
    std::vector<double> cpuDistPert(nCpu);
    for (int c = 0; c < nCpu; ++c) {
        OpenLoopController cp = ctrls[c];
        cp.frequency *= 1.0 + 1e-7;
        cpuDistPert[c] = cpuRun(c, cp, nullptr);
    }
    const double cpuPer = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / nCpu;
    std::printf("CPU (1 thread): %.2f s por criatura\n", cpuPer);

    // ---- 2) GPU double: tem de bater bit a bit ----
    if (!skipDouble) {
        DeviceBatch<double> dbd;
        std::vector<SoftBody::Topology> sub(tops.begin(), tops.begin() + nCpu);
        std::vector<OpenLoopController> subc(ctrls.begin(), ctrls.begin() + nCpu);
        dbd.build(sub, subc);
        terr(dbd);
        DeviceBrain brainD;
        brainD.build(dbd, sub, std::vector<const Genome*>(gens.begin(), gens.begin() + nCpu));
        std::vector<double> dist;
        std::vector<Vec3> pos;
        const double gs = runGpu(dbd, P, frames, settleFrames, threads, &dist, &pos, 0, &brainD, sp.substeps);
        int same = 0;
        for (int c = 0; c < nCpu; ++c) {
            const uint64_t hg = hashPositions(pos.data() + dbd.pOff[c], dbd.pOff[c + 1] - dbd.pOff[c]);
            same += hg == cpuHash[c];
            std::printf("  criatura %d: CPU %.6f m | GPU double %.6f m | %s\n", c, cpuDist[c], dist[c],
                        hg == cpuHash[c] ? "IDÊNTICO bit a bit" : "difere");
        }
        std::printf("GPU double: %d/%d idênticas à CPU; %.2f s para o lote de %d\n\n", same, nCpu, gs, nCpu);
    }

    // ---- 3) GPU float: velocidade e quanto a distância muda ----
    DeviceBatch<float> dbf;
    dbf.build(tops, ctrls);
    terr(dbf);
    DeviceBrain brainF;
    brainF.build(dbf, tops, gens);
    std::vector<double> distF;
    const double gsF = runGpu(dbf, P, frames, settleFrames, threads, &distF, nullptr, 0, &brainF, sp.substeps);
    for (int c = 0; c < nCpu; ++c)
        std::printf("  criatura %d: CPU %.4f m | GPU float %.4f m (diferença %+.1f%%)\n", c, cpuDist[c], distF[c],
                    100.0 * (distF[c] - cpuDist[c]) / std::max(1e-9, cpuDist[c]));
    // ---- 4) Formulação por voxel: float (velocidade) e double (confere a física) ----
    uploadPairTable(sp.voxelSize);
    DeviceBatch<float> dbe;
    dbe.build(tops, ctrls);
    terr(dbe);
    DeviceBrain brainE;
    brainE.build(dbe, tops, gens);
    std::vector<double> distE;
    const double gsE = runGpu(dbe, P, frames, settleFrames, threads, &distE, nullptr, 1, &brainE, sp.substeps);
    {
        DeviceBatch<double> dbed;
        std::vector<SoftBody::Topology> sub(tops.begin(), tops.begin() + nCpu);
        std::vector<OpenLoopController> subc(ctrls.begin(), ctrls.begin() + nCpu);
        dbed.build(sub, subc);
        terr(dbed);
        DeviceBrain brainED;
        brainED.build(dbed, sub, std::vector<const Genome*>(gens.begin(), gens.begin() + nCpu));
        std::vector<double> distED;
        runGpu(dbed, P, frames, settleFrames, threads, &distED, nullptr, 1, &brainED, sp.substeps);
        for (int c = 0; c < nCpu; ++c)
            std::printf("  criatura %d: CPU %.4f m | por voxel double %.4f m (%+.2f%%) | por voxel float %.4f m (%+.1f%%)\n", c,
                        cpuDist[c], distED[c], 100.0 * (distED[c] - cpuDist[c]) / std::max(1e-9, cpuDist[c]), distE[c],
                        100.0 * (distE[c] - cpuDist[c]) / std::max(1e-9, cpuDist[c]));
    }
    std::printf("GPU por voxel (float): %.2f s para o lote de %d → %.3f s por criatura\n", gsE, batch, gsE / batch);
    std::printf("GANHO por voxel (float) sobre 1 thread: %.1f×; sobre 4 threads: %.1f×\n\n", cpuPer / (gsE / batch),
                cpuPer / (gsE / batch) / 4.0);

    // ---- 5) "Cada ponto calcula a sua força": float (velocidade) e double (confere) ----
    DeviceBatch<float> dbg;
    dbg.build(tops, ctrls);
    terr(dbg);
    DeviceBrain brainG;
    brainG.build(dbg, tops, gens);
    std::vector<double> distG;
    const double gsG = runGpu(dbg, P, frames, settleFrames, threads, &distG, nullptr, 2, &brainG, sp.substeps);
    DeviceBatch<float> dbgr;  // o mesmo, com coordenadas locais
    dbgr.build(tops, ctrls);
    terr(dbgr);
    dbgr.b.recenter = 1;
    DeviceBrain brainGR;
    brainGR.build(dbgr, tops, gens);
    std::vector<double> distGR;
    const double gsGR = runGpu(dbgr, P, frames, settleFrames, threads, &distGR, nullptr, 2, &brainGR, sp.substeps);
    // Em double, as duas cópias das posições + os índices dos cantos passam do limite de
    // 48 KB de memória compartilhada por bloco da GTX 1050 (Pascal) quando a criatura é
    // grande. Então a conferência em double só roda se couber; a float é comparada com a
    // CPU e com a formulação por voxel (mesma física, só muda a ordem das somas).
    const size_t shmD = 2 * dbg.maxPoints * sizeof(V3<double>) + dbg.maxVoxels * 8 * sizeof(unsigned short);
    std::vector<double> distGD;
    if (shmD <= 48 * 1024) {
        DeviceBatch<double> dbgd;
        std::vector<SoftBody::Topology> sub(tops.begin(), tops.begin() + nCpu);
        std::vector<OpenLoopController> subc(ctrls.begin(), ctrls.begin() + nCpu);
        dbgd.build(sub, subc);
        terr(dbgd);
        DeviceBrain brainGD;
        brainGD.build(dbgd, sub, std::vector<const Genome*>(gens.begin(), gens.begin() + nCpu));
        runGpu(dbgd, P, frames, settleFrames, threads, &distGD, nullptr, 2, &brainGD, sp.substeps);
    }
    for (int c = 0; c < nCpu; ++c) {
        std::printf("  criatura %d: CPU %.4f m | CPU c/ freq.×(1+10⁻⁷) %.4f m (%+.1f%%) | cada-ponto float %.4f m (%+.1f%%)", c,
                    cpuDist[c], cpuDistPert[c], 100.0 * (cpuDistPert[c] - cpuDist[c]) / std::max(1e-9, cpuDist[c]), distG[c],
                    100.0 * (distG[c] - cpuDist[c]) / std::max(1e-9, cpuDist[c]));
        std::printf(" | +coord. locais %.4f m (%+.1f%%)", distGR[c], 100.0 * (distGR[c] - cpuDist[c]) / std::max(1e-9, cpuDist[c]));
        if (!distGD.empty()) std::printf(" | cada-ponto double %.4f m", distGD[c]);
        std::printf("\n");
    }
    std::printf("GPU cada-ponto (float): %.2f s para o lote de %d → %.3f s por criatura (com coord. locais: %.3f s)\n", gsG,
                batch, gsG / batch, gsGR / batch);
    std::printf("GANHO cada-ponto (float) sobre 1 thread: %.1f×; sobre 4 threads: %.1f×\n\n", cpuPer / (gsG / batch),
                cpuPer / (gsG / batch) / 4.0);

    const double gpuPer = gsF / batch;
    std::printf("GPU float: %.2f s para o lote de %d → %.3f s por criatura\n", gsF, batch, gpuPer);
    std::printf("\nGANHO (float, lote %d) sobre 1 thread de CPU: %.1f×; sobre 4 threads: %.1f×\n", batch,
                cpuPer / gpuPer, cpuPer / gpuPer / 4.0);
    std::printf("Avaliações de %.0f s por hora: CPU 4 threads ≈ %.0f | GPU ≈ %.0f\n", seconds, 4 * 3600.0 / cpuPer,
                3600.0 / gpuPer);
    return 0;
}

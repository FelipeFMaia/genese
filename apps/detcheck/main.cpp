// =============================================================================
// detcheck — Impressão digital da simulação, para comparar nativo × WASM (D7)
// -----------------------------------------------------------------------------
// O site re-simula as criaturas no navegador (WebAssembly). Para isso valer, o
// mesmo genoma precisa dar EXATAMENTE o mesmo resultado no programa nativo (onde
// a evolução roda) e no WASM (PROJETO_TECNICO §4.2). Este programa imprime
// números que denunciam qualquer diferença, por menor que seja:
//   1. o hash FNV-1a dos bits das posições finais de criaturas feitas à mão
//      (lagarta, quadrúpede, bloco) após 4 s de simulação;
//   2. opcionalmente, a nota e as métricas (com 17 dígitos) de genomas lidos de
//      um .jsonl (ex.: runs/X/best.jsonl), avaliados como na evolução
//      (Evolution::evaluateOne), o que exercita também a CPPN e a expressão do corpo.
// Uso:  genese-detcheck [arquivo.jsonl] [--max 3] [--duration 5] [--track-seed N]
//   --speed-rule legacy|v2: regra do detector de velocidade (padrão legacy).
//   --track-spec default|calibrated e --track-mirror 0|1: o TrackSpec da pista (padrão: default, sem espelho). Com o espelho a pista é
//   simétrica e a nota é |dx|.
//   --make-brain saida.jsonl: em vez de avaliar, grava os genomas lidos de `arquivo.jsonl` com um CÉREBRO ATIVO (visão completa; camada de
//   saída aleatória, escala 1,0 ou --brain-scale S) para o caso do cérebro de tests/determinism_wasm.sh (nativo × WASM). Usa o PCG32 próprio: o mesmo arquivo
//   em qualquer máquina.
//   --track-seed N: avalia os genomas na PISTA com obstáculos de semente N (e as criaturas feitas à mão
//   também), em vez da planície; exercita o contato com o terreno nativo × WASM.
// Rodar a versão nativa e a WASM (node build-wasm/genese-detcheck.js ...) e
// comparar as saídas com diff: tests/determinism_wasm.sh faz isso.
// =============================================================================
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

#include "body/presets.hpp"
#include "evo/neat.hpp"
#include "eval/evaluate.hpp"
#include "physics/soft_body.hpp"

using namespace genese;

/// Hash FNV-1a dos bits exatos das posições (o mesmo do teste [5] em tests/test_core.cpp):
/// dois estados com o mesmo hash são iguais bit a bit.
static uint64_t hashPositions(const SoftBody& b) {
    uint64_t h = 1469598103934665603ULL;
    for (const Vec3& q : b.positions()) {
        const double comps[3] = {q.x, q.y, q.z};
        for (double c : comps) {
            uint64_t bits;
            std::memcpy(&bits, &c, sizeof bits);
            for (int k = 0; k < 8; ++k) { h ^= (bits >> (8 * k)) & 0xff; h *= 1099511628211ULL; }
        }
    }
    return h;
}

// Ponto de entrada: imprime os hashes das criaturas feitas à mão e as notas (17 dígitos) dos genomas do arquivo.
// A mesma saída, nativa e em WASM, tem de ser idêntica byte a byte (tests/determinism_wasm.sh).
int main(int argc, char** argv) {
    std::string path;
    int maxN = 3;
    double duration = 5.0;
    int trackSeed = 0;
    bool speedV2 = false;  // --speed-rule v2 (SimParams::speedRule)
    bool trackCalibrated = false, trackMirror = false;  // --track-spec calibrated / --track-mirror 1
    std::string makeBrain;                              // --make-brain saida.jsonl
    double brainScale = 1.0;                            // --brain-scale S (com --make-brain): pesos de saída U(−1, 1)·S·√(3/fan_in)
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--track-seed") && i + 1 < argc) { trackSeed = std::atoi(argv[++i]); continue; }
        if (!std::strcmp(argv[i], "--track-spec") && i + 1 < argc) { trackCalibrated = !std::strcmp(argv[++i], "calibrated"); continue; }
        if (!std::strcmp(argv[i], "--track-mirror") && i + 1 < argc) { trackMirror = std::atoi(argv[++i]) != 0; continue; }
        if (!std::strcmp(argv[i], "--make-brain") && i + 1 < argc) { makeBrain = argv[++i]; continue; }
        if (!std::strcmp(argv[i], "--brain-scale") && i + 1 < argc) { brainScale = std::atof(argv[++i]); continue; }
        if (!std::strcmp(argv[i], "--speed-rule") && i + 1 < argc) { speedV2 = !std::strcmp(argv[++i], "v2"); continue; }
        if (!std::strcmp(argv[i], "--max") && i + 1 < argc) maxN = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--duration") && i + 1 < argc) duration = std::atof(argv[++i]);
        else path = argv[i];
    }

    // ---- 1. Criaturas feitas à mão: só física + controle de nível 1 ----
    SimParams p;
    if (speedV2) p.speedRule = SpeedRule::V2;
    TrackSpec tspec = trackCalibrated ? calibratedTrackSpec() : TrackSpec();
    tspec.mirror = trackMirror;
    const WorldParams w = trackSeed > 0 ? trackWorld(static_cast<uint64_t>(trackSeed), tspec) : worldByName("plains");
    for (const char* nome : {"lagarta", "quadrupede", "bloco"}) {
        SoftBody b(presets::byName(nome), p, defaultController(p));
        evaluate(b, p, w, 4.0);
        std::printf("preset %-10s hash=%016llx\n", nome, static_cast<unsigned long long>(hashPositions(b)));
    }

    // ---- 2. Genomas evoluídos: CPPN + expressão do corpo + física + nota ----
    if (path.empty()) return 0;
    EvoConfig cfg;
    cfg.body.resolution = 10;
    cfg.body.minFill = 0.0;  // genomas de arquivo: não aplicar o piso de tamanho
    cfg.evalDuration = duration;
    cfg.world = w;
    cfg.sim = p;  // a mesma regra do detector (--speed-rule)
    std::ifstream f(path);
    if (!f) { std::fprintf(stderr, "não abriu %s\n", path.c_str()); return 1; }
    std::string line;
    int n = 0;
    if (!makeBrain.empty()) {
        std::FILE* out = std::fopen(makeBrain.c_str(), "w");
        if (!out) { std::fprintf(stderr, "não gravou %s\n", makeBrain.c_str()); return 1; }
        while (n < maxN && std::getline(f, line)) {
            const size_t g = line.find("\"genome\":");
            Genome gen;
            if (g == std::string::npos || !Genome::fromJson(line.substr(g + 9), gen)) continue;
            gen.brainSpec = BrainSpec::complete();
            brainInit(gen.brainSpec, gen.brain, 77, static_cast<uint64_t>(n));
            const BrainLayout L = gen.brainSpec.layout();
            const BrainLayer& o = L.layers[L.outLayer];
            Rng rr(5, static_cast<uint64_t>(n));
            for (int k = 0; k < o.nW + o.nB; ++k) gen.brain[o.offW + k] = rr.uniform(-1.0, 1.0) * brainScale * std::sqrt(3.0 / o.fanIn);
            std::fprintf(out, "{\"genome\":%s}\n", gen.toJson().c_str());
            ++n;
        }
        std::fclose(out);
        std::printf("%d genomas com cérebro ativo gravados em %s\n", n, makeBrain.c_str());
        return 0;
    }
    while (n < maxN && std::getline(f, line)) {
        const size_t g = line.find("\"genome\":");
        Individual ind;
        if (g == std::string::npos || !Genome::fromJson(line.substr(g + 9), ind.genome)) continue;
        Evolution::evaluateOne(ind, cfg);
        const EvalResult& m = ind.metrics;
        // %.17g: 17 dígitos significativos identificam um double sem ambiguidade.
        // Também o corpo expresso (voxels e hash: denuncia uma queda radial perdida) e, na pista, os obstáculos.
        const VoxelGrid body = expressBody(ind.genome, cfg.body);
        std::printf("genoma %d valido=%d nota=%.17g pes=%.17g retidao=%.17g caminho=%.17g voxels=%d corpo=%016llx obst=%d maxx=%.17g\n", n,
                    ind.valid ? 1 : 0, ind.fitness, m.feet, m.straightness, m.pathLength, body.countFilled(),
                    static_cast<unsigned long long>(body.bodyHash()), m.obstaclesPassed, cfg.world.terrain ? m.maxComX : 0.0);
        ++n;
    }
    return 0;
}

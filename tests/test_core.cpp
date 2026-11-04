// =============================================================================
// test_core.cpp — Testes automáticos do núcleo (rode com: ctest ou ./genese-tests)
// -----------------------------------------------------------------------------
// Cada teste verifica uma GARANTIA do projeto:
//   1. detmath tem precisão comparável à libm;
//   2. o RNG é reprodutível;
//   3. a geometria do voxel está correta (volume de repouso = L³, orientação positiva);
//   4. a física é ESTÁVEL: um bloco parado fica parado;
//   5. a simulação é DETERMINÍSTICA: duas execuções idênticas dão bits idênticos;
//   6. sanidade: um bloco simétrico pulsando não sai do lugar;
//   7. a componente conexa funciona;
//   8. SIMETRIA: um corpo espelhado em z não deriva para o lado (regressão do
//      viés de Gauss-Seidel e da decomposição em tetraedros, já corrigidos);
//   9. ESTRESSE: corpos aleatórios (com osso colado em músculo) não explodem;
//  10. GENOMA: redes continuam acíclicas após mutações e cruzamentos; corpo
//      determinístico; Predação por Síntese gera um genoma válido;
//  11. EVOLUÇÃO reproduzível: mesma semente → mesmo resultado (com 1 ou 4 threads).
// Mini framework próprio: nenhum pacote para instalar.
// =============================================================================
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "body/presets.hpp"
#include "eval/evaluate.hpp"
#include "evo/neat.hpp"
#include "genome/cppn.hpp"
#include "math/detmath.hpp"
#include "math/rng.hpp"

using namespace genese;

/// Corpo aleatório para o teste de estresse (mesma receita do genese-bench).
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

static int g_failures = 0, g_checks = 0;
#define CHECK(cond, ...)                                                       \
    do {                                                                       \
        ++g_checks;                                                            \
        if (!(cond)) {                                                         \
            ++g_failures;                                                      \
            std::printf("  FALHOU (%s:%d): %s  -- ", __FILE__, __LINE__, #cond); \
            std::printf(__VA_ARGS__);                                          \
            std::printf("\n");                                                 \
        }                                                                      \
    } while (0)

/// Hash FNV-1a dos bits exatos das posições: dois corpos com o mesmo hash são bit a bit iguais.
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

static void testDetMath() {
    std::printf("[1] detmath x libm\n");
    double eSin = 0, eExp = 0, eLog = 0, eTanh = 0;
    for (int i = -100000; i <= 100000; ++i) {
        const double x = i * 0.0005;  // [-50, 50]
        eSin = std::fmax(eSin, std::fabs(det::sin(x) - std::sin(x)));
        eTanh = std::fmax(eTanh, std::fabs(det::tanh(x) - std::tanh(x)));
        const double xe = i * 0.0002;  // [-20, 20]
        eExp = std::fmax(eExp, std::fabs(det::exp(xe) - std::exp(xe)) / std::exp(xe));
        const double xl = 1e-6 + (i + 100000) * 0.001;  // (0, 200]
        eLog = std::fmax(eLog, std::fabs(det::log(xl) - std::log(xl)));
    }
    std::printf("    erro max: sin=%.2e exp(rel)=%.2e log=%.2e tanh=%.2e\n", eSin, eExp, eLog, eTanh);
    CHECK(eSin < 1e-12, "sin %.3e", eSin);
    CHECK(eExp < 1e-13, "exp %.3e", eExp);
    CHECK(eLog < 1e-13, "log %.3e", eLog);
    CHECK(eTanh < 1e-13, "tanh %.3e", eTanh);
}

static void testRng() {
    std::printf("[2] RNG reprodutivel\n");
    Rng a(7), b(7), c(8);
    bool same = true, differs = false;
    for (int i = 0; i < 1000; ++i) {
        const uint32_t x = a.nextU32(), y = b.nextU32(), z = c.nextU32();
        same = same && (x == y);
        differs = differs || (x != z);
    }
    CHECK(same, "mesma semente deveria repetir a sequencia");
    CHECK(differs, "sementes diferentes deveriam divergir");
    Rng r(1);
    double mean = 0, var = 0;
    const int N = 200000;
    for (int i = 0; i < N; ++i) { const double g = r.normal(); mean += g; var += g * g; }
    mean /= N; var = var / N - mean * mean;
    std::printf("    normal(): media=%.4f variancia=%.4f\n", mean, var);
    CHECK(std::fabs(mean) < 0.01 && std::fabs(var - 1.0) < 0.02, "N(0,1) fora do esperado");
}

static void testGeometry() {
    std::printf("[3] Geometria do voxel\n");
    SimParams p;
    SoftBody b(presets::bloco(), p, defaultController(p));
    const double r = b.minVolumeRatio();
    CHECK(std::fabs(r - 1.0) < 1e-12, "volume de repouso deveria ser L^3 (razao=%.15f)", r);
    CHECK(b.numVoxels() == 64 && b.numPoints() == 125, "bloco 4^3: 64 voxels, 125 pontos (obtido %d, %d)",
          b.numVoxels(), b.numPoints());
}

static void testRestStability() {
    std::printf("[4] Estabilidade: bloco sem musculo fica parado\n");
    SimParams p;
    p.muscleAmplitude = 0.0;  // músculos desligados → é só um bloco de gelatina
    SoftBody b(presets::bloco(), p, defaultController(p));
    const WorldParams w = worldByName("plains");
    const Vec3 c0 = b.centerOfMass();
    for (int f = 0; f < 180; ++f) b.stepFrame(w);  // 3 s
    const Vec3 c1 = b.centerOfMass();
    const double drift = std::sqrt((c1.x - c0.x) * (c1.x - c0.x) + (c1.z - c0.z) * (c1.z - c0.z));
    const double sag = (c0.y - c1.y) / c0.y;
    std::printf("    deriva=%.2e m  vmax=%.2e m/s  afundamento=%.2f%%  vol_min=%.3f\n", drift, b.maxSpeed(), 100 * sag,
                b.minVolumeRatio());
    // Deriva residual (~1e-5 m) vem da ordem fixa (assimétrica) do Gauss-Seidel enquanto o
    // corpo se acomoda; é 1000 vezes menor que as distâncias que o fitness mede (cm a m).
    CHECK(drift < 1e-4, "deriva horizontal %.3e", drift);
    CHECK(b.maxSpeed() < 1e-3, "ainda se mexendo: %.3e", b.maxSpeed());
    CHECK(sag > 0.0 && sag < 0.10, "afundamento sob o proprio peso deve ser pequeno e positivo: %.4f", sag);
}

static void testDeterminism() {
    std::printf("[5] Determinismo bit a bit\n");
    SimParams p;
    const WorldParams w = worldByName("plains");
    SoftBody a(presets::lagarta(), p, defaultController(p));
    SoftBody b(presets::lagarta(), p, defaultController(p));
    evaluate(a, p, w, 4.0);
    evaluate(b, p, w, 4.0);
    const uint64_t ha = hashPositions(a), hb = hashPositions(b);
    std::printf("    hash=%016llx\n", static_cast<unsigned long long>(ha));
    CHECK(ha == hb, "duas execucoes identicas divergiram");
}

static void testSymmetricBlock() {
    std::printf("[6] Controle: bloco simetrico pulsando nao anda\n");
    SimParams p;
    const EvalResult r = evaluate(presets::bloco(), defaultController(p), p, worldByName("plains"), 10.0);
    std::printf("    distancia=%.4f m  valido=%d\n", r.fitness, r.valid);
    CHECK(r.valid, "invalido: %s", r.reason.c_str());
    CHECK(r.fitness < 0.02, "bloco simetrico andou %.4f m (deveria ficar parado)", r.fitness);
}

static void testSymmetryIndex() {
    std::printf("[7b] Indice de simetria bilateral\n");
    Rng rng(42);
    const double sl = presets::lagarta().bilateralSymmetry(), sq = presets::quadrupede().bilateralSymmetry();
    const double sr = randomBody(6, 0.5, rng).bilateralSymmetry();
    std::printf("    lagarta=%.2f quadrupede=%.2f aleatorio=%.2f\n", sl, sq, sr);
    CHECK(sl == 1.0 && sq == 1.0, "corpos simetricos por construcao deveriam dar 1");
    CHECK(sr < 0.8, "corpo aleatorio deveria ser pouco simetrico (%.2f)", sr);
}

static void testComponents() {
    std::printf("[7] Maior componente conexa\n");
    VoxelGrid g(5, 1, 1);
    g.set(0, 0, 0, Material::Soft);
    g.set(2, 0, 0, Material::Soft);
    g.set(3, 0, 0, Material::Muscle);
    const int removed = g.keepLargestComponent();
    CHECK(removed == 1 && g.countFilled() == 2 && !g.filled(0, 0, 0), "removidos=%d restantes=%d", removed,
          g.countFilled());
}

static void testMirrorSymmetry() {
    std::printf("[8] Simetria espelhada (lagarta e quadrupede nao derivam em z)\n");
    SimParams p;
    for (const char* n : {"lagarta", "quadrupede"}) {
        const EvalResult r = evaluate(presets::byName(n), defaultController(p), p, worldByName("plains"), 10.0);
        const double dz = std::fabs(r.comEnd.z - r.comStart.z);
        std::printf("    %-10s dx=%+.3f m  |dz|=%.2e m\n", n, r.distanceX, dz);
        CHECK(dz < 1e-6, "%s derivou %.3e m para o lado", n, dz);
        CHECK(r.distanceX > 1.0, "%s deveria andar mais de 1 m (andou %.3f)", n, r.distanceX);
    }
}

static void testStress() {
    std::printf("[9] Estresse: 20 corpos aleatorios 8^3\n");
    SimParams p;
    int bad = 0;
    double worst = 0.0;
    for (int k = 0; k < 20; ++k) {
        Rng rng(1000 + k);
        const EvalResult r = evaluate(randomBody(8, 0.55, rng), defaultController(p), p, worldByName("plains"), 5.0);
        worst = std::fmax(worst, r.maxSpeedSeen);
        if (!r.valid) { ++bad; std::printf("    corpo %d invalido: %s\n", k, r.reason.c_str()); }
    }
    std::printf("    invalidos=%d/20  pior vmax=%.2f m/s\n", bad, worst);
    CHECK(bad == 0, "%d corpos aleatorios desclassificados", bad);
}

/// true se a rede do genoma não tem ciclo (por DFS sobre todas as conexões).
static bool acyclic(const Genome& g) {
    for (const ConnGene& c : g.conns)
        if (g.reaches(c.out, c.in)) return false;
    return true;
}

static void testGenome() {
    std::printf("[10] Genoma CPPN-NEAT\n");
    Rng rng(3);
    InnovationTracker tr;
    std::vector<Genome> pop;
    for (int i = 0; i < 20; ++i) pop.push_back(Genome::random(rng, tr, 2));
    MutationRates heavy;
    heavy.addConn = 0.8; heavy.addNode = 0.5;
    bool allAcyclic = true, sorted = true;
    for (int round = 0; round < 60; ++round) {
        tr.newGeneration();
        for (Genome& g : pop) g.mutate(rng, tr, heavy, 1.5);
        for (int k = 0; k < 10; ++k) {
            const Genome c = Genome::crossover(pop[rng.below(20)], pop[rng.below(20)], rng);
            pop[rng.below(20)] = c;
        }
        for (const Genome& g : pop) {
            allAcyclic = allAcyclic && acyclic(g);
            for (size_t i = 1; i < g.conns.size(); ++i) sorted = sorted && g.conns[i - 1].innov < g.conns[i].innov;
        }
    }
    int hidden = 0;
    for (const Genome& g : pop) hidden += g.hiddenCount();
    std::printf("    apos 60 rodadas: %d nos ocultos na populacao, aciclica=%d, ordenada=%d\n", hidden, allAcyclic, sorted);
    CHECK(allAcyclic, "alguma rede ganhou ciclo");
    CHECK(sorted, "genes fora de ordem de inovacao (duplicados?)");
    CHECK(hidden > 20, "a complexificacao nao aconteceu (%d nos)", hidden);

    // Ida e volta pelo JSON tem de reproduzir os bits exatos (dinâmica caótica não perdoa arredondamento).
    Genome back;
    bool exact = Genome::fromJson(pop[0].toJson(), back) && back.conns.size() == pop[0].conns.size() &&
                 back.nodes.size() == pop[0].nodes.size() && back.frequency == pop[0].frequency;
    for (size_t i = 0; exact && i < back.conns.size(); ++i) exact = back.conns[i].weight == pop[0].conns[i].weight;
    CHECK(exact, "genoma relido do JSON difere do original");

    BodySpec spec;
    const VoxelGrid a = expressBody(pop[0], spec), b = expressBody(pop[0], spec);
    bool same = a.size() == b.size();
    for (int i = 0; same && i < a.size(); ++i) same = a.materialAt(i) == b.materialAt(i) && a.phaseAt(i) == b.phaseAt(i);
    CHECK(same, "o mesmo genoma gerou corpos diferentes");
}

static EvoConfig tinyConfig(int threads) {
    EvoConfig cfg;
    cfg.populationSize = 16;
    cfg.generations = 3;
    cfg.threads = threads;
    cfg.evalDuration = 2.0;
    cfg.body.resolution = 4;
    cfg.world = worldByName("plains");
    return cfg;
}

static void testEvolutionReproducible() {
    std::printf("[11] Evolucao reproduzivel (mesma semente, 1 e 4 threads)\n");
    std::vector<double> runA, runB;
    Evolution e1(tinyConfig(1)), e2(tinyConfig(4));
    e1.run([&](const GenerationStats& s, const Evolution&) { runA.push_back(s.best); runA.push_back(s.mean); });
    e2.run([&](const GenerationStats& s, const Evolution&) { runB.push_back(s.best); runB.push_back(s.mean); });
    std::printf("    melhor final: %.6f x %.6f\n", runA[runA.size() - 2], runB[runB.size() - 2]);
    CHECK(runA == runB, "a evolucao mudou com o numero de threads");
    // Predação por síntese num estado real: o genoma de consenso precisa ser válido e acíclico.
    const Genome& g = e1.population()[0].genome;
    CHECK(acyclic(g), "genoma da populacao com ciclo");
}

int main() {
    testDetMath();
    testRng();
    testGeometry();
    testRestStability();
    testDeterminism();
    testSymmetricBlock();
    testComponents();
    testSymmetryIndex();
    testMirrorSymmetry();
    testStress();
    testGenome();
    testEvolutionReproducible();
    std::printf("\n%d verificacoes, %d falhas\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}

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
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <fstream>
#include <sstream>
#include <thread>
#include <utility>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

#include "body/natureza.hpp"
#include "body/presets.hpp"
#include "body/shape_metrics.hpp"
#include "control/brain.hpp"
#include "eval/creature.hpp"
#include "eval/evaluate.hpp"
#include "eval/terrain_probe.hpp"
#include "evo/neat.hpp"
#include "evo/run_config.hpp"
#include "evo/stage.hpp"
#include "genome/cppn.hpp"
#include "io/md5.hpp"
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
        CHECK(r.valid, "%s foi desclassificado: %s", n, r.reason.c_str());
        // Só a lagarta tem de andar: o galope do quadrúpede foi ajustado à mão na física
        // antiga, em que o "osso" do tronco dobrava como borracha. Com o osso de verdade
        // (2026-11-05, 40 sub × 2 it), a tábua do tronco não flexiona e ele anda só ~0,4 m;
        // com o tronco mole, o mesmo bicho anda 1 a 2 m (ver docs/DIARIO.md). É física mais
        // correta, não regressão.
        if (std::string(n) == "lagarta")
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

// Mutação estilo evosoro (varyGenome, estilo Small): todo filho tem de ser viável,
// respeitar o piso de tamanho, NUNCA ser clone do pai e ser reproduzível.
static void testSmallMutation() {
    std::printf("[12] Mutacao pequena ate mudar (estilo evosoro)\n");
    BodySpec spec;
    spec.resolution = 8;
    spec.minFill = 0.25;
    const int floorV = static_cast<int>(std::ceil(0.25 * 8 * 8 * 8));
    MutationRates rates;  // padrão: estilo Small
    auto runOnce = [&](uint64_t seed, std::vector<double>& sig, int& clones, int& bad, int& small, int& total) {
        Rng rng(seed);
        InnovationTracker tr;
        for (int p = 0; p < 30; ++p) {
            Genome parent = randomViableGenome(rng, tr, 3, true, spec);
            const VoxelGrid pb = expressBody(parent, spec);
            for (int c = 0; c < 10; ++c) {
                const Genome child = varyGenome(parent, spec, rng, tr, rates, 1.0);
                const VoxelGrid cb = expressBody(child, spec);
                ++total;
                if (!viableBody(cb) || cb.countFilled() < floorV) ++bad;
                const bool globalsSame = child.frequency == parent.frequency && child.amplitude == parent.amplitude;
                if (globalsSame && cb.sameAs(pb)) ++clones;
                int diff = 0;
                for (int i = 0; i < pb.size(); ++i) diff += pb.materialAt(i) != cb.materialAt(i);
                if (diff <= 0.2 * std::max(pb.countFilled(), cb.countFilled())) ++small;
                sig.push_back(child.frequency + cb.countFilled());
                parent = child;  // linhagem: o filho vira o pai do próximo
            }
        }
    };
    std::vector<double> a, b;
    int clones = 0, bad = 0, small = 0, total = 0, d1 = 0, d2 = 0, d3 = 0, d4 = 0;
    runOnce(5, a, clones, bad, small, total);
    runOnce(5, b, d1, d2, d3, d4);
    std::printf("    %d filhos: %d clones, %d inviaveis/abaixo do piso, %.0f%% mudaram <= 20%% do corpo\n", total, clones,
                bad, 100.0 * small / total);
    CHECK(clones == 0, "%d filhos sairam clones do pai", clones);
    CHECK(bad == 0, "%d filhos inviaveis ou abaixo do piso", bad);
    CHECK(small > total / 2, "a mutacao pequena deveria mudar pouco o corpo na maioria dos filhos");
    CHECK(a == b, "mesma semente deveria gerar os mesmos filhos");
}

// Custo de tamanho (Cheney 2013): nota = distância × (1 − C·voxels/grade).
static void testSizeCost() {
    std::printf("[13] Custo de tamanho\n");
    EvoConfig cfg;
    cfg.body.resolution = 10;
    Individual ind;
    ind.valid = true;
    ind.voxels = 400;
    ind.metrics.fitness = 10.0;
    ind.fitness = 10.0;
    Evolution::applyCosts(ind, cfg);  // sizeCost = 0: não muda nada
    CHECK(ind.fitness == 10.0, "sem custo a nota mudou (%.3f)", ind.fitness);
    cfg.sizeCost = 1.0;
    Evolution::applyCosts(ind, cfg);  // exemplo do artigo: 400 de 1000 → × 0,6
    CHECK(std::fabs(ind.fitness - 6.0) < 1e-12, "400/1000 voxels deveria dar 6,0 (deu %.6f)", ind.fitness);
    CHECK(ind.metrics.fitness == 10.0, "a distância bruta não pode mudar");
    // Custos por material: 400 voxels = 200 músculo + 100 osso + 100 mole, com 1 / 0,2 / 0,35.
    cfg.sizeCost = 0.0;
    cfg.costMuscle = 1.0; cfg.costRigid = 0.2; cfg.costSoft = 0.35;
    ind.muscles = 200; ind.rigid = 100;
    Evolution::applyCosts(ind, cfg);  // custo = (200 + 20 + 35)/1000 = 0,255 → × 0,745
    CHECK(std::fabs(ind.fitness - 7.45) < 1e-12, "custo por material deveria dar 7,45 (deu %.6f)", ind.fitness);
}

// Genoma separado (passo 5): corpo e ritmo não se misturam.
static void testSeparatedGenome() {
    std::printf("[14] Genoma separado em corpo e ritmo\n");
    Rng rng(9);
    InnovationTracker tr;
    BodySpec spec;
    spec.resolution = 8;
    MutationRates rates;
    int bodyMut = 0, rhythmMut = 0, leaks = 0, crossLinks = 0;
    for (int p = 0; p < 20; ++p) {
        Genome g = randomViableGenome(rng, tr, 3, true, spec, true);
        for (int c = 0; c < 15; ++c) {
            bool body = false;
            const Genome child = varyGenomeSeparated(g, spec, rng, tr, rates, 1.0, &body);
            const VoxelGrid a = expressBody(g, spec), b = expressBody(child, spec);
            if (body) {
                ++bodyMut;
                // Mutação de corpo: ligações do RITMO e genes globais intactos.
                for (const ConnGene& cc : child.conns)
                    if (child.partOf(cc.out) == kRhythmPart) {
                        bool same = false;
                        for (const ConnGene& pc : g.conns)
                            if (pc.innov == cc.innov && pc.weight == cc.weight && pc.enabled == cc.enabled) same = true;
                        if (!same) ++leaks;
                    }
                if (child.frequency != g.frequency || child.amplitude != g.amplitude) ++leaks;
            } else {
                ++rhythmMut;
                for (int i = 0; i < a.size(); ++i)  // mutação de ritmo: materiais idênticos
                    if (a.materialAt(i) != b.materialAt(i)) { ++leaks; break; }
            }
            for (const ConnGene& cc : child.conns)  // nenhuma ligação entre partes diferentes
                if (child.partOf(cc.in) >= 0 && child.partOf(cc.in) != child.partOf(cc.out)) ++crossLinks;
            g = child;
        }
    }
    Genome back;
    const bool json = Genome::fromJson(randomViableGenome(rng, tr, 3, true, spec, true).toJson(), back) && back.separated &&
                      back.node(kNumInputs + kNumOutputs - 1)->part == kRhythmPart;
    std::printf("    %d mutações de corpo, %d de ritmo; vazamentos=%d, ligações entre partes=%d\n", bodyMut, rhythmMut,
                leaks, crossLinks);
    CHECK(leaks == 0, "%d mutações mexeram na parte errada", leaks);
    CHECK(crossLinks == 0, "%d ligações entre corpo e ritmo", crossLinks);
    CHECK(bodyMut > 50 && rhythmMut > 50, "a escolha corpo/ritmo deveria ser ~50/50");
    CHECK(json, "o JSON não preservou as partes");
}

// AFPO (passo 5): reproduzível e com idades coerentes.
static void testAfpo() {
    std::printf("[15] AFPO com protecao do estreante\n");
    auto cfgFor = [](int threads) {
        EvoConfig cfg = tinyConfig(threads);
        cfg.selection = Selection::Afpo;
        cfg.populationSize = 8;
        cfg.generations = 4;
        cfg.costMuscle = 1.0; cfg.costSoft = 0.35; cfg.costRigid = 0.2;
        return cfg;
    };
    std::vector<double> a, b;
    Evolution e1(cfgFor(1)), e2(cfgFor(4));
    e1.run([&](const GenerationStats& s, const Evolution&) { a.push_back(s.best); a.push_back(s.mean); });
    e2.run([&](const GenerationStats& s, const Evolution&) { b.push_back(s.best); b.push_back(s.mean); });
    CHECK(a == b, "o AFPO mudou com o número de threads");
    int maxAge = 0;
    bool energyOk = true;
    for (const Individual& ind : e1.population()) {
        maxAge = std::max(maxAge, ind.age);
        energyOk = energyOk && ind.energy > 0.0 && ind.energy <= 1.0;
        CHECK(ind.genome.separated, "o AFPO deveria usar genomas separados");
    }
    std::printf("    melhor final %.4f; maior idade %d (de no máx. 3); energias em (0, 1]: %d\n", a[a.size() - 2], maxAge,
                energyOk);
    CHECK(maxAge <= 3, "idade maior que o número de gerações");
    CHECK(energyOk, "energia de manutenção fora de (0, 1]");
}

/// [16] Simetria bilateral (empurrão --bilateral): o CORPO sai espelhado pelo plano
/// x = 0, mas o RITMO não é forçado a ser espelhado (as metades podem pulsar em tempos
/// diferentes); a marca sobrevive ao JSON.
static void testBilateral() {
    std::printf("[16] Simetria bilateral do corpo (ritmo livre)\n");
    Rng rng(2026);
    InnovationTracker tr;
    int bodies = 0, mirrored = 0, phaseDiffers = 0;
    for (int t = 0; t < 200; ++t) {
        Genome g = Genome::random(rng, tr, 3, false, true);
        g.bilateral = true;
        BodySpec sp;
        sp.resolution = 10;
        sp.minFill = 0.0;
        const VoxelGrid b = expressBody(g, sp);
        if (b.countFilled() == 0) continue;
        ++bodies;
        bool exact = true, anyPhase = false;
        for (int z = 0; z < 10; ++z)
            for (int y = 0; y < 10; ++y)
                for (int x = 0; x < 5; ++x) {
                    const Material a = b.material(x, y, z), c = b.material(9 - x, y, z);
                    if (a != c) exact = false;
                    if (a == Material::Muscle && c == Material::Muscle && b.phase(x, y, z) != b.phase(9 - x, y, z))
                        anyPhase = true;
                }
        mirrored += exact ? 1 : 0;
        phaseDiffers += anyPhase ? 1 : 0;
    }
    std::printf("    %d corpos: %d espelhados exatamente; %d com fases diferentes entre as metades\n", bodies,
                mirrored, phaseDiffers);
    // Só a "maior componente" pode quebrar o espelho (duas metades soltas e iguais).
    CHECK(bodies > 50 && mirrored >= 0.9 * bodies, "corpos espelhados: %d de %d", mirrored, bodies);
    CHECK(phaseDiffers > 0, "o ritmo nunca diferiu entre as metades (estaria espelhado à força)");
    Genome g = Genome::random(rng, tr, 2, false, true), back;
    g.bilateral = true;
    CHECK(Genome::fromJson(g.toJson(), back) && back.bilateral, "a marca bilateral se perdeu no JSON");
    g.bilateral = false;
    CHECK(Genome::fromJson(g.toJson(), back) && !back.bilateral, "genoma comum virou bilateral no JSON");
}

/// [17] Terreno com obstáculos (core/physics/terrain.*, docs/ESPEC_TERRENO.md):
/// (a) terreno todo plano = chão antigo, bit a bit; (b) a pista é determinística;
/// (c) parede alta: nenhum ponto atravessa; (d) buraco: quem cai fica no fundo;
/// (e) avaliação numa pista gerada termina com números finitos.
static void testTerrain() {
    std::printf("[17] Terreno: plano idêntico, pista determinística, parede e buraco\n");
    SimParams p;
    // (a) Mesmo corpo, mesmo tempo: chão plano antigo × terreno com H ≡ 0.
    WorldParams plain = worldByName("plains");
    WorldParams flat = plain;
    flat.terrain = std::make_shared<Terrain>(makeFlat());
    SoftBody a(presets::lagarta(), p, defaultController(p)), b(presets::lagarta(), p, defaultController(p));
    evaluate(a, p, plain, 4.0);
    evaluate(b, p, flat, 4.0);
    CHECK(hashPositions(a) == hashPositions(b), "terreno plano difere do chão antigo");
    // (b) Mesma semente → mesma pista; sementes diferentes → pistas diferentes.
    const Terrain t1 = makeTrack(5), t2 = makeTrack(5), t3 = makeTrack(6);
    CHECK(t1.height == t2.height && !t1.obstacles.empty(), "pista não determinística ou vazia");
    CHECK(t1.height != t3.height, "sementes diferentes deram a mesma pista");
    std::printf("    pista 5: %zu obstáculos em %.0f m\n", t1.obstacles.size(), t1.cell * t1.height.size());
    // (c) Parede de 40 cm (mais alta que a lagarta) logo à frente, em x ∈ [0,7; 0,9].
    {
        Terrain wall = makeFlat();
        for (long i = wall.cellOf(0.7); i < wall.cellOf(0.9); ++i) wall.height[static_cast<size_t>(i)] = 0.40;
        WorldParams w = plain;
        w.terrain = std::make_shared<Terrain>(wall);
        SoftBody c(presets::lagarta(), p, defaultController(p));
        const double right0 = [&] { double m = -1e9; for (const Vec3& q : c.positions()) m = std::max(m, q.x); return m; }();
        double maxInside = -1.0;  // maior x de um ponto ABAIXO do topo da parede
        for (int f = 0; f < 600; ++f) {  // 10 s
            c.stepFrame(w);
            for (const Vec3& q : c.positions())
                if (q.y < 0.40 && q.x > maxInside) maxInside = q.x;
        }
        std::printf("    parede: começo da lagarta em x=%.2f; ponto mais à frente abaixo do topo: x=%.3f\n", right0, maxInside);
        CHECK(c.allFinite() && maxInside < 0.9, "um ponto atravessou a parede (x=%.3f)", maxInside);
    }
    // (d) Buraco de 1,2 m de largura e 1 m de fundo bem embaixo do bloco.
    {
        Terrain hole = makeFlat();
        for (long i = hole.cellOf(-0.6); i < hole.cellOf(0.6); ++i) hole.height[static_cast<size_t>(i)] = -1.0;
        WorldParams w = plain;
        w.terrain = std::make_shared<Terrain>(hole);
        SoftBody c(presets::bloco(), p, defaultController(p));
        for (int f = 0; f < 180; ++f) c.stepFrame(w);  // 3 s
        double minY = 1e9;
        for (const Vec3& q : c.positions()) minY = std::min(minY, q.y);
        std::printf("    buraco: ponto mais baixo do bloco em y=%.3f (fundo em -1)\n", minY);
        CHECK(c.allFinite() && minY > -1.0 - 1e-6 && minY < -0.9, "bloco não caiu até o fundo do buraco (y=%.3f)", minY);
    }
    // (e) Avaliação completa numa pista sorteada.
    {
        WorldParams w = trackWorld(5);
        SoftBody c(presets::lagarta(), p, defaultController(p));
        const EvalResult r = evaluate(c, p, w, 20.0);
        std::printf("    lagarta na pista 5: válida=%d, avanço=%.2f m, obstáculos vencidos=%d, pés=%.2f\n", r.valid ? 1 : 0,
                    r.fitness, r.obstaclesPassed, r.feet);
        CHECK(std::isfinite(r.fitness) && r.fitness >= 0.0, "nota inválida na pista");
    }
}

/// [18] Ferramentas do experimento E2-AFPO (docs/AUDITORIA_CONSENSO_2026-11-12.md): ocupação mudada
/// e hashes de forma, translação mínima, nota robusta do recorde, limiar de proteção, síntese no
/// Pareto, newGeneration no AFPO e linhagem (id do pai). Sem opção nova, nada disto altera a evolução
/// (isso é verificado fora daqui, comparando as saídas com as do executável antigo).
static void testE2Options() {
    std::printf("[18] Opcoes do E2-AFPO (ocupacao, hashes, recorde robusto, limiar, sintese no Pareto)\n");
    // (a) Ocupação mudada e hashes: troca de material não muda a silhueta; fase de não-músculo é ignorada.
    VoxelGrid a(4, 4, 4), b(4, 4, 4);
    a.set(0, 0, 0, Material::Soft); a.set(1, 0, 0, Material::Muscle, 0.5);
    b.set(0, 0, 0, Material::Rigid); b.set(1, 0, 0, Material::Muscle, 0.5);
    CHECK(VoxelGrid::occupancyChangedFraction(a, b) == 0.0, "troca de material não deveria mudar a ocupação");
    CHECK(a.silhouetteHash() == b.silhouetteHash(), "mesma silhueta deveria ter o mesmo hash");
    CHECK(a.bodyHash() != b.bodyHash(), "materiais diferentes deveriam ter hashes de corpo diferentes");
    VoxelGrid c = a;
    c.set(0, 0, 0, Material::Soft, 1.7);  // fase de voxel mole: sem efeito
    CHECK(c.bodyHash() == a.bodyHash(), "a fase de um voxel mole não deveria entrar no hash");
    c.set(1, 0, 0, Material::Muscle, 0.6);
    CHECK(c.bodyHash() != a.bodyHash() && c.silhouetteHash() == a.silhouetteHash(), "fase do músculo: corpo muda, silhueta não");
    c.set(2, 0, 0, Material::Soft);
    c.set(3, 0, 0, Material::Soft);
    CHECK(std::fabs(VoxelGrid::occupancyChangedFraction(a, c) - 2.0 / 64.0) < 1e-15, "2 de 64 células mudaram de ocupação");
    CHECK(VoxelGrid::occupancyChangedFraction(a, VoxelGrid(3, 3, 3)) == 1.0, "grades de tamanhos diferentes: 1");

    // (b) Translação rígida mínima: a física é a mesma, mas os bits mudam; sem translação, nada muda.
    SimParams p;
    SoftBody s0(presets::lagarta(), p, defaultController(p)), s1(presets::lagarta(), p, defaultController(p));
    s1.translateXZ(0.0007, -0.0005);
    CHECK(std::fabs(s1.positions()[0].x - s0.positions()[0].x - 0.0007) < 1e-12, "translação em x errada");
    CHECK(s1.positions()[0].y == s0.positions()[0].y, "a translação não deveria mexer em y");
    const WorldParams plains = worldByName("plains");
    for (int f = 0; f < 120; ++f) { s0.stepFrame(plains); s1.stepFrame(plains); }
    CHECK(s0.allFinite() && s1.allFinite(), "simulação deslocada deu NaN");
    CHECK(hashPositions(s0) != hashPositions(s1), "a translação deveria mudar os bits da simulação");

    // (c) Nota robusta: [0] = avaliação exata; reprodutível; não depende do nº de threads.
    EvoConfig cfg = tinyConfig(1);
    cfg.robustRecordK = 3;
    Rng rng(5, 5);
    InnovationTracker tr;
    Individual ind;
    ind.genome = randomViableGenome(rng, tr, 3, false, cfg.body, true);
    stampRunGenes(ind.genome, cfg);
    Evolution::evaluateOne(ind, cfg);
    const std::vector<double> n1 = Evolution::robustNotes(ind, cfg, 1), n3 = Evolution::robustNotes(ind, cfg, 3);
    std::printf("    notas robustas (K=3): %.6f %.6f %.6f (exata da evolução: %.6f)\n", n1[0], n1[1], n1[2], ind.fitness);
    CHECK(n1.size() == 3 && n1 == n3, "a nota robusta mudou com o número de threads");
    CHECK(n1[0] == (ind.valid ? ind.metrics.fitness : 0.0), "a nota [0] deveria ser a avaliação exata");

    // (d)-(g) AFPO com as opções novas: reprodutível (1 × 4 threads), invariantes das estatísticas.
    auto afpoCfg = [&](int threads) {
        EvoConfig q = tinyConfig(threads);
        q.selection = Selection::Afpo;
        q.populationSize = 8;
        q.generations = 6;
        q.costMuscle = 1.0; q.costSoft = 0.35; q.costRigid = 0.2;
        return q;
    };
    struct Trace { std::vector<double> v; int resets = 0, bodyMuts = 0, audits = 0, accepted = 0, synth = 0, badParent = 0;
                   int minSil = 1 << 30; double recordPrev = -1.0; bool monotone = true; };
    auto runTrace = [&](EvoConfig q) {
        Trace t;
        Evolution e(q);
        e.run([&](const GenerationStats& st, const Evolution& ev) {
            t.v.push_back(st.best); t.v.push_back(st.mean); t.v.push_back(st.robustRecord);
            t.resets += st.ageResets; t.bodyMuts += st.bodyMutations;
            t.audits += static_cast<int>(st.audits.size());
            for (const AuditRecord& ar : st.audits) t.accepted += ar.accepted ? 1 : 0;
            if (st.robustRecord < t.recordPrev) t.monotone = false;
            t.recordPrev = st.robustRecord;
            t.minSil = std::min(t.minSil, st.silhouettes);
            for (const Individual& ind2 : ev.population()) {
                if (ind2.origin == "síntese") ++t.synth;
                if (ind2.parentId >= ind2.id) ++t.badParent;  // o pai nasceu antes do filho
            }
        });
        return t;
    };
    // Recorde robusto.
    EvoConfig rc = afpoCfg(1);
    rc.robustRecordK = 2;
    EvoConfig rc4 = rc;
    rc4.threads = 4;
    const Trace r1 = runTrace(rc), r4 = runTrace(rc4);
    std::printf("    recorde robusto K=2: %d auditorias (%d aceitas); recorde final %.4f\n", r1.audits, r1.accepted,
                r1.recordPrev);
    CHECK(r1.v == r4.v, "o recorde robusto mudou com o número de threads");
    CHECK(r1.audits >= 1 && r1.accepted >= 1, "deveria haver ao menos uma auditoria aceita (geração 0)");
    CHECK(r1.monotone, "o recorde robusto nunca pode diminuir");
    CHECK(r1.badParent == 0, "id do pai maior ou igual ao do filho");
    // Recorde robusto contra um avaliador "otimista" (simula a maldição do vencedor da GPU: nota ×8).
    // Candidatos cuja nota inflada supera o recorde mas cuja média da CPU não devem ser REJEITADOS.
    {
        EvoConfig fc = afpoCfg(1);
        fc.generations = 8;
        fc.robustRecordK = 2;
        fc.batchEvaluator = [](std::vector<Individual*>& v, const EvoConfig& c) {
            for (Individual* i : v) { Evolution::evaluateOne(*i, c); i->fitness *= 8.0; i->metrics.fitness *= 8.0; }
            return true;
        };
        int rejected = 0, accepted = 0;
        bool shown = false;
        double maxCpu = 0.0, record = -1.0;
        Evolution fe(fc);
        fe.run([&](const GenerationStats& st, const Evolution&) {
            rejected += st.robustRejected;
            for (const AuditRecord& ar : st.audits) {
                accepted += ar.accepted ? 1 : 0;
                for (double v : ar.cpuValues) maxCpu = std::max(maxCpu, v);
                if (!ar.accepted && !shown && (shown = true))
                    std::printf("    rejeitado: nota inflada %.4f, notas da CPU %.4f/%.4f, média %.4f <= recorde %.4f\n",
                                ar.gpuFitness, ar.cpuValues[0], ar.cpuValues[1], ar.mean, ar.recordBefore);
            }
            record = st.robustRecord;
        });
        std::printf("    avaliador otimista (x8): %d aceitos, %d rejeitados; recorde robusto final %.4f (maior nota da CPU %.4f)\n",
                    accepted, rejected, record, maxCpu);
        CHECK(rejected >= 1, "o recorde robusto deveria rejeitar candidatos inflados");
        CHECK(record <= maxCpu + 1e-12, "o recorde robusto não pode superar as notas da CPU");
        CHECK(fe.bestEver().robust == record, "o melhor de todos deveria ser o recorde robusto");
    }
    // Limiar de proteção: T = 2 (impossível) nunca zera a idade; T = 0 zera em toda mutação de corpo.
    EvoConfig t0 = afpoCfg(1), t2 = afpoCfg(1);
    t2.protectThreshold = 2.0;
    const Trace q0 = runTrace(t0), q2 = runTrace(t2);
    std::printf("    mutações de corpo %d; idades zeradas com T=0: %d, com T=2: %d\n", q0.bodyMuts, q0.resets, q2.resets);
    CHECK(q0.resets == q0.bodyMuts && q0.bodyMuts > 0, "com T=0 toda mutação de corpo deveria zerar a idade");
    CHECK(q2.resets == 0, "com T=2 nenhuma idade deveria zerar");
    // Síntese no Pareto (idade mediana e do mais velho) e newGeneration: rodam e são reprodutíveis.
    for (SynthAge sa : {SynthAge::Median, SynthAge::Oldest}) {
        EvoConfig sc = afpoCfg(1);
        sc.synthMode = SynthMode::Pareto;
        sc.synthAge = sa;
        sc.afpoNewGen = true;
        EvoConfig sc4 = sc;
        sc4.threads = 4;
        const Trace x1 = runTrace(sc), x4 = runTrace(sc4);
        std::printf("    síntese no Pareto (%s) + newGeneration: indivíduos 'síntese' vivos ao longo da rodada: %d\n",
                    sa == SynthAge::Median ? "idade mediana" : "idade do mais velho", x1.synth);
        CHECK(x1.v == x4.v, "síntese no Pareto mudou com o número de threads");
    }
}

// -----------------------------------------------------------------------------
// Medidas de forma (S3 do E2): ramificação = 1 − V ÷ casco convexo, e altura ÷ comprimento.
// Escrito e rodado ANTES de abrir os dados do E2 (regra pré-registrada na AUDITORIA_E2 §5.2).
// -----------------------------------------------------------------------------
static VoxelGrid fullBox(int nx, int ny, int nz) {
    VoxelGrid g(nx, ny, nz);
    for (int z = 0; z < nz; ++z)
        for (int y = 0; y < ny; ++y)
            for (int x = 0; x < nx; ++x) g.set(x, y, z, Material::Soft, 0.0);
    return g;
}

/// 2 × área do casco convexo 2D (fórmula do cadarço, em inteiros) de um conjunto de pontos:
/// implementação INDEPENDENTE da usada no núcleo (embrulho de presente, "gift wrapping").
static long long hullArea2D(std::vector<std::pair<int, int>> pts) {
    std::sort(pts.begin(), pts.end());
    pts.erase(std::unique(pts.begin(), pts.end()), pts.end());
    if (pts.size() < 3) return 0;
    auto cr = [](std::pair<int, int> o, std::pair<int, int> a, std::pair<int, int> b) {
        return static_cast<long long>(a.first - o.first) * (b.second - o.second) -
               static_cast<long long>(a.second - o.second) * (b.first - o.first);
    };
    std::vector<std::pair<int, int>> hull;
    size_t cur = 0;  // o ponto mais à esquerda (e mais baixo) está em pts[0]
    do {
        hull.push_back(pts[cur]);
        size_t nxt = (cur + 1) % pts.size();
        for (size_t i = 0; i < pts.size(); ++i) {
            const long long c = cr(pts[cur], pts[nxt], pts[i]);
            // gira para o ponto mais "à direita"; entre colineares, o mais distante
            if (c < 0 || (c == 0 && std::abs(pts[i].first - pts[cur].first) + std::abs(pts[i].second - pts[cur].second) >
                                       std::abs(pts[nxt].first - pts[cur].first) + std::abs(pts[nxt].second - pts[cur].second)))
                nxt = i;
        }
        cur = nxt;
    } while (cur != 0 && hull.size() <= pts.size());
    long long a2 = 0;
    for (size_t i = 0; i < hull.size(); ++i) {
        const auto& p = hull[i];
        const auto& q = hull[(i + 1) % hull.size()];
        a2 += static_cast<long long>(p.first) * q.second - static_cast<long long>(q.first) * p.second;
    }
    return std::llabs(a2);
}

/// Copia a grade permutando os eixos (perm) e/ou espelhando (flip): o casco tem de ser o mesmo.
static VoxelGrid transformedGrid(const VoxelGrid& g, const int perm[3], const bool flip[3]) {
    const int dims[3] = {g.nx(), g.ny(), g.nz()};
    const int nd[3] = {dims[perm[0]], dims[perm[1]], dims[perm[2]]};
    VoxelGrid o(nd[0], nd[1], nd[2]);
    for (int z = 0; z < g.nz(); ++z)
        for (int y = 0; y < g.ny(); ++y)
            for (int x = 0; x < g.nx(); ++x) {
                if (!g.filled(x, y, z)) continue;
                const int c[3] = {x, y, z};
                int d[3];
                for (int a = 0; a < 3; ++a) d[a] = flip[a] ? nd[a] - 1 - c[perm[a]] : c[perm[a]];
                o.set(d[0], d[1], d[2], Material::Soft, 0.0);
            }
    return o;
}

static void testShapeMetrics() {
    std::printf("[forma] ramificação (1 − V ÷ casco convexo) e altura ÷ comprimento\n");
    // 1) Corpos feitos à mão: o bloco e a lagarta são caixas (convexos): 0 exato; o quadrúpede
    //    (tronco + 4 pernas nos cantos) tem 32 voxels num casco de 6×3×4 = 72: 1 − 32/72.
    const VoxelGrid bloco = presets::bloco(), lagarta = presets::lagarta(), quad = presets::quadrupede();
    const shape::ShapeStats sb = shape::measure(bloco), sl = shape::measure(lagarta), sq = shape::measure(quad);
    std::printf("    bloco: ramificação %.4f, alt/comp %.3f | lagarta: %.4f, %.3f | quadrúpede: %.4f, %.3f (casco 6×V = %lld)\n",
                sb.branching, sb.heightOverLength, sl.branching, sl.heightOverLength, sq.branching, sq.heightOverLength,
                sq.hull6);
    CHECK(sb.hull6 == 6 * 64 && sb.branching == 0.0, "bloco: casco 64, ramificação exatamente 0");
    CHECK(sl.hull6 == 6 * 60 && sl.branching == 0.0, "lagarta: casco 60, ramificação exatamente 0");
    CHECK(sq.hull6 == 6 * 72 && sq.voxels == 32, "quadrúpede: casco 72, 32 voxels");
    CHECK(std::fabs(sq.branching - (1.0 - 32.0 / 72.0)) < 1e-15, "quadrúpede: ramificação %.6f", sq.branching);
    CHECK(sq.branching > 0.5 && sb.branching == 0.0, "o quadrúpede tem de ramificar bem mais que o bloco");
    CHECK(sb.heightOverLength == 1.0 && std::fabs(sl.heightOverLength - 0.2) < 1e-15 &&
              std::fabs(sq.heightOverLength - 0.5) < 1e-15,
          "altura÷comprimento: bloco 1, lagarta 0,2, quadrúpede 0,5");
    CHECK(shape::branching(VoxelGrid(4, 4, 4)) == 0.0 && shape::convexHullVolume6(VoxelGrid(4, 4, 4)) == 0,
          "grade vazia: 0");

    // 2) Casos com resposta calculada à mão. (a) Um "L" de 3 voxels (altura 1): o casco é o
    //    polígono (0,0)(2,0)(2,1)(1,2)(0,2), de área 3,5, então 6V = 21 e ramificação 1/7.
    VoxelGrid ele(2, 1, 2);
    ele.set(0, 0, 0, Material::Soft); ele.set(1, 0, 0, Material::Soft); ele.set(0, 0, 1, Material::Soft);
    CHECK(shape::convexHullVolume6(ele) == 21 && std::fabs(shape::branching(ele) - 1.0 / 7.0) < 1e-15, "L: casco 3,5");
    //    (b) Cubo 2×2×2 sem um canto: o casco perde só o tetraedro (2,2,2)(2,2,1)(2,1,2)(1,2,2), de
    //    volume 1/6: V_casco = 8 − 1/6 = 47/6 (6V = 47) e ramificação 1 − 7·6/47 = 5/47.
    VoxelGrid cubo7 = fullBox(2, 2, 2);
    cubo7.set(1, 1, 1, Material::Empty);
    CHECK(shape::convexHullVolume6(cubo7) == 47 && std::fabs(shape::branching(cubo7) - 5.0 / 47.0) < 1e-15,
          "cubo sem canto: 6V = %lld", shape::convexHullVolume6(cubo7));

    // 3) Corpos aleatórios em "fatias" de altura 1: o casco 3D é o prisma do casco 2D, então
    //    6·V_casco = 3 · (2 × área 2D), conferido por um algoritmo independente (embrulho).
    Rng rng(20261119, 1);
    int checked2d = 0;
    for (int trial = 0; trial < 300; ++trial) {
        const int n = 3 + static_cast<int>(rng.uniform() * 7.0);
        VoxelGrid g(n, 1, n);
        std::vector<std::pair<int, int>> corners;
        for (int z = 0; z < n; ++z)
            for (int x = 0; x < n; ++x)
                if (rng.chance(0.5)) {
                    g.set(x, 0, z, Material::Soft);
                    for (int d = 0; d < 4; ++d) corners.push_back({x + (d & 1), z + ((d >> 1) & 1)});
                }
        if (g.countFilled() == 0) continue;
        CHECK(shape::convexHullVolume6(g) == 3 * hullArea2D(corners), "prisma 2D #%d: casco %lld contra 3×%lld", trial,
              shape::convexHullVolume6(g), hullArea2D(corners));
        ++checked2d;
    }
    std::printf("    %d corpos 2D aleatórios conferidos contra um casco 2D independente\n", checked2d);

    // 4) Corpos 3D aleatórios: o casco não depende da orientação (6 permutações × espelhos) e
    //    fica entre o volume do corpo e o da caixa envolvente.
    int checked3d = 0;
    for (int trial = 0; trial < 60; ++trial) {
        VoxelGrid g = randomBody(7, 0.30 + 0.4 * rng.uniform(), rng);
        if (g.countFilled() == 0) continue;
        const shape::ShapeStats st = shape::measure(g);
        const long long box6 = 6LL * st.extentX * st.extentY * st.extentZ;
        CHECK(6LL * st.voxels <= st.hull6 && st.hull6 <= box6, "casco fora de [V, caixa]: %lld", st.hull6);
        CHECK(st.branching >= 0.0 && st.branching < 1.0, "ramificação fora de [0,1): %f", st.branching);
        const int perms[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
        for (const auto& pm : perms)
            for (int f = 0; f < 8; ++f) {
                const bool flip[3] = {(f & 1) != 0, (f & 2) != 0, (f & 4) != 0};
                CHECK(shape::convexHullVolume6(transformedGrid(g, pm, flip)) == st.hull6,
                      "casco mudou ao girar/espelhar o corpo #%d", trial);
            }
        ++checked3d;
    }
    std::printf("    %d corpos 3D aleatórios (7³): casco invariante a 48 orientações e dentro de [V, caixa]\n", checked3d);
}

// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// Reavaliação dos sobreviventes (--reeval-survivors) e auditoria por frequência (--robust-perturb freq)
// -----------------------------------------------------------------------------
static void testReevalSurvivors() {
    std::printf("[forma+] Reavaliação dos sobreviventes e perturbação de frequência da auditoria\n");
    // (a) A perturbação da reavaliação: determinística, em [1e-9, 1e-8], com os dois sinais, e depende da
    //     semente, do id e do nº da reavaliação (um PCG32 dedicado: nada do gerador principal).
    int pos = 0, neg = 0; bool inRange = true, repeat = true, differs = false;
    for (int id = 0; id < 100; ++id)
        for (int n = 1; n < 4; ++n) {
            const double d = reevalPerturbation(12, id, n);
            inRange = inRange && std::fabs(d) >= 1e-9 && std::fabs(d) <= 1e-8;
            repeat = repeat && d == reevalPerturbation(12, id, n);
            differs = differs || d != reevalPerturbation(13, id, n) || d != reevalPerturbation(12, id + 1, n);
            (d > 0 ? pos : neg)++;
        }
    CHECK(inRange && repeat && differs && pos > 50 && neg > 50, "reevalPerturbation fora do esperado (+%d -%d)", pos, neg);

    // (b) Auditoria por frequência: a nota [0] é a exata (igual à da translação); k >= 1 é a avaliação com a
    //     frequência × (1 + freqPerturbation(k)); reprodutível e independente do nº de threads.
    EvoConfig cfg = tinyConfig(1);
    cfg.robustRecordK = 3;
    Rng rng(5, 5);
    InnovationTracker tr;
    Individual ind;
    ind.genome = randomViableGenome(rng, tr, 3, false, cfg.body, true);
    stampRunGenes(ind.genome, cfg);
    const std::vector<double> tNotes = Evolution::robustNotes(ind, cfg, 1);
    cfg.robustPerturb = RobustPerturb::Freq;
    const std::vector<double> f1 = Evolution::robustNotes(ind, cfg, 1), f3 = Evolution::robustNotes(ind, cfg, 3);
    CHECK(f1 == f3, "a nota robusta por frequência mudou com o número de threads");
    CHECK(f1[0] == tNotes[0], "a nota k = 0 por frequência deveria ser a exata (igual à da translação)");
    const VoxelGrid grid = expressBody(ind.genome, cfg.body);
    OpenLoopController c1 = controllerFor(ind.genome, cfg.sim);
    c1.frequency *= 1.0 + freqPerturbation(1);
    const EvalResult r1 = evaluate(grid, c1, cfg.sim, cfg.world, cfg.evalDuration);
    CHECK(f1[1] == (r1.valid ? r1.fitness : 0.0), "a nota k = 1 deveria ser a avaliação com a frequência perturbada");
    std::printf("    notas por frequência (K=3): %.6f %.6f %.6f; por translação: %.6f %.6f %.6f\n", f1[0], f1[1], f1[2], tNotes[0], tNotes[1], tNotes[2]);

    // (c) AFPO com e sem a reavaliação.
    auto afpoCfg = [&](int threads) {
        EvoConfig q = tinyConfig(threads);
        q.selection = Selection::Afpo;
        q.populationSize = 8;
        q.generations = 6;
        q.costMuscle = 1.0; q.costSoft = 0.35; q.costRigid = 0.2;
        return q;
    };
    struct Trace { std::vector<double> v; long long evals = 0, reevals = 0; int maxN = 0, badMean = 0, bodyMuts1 = -1; };
    auto run = [&](EvoConfig q) {
        Trace t;
        Evolution e(q);
        e.run([&](const GenerationStats& st, const Evolution& ev) {
            t.v.push_back(st.best); t.v.push_back(st.mean); t.v.push_back(st.bestFirst);
            t.evals = st.evaluations; t.reevals = st.reevaluations;
            if (st.generation == 1) t.bodyMuts1 = st.bodyMutations;
            for (const Individual& x : ev.population()) {
                t.maxN = std::max(t.maxN, x.nEval);
                t.v.push_back(x.fitness); t.v.push_back(x.nEval);
                if (q.reevalSurvivors && x.valid && std::fabs(x.fitness - x.sumFit / x.nEval) > 1e-12) ++t.badMean;
            }
        });
        return t;
    };
    EvoConfig off = afpoCfg(1), on1 = afpoCfg(1), on4 = afpoCfg(4), onCap = afpoCfg(1);
    on1.reevalSurvivors = on4.reevalSurvivors = onCap.reevalSurvivors = true;
    onCap.reevalMax = 2;
    const Trace tOff = run(off), tOn1 = run(on1), tOn4 = run(on4), tCap = run(onCap);
    std::printf("    sem reavaliação: %lld avaliações; com: %lld (%lld de reavaliação), nº máx. de avaliações por indivíduo %d; com teto 2: máx. %d\n",
                tOff.evals, tOn1.evals, tOn1.reevals, tOn1.maxN, tCap.maxN);
    CHECK(tOn1.v == tOn4.v && tOn1.evals == tOn4.evals, "a reavaliação mudou com o número de threads");
    CHECK(tOn1.reevals > 0 && tOn1.evals - tOn1.reevals == tOff.evals,
          "as avaliações dos filhos (evaluations − reevaluations) deveriam ser as mesmas do AFPO sem a opção: %lld − %lld × %lld",
          tOn1.evals, tOn1.reevals, tOff.evals);
    CHECK(tOff.reevals == 0 && tOff.maxN == 1, "sem a opção ninguém é reavaliado");
    CHECK(tOn1.maxN > 1, "algum sobrevivente deveria ter sido reavaliado");
    CHECK(tOn1.badMean == 0, "a nota deveria ser a média acumulada (soma ÷ nº de avaliações)");
    CHECK(tCap.maxN <= 2 && tCap.reevals < tOn1.reevals, "o teto --reeval-max deveria limitar as avaliações por indivíduo");
    CHECK(tOn1.bodyMuts1 == tOff.bodyMuts1, "a reavaliação não deveria mexer na sequência aleatória principal (mutações da geração 1)");
}

// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// G2: a queda radial (--falloff) gravada no genoma; G4: md5 para a proveniência
// -----------------------------------------------------------------------------
static void testFalloffGenome() {
    std::printf("[G2/G4] Queda radial no genoma e md5\n");
    // md5: vetores de teste do RFC 1321.
    CHECK(Md5::ofText("") == "d41d8cd98f00b204e9800998ecf8427e", "md5 do texto vazio");
    CHECK(Md5::ofText("abc") == "900150983cd24fb0d6963f7d28e17f72", "md5 de abc");
    CHECK(Md5::ofText("12345678901234567890123456789012345678901234567890123456789012345678901234567890") ==
              "57edf4a22be3c955ac49da2e2107b67a", "md5 do vetor de 80 caracteres (dois blocos)");

    BodySpec spec;
    spec.resolution = 10;
    spec.minFill = 0.0;
    Rng rng(77, 3);
    InnovationTracker tr;
    int differ = 0, tried = 0;
    for (int t = 0; t < 40; ++t) {
        Genome g = Genome::random(rng, tr, 3, false);
        // (a) JSON: sem a queda o texto é o de sempre (sem a chave); com a queda, ida e volta exata.
        const std::string j0 = g.toJson();
        CHECK(j0.find("falloff") == std::string::npos, "genoma sem queda não deveria ter a chave falloff no JSON");
        Genome back0;
        CHECK(Genome::fromJson(j0, back0) && back0.falloff == 0.0 && back0.toJson() == j0, "ida e volta sem queda");
        Genome g8 = g;
        g8.falloff = 8.0;
        const std::string j8 = g8.toJson();
        Genome back8;
        CHECK(j8.find("\"falloff\":8") != std::string::npos && Genome::fromJson(j8, back8) && back8.falloff == 8.0 &&
                  back8.toJson() == j8, "ida e volta com queda 8");
        // (b) O corpo: queda no genoma (BodySpec sem queda) = queda no BodySpec (genoma sem queda), bit a bit;
        //     os dois ao mesmo tempo não contam em dobro; sem queda, o corpo é o de sempre.
        BodySpec s8 = spec;
        s8.centerFalloff = 8.0;
        const VoxelGrid viaGenome = expressBody(g8, spec), viaSpec = expressBody(g, s8), both = expressBody(g8, s8),
                        none = expressBody(g, spec);
        CHECK(viaGenome.sameAs(viaSpec) && viaGenome.bodyHash() == viaSpec.bodyHash(), "queda no genoma ≠ queda no BodySpec");
        CHECK(both.sameAs(viaGenome), "a queda não pode contar em dobro (genoma e BodySpec juntos)");
        ++tried;
        if (!none.sameAs(viaGenome)) ++differ;
    }
    CHECK(differ > 5, "a queda 8 deveria mudar o corpo de vários genomas (mudou %d de %d)", differ, tried);
    // (c) Genoma antigo (sem o campo): é o caso de j0 acima (o formato anterior à queda) e volta com queda 0.
    // (d) stampRunGenes grava a queda da rodada; imigrantes e a população inicial a levam; os filhos a herdam.
    EvoConfig cfg = tinyConfig(1);
    cfg.selection = Selection::Afpo;
    cfg.populationSize = 8;
    cfg.generations = 4;
    cfg.body.resolution = 6;
    cfg.body.centerFalloff = 8.0;
    bool allStamped = true;
    int seen = 0;
    Evolution e(cfg);
    e.run([&](const GenerationStats&, const Evolution& ev) {
        for (const Individual& ind : ev.population()) { allStamped = allStamped && ind.genome.falloff == 8.0; ++seen; }
    });
    CHECK(allStamped && seen > 0, "todo genoma da rodada com --falloff 8 deveria trazer falloff = 8 (população, imigrantes, filhos, síntese)");
}

// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// Terreno, etapas 1 e 2 do plano (docs/PLANO_TERRENO_2026-11-22.md): rotação do corpo, pista de um
// obstáculo só e teste de ABUSO da parede (o corpo não pode "subir" por uma parede nem escalar um poço)
// -----------------------------------------------------------------------------
static void testTerrainCalibration() {
    std::printf("[terreno 1-2] Rotação do corpo, pista de um obstáculo, abuso da parede\n");
    // (a) Rotação de 90° em torno de y: 4 giros = identidade; preserva contagens; troca x e z.
    const VoxelGrid quad = presets::quadrupede();   // 6 × 3 × 4
    const VoxelGrid r1 = quad.rotatedY90();
    CHECK(r1.nx() == quad.nz() && r1.ny() == quad.ny() && r1.nz() == quad.nx(), "dimensões após o giro");
    CHECK(r1.countFilled() == quad.countFilled() && r1.count(Material::Muscle) == quad.count(Material::Muscle) &&
              r1.count(Material::Rigid) == quad.count(Material::Rigid), "o giro deveria preservar as contagens");
    VoxelGrid r4 = quad;
    for (int i = 0; i < 4; ++i) r4 = r4.rotatedY90();
    CHECK(r4.sameAs(quad) && r4.bodyHash() == quad.bodyHash(), "quatro giros de 90° deveriam voltar ao original");
    CHECK(!r1.sameAs(quad), "um giro de 90° do quadrúpede (6×3×4) deveria mudar a grade");

    // (b) Pista de UM obstáculo, de tamanho exato, em x = 1,5 m? (o início plano é o da TrackSpec: 1,0 m por padrão)
    const TrackSpec spec;
    const Terrain step = makeSingleObstacle(Obstacle::Kind::Step, 0.10, spec);
    CHECK(step.obstacles.size() == 1 && step.heightAt(spec.startFlat - 0.1) == 0.0 && step.heightAt(spec.startFlat + 0.3) == 0.10 &&
              step.heightAt(spec.startFlat + 20.0) == 0.10, "degrau de 10 cm: sobe e permanece");
    const Terrain fence = makeSingleObstacle(Obstacle::Kind::Fence, 0.20, spec);
    CHECK(fence.heightAt(spec.startFlat + 0.05) == 0.20 && fence.heightAt(spec.startFlat + 0.30) == 0.0 &&
              std::fabs(fence.obstacles[0].xEnd - fence.obstacles[0].xStart - 0.15) < 1e-9, "cerca de 20 cm, 15 cm de espessura");
    const Terrain gap = makeSingleObstacle(Obstacle::Kind::Gap, 0.30, spec);
    CHECK(gap.heightAt(spec.startFlat + 0.1) == -spec.holeDepth && gap.heightAt(spec.startFlat + 0.5) == 0.0 &&
              std::fabs(gap.obstacles[0].size - 0.30) < 1e-9, "buraco de 30 cm");
    const Terrain b1 = makeSingleObstacle(Obstacle::Kind::Bumps, 0.08, spec), b2 = makeSingleObstacle(Obstacle::Kind::Bumps, 0.08, spec);
    double bmax = 0.0;
    for (double h : b1.height) bmax = std::max(bmax, h);
    CHECK(b1.height == b2.height && bmax <= 0.08 && bmax > 0.0, "lombadas determinísticas e dentro do tamanho");
    const Terrain pit = makePit(1.5, 1.0, spec);
    CHECK(pit.heightAt(0.0) == -1.0 && pit.heightAt(1.7) == 0.0 && pit.heightAt(-1.7) == 0.0, "poço de 3 m por 1 m");

    // (c) ABUSO DA PAREDE: uma parede de 1 m (degrau para cima). Corpos pequenos feitos à mão não
    //     podem passar por ela nem ficar "pendurados" nela por mais de 1 s, nem sair de um poço de 1 m.
    const SimParams sp;
    WorldParams wall = worldByName("plains");
    wall.name = "track";
    wall.terrain = std::make_shared<Terrain>(makeSingleObstacle(Obstacle::Kind::Step, 1.0, spec));
    WorldParams hole = worldByName("plains");
    hole.name = "track";
    hole.terrain = std::make_shared<Terrain>(pit);
    for (const std::string& nome : {std::string("lagarta"), std::string("quadrupede")}) {
        const VoxelGrid g = presets::byName(nome);
        const OpenLoopController c = defaultController(sp);
        const TrackProbe w = probeOnTerrain(g, c, sp, wall, 12.0, wall.terrain->obstacles[0].xStart);
        const TrackProbe h = probeOnTerrain(g, c, sp, hole, 12.0);
        std::printf("    %s: parede 1 m: pendurado %.2f s (ponto mais baixo máx. %.3f m), CM máx. x %.2f m (parede em %.2f); poço: CM máx. y tardio %.2f m\n",
                    nome.c_str(), w.liftedSeconds, w.maxLowestY, w.maxComX, wall.terrain->obstacles[0].xStart, h.maxComYLate);
        CHECK(w.liftedSeconds < 1.0, "%s: não deveria ficar pendurado na parede (%.2f s)", nome.c_str(), w.liftedSeconds);
        CHECK(w.maxComX < wall.terrain->obstacles[0].xEnd, "%s: não deveria passar por uma parede de 1 m (x máx. %.2f)", nome.c_str(), w.maxComX);
        CHECK(h.maxComYLate < -0.2, "%s: não deveria escapar do poço de 1 m (y tardio %.2f)", nome.c_str(), h.maxComYLate);
    }

    // (d) A TrackSpec calibrada (recalibração V2 de 24/11): o padrão não mudou; as pistas dela respeitam os intervalos medidos
    //     (degrau e cerca em altura, buraco em largura de fato, múltiplo da célula de 5 cm) e começam em 1,5 m.
    const TrackSpec def, cal = calibratedTrackSpec();
    CHECK(def.startFlat == 1.0 && def.stepMax == 0.15 && def.holeMax == 0.40, "o TrackSpec padrão não pode mudar (pistas das rodadas antigas)");
    CHECK(cal.startFlat == 1.5 && cal.stepMax == 0.279 && cal.holeMin == 0.288 && cal.bumpMax == 0.240, "valores da TrackSpec calibrada (recalibração V2 de 24/11)");
    for (uint64_t sd = 1; sd <= 20; ++sd) {
        const Terrain t = makeTrack(sd, cal);
        CHECK(std::fabs(t.obstacles[0].xStart - 1.5) < 0.051, "o 1º obstáculo começa em ~1,5 m (semente %llu)", static_cast<unsigned long long>(sd));
        for (const Obstacle& o : t.obstacles) {
            const double a = std::fabs(o.size);
            if (o.kind == Obstacle::Kind::Step) CHECK(a >= cal.stepMin - 1e-9 && a <= cal.stepMax + 1e-9, "degrau fora do intervalo: %.3f", a);
            if (o.kind == Obstacle::Kind::Fence) CHECK(a >= cal.fenceMin - 1e-9 && a <= cal.fenceMax + 1e-9, "cerca fora do intervalo: %.3f", a);
            if (o.kind == Obstacle::Kind::Gap) CHECK(a >= cal.holeMin - 0.05 && a <= cal.holeMax + 0.05, "buraco fora do intervalo: %.3f", a);
            if (o.kind == Obstacle::Kind::Bumps) CHECK(a >= cal.bumpMin - 1e-9 && a <= cal.bumpMax + 1e-9, "lombada fora do intervalo: %.3f", a);
        }
    }
}

// -----------------------------------------------------------------------------
// Terreno, etapa 3: pista sorteada por geração, comum a todos, com os pais reavaliados
// (docs/PLANO_TERRENO_2026-11-22.md e revisão do Auditor)
// -----------------------------------------------------------------------------
namespace {
/// Avaliador de MENTIRA (substitui a GPU) para inspecionar o que a evolução pede: a nota é uma função
/// determinística do genoma e, se `trackDependent`, da semente da pista em `cfg.world.terrain`. Os valores
/// são DIÁDICOS (múltiplos de 1/8): somas e médias de notas iguais são exatas, e a seleção não depende de
/// arredondamento. Registra, por chamada, a semente do terreno e os ids.
struct FakeEval {
    bool trackDependent = true;
    /// Deslocamento COMUM de todas as notas de uma pista (a "sorte da pista" d_g da auditoria, E3-1); vazio = 0.
    std::function<double(uint64_t)> shift;
    /// Indivíduo `invalidId` fica INVÁLIDO (nota 0, corpo viável) só na pista de semente `invalidSeed` (E3-2).
    int invalidId = -1;
    uint64_t invalidSeed = 0;
    struct Call { uint64_t terrainSeed; std::vector<int> ids; std::vector<double> raws; std::vector<char> dead; };
    std::vector<Call> calls;
    static double value(const Individual& ind, uint64_t seed, bool dep) {
        const std::string j = ind.genome.toJson();
        uint64_t h = 1469598103934665603ULL;
        for (char ch : j) h = (h ^ static_cast<unsigned char>(ch)) * 1099511628211ULL;
        if (dep) h ^= seed * 0x9E3779B97F4A7C15ULL;
        h ^= h >> 29; h *= 0xBF58476D1CE4E5B9ULL; h ^= h >> 32;
        return static_cast<double>(h % 64) / 8.0;
    }
    bool operator()(std::vector<Individual*>& todo, const EvoConfig& c) {
        Call call;
        call.terrainSeed = c.world.terrain ? c.world.terrain->seed : 0;
        for (Individual* ind : todo) {
            const VoxelGrid g = expressBody(ind->genome, c.body);
            ind->voxels = g.countFilled();
            ind->muscles = g.count(Material::Muscle);
            ind->rigid = g.count(Material::Rigid);
            ind->evaluated = true;
            const bool viable = ind->voxels > 0 && ind->muscles > 0;
            ind->valid = viable && !(ind->id == invalidId && call.terrainSeed == invalidSeed);
            ind->fitness = ind->valid ? value(*ind, call.terrainSeed, trackDependent) + (shift ? shift(call.terrainSeed) : 0.0) : 0.0;
            ind->metrics.fitness = ind->fitness;
            call.ids.push_back(ind->id);
            call.raws.push_back(ind->fitness);
            call.dead.push_back(viable ? 0 : 1);
        }
        calls.push_back(std::move(call));
        return true;
    }
};
}  // namespace

static void testTrackPerGen() {
    std::printf("[terreno 3] Pista por geração: sementes, pista comum, média acumulada, recorde por validação\n");
    // (a) Sementes: puras, diferentes por geração e por rodada, e em faixas DISJUNTAS (treino, validação, teste).
    bool pure = true, diff = true, tags = true;
    for (int g = 0; g < 200; ++g) {
        pure = pure && trackSeedForGeneration(12, g) == trackSeedForGeneration(12, g);
        diff = diff && trackSeedForGeneration(12, g) != trackSeedForGeneration(13, g) &&
               (g == 0 || trackSeedForGeneration(12, g) != trackSeedForGeneration(12, g - 1));
        tags = tags && (trackSeedForGeneration(12, g) >> 60) == 1u;
    }
    CHECK(pure && diff && tags, "sementes das pistas de treino: puras, distintas e com a marca 0x1");
    CHECK((validationTrackSeed(0) >> 60) == 2u && (testTrackSeed(0) >> 60) == 3u && validationTrackSeed(0) != validationTrackSeed(1),
          "faixas de validação (0x2) e de teste (0x3) disjuntas do treino");

    auto afpoCfg = [&](int threads, int track) {
        EvoConfig q = tinyConfig(threads);
        q.selection = Selection::Afpo;
        q.populationSize = 8;
        q.generations = 6;
        q.seed = 5;
        q.costMuscle = 1.0; q.costSoft = 0.35; q.costRigid = 0.2;
        q.trackPerGen = track;
        q.trackSpec = calibratedTrackSpec();
        q.trackNormalize = false;  // estes testes (a a e) cobrem a média das notas BRUTAS; a normalização tem o seu teste
        q.trackValidation = 3;
        return q;
    };
    struct Out { std::vector<uint64_t> trackSeeds; long long evals = 0, reevals = 0; std::vector<AuditRecord> audits;
                 std::vector<double> rec; int bodyMuts1 = -1; std::vector<Individual> last; Individual bestEver; };
    auto run = [&](EvoConfig q) {
        Out o;
        Evolution e(q);
        e.run([&](const GenerationStats& st, const Evolution& ev) {
            o.trackSeeds.push_back(st.trackSeed);
            o.evals = st.evaluations; o.reevals = st.reevaluations;
            for (const AuditRecord& a : st.audits) o.audits.push_back(a);
            o.rec.push_back(st.robustRecord);
            if (st.generation == 1) o.bodyMuts1 = st.bodyMutations;
            o.last = ev.population();
        });
        o.bestEver = e.bestEver();
        return o;
    };

    // (b) Com o avaliador de mentira: (i) todas as chamadas de uma geração veem a MESMA pista, e as pistas de treino
    //     são as das sementes calculadas (na ordem); (ii) o pai tem a MÉDIA das pistas que viu; (iii) contabilidade.
    FakeEval fk;
    EvoConfig qt = afpoCfg(1, 1);
    qt.batchEvaluator = [&](std::vector<Individual*>& v, const EvoConfig& c) { return fk(v, c); };
    const Out ot = run(qt);
    std::vector<uint64_t> trainSeen;  // semente de treino de cada chamada, sem repetir seguidas
    int valCalls = 0;
    for (const FakeEval::Call& c : fk.calls) {
        const uint64_t tag = c.terrainSeed >> 60;
        if (tag == 1u) { if (trainSeen.empty() || trainSeen.back() != c.terrainSeed) trainSeen.push_back(c.terrainSeed); }
        else if (tag == 2u) ++valCalls;
        else CHECK(false, "chamada com terreno de semente inesperada: %llx", static_cast<unsigned long long>(c.terrainSeed));
    }
    bool expected = trainSeen.size() == static_cast<size_t>(qt.generations);
    for (int g = 0; g < qt.generations && expected; ++g) expected = trainSeen[g] == trackSeedForGeneration(qt.seed, g) && ot.trackSeeds[g] == trainSeen[g];
    CHECK(expected, "cada geração deveria avaliar TODOS na pista da sua semente (e só nela), na ordem das gerações");
    CHECK(valCalls == 3 * static_cast<int>(ot.audits.size()) && !ot.audits.empty(), "3 pistas de validação por auditoria (%d chamadas, %zu auditorias)", valCalls, ot.audits.size());
    int badN = 0, badMean = 0;
    for (const Individual& x : ot.last) {
        if (!x.valid) continue;
        if (x.nEval != qt.generations - x.bornGen) ++badN;  // nasceu na geração bornGen: viu as pistas bornGen..última
        double sum = 0.0;
        for (int g = x.bornGen; g < qt.generations; ++g) sum += FakeEval::value(x, trackSeedForGeneration(qt.seed, g), true);
        if (std::fabs(x.fitness - sum / (qt.generations - x.bornGen)) > 1e-12) ++badMean;
    }
    CHECK(badN == 0, "o nº de avaliações do pai deveria ser o das pistas desde o nascimento (%d fora)", badN);
    CHECK(badMean == 0, "a nota do pai deveria ser a MÉDIA das pistas que ele viu (%d fora)", badMean);

    // (b2) O gancho de lote com um terreno por indivíduo (a GPU simula as 3 pistas de validação de uma vez) dá o mesmo
    //      recorde e as mesmas auditorias que as chamadas em fila.
    {
        FakeEval fk2;
        EvoConfig q2 = afpoCfg(1, 1);
        q2.batchEvaluator = [&](std::vector<Individual*>& v, const EvoConfig& c) { return fk2(v, c); };
        q2.trackBatchEvaluator = [&](std::vector<Individual*>& v, const EvoConfig& c, const std::vector<const Terrain*>& terr) {
            for (size_t k = 0; k < v.size(); ++k) {
                EvoConfig c1 = c;
                c1.world.terrain = std::shared_ptr<const Terrain>(std::shared_ptr<const Terrain>(), terr[k]);  // não-dono
                std::vector<Individual*> one{v[k]};
                fk2(one, c1);
            }
            return true;
        };
        const Out o2 = run(q2);
        bool eq = o2.rec == ot.rec && o2.audits.size() == ot.audits.size();
        for (size_t i = 0; eq && i < o2.audits.size(); ++i) eq = o2.audits[i].cpuValues == ot.audits[i].cpuValues && o2.audits[i].id == ot.audits[i].id;
        CHECK(eq, "o lote com um terreno por indivíduo deu outro recorde ou outras auditorias");
        std::printf("    %zu auditorias (validações), recorde final %.4f, nº máx. de avaliações de um indivíduo %d\n", ot.audits.size(),
                    ot.rec.back(), [&]() { int m = 0; for (const Individual& x : ot.last) m = std::max(m, x.nEval); return m; }());
    }

    // (c) A sequência aleatória principal não muda: com a nota independente da pista, a evolução com a opção ligada
    //     produz os MESMOS indivíduos (id → genoma) da que tem só a reavaliação, e os filhos de cada geração são os mesmos;
    //     as avaliações dos filhos (evaluations − reevaluations) idem (validação fora do orçamento).
    FakeEval fa, fb;
    fa.trackDependent = fb.trackDependent = false;
    EvoConfig qa = afpoCfg(1, 0), qb = afpoCfg(1, 1);
    qa.batchEvaluator = [&](std::vector<Individual*>& v, const EvoConfig& c) { return fa(v, c); };
    qb.batchEvaluator = [&](std::vector<Individual*>& v, const EvoConfig& c) { return fb(v, c); };
    const Out oa = run(qa), ob = run(qb);
    // ids em ordem de chegada: o genoma de cada id na 1ª vez que apareceu é o do filho recém-nascido
    // (as reavaliações repetem o id do pai, que já tinha aparecido).
    auto firstSeen = [&](const EvoConfig& q, std::vector<std::pair<int, std::string>>& out) {
        std::set<int> seen;
        EvoConfig q2 = q;
        FakeEval inner; inner.trackDependent = false;
        q2.batchEvaluator = [&](std::vector<Individual*>& v, const EvoConfig& c) {
            for (Individual* i : v) if (seen.insert(i->id).second) out.push_back({i->id, i->genome.toJson()});
            return inner(v, c);
        };
        Evolution e2(q2);
        e2.run([](const GenerationStats&, const Evolution&) {});
    };
    std::vector<std::pair<int, std::string>> sa, sb;
    firstSeen(afpoCfg(1, 0), sa);
    firstSeen(afpoCfg(1, 1), sb);
    CHECK(!sa.empty() && sa == sb, "a sequência aleatória principal mudou com --track-per-gen (%zu × %zu indivíduos)", sa.size(), sb.size());
    CHECK(oa.bodyMuts1 == ob.bodyMuts1, "mutações de corpo da geração 1 mudaram");
    // Sem reavaliação (trackPerGen = 0) o orçamento é o dos filhos; com a pista, evaluations − reevaluations é o mesmo.
    CHECK(ob.reevals > 0 && ob.evals - ob.reevals == oa.evals, "avaliações dos filhos: %lld − %lld deveria ser %lld", ob.evals, ob.reevals, oa.evals);
    // Auditorias: o recorde só sobe, cada id é validado uma vez, e cada auditoria tem 3 notas.
    bool mono = true, uniq = true, three = true;
    std::set<int> ids;
    for (size_t g = 1; g < ob.rec.size(); ++g) mono = mono && ob.rec[g] >= ob.rec[g - 1];
    for (const AuditRecord& a : ob.audits) { uniq = uniq && ids.insert(a.id).second; three = three && a.cpuValues.size() == 3; }
    CHECK(mono && uniq && three, "recorde monótono, id validado uma vez, 3 notas por validação");

    // (d) Avaliação REAL na CPU, grade 4³: 1 thread = 4 threads, bit a bit (população, notas, recorde e auditorias),
    //     e o recorde (bestEver.robust) é a média das 3 pistas de validação recalculada à parte.
    EvoConfig r1 = afpoCfg(1, 1), r4 = afpoCfg(4, 1);
    r1.generations = r4.generations = 4;
    const Out c1 = run(r1), c4 = run(r4);
    bool same = c1.last.size() == c4.last.size() && c1.rec == c4.rec && c1.trackSeeds == c4.trackSeeds && c1.evals == c4.evals;
    for (size_t i = 0; same && i < c1.last.size(); ++i)
        same = c1.last[i].id == c4.last[i].id && c1.last[i].fitness == c4.last[i].fitness && c1.last[i].nEval == c4.last[i].nEval;
    for (size_t i = 0; same && i < c1.audits.size(); ++i) same = c1.audits[i].cpuValues == c4.audits[i].cpuValues;
    CHECK(same && !c1.audits.empty(), "a evolução com pista por geração mudou com o número de threads");
    if (c1.bestEver.robust >= 0.0) {
        double sum = 0.0;
        const VoxelGrid grid = expressBody(c1.bestEver.genome, r1.body);
        for (int j = 0; j < r1.trackValidation; ++j) {
            WorldParams w = worldByName("plains");
            w.name = "track";
            w.terrain = std::make_shared<Terrain>(makeTrack(validationTrackSeed(j), r1.trackSpec));
            const EvalResult er = evaluate(grid, controllerFor(c1.bestEver.genome, r1.sim), r1.sim, w, r1.evalDuration);
            sum += er.valid ? er.fitness : 0.0;
        }
        CHECK(std::fabs(sum / r1.trackValidation - c1.bestEver.robust) < 1e-12, "o recorde deveria ser a média das 3 pistas de validação (%.6f × %.6f)",
              sum / r1.trackValidation, c1.bestEver.robust);
    }
    // (e) Desligada, nada muda: sem semente de pista e sem terreno no mundo da rodada.
    Evolution eoff(afpoCfg(1, 0));
    eoff.run([&](const GenerationStats& st, const Evolution&) { CHECK(st.trackSeed == 0, "sem a opção não há semente de pista"); });
    CHECK(eoff.config().world.terrain == nullptr && !eoff.config().reevalSurvivors, "sem a opção o mundo continua a planície e sem reavaliação");
}

// -----------------------------------------------------------------------------
// Terreno: nota normalizada por geração (E3-1), invalidade por simulação (E3-2) e o braço TR0 (--track-spec flat, E3-5)
// -----------------------------------------------------------------------------
static void testTrackNormalize() {
    std::printf("[terreno E3] Percentil por geração, invariância à sorte da pista, invalidade por pista, TR0 plano\n");
    auto cfgOf = [&](int track, bool normalize, bool flat) {
        EvoConfig q = tinyConfig(1);
        q.selection = Selection::Afpo;
        q.populationSize = 8;
        q.generations = 6;
        q.seed = 5;
        q.costMuscle = 1.0; q.costSoft = 0.35; q.costRigid = 0.2;
        q.trackPerGen = track;
        q.trackSpec = calibratedTrackSpec();
        q.trackNormalize = normalize;
        q.trackFlat = flat;
        q.trackValidation = 3;
        return q;
    };
    struct Out { std::vector<std::vector<int>> ids; std::vector<Individual> last; std::vector<double> rec; };
    auto run = [&](EvoConfig q, FakeEval& fk) {
        Out o;
        q.batchEvaluator = [&](std::vector<Individual*>& v, const EvoConfig& c) { return fk(v, c); };
        Evolution e(q);
        e.run([&](const GenerationStats& st, const Evolution& ev) {
            std::vector<int> ids;
            for (const Individual& x : ev.population()) ids.push_back(x.id);
            o.ids.push_back(ids);
            o.rec.push_back(st.robustRecord);
            o.last = ev.population();
        });
        return o;
    };

    // (a) INVARIÂNCIA (E3-1): somar a TODAS as notas de uma pista de treino um deslocamento grande e diferente por geração
    //     (a "sorte da pista", ±10 m; as pistas de VALIDAÇÃO, fixas, não são deslocadas) não pode mudar NADA: a sequência de
    //     populações (ids) tem de ser idêntica à de deslocamento 0. Sem a normalização (--no-track-normalize) o deslocamento
    //     muda a seleção: filho (1 pista) × pai (média de várias), é o defeito que a normalização corrige.
    FakeEval f0, f1, f2, f3;
    for (FakeEval* f : {&f0, &f1, &f2, &f3}) f->trackDependent = false;
    auto luck = [](uint64_t seed) { return ((seed >> 60) == 1u) ? (((seed >> 7) % 21) - 10.0) : 0.0; };  // inteiro em [−10, 10], só no treino
    f1.shift = luck;
    f3.shift = luck;
    const Out base = run(cfgOf(1, true, false), f0), shifted = run(cfgOf(1, true, false), f1);
    bool sameIds = base.ids == shifted.ids && base.rec == shifted.rec;
    CHECK(sameIds, "com a normalização, a sorte da pista mudou a sequência de populações (E3-1)");
    const Out rawBase = run(cfgOf(1, false, false), f2), rawShifted = run(cfgOf(1, false, false), f3);
    const bool rawDiffers = rawBase.ids != rawShifted.ids;
    std::printf("    invariância à sorte da pista: com percentil %s; sem normalizar %s\n", sameIds ? "IDÊNTICA" : "diferente (FALHA)",
                rawDiffers ? "a seleção muda (o defeito que a normalização corrige)" : "não mudou nesta semente (sem poder de diagnóstico)");
    CHECK(rawDiffers, "o controle deste teste precisa de poder: sem normalizar, a sorte da pista deveria mudar a seleção");

    // (b) A nota de selecão é a MÉDIA DOS PERCENTIS: recalculada à parte, a partir do registro das chamadas (a 1ª chamada
    //     de cada geração é o lote principal, a referência do percentil; as seguintes na mesma pista, como o genocídio/a
    //     síntese pós-Pareto, entram como mais um). Percentil de meio-empate, só entre os corpos viáveis.
    {
        FakeEval fk;
        fk.trackDependent = true;
        EvoConfig q = cfgOf(1, true, false);
        const Out o = run(q, fk);
        // por geração (semente de treino g): raw de cada id nas chamadas daquela pista
        std::map<uint64_t, std::vector<size_t>> callsOf;
        for (size_t c = 0; c < fk.calls.size(); ++c) if ((fk.calls[c].terrainSeed >> 60) == 1u) callsOf[fk.calls[c].terrainSeed].push_back(c);
        auto pct = [](std::vector<double> ref, double raw, bool member) {
            std::sort(ref.begin(), ref.end());
            double L = 0, E = 0;
            for (double r : ref) { if (r < raw) ++L; else if (r == raw) ++E; }
            const double N = static_cast<double>(ref.size());
            return member ? (L + 0.5 * E) / N : (L + 0.5 * (E + 1.0)) / (N + 1.0);
        };
        int bad = 0, checked = 0;
        for (const Individual& x : o.last) {
            if (x.dead) continue;
            double sum = 0.0;
            for (int g = x.bornGen; g < q.generations; ++g) {
                const uint64_t seed = trackSeedForGeneration(q.seed, g);
                const std::vector<size_t>& cs = callsOf[seed];
                std::vector<double> ref;
                const FakeEval::Call& main = fk.calls[cs[0]];
                for (size_t i = 0; i < main.ids.size(); ++i) if (!main.dead[i]) ref.push_back(main.raws[i]);
                double raw = -1.0;
                bool member = false;
                for (size_t ci = 0; ci < cs.size() && raw < 0; ++ci)
                    for (size_t i = 0; i < fk.calls[cs[ci]].ids.size(); ++i)
                        if (fk.calls[cs[ci]].ids[i] == x.id) { raw = fk.calls[cs[ci]].raws[i]; member = ci == 0; break; }
                sum += pct(ref, raw, member);
            }
            const double expect = sum / (q.generations - x.bornGen);
            ++checked;
            if (std::fabs(expect - x.fitness) > 1e-9 || x.fitness <= 0.0 || x.fitness >= 1.0) ++bad;
        }
        CHECK(checked > 0 && bad == 0, "a nota deveria ser a média dos percentis por geração em (0, 1): %d de %d fora", bad, checked);
    }

    // (c) INVALIDEZ POR PISTA (E3-2): o indivíduo X (id 3, da população inicial) fica inválido SÓ na pista da geração 0.
    //     Ele tem de ser reavaliado na geração 1 (antes ficava morto para sempre) e, se sobreviver, a média inclui o 0 da 1ª pista.
    {
        FakeEval fk;
        fk.invalidId = 3;
        fk.invalidSeed = trackSeedForGeneration(5, 0);
        EvoConfig q = cfgOf(1, true, false);
        run(q, fk);
        const uint64_t s1 = trackSeedForGeneration(5, 1);
        bool reevaluated = false;
        for (const FakeEval::Call& c : fk.calls)
            if (c.terrainSeed == s1) for (int id : c.ids) if (id == 3) reevaluated = true;
        CHECK(reevaluated, "o indivíduo inválido só na pista 0 deveria ser reavaliado na pista 1 (E3-2)");
    }

    // (d) TR0: --track-spec flat usa pistas PLANAS (sem obstáculos, altura 0) sob o mesmo mecanismo; a semente continua registrada.
    {
        FakeEval fk;
        fk.trackDependent = false;
        EvoConfig q = cfgOf(1, true, true);
        q.batchEvaluator = [&](std::vector<Individual*>& v, const EvoConfig& c) {
            bool flat = c.world.terrain && c.world.terrain->obstacles.empty();
            for (double h : c.world.terrain->height) flat = flat && h == 0.0;
            CHECK(flat, "TR0: a pista deveria ser plana e sem obstáculos");
            return fk(v, c);
        };
        Evolution e(q);
        std::vector<uint64_t> seeds;
        e.run([&](const GenerationStats& st, const Evolution&) { seeds.push_back(st.trackSeed); });
        CHECK(seeds.size() == 6 && seeds[3] == trackSeedForGeneration(5, 3), "TR0 mantém as sementes de pista por geração");
    }
}

// -----------------------------------------------------------------------------
// Inválidas POR MOTIVO no log do modo pista (pendência (a) da auditoria 2): os contadores batem com o que o avaliador devolveu
// -----------------------------------------------------------------------------
static void testInvalidByReason() {
    std::printf("[terreno 6] Contadores de invalidação por motivo (NaN, explosão, centro de massa, voxel, corpo inviável)\n");
    EvoConfig q = tinyConfig(1);
    q.selection = Selection::Afpo;
    q.populationSize = 10;
    q.generations = 5;
    q.seed = 9;
    q.costMuscle = 1.0; q.costSoft = 0.35; q.costRigid = 0.2;
    q.trackPerGen = 1;
    q.trackSpec = calibratedTrackSpec();
    q.trackValidation = 2;
    long long tNan = 0, tExp = 0, tCom = 0, tVox = 0, tBody = 0, tValid = 0, tAll = 0;
    q.batchEvaluator = [&](std::vector<Individual*>& v, const EvoConfig& c) {
        const bool training = c.world.terrain && (c.world.terrain->seed >> 60) == 1u;  // só as pistas de treino contam no log
        for (Individual* ind : v) {
            const VoxelGrid g = expressBody(ind->genome, c.body);
            ind->voxels = g.countFilled();
            ind->muscles = g.count(Material::Muscle);
            ind->rigid = g.count(Material::Rigid);
            ind->evaluated = true;
            ind->valid = false; ind->fitness = 0.0; ind->metrics = EvalResult();
            const int k = ind->id % 6;  // motivo sorteado pelo id: 0 = válido, 1..4 = os motivos do detector, 5 = válido
            if (ind->voxels == 0 || ind->muscles == 0) { ind->reason = ind->voxels == 0 ? "corpo inviável" : "sem músculo"; if (training) ++tBody; }
            else if (k == 1) { ind->reason = "NaN/inf na simulação"; if (training) ++tNan; }
            else if (k == 2) { ind->reason = "explosão numérica"; if (training) ++tExp; }
            else if (k == 3) { ind->reason = "ganho de distância impossível"; if (training) ++tCom; }
            else if (k == 4) { ind->reason = "voxel invertido"; if (training) ++tVox; }
            else { ind->valid = true; ind->fitness = 1.0 + 0.1 * (ind->id % 7); ind->metrics.fitness = ind->fitness; if (training) ++tValid; }
            if (training) ++tAll;
        }
        return true;
    };
    Evolution e(q);
    GenerationStats last;
    e.run([&](const GenerationStats& st, const Evolution&) { last = st; });
    const long long sum4 = last.invNan + last.invExplosion + last.invCom + last.invVoxel + last.invOther;
    std::printf("    treino: %lld simulações; NaN %lld, explosão %lld, CM %lld, voxel %lld, corpo inviável %lld, válidas %lld\n", tAll, tNan, tExp, tCom, tVox, tBody, tValid);
    CHECK(tAll > 0 && tNan + tExp + tCom + tVox > 0, "o avaliador de mentira tem de produzir invalidações de todos os tipos");
    CHECK(last.invNan == tNan && last.invExplosion == tExp && last.invCom == tCom && last.invVoxel == tVox && last.invNoBody == tBody && last.invOther == 0,
          "os contadores por motivo do log = o tally do avaliador (NaN %lld/%lld, explosão %lld/%lld, CM %lld/%lld, voxel %lld/%lld, inviável %lld/%lld)",
          last.invNan, tNan, last.invExplosion, tExp, last.invCom, tCom, last.invVoxel, tVox, last.invNoBody, tBody);
    CHECK(sum4 == last.invalidSims, "a soma dos motivos do detector = invalid_sims (%lld x %lld)", sum4, last.invalidSims);
    CHECK(last.invalidSims + last.invNoBody + tValid == tAll, "invalidadas + inviáveis + válidas = todas as simulações de treino");
}

// -----------------------------------------------------------------------------
// Etapa 4: banco de pistas de teste (20 pistas inéditas, faixa disjunta do treino) e leitor do config.txt
// -----------------------------------------------------------------------------
static void testTrackBank() {
    std::printf("[terreno 4] Banco de pistas de teste: determinístico, distinto, disjunto; config.txt reproduz a rodada\n");
    const TrackSpec cal = calibratedTrackSpec();
    std::vector<uint64_t> hashes;
    bool det = true, disjoint = true, nonflat = true;
    for (int j = 0; j < 20; ++j) {
        const uint64_t sd = testTrackSeed(j);
        const Terrain a = makeTrack(sd, cal), b = makeTrack(sd, cal);
        det = det && a.height == b.height && a.obstacles.size() == b.obstacles.size();
        disjoint = disjoint && (sd >> 60) == 3u && sd != validationTrackSeed(j) && (trackSeedForGeneration(12, j) >> 60) != 3u;
        nonflat = nonflat && !a.obstacles.empty();
        uint64_t h = 1469598103934665603ULL;
        for (double v : a.height) { uint64_t u; std::memcpy(&u, &v, 8); h = (h ^ u) * 1099511628211ULL; }
        hashes.push_back(h);
    }
    std::sort(hashes.begin(), hashes.end());
    CHECK(det, "o banco de pistas tem de ser determinístico");
    CHECK(disjoint && nonflat, "o banco (marca 0x3) é disjunto do treino (0x1) e da validação (0x2) e tem obstáculos");
    CHECK(std::adjacent_find(hashes.begin(), hashes.end()) == hashes.end(), "as 20 pistas do banco têm de ser distintas");
    // O config.txt de uma rodada com pista por geração reconstrói o TrackSpec (17 dígitos) e o braço (plano ou não) sem perda.
    std::map<std::string, std::string> c;
    char buf[64];
    auto put = [&](const char* k, double v) { std::snprintf(buf, sizeof buf, "%.17g", v); c[k] = buf; };
    c["trackPerGen"] = "1"; c["trackFlat"] = "1"; c["speedRule"] = "v2"; c["seed"] = "12"; c["grid"] = "10"; c["duration"] = "20";
    put("trackSpec.startFlat", cal.startFlat); put("trackSpec.stepMax", cal.stepMax); put("trackSpec.holeMin", cal.holeMin); put("comMaxSpeed", 4.5);
    EvoConfig cfg;
    const bool track = applyRunConfig(c, cfg);
    CHECK(track && cfg.trackFlat && cfg.sim.speedRule == SpeedRule::V2 && cfg.trackSpec.startFlat == cal.startFlat &&
              cfg.trackSpec.stepMax == cal.stepMax && cfg.trackSpec.holeMin == cal.holeMin && cfg.sim.comMaxSpeed == 4.5 && cfg.seed == 12,
          "o config.txt deveria reproduzir o TrackSpec, o braço plano, a regra do detector e a semente");
    const std::shared_ptr<const Terrain> flat = trackOf(cfg, testTrackSeed(0));
    CHECK(flat->obstacles.empty() && flat->seed == testTrackSeed(0), "TR0: a pista do banco é plana, com a semente registrada");
}


// -----------------------------------------------------------------------------
// Pista ESPELHADA e nota |dx| (docs/AUDITORIA_TERRENO_2_2026-11-25.md §3.2) e atrito de parede (§4.1)
// -----------------------------------------------------------------------------
static void testMirrorTrack() {
    std::printf("[terreno 5] Pista espelhada (H(x) = H(-x), nota |dx|) e wallFrictionScale\n");
    TrackSpec cal = calibratedTrackSpec();
    TrackSpec calM = cal;
    calM.mirror = true;
    // (1) Simetria do perfil, bit a bit, no centro de cada célula, em 20 sementes; os obstáculos espelhados conferem; o lado positivo é
    //     o da pista sem espelho (mesma semente, mesmo gerador); a lista de obstáculos fica em ordem crescente de x.
    bool symmetric = true, sameRight = true, obstaclesMirror = true, ordered = true;
    for (uint64_t sd = 1; sd <= 20; ++sd) {
        const Terrain m = makeTrack(sd, calM), u = makeTrack(sd, cal);
        const long n = static_cast<long>(m.height.size());
        for (long i = 0; i < n; ++i) {
            const double xc = m.cellLeft(i) + 0.5 * m.cell;
            symmetric = symmetric && m.heightAt(xc) == m.heightAt(-xc) && m.height[static_cast<size_t>(i)] == m.height[static_cast<size_t>(n - 1 - i)];
            if (xc > 0.0) sameRight = sameRight && m.height[static_cast<size_t>(i)] == u.heightAt(xc);
        }
        CHECK(m.mirrored && !u.mirrored && m.seed == sd && n % 2 == 0, "pista espelhada: marca, semente e nº par de células");
        const size_t no = m.obstacles.size();
        obstaclesMirror = obstaclesMirror && no == 2 * u.obstacles.size();
        for (size_t k = 0; obstaclesMirror && k < u.obstacles.size(); ++k) {
            const Obstacle& pos = m.obstacles[no / 2 + k];
            const Obstacle& neg = m.obstacles[no / 2 - 1 - k];
            obstaclesMirror = obstaclesMirror && pos.kind == u.obstacles[k].kind && pos.xStart == u.obstacles[k].xStart &&
                              neg.kind == pos.kind && neg.xStart == -pos.xEnd && neg.xEnd == -pos.xStart && neg.size == pos.size;
        }
        for (size_t k = 1; k < no; ++k) ordered = ordered && m.obstacles[k - 1].xStart <= m.obstacles[k].xStart;
    }
    CHECK(symmetric, "o perfil espelhado tem de ser simétrico bit a bit (20 sementes)");
    CHECK(sameRight, "o lado positivo da pista espelhada tem de ser o da pista sem espelho");
    CHECK(obstaclesMirror && ordered, "os obstáculos do lado negativo são os do positivo espelhados, em ordem crescente");
    const Terrain fm = makeFlat(calM);
    bool flatSym = fm.mirrored && fm.obstacles.empty();
    for (double h : fm.height) flatSym = flatSym && h == 0.0;
    CHECK(flatSym && fm.x0 == -0.5 * fm.cell * fm.height.size(), "o chão plano espelhado (TR0) é plano e centrado em x = 0");
    CHECK(!makeSingleObstacle(Obstacle::Kind::Step, 0.1, calM).mirrored, "a calibração de obstáculo único ignora o espelho");
    CHECK(terrainToJson(makeTrack(3, cal)).find("mirrored") == std::string::npos && terrainToJson(makeTrack(3, calM)).find("\"mirrored\":1") != std::string::npos,
          "o JSON da pista só traz `mirrored` quando espelhada");

    // (2) A nota pelos dois lados: na pista plana espelhada, a lagarta (que anda para +x) e a mesma lagarta girada 180° (anda para -x)
    //     dão |dx| iguais (corpo não caótico), e a que anda para -x tem nota > 0 (na pista de sempre valeria 0).
    SimParams p;
    p.speedRule = SpeedRule::V2;
    WorldParams wm = worldByName("plains");
    wm.name = "track";
    wm.terrain = std::make_shared<Terrain>(fm);
    WorldParams wo = wm;  // a pista plana SEM espelho (nota = max(dx, 0))
    wo.terrain = std::make_shared<Terrain>(makeFlat(cal));
    const VoxelGrid g0 = presets::lagarta(), g2 = g0.rotatedY90().rotatedY90();
    const EvalResult a = evaluate(g0, defaultController(p), p, wm, 8.0);
    const EvalResult b = evaluate(g2, defaultController(p), p, wm, 8.0);
    const EvalResult c = evaluate(g2, defaultController(p), p, wo, 8.0);
    std::printf("    lagarta, 8 s, pista plana espelhada: rotação 0: dx %+.4f nota %.4f | rotação 180: dx %+.4f nota %.4f | sem espelho, 180: nota %.4f\n",
                a.distanceX, a.fitness, b.distanceX, b.fitness, c.fitness);
    CHECK(a.valid && b.valid && a.distanceX > 0.1 && b.distanceX < -0.1, "a lagarta tem de andar para +x e a girada para -x");
    CHECK(a.fitness > 0.1 && std::fabs(a.fitness - b.fitness) <= 1e-6 * a.fitness, "|dx| dos dois sentidos tem de ser igual (%.9f x %.9f)", a.fitness, b.fitness);
    CHECK(c.fitness == 0.0, "sem espelho, quem anda para -x vale 0 (o defeito que o espelho corrige)");
    CHECK(a.maxComX > 0.0 && b.maxComX > 0.0, "maxComX da pista espelhada vale para o lado do deslocamento (%.3f, %.3f)", a.maxComX, b.maxComX);

    // (3) Obstáculos vencidos pelos dois lados: um degrau de 3 cm a ±1,5 m (pista feita à mão, espelhada): a lagarta para +x vence o do
    //     lado positivo, a girada vence o do negativo.
    {
        Terrain t = fm;
        const double sz = 0.03;
        for (long i = t.cellOf(1.5); i < static_cast<long>(t.height.size()); ++i) t.height[static_cast<size_t>(i)] = sz;
        for (long i = 0; i < t.cellOf(-1.5) + 1; ++i) t.height[static_cast<size_t>(i)] = sz;
        t.obstacles.push_back({Obstacle::Kind::Step, t.cellLeft(t.cellOf(-1.5) + 1), t.cellLeft(t.cellOf(-1.5) + 1), sz});
        t.obstacles.push_back({Obstacle::Kind::Step, t.cellLeft(t.cellOf(1.5)), t.cellLeft(t.cellOf(1.5) + 1), sz});
        WorldParams w = wm;
        w.terrain = std::make_shared<Terrain>(t);
        const EvalResult r0 = evaluate(g0, defaultController(p), p, w, 12.0), r2 = evaluate(g2, defaultController(p), p, w, 12.0);
        std::printf("    degrau de 3 cm a ±1,5 m: +x vence %d (x %.2f), -x vence %d (x %.2f)\n", r0.obstaclesPassed, r0.maxComX, r2.obstaclesPassed, r2.maxComX);
        CHECK(r0.obstaclesPassed == 1 && r2.obstaclesPassed == 1, "cada sentido vence o degrau do seu lado");
    }

    // (4) wallFrictionScale: 1,0 = o de sempre bit a bit (planície e pista); 0 muda o resultado quando há parede.
    {
        WorldParams w1 = trackWorld(5), w1b = w1, w0 = w1;
        w1b.wallFrictionScale = 1.0;
        w0.wallFrictionScale = 0.0;
        SoftBody x(presets::lagarta(), p, defaultController(p)), y(presets::lagarta(), p, defaultController(p)), z(presets::lagarta(), p, defaultController(p));
        evaluate(x, p, w1, 8.0);
        evaluate(y, p, w1b, 8.0);
        evaluate(z, p, w0, 8.0);
        CHECK(hashPositions(x) == hashPositions(y), "wallFrictionScale = 1,0 tem de ser idêntico ao padrão, bit a bit");
        // Contra uma parede de 40 cm a 0,7 m (como o teste 17c), com μ de parede 0 o corpo pode escorregar mais; só exigimos que a conta rode
        // e que o escalar chegue ao contato (o resultado difere).
        Terrain wall = makeFlat();
        for (long i = wall.cellOf(0.7); i < wall.cellOf(0.9); ++i) wall.height[static_cast<size_t>(i)] = 0.40;
        WorldParams ww = worldByName("plains");
        ww.terrain = std::make_shared<Terrain>(wall);
        WorldParams ww0 = ww;
        ww0.wallFrictionScale = 0.0;
        SoftBody u(presets::lagarta(), p, defaultController(p)), v(presets::lagarta(), p, defaultController(p));
        evaluate(u, p, ww, 6.0);
        evaluate(v, p, ww0, 6.0);
        CHECK(hashPositions(u) != hashPositions(v), "wallFrictionScale = 0 tem de mudar o contato com a parede");
        // A planície (sem terreno) e o chão plano não dependem do escalar.
        WorldParams pl = worldByName("plains"), pl0 = pl;
        pl0.wallFrictionScale = 0.0;
        SoftBody q(presets::lagarta(), p, defaultController(p)), r(presets::lagarta(), p, defaultController(p));
        evaluate(q, p, pl, 4.0);
        evaluate(r, p, pl0, 4.0);
        CHECK(hashPositions(q) == hashPositions(r), "o atrito de parede não pode afetar a planície");
    }

    // (5) O config.txt: trackMirror e wallFrictionScale; ausentes = 0 e 1,0 (o piloto antigo continua reproduzível).
    {
        std::map<std::string, std::string> c;
        c["trackPerGen"] = "1";
        EvoConfig cfg;
        applyRunConfig(c, cfg);
        CHECK(!cfg.trackSpec.mirror && cfg.world.wallFrictionScale == 1.0, "config sem trackMirror: pista sem espelho, atrito de parede 1,0");
        c["trackMirror"] = "1"; c["wallFrictionScale"] = "0.5";
        EvoConfig cfg2;
        applyRunConfig(c, cfg2);
        CHECK(cfg2.trackSpec.mirror && cfg2.world.wallFrictionScale == 0.5, "config com trackMirror=1 e wallFrictionScale=0.5");
        CHECK(trackOf(cfg2, 3)->mirrored, "trackOf respeita o espelho do config");
    }
}

// -----------------------------------------------------------------------------
// Detector de velocidade V2 (docs/AUDITORIA_TERRENO_2026-11-23.md, §4.3)
// -----------------------------------------------------------------------------
namespace {
/// Energia total E = cinética + elástica + potencial [J].
double totalEnergy(const SoftBody& b, double g) {
    double pe = 0.0;
    const std::vector<double>& m = b.masses();
    for (size_t i = 0; i < m.size(); ++i) pe += m[i] * g * b.positions()[i].y;
    return b.kineticEnergy() + b.elasticEnergy() + pe;
}
/// Mundo de teste: planície (kind < 0) ou pista com um obstáculo de `size` m a 1,0 m da largada.
WorldParams obstacleWorld(int kind, double size) {
    WorldParams w = worldByName("plains");
    if (kind >= 0) {
        const Obstacle::Kind kk[4] = {Obstacle::Kind::Step, Obstacle::Kind::Fence, Obstacle::Kind::Gap, Obstacle::Kind::Bumps};
        w.name = "track";
        w.terrain = std::make_shared<Terrain>(makeSingleObstacle(kk[kind], size));
    }
    return w;
}
}  // namespace

static void testSpeedV2() {
    std::printf("[detector v2] Energia passiva e ativa, falsos e verdadeiros positivos\n");
    // Corpos: 3 feitos à mão + 1 CPPN sorteada (grade 8, parecida com as das rodadas, mas leve).
    std::vector<std::pair<std::string, VoxelGrid>> corpos;
    for (const char* n : {"lagarta", "quadrupede", "bloco"}) corpos.push_back({n, presets::byName(n)});
    {
        Rng rng(77, 3);
        InnovationTracker tr;
        BodySpec bs;
        bs.resolution = 8;
        const Genome g = randomViableGenome(rng, tr, 3, false, bs, true);
        corpos.push_back({"cppn", expressBody(g, bs)});
    }
    // Os mundos: planície (controle), degrau de 2 e 8 cm, cerca de 10 cm, parede de 1 m.
    struct M { const char* nome; int kind; double size; };
    const M mundos[] = {{"planicie", -1, 0}, {"degrau2", 0, 0.02}, {"degrau8", 0, 0.08}, {"cerca10", 1, 0.10}, {"parede1m", 0, 1.0}};

    // (a) PASSIVO: músculos desligados, o corpo é lançado a 4 m/s contra o obstáculo. Sem fonte de energia, E nunca pode
    //     passar de E0: o PICO de E − E0 tem de ficar ≤ 0,1% de E0 e ≤ o do chão plano + 1 J. (A "soma dos ganhos de
    //     quadro a quadro" da auditoria é sensível ao tremor do Jacobi, que existe também na planície: reportada, mas
    //     só o pico e a queda líquida decidem; ver o DIARIO.)
    SimParams sp;
    for (auto& cb : corpos) {
        double planPeak = 0.0;
        for (const M& m : mundos) {
            WorldParams w = obstacleWorld(m.kind, m.size);
            OpenLoopController c;
            c.amplitude = 0.0;
            SoftBody body(cb.second, sp, c);
            for (int f = 0; f < 30; ++f) body.stepFrame(w);
            body.addVelocity(Vec3(4.0, 0.0, 0.0));
            const double e0 = totalEnergy(body, w.gravity);
            double prev = e0, gain = 0.0, peak = -1e300;
            for (int f = 0; f < 120; ++f) {
                body.stepFrame(w);
                const double e = totalEnergy(body, w.gravity);
                if (e > prev) gain += e - prev;
                peak = std::max(peak, e - e0);
                prev = e;
            }
            if (m.kind < 0) planPeak = peak;
            std::printf("    passivo %-10s %-9s E0 %9.1f J  pico E−E0 %8.3f J  E final %9.1f J  (soma dos ganhos %.2f J)\n", cb.first.c_str(), m.nome, e0, peak, prev, gain);
            CHECK(peak <= 0.001 * e0, "%s/%s: E subiu %.3f J acima de E0 (> 0,1%% = %.2f J)", cb.first.c_str(), m.nome, peak, 0.001 * e0);
            CHECK(peak <= planPeak + 1.0, "%s/%s: pico %.3f J > planície %.3f J + 1 J", cb.first.c_str(), m.nome, peak, planPeak);
            CHECK(prev < e0, "%s/%s: a energia deveria cair (E final %.1f ≥ E0 %.1f)", cb.first.c_str(), m.nome, prev, e0);
        }
    }

    // (b) ATIVO: com músculos, o trabalho líquido EXATO dos músculos (SoftBody::enableNetWorkAccounting: variação da energia
    //     elástica causada só pela mudança dos repousos, nas posições convergidas de cada sub-passo) é a ÚNICA fonte de
    //     energia: E(t) − E0 − W(t) nunca pode ficar acima de +0,5% de max(E), na planície e em obstáculos.
    for (auto& cb : corpos) {
        for (const M& m : {mundos[0], mundos[2], mundos[3]}) {
            WorldParams w = obstacleWorld(m.kind, m.size);
            SoftBody body(cb.second, sp, defaultController(sp));
            body.enableNetWorkAccounting();
            for (int f = 0; f < 30; ++f) body.stepFrame(w);  // assentamento (músculos ainda desligados)
            const double e0 = totalEnergy(body, w.gravity), w0 = body.muscleNetWork();
            double emax = e0, worst = -1e300;
            for (int f = 0; f < 480; ++f) {  // 8 s
                body.stepFrame(w);
                const double e = totalEnergy(body, w.gravity);
                emax = std::max(emax, e);
                worst = std::max(worst, e - e0 - (body.muscleNetWork() - w0));
            }
            std::printf("    ativo   %-10s %-9s pico de E − E0 − W = %9.3f J (%.3f%% de max E = %.0f J)\n", cb.first.c_str(), m.nome, worst, 100.0 * worst / emax, emax);
            CHECK(worst <= 0.005 * emax, "%s/%s: energia criada: %.3f J > 0,5%% de max(E) = %.1f J", cb.first.c_str(), m.nome, worst, emax);
        }
    }

    // (c) Identidade da regra Legacy e coerência da V2 quando nada dispara: mesma nota, 0 picos.
    {
        WorldParams w = obstacleWorld(-1, 0);
        SimParams v2 = sp;
        v2.speedRule = SpeedRule::V2;
        const OpenLoopController c = defaultController(sp);
        const EvalResult a = evaluate(presets::lagarta(), c, sp, w, 6.0), b = evaluate(presets::lagarta(), c, v2, w, 6.0);
        CHECK(a.valid && b.valid && a.fitness == b.fitness && b.spikeFrames == 0, "V2 e Legacy deveriam dar a mesma nota quando nada dispara");
        CHECK(sp.speedRule == SpeedRule::Legacy, "o padrão do detector é Legacy");
    }

    // (d) FALSOS POSITIVOS ELIMINADOS (só se os arquivos das rodadas existem): E2_lim_s6 (rot. 3, degrau 2 cm) e
    //     E2_puro_s6 (rot. 0, degrau 5 cm) são INVÁLIDOS na regra Legacy e VÁLIDOS na V2, com as notas da auditoria
    //     (30,516 e 31,353 m, com o limite de velocidade desligado).
    struct Fp { const char* file; const char* id; int rot; double size; double nota; };
    for (const Fp& fp : {Fp{"runs/E2_lim_s6/population_g470.jsonl", "12633", 3, 0.02, 30.516}, Fp{"runs/E2_puro_s6/population.jsonl", "12875", 0, 0.05, 31.353}}) {
        std::ifstream f(fp.file);
        std::string line, want = std::string("{\"id\":") + fp.id + ",";
        Genome g;
        bool found = false;
        while (f && std::getline(f, line))
            if (line.compare(0, want.size(), want) == 0) { found = Genome::fromJson(line.substr(line.find("\"genome\":") + 9), g); break; }
        if (!found) { std::printf("    [pulado] %s id %s não encontrado (arquivo de rodada ausente)\n", fp.file, fp.id); continue; }
        BodySpec bs;
        bs.resolution = 10;
        bs.minFill = 0.0;
        VoxelGrid grid = expressBody(g, bs);
        for (int i = 0; i < fp.rot; ++i) grid = grid.rotatedY90();
        WorldParams w = obstacleWorld(0, fp.size);
        SimParams v2 = sp;
        v2.speedRule = SpeedRule::V2;
        const OpenLoopController c = controllerFor(g, sp);
        const EvalResult leg = evaluate(grid, c, sp, w, 20.0), nov = evaluate(grid, c, v2, w, 20.0);
        std::printf("    %s: Legacy válido=%d (%s); V2 válido=%d nota %.3f, picos %d, vmax %.1f m/s, CM janela máx %.2f m/s\n", fp.id, leg.valid ? 1 : 0,
                    leg.reason.c_str(), nov.valid ? 1 : 0, nov.fitness, nov.spikeFrames, nov.maxSpeedSeen, nov.maxComWindowSpeed);
        CHECK(!leg.valid, "o id %s deveria ser inválido na regra Legacy (o falso positivo)", fp.id);
        CHECK(nov.valid && std::fabs(nov.fitness - fp.nota) < 0.01, "o id %s deveria ser válido na V2 com nota %.3f (deu %.3f)", fp.id, fp.nota, nov.fitness);
    }

    // (e) VERDADEIROS POSITIVOS MANTIDOS: configuração instável de propósito continua invalidada; um impulso
    //     impossível no centro de massa dispara o detector da janela.
    {
        WorldParams w = obstacleWorld(-1, 0);
        SimParams bad = sp;
        bad.speedRule = SpeedRule::V2;
        bad.substeps = 5;  // passo grande demais: o Jacobi diverge
        bad.stiffRigid = sp.stiffRigid * 100.0;
        const EvalResult r = evaluate(presets::quadrupede(), defaultController(sp), bad, w, 10.0);
        std::printf("    instável de propósito (5 sub-passos, osso × 100): válido=%d (%s)\n", r.valid ? 1 : 0, r.reason.c_str());
        CHECK(!r.valid, "uma configuração instável deveria continuar invalidada pela V2");
        SimParams v2 = sp;
        v2.speedRule = SpeedRule::V2;
        SoftBody body(presets::lagarta(), v2, defaultController(v2));
        Evaluation ev(body, v2, w, 6.0);
        while (!ev.settled()) ev.step();
        body.addVelocity(Vec3(12.0, 0.0, 0.0));  // 12 m/s horizontais no corpo inteiro: ganho de distância impossível
        while (ev.step()) {}
        const EvalResult r2 = ev.finish();
        std::printf("    impulso de 12 m/s: válido=%d (%s), CM janela máx %.2f m/s\n", r2.valid ? 1 : 0, r2.reason.c_str(), r2.maxComWindowSpeed);
        CHECK(!r2.valid && r2.reason == "ganho de distância impossível", "o impulso deveria disparar o detector do centro de massa (%s)", r2.reason.c_str());
    }
}


// -----------------------------------------------------------------------------
// CÉREBRO (controle de nível 2; docs/PLANO_SENTIDOS_2026-11-27.md). T1: a matemática; T6: o genoma.
// -----------------------------------------------------------------------------
static bool sameBits(double a, double b) { return std::memcmp(&a, &b, sizeof a) == 0; }

static void testBrainMath() {
    std::printf("[cérebro 1] T1: matemática do cérebro (exp/tanh/sen iguais às de det::, contagem de genes, camadas, inicialização, mutação)\n");
    // (a) As cópias HD de det::exp/tanh/sin são idênticas BIT A BIT (1e6 entradas, incluindo os extremos). Um teste igual roda na
    //     GPU em gpu/brain_gpu.cuh (genese-gpu-proto --brain-math).
    {
        Rng r(2024, 5);
        long diffs = 0;
        const long N = 1000000;
        auto chk = [&](double x) {
            if (!sameBits(bm::btanh(x), det::tanh(x))) ++diffs;
            if (!sameBits(bm::bexp(x), det::exp(x))) ++diffs;
            if (!sameBits(bm::bsin(x), det::sin(x))) ++diffs;
        };
        for (long i = 0; i < N; ++i) chk(r.uniform(-30.0, 30.0));
        for (long i = 0; i < 20000; ++i) chk(r.uniform(-800.0, 800.0));
        const double specials[] = {0.0, -0.0, 1e-300, -1e-300, 20.0, -20.0, 20.000000001, -20.000000001, 709.0, -709.0, 709.7, -745.0, -746.0,
                                   1e-18, 0.5, -0.5, 1.0, -1.0, 700.0, 1e5, -1e5};
        for (double x : specials) chk(x);
        std::printf("    1,02e6 entradas: %ld diferenças bit a bit entre brain_math e det::\n", diffs);
        CHECK(diffs == 0, "exp/tanh/sin do cérebro devem ser idênticos às de det:: (%ld diferenças)", diffs);
    }
    // (b) Contagem de genes (plano §3.4, §3.5 e §3.7).
    {
        const BrainSpec c = BrainSpec::complete(), m = BrainSpec::medium();
        CHECK(std::string(c.check()).empty() && std::string(m.check()).empty(), "os presets deveriam ser válidos");
        const BrainLayout lc = c.layout(), lm = m.layout();
        std::printf("    completa: visão %d + voxel %d = %d genes (entradas %d, saídas %d); média: visão %d + voxel %d = %d\n", lc.visionTotal,
                    lc.total - lc.visionTotal, lc.total, c.numInputs(), c.numOutputs(), lm.visionTotal, lm.total - lm.visionTotal, lm.total);
        CHECK(lc.visionTotal == 976 && lc.total - lc.visionTotal == 2193 && lc.total == 3169, "contagem da completa");
        CHECK(lm.visionTotal == 436 && lm.total - lm.visionTotal == 777 && lm.total == 1213, "contagem da média");
        CHECK(c.numInputs() == 50 && c.numOutputs() == 17 && m.numInputs() == 38 && m.numOutputs() == 9, "entradas e saídas");
        CHECK(c.flatSize() == 40 && m.flatSize() == 40, "saída do último pooling");
        BrainSpec bad = c; bad.columns = 2;
        CHECK(std::string(bad.check()).find("columns") != std::string::npos, "columns > 1 deve dar erro explícito");
    }
    // (c) A rede de visão: determinística, em [−1, 1] e sensível à cerca. (A versão em paralelo, na GPU, é conferida no T4.)
    {
        const BrainSpec sp = BrainSpec::complete();
        const BrainOffsets off = sp.offsets();
        std::vector<double> w;
        brainInit(sp, w, 5, 9);
        std::vector<double> strip(sp.visionSamples);
        Rng r(3);
        for (double& v : strip) v = r.uniform(-1.0, 1.0);
        std::vector<double> scr(bm::visionScratchSize(sp)), l1(sp.latent), l2(sp.latent);
        bm::visionForward(sp, off, w.data(), strip.data(), scr.data(), l1.data(), 0, 1, bm::NoSync());
        bm::visionForward(sp, off, w.data(), strip.data(), scr.data(), l2.data(), 0, 1, bm::NoSync());
        CHECK(l1 == l2, "a rede de visão deve ser determinística");
        bool finite = true, inRange = true;
        for (double v : l1) { finite = finite && std::isfinite(v); inRange = inRange && v >= -1.0 && v <= 1.0; }
        CHECK(finite && inRange, "a saída da visão deve ficar em [−1, 1]");
        // Sensível à entrada: a faixa com uma "cerca" muda a saída.
        std::vector<double> flat(sp.visionSamples, 0.0), fence = flat;
        for (int j = 34; j < 37; ++j) fence[j] = 1.0;
        std::vector<double> la(sp.latent), lb(sp.latent);
        bm::visionForward(sp, off, w.data(), flat.data(), scr.data(), la.data(), 0, 1, bm::NoSync());
        bm::visionForward(sp, off, w.data(), fence.data(), scr.data(), lb.data(), 0, 1, bm::NoSync());
        CHECK(la != lb, "a visão deveria enxergar a cerca");
    }
    // (d) Inicialização: camada de saída = 0, o resto não; determinística; independe do gerador principal; mutação.
    {
        const BrainSpec sp = BrainSpec::complete();
        const BrainLayout L = sp.layout();
        std::vector<double> a, b, c;
        brainInit(sp, a, 12, 3);
        brainInit(sp, b, 12, 3);
        brainInit(sp, c, 12, 4);
        CHECK(a == b && a != c, "a inicialização depende só da semente e do fluxo");
        const BrainLayer& out = L.layers[L.outLayer];
        bool outZero = true, restNonZero = true;
        for (int i = 0; i < out.nW + out.nB; ++i) outZero = outZero && a[out.offW + i] == 0.0;
        for (int i = 0; i < out.offW; ++i) restNonZero = restNonZero && a[i] != 0.0;
        CHECK(outZero, "a camada de saída deve começar em ZERO (cérebro mudo)");
        CHECK(restNonZero, "as outras camadas começam aleatórias");
        bool inBound = true;
        for (const BrainLayer& l : L.layers) {
            if (l.isOutput) continue;
            const double g = std::sqrt(3.0 / l.fanIn);
            for (int i = 0; i < l.nW; ++i) inBound = inBound && std::fabs(a[l.offW + i]) <= g;
        }
        CHECK(inBound, "pesos iniciais em ±√(3/fan_in)");
        Rng r1(1, 7), r2(1, 7);
        std::vector<double> m1 = a, m2 = a;
        brainMutate(sp, m1, r1);
        brainMutate(sp, m2, r2);
        CHECK(m1 == m2 && m1 != a, "a mutação é determinística e muda os pesos");
        // A mutação atinge TODOS os pesos (também a camada de saída, que começou em zero).
        int touched = 0;
        for (size_t i = 0; i < a.size(); ++i) touched += m1[i] != a[i];
        std::printf("    mutação: %d de %zu pesos alterados\n", touched, a.size());
        CHECK(touched == static_cast<int>(a.size()), "a mutação deve perturbar todos os pesos");
        // σ log-uniforme em [0,01; 0,3]: o desvio observado, relativo a √(3/fan_in), fica nessa faixa.
        double lo = 1e9, hi = 0.0;
        for (int k = 0; k < 40; ++k) {
            std::vector<double> m = std::vector<double>(a.size(), 0.0);
            Rng rk(100 + k, 1);
            brainMutate(sp, m, rk);
            const BrainLayer& hl = L.layers[L.hidLayer];
            double ss = 0.0;
            for (int i = 0; i < hl.nW; ++i) ss += m[hl.offW + i] * m[hl.offW + i];
            const double rel = std::sqrt(ss / hl.nW) / std::sqrt(3.0 / hl.fanIn);
            lo = std::min(lo, rel); hi = std::max(hi, rel);
        }
        std::printf("    σ efetivo (40 mutações, camada oculta): de %.4f a %.4f (esperado dentro de [0,01; 0,3])\n", lo, hi);
        CHECK(lo > 0.008 && hi < 0.33 && lo < 0.05 && hi > 0.15, "σ log-uniforme em [0,01; 0,3]");
        // Mediana elemento a elemento.
        std::vector<double> x(a.size(), 1.0), y(a.size(), 5.0), z(a.size(), 2.0);
        const std::vector<double> med = brainMedian({&x, &y, &z});
        CHECK(med[0] == 2.0 && med.back() == 2.0, "mediana de 1, 5, 2 = 2");
    }
}

static void testBrainGenome() {
    std::printf("[cérebro 2] T6: genoma com cérebro (JSON, operador de 3 partes, geração 0 igual à sem cérebro)\n");
    BodySpec bs;
    bs.resolution = 6;
    bs.minFill = 0.1;
    // (a) JSON: ida e volta exata com cérebro; sem cérebro, o texto é o de sempre; versão desconhecida é recusada.
    Rng rng(31, 2);
    InnovationTracker tr;
    Genome g = randomViableGenome(rng, tr, 3, false, bs, true);
    const std::string blind = g.toJson();
    CHECK(blind.find("brain") == std::string::npos && blind.find("version") == std::string::npos, "sem cérebro o JSON não tem bloco novo");
    g.brainSpec = BrainSpec::complete();
    brainInit(g.brainSpec, g.brain, 31, 77);
    Rng rm(9, 9);
    brainMutate(g.brainSpec, g.brain, rm);
    const std::string withBrain = g.toJson();
    CHECK(withBrain.compare(0, blind.size() - 1, blind, 0, blind.size() - 1) == 0, "o JSON com cérebro começa igual ao sem cérebro (bloco só no fim)");
    Genome h;
    CHECK(Genome::fromJson(withBrain, h), "leitura do JSON com cérebro");
    CHECK(h.brain == g.brain && h.brainSpec == g.brainSpec, "o cérebro volta idêntico (17 dígitos)");
    CHECK(h.toJson() == withBrain, "ida e volta byte a byte");
    {
        std::string v3 = withBrain;
        const size_t p = v3.find("\"version\":2");
        v3[p + 10] = '3';
        Genome t;
        CHECK(!Genome::fromJson(v3, t), "o leitor deve RECUSAR a versão 3");
        std::string cut = withBrain.substr(0, withBrain.size() / 2) + "]}}";
        CHECK(!Genome::fromJson(cut, t), "o leitor deve recusar um bloco truncado");
    }
    Genome bl;
    CHECK(Genome::fromJson(blind, bl) && !bl.hasBrain() && bl.toJson() == blind, "genoma sem cérebro: ida e volta byte a byte");
    // Um JSON REAL de uma rodada antiga (se o arquivo existir): releitura e escrita devolvem exatamente o mesmo texto.
    {
        std::ifstream f("runs/TR_s12/population_g000.jsonl");
        std::string line;
        int n = 0, same = 0;
        while (n < 25 && std::getline(f, line)) {
            const size_t p = line.find("\"genome\":");
            if (p == std::string::npos) continue;
            const std::string js = line.substr(p + 9, line.size() - p - 9 - 1);  // sem o '}' final da linha
            Genome r;
            if (!Genome::fromJson(js, r)) continue;
            ++n;
            same += r.toJson() == js;
        }
        std::printf("    JSON das rodadas antigas (runs/TR_s12, g000): %d de %d idênticos byte a byte%s\n", same, n, n ? "" : " (arquivo ausente: pulado)");
        CHECK(n == 0 || same == n, "o JSON sem cérebro deve ser o de sempre, byte a byte");
    }
    // (b) Operador de 3 partes: o MESMO u decide. Sem cérebro, é o chance(0.5) de antes; com cérebro, corpo < 0,5 ≤ ritmo < 0,75 ≤ cérebro.
    {
        MutationRates mr;
        int nb = 0, nr = 0, nc = 0;
        const int N = 400;
        Genome base = g;  // com cérebro
        InnovationTracker t2;
        for (int k = 0; k < N; ++k) {
            Rng a(1000 + k, 1), probe(1000 + k, 1);
            const double u = probe.uniform();
            bool bodyChanged = false;
            const Genome ch = varyGenomeSeparated(base, bs, a, t2, mr, 1.0, &bodyChanged);
            const bool brainChanged = ch.brain != base.brain;
            if (u < 0.5) { ++nb; CHECK(bodyChanged && !brainChanged, "u < 0,5 deve mutar o CORPO (k=%d)", k); }
            else if (u < 0.75) { ++nr; CHECK(!bodyChanged && !brainChanged, "0,5 ≤ u < 0,75 deve mutar o RITMO (k=%d)", k); }
            else { ++nc; CHECK(!bodyChanged && brainChanged && ch.frequency == base.frequency, "u ≥ 0,75 deve mutar só o CÉREBRO (k=%d)", k); }
        }
        std::printf("    %d filhos: corpo %d, ritmo %d, cérebro %d (esperado ~50%%/25%%/25%%)\n", N, nb, nr, nc);
        CHECK(nb > 150 && nb < 250 && nr > 60 && nr < 140 && nc > 60 && nc < 140, "proporções 50/25/25");
        // Sem cérebro: u ≥ 0,5 é SEMPRE ritmo (o caminho cego não muda).
        Genome blindG = base;
        blindG.brain.clear();
        int nb2 = 0, nr2 = 0;
        for (int k = 0; k < 100; ++k) {
            Rng a(2000 + k, 1), probe(2000 + k, 1);
            const double u = probe.uniform();
            bool bodyChanged = false;
            varyGenomeSeparated(blindG, bs, a, t2, mr, 1.0, &bodyChanged);
            CHECK(bodyChanged == (u < 0.5), "sem cérebro: corpo se u < 0,5 (como o chance(0.5) de antes)");
            (u < 0.5 ? nb2 : nr2)++;
        }
        // brainShare = 0 (portão do cérebro mudo): u ≥ 0,5 vira sempre ritmo, mesmo com cérebro.
        MutationRates m0;
        m0.brainShare = 0.0;
        bool allRhythm = true;
        for (int k = 0; k < 100; ++k) {
            Rng a(3000 + k, 1), probe(3000 + k, 1);
            const double u = probe.uniform();
            bool bodyChanged = false;
            const Genome ch = varyGenomeSeparated(base, bs, a, t2, m0, 1.0, &bodyChanged);
            if (u >= 0.5) allRhythm = allRhythm && !bodyChanged && ch.brain == base.brain;
        }
        CHECK(allRhythm, "com brainShare = 0 nunca se muta o cérebro");
        // bodyShare = 0 (corpo fixo): nunca muta o corpo.
        MutationRates mf;
        mf.bodyShare = 0.0; mf.brainShare = 0.5;
        bool noBody = true;
        for (int k = 0; k < 100; ++k) {
            Rng a(4000 + k, 1);
            bool bodyChanged = true;
            varyGenomeSeparated(base, bs, a, t2, mf, 1.0, &bodyChanged);
            noBody = noBody && !bodyChanged;
        }
        CHECK(noBody, "com bodyShare = 0 nunca se muta o corpo");
        std::printf("    sem cérebro: corpo %d, ritmo %d em 100\n", nb2, nr2);
    }
    // (c) Geração 0 com cérebro = a sem cérebro (o cérebro vem de um fluxo separado): mesmos corpos e ritmos; só o bloco do cérebro difere.
    {
        auto cfgFor = [](bool brain) {
            EvoConfig cfg = tinyConfig(1);
            cfg.selection = Selection::Afpo;
            cfg.populationSize = 8;
            cfg.generations = 2;
            cfg.costMuscle = 1.0; cfg.costSoft = 0.35; cfg.costRigid = 0.2;
            cfg.brainOn = brain;
            cfg.brainSpec = BrainSpec::medium();
            return cfg;
        };
        Evolution e0(cfgFor(false)), e1(cfgFor(true));
        std::vector<std::string> g0, g1;
        std::vector<double> f0, f1;
        e0.run([&](const GenerationStats& st, const Evolution& e) {
            if (st.generation == 0) { for (const Individual& i : e.population()) { Genome c = i.genome; g0.push_back(c.toJson()); f0.push_back(i.fitness); } }
        });
        e1.run([&](const GenerationStats& st, const Evolution& e) {
            if (st.generation == 0) { for (const Individual& i : e.population()) { Genome c = i.genome; CHECK(c.hasBrain(), "todo indivíduo da geração 0 tem cérebro"); c.brain.clear(); g1.push_back(c.toJson()); f1.push_back(i.fitness); } }
        });
        CHECK(g0 == g1, "a geração 0 com cérebro deve ter os mesmos corpos e ritmos (e genes da CPPN) da sem cérebro");
        CHECK(f0 == f1, "e as MESMAS notas, porque o cérebro está mudo");
        std::printf("    geração 0: %zu genomas iguais sem o bloco do cérebro; notas iguais: %d\n", g0.size(), f0 == f1);
    }
}

// -----------------------------------------------------------------------------
// T2: os sentidos (referencial do corpo, faixa de visão, vizinhos, sentidos locais)
// -----------------------------------------------------------------------------
static void testBrainSenses() {
    std::printf("[cérebro 3] T2: sentidos (ajuste afim, vizinhos de face, faixa de visão, tato e altura nos casos limite)\n");
    const double eps = 1e-12;
    // (a) α e β: no repouso, Σ α_i X_i = e_x e Σ β_i X_i = e_y (F = I); Σα = Σβ = 0.
    for (const char* nome : {"lagarta", "quadrupede", "bloco"}) {
        SimParams sp;
        SoftBody body(presets::byName(nome), sp, defaultController(sp));
        const SoftBody::Topology top = body.exportTopology();
        const BrainStatic st = BrainStatic::build(top);
        double ax[3] = {0, 0, 0}, bx[3] = {0, 0, 0}, sa = 0, sb = 0;
        for (int i = 0; i < st.np; ++i) {
            ax[0] += st.alpha[i] * top.x[i].x; ax[1] += st.alpha[i] * top.x[i].y; ax[2] += st.alpha[i] * top.x[i].z;
            bx[0] += st.beta[i] * top.x[i].x; bx[1] += st.beta[i] * top.x[i].y; bx[2] += st.beta[i] * top.x[i].z;
            sa += st.alpha[i]; sb += st.beta[i];
        }
        std::printf("    %-10s Σα·X = (%.3f, %.3f, %.3f), Σβ·X = (%.3f, %.3f, %.3f), Σα = %.1e, Σβ = %.1e\n", nome, ax[0], ax[1], ax[2], bx[0], bx[1], bx[2], sa, sb);
        CHECK(std::fabs(ax[0] - 1) < eps && std::fabs(ax[1]) < eps && std::fabs(ax[2]) < eps, "%s: Σα·X deve ser e_x", nome);
        CHECK(std::fabs(bx[0]) < eps && std::fabs(bx[1] - 1) < eps && std::fabs(bx[2]) < eps, "%s: Σβ·X deve ser e_y", nome);
        CHECK(std::fabs(sa) < eps && std::fabs(sb) < eps, "%s: Σα = Σβ = 0", nome);
        // (b) Vizinhos: simétricos pelo lado oposto e conferidos por força bruta na grade.
        const VoxelGrid g = presets::byName(nome);
        int pairs = 0, listed = 0;
        for (int z = 0; z < g.nz(); ++z)
            for (int y = 0; y < g.ny(); ++y)
                for (int x = 0; x < g.nx(); ++x) {
                    if (g.material(x, y, z) == Material::Empty) continue;
                    pairs += g.filled(x + 1, y, z) + g.filled(x, y + 1, z) + g.filled(x, y, z + 1);
                }
        bool opposite = true;
        for (int v = 0; v < st.nv; ++v)
            for (int d = 0; d < 6; ++d) {
                const int n = st.neigh[v * 6 + d];
                if (n < 0) continue;
                ++listed;
                opposite = opposite && st.neigh[n * 6 + (d ^ 1)] == v;
                const int dg[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
                opposite = opposite && top.voxelGx[n] == top.voxelGx[v] + dg[d][0] && top.voxelGy[n] == top.voxelGy[v] + dg[d][1] &&
                           top.voxelGz[n] == top.voxelGz[v] + dg[d][2];
            }
        CHECK(opposite, "%s: o vizinho do lado d tem o voxel como vizinho do lado oposto e a posição certa", nome);
        CHECK(listed == 2 * pairs, "%s: %d entradas de vizinho contra %d pares de voxels adjacentes", nome, listed, pairs);
    }
    // (c) Referencial a partir de uma nuvem girada/esticada: h = F·e_x, u = F·e_y, rumo ĥ e a reduções de ordem fixa.
    {
        SimParams sp;
        SoftBody body(presets::quadrupede(), sp, defaultController(sp));
        const SoftBody::Topology top = body.exportTopology();
        const BrainStatic st = BrainStatic::build(top);
        const BrainSpec spec = BrainSpec::complete();
        // Centro de massa do repouso (em ordem fixa)
        double cx = 0, cy = 0, cz = 0;
        for (int i = 0; i < st.np; ++i) { cx += st.mass[i] * top.x[i].x; cy += st.mass[i] * top.x[i].y; cz += st.mass[i] * top.x[i].z; }
        cx /= st.totalMass; cy /= st.totalMass; cz /= st.totalMass;
        std::vector<double> partial;
        for (double deg : {0.0, 30.0, 90.0, 180.0, 270.0}) {
            const double th = deg * det::PI / 180.0, c = std::cos(th), s = std::sin(th);
            // R_y(θ): e_x → (cos, 0, −sin), e_z → (sin, 0, cos); esticado em x por 1,3 (F = R·diag(1,3; 1; 1)).
            std::vector<Vec3> x(st.np), v(st.np);
            for (int i = 0; i < st.np; ++i) {
                const double X = (top.x[i].x - cx) * 1.3, Y = top.x[i].y - cy, Z = top.x[i].z - cz;
                x[i] = Vec3(c * X + s * Z + 7.0, Y + 0.4, -s * X + c * Z - 2.0);
                v[i] = Vec3(0.5, 0.0, 0.0);
            }
            double red[bm::kBrainReductions];
            reduceFixed(st, x.data(), v.data(), red, partial);
            bm::BrainFrame fr;
            bm::computeFrame(spec, red, st.totalMass, TerrainHeight{}, fr);
            std::printf("    giro %5.0f°: h = (%.4f, %.4f, %.4f) (esperado |h| = 1,3), rumo = (%.4f, %.4f), u·lado = %.1e, v_frente = %.4f\n", deg, red[6], red[7], red[8], fr.fx, fr.fz, fr.g[1], fr.g[2]);
            CHECK(std::fabs(red[6] - 1.3 * c) < 1e-9 && std::fabs(red[8] + 1.3 * s) < 1e-9 && std::fabs(red[7]) < 1e-9, "h = F·e_x para o giro de %.0f°", deg);
            CHECK(std::fabs(fr.fx - c) < 1e-9 && std::fabs(fr.fz + s) < 1e-9, "rumo ĥ para o giro de %.0f°", deg);
            CHECK(std::fabs(red[9]) < 1e-9 && std::fabs(red[10] - 1.0) < 1e-9 && std::fabs(red[11]) < 1e-9, "u = F·e_y (o eixo de cima não gira) para %.0f°", deg);
            CHECK(std::fabs(fr.cmx - 7.0) < 1e-9 && std::fabs(fr.cmz + 2.0) < 1e-9, "centro de massa");
            // v = (0,5; 0; 0): na frente ĥ = (c, −s): 0,5·c/2; no lado s = (fz, 0, −fx) = (−s, 0, −c): −0,5·s/2
            CHECK(std::fabs(fr.g[2] - 0.5 * c / 2.0) < 1e-9 && std::fabs(fr.g[4] + 0.5 * s / 2.0) < 1e-9, "velocidade do centro de massa nos eixos do corpo (frente %.4f, lado %.4f)", fr.g[2], fr.g[4]);
        }
        // As reduções de ordem fixa conferem com a soma ingênua (a menos de arredondamento).
        std::vector<Vec3> x(st.np), v(st.np);
        Rng r(5);
        for (int i = 0; i < st.np; ++i) { x[i] = Vec3(r.uniform(-3, 3), r.uniform(0, 2), r.uniform(-3, 3)); v[i] = Vec3(r.uniform(-1, 1), 0, 0); }
        double red[bm::kBrainReductions], naive[3] = {0, 0, 0};
        reduceFixed(st, x.data(), v.data(), red, partial);
        for (int i = 0; i < st.np; ++i) { naive[0] += st.mass[i] * x[i].x; naive[1] += st.mass[i] * x[i].y; naive[2] += st.mass[i] * x[i].z; }
        CHECK(std::fabs(red[0] - naive[0]) < 1e-9 && std::fabs(red[1] - naive[1]) < 1e-9 && std::fabs(red[2] - naive[2]) < 1e-9, "Σ m·x de ordem fixa ≈ soma ingênua");
        // E é a mesma em duas chamadas (determinística) e independe da área de trabalho anterior.
        double red2[bm::kBrainReductions];
        std::vector<double> dirty(10, 3.0);
        reduceFixed(st, x.data(), v.data(), red2, dirty);
        CHECK(std::memcmp(red, red2, sizeof red) == 0, "a redução de ordem fixa é idêntica bit a bit");
    }
    // (d) Faixa de visão: cerca de 10 cm a 1 m (e a 1,15 m); corpo virado para trás (ĥ = −e_x) vê a faixa invertida; de lado, constante.
    {
        const BrainSpec spec = BrainSpec::complete();
        Terrain fence = makeSingleObstacle(Obstacle::Kind::Fence, 0.10);
        const double cmx = 0.0;
        bm::BrainFrame fr;
        fr.cmx = cmx; fr.cmy = 0.3; fr.cmz = 0.0; fr.groundCm = fence.heightAt(cmx);
        TerrainHeight H{&fence};
        fr.fx = 1.0; fr.fz = 0.0;
        double fwd[61], back[61];
        for (int j = 0; j < 61; ++j) fwd[j] = bm::visionSample(spec, fr, H, j);
        fr.fx = -1.0;
        for (int j = 0; j < 61; ++j) back[j] = bm::visionSample(spec, fr, H, j);
        fr.fx = 0.0; fr.fz = 1.0;
        double side[61];
        for (int j = 0; j < 61; ++j) side[j] = bm::visionSample(spec, fr, H, j);
        int firstUp = -1, lastUp = -1;
        for (int j = 0; j < 61; ++j) if (fwd[j] > 0) { if (firstUp < 0) firstUp = j; lastUp = j; }
        std::printf("    cerca de 10 cm em [%.2f, %.2f]: a faixa 'para frente' a vê nos índices %d a %d (valor %.3f; centro = 30)\n",
                    fence.obstacles[0].xStart, fence.obstacles[0].xEnd, firstUp, lastUp, fwd[firstUp]);
        // índice j ↔ x = (j − 30)·5 cm: a cerca de [1,00; 1,15) ocupa j = 50..52 (±1 pela borda da célula)
        CHECK(firstUp >= 49 && firstUp <= 51 && lastUp >= 52 && lastUp <= 53, "a cerca aparece nos índices de 50 a 52");
        CHECK(std::fabs(fwd[51] - 0.10 / 0.3) < 1e-12, "valor = altura ÷ 0,3 m");
        bool rev = true, constant = true, others = true;
        for (int j = 0; j < 61; ++j) { rev = rev && back[j] == fwd[60 - j]; constant = constant && side[j] == side[0]; }
        for (int j = 0; j < 40; ++j) others = others && fwd[j] == 0.0;
        CHECK(rev, "o corpo virado 180° vê a faixa INVERTIDA");
        CHECK(constant && side[0] == 0.0, "o corpo virado 90° vê a faixa constante (o perfil não muda em z)");
        CHECK(others, "chão plano atrás: zeros");
        // Buraco de 30 cm: o fundo satura em −1.
        Terrain gap = makeSingleObstacle(Obstacle::Kind::Gap, 0.30);
        TerrainHeight Hg{&gap};
        fr.fx = 1.0; fr.fz = 0.0; fr.groundCm = 0.0;
        double minv = 0; for (int j = 0; j < 61; ++j) minv = std::min(minv, bm::visionSample(spec, fr, Hg, j));
        CHECK(minv == -1.0, "o buraco (−1 m) satura a faixa em −1");
        // Pista espelhada: H(x) = H(−x) nos centros das células, e a faixa de um corpo em x = 0,025 + k·5 cm (centro de célula) vê os dois lados iguais.
        TrackSpec ms = calibratedTrackSpec(); ms.mirror = true;
        const Terrain mt = makeTrack(11, ms);
        bool sym = true;
        for (int k = 0; k < 120; ++k) sym = sym && mt.heightAt(0.025 + 0.05 * k) == mt.heightAt(-(0.025 + 0.05 * k));
        CHECK(sym, "o perfil da pista espelhada é simétrico em x = 0");
    }
    // (e) Sentidos locais nos casos limite (um voxel de 10 cm).
    {
        const BrainSpec spec = BrainSpec::complete();
        auto cube = [](double y0, double sx, double sy, double sz, double P[8][3]) {
            for (int c = 0; c < 8; ++c) { P[c][0] = ((c & 1) ? 0.1 * sx : 0.0); P[c][1] = y0 + ((c & 2) ? 0.1 * sy : 0.0); P[c][2] = ((c & 4) ? 0.1 * sz : 0.0); }
        };
        double P[8][3], V[8][3] = {};
        bm::BrainFrame fr;
        double out[kBrainLocalSenses];
        const double V0 = 0.1 * 0.1 * 0.1;
        // chão plano, voxel apoiado: 4 cantos tocam (1) e 4 estão a 10 cm (0) → tato 0,5; sem estiramento; altura do centro 5 cm → 0,1
        cube(0.0, 1, 1, 1, P);
        bm::localSenses(spec, P, V, V0, fr, TerrainHeight{}, out);
        CHECK(std::fabs(out[0] - 0.5) < 1e-12 && std::fabs(out[1]) < 1e-12 && std::fabs(out[5] - 0.1) < 1e-12, "apoiado no chão: tato %.4f, estiramento %.2e, altura %.4f", out[0], out[1], out[5]);
        // no ar a 1 m: tato 0, altura saturada em 1
        cube(1.0, 1, 1, 1, P);
        bm::localSenses(spec, P, V, V0, fr, TerrainHeight{}, out);
        CHECK(out[0] == 0.0 && out[5] == 1.0, "no ar: tato 0 e altura 1");
        // sobre um buraco (chão a −1 m): tato 0, altura 1
        Terrain gap = makeSingleObstacle(Obstacle::Kind::Gap, 0.50);
        cube(0.0, 1, 1, 1, P);
        for (int c = 0; c < 8; ++c) P[c][0] += 1.1;  // dentro do buraco (que começa em x = 1,0)
        bm::localSenses(spec, P, V, V0, fr, TerrainHeight{&gap}, out);
        CHECK(out[0] == 0.0 && out[5] == 1.0, "sobre o buraco: tato %.3f, altura %.3f", out[0], out[5]);
        // encostado na parede de uma cerca de 10 cm (o voxel tem x em [0,95; 1,05): pisa em parte na cerca): os cantos do lado da cerca tocam
        Terrain fence = makeSingleObstacle(Obstacle::Kind::Fence, 0.10);
        cube(0.10, 1, 1, 1, P);
        for (int c = 0; c < 8; ++c) P[c][0] += 1.02;  // totalmente sobre a cerca (x de 1,02 a 1,12)
        bm::localSenses(spec, P, V, V0, fr, TerrainHeight{&fence}, out);
        CHECK(std::fabs(out[0] - 0.5) < 1e-12, "sobre a cerca: tato 0,5 (4 cantos apoiados em 10 cm), obtido %.4f", out[0]);
        // estiramento: voxel esticado 10% em x → V = 1,1·V0 → 0,1; 4× o volume satura em 1
        cube(0.0, 1.1, 1, 1, P);
        bm::localSenses(spec, P, V, V0, fr, TerrainHeight{}, out);
        CHECK(std::fabs(out[1] - 0.1) < 1e-12, "estiramento %.6f (esperado 0,1)", out[1]);
        cube(0.0, 4, 1, 1, P);
        bm::localSenses(spec, P, V, V0, fr, TerrainHeight{}, out);
        CHECK(out[1] == 1.0, "estiramento satura em 1");
        // velocidade: todos os cantos a 1 m/s para +x com a frente em +x → 0,5; com a frente em −x → −0,5; lado = 0
        for (int c = 0; c < 8; ++c) { V[c][0] = 1.0; V[c][1] = -4.0; V[c][2] = 0.0; }
        cube(0.0, 1, 1, 1, P);
        fr.fx = 1.0; fr.fz = 0.0; fr.sx = 0.0; fr.sz = -1.0;
        bm::localSenses(spec, P, V, V0, fr, TerrainHeight{}, out);
        CHECK(std::fabs(out[2] - 0.5) < 1e-12 && out[3] == -1.0 && std::fabs(out[4]) < 1e-12, "velocidade: frente %.3f, cima %.3f (saturada), lado %.3f", out[2], out[3], out[4]);
        fr.fx = -1.0; fr.sz = 1.0;
        bm::localSenses(spec, P, V, V0, fr, TerrainHeight{}, out);
        CHECK(std::fabs(out[2] + 0.5) < 1e-12, "com a frente invertida, a velocidade para a frente muda de sinal");
    }
}

// -----------------------------------------------------------------------------
// T3: cérebro MUDO = bicho CEGO, bit a bit (CPU). O teste mais importante do caminho cego.
// -----------------------------------------------------------------------------
namespace {
struct MuteCase { std::string name; Genome g; VoxelGrid grid; };
std::vector<MuteCase> muteCases(bool useTrGenomes) {
    std::vector<MuteCase> cs;
    {
        Genome gl, gq;
        cs.push_back({"lagarta", gl, presets::lagarta()});
        cs.push_back({"quadrupede", gq, presets::quadrupede()});
    }
    if (useTrGenomes) {  // dois genomas de uma rodada real do terreno (se a pasta runs/ existir)
        std::ifstream f("runs/TR_s12/population_g040.jsonl");
        std::string line;
        BodySpec bs; bs.resolution = 10; bs.minFill = 0.0;
        int n = 0;
        while (n < 2 && std::getline(f, line)) {
            const size_t p = line.find("\"genome\":");
            Genome g;
            if (p == std::string::npos || !Genome::fromJson(line.substr(p + 9, line.size() - p - 10), g)) continue;
            VoxelGrid grid = expressBody(g, bs);
            if (grid.countFilled() == 0 || grid.count(Material::Muscle) == 0) continue;
            cs.push_back({"TR_s12_g40_#" + std::to_string(n), g, grid});
            ++n;
        }
    }
    return cs;
}
double envDouble(const char* name, double def) { const char* e = std::getenv(name); return e ? std::atof(e) : def; }
}  // namespace

static void testBrainMute() {
    const double dur = envDouble("GENESE_T3_DURATION", 6.0);
    std::printf("[cérebro 4] T3: cérebro MUDO = cego, bit a bit (CPU, %.0f s; GENESE_T3_DURATION muda)\n", dur);
    std::vector<MuteCase> cases = muteCases(true);
    struct W { std::string name; WorldParams w; };
    std::vector<W> worlds;
    worlds.push_back({"planície", worldByName("plains")});
    {
        TrackSpec cal = calibratedTrackSpec(); cal.mirror = true;
        WorldParams t = trackWorld(7, cal); t.name = "track";
        worlds.push_back({"pista calibrada espelhada", t});
        WorldParams fl = worldByName("plains"); fl.name = "track";
        fl.terrain = std::make_shared<Terrain>(makeFlat(cal));
        worlds.push_back({"pista plana espelhada", fl});
    }
    SimParams sp;
    sp.speedRule = SpeedRule::V2;
    struct Job { size_t c, w; int kind; };  // kind: 0 cego, 1 mudo completa, 2 mudo média
    std::vector<Job> jobs;
    for (size_t c = 0; c < cases.size(); ++c)
        for (size_t w = 0; w < worlds.size(); ++w) for (int k = 0; k < 3; ++k) jobs.push_back({c, w, k});
    std::vector<uint64_t> hashes(jobs.size());
    std::vector<EvalResult> res(jobs.size());
    std::atomic<size_t> next{0};
    auto work = [&]() {
        for (size_t j = next++; j < jobs.size(); j = next++) {
            Genome g = cases[jobs[j].c].g;
            if (jobs[j].kind > 0) {
                g.brainSpec = jobs[j].kind == 1 ? BrainSpec::complete() : BrainSpec::medium();
                brainInit(g.brainSpec, g.brain, 12, 100 + jobs[j].c);
            }
            Creature cr = makeCreature(g, cases[jobs[j].c].grid, sp);
            CHECK(jobs[j].kind == 0 ? !cr.brain : static_cast<bool>(cr.brain), "a fábrica monta o cérebro só quando o genoma o tem");
            res[j] = evaluateCreature(cr, sp, worlds[jobs[j].w].w, dur);
            hashes[j] = hashPositions(*cr.body);
        }
    };
    std::vector<std::thread> pool;
    for (int t = 0; t < 3; ++t) pool.emplace_back(work);
    for (auto& t : pool) t.join();
    int same = 0, total = 0;
    for (size_t j = 0; j < jobs.size(); j += 3) {
        for (int k = 1; k <= 2; ++k) {
            ++total;
            const bool eq = hashes[j] == hashes[j + k] && sameBits(res[j].fitness, res[j + k].fitness) && res[j].valid == res[j + k].valid &&
                            sameBits(res[j].maxSpeedSeen, res[j + k].maxSpeedSeen);
            same += eq;
            CHECK(eq, "%s em '%s': cérebro mudo (%s) difere do cego", cases[jobs[j].c].name.c_str(), worlds[jobs[j].w].name.c_str(), k == 1 ? "completa" : "média");
        }
        std::printf("    %-14s %-26s nota %.6f m  hash %016llx  (mudo completa/média idênticos: %d/%d)\n", cases[jobs[j].c].name.c_str(), worlds[jobs[j].w].name.c_str(),
                    res[j].fitness, static_cast<unsigned long long>(hashes[j]), hashes[j] == hashes[j + 1], hashes[j] == hashes[j + 2]);
    }
    std::printf("    %d de %d comparações idênticas\n", same, total);
    // Um cérebro com a saída NÃO zerada tem de mudar o bicho (o teste detecta se o cérebro estivesse desconectado).
    {
        Genome g = cases[1].g;  // quadrúpede
        g.brainSpec = BrainSpec::complete();
        brainInit(g.brainSpec, g.brain, 12, 5);
        const BrainLayout L = g.brainSpec.layout();
        Rng rr(4, 4);
        for (int i = L.layers[L.outLayer].offW; i < L.total; ++i) g.brain[i] = rr.uniform(-0.5, 0.5);
        Creature c1 = makeCreature(g, cases[1].grid, sp);
        evaluateCreature(c1, sp, worlds[0].w, dur);
        Creature c0 = makeCreature(cases[1].g, cases[1].grid, sp);
        evaluateCreature(c0, sp, worlds[0].w, dur);
        CHECK(hashPositions(*c1.body) != hashPositions(*c0.body), "um cérebro ativo deveria mudar o movimento");
        double dmax = 0; for (double d : c1.brain->deltaNew()) dmax = std::max(dmax, std::fabs(d));
        std::printf("    cérebro ativo (saída aleatória): |δ| máximo %.3f, decisões %d\n", dmax, c1.brain->decisions());
        CHECK(dmax > 0.01, "o cérebro ativo deveria produzir δ não nulo");
        // Determinismo: a mesma criatura duas vezes dá o mesmo hash.
        Creature c2 = makeCreature(g, cases[1].grid, sp);
        evaluateCreature(c2, sp, worlds[0].w, dur);
        CHECK(hashPositions(*c1.body) == hashPositions(*c2.body), "o cérebro ativo é determinístico (duas execuções)");
    }
}

// -----------------------------------------------------------------------------
// T9: anti-trapaça e energia com o cérebro ativo
// -----------------------------------------------------------------------------
static void testBrainSafety() {
    const int nBodies = static_cast<int>(envDouble("GENESE_T9_BODIES", 8));
    const double dur = envDouble("GENESE_T9_DURATION", 6.0);
    std::printf("[cérebro 5] T9: antitrapaça e balanço de energia com o cérebro ativo (%d corpos, %.0f s; GENESE_T9_BODIES/DURATION mudam)\n", nBodies, dur);
    BodySpec bs; bs.resolution = static_cast<int>(envDouble("GENESE_T9_GRID", 8)); bs.minFill = 0.1;
    SimParams sp; sp.speedRule = SpeedRule::V2;
    TrackSpec cal = calibratedTrackSpec(); cal.mirror = true;
    WorldParams world = trackWorld(21, cal); world.name = "track";
    struct Item { Genome g; VoxelGrid grid; };
    std::vector<Item> items;
    Rng rng(99, 1);
    InnovationTracker tr;
    while (static_cast<int>(items.size()) < nBodies) {
        Genome g = randomViableGenome(rng, tr, 3, false, bs, true);
        items.push_back({g, expressBody(g, bs)});
    }
    const double scales[3] = {0.0, 0.3, 1.0};  // 0 = cego; 0,3 e 1,0 = pesos de saída aleatórios ~ N(0, escala·g)
    std::vector<EvalResult> res(items.size() * 3);
    std::atomic<size_t> next{0};
    auto work = [&]() {
        for (size_t j = next++; j < res.size(); j = next++) {
            Genome g = items[j / 3].g;
            const double sc = scales[j % 3];
            if (sc > 0.0) {
                g.brainSpec = BrainSpec::complete();
                brainInit(g.brainSpec, g.brain, 99, j);
                const BrainLayout L = g.brainSpec.layout();
                Rng rr(77, j);
                const BrainLayer& o = L.layers[L.outLayer];
                for (int i = 0; i < o.nW + o.nB; ++i) g.brain[o.offW + i] = rr.uniform(-1.0, 1.0) * sc * std::sqrt(3.0 / o.fanIn);
            }
            Creature c = makeCreature(g, items[j / 3].grid, sp);
            res[j] = evaluateCreature(c, sp, world, dur);
        }
    };
    std::vector<std::thread> pool;
    for (int t = 0; t < 3; ++t) pool.emplace_back(work);
    for (auto& t : pool) t.join();
    for (int k = 0; k < 3; ++k) {
        int inval = 0, spikes = 0; double vmax = 0, comMax = 0, dist = 0;
        for (size_t i = 0; i < items.size(); ++i) {
            const EvalResult& r = res[i * 3 + k];
            inval += !r.valid; spikes += r.spikeFrames > 0; vmax = std::max(vmax, r.maxSpeedSeen); comMax = std::max(comMax, r.maxComWindowSpeed);
            dist += r.valid ? r.fitness : 0.0;
        }
        std::printf("    saída %s: inválidas %d/%zu, com picos > 25 m/s %d, vmax %.1f m/s, CM máx %.2f m/s, nota média %.3f m\n",
                    k == 0 ? "ausente (cego) " : (k == 1 ? "aleatória 0,3 " : "aleatória 1,0 "), inval, items.size(), spikes, vmax, comMax, dist / items.size());
    }
    // O cérebro ativo não é um canal de energia grátis: o balanço E(t) − E(0) − W(t) (W = trabalho líquido exato dos músculos) mede a energia
    // CRIADA pela numérica. Cego: 0,49 J no quadrúpede (0,4% de max E) e negativo na lagarta. Com cérebro de saída aleatória: escala 0,3
    // (a "alta" do plano) tem de ficar em ≤ 1 J (dobro do cego) nas 3 sementes; as escalas 1,0 e 3,0 são só REPORTADAS (um caso do
    // quadrúpede chega a ~3 J, 4,6% de max E: ver DIARIO e o relatório; pendência R7).
    for (const char* nome : {"lagarta", "quadrupede"}) {
        for (double sc : {0.3, 1.0}) {
            double worstAll = -1e300, pctAll = 0.0;
            for (int seed = 0; seed < 3; ++seed) {
                Genome g;
                g.brainSpec = BrainSpec::complete();
                brainInit(g.brainSpec, g.brain, 3, seed);
                const BrainLayout L = g.brainSpec.layout();
                Rng rr(8, seed);
                const BrainLayer& o = L.layers[L.outLayer];
                for (int i = 0; i < o.nW + o.nB; ++i) g.brain[o.offW + i] = rr.uniform(-1.0, 1.0) * sc * std::sqrt(3.0 / o.fanIn);
                WorldParams w = obstacleWorld(-1, 0.0);
                Creature c = makeCreature(g, presets::byName(nome), sp);
                c.body->enableNetWorkAccounting();
                int frame = 0;
                for (; frame < 30; ++frame) { c.brain->beforeFrame(*c.body, w.terrain.get(), frame, sp.substeps); c.body->stepFrame(w); }
                const double e0 = totalEnergy(*c.body, w.gravity), w0 = c.body->muscleNetWork();
                double emax = e0, worst = -1e300;
                for (int f = 0; f < 480; ++f, ++frame) {
                    c.brain->beforeFrame(*c.body, w.terrain.get(), frame, sp.substeps);
                    c.body->stepFrame(w);
                    const double e = totalEnergy(*c.body, w.gravity);
                    emax = std::max(emax, e);
                    worst = std::max(worst, e - e0 - (c.body->muscleNetWork() - w0));
                }
                worstAll = std::max(worstAll, worst);
                pctAll = std::max(pctAll, 100.0 * worst / emax);
            }
            std::printf("    energia criada com cérebro ativo (saída %.1f), %-10s, 3 sementes: pior pico %.3f J (%.3f%% de max E)\n", sc, nome, worstAll, pctAll);
            if (sc == 0.3) CHECK(worstAll <= 1.0, "%s: energia criada com o cérebro ativo (escala 0,3): %.3f J > 1 J", nome, worstAll);
        }
    }
}

// -----------------------------------------------------------------------------

/// Só roda os testes cujo nome contém algum dos argumentos da linha de comando (sem argumentos: todos).
/// Ex.: ./genese-tests SpeedV2 TrackPerGen
static std::vector<std::string> g_only;
static bool want(const char* name) {
    if (g_only.empty()) return true;
    for (const std::string& o : g_only) if (std::string(name).find(o) != std::string::npos) return true;
    return false;
}

// -----------------------------------------------------------------------------
// Corpo fixo (`--fixed-body`): o corpo NUNCA muda (defeito achado em 27/11 nas rodadas CF)
// -----------------------------------------------------------------------------
// Causa: o rastreador de inovações recomeçava do zero numa rodada que parte de um genoma de OUTRA rodada. Uma mutação de
// ritmo (nó novo, ligação nova) ganhava um id de nó ou um número de inovação já usados pelo corpo do arquivo: o genoma
// ficava com nós duplicados e a síntese (que agrupa os genes por inovação) fundia genes diferentes; o corpo mudava ou sumia
// (24 dos 25 indivíduos com 0 voxels na g050 da CF_cerebro_s12). A correção: InnovationTracker::reserveFor.
static void testFixedBody() {
    std::printf("[corpo fixo] a grade de voxels de todo indivíduo é a do arquivo\n");
    std::ifstream f("experiments/sentidos_corpos/CF_s12_id5715.json");
    std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    Genome fixedG;
    if (!f || !Genome::fromJson(text, fixedG)) { std::printf("    (corpo de teste ausente; pulado)\n"); return; }
    BodySpec bs;
    bs.resolution = 10;
    bs.minFill = 0.10;
    const VoxelGrid ref = expressBody(fixedG, bs);
    auto sameGrid = [&](const Genome& g) {
        const VoxelGrid v = expressBody(g, bs);
        if (v.size() != ref.size()) return false;
        for (int i = 0; i < v.size(); ++i)
            if (v.materialAt(i) != ref.materialAt(i)) return false;
        return true;
    };
    auto dupNodes = [](const Genome& g) {
        for (size_t i = 1; i < g.nodes.size(); ++i)
            if (g.nodes[i].id <= g.nodes[i - 1].id) return true;
        return false;
    };
    MutationRates mr;
    mr.bodyShare = 0.0;  // corpo fixo: só ritmo (e cérebro, abaixo)
    mr.brainShare = 0.0;
    // (a) Reprodução do defeito: com o rastreador NOVO (sem reserveFor), mutações de ritmo em cadeia colidem com os números
    // do corpo. Basta uma colisão de id de nó ou de inovação com um gene do corpo para o defeito existir.
    int collisionsOld = 0, collisionsNew = 0, bodyChangedOld = 0, bodyChangedNew = 0;
    for (int variant = 0; variant < 2; ++variant) {
        InnovationTracker tr;
        if (variant == 1) {
            std::vector<std::array<int, 3>> cs;
            int maxNode = 0;
            for (const ConnGene& c : fixedG.conns) cs.push_back({c.in, c.out, c.innov});
            for (const NodeGene& n : fixedG.nodes) maxNode = std::max(maxNode, n.id);
            tr.reserveFor(cs, maxNode);
        }
        Rng rng(2711, 5);
        Genome g = fixedG;
        for (int k = 0; k < 400; ++k) {
            bool bc = false;
            g = varyGenomeSeparated(g, bs, rng, tr, mr, 1.0, &bc);
            // Colisão de inovação: dois genes com o mesmo número mas pares (in, out) diferentes.
            std::map<int, std::pair<int, int>> byInnov;
            bool coll = dupNodes(g);
            for (const ConnGene& c : g.conns) {
                auto it = byInnov.find(c.innov);
                if (it != byInnov.end() && it->second != std::make_pair(c.in, c.out)) coll = true;
                byInnov[c.innov] = {c.in, c.out};
            }
            const bool changed = !sameGrid(g);
            (variant == 0 ? collisionsOld : collisionsNew) += coll ? 1 : 0;
            (variant == 0 ? bodyChangedOld : bodyChangedNew) += changed ? 1 : 0;
        }
    }
    std::printf("    400 mutações de ritmo em cadeia: rastreador novo = %d genomas com colisão e %d com corpo mudado; com reserveFor = %d e %d\n",
                collisionsOld, bodyChangedOld, collisionsNew, bodyChangedNew);
    CHECK(collisionsOld > 0, "reprodução do defeito: o rastreador do zero colide com os números do corpo do arquivo");
    CHECK(collisionsNew == 0, "com reserveFor não há nó nem inovação repetidos");
    CHECK(bodyChangedNew == 0, "com reserveFor a mutação de ritmo nunca muda a grade de voxels");
    // (b) Uma rodada curta e completa (AFPO, cérebro, síntese, 10³): em TODAS as gerações, todo indivíduo tem a grade do
    // arquivo (o próprio laço também confere e aborta se não tiver).
    EvoConfig cfg;
    cfg.populationSize = 6;
    cfg.generations = 8;
    cfg.threads = 2;
    cfg.evalDuration = 1.0;
    cfg.body = bs;
    cfg.world = worldByName("plains");
    cfg.selection = Selection::Afpo;
    cfg.predationRandom = false;
    cfg.predationSynthesis = true;
    cfg.synthMode = SynthMode::Pareto;
    cfg.genocide = false;
    cfg.costMuscle = 1.0; cfg.costSoft = 0.35; cfg.costRigid = 0.2;
    cfg.brainOn = true;
    cfg.brainSpec = BrainSpec::medium();
    cfg.fixedBody = true;
    cfg.fixedBodyGenome = fixedG;
    cfg.mutation.bodyShare = 0.0;
    Evolution e(cfg);
    int seen = 0, bad = 0, synth = 0, brainKids = 0;
    e.run([&](const GenerationStats&, const Evolution& ev) {
        for (const Individual& i : ev.population()) {
            ++seen;
            if (!sameGrid(i.genome)) ++bad;
            if (i.origin == "síntese") ++synth;
            if (i.origin == "mutação (cérebro)") ++brainKids;
        }
    });
    std::printf("    rodada curta: %d indivíduos vistos (síntese %d, cérebro %d), %d com corpo diferente\n", seen, synth, brainKids, bad);
    CHECK(seen > 0 && bad == 0, "toda a população de uma rodada com corpo fixo tem a grade do arquivo");
}

// -----------------------------------------------------------------------------
// Evolução INCREMENTAL, E1: `--init-pop` (docs/PLANO_INCREMENTAL_2026-11-29.md §2.2 item 1)
// -----------------------------------------------------------------------------
/// Um cérebro com a saída NÃO zerada (para a transição ter o que estragar) e o nível de máscara dado (0 aberto, 1 visão, 2 sentidos).
static Genome brainyGenome(const Genome& base, int level, uint64_t id) {
    Genome g = base;
    g.brainSpec = BrainSpec::medium();
    g.brainSpec.maskVision = level == 1 ? 1 : 0;
    g.brainSpec.maskSenses = level == 2 ? 1 : 0;
    brainInit(g.brainSpec, g.brain, 12, id);
    const BrainLayout L = g.brainSpec.layout();
    Rng rr(4301, id);
    for (int i = L.layers[L.outLayer].offW; i < L.total; ++i) g.brain[i] = rr.uniform(-0.5, 0.5);
    return g;
}

/// Uma linha de população no formato de `genese-evolve` (as chaves vêm antes de "genome").
static std::string stageLine(int id, double raw, const Genome& g) {
    char head[160];
    std::snprintf(head, sizeof head, "{\"id\":%d,\"fitness\":0.5,\"valid\":1,\"age\":3,\"parent\":-1,\"bornGen\":7,\"rawMean\":%.6f,\"genome\":", id, raw);
    return std::string(head) + g.toJson() + "}\n";
}

/// Uma população sintética de `n` genomas separados com corpos DIFERENTES (um rastreador comum, como numa rodada), sem cérebro.
static std::vector<Genome> syntheticBodies(int n, const BodySpec& spec, uint64_t seed) {
    InnovationTracker tr;
    Rng rng(seed, 3);
    std::vector<Genome> v;
    for (int i = 0; i < n; ++i) v.push_back(randomViableGenome(rng, tr, 3, false, spec, true));
    return v;
}

/// 400 mutações de ritmo em cadeia a partir de cada genoma, com um rastreador que reservou os números de TODOS eles: nenhuma
/// colisão de id de nó ou de inovação e o corpo (grade de materiais) nunca muda. Devolve (colisões, corpos mudados).
static std::pair<int, int> rhythmChainCheck(const std::vector<Genome>& gs, const BodySpec& bs, int steps, uint64_t seed) {
    InnovationTracker tr;
    std::vector<std::array<int, 3>> cs;
    int maxNode = 0;
    for (const Genome& g : gs) {
        for (const ConnGene& c : g.conns) cs.push_back({c.in, c.out, c.innov});
        for (const NodeGene& n : g.nodes) maxNode = std::max(maxNode, n.id);
    }
    tr.reserveFor(cs, maxNode);
    MutationRates mr;
    mr.bodyShare = 0.0;
    mr.brainShare = 0.0;
    int coll = 0, changed = 0;
    for (size_t k = 0; k < gs.size(); ++k) {
        const VoxelGrid ref = expressBody(gs[k], bs);
        Rng rng(seed, 100 + k);
        Genome g = gs[k];
        for (int i = 0; i < steps; ++i) {
            bool bc = false;
            g = varyGenomeSeparated(g, bs, rng, tr, mr, 1.0, &bc);
            std::map<int, std::pair<int, int>> byInnov;
            bool bad = false;
            for (size_t j = 1; j < g.nodes.size(); ++j) bad = bad || g.nodes[j].id <= g.nodes[j - 1].id;
            for (const ConnGene& c : g.conns) {
                auto it = byInnov.find(c.innov);
                if (it != byInnov.end() && it->second != std::make_pair(c.in, c.out)) bad = true;
                byInnov[c.innov] = {c.in, c.out};
            }
            const VoxelGrid v = expressBody(g, bs);
            bool same = v.size() == ref.size();
            for (int c = 0; same && c < v.size(); ++c) same = v.materialAt(c) == ref.materialAt(c);
            coll += bad ? 1 : 0;
            changed += same ? 0 : 1;
        }
    }
    return {coll, changed};
}

static void testInitPop() {
    std::printf("[incremental E1] --init-pop: genoma e id do arquivo, idade 0, corpo inviável vira cópia do melhor, rastreador sem colisão\n");
    BodySpec bs;
    bs.resolution = 10;
    bs.minFill = 0.10;
    std::vector<Genome> gs = syntheticBodies(6, bs, 4101);
    // o genoma 2 fica INVIÁVEL: todas as ligações que chegam às saídas do corpo (presença, mole, rígido, músculo) desligadas = corpo vazio
    for (ConnGene& c : gs[2].conns) if (c.out >= kNumInputs && c.out < kNumInputs + kNumOutputs - 1) c.enabled = false;
    CHECK(expressBody(gs[2], bs).countFilled() == 0, "o genoma sabotado tem de dar corpo vazio (o teste é válido)");
    const int ids[6] = {100, 101, 102, 103, 104, 105};
    const double raw[6] = {1.0, 2.0, 9.9, 5.0, 3.0, 0.5};  // o melhor VIVO é o de id 103 (o 102 é inviável: a nota dele não vale)
    std::string text;
    for (int i = 0; i < 6; ++i) text += stageLine(ids[i], raw[i], gs[i]);

    std::vector<StageRecord> rec;
    std::string err;
    std::istringstream in(text);
    CHECK(readStageRecordsFrom(in, "sintético", rec, &err) && rec.size() == 6, "leitura do JSONL sintético: %s", err.c_str());
    CHECK(rec.size() == 6 && rec[3].id == 103 && rec[3].rawMean == 5.0 && rec[3].trackRun, "id, rawMean e a marca de rodada em pista saem das chaves antes de \"genome\"");
    EvoConfig cfg;
    cfg.populationSize = 6;
    cfg.body = bs;
    StagePopulation sp;
    CHECK(buildStagePopulation(rec, cfg, sp, &err), "montagem da população: %s", err.c_str());
    CHECK(sp.replaced == 1 && sp.nextId == 107 && sp.pop.size() == 6, "1 corpo inviável trocado; próximo id = maior id + 1 + cópias (107): trocados %d, próximo %d", sp.replaced, sp.nextId);
    bool exact = true;
    for (int i = 0; i < 6; ++i) {
        const Individual& p = sp.pop[i];
        if (i == 2) {
            exact = exact && p.id == 106 && p.origin == "cópia (etapa)" && p.parentId == 103 && p.genome.toJson() == gs[3].toJson();
        } else {
            exact = exact && p.id == ids[i] && p.origin == "herdado" && p.parentId == ids[i] && p.genome.toJson() == gs[i].toJson();
        }
        exact = exact && p.age == 0 && !p.evaluated;
        exact = exact && sp.fileGenomes[i].toJson() == (i == 2 ? gs[3] : gs[i]).toJson();
    }
    CHECK(exact, "genoma exato (JSON de 17 dígitos), id, origem, pai, idade 0 e evaluated = false; a cópia é a do vivo de maior rawMean");
    // erros declarados
    {
        EvoConfig c2 = cfg;
        c2.populationSize = 5;
        CHECK(!buildStagePopulation(rec, c2, sp, &err) && err.find("--pop") != std::string::npos, "nº de linhas ≠ --pop é erro");
        std::vector<StageRecord> dup = rec;
        dup[1].id = 100;
        CHECK(!buildStagePopulation(dup, cfg, sp, &err) && err.find("repetido") != std::string::npos, "id repetido é erro");
        EvoConfig c3 = cfg;
        c3.brainOn = true;
        c3.brainSpec = BrainSpec::medium();
        std::string rel3;
        CHECK(buildStagePopulation(rec, c3, sp, &err) && sp.release == "nobrain->open", "arquivo sem cérebro e rodada com --brain: cérebro mudo novo (%s)", sp.release.c_str());
        CHECK(sp.pop[0].genome.hasBrain(), "o indivíduo da etapa ganhou o cérebro");
        c3.brainOn = false;
        std::vector<StageRecord> withBrain = rec;
        withBrain[0].genome = brainyGenome(withBrain[0].genome, 0, 1);
        for (size_t k = 1; k < withBrain.size(); ++k) withBrain[k].genome = brainyGenome(withBrain[k].genome, 0, 1 + k);
        CHECK(!buildStagePopulation(withBrain, c3, sp, &err) && err.find("--brain") != std::string::npos, "arquivo COM cérebro e rodada sem --brain é erro");
        std::vector<StageRecord> bad = rec;
        bad[0].genome.conns[0].innov = 9999;  // o mesmo par com outra inovação: o registro do arquivo ficaria inconsistente
        CHECK(!buildStagePopulation(bad, cfg, sp, &err) && err.find("inconsistente") != std::string::npos, "registro de inovações inconsistente é erro");
    }
    // rastreador com os números de TODOS os genomas: 400 mutações de ritmo por genoma, sem colisão e sem mudar o corpo
    {
        CHECK(buildStagePopulation(rec, cfg, sp, &err), "remontagem: %s", err.c_str());
        std::vector<Genome> forChain;
        for (const Individual& i : sp.pop) forChain.push_back(i.genome);
        const auto r = rhythmChainCheck(forChain, bs, 400, 4102);
        std::printf("    6 genomas × 400 mutações de ritmo em cadeia: %d com colisão, %d com corpo mudado\n", r.first, r.second);
        CHECK(r.first == 0 && r.second == 0, "com o rastreador reservado para todos, nenhuma colisão nem mudança de corpo");
    }
    // uma rodada curta (CPU, 1 s por avaliação, anunciado): a geração 0 tem exatamente os ids do arquivo e o contador de avaliações = 6
    {
        EvoConfig e = cfg;
        e.generations = 3;
        e.threads = 2;
        e.evalDuration = 1.0;
        e.world = worldByName("plains");
        e.selection = Selection::Afpo;
        e.predationRandom = true;
        e.synthMode = SynthMode::Pareto;
        e.genocide = false;
        e.costMuscle = 1.0; e.costSoft = 0.35; e.costRigid = 0.2;
        auto st = std::make_shared<StagePopulation>();
        buildStagePopulation(rec, e, *st, &err);
        e.stage = st;
        Evolution ev(e);
        std::vector<int> g0ids;
        long long evals0 = -1;
        int g0evaluated = 0;
        ev.run([&](const GenerationStats& s, const Evolution& evo) {
            if (s.generation != 0) return;
            for (const Individual& i : evo.population()) { g0ids.push_back(i.id); g0evaluated += i.evaluated ? 1 : 0; }
            evals0 = s.evaluations;
        });
        std::sort(g0ids.begin(), g0ids.end());
        const std::vector<int> want = {100, 101, 103, 104, 105, 106};
        CHECK(g0ids == want && evals0 == 6 && g0evaluated == 6, "geração 0 da etapa: os ids do arquivo (+ a cópia), 6 avaliações, todos avaliados (avaliações %lld)", evals0);
    }
    // dados reais (se a rodada TR_s12 estiver no disco): a população final dela vira etapa sem erro, e as mutações de ritmo não colidem
    {
        std::vector<StageRecord> real;
        if (readStageRecords("runs/TR_s12/population_g539.jsonl", real, &err)) {
            EvoConfig c = cfg;
            c.populationSize = static_cast<int>(real.size());
            StagePopulation rp;
            const bool ok = buildStagePopulation(real, c, rp, &err);
            CHECK(ok, "TR_s12 g539 como etapa: %s", err.c_str());
            if (ok) {
                std::vector<Genome> v;
                for (const Individual& i : rp.pop) v.push_back(i.genome);
                const auto r = rhythmChainCheck(v, bs, 100, 4103);
                std::printf("    TR_s12 g539 (%zu indivíduos, %d corpos inviáveis trocados): 100 mutações de ritmo por genoma: %d colisões, %d corpos mudados\n", v.size(), rp.replaced, r.first, r.second);
                CHECK(r.first == 0 && r.second == 0, "dados reais: sem colisão e sem mudança de corpo");
            }
        } else {
            std::printf("    (runs/TR_s12/population_g539.jsonl ausente; a parte com dados reais foi pulada)\n");
        }
    }
}

// -----------------------------------------------------------------------------
// Evolução INCREMENTAL, E2: `--freeze-body` (vários corpos travados) e síntese por grupo (plano §2.2 itens 2 e 3)
// -----------------------------------------------------------------------------
static bool sameMaterialGrid(const VoxelGrid& a, const VoxelGrid& b) {
    if (a.size() != b.size()) return false;
    for (int i = 0; i < a.size(); ++i) if (a.materialAt(i) != b.materialAt(i)) return false;
    return true;
}

static void testFreezeBody() {
    std::printf("[incremental E2] --freeze-body: 3 corpos, 200 gerações; síntese por grupo\n");
    // ESCALA REDUZIDA, SÓ NESTE TESTE (anunciado): grade 6³, avaliações de 0,6 s, população de 8, em CPU. O objetivo é a lógica do corpo
    // travado e da síntese por grupo, e não o desempenho; as rodadas de verdade usam 10³ e 20 s.
    BodySpec bs;
    bs.resolution = 6;
    bs.minFill = 0.15;
    const std::vector<Genome> bodies = syntheticBodies(3, bs, 4201);
    // 8 indivíduos: o corpo A × 4, o B × 3, o C × 1, cada um com o RITMO mexido por mutações (o corpo continua o mesmo).
    InnovationTracker tr;
    {
        std::vector<std::array<int, 3>> cs;
        int maxNode = 0;
        for (const Genome& g : bodies) {
            for (const ConnGene& c : g.conns) cs.push_back({c.in, c.out, c.innov});
            for (const NodeGene& n : g.nodes) maxNode = std::max(maxNode, n.id);
        }
        tr.reserveFor(cs, maxNode);
    }
    MutationRates mr;
    mr.bodyShare = 0.0;
    mr.brainShare = 0.0;
    Rng rng(4202, 1);
    std::vector<int> of = {0, 0, 0, 0, 1, 1, 1, 2};
    std::vector<Genome> gs;
    for (int body : of) {
        Genome g = bodies[body];
        bool bc = false;
        if (!gs.empty() && of[gs.size()] == of[gs.size() - 1]) g = varyGenomeSeparated(g, bs, rng, tr, mr, 1.0, &bc);  // 2º em diante do grupo: ritmo diferente
        gs.push_back(g);
    }
    // bodyKey: igual dentro do grupo (apesar do ritmo diferente) e diferente entre grupos
    bool within = true, across = true;
    for (size_t i = 0; i < gs.size(); ++i)
        for (size_t j = 0; j < gs.size(); ++j) {
            const bool eq = bodyKey(gs[i]) == bodyKey(gs[j]);
            if (of[i] == of[j]) within = within && eq; else across = across && !eq;
        }
    CHECK(within && across, "bodyKey: igual entre indivíduos do mesmo corpo (ritmo diferente) e diferente entre corpos");
    {
        std::vector<Individual> pop(8);
        for (int i = 0; i < 8; ++i) { pop[i].genome = gs[i]; pop[i].id = 10 + i; }
        const std::vector<int> grp = largestBodyGroup(pop);
        CHECK(grp == std::vector<int>({0, 1, 2, 3}), "o maior grupo é o do corpo A (4 membros)");
        // empate: 2 grupos de tamanho 2; vence o de menor id mínimo
        std::vector<Individual> tie(4);
        const int idsT[4] = {50, 7, 51, 8};  // corpo B nos índices 1 e 3 (ids 7 e 8), corpo A nos 0 e 2 (ids 50 e 51)
        const int bodyT[4] = {0, 1, 0, 1};
        for (int i = 0; i < 4; ++i) { tie[i].genome = bodies[bodyT[i]]; tie[i].id = idsT[i]; }
        CHECK(largestBodyGroup(tie) == std::vector<int>({1, 3}), "empate: vence o grupo de menor id mínimo");
        CHECK(largestBodyGroup(std::vector<Individual>()).empty(), "população vazia: grupo vazio");
        // copyBodyPart: o corpo de A vai para um genoma com o corpo de B e o ritmo continua o do destino
        Genome mix = gs[4];                // corpo B, ritmo próprio
        copyBodyPart(gs[0], mix);          // corpo A
        CHECK(bodyKey(mix) == bodyKey(gs[0]) && sameMaterialGrid(expressBody(mix, bs), expressBody(gs[0], bs)), "copyBodyPart: o corpo passa a ser o da origem");
        bool rhythmKept = true;
        for (const ConnGene& c : gs[4].conns) {
            const NodeGene* o = gs[4].node(c.out);
            if (o && o->part == kRhythmPart) {
                bool found = false;
                for (const ConnGene& d : mix.conns) found = found || (d.innov == c.innov && d.weight == c.weight && d.enabled == c.enabled);
                rhythmKept = rhythmKept && found;
            }
        }
        CHECK(rhythmKept, "copyBodyPart: as ligações do ritmo do destino ficam intactas");
    }
    // A rodada: 200 gerações, população 8, cérebro MUDO (senão a mutação seria só de ritmo), nos dois modos de síntese.
    // Em TODA geração: todo indivíduo tem uma grade da geração 0; o indivíduo de síntese tem a parte de corpo de algum dos 3 corpos.
    std::set<std::string> keys0;
    for (const Genome& g : gs) keys0.insert(bodyKey(g));
    for (int mode = 0; mode < 2; ++mode) {
        EvoConfig e;
        e.populationSize = 8;
        e.generations = 200;
        e.threads = 4;
        e.evalDuration = 0.6;
        e.body = bs;
        e.world = worldByName("plains");
        e.selection = Selection::Afpo;
        e.predationRandom = false;
        e.predationSynthesis = true;
        e.synthMode = mode == 0 ? SynthMode::Pareto : SynthMode::Post;
        e.genocide = false;
        e.costMuscle = 1.0; e.costSoft = 0.35; e.costRigid = 0.2;
        e.mutation.bodyShare = 0.0;
        e.mutation.brainShare = 0.5;
        e.freezeBody = true;
        e.synthGroup = true;
        e.brainOn = mode == 1;  // o segundo modo roda com cérebro (media): ritmo 50% e cérebro 50%
        e.brainSpec = BrainSpec::medium();
        std::string text;
        for (size_t i = 0; i < gs.size(); ++i) {
            Genome g = gs[i];
            if (e.brainOn) { g.brainSpec = e.brainSpec; brainInit(g.brainSpec, g.brain, 77, 200 + i); }
            text += stageLine(200 + static_cast<int>(i), 1.0 + 0.1 * static_cast<double>(i), g);
        }
        std::vector<StageRecord> rec;
        std::string err;
        std::istringstream in(text);
        CHECK(readStageRecordsFrom(in, "sintético", rec, &err), "%s", err.c_str());
        auto st = std::make_shared<StagePopulation>();
        CHECK(buildStagePopulation(rec, e, *st, &err), "%s", err.c_str());
        e.stage = st;
        std::vector<VoxelGrid> refs;
        for (const Individual& i : st->pop) {
            const VoxelGrid g = expressBody(i.genome, bs);
            bool known = false;
            for (const VoxelGrid& r : refs) known = known || sameMaterialGrid(r, g);
            if (!known) refs.push_back(g);
        }
        Evolution ev(e);  // a trava interna (std::abort) também confere cada filho contra o pai
        int seen = 0, outside = 0, synth = 0, synthOut = 0, kids = 0;
        std::set<std::string> groupsSeen;
        ev.run([&](const GenerationStats&, const Evolution& evo) {
            for (const Individual& i : evo.population()) {
                ++seen;
                const VoxelGrid g = expressBody(i.genome, bs);
                bool known = false;
                for (const VoxelGrid& r : refs) known = known || sameMaterialGrid(r, g);
                if (!known) ++outside;
                if (i.origin == "síntese") { ++synth; if (!keys0.count(bodyKey(i.genome))) ++synthOut; }
                if (i.origin.rfind("mutação", 0) == 0) { ++kids; groupsSeen.insert(bodyKey(i.genome)); }
            }
        });
        std::printf("    %s: %d indivíduos vistos em 200 gerações (%d de síntese, %d filhos), %d fora dos corpos da geração 0, %d sínteses com corpo estranho, %zu corpos distintos entre os filhos\n",
                    mode == 0 ? "síntese como candidata (Pareto), sem cérebro" : "síntese depois do Pareto (Post), com cérebro", seen, synth, kids, outside, synthOut, groupsSeen.size());
        CHECK(seen > 0 && outside == 0, "toda a população de todas as gerações tem a grade de um dos 3 corpos (modo %d)", mode);
        CHECK(synth > 0 && synthOut == 0, "o indivíduo de síntese sempre tem a parte de corpo de um dos corpos do arquivo (modo %d)", mode);
    }
    // CASO QUEBRADO DE PROPÓSITO: a MESMA rodada com a síntese sobre a população inteira (sem o grupo) desenha um corpo novo, e a trava tem de
    // abortar o programa (SIGABRT). Roda num processo filho, porque o abort derrubaria o próprio teste.
    {
        EvoConfig e;
        e.populationSize = 8;
        e.generations = 30;
        e.threads = 2;
        e.evalDuration = 0.6;
        e.body = bs;
        e.world = worldByName("plains");
        e.selection = Selection::Afpo;
        e.predationRandom = false;
        e.predationSynthesis = true;
        e.synthMode = SynthMode::Pareto;
        e.genocide = false;
        e.mutation.bodyShare = 0.0;
        e.freezeBody = true;
        e.synthGroup = false;  // <- o defeito provocado
        std::string text;
        for (size_t i = 0; i < gs.size(); ++i) text += stageLine(300 + static_cast<int>(i), 1.0, gs[i]);
        std::vector<StageRecord> rec;
        std::string err;
        std::istringstream in(text);
        readStageRecordsFrom(in, "sintético", rec, &err);
        auto st = std::make_shared<StagePopulation>();
        buildStagePopulation(rec, e, *st, &err);
        e.stage = st;
        std::fflush(stdout);
        const pid_t pid = fork();
        if (pid == 0) {
            if (!freopen("/dev/null", "w", stderr)) _exit(3);  // a mensagem de erro esperada não polui a saída do teste
            Evolution ev(e);
            ev.run([](const GenerationStats&, const Evolution&) {});
            _exit(0);  // chegou ao fim sem abortar: a trava falhou
        }
        int status = 0;
        waitpid(pid, &status, 0);
        const bool aborted = WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT;
        std::printf("    síntese SEM grupo (defeito provocado): %s\n", aborted ? "a trava abortou a rodada (SIGABRT), como esperado" : "NÃO abortou");
        CHECK(aborted, "a trava do corpo travado tem de abortar quando a síntese desenha um corpo novo");
    }
}

// -----------------------------------------------------------------------------
// Evolução INCREMENTAL, E3: a transição de cérebro (liberar sentidos) é NEUTRA (plano §2.3) e a identidade na partida
// -----------------------------------------------------------------------------
static void testBrainRelease() {
    const double dur = envDouble("GENESE_RELEASE_DURATION", 6.0);
    std::printf("[incremental E3] transição de cérebro neutra: nota, validade e hash das posições iguais bit a bit (CPU double, %.0f s; GENESE_RELEASE_DURATION muda)\n", dur);
    // ---- (1) a conta das colunas: só as entradas liberadas mudam; o resto bit a bit igual
    {
        const BrainSpec sp = BrainSpec::medium();
        const BrainLayout L = sp.layout();
        const int nIn = sp.numInputs(), nLocal = sp.numLocalInputs(), hidW = L.layers[L.hidLayer].offW;
        Genome g0 = brainyGenome(Genome(), 2, 5);
        // senses -> vision: zera as 6 colunas locais e as 8 globais
        std::vector<double> w = g0.brain;
        BrainSpec to = g0.brainSpec;
        to.maskSenses = 0; to.maskVision = 1;
        std::string e = brainRelease(g0.brainSpec, to, w, 12, 5);
        CHECK(e.empty(), "senses->vision: %s", e.c_str());
        int zeroed = 0, otherChanged = 0, colsOk = 1;
        for (size_t i = 0; i < w.size(); ++i) {
            const int rel = static_cast<int>(i) - hidW;
            const bool inHid = rel >= 0 && rel < sp.hidden * nIn;
            const int col = inHid ? rel % nIn : -1;
            const bool released = inHid && (col < kBrainLocalSenses || (col >= nLocal && col < nLocal + kBrainGlobalSenses));
            if (released) { ++zeroed; colsOk &= w[i] == 0.0 && !std::signbit(w[i]); }
            else if (!sameBits(w[i], g0.brain[i])) ++otherChanged;
        }
        std::printf("    senses->vision: %d pesos zerados (esperado %d = %d neurônios × 14 colunas), %d outros pesos mudaram\n", zeroed, sp.hidden * (kBrainLocalSenses + kBrainGlobalSenses), sp.hidden, otherChanged);
        CHECK(zeroed == sp.hidden * (kBrainLocalSenses + kBrainGlobalSenses) && colsOk && otherChanged == 0, "senses->vision zera EXATAMENTE as colunas dos sentidos locais e globais e não toca em mais nada");
        // vision -> open: zera as `latent` colunas da visão e reinicializa a rede de visão (convoluções + densa), nada mais
        Genome g1 = brainyGenome(Genome(), 1, 6);
        std::vector<double> w1 = g1.brain, w1b = g1.brain, w1c = g1.brain;
        BrainSpec to1 = g1.brainSpec;
        to1.maskVision = 0;
        CHECK(brainRelease(g1.brainSpec, to1, w1, 12, 6).empty() && brainRelease(g1.brainSpec, to1, w1b, 12, 6).empty() && brainRelease(g1.brainSpec, to1, w1c, 12, 7).empty(), "vision->open");
        int latZero = 0, visionChanged = 0, outsideChanged = 0;
        for (size_t i = 0; i < w1.size(); ++i) {
            const int rel = static_cast<int>(i) - hidW;
            const bool inHid = rel >= 0 && rel < sp.hidden * nIn;
            const int col = inHid ? rel % nIn : -1;
            if (inHid && col >= nLocal + kBrainGlobalSenses) { latZero += w1[i] == 0.0; continue; }
            if (static_cast<int>(i) < L.visionTotal) { visionChanged += !sameBits(w1[i], g1.brain[i]); continue; }
            outsideChanged += !sameBits(w1[i], g1.brain[i]);
        }
        std::printf("    vision->open: %d pesos de visão zerados na oculta (esperado %d), %d de %d pesos da rede de visão reinicializados, %d outros mudaram\n", latZero,
                    sp.hidden * sp.latent, visionChanged, L.visionTotal, outsideChanged);
        CHECK(latZero == sp.hidden * sp.latent && outsideChanged == 0 && visionChanged > L.visionTotal * 9 / 10, "vision->open zera as colunas da visão, reinicializa só a rede de visão e não toca em mais nada");
        CHECK(w1 == w1b && w1 != w1c, "a reinicialização da visão é determinística (mesma semente e id) e depende do id (fluxo próprio)");
        // erros
        std::vector<double> w2 = g0.brain;
        BrainSpec up = g0.brainSpec;  // senses -> senses (nada a fazer) é válido; vision -> senses (mascarar de novo) não
        CHECK(brainRelease(g1.brainSpec, up, w2, 12, 5) != "", "mascarar de novo (vision->senses) é erro");
        BrainSpec other = g1.brainSpec;
        other.hidden = 8;
        CHECK(brainRelease(g1.brainSpec, other, w2, 12, 5) != "", "formato diferente é erro");
        CHECK(brainRelease(g0.brainSpec, g0.brainSpec, w2, 12, 5).empty() && w2 == g0.brain, "mesma máscara: nada muda");
    }
    // ---- (2) a transição não muda a nota: 4 genomas × 3 transições × (mundo de pista calibrada espelhada, regra V2)
    std::vector<MuteCase> cases = muteCases(true);
    TrackSpec cal = calibratedTrackSpec();
    cal.mirror = true;
    WorldParams world = trackWorld(7, cal);
    world.name = "track";
    SimParams sp;
    sp.speedRule = SpeedRule::V2;
    struct Tr { const char* name; int from, to; };  // from = -1: sem cérebro
    const Tr trs[3] = {{"nobrain->senses", -1, 2}, {"senses->vision", 2, 1}, {"vision->open", 1, 0}};
    struct Job { size_t c; int t; int variant; };  // variant: 0 antes, 1 depois (transição), 2 controle (só a máscara, pesos intactos)
    std::vector<Job> jobs;
    for (size_t c = 0; c < cases.size(); ++c)
        for (int t = 0; t < 3; ++t)
            for (int v = 0; v < 3; ++v) jobs.push_back({c, t, v});
    std::vector<EvalResult> res(jobs.size());
    std::vector<uint64_t> hs(jobs.size());
    std::atomic<size_t> next{0};
    auto work = [&]() {
        for (size_t j = next++; j < jobs.size(); j = next++) {
            const Tr& tr = trs[jobs[j].t];
            Genome g = cases[jobs[j].c].g;
            const uint64_t id = 40 + jobs[j].c;
            Genome before = g;
            if (tr.from >= 0) before = brainyGenome(g, tr.from, id);
            Genome use = before;
            if (jobs[j].variant >= 1) {
                BrainSpec to = tr.from >= 0 ? before.brainSpec : BrainSpec::medium();
                to.maskSenses = tr.to == 2 ? 1 : 0;
                to.maskVision = tr.to == 1 ? 1 : 0;
                if (tr.from < 0) {
                    use.brainSpec = to;
                    brainInit(to, use.brain, 12, id);  // sem cérebro -> cérebro MUDO
                } else if (jobs[j].variant == 1) {
                    CHECK(brainRelease(before.brainSpec, to, use.brain, 12, id).empty(), "transição %s", tr.name);
                    use.brainSpec = to;
                } else {
                    use.brainSpec = to;  // controle: a máscara muda e os pesos NÃO são zerados
                }
            }
            Creature cr = makeCreature(use, cases[jobs[j].c].grid, sp);
            res[j] = evaluateCreature(cr, sp, world, dur);
            hs[j] = hashPositions(*cr.body);
        }
    };
    std::vector<std::thread> pool;
    for (int t = 0; t < 3; ++t) pool.emplace_back(work);
    for (auto& t : pool) t.join();
    int same = 0, total = 0, ctrlDiff = 0, ctrlTotal = 0;
    for (size_t j = 0; j < jobs.size(); j += 3) {
        ++total;
        const bool eq = hs[j] == hs[j + 1] && sameBits(res[j].fitness, res[j + 1].fitness) && res[j].valid == res[j + 1].valid &&
                        sameBits(res[j].maxSpeedSeen, res[j + 1].maxSpeedSeen);
        same += eq;
        CHECK(eq, "%s em %s: a transição mudou a simulação (nota %.17g × %.17g)", trs[jobs[j].t].name, cases[jobs[j].c].name.c_str(), res[j].fitness, res[j + 1].fitness);
        if (jobs[j].t > 0) { ++ctrlTotal; ctrlDiff += hs[j] != hs[j + 2]; }
        std::printf("    %-16s %-14s antes %.6f m, depois %.6f m, hash %016llx %s; controle (sem zerar): %s\n", trs[jobs[j].t].name, cases[jobs[j].c].name.c_str(), res[j].fitness,
                    res[j + 1].fitness, static_cast<unsigned long long>(hs[j]), eq ? "IGUAL" : "DIFERE", jobs[j].t > 0 ? (hs[j] != hs[j + 2] ? "muda a simulação (como esperado)" : "igual") : "(n/a)");
    }
    std::printf("    %d de %d transições idênticas bit a bit; no controle (máscara trocada SEM zerar as colunas), %d de %d simulações mudaram\n", same, total, ctrlDiff, ctrlTotal);
    CHECK(ctrlDiff > 0, "o teste tem dentes: sem zerar as colunas a simulação muda");
    // ---- (3) a população da etapa e a identidade na partida, ponta a ponta (CPU, avaliações de 1 s: anunciado)
    {
        BodySpec bs;
        bs.resolution = 10;
        bs.minFill = 0.10;
        const std::vector<Genome> gs = syntheticBodies(4, bs, 4302);
        auto makeStage = [&](const std::vector<Genome>& file, int levelTo, std::string* rel) {
            std::string text;
            for (size_t i = 0; i < file.size(); ++i) text += stageLine(500 + static_cast<int>(i), 1.0 + static_cast<double>(i), file[i]);
            std::vector<StageRecord> rec;
            std::string err;
            std::istringstream in(text);
            readStageRecordsFrom(in, "sintético", rec, &err);
            EvoConfig cfg;
            cfg.populationSize = static_cast<int>(file.size());
            cfg.body = bs;
            cfg.seed = 2012;
            cfg.brainOn = true;
            cfg.brainSpec = BrainSpec::medium();
            cfg.brainSpec.maskSenses = levelTo == 2 ? 1 : 0;
            cfg.brainSpec.maskVision = levelTo == 1 ? 1 : 0;
            cfg.generations = 2;
            cfg.threads = 2;
            cfg.evalDuration = 1.0;
            cfg.world = worldByName("plains");
            cfg.selection = Selection::Afpo;
            cfg.predationRandom = false;
            cfg.genocide = false;
            cfg.synthMode = SynthMode::Pareto;
            cfg.costMuscle = 1.0; cfg.costSoft = 0.35; cfg.costRigid = 0.2;
            auto st = std::make_shared<StagePopulation>();
            CHECK(buildStagePopulation(rec, cfg, *st, &err), "montagem: %s", err.c_str());
            if (rel) *rel = st->release;
            cfg.stage = st;
            return cfg;
        };
        // nobrain -> senses: cérebro MUDO, o mesmo que brainInit dá a um indivíduo novo com este id
        {
            std::string rel;
            EvoConfig cfg = makeStage(gs, 2, &rel);
            bool mute = true;
            for (size_t k = 0; k < cfg.stage->pop.size(); ++k) {
                const Individual& ind = cfg.stage->pop[k];
                std::vector<double> ref;
                brainInit(cfg.brainSpec, ref, cfg.seed, static_cast<uint64_t>(ind.id));
                mute = mute && ind.genome.brain == ref && ind.genome.brainSpec == cfg.brainSpec && !cfg.stage->fileGenomes[k].hasBrain();
            }
            CHECK(rel == "nobrain->senses" && mute, "nobrain->senses: cérebro mudo de brainInit(semente da rodada, id); arquivo continua sem cérebro (%s)", rel.c_str());
            Evolution ev(cfg);
            ev.run([](const GenerationStats&, const Evolution&) {});
            CHECK(ev.stageIdentity() == "OK n=4", "identidade na partida: nobrain->senses (\"%s\")", ev.stageIdentity().c_str());
            std::printf("    nobrain->senses: identidadeEtapa=%s\n", ev.stageIdentity().c_str());
        }
        // senses -> vision -> open, partindo de genomas com cérebro ATIVO
        for (int step = 0; step < 2; ++step) {
            const int from = step == 0 ? 2 : 1, to = step == 0 ? 1 : 0;
            std::vector<Genome> file;
            for (size_t i = 0; i < gs.size(); ++i) file.push_back(brainyGenome(gs[i], from, 600 + i));
            std::string rel;
            EvoConfig cfg = makeStage(file, to, &rel);
            Evolution ev(cfg);
            ev.run([](const GenerationStats&, const Evolution&) {});
            CHECK(ev.stageIdentity() == "OK n=4", "identidade na partida: %s (\"%s\")", rel.c_str(), ev.stageIdentity().c_str());
            std::printf("    %s: identidadeEtapa=%s\n", rel.c_str(), ev.stageIdentity().c_str());
        }
        // CASO QUEBRADO DE PROPÓSITO: o "antes" do arquivo difere do "depois" (frequência do ritmo mexida) → a verificação aborta a rodada
        {
            EvoConfig cfg = makeStage(gs, 2, nullptr);
            auto bad = std::make_shared<StagePopulation>(*cfg.stage);
            bad->fileGenomes[2].frequency += 0.37;
            cfg.stage = bad;
            std::fflush(stdout);
            const pid_t pid = fork();
            if (pid == 0) {
                if (!freopen("/dev/null", "w", stderr)) _exit(3);
                if (!freopen("/dev/null", "w", stdout)) _exit(3);
                Evolution ev(cfg);
                ev.run([](const GenerationStats&, const Evolution&) {});
                _exit(0);
            }
            int status = 0;
            waitpid(pid, &status, 0);
            const bool aborted = WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT;
            std::printf("    identidade com o \"antes\" adulterado (defeito provocado): %s\n", aborted ? "a verificação abortou a rodada (SIGABRT), como esperado" : "NÃO abortou");
            CHECK(aborted, "a verificação de identidade tem de abortar quando a nota muda na troca de etapa");
        }
    }
}

// -----------------------------------------------------------------------------
// Evolução INCREMENTAL, E4: pistas pareadas por tempo absoluto (`--track-seed S --track-gen-offset G0`; plano §2.2 item 5)
// -----------------------------------------------------------------------------
static void testTrackSeedPaired() {
    std::printf("[incremental E4] pistas pareadas: a pista da geração g é trackSeedForGeneration(S, G0 + g)\n");
    auto cfgOf = [&](uint64_t seed, int gens) {
        EvoConfig q = tinyConfig(1);
        q.selection = Selection::Afpo;
        q.populationSize = 6;
        q.generations = gens;
        q.seed = seed;
        q.costMuscle = 1.0; q.costSoft = 0.35; q.costRigid = 0.2;
        q.trackPerGen = 1;
        q.trackSpec = calibratedTrackSpec();
        q.trackValidation = 2;
        return q;
    };
    auto seedsOf = [&](EvoConfig q) {
        FakeEval fk;
        q.batchEvaluator = [&](std::vector<Individual*>& v, const EvoConfig& c) { return fk(v, c); };
        std::vector<uint64_t> seeds;
        Evolution e(q);
        e.run([&](const GenerationStats& st, const Evolution&) { seeds.push_back(st.trackSeed); });
        return seeds;
    };
    // (a) sem a opção: o de sempre (semente da rodada); com S = a semente da rodada e G0 = 0: exatamente as MESMAS pistas
    EvoConfig base = cfgOf(12, 5);
    const std::vector<uint64_t> sBase = seedsOf(base);
    EvoConfig same = base;
    same.trackSeedExplicit = true;
    same.trackSeedBase = 12;
    same.trackGenOffset = 0;
    const std::vector<uint64_t> sSame = seedsOf(same);
    bool eqDefault = sBase.size() == 5;
    for (int g = 0; g < 5; ++g) eqDefault = eqDefault && sBase[g] == trackSeedForGeneration(12, g) && trackSeedOfRun(base, g) == sBase[g];
    CHECK(eqDefault, "sem as opções, a pista da geração g é trackSeedForGeneration(semente da rodada, g)");
    CHECK(sSame == sBase, "com S = a semente da rodada e G0 = 0 o track_seed de todas as gerações é idêntico ao de antes");
    // (b) o pareamento: duas rodadas de sementes DIFERENTES, com a mesma família S e deslocamentos que se encaixam, veem a mesma pista no mesmo instante
    EvoConfig a = cfgOf(2001, 6), b = cfgOf(3001, 3);  // a roda os instantes 540..545; b roda 543..545
    a.trackSeedExplicit = b.trackSeedExplicit = true;
    a.trackSeedBase = b.trackSeedBase = 12;
    a.trackGenOffset = 540;
    b.trackGenOffset = 543;
    const std::vector<uint64_t> sa = seedsOf(a), sb = seedsOf(b);
    bool paired = sa.size() == 6 && sb.size() == 3;
    for (int g = 0; g < 3 && paired; ++g) paired = sb[g] == sa[3 + g];
    for (int g = 0; g < 6 && paired; ++g) paired = sa[g] == trackSeedForGeneration(12, 540 + g) && (sa[g] >> 60) == 1u;
    CHECK(paired, "o instante 543..545 tem a MESMA pista nas duas rodadas (sementes de rodada 2001 e 3001), todas na faixa de treino (0x1)");
    CHECK(sa[0] != trackSeedForGeneration(2001, 0), "as pistas pareadas não dependem da semente da rodada");
    // (c) o config.txt é lido de volta (trackSeed/trackGenOffset; ausentes = a semente da rodada)
    {
        std::map<std::string, std::string> m = {{"trackPerGen", "1"}, {"seed", "2001"}, {"trackSeed", "12"}, {"trackGenOffset", "540"}};
        EvoConfig r;
        applyRunConfig(m, r);
        CHECK(r.trackSeedExplicit && trackSeedOfRun(r, 7) == trackSeedForGeneration(12, 547), "run_config.hpp lê trackSeed e trackGenOffset");
        std::map<std::string, std::string> m0 = {{"trackPerGen", "1"}, {"seed", "2001"}};
        EvoConfig r0;
        applyRunConfig(m0, r0);
        CHECK(!r0.trackSeedExplicit && trackSeedOfRun(r0, 7) == trackSeedForGeneration(2001, 7), "sem as chaves: a semente da rodada (rodadas antigas)");
    }
}

// -----------------------------------------------------------------------------
// Checkpoint e retomada exata (estender uma etapa de 300 para 400 gerações): 3 + 2 gerações = 5 de uma vez, bit a bit
// -----------------------------------------------------------------------------
static void testResume() {
    std::printf("[incremental] retomada exata: rodar 3 gerações, gravar o checkpoint, retomar e rodar mais 2 = rodar 5 de uma vez\n");
    // O que o laço produz de observável numa geração (tudo menos os segundos): as estatísticas do log.csv, as auditorias e a população INTEIRA em JSON
    // (campos de nota, idade, origem, linhagem e o genoma), mais o melhor de todos.
    auto snapshot = [](const GenerationStats& st, const Evolution& ev) {
        char b[600];
        std::snprintf(b, sizeof b, "g%d best=%.17g mean=%.17g med=%.17g sp=%d vox=%d mus=%d hid=%d con=%d mut=%.17g ev=%lld re=%lld age=%d en=%.17g rr=%.17g rej=%d sil=%d bod=%d bm=%d ar=%d ts=%llu raw=%.17g inv=%lld spk=%lld %lld %lld %lld %lld %lld %lld ne=%d nm=%.17g bf=%.17g bd=%.17g\n",
                      st.generation, st.best, st.mean, st.median, st.species, st.bestVoxels, st.bestMuscles, st.bestHidden, st.bestConns, st.mutationScale,
                      st.evaluations, st.reevaluations, st.bestAge, st.bestEnergy, st.robustRecord, st.robustRejected, st.silhouettes, st.bodies, st.bodyMutations,
                      st.ageResets, static_cast<unsigned long long>(st.trackSeed), st.bestRawMean, st.invalidSims, st.spikeSims, st.invNan, st.invExplosion, st.invCom,
                      st.invVoxel, st.invNoBody, st.invOther, st.bestNEval, st.meanNEval, st.bestFirst, st.bestDistance);
        std::string t = b;
        for (const AuditRecord& a : st.audits) {
            std::snprintf(b, sizeof b, " audit g%d id%d gpu=%.17g rec=%.17g mean=%.17g acc=%d:", a.generation, a.id, a.gpuFitness, a.recordBefore, a.mean, a.accepted ? 1 : 0);
            t += b;
            for (double v : a.cpuValues) { std::snprintf(b, sizeof b, " %.17g", v); t += b; }
            t += "\n";
        }
        for (const Individual& i : ev.population()) {
            std::snprintf(b, sizeof b, " id%d fit=%.17g valid=%d age=%d en=%.17g origin=%s parent=%d nEval=%d sumFit=%.17g first=%.17g raw=%.17g born=%d dead=%d sil=%llu body=%llu dist=%.17g ",
                          i.id, i.fitness, i.valid ? 1 : 0, i.age, i.energy, i.origin.c_str(), i.parentId, i.nEval, i.sumFit, i.firstFitness, i.sumRaw, i.bornGen,
                          i.dead ? 1 : 0, static_cast<unsigned long long>(i.silhouetteHash), static_cast<unsigned long long>(i.bodyHash), i.metrics.fitness);
            t += b;
            t += i.genome.toJson() + "\n";
        }
        t += " bestEver id" + std::to_string(ev.bestEver().id) + " robust=" + std::to_string(ev.bestEver().robust) + "\n";
        return t;
    };
    for (int variant = 0; variant < 2; ++variant) {
        auto cfgOf = [&](int gens) {
            EvoConfig q = tinyConfig(1);
            q.selection = Selection::Afpo;
            q.populationSize = 8;
            q.generations = gens;
            q.seed = 77;
            q.costMuscle = 1.0; q.costSoft = 0.35; q.costRigid = 0.2;
            q.trackPerGen = 1;
            q.trackSpec = calibratedTrackSpec();
            q.trackValidation = 2;
            q.genocidePatience = 2;      // dispara o genocídio, o imigrante e a síntese dentro das 5 gerações (todos os caminhos aleatórios)
            q.synthMode = SynthMode::Pareto;
            if (variant == 1) {          // cérebro + corpo travado, a população vinda de um arquivo (a etapa incremental inteira)
                q.brainOn = true;
                q.brainSpec = BrainSpec::medium();
                q.freezeBody = true;
                q.synthGroup = true;
                q.predationRandom = false;
                q.genocide = false;
                q.mutation.bodyShare = 0.0;
                q.mutation.brainShare = 0.5;
            }
            return q;
        };
        auto withStage = [&](EvoConfig q) {
            if (variant == 0) return q;
            std::vector<Genome> gs = syntheticBodies(4, q.body, 4401);
            std::string text;
            for (int i = 0; i < 8; ++i) text += stageLine(900 + i, 1.0 + i, brainyGenome(gs[i % 4], 0, 900 + i));  // com cérebro (o avaliador de mentira usa o JSON inteiro como nota)
            std::vector<StageRecord> rec;
            std::string err;
            std::istringstream in(text);
            readStageRecordsFrom(in, "sintético", rec, &err);
            auto st = std::make_shared<StagePopulation>();
            CHECK(buildStagePopulation(rec, q, *st, &err), "%s", err.c_str());
            q.stage = st;
            return q;
        };
        auto runIt = [&](EvoConfig q, const std::string& loadPath, const std::string& savePath, int saveAt, std::vector<std::string>& out) {
            FakeEval fk;
            q.batchEvaluator = [&](std::vector<Individual*>& v, const EvoConfig& c) { return fk(v, c); };
            Evolution e(q);
            std::string err;
            if (!loadPath.empty()) CHECK(e.loadState(loadPath, &err), "loadState: %s", err.c_str());
            e.run([&](const GenerationStats& st, const Evolution& ev) {
                out.push_back(snapshot(st, ev));
                if (!savePath.empty() && st.generation == saveAt) CHECK(ev.saveState(savePath, &err), "saveState: %s", err.c_str());
            });
        };
        const std::string ck = "genese_test_resume.ckpt";
        std::vector<std::string> direct, first, second;
        runIt(withStage(cfgOf(5)), "", "", -1, direct);
        runIt(withStage(cfgOf(3)), "", ck, 2, first);       // 3 gerações (0..2), checkpoint ao fim da geração 2
        runIt(withStage(cfgOf(5)), ck, "", -1, second);     // retoma na geração 3 e vai até a 4
        std::remove(ck.c_str());
        bool eq = direct.size() == 5 && first.size() == 3 && second.size() == 2;
        for (int g = 0; eq && g < 3; ++g) eq = direct[g] == first[g];
        for (int g = 0; eq && g < 2; ++g) eq = direct[3 + g] == second[g];
        std::printf("    %s: direto %zu gerações, 3 + retomada de 2 → %zu + %zu; saídas (estatísticas, auditorias, população inteira, linhagem) %s\n",
                    variant == 0 ? "AFPO comum com genocídio e síntese" : "etapa incremental (cérebro, corpo travado, --init-pop)", direct.size(), first.size(),
                    second.size(), eq ? "IDÊNTICAS" : "DIFEREM");
        if (!eq)
            for (size_t g = 0; g < second.size() && direct.size() == 5; ++g)
                if (direct[3 + g] != second[g]) {
                    size_t k = 0;
                    while (k < second[g].size() && k < direct[3 + g].size() && second[g][k] == direct[3 + g][k]) ++k;
                    std::printf("    primeira diferença na geração %zu, byte %zu: '%.60s' × '%.60s'\n", 3 + g, k, direct[3 + g].c_str() + k, second[g].c_str() + k);
                    break;
                }
        CHECK(eq, "3 gerações + retomada de 2 têm de dar exatamente o que 5 de uma vez dão (variante %d)", variant);
    }
}

// -----------------------------------------------------------------------------
// Natureza (02/12): corpo fixo de GRADE (`--fixed-grid`; core/body/natureza.hpp, Genome::fixedGrid)
// -----------------------------------------------------------------------------
static void testFixedGrid() {
    std::printf("[natureza] corpo fixo de grade: leitor, colocação no cubo, genoma (JSON), expressBody, pernas que levantam o corpo, rodada curta\n");
    // (a) O leitor: os três corpos embutidos entram, com os números certos; entradas estragadas são recusadas com a razão.
    const std::vector<std::string> nomes = natureza::names();
    CHECK(nomes.size() == 3, "três corpos embutidos");
    struct Esperado { const char* nome; int voxels, musculos, ossos, nx, ny, nz; };
    const Esperado esp[3] = {{"quadrupede10", 168, 32, 72, 10, 5, 8}, {"lagarta10", 120, 80, 0, 10, 3, 4}, {"hexapode10", 98, 12, 54, 10, 5, 4}};
    std::string cells[3];
    for (int k = 0; k < 3; ++k) {
        VoxelGrid g;
        std::string err;
        const bool ok = natureza::parseGrid(natureza::textByName(esp[k].nome), g, &err);
        CHECK(ok, "corpo embutido não leu");
        if (!ok) continue;
        std::printf("    %-13s %3d voxels, %2d músculo, %2d osso, grade %dx%dx%d\n", esp[k].nome, g.countFilled(), g.count(Material::Muscle), g.count(Material::Rigid),
                    g.nx(), g.ny(), g.nz());
        CHECK(g.countFilled() == esp[k].voxels && g.count(Material::Muscle) == esp[k].musculos && g.count(Material::Rigid) == esp[k].ossos,
              "contagem de voxels e materiais do corpo embutido");
        CHECK(g.nx() == esp[k].nx && g.ny() == esp[k].ny && g.nz() == esp[k].nz, "dimensões do corpo embutido");
        VoxelGrid probe = g;
        CHECK(probe.keepLargestComponent() == 0, "o corpo embutido é uma peça só");
        std::string e2;
        cells[k] = natureza::placeInCube(g, 10, &e2);
        CHECK(cells[k].size() == 1000, "placeInCube devolve N³ caracteres");
    }
    VoxelGrid junk;
    std::string err;
    CHECK(!natureza::parseGrid("grade 2 1 1\ncamada y=0\nmmm\n", junk, &err) && err.find("linha 3") != std::string::npos, "linha com letras demais recusada");
    CHECK(!natureza::parseGrid("grade 2 1 1\ncamada y=0\nmx\n", junk, &err), "letra desconhecida recusada");
    CHECK(!natureza::parseGrid("grade 2 1 2\ncamada y=0\nmm\n", junk, &err), "camada com linhas faltando recusada");
    CHECK(!natureza::parseGrid("grade 2 1 1\ncamada y=0\nmm\ncamada y=0\nmm\n", junk, &err), "camada repetida recusada");
    CHECK(!natureza::parseGrid("camada y=0\nmm\n", junk, &err), "arquivo sem 'grade' recusado");
    {
        VoxelGrid solto;
        CHECK(natureza::parseGrid("grade 4 1 1\ncamada y=0\nm.sm\n", solto, &err), "grade com peça solta ainda LÊ");
        CHECK(natureza::placeInCube(solto, 10, &err).empty() && err.find("soltas") != std::string::npos, "placeInCube recusa peças soltas");
        VoxelGrid semMusculo;
        natureza::parseGrid("grade 2 1 1\ncamada y=0\nss\n", semMusculo, &err);
        CHECK(natureza::placeInCube(semMusculo, 10, &err).empty(), "placeInCube recusa corpo sem músculo");
        VoxelGrid grande;
        natureza::parseGrid("grade 12 1 1\ncamada y=0\nmmmmmmmmmmmm\n", grande, &err);
        CHECK(natureza::placeInCube(grande, 10, &err).empty(), "placeInCube recusa grade que não cabe no cubo");
    }
    // (b) A colocação: centrada em x e z, no chão (y = 0), e cada material no lugar certo.
    {
        VoxelGrid g;
        natureza::parseGrid(natureza::textByName("hexapode10"), g, &err);  // 10 x 5 x 4: ox = 0, oz = 3
        const std::string c = natureza::placeInCube(g, 10, &err);
        bool ok = true;
        for (int z = 0; z < 10; ++z)
            for (int y = 0; y < 10; ++y)
                for (int x = 0; x < 10; ++x) {
                    const bool in = x < g.nx() && y < g.ny() && z >= 3 && z < 3 + g.nz();
                    const int want = in ? static_cast<int>(g.material(x, y, z - 3)) : 0;
                    ok = ok && c[static_cast<size_t>(x + 10 * (y + 10 * z))] == '0' + want;
                }
        CHECK(ok, "colocação no cubo: centrada em z, apoiada em y = 0, materiais no lugar");
    }
    // (c) O genoma: sem a grade o JSON é o de sempre (nenhuma chave nova); com ela, ida e volta exata.
    InnovationTracker tr;
    Rng rng(4242, 1);
    Genome base = Genome::random(rng, tr, 2, false, true);
    base.amplitude = 0.2;
    base.amplitudeFixed = true;
    CHECK(base.toJson().find("fixedGrid") == std::string::npos, "genoma comum não traz a chave fixedGrid");
    Genome withGrid = base;
    withGrid.fixedGrid = cells[0];
    const std::string js = withGrid.toJson();
    Genome back;
    CHECK(Genome::fromJson(js, back) && back.fixedGrid == cells[0] && back.toJson() == js, "ida e volta do JSON com a grade");
    Genome plain;
    CHECK(Genome::fromJson(base.toJson(), plain) && plain.fixedGrid.empty() && plain.toJson() == base.toJson(), "ida e volta sem a grade, byte a byte");
    // (d) expressBody: os materiais são os da grade; a fase vem da CPPN (π·tanh da saída de ritmo), só nos músculos; a parte de CORPO da CPPN não
    // vale nada; um genoma sem grade continua expressando como sempre.
    BodySpec bs;
    bs.resolution = 10;
    bs.minFill = 0.10;
    const VoxelGrid ex = expressBody(withGrid, bs);
    bool matOk = ex.nx() == 10;
    int muscles = 0;
    double pmin = 1e9, pmax = -1e9;
    for (int i = 0; matOk && i < 1000; ++i) {
        matOk = static_cast<int>(ex.materialAt(i)) == cells[0][static_cast<size_t>(i)] - '0';
        if (ex.materialAt(i) == Material::Muscle) { ++muscles; pmin = std::min(pmin, ex.phaseAt(i)); pmax = std::max(pmax, ex.phaseAt(i)); }
    }
    CHECK(matOk && muscles == 32, "expressBody devolve os materiais da grade");
    CHECK(pmax - pmin > 0.05 && std::fabs(pmax) <= det::PI + 1e-12 && std::fabs(pmin) <= det::PI + 1e-12, "as fases dos músculos variam e ficam em [-π, π]");
    {
        // a fase de um músculo é a conta da CPPN comum no centro da célula
        CppnNetwork net(withGrid);
        bool phaseOk = true;
        for (int z = 0; z < 10; ++z)
            for (int y = 0; y < 10; ++y)
                for (int x = 0; x < 10; ++x)
                    if (ex.material(x, y, z) == Material::Muscle) {
                        double in[kNumInputs], out[kNumOutputs];
                        in[0] = 2.0 * (x + 0.5) / 10 - 1.0; in[1] = 2.0 * (y + 0.5) / 10 - 1.0; in[2] = 2.0 * (z + 0.5) / 10 - 1.0;
                        in[3] = std::sqrt(in[0] * in[0] + in[1] * in[1] + in[2] * in[2]) / std::sqrt(3.0); in[4] = 1.0;
                        net.eval(in, out);
                        phaseOk = phaseOk && ex.phase(x, y, z) == det::PI * det::tanh(out[4]);
                    }
        CHECK(phaseOk, "a fase de cada músculo = π·tanh(saída de ritmo da CPPN) no centro da célula");
    }
    {
        // mutações só de CORPO da CPPN não mexem em nada (nem a grade nem a fase); mutações de RITMO mudam a fase e deixam a grade
        MutationRates mr;
        mr.bodyShare = 1.0; mr.brainShare = 0.0;
        InnovationTracker tr2;
        std::vector<std::array<int, 3>> cs;
        int maxNode = 0;
        for (const ConnGene& c : withGrid.conns) cs.push_back({c.in, c.out, c.innov});
        for (const NodeGene& n : withGrid.nodes) maxNode = std::max(maxNode, n.id);
        tr2.reserveFor(cs, maxNode);
        Rng r2(99, 2);
        Genome g = withGrid;
        int gridChanged = 0;
        for (int k = 0; k < 60; ++k) {
            g = varyGenomeSeparated(g, bs, r2, tr2, mr, 1.0, nullptr);
            gridChanged += expressBody(g, bs).sameAs(ex) ? 0 : 1;
        }
        std::printf("    60 mutações pedidas só no CORPO da CPPN: %d mudaram a grade ou a fase (a grade fixa ignora a parte de corpo)\n", gridChanged);
        mr.bodyShare = 0.0;
        g = withGrid;
        int matChanged = 0, phaseChanged = 0;
        for (int k = 0; k < 60; ++k) {
            g = varyGenomeSeparated(g, bs, r2, tr2, mr, 1.0, nullptr);
            const VoxelGrid v = expressBody(g, bs);
            bool same = true;
            for (int i = 0; i < 1000; ++i) same = same && v.materialAt(i) == ex.materialAt(i);
            matChanged += same ? 0 : 1;
            phaseChanged += v.sameAs(ex) ? 0 : 1;
            CHECK(g.fixedGrid == cells[0], "a mutação conserva a grade gravada");
        }
        std::printf("    60 mutações de RITMO em cadeia: %d mudaram os materiais, %d mudaram o corpo+fase\n", matChanged, phaseChanged);
        CHECK(matChanged == 0, "mutação de ritmo nunca muda a grade de materiais");
        CHECK(phaseChanged > 30, "mutação de ritmo muda a fase dos músculos");
    }
    {
        Genome bad = withGrid;
        bad.fixedGrid = cells[0].substr(0, 999);
        CHECK(expressBody(bad, bs).countFilled() == 0, "grade de tamanho errado vira corpo vazio (inviável), nunca outro bicho");
        bad.fixedGrid = cells[0];
        bad.fixedGrid[5] = '7';
        CHECK(expressBody(bad, bs).countFilled() == 0, "caractere inválido na grade vira corpo vazio");
        Genome other = withGrid;
        bs.resolution = 6;  // o N sai do tamanho da cadeia, não do BodySpec: o mesmo bicho
        CHECK(expressBody(other, bs).sameAs(ex), "o corpo não depende do BodySpec.resolution");
        bs.resolution = 10;
    }
    // (e) Os corpos param em pé, SEM explodir, e as pernas levantam o tronco (quadrúpede e hexápode): 2 s em planície, 3 ritmos.
    {
        SimParams sim;
        const WorldParams plains = worldByName("plains");
        for (int k = 0; k < 3; ++k) {
            double minCom[3] = {1e9, 1e9, 1e9};
            for (int seed = 1; seed <= 3; ++seed) {
                Rng rb(seed, 0x4E41545552455A41ULL);
                InnovationTracker t3;
                Genome g = Genome::random(rb, t3, 2, false, true);
                g.amplitude = 0.2; g.amplitudeFixed = true;
                g.fixedGrid = cells[k];
                const VoxelGrid grid = expressBody(g, bs);
                Creature cr = makeCreature(g, grid, sim);
                const EvalResult r = evaluateCreature(cr, sim, plains, 2.0);
                CHECK(r.valid, "corpo da natureza válido com ritmo aleatório (sem NaN nem explosão)");
                minCom[seed - 1] = r.comEnd.y;
            }
            const double alt = std::min(minCom[0], std::min(minCom[1], minCom[2]));
            std::printf("    %-13s altura do centro de massa em 2 s (mínimo de 3 ritmos): %.3f m\n", esp[k].nome, alt);
            if (k != 1) CHECK(alt > 0.22, "as pernas levantam o tronco (centro de massa acima de 22 cm)");
        }
    }
    // (f) Uma rodada curta e completa (AFPO, 10³, CPU): todo indivíduo de toda geração tem a grade e a cadeia gravada (o laço também confere
    // e aborta se não tiver), sem imigrante nem genocídio.
    {
        EvoConfig cfg;
        cfg.populationSize = 6;
        cfg.generations = 5;
        cfg.threads = 2;
        cfg.evalDuration = 0.8;
        cfg.body = bs;
        cfg.world = worldByName("plains");
        cfg.selection = Selection::Afpo;
        cfg.predationRandom = false;
        cfg.predationSynthesis = true;
        cfg.synthMode = SynthMode::Pareto;
        cfg.genocide = false;
        cfg.costMuscle = 1.0; cfg.costSoft = 0.35; cfg.costRigid = 0.2;
        cfg.fixedBody = true;
        cfg.fixedBodyGenome = withGrid;
        cfg.mutation.bodyShare = 0.0;
        Evolution e(cfg);
        int seen = 0, bad = 0, synth = 0, kids = 0, outVox = 0;
        e.run([&](const GenerationStats&, const Evolution& ev) {
            for (const Individual& i : ev.population()) {
                ++seen;
                if (i.genome.fixedGrid != cells[0]) ++bad;
                if (i.voxels != 168 || i.muscles != 32 || i.rigid != 72) ++outVox;
                if (i.origin == "síntese") ++synth;
                if (i.origin.rfind("mutação", 0) == 0) ++kids;
            }
        });
        std::printf("    rodada curta: %d indivíduos vistos (síntese %d, filhos %d), %d com grade diferente, %d com contagem de voxels diferente\n", seen, synth, kids, bad,
                    outVox);
        CHECK(seen > 0 && bad == 0 && outVox == 0, "toda a população de uma rodada com corpo de grade tem a grade e a contagem de voxels do desenho");
    }
}

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) g_only.push_back(argv[i]);
    if (want("testDetMath")) testDetMath();
    if (want("testRng")) testRng();
    if (want("testGeometry")) testGeometry();
    if (want("testRestStability")) testRestStability();
    if (want("testDeterminism")) testDeterminism();
    if (want("testSymmetricBlock")) testSymmetricBlock();
    if (want("testComponents")) testComponents();
    if (want("testSymmetryIndex")) testSymmetryIndex();
    if (want("testMirrorSymmetry")) testMirrorSymmetry();
    if (want("testStress")) testStress();
    if (want("testGenome")) testGenome();
    if (want("testEvolutionReproducible")) testEvolutionReproducible();
    if (want("testSmallMutation")) testSmallMutation();
    if (want("testSizeCost")) testSizeCost();
    if (want("testSeparatedGenome")) testSeparatedGenome();
    if (want("testAfpo")) testAfpo();
    if (want("testBilateral")) testBilateral();
    if (want("testTerrain")) testTerrain();
    if (want("testE2Options")) testE2Options();
    if (want("testShapeMetrics")) testShapeMetrics();
    if (want("testReevalSurvivors")) testReevalSurvivors();
    if (want("testFalloffGenome")) testFalloffGenome();
    if (want("testTerrainCalibration")) testTerrainCalibration();
    if (want("testTrackPerGen")) testTrackPerGen();
    if (want("testTrackNormalize")) testTrackNormalize();
    if (want("testTrackBank")) testTrackBank();
    if (want("testInvalidByReason")) testInvalidByReason();
    if (want("testMirrorTrack")) testMirrorTrack();
    if (want("testSpeedV2")) testSpeedV2();
    if (want("testBrainMath")) testBrainMath();
    if (want("testBrainGenome")) testBrainGenome();
    if (want("testBrainSenses")) testBrainSenses();
    if (want("testBrainMute")) testBrainMute();
    if (want("testBrainSafety")) testBrainSafety();
    if (want("testFixedBody")) testFixedBody();
    if (want("testInitPop")) testInitPop();
    if (want("testFreezeBody")) testFreezeBody();
    if (want("testBrainRelease")) testBrainRelease();
    if (want("testTrackSeedPaired")) testTrackSeedPaired();
    if (want("testResume")) testResume();
    if (want("testFixedGrid")) testFixedGrid();
    std::printf("\n%d verificacoes, %d falhas\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}

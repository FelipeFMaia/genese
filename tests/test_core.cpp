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
#include <cmath>
#include <memory>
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
    testSmallMutation();
    testSizeCost();
    testSeparatedGenome();
    testAfpo();
    testBilateral();
    testTerrain();
    testE2Options();
    std::printf("\n%d verificacoes, %d falhas\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}

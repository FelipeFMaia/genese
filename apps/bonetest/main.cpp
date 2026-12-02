// =============================================================================
// genese-bonetest — O "osso" é duro de verdade? Quanto custa endurecê-lo?
// -----------------------------------------------------------------------------
// Problema (PROJETO_TECNICO §4.1): no solver de Jacobi com 1 iteração por
// sub-passo, o material rígido (k = 1,5·10⁵) sai só ~3× mais duro que o mole
// (k = 4·10³), quando no papel seria ~37×. Explicação: com uma iteração, cada
// ponto corrige só a fração F/D do erro por sub-passo, e a rigidez efetiva de
// QUALQUER material fica limitada a algo da ordem de massa/h² (h = sub-passo).
// Previsões: (1) o osso bate num teto; (2) dobrar os sub-passos sobe o teto ~4×.
//
// Teste: uma PONTE de 12 voxels de vão, 2 de profundidade, apoiada em 2 pilares
// de 3 voxels de altura, toda de um material só. Depois de assentar (média entre 5 e 6 s), medimos
// quanto o MEIO do vão desceu em relação ao topo dos pilares (a "flecha").
// Flecha menor = material mais duro. Para cada configuração do solver:
//
//   flecha mole, flecha osso, razão mole/osso (quantas vezes o osso é mais duro)
//   custo de uma avaliação de 20 s de um corpo aleatório 10³ (~55% cheio)
//
// A REFERÊNCIA ("verdade") é a mesma ponte com sub-passos minúsculos e muitas
// iterações: quanto mais perto dela, mais fiel é o solver.
//
// Uso: genese-bonetest [--quick]   (--quick pula a referência cara)
// =============================================================================
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "body/voxel_grid.hpp"
#include "control/open_loop.hpp"
#include "math/rng.hpp"
#include "physics/params.hpp"
#include "physics/soft_body.hpp"

using namespace genese;

namespace {

constexpr int kSpan = 12, kDepth = 2, kPillarH = 3, kPillarW = 2;

/// Ponte toda de um material: tabuleiro na camada y = kPillarH, pilares nas pontas.
VoxelGrid bridge(Material m) {
    VoxelGrid g(kSpan, kPillarH + 1, kDepth);
    for (int z = 0; z < kDepth; ++z)
        for (int x = 0; x < kSpan; ++x) {
            g.set(x, kPillarH, z, m);
            if (x < kPillarW || x >= kSpan - kPillarW)
                for (int y = 0; y < kPillarH; ++y) g.set(x, y, z, m);
        }
    return g;
}

struct SagResult { double sag; bool ok; double ke; };

/// Flecha do meio do vão [m]: queda média dos pontos de baixo do tabuleiro no centro,
/// menos a queda média dos pontos do tabuleiro sobre a face interna dos pilares.
SagResult measureSag(Material m, const SimParams& p, double seconds) {
    const VoxelGrid g = bridge(m);
    OpenLoopController ctrl;
    ctrl.amplitude = 0.0;  // não há músculo; por garantia
    SoftBody body(g, p, ctrl);
    const std::vector<Vec3> x0 = body.positions();
    const double L = p.voxelSize, yDeck = kPillarH * L;
    // Pontos de referência pela posição inicial (o corpo é centralizado em x).
    double minX = 1e9, maxX = -1e9;
    for (const Vec3& q : x0) { minX = std::min(minX, q.x); maxX = std::max(maxX, q.x); }
    const double xMid = 0.5 * (minX + maxX), xEdge = minX + kPillarW * L;
    std::vector<int> mid, edge;
    for (size_t i = 0; i < x0.size(); ++i) {
        if (std::fabs(x0[i].y - yDeck) > 1e-9) continue;  // camada de baixo do tabuleiro
        if (std::fabs(x0[i].x - xMid) < 1e-9) mid.push_back(static_cast<int>(i));
        if (std::fabs(x0[i].x - xEdge) < 1e-9) edge.push_back(static_cast<int>(i));
    }
    WorldParams w;
    auto drop = [&](const std::vector<int>& ids) {
        double d = 0;
        for (int i : ids) d += x0[i].y - body.positions()[i].y;
        return d / ids.size();
    };
    // A ponte mole ainda balança um pouco depois de assentar: medimos a MÉDIA da
    // flecha no último segundo (60 quadros), o que cancela a oscilação.
    const int frames = static_cast<int>(seconds / p.frameDt + 0.5), avgFrames = 60;
    double sum = 0.0;
    for (int f = 0; f < frames; ++f) {
        body.stepFrame(w);
        if (f >= frames - avgFrames) sum += drop(mid) - drop(edge);
    }
    if (!body.allFinite()) return {0, false, 0};
    return {sum / avgFrames, true, body.kineticEnergy()};
}

/// Custo: segundos de CPU (1 thread) para simular 20 s de um corpo aleatório 10³.
double measureCost(const SimParams& p) {
    Rng rng(42);
    VoxelGrid g(10, 10, 10);
    for (int z = 0; z < 10; ++z)
        for (int y = 0; y < 10; ++y)
            for (int x = 0; x < 10; ++x)
                if (rng.chance(0.55)) g.set(x, y, z, rng.chance(0.5) ? Material::Muscle : Material::Soft, rng.uniform(-3, 3));
    g.keepLargestComponent();
    g.dropToFloor();
    SoftBody body(g, p, OpenLoopController{});
    WorldParams w;
    const int frames = static_cast<int>(1.0 / p.frameDt + 0.5);  // mede 1 s e extrapola para 20 s
    const auto t0 = std::chrono::steady_clock::now();
    for (int f = 0; f < frames; ++f) body.stepFrame(w);
    return 20.0 * std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

}  // namespace

// Ponto de entrada: simula a ponte de teste com vários ajustes do solver (sub-passos × iterações × ω) e imprime
// quanto cada material cede, para comparar o osso com a rigidez teórica. `--quick` roda só alguns ajustes.
int main(int argc, char** argv) {
    const bool quick = argc > 1 && !std::strcmp(argv[1], "--quick");
    struct Cfg { const char* name; int substeps, iters; double omega = 1.5; };
    std::vector<Cfg> cfgs = {
        {"ATUAL  20 sub × 1 it", 20, 1},
        {"       40 sub × 1 it", 40, 1},
        {"       80 sub × 1 it", 80, 1},
        {"      160 sub × 1 it", 160, 1},
        {"       20 sub × 2 it", 20, 2},
        {"       20 sub × 4 it", 20, 4},
        {"       20 sub × 8 it", 20, 8},
        {"       40 sub × 4 it", 40, 4},
        {"       40 sub × 2 it", 40, 2},
        {"       80 sub × 2 it", 80, 2},
        {"   20 sub × 1 it ω=1,0", 20, 1, 1.0},
        {"   40 sub × 1 it ω=1,0", 40, 1, 1.0},
        {"   80 sub × 1 it ω=1,0", 80, 1, 1.0},
        {"   40 sub × 2 it ω=1,0", 40, 2, 1.0},
    };
    if (!quick) cfgs.push_back({"REFER. 400 sub × 20 it", 400, 20});

    std::printf("Ponte de %d voxels de vão (flecha = quanto o meio desce; média de 5 a 6 s)\n", kSpan);
    std::printf("No papel: k osso / k mole = %.0f×\n\n", SimParams{}.stiffRigid / SimParams{}.stiffSoft);
    std::printf("%-24s %11s %11s %13s %16s\n", "configuração", "flecha mole", "flecha osso", "osso é X× +duro",
                "custo aval. 20 s");
    for (const Cfg& c : cfgs) {
        SimParams p;
        p.substeps = c.substeps;
        p.jacobiIterations = c.iters;
        p.jacobiOmega = c.omega;
        const SagResult s = measureSag(Material::Soft, p, 6.0);
        const SagResult r = measureSag(Material::Rigid, p, 6.0);
        const double cost = (c.substeps * c.iters <= 320) ? measureCost(p) : -1.0;
        if (!s.ok || !r.ok) { std::printf("%-24s  EXPLODIU (NaN)\n", c.name); continue; }
        std::printf("%-24s %8.2f cm %8.2f cm %12.1f× ", c.name, 100 * s.sag, 100 * r.sag, s.sag / r.sag);
        if (cost > 0) std::printf("%13.1f s", cost);
        else std::printf("%15s", "—");
        std::printf("   (energia cinética final %.1e / %.1e J)\n", s.ke, r.ke);
    }
    return 0;
}

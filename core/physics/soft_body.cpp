// =============================================================================
// soft_body.cpp — Implementação do corpo mole de voxels (ver soft_body.hpp)
// -----------------------------------------------------------------------------
// É o coração da física. Em ordem de leitura:
//   1. Volume do voxel deformado: integração reduzida de 1 ponto (padrão) e Gauss 2×2×2 (exata).
//   2. Construtor: grade de voxels → pontos (cantos compartilhados), molas (28 pares por voxel,
//      fundidas quando compartilhadas), tabelas CSR de molas por ponto e limites de Gershgorin.
//   3. updateMuscleScales: o músculo s(t) = 1 + A·rampa·sin(2πft + φ) escala o repouso das molas e o volume.
//   4. Solver PADRÃO: passo implícito de Euler resolvido por iterações de JACOBI (40 sub-passos por quadro
//      × 2 iterações, ω = 1,0; PROJETO_TECNICO §4.1). Alternativa de comparação: XPBD com Gauss-Seidel
//      (Macklin et al. 2016), mantida só para mostrar por que foi descartada (cria direção preferida).
//   5. Contato com o chão plano e com o terreno de obstáculos (projeção + atrito de Coulomb no estilo PBD).
//   6. stepFrame (um quadro = predição → músculos → Jacobi → contato → velocidade) e as consultas
//      (centro de massa, energia, velocidade máxima, regiões de contato = "pés").
// Determinismo (PROJETO_TECNICO §4.2): ordem fixa de pontos e molas, só + − × ÷ √ do IEEE e detmath.hpp.
// =============================================================================
#include "soft_body.hpp"

#include <algorithm>
#include <cmath>
#include <map>

namespace genese {

namespace {

// -----------------------------------------------------------------------------
// VOLUME EXATO DE UM VOXEL DEFORMADO (hexaedro trilinear)
// -----------------------------------------------------------------------------
// O voxel deformado é o mapa trilinear X(u,v,w) = Σ N_i(u,v,w)·x_i do cubo
// unitário [0,1]³, cujo volume é V = ∫∫∫ det J du dv dw, com J = [X_u X_v X_w].
// det J é polinômio de grau ≤ 2 em cada variável, então a quadratura de Gauss
// 2×2×2 (pontos 1/2 ± 1/(2√3), peso 1/8 cada) é EXATA.
//
// Por que não dividir em tetraedros? Uma divisão em 6 tetraedros escolhe UMA
// diagonal do cubo; quando o voxel deforma, as forças de volume ficam tortas
// para o lado dessa diagonal. Medimos o efeito: uma lagarta simétrica
// escorregava 7 cm para o lado. A quadratura é simétrica por construção (os
// pontos de Gauss são simétricos no cubo), e a deriva cai a zero.
//
// Eficiência: X_u em (v,w) é interpolação bilinear das 4 arestas na direção x
// (e o mesmo vale para X_v e X_w). Trabalhamos com as 12 arestas em vez dos
// 8 cantos e propagamos o gradiente das arestas para os cantos no final.
// Cantos numerados por bits: canto(ξ,η,ζ) = ξ + 2η + 4ζ.
// -----------------------------------------------------------------------------
struct GaussTable {
    double t[2];  ///< as duas coordenadas de Gauss em [0,1]
    // Os dois pontos de Gauss–Legendre em [0, 1]: 1/2 ± 1/(2√3). std::sqrt é exato (IEEE), logo determinístico.
    GaussTable() {
        const double h = 0.5 / std::sqrt(3.0);  // sqrt é exata pelo IEEE: determinístico
        t[0] = 0.5 - h;
        t[1] = 0.5 + h;
    }
};
const GaussTable kGauss;

/// φ(bit, t) = t se bit = 1, ou 1 - t se bit = 0 (função de forma linear em 1D).
inline double phi(int bit, double t) { return bit ? t : 1.0 - t; }

/// Volume trilinear exato. Se `grad` não for nulo, também devolve ∂V/∂x_i dos 8 cantos.
double trilinearVolume(const Vec3* x, Vec3* grad) {
    // Arestas: ex[η+2ζ] = x(1,η,ζ) - x(0,η,ζ), e de forma análoga ey e ez.
    Vec3 ex[4], ey[4], ez[4];
    for (int a = 0; a < 2; ++a)
        for (int b = 0; b < 2; ++b) {
            const int j = a + 2 * b;
            ex[j] = x[1 + 2 * a + 4 * b] - x[0 + 2 * a + 4 * b];  // (η=a, ζ=b)
            ey[j] = x[a + 2 * 1 + 4 * b] - x[a + 2 * 0 + 4 * b];  // (ξ=a, ζ=b)
            ez[j] = x[a + 2 * b + 4 * 1] - x[a + 2 * b + 4 * 0];  // (ξ=a, η=b)
        }

    double vol = 0.0;
    Vec3 gx[4], gy[4], gz[4];  // ∂V/∂(arestas)
    for (int gu = 0; gu < 2; ++gu)
        for (int gv = 0; gv < 2; ++gv)
            for (int gw = 0; gw < 2; ++gw) {
                const double u = kGauss.t[gu], v = kGauss.t[gv], w = kGauss.t[gw];
                Vec3 Ju, Jv, Jw;
                for (int a = 0; a < 2; ++a)
                    for (int b = 0; b < 2; ++b) {
                        const int j = a + 2 * b;
                        Ju += ex[j] * (phi(a, v) * phi(b, w));
                        Jv += ey[j] * (phi(a, u) * phi(b, w));
                        Jw += ez[j] * (phi(a, u) * phi(b, v));
                    }
                const Vec3 A = cross(Jv, Jw);  // ∂det/∂Ju
                vol += dot(Ju, A) * 0.125;
                if (!grad) continue;
                const Vec3 B = cross(Jw, Ju);  // ∂det/∂Jv
                const Vec3 C = cross(Ju, Jv);  // ∂det/∂Jw
                for (int a = 0; a < 2; ++a)
                    for (int b = 0; b < 2; ++b) {
                        const int j = a + 2 * b;
                        gx[j] += A * (0.125 * phi(a, v) * phi(b, w));
                        gy[j] += B * (0.125 * phi(a, u) * phi(b, w));
                        gz[j] += C * (0.125 * phi(a, u) * phi(b, v));
                    }
            }

    if (grad) {
        for (int c = 0; c < 8; ++c) grad[c] = Vec3();
        // Cada aresta é (canto final - canto inicial): o gradiente vai com + para o
        // canto final e com - para o inicial.
        for (int a = 0; a < 2; ++a)
            for (int b = 0; b < 2; ++b) {
                const int j = a + 2 * b;
                grad[1 + 2 * a + 4 * b] += gx[j]; grad[0 + 2 * a + 4 * b] -= gx[j];
                grad[a + 2 * 1 + 4 * b] += gy[j]; grad[a + 2 * 0 + 4 * b] -= gy[j];
                grad[a + 2 * b + 4 * 1] += gz[j]; grad[a + 2 * b + 4 * 0] -= gz[j];
            }
    }
    return vol;
}

/// Volume por INTEGRAÇÃO REDUZIDA: um único ponto de Gauss, no centro do voxel.
/// Lá X_u é a média das 4 arestas x (e o mesmo para X_v e X_w), e V ≈ det J(centro).
/// É exato para qualquer deformação afim (esticar, cisalhar, girar). Só erra nos
/// modos "ampulheta" (deformações em X), que as 28 molas por voxel já impedem
/// (controle de hourglass, como em FEM explícito: Flanagan & Belytschko 1981).
/// Custa ~1/8 da versão exata e também é simétrico.
double centerVolume(const Vec3* x, Vec3* grad) {
    const Vec3 Ju = (x[1] - x[0] + x[3] - x[2] + x[5] - x[4] + x[7] - x[6]) * 0.25;
    const Vec3 Jv = (x[2] - x[0] + x[3] - x[1] + x[6] - x[4] + x[7] - x[5]) * 0.25;
    const Vec3 Jw = (x[4] - x[0] + x[5] - x[1] + x[6] - x[2] + x[7] - x[3]) * 0.25;
    const Vec3 A = cross(Jv, Jw);
    if (grad) {
        // ∂V/∂Ju = A e ∂Ju/∂x_i = ±1/4 (sinal pelo bit x do canto); idem para v e w.
        const Vec3 B = cross(Jw, Ju) * 0.25, C = cross(Ju, Jv) * 0.25, Aq = A * 0.25;
        for (int c = 0; c < 8; ++c)
            grad[c] = ((c & 1) ? Aq : -Aq) + ((c & 2) ? B : -B) + ((c & 4) ? C : -C);
    }
    return dot(Ju, A);
}

/// Quantos bits diferem entre dois cantos: 1 = aresta, 2 = diagonal de face, 3 = diagonal interna.
inline int bitsDiff(int i, int j) {
    const int d = i ^ j;
    return (d & 1) + ((d >> 1) & 1) + ((d >> 2) & 1);
}

}  // namespace

// -----------------------------------------------------------------------------
// Construção: grade de voxels → pontos + restrições
// -----------------------------------------------------------------------------
// Constrói o corpo a partir da grade: cria os pontos (um por canto, compartilhado), as molas (fundindo as
// compartilhadas), os voxels, as tabelas CSR de molas por ponto, a massa de cada ponto e os fatores de
// Jacobi (com o limite de Gershgorin D_p). Tudo em ordem fixa e pré-alocado: stepFrame não aloca memória.
SoftBody::SoftBody(const VoxelGrid& grid, const SimParams& params, const OpenLoopController& ctrl)
    : p_(params), ctrl_(ctrl) {
    const double L = p_.voxelSize;
    const double voxelMass = p_.density * L * L * L;
    const int nx = grid.nx(), ny = grid.ny(), nz = grid.nz();
    gridNx_ = nx; gridNy_ = ny; gridNz_ = nz;

    // 1) PONTOS. O canto (cx, cy, cz), com cx em [0, nx] etc., recebe um índice
    //    global na primeira vez que algum voxel o usa. A varredura segue a ordem
    //    fixa da grade, então a numeração é determinística.
    const int cnx = nx + 1, cny = ny + 1, cnz = nz + 1;
    std::vector<int> cornerId(static_cast<size_t>(cnx) * cny * cnz, -1);
    auto cornerIndex = [&](int cx, int cy, int cz) { return cx + cnx * (cy + cny * cz); };

    for (int z = 0; z < nz; ++z)
        for (int y = 0; y < ny; ++y)
            for (int x = 0; x < nx; ++x) {
                const Material m = grid.material(x, y, z);
                if (m == Material::Empty) continue;
                Voxel vox{};
                vox.material = m;
                vox.phase = grid.phase(x, y, z);
                vox.gx = x; vox.gy = y; vox.gz = z;
                for (int c = 0; c < 8; ++c) {
                    const int cx = x + (c & 1), cy = y + ((c >> 1) & 1), cz = z + ((c >> 2) & 1);
                    int& id = cornerId[cornerIndex(cx, cy, cz)];
                    if (id < 0) {
                        id = static_cast<int>(x_.size());
                        x_.push_back(Vec3(cx * L, cy * L, cz * L));
                        mass_.push_back(0.0);
                    }
                    vox.corner[c] = id;
                    mass_[id] += voxelMass / 8.0;  // cada voxel distribui a sua massa nos 8 cantos
                }
                if (m == Material::Muscle) muscleVoxels_.push_back(static_cast<int>(voxels_.size()));
                voxels_.push_back(vox);
            }

    // Centraliza o corpo em x e z (o chão fica em y = 0 e o corpo começa apoiado nele).
    if (!x_.empty()) {
        double minX = x_[0].x, maxX = x_[0].x, minZ = x_[0].z, maxZ = x_[0].z;
        for (const Vec3& q : x_) {
            minX = std::min(minX, q.x); maxX = std::max(maxX, q.x);
            minZ = std::min(minZ, q.z); maxZ = std::max(maxZ, q.z);
        }
        const double cxo = 0.5 * (minX + maxX), czo = 0.5 * (minZ + maxZ);
        for (Vec3& q : x_) { q.x -= cxo; q.z -= czo; }
    }

    xPrev_ = x_;
    v_.assign(x_.size(), Vec3());
    w_.resize(x_.size());
    for (size_t i = 0; i < x_.size(); ++i) {
        w_[i] = 1.0 / mass_[i];
        totalMass_ += mass_[i];
    }
    muscleScale_.assign(muscleVoxels_.size(), 1.0);

    // Mapa: índice do voxel → índice na lista de músculos (-1 se não for músculo).
    std::vector<int> muscleRefOfVoxel(voxels_.size(), -1);
    for (size_t k = 0; k < muscleVoxels_.size(); ++k) muscleRefOfVoxel[muscleVoxels_[k]] = static_cast<int>(k);

    auto stiffness = [&](Material m) {
        switch (m) {
            case Material::Rigid: return p_.stiffRigid;
            case Material::Muscle: return p_.stiffMuscle;
            default: return p_.stiffSoft;
        }
    };

    // 2) RESTRIÇÕES DE DISTÂNCIA, com deduplicação. A chave é o par de pontos (menor, maior).
    //    std::map é ordenado, mas a ordem final das restrições segue a ordem de
    //    primeira aparição (vetor), que é determinística.
    std::map<long long, int> pairToSpring;
    std::vector<std::vector<int>> adjMuscles;  // músculos adjacentes de cada mola
    for (size_t vi = 0; vi < voxels_.size(); ++vi) {
        const Voxel& vox = voxels_[vi];
        const double k = stiffness(vox.material);
        const bool isMuscle = vox.material == Material::Muscle;
        for (int i = 0; i < 8; ++i)
            for (int j = i + 1; j < 8; ++j) {
                if (!p_.bodyDiagonals && bitsDiff(i, j) == 3) continue;  // diagonal interna (opcional)
                int a = vox.corner[i], b = vox.corner[j];
                if (a > b) std::swap(a, b);
                const long long key = static_cast<long long>(a) * 4000000LL + b;
                auto it = pairToSpring.find(key);
                int ci;
                if (it == pairToSpring.end()) {
                    ci = static_cast<int>(springs_.size());
                    pairToSpring.emplace(key, ci);
                    const double rest0 = L * std::sqrt(static_cast<double>(bitsDiff(i, j)));
                    springs_.push_back(Spring{a, b, rest0, 0.0, 1.0 / rest0});
                    springInfo_.push_back(SpringInfo{rest0, 0.0, 0.0, 0.0, 0, 0});
                    adjMuscles.emplace_back();
                } else {
                    ci = it->second;
                }
                springs_[ci].k += k;
                if (isMuscle) adjMuscles[ci].push_back(muscleRefOfVoxel[vi]);
                else springInfo_[ci].kPassive += k;
            }
    }
    // Achata a lista de músculos adjacentes num único vetor (formato CSR) e
    // guarda quais molas são afetadas por músculos (só elas mudam de comprimento).
    for (size_t ci = 0; ci < springs_.size(); ++ci) {
        springInfo_[ci].muscleBegin = static_cast<int>(springMuscleRefs_.size());
        springMuscleRefs_.insert(springMuscleRefs_.end(), adjMuscles[ci].begin(), adjMuscles[ci].end());
        springInfo_[ci].muscleEnd = static_cast<int>(springMuscleRefs_.size());
        if (!adjMuscles[ci].empty()) muscleSprings_.push_back(static_cast<int>(ci));
        springInfo_[ci].a0 = springInfo_[ci].rest0 * springInfo_[ci].kPassive / springs_[ci].k;
        springInfo_[ci].a1 = springInfo_[ci].rest0 * p_.stiffMuscle / springs_[ci].k;
    }

    // Lista, para cada ponto, das molas que o tocam (formato CSR), em ordem
    // crescente de índice de mola. É a ordem em que as forças são somadas.
    springForce_.assign(springs_.size(), Vec3());
    pointSpringBegin_.assign(x_.size() + 1, 0);
    for (const Spring& c : springs_) { ++pointSpringBegin_[c.a + 1]; ++pointSpringBegin_[c.b + 1]; }
    for (size_t i = 0; i < x_.size(); ++i) pointSpringBegin_[i + 1] += pointSpringBegin_[i];
    pointSprings_.assign(pointSpringBegin_.back(), 0);
    {
        std::vector<int> fill(pointSpringBegin_.begin(), pointSpringBegin_.end() - 1);
        for (size_t ci = 0; ci < springs_.size(); ++ci) {
            pointSprings_[fill[springs_[ci].a]++] = static_cast<int>(ci) * 2;      // ponto "a"
            pointSprings_[fill[springs_[ci].b]++] = static_cast<int>(ci) * 2 + 1;  // ponto "b"
        }
    }

    // 3) RESTRIÇÕES DE VOLUME (uma por voxel).
    volRest0_.resize(voxels_.size());
    volMuscleRef_.resize(voxels_.size());
    for (size_t vi = 0; vi < voxels_.size(); ++vi) {
        volRest0_[vi] = voxelVolume(voxels_[vi]);  // = L³ no repouso
        volMuscleRef_[vi] = muscleRefOfVoxel[vi];
    }

    // 4) Diagonal do Jacobi (ver solveJacobi). Para cada ponto p:
    //      D_p = Σ_restrições k_c · |∇_p C_c| · Σ_j |∇_j C_c|     (limite de Gershgorin)
    //    Mola: |∇| = 1 nos 2 pontos → 2k. Volume: soma sobre os 8 cantos.
    //    Com esse D, a matriz do passo implícito fica diagonalmente dominante por
    //    linha, e o Jacobi converge garantidamente. Com a diagonal "ingênua"
    //    (k·|∇_p C|²), o volume, que acopla 8 pontos, diverge: os 8 corrigem o
    //    mesmo erro juntos e passam do ponto 8 vezes. Calculado no repouso
    //    (constante durante a simulação).
    const double h = p_.frameDt / p_.substeps;
    dx_.assign(x_.size(), Vec3());
    jacobiNorm_.assign(x_.size(), 0.0);
    for (const Spring& c : springs_) {
        jacobiNorm_[c.a] += 2.0 * c.k;
        jacobiNorm_[c.b] += 2.0 * c.k;
    }
    for (const Voxel& v : voxels_) {
        Vec3 corners[8], grad[8];
        for (int c = 0; c < 8; ++c) corners[c] = x_[v.corner[c]];
        centerVolume(corners, grad);  // gradiente no repouso
        double sumAbs = 0.0;
        for (int c = 0; c < 8; ++c) sumAbs += length(grad[c]);
        for (int c = 0; c < 8; ++c) jacobiNorm_[v.corner[c]] += p_.stiffVolume * length(grad[c]) * sumAbs;
    }
    // Guardamos direto o fator final da atualização: ω·h²·w / (1 + h²·w·D).
    // Para as iterações extras (jacobiIterations > 1), também ω / (1 + h²·w·D).
    inertiaNorm_.assign(x_.size(), 0.0);
    for (size_t i = 0; i < x_.size(); ++i) {
        inertiaNorm_[i] = p_.jacobiOmega / (1.0 + h * h * w_[i] * jacobiNorm_[i]);
        jacobiNorm_[i] = p_.jacobiOmega * h * h * w_[i] / (1.0 + h * h * w_[i] * jacobiNorm_[i]);
    }
    if (p_.jacobiIterations > 1) xPred_.assign(x_.size(), Vec3());
}

// -----------------------------------------------------------------------------
// Volume atual de um voxel: integração reduzida de 1 ponto (centerVolume, padrão) ou, com
// SimParams::exactVolume, a quadratura de Gauss 2×2×2 exata (trilinearVolume)
// -----------------------------------------------------------------------------
double SoftBody::voxelVolume(const Voxel& v) const {
    Vec3 corners[8];
    for (int c = 0; c < 8; ++c) corners[c] = x_[v.corner[c]];
    return p_.exactVolume ? trilinearVolume(corners, nullptr) : centerVolume(corners, nullptr);
}

// -----------------------------------------------------------------------------
// Músculos: calcula a escala de cada músculo e o novo comprimento de repouso
// de cada restrição. Para molas em paralelo com rigidezes k_i e comprimentos
// L_i, o comprimento de equilíbrio é Σ k_i L_i / Σ k_i.
// -----------------------------------------------------------------------------
//
// ENERGIA: o trabalho que o músculo injeta ao mudar o comprimento de repouso r de
// uma mola de energia E = ½k(ℓ - r)² é dW = (∂E/∂r)·Δr = -k(ℓ - r)·Δr. Para o
// volume (E = ½k_v(V - V*)²), dW = -k_v(V - V*)·ΔV*. Somamos só o trabalho
// POSITIVO (energia que o músculo gasta). Essa soma alimenta o "custo de
// transporte", a métrica que a biologia usa para comparar a eficiência de
// animais de tamanhos diferentes.
// -----------------------------------------------------------------------------
void SoftBody::updateMuscleScales(double t) {
    // Trabalho de volume: usa o volume atual e o volume-alvo antigo/novo de cada músculo.
    for (size_t k = 0; k < muscleVoxels_.size(); ++k) {
        const double sOld = muscleScale_[k];
        double sNew;
        if (deltaNew_) {
            // Ramo do CÉREBRO: δ interpolado entre a decisão anterior e a nova (ver setMuscleDelta).
            const double frac = static_cast<double>(deltaSub0_ + curSub_ + 1) / static_cast<double>(deltaTotal_);
            const double d = deltaOld_[k] + (deltaNew_[k] - deltaOld_[k]) * frac;
            sNew = ctrl_.scaleWithDelta(t, voxels_[muscleVoxels_[k]].phase, d);
        } else {
            sNew = ctrl_.scale(t, voxels_[muscleVoxels_[k]].phase);  // o caminho CEGO: a linha de sempre
        }
        const int vi = muscleVoxels_[k];
        Vec3 corners[8];
        for (int c = 0; c < 8; ++c) corners[c] = x_[voxels_[vi].corner[c]];
        const double V = centerVolume(corners, nullptr);
        const double targetOld = volRest0_[vi] * sOld * sOld * sOld;
        const double targetNew = volRest0_[vi] * sNew * sNew * sNew;
        const double dW = -p_.stiffVolume * (V - targetOld) * (targetNew - targetOld);
        if (dW > 0.0) muscleWork_ += dW;
        if (trackNetWork_) {  // trabalho líquido exato, nas posições convergidas (xPrev_), com o volume de integração de 1 ponto
            Vec3 c0[8];
            for (int c = 0; c < 8; ++c) c0[c] = xPrev_[voxels_[vi].corner[c]];
            const double V0 = centerVolume(c0, nullptr);
            muscleNetWork_ += 0.5 * p_.stiffVolume * ((V0 - targetNew) * (V0 - targetNew) - (V0 - targetOld) * (V0 - targetOld));
        }
        muscleScale_[k] = sNew;
    }

    // rest = rest0·(kPassivo + kMúsculo·Σs)/k = a0 + a1·Σs, com a0 e a1 pré-calculados
    // no construtor (evita uma divisão por mola por sub-passo).
    for (int ci : muscleSprings_) {
        const SpringInfo& info = springInfo_[ci];
        double sumScale = 0.0;
        for (int r = info.muscleBegin; r < info.muscleEnd; ++r) sumScale += muscleScale_[springMuscleRefs_[r]];
        Spring& sp = springs_[ci];
        const double newRest = info.a0 + info.a1 * sumScale;
        const Vec3 d = x_[sp.a] - x_[sp.b];
        const double len = dot(d, d) * sp.invLen;  // |d| = |d|²·(1/|d|), sem raiz
        const double dW = -sp.k * (len - sp.rest) * (newRest - sp.rest);
        if (dW > 0.0) muscleWork_ += dW;
        if (trackNetWork_) {
            const Vec3 d0 = xPrev_[sp.a] - xPrev_[sp.b];
            const double L0 = std::sqrt(dot(d0, d0));
            muscleNetWork_ += 0.5 * sp.k * ((L0 - newRest) * (L0 - newRest) - (L0 - sp.rest) * (L0 - sp.rest));
        }
        sp.rest = newRest;
    }
}

// -----------------------------------------------------------------------------
// SOLVER PADRÃO: passo implícito de Euler com iterações de Jacobi (a 1ª, abaixo; as extras, mais adiante)
// -----------------------------------------------------------------------------
// Energia elástica: E = Σ_dist ½·k·(|xa - xb| - L)²  +  Σ_voxel ½·k_vol·(V - V0·s³)²
// O passo implícito busca x que minimiza  ½|x - x̃|²_M / h² + E(x),  onde x̃ é a
// posição prevista pela inércia. Uma iteração de Jacobi a partir de x̃ dá, para
// cada ponto p:
//
//      Δx_p = h²·w_p·F_p / (1 + h²·w_p·D_p)
//
// em que F_p é a força elástica total no ponto e D_p é um limite superior
// (Gershgorin) da rigidez que o ponto sente (ver construtor, passo 4). Com esse
// D, o sistema é diagonalmente dominante por linha e a iteração é ESTÁVEL. Ela
// também se adapta sozinha:
//   • onde h²wD << 1 (material mole), Δx ≈ h²·w·F: integração explícita, que
//     preserva toda a rigidez do material;
//   • onde h²wD >> 1 (material rígido), Δx ≈ F/D: média ponderada, que é estável.
//
// Molas e volume entram na MESMA iteração (forças somadas). Testamos resolvê-los
// em dois blocos consecutivos: o volume do músculo e as molas do osso vizinho
// "brigavam" a cada sub-passo, gerando picos de 30 m/s. Num bloco único, as
// forças opostas se equilibram simultaneamente (picos de 3 a 5 m/s, realistas).
//
// Sobre-relaxação ω (SimParams::jacobiOmega): o padrão atual é ω = 1,0 com 2 iterações por sub-passo
// (desde 05/11; o ω = 1,5 do começo só compensava o teto de rigidez de 1 iteração, ver PROJETO_TECNICO
// §4.1 e DIARIO). ω > 1 acelera a convergência das partes rígidas, mas amplifica o erro do osso.
//
// Por que não Gauss-Seidel (o XPBD tradicional)? No GS cada restrição já vê as
// correções das anteriores, e a ordem fixa no espaço cria uma "direção
// preferida": medimos uma lagarta simétrica escorregando 36 a 86 cm para o lado
// e um quadrúpede de simetria rotacional "andando" 0,76 m. No Jacobi todas as
// restrições usam as MESMAS posições, então o resultado independe da ordem e a
// simetria física é preservada exatamente. O GS continua disponível
// (SolverMode::GaussSeidel) para comparação.
// -----------------------------------------------------------------------------
// ITERAÇÕES EXTRAS (jacobiIterations > 1). A primeira iteração parte de x = x̃, onde
// o termo inercial M(x - x̃)/h² é zero. Nas seguintes, x já se afastou de x̃ e o
// passo de Jacobi completo do sistema (M/h² + D)·Δx = F - M(x - x̃)/h² fica:
//
//      Δx_p = ω·[h²·w_p·F_p - (x_p - x̃_p)] / (1 + h²·w_p·D_p)
//           = jacobiNorm_p·F_p - inertiaNorm_p·(x_p - x̃_p)
//
// Cada iteração leva a "notícia" de uma força um vizinho adiante; com mais
// iterações o material rígido se aproxima da rigidez que tem no papel.
// -----------------------------------------------------------------------------
void SoftBody::solveJacobi(double /*h*/) {
    const int iters = std::max(1, p_.jacobiIterations);
    for (int it = 0; it < iters; ++it) jacobiIteration(it > 0);
}

// UMA iteração de Jacobi do passo implícito de Euler (fórmula acima): calcula a força elástica total de cada
// ponto (molas em duas passagens, mais o volume de cada voxel) usando as MESMAS posições para todos os pontos,
// e só depois aplica Δx_p. Como ninguém vê a correção do vizinho dentro da iteração, o resultado não depende
// da ordem dos pontos. `withInertia` liga o termo −(x − x̃) das iterações extras.
void SoftBody::jacobiIteration(bool withInertia) {
    // (a) Forças das molas: F = -k·C·n, com C = |d| - L e n = d/|d|.
    //     Reescrevendo: F = -k·(1 - L·(1/|d|))·d. Precisamos de 1/|d|, que exigiria
    //     raiz quadrada e divisão (~30 ciclos de latência, 70% do tempo total).
    //     Truque: entre sub-passos, |d| muda ~0,01%. Guardamos y ≈ 1/|d| de cada
    //     mola e refinamos com UMA iteração de Newton para 1/√(d·d):
    //         y ← y·(1,5 - 0,5·(d·d)·y²)
    //     A convergência é quadrática: o erro relativo e vira 1,5·e² (~10⁻⁸ aqui).
    //     Só usa + e ×, então continua determinístico. Medido: ~2× mais rápido.
    //
    //     Duas passagens (em vez de "dx[a] += f" direto): (1) a força de cada mola
    //     vai para um vetor próprio, sem dependência entre molas; (2) cada ponto
    //     soma as forças das molas que o tocam, em ordem crescente de índice. Na
    //     versão de uma passagem, molas consecutivas (do mesmo voxel) escreviam nos
    //     mesmos pontos e cada soma esperava a anterior gravar na memória: esse era
    //     o gargalo real. A ordem de soma é a mesma, então o resultado é idêntico
    //     bit a bit. É também a formulação que roda na GPU.
    const size_t ns = springs_.size();
    for (size_t ci = 0; ci < ns; ++ci) {
        Spring& c = springs_[ci];
        const Vec3 d = x_[c.a] - x_[c.b];
        const double d2 = dot(d, d);
        double y = c.invLen;
        y = y * (1.5 - 0.5 * d2 * y * y);
        c.invLen = y;
        springForce_[ci] = d * (-c.k * (1.0 - c.rest * y));  // força sobre a (b recebe -f)
    }
    const size_t np = x_.size();
    for (size_t i = 0; i < np; ++i) {
        Vec3 acc;
        for (int r = pointSpringBegin_[i]; r < pointSpringBegin_[i + 1]; ++r) {
            const int code = pointSprings_[r];  // índice da mola·2 + (1 se o ponto é o "b")
            if (code & 1) acc -= springForce_[code >> 1];
            else acc += springForce_[code >> 1];
        }
        dx_[i] = acc;
    }
    // (b) Forças de volume: F_p = -k_vol·C·∇_p V, com C = V - V0·s³.
    for (size_t vi = 0; vi < voxels_.size(); ++vi) {
        const Voxel& v = voxels_[vi];
        Vec3 corners[8], grad[8];
        for (int c = 0; c < 8; ++c) corners[c] = x_[v.corner[c]];
        const double vol = p_.exactVolume ? trilinearVolume(corners, grad) : centerVolume(corners, grad);
        const double s = volMuscleRef_[vi] >= 0 ? muscleScale_[volMuscleRef_[vi]] : 1.0;
        const double fmag = -p_.stiffVolume * (vol - volRest0_[vi] * s * s * s);
        for (int c = 0; c < 8; ++c) dx_[v.corner[c]] += grad[c] * fmag;
    }
    // (c) Atualização de Jacobi: todas as forças foram calculadas com as MESMAS posições.
    //     jacobiNorm_ já guarda ω·h²·w / (1 + h²·w·D).
    if (!withInertia) {
        for (size_t i = 0; i < x_.size(); ++i) {
            x_[i] += dx_[i] * jacobiNorm_[i];
            dx_[i] = Vec3();
        }
    } else {
        for (size_t i = 0; i < x_.size(); ++i) {
            x_[i] += dx_[i] * jacobiNorm_[i] - (x_[i] - xPred_[i]) * inertiaNorm_[i];
            dx_[i] = Vec3();
        }
    }
}

// -----------------------------------------------------------------------------
// ALTERNATIVA (comparação): XPBD com Gauss-Seidel (Macklin et al. 2016).
//   distância: Δλ = -C / (wa + wb + α̃), xa += wa·Δλ·n, xb -= wb·Δλ·n
//   volume:    Δλ = -C / (Σ w|∇V|² + α̃), x_i += w_i·Δλ·∇_i V
// com α̃ = 1/(k·h²). A ordem alterna a cada sub-passo (ida e volta), o que
// reduz o viés, mas não o elimina.
// -----------------------------------------------------------------------------
void SoftBody::solveGaussSeidel(double h, bool reverse) {
    const double alphaScale = 1.0 / (h * h);
    const int n = static_cast<int>(springs_.size());
    for (int k = 0; k < n; ++k) {
        const Spring& c = springs_[reverse ? n - 1 - k : k];
        const Vec3 d = x_[c.a] - x_[c.b];
        const double len = length(d);
        if (len < 1e-12) continue;
        const double dLambda = -(len - c.rest) / (w_[c.a] + w_[c.b] + alphaScale / c.k);
        const Vec3 nrm = d / len;
        x_[c.a] += nrm * (w_[c.a] * dLambda);
        x_[c.b] -= nrm * (w_[c.b] * dLambda);
    }
    const size_t nv = voxels_.size();
    for (size_t k = 0; k < nv; ++k) {
        const size_t vi = reverse ? nv - 1 - k : k;
        const Voxel& v = voxels_[vi];
        Vec3 corners[8], grad[8];
        for (int c = 0; c < 8; ++c) corners[c] = x_[v.corner[c]];
        const double vol = p_.exactVolume ? trilinearVolume(corners, grad) : centerVolume(corners, grad);
        const double s = volMuscleRef_[vi] >= 0 ? muscleScale_[volMuscleRef_[vi]] : 1.0;
        const double C = vol - volRest0_[vi] * s * s * s;
        double denom = alphaScale / p_.stiffVolume;
        for (int c = 0; c < 8; ++c) denom += w_[v.corner[c]] * length2(grad[c]);
        const double dLambda = -C / denom;
        for (int c = 0; c < 8; ++c) x_[v.corner[c]] += grad[c] * (w_[v.corner[c]] * dLambda);
    }
}

// -----------------------------------------------------------------------------
// Contato com o chão (plano y = 0) e atrito de Coulomb no estilo PBD:
//   • penetração d = -y: o ponto é empurrado de volta para y = 0;
//   • deslocamento tangencial Δt no sub-passo: se |Δt| < μs·d, atrito ESTÁTICO
//     (o ponto gruda, Δt é cancelado); senão, atrito DINÂMICO (Δt é reduzido
//     de μk·d). O atrito é proporcional à força normal, representada por d.
// -----------------------------------------------------------------------------
void SoftBody::solveGround(const WorldParams& world) {
    if (world.terrain) { solveTerrain(world, *world.terrain); return; }
    for (size_t i = 0; i < x_.size(); ++i) {
        Vec3& q = x_[i];
        if (q.y >= 0.0) continue;
        const double d = -q.y;
        q.y = 0.0;
        const double tx = q.x - xPrev_[i].x, tz = q.z - xPrev_[i].z;
        const double tlen = std::sqrt(tx * tx + tz * tz);
        if (tlen < world.frictionStatic * d) {
            q.x = xPrev_[i].x;
            q.z = xPrev_[i].z;
        } else if (tlen > 0.0) {
            const double f = std::min(world.frictionDynamic * d / tlen, 1.0);
            q.x -= tx * f;
            q.z -= tz * f;
        }
    }
}

// -----------------------------------------------------------------------------
// Contato com o TERRENO (perfil de altura H(x), ver core/physics/terrain.hpp e
// docs/ESPEC_TERRENO.md §3). Cada ponto é resolvido sozinho, sem depender dos
// outros (preserva a independência de ordem do Jacobi e funciona igual na GPU):
//   • contato DE CIMA: o ponto desceu sobre a célula (estava acima dela no
//     sub-passo anterior). Igual ao chão plano: volta para y = H, com o mesmo
//     atrito de Coulomb no plano horizontal (proporcional à profundidade d).
//   • contato DE LADO: o ponto entrou na célula vindo de uma célula mais baixa,
//     abaixo do topo desta: bateu numa PAREDE vertical (degrau, cerca, borda de
//     buraco). Volta na horizontal até o plano da parede; o atrito age no plano
//     da parede (y e z), proporcional à profundidade horizontal.
// Depois de uma parede, o ponto ainda pode estar abaixo do chão da célula onde
// ficou (a de onde veio): aí vale o contato de cima nela.
// -----------------------------------------------------------------------------
namespace {

/// Atrito de Coulomb estilo PBD num plano: (a, b) é a posição tangencial atual,
/// (pa, pb) a do sub-passo anterior; d é a profundidade (representa a força normal).
/// `scale` multiplica μs e μk (1,0 = os do mundo, exato; WorldParams::wallFrictionScale no contato de lado).
inline void coulomb(double& a, double& b, double pa, double pb, double d, const WorldParams& w, double scale = 1.0) {
    const double ta = a - pa, tb = b - pb;
    const double tlen = std::sqrt(ta * ta + tb * tb);
    if (tlen < w.frictionStatic * scale * d) {
        a = pa;
        b = pb;
    } else if (tlen > 0.0) {
        const double f = std::min(w.frictionDynamic * scale * d / tlen, 1.0);
        a -= ta * f;
        b -= tb * f;
    }
}

}  // namespace

void SoftBody::solveTerrain(const WorldParams& world, const Terrain& t) {
    // Folga de 0,1 µm para deixar o ponto do lado certo da parede (a borda exata
    // pertence à célula da direita, pela convenção do floor).
    constexpr double kEps = 1e-7;
    for (size_t i = 0; i < x_.size(); ++i) {
        Vec3& q = x_[i];
        const Vec3& p = xPrev_[i];
        long c = t.cellOf(q.x);
        double h = t.heightOfCell(c);
        if (q.y >= h) continue;
        const long cp = t.cellOf(p.x);
        if (cp != c && p.y < h) {
            // Entrou de lado. A primeira célula, andando de cp até c, cujo topo
            // está acima do ponto é a parede (a ~25 m/s no máximo, um ponto anda
            // ~1 cm por sub-passo, menos que uma célula; o laço é só segurança).
            const long dir = c > cp ? 1 : -1;
            long wall = cp + dir;
            while (wall != c && t.heightOfCell(wall) <= q.y) wall += dir;
            const double wallX = dir > 0 ? t.cellLeft(wall) - kEps : t.cellLeft(wall + 1) + kEps;
            const double d = std::fabs(q.x - wallX);
            q.x = wallX;
            coulomb(q.y, q.z, p.y, p.z, d, world, world.wallFrictionScale);  // atrito da PAREDE (wallFrictionScale)
            c = wall - dir;  // célula onde o ponto ficou, encostado na parede
            h = t.heightOfCell(c);
            if (q.y >= h) continue;
        }
        // Contato de cima (ou o ponto já estava abaixo do topo: empurra para cima).
        const double d = h - q.y;
        q.y = h;
        coulomb(q.x, q.z, p.x, p.z, d, world);
    }
}

// -----------------------------------------------------------------------------
// Translação rígida em x/z antes de simular (nota robusta do recorde; ver soft_body.hpp).
// Desloca x e xPrev (o atrito de Coulomb usa xPrev) pelo mesmo vetor.
// -----------------------------------------------------------------------------
void SoftBody::translateXZ(double dx, double dz) {
    for (Vec3& q : x_) { q.x += dx; q.z += dz; }
    for (Vec3& q : xPrev_) { q.x += dx; q.z += dz; }
}

// -----------------------------------------------------------------------------
// Um quadro = N sub-passos de:
//   prever → atualizar músculos → projetar restrições → chão → velocidade
// -----------------------------------------------------------------------------
void SoftBody::stepFrame(const WorldParams& world) {
    const double h = p_.frameDt / p_.substeps;
    const double dampFactor = std::max(0.0, 1.0 - p_.damping * h);
    const Vec3 gravity(0.0, -world.gravity, 0.0);

    for (int s = 0; s < p_.substeps; ++s) {
        curSub_ = s;
        const double tEnd = time_ + h;

        // (1) Predição: integra a gravidade e anda com a velocidade atual.
        for (size_t i = 0; i < x_.size(); ++i) {
            v_[i] += gravity * h;
            xPrev_[i] = x_[i];
            x_[i] += v_[i] * h;
        }
        if (p_.jacobiIterations > 1) xPred_ = x_;  // x̃ para as iterações extras
        // (2) Músculos no instante final do sub-passo.
        if (!muscleVoxels_.empty()) updateMuscleScales(tEnd);
        // (3) Forças internas (molas + volume): Jacobi implícito por padrão.
        if (p_.solver == SolverMode::Jacobi) solveJacobi(h);
        else solveGaussSeidel(h, (s % 2) == 1);
        // (4) Chão e atrito.
        solveGround(world);
        // (5) Velocidade a partir do deslocamento, com amortecimento global.
        for (size_t i = 0; i < x_.size(); ++i) v_[i] = (x_[i] - xPrev_[i]) * (dampFactor / h);

        time_ = tEnd;
    }
}

// -----------------------------------------------------------------------------
// Exportação da estrutura (para o protótipo em GPU; ver soft_body.hpp)
// -----------------------------------------------------------------------------
SoftBody::Topology SoftBody::exportTopology() const {
    Topology t;
    t.x = x_;
    t.v = v_;
    t.mass = mass_;
    t.jacobiNorm = jacobiNorm_;
    t.inertiaNorm = inertiaNorm_;
    t.totalMass = totalMass_;
    for (size_t ci = 0; ci < springs_.size(); ++ci) {
        const Spring& sp = springs_[ci];
        const SpringInfo& in = springInfo_[ci];
        t.springA.push_back(sp.a);
        t.springB.push_back(sp.b);
        t.springK.push_back(sp.k);
        t.springRest.push_back(sp.rest);
        t.springInvLen.push_back(sp.invLen);
        t.springA0.push_back(in.a0);
        t.springA1.push_back(in.a1);
        t.springMuscleBegin.push_back(in.muscleBegin);
        t.springMuscleEnd.push_back(in.muscleEnd);
    }
    t.springMuscleRefs = springMuscleRefs_;
    t.muscleSprings = muscleSprings_;
    t.pointSpringBegin = pointSpringBegin_;
    t.pointSprings = pointSprings_;
    // CSR ponto → voxels: percorrer os voxels em ordem crescente garante que cada
    // ponto recebe as forças de volume na MESMA ordem do laço da CPU.
    t.pointVoxelBegin.assign(x_.size() + 1, 0);
    for (const Voxel& v : voxels_)
        for (int c = 0; c < 8; ++c) ++t.pointVoxelBegin[v.corner[c] + 1];
    for (size_t i = 0; i < x_.size(); ++i) t.pointVoxelBegin[i + 1] += t.pointVoxelBegin[i];
    t.pointVoxels.assign(t.pointVoxelBegin.back(), 0);
    std::vector<int> fill(t.pointVoxelBegin.begin(), t.pointVoxelBegin.end() - 1);
    for (size_t vi = 0; vi < voxels_.size(); ++vi)
        for (int c = 0; c < 8; ++c) {
            t.voxelCorners.push_back(voxels_[vi].corner[c]);
            t.pointVoxels[fill[voxels_[vi].corner[c]]++] = static_cast<int>(vi) * 8 + c;
        }
    for (const Voxel& v : voxels_)
        t.voxelK.push_back(v.material == Material::Rigid ? p_.stiffRigid
                                                         : (v.material == Material::Muscle ? p_.stiffMuscle : p_.stiffSoft));
    t.volRest0 = volRest0_;
    t.volMuscleRef = volMuscleRef_;
    t.gridNx = gridNx_; t.gridNy = gridNy_; t.gridNz = gridNz_;
    for (const Voxel& v : voxels_) {
        t.voxelGx.push_back(v.gx); t.voxelGy.push_back(v.gy); t.voxelGz.push_back(v.gz);
        t.voxelMaterial.push_back(static_cast<int>(v.material));
        t.voxelPhase.push_back(v.phase);
    }
    t.muscleVoxels = muscleVoxels_;
    for (int vi : muscleVoxels_) t.musclePhase.push_back(voxels_[vi].phase);
    t.muscleScale = muscleScale_;
    return t;
}

// -----------------------------------------------------------------------------
// Consultas
// -----------------------------------------------------------------------------
Vec3 SoftBody::centerOfMass() const {
    Vec3 c;
    for (size_t i = 0; i < x_.size(); ++i) c += x_[i] * mass_[i];
    return totalMass_ > 0.0 ? c / totalMass_ : c;
}

double SoftBody::elasticEnergy() const { return elasticEnergyAt(restState()); }

// Fotografa o estado de repouso atual (comprimento de repouso de cada mola e escala de cada músculo), para
// medir a energia elástica depois com o repouso de um instante anterior (elasticEnergyAt).
SoftBody::RestState SoftBody::restState() const {
    RestState rs;
    rs.springRest.reserve(springs_.size());
    for (const Spring& c : springs_) rs.springRest.push_back(c.rest);
    rs.muscleScale = muscleScale_;
    return rs;
}

// Energia elástica E = Σ_molas ½·k·(L − L0)² + Σ_voxels ½·k_vol·(V − V0·s³)², com os repousos de `rs`.
// É a mesma energia que o solver minimiza (PROJETO_TECNICO §4.1); serve a testes e à medida de trabalho.
double SoftBody::elasticEnergyAt(const RestState& rs) const {
    double e = 0.0;
    for (size_t ci = 0; ci < springs_.size(); ++ci) {
        const Spring& c = springs_[ci];
        const double L = length(x_[c.a] - x_[c.b]);
        e += 0.5 * c.k * (L - rs.springRest[ci]) * (L - rs.springRest[ci]);
    }
    for (size_t vi = 0; vi < voxels_.size(); ++vi) {
        const double s = volMuscleRef_[vi] >= 0 ? rs.muscleScale[volMuscleRef_[vi]] : 1.0;
        const double C = voxelVolume(voxels_[vi]) - volRest0_[vi] * s * s * s;
        e += 0.5 * p_.stiffVolume * C * C;
    }
    return e;
}

// Soma o mesmo dv à velocidade de todos os pontos (empurrão rígido; usado em testes).
void SoftBody::addVelocity(const Vec3& dv) {
    for (Vec3& v : v_) v += dv;
}

// Maior velocidade escalar entre os pontos [m/s]: base do detector de trapaça (PROJETO_TECNICO §4.3).
double SoftBody::maxSpeed() const {
    double m2 = 0.0;
    for (const Vec3& v : v_) m2 = std::max(m2, length2(v));
    return std::sqrt(m2);
}

// Energia cinética total, Σ ½·m·|v|² [J].
double SoftBody::kineticEnergy() const {
    double e = 0.0;
    for (size_t i = 0; i < v_.size(); ++i) e += 0.5 * mass_[i] * length2(v_[i]);
    return e;
}

// false se algum ponto tem NaN ou infinito (a simulação explodiu).
bool SoftBody::allFinite() const {
    for (const Vec3& q : x_)
        if (!isFinite(q)) return false;
    return true;
}

// Menor razão volume atual ÷ volume de repouso entre os voxels. Abaixo de `minVolumeRatio` (15%) o voxel
// foi esmagado ou virou do avesso, e a criatura é invalidada.
double SoftBody::minVolumeRatio() const {
    double r = 1e300;
    for (size_t vi = 0; vi < voxels_.size(); ++vi) r = std::min(r, voxelVolume(voxels_[vi]) / volRest0_[vi]);
    return voxels_.empty() ? 1.0 : r;
}

// Conta os "pés": regiões conexas de pontos encostados no chão (altura < contactHeight), unindo pontos que
// compartilham uma mola. Busca em largura em ordem fixa de pontos. 0 = a criatura está toda no ar.
int SoftBody::countContactRegions(double contactHeight, const Terrain* terrain) const {
    // Altura acima do chão: com terreno, mede-se em relação a H(x) do próprio ponto.
    auto above = [&](size_t k) { return terrain ? x_[k].y - terrain->heightAt(x_[k].x) : x_[k].y; };
    // Busca em largura só entre os pontos encostados no chão, andando pelas molas.
    std::vector<int> label(x_.size(), -1);  // -1 = não visitado
    std::vector<int> queue;
    int regions = 0;
    for (size_t start = 0; start < x_.size(); ++start) {
        if (above(start) >= contactHeight || label[start] != -1) continue;
        ++regions;
        label[start] = regions;
        queue.assign(1, static_cast<int>(start));
        for (size_t qi = 0; qi < queue.size(); ++qi) {
            const int p = queue[qi];
            for (int r = pointSpringBegin_[p]; r < pointSpringBegin_[p + 1]; ++r) {
                const Spring& sp = springs_[pointSprings_[r] >> 1];
                const int other = sp.a == p ? sp.b : sp.a;
                if (label[other] == -1 && above(static_cast<size_t>(other)) < contactHeight) {
                    label[other] = regions;
                    queue.push_back(other);
                }
            }
        }
    }
    return regions;
}

}  // namespace genese
